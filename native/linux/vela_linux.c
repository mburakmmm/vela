/*
 * Vela Linux Leaf Platform Shim (GTK3 + WebKitGTK 4.1) — ABI v1
 *
 * Strictly OS/ABI adaptation only (AGENTS.md §2, §6):
 * - Zero permission checks, zero JSON parsing, zero IPC routing, zero business logic.
 * - Reports host-observed URI origin and monotonic nav_gen.
 * - Fails closed on non-vela:// navigation (including iframes/popups).
 * - Queues events in a bounded mutex-guarded ring buffer drained on the GTK main thread.
 */
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#include "vela_platform.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VELA_EVENT_QUEUE_CAP 1024u
#define VELA_MAX_WINDOWS 128u
#define VELA_MAX_PENDING_REQS 512u
#define VELA_HOST_MAGIC 0x56454C414C494E58ULL

static int32_t g_last_err_code = VELA_OK;
static char g_last_err_msg[256] = "";
static pthread_mutex_t g_host_lock = PTHREAD_MUTEX_INITIALIZER;
static uint64_t g_next_host_id = 1;

static int32_t fail_err(int32_t code, const char *msg) {
    g_last_err_code = code;
    snprintf(g_last_err_msg, sizeof(g_last_err_msg), "%s", msg ? msg : "");
    return code;
}

typedef struct {
    int32_t kind, is_main_frame;
    uint64_t window_id, request_id, nav_gen;
    char *origin, *payload;
} VelaQueuedEvent;

typedef struct {
    uint64_t request_id, window_id, nav_gen;
    int32_t is_resource;
    void *obj_ref;
} VelaPendingReq;

struct VelaHostState;

typedef struct {
    uint64_t window_id, nav_gen;
    int32_t active;
    GtkWidget *window;
    WebKitWebView *webview;
    struct VelaHostState *host;
} VelaWinSlot;

typedef struct VelaHostState {
    uint64_t magic, handle_id, next_window_id, next_request_id;
    int32_t closed, has_current, gtk_ready;
    pthread_t main_thread;
    pthread_mutex_t lock;
    VelaWinSlot windows[VELA_MAX_WINDOWS];
    VelaPendingReq pending[VELA_MAX_PENDING_REQS];
    VelaQueuedEvent queue[VELA_EVENT_QUEUE_CAP], current_event;
    uint32_t q_head, q_tail, q_count;
    char *service_str;
} VelaHostState;

static VelaHostState *g_host = NULL;

static VelaHostState *lookup_host(uint64_t h) {
    if (!h) return NULL;
    pthread_mutex_lock(&g_host_lock);
    VelaHostState *res = (g_host && g_host->magic == VELA_HOST_MAGIC && g_host->handle_id == h && !g_host->closed) ? g_host : NULL;
    pthread_mutex_unlock(&g_host_lock);
    return res;
}

static void free_ev(VelaQueuedEvent *ev) {
    free(ev->origin);
    free(ev->payload);
    memset(ev, 0, sizeof(*ev));
}

static int32_t is_main_thread(const VelaHostState *host) {
    return pthread_equal(pthread_self(), host->main_thread) != 0;
}

static int32_t push_ev(VelaHostState *host, int32_t kind, uint64_t wid, uint64_t rid, uint64_t ng, int32_t main_f, const char *orig, const char *pay) {
    pthread_mutex_lock(&host->lock);
    if (host->q_count >= VELA_EVENT_QUEUE_CAP) {
        pthread_mutex_unlock(&host->lock);
        return VELA_ERR_QUEUE_FULL;
    }
    VelaQueuedEvent *s = &host->queue[host->q_tail];
    s->kind = kind;
    s->window_id = wid;
    s->request_id = rid;
    s->nav_gen = ng;
    s->is_main_frame = main_f;
    s->origin = strdup(orig ? orig : "");
    s->payload = strdup(pay ? pay : "");
    host->q_tail = (host->q_tail + 1u) % VELA_EVENT_QUEUE_CAP;
    host->q_count++;
    pthread_mutex_unlock(&host->lock);
    g_main_context_wakeup(NULL);
    return VELA_OK;
}

static VelaWinSlot *find_win_locked(VelaHostState *host, uint64_t wid) {
    for (uint32_t i = 0; i < VELA_MAX_WINDOWS; i++) {
        if (host->windows[i].active && host->windows[i].window_id == wid) return &host->windows[i];
    }
    return NULL;
}

static uint64_t add_pending_locked(VelaHostState *host, uint64_t wid, uint64_t ng, int32_t is_res, void *obj) {
    for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
        if (host->pending[i].request_id == 0) {
            uint64_t rid = host->next_request_id++;
            host->pending[i] = (VelaPendingReq){rid, wid, ng, is_res, obj};
            return rid;
        }
    }
    return 0;
}

static void *pop_pending(VelaHostState *host, uint64_t rid, int32_t is_res, uint64_t *out_ng) {
    pthread_mutex_lock(&host->lock);
    for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
        VelaPendingReq *r = &host->pending[i];
        if (r->request_id == rid && r->is_resource == is_res) {
            if (out_ng) {
                VelaWinSlot *slot = find_win_locked(host, r->window_id);
                *out_ng = slot ? slot->nav_gen : 0;
            }
            void *ret = r->obj_ref;
            memset(r, 0, sizeof(*r));
            pthread_mutex_unlock(&host->lock);
            return ret;
        }
    }
    pthread_mutex_unlock(&host->lock);
    return NULL;
}

static void destroy_slot_locked(VelaHostState *host, VelaWinSlot *slot) {
    if (!slot || !slot->active) return;
    uint64_t wid = slot->window_id;
    slot->active = 0;
    for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
        VelaPendingReq *p = &host->pending[i];
        if (p->request_id != 0 && p->window_id == wid) {
            if (p->is_resource) {
                WebKitURISchemeRequest *req = (WebKitURISchemeRequest *)p->obj_ref;
                if (req) g_object_unref(req);
            } else {
                WebKitScriptMessageReply *rep = (WebKitScriptMessageReply *)p->obj_ref;
                if (rep) {
                    webkit_script_message_reply_return_error_message(rep, "window closed");
                    webkit_script_message_reply_unref(rep);
                }
            }
            memset(p, 0, sizeof(*p));
        }
    }
    GtkWidget *win = slot->window;
    slot->window = NULL;
    slot->webview = NULL;
    if (win) gtk_widget_destroy(win);
}

static void extract_origin(const char *uri, char *buf, size_t cap) {
    if (!uri || !uri[0]) {
        snprintf(buf, cap, "%s", "");
        return;
    }
    const char *scheme_end = strstr(uri, "://");
    if (!scheme_end) {
        snprintf(buf, cap, "%s", uri);
        return;
    }
    const char *path_start = strchr(scheme_end + 3, '/');
    size_t len = path_start ? (size_t)(path_start - uri) : strlen(uri);
    if (len >= cap) len = cap - 1;
    memcpy(buf, uri, len);
    buf[len] = '\0';
}

/* GTK / WebKitGTK callbacks */
static gboolean on_delete_event(GtkWidget *widget, GdkEvent *event, gpointer user_data) {
    (void)widget;
    (void)event;
    VelaWinSlot *slot = (VelaWinSlot *)user_data;
    if (!slot || !slot->active || !slot->host) return FALSE;
    push_ev(slot->host, VELA_EVENT_WINDOW_CLOSE_REQUESTED, slot->window_id, 0, slot->nav_gen, 1, "", "");
    return TRUE;
}

static gboolean on_decide_policy(WebKitWebView *wv, WebKitPolicyDecision *decision, WebKitPolicyDecisionType type, gpointer user_data) {
    (void)wv;
    (void)user_data;
    if (type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION || type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
        WebKitNavigationAction *act = webkit_navigation_policy_decision_get_navigation_action(WEBKIT_NAVIGATION_POLICY_DECISION(decision));
        WebKitURIRequest *req = act ? webkit_navigation_action_get_request(act) : NULL;
        const char *uri = req ? webkit_uri_request_get_uri(req) : NULL;
        if (!uri || !g_str_has_prefix(uri, "vela://")) {
            webkit_policy_decision_ignore(decision);
            return TRUE;
        }
    }
    return FALSE;
}

static void on_load_changed(WebKitWebView *wv, WebKitLoadEvent load_event, gpointer user_data) {
    VelaWinSlot *slot = (VelaWinSlot *)user_data;
    if (!slot || !slot->active || !slot->host || load_event != WEBKIT_LOAD_COMMITTED) return;
    pthread_mutex_lock(&slot->host->lock);
    uint64_t ng = ++slot->nav_gen;
    uint64_t wid = slot->window_id;
    pthread_mutex_unlock(&slot->host->lock);
    char orig[256];
    extract_origin(webkit_web_view_get_uri(wv), orig, sizeof(orig));
    push_ev(slot->host, VELA_EVENT_NAV_COMMITTED, wid, 0, ng, 1, orig, "");
}

static gboolean on_web_process_terminated(WebKitWebView *wv, WebKitWebProcessTerminationReason reason, gpointer user_data) {
    (void)wv;
    (void)reason;
    VelaWinSlot *slot = (VelaWinSlot *)user_data;
    if (slot && slot->active && slot->host) {
        push_ev(slot->host, VELA_EVENT_RENDERER_CRASHED, slot->window_id, 0, slot->nav_gen, 1, "", "renderer terminated");
    }
    return TRUE;
}

static void on_uri_scheme(WebKitURISchemeRequest *request, gpointer user_data) {
    VelaWinSlot *slot = (VelaWinSlot *)user_data;
    if (!slot || !slot->active || !slot->host) return;
    const char *raw_path = webkit_uri_scheme_request_get_path(request);
    char path_buf[1024];
    if (!raw_path || !raw_path[0]) {
        snprintf(path_buf, sizeof(path_buf), "/");
    } else if (raw_path[0] == '/') {
        snprintf(path_buf, sizeof(path_buf), "%s", raw_path);
    } else {
        snprintf(path_buf, sizeof(path_buf), "/%s", raw_path);
    }
    char orig[256];
    extract_origin(webkit_uri_scheme_request_get_uri(request), orig, sizeof(orig));

    pthread_mutex_lock(&slot->host->lock);
    g_object_ref(request);
    uint64_t rid = add_pending_locked(slot->host, slot->window_id, slot->nav_gen, 1, (void *)request);
    uint64_t wid = slot->window_id;
    uint64_t ng = slot->nav_gen;
    pthread_mutex_unlock(&slot->host->lock);

    if (!rid) {
        g_object_unref(request);
        return;
    }
    if (push_ev(slot->host, VELA_EVENT_RESOURCE_REQUEST, wid, rid, ng, 1, orig, path_buf) != VELA_OK) {
        g_object_unref(pop_pending(slot->host, rid, 1, NULL));
    }
}

static gboolean on_script_message_with_reply(WebKitUserContentManager *ucm, JSCValue *value, WebKitScriptMessageReply *reply, gpointer user_data) {
    (void)ucm;
    VelaWinSlot *slot = (VelaWinSlot *)user_data;
    if (!slot || !slot->active || !slot->host) {
        webkit_script_message_reply_return_error_message(reply, "window closed");
        return TRUE;
    }
    char *body = jsc_value_is_string(value) ? jsc_value_to_string(value) : strdup("");
    const char *cur_uri = slot->webview ? webkit_web_view_get_uri(slot->webview) : "";
    char orig[256];
    extract_origin(cur_uri, orig, sizeof(orig));
    int32_t main_f = (cur_uri && g_str_has_prefix(cur_uri, "vela://")) ? 1 : 0;

    pthread_mutex_lock(&slot->host->lock);
    webkit_script_message_reply_ref(reply);
    uint64_t rid = add_pending_locked(slot->host, slot->window_id, slot->nav_gen, 0, (void *)reply);
    uint64_t wid = slot->window_id;
    uint64_t ng = slot->nav_gen;
    pthread_mutex_unlock(&slot->host->lock);

    if (!rid) {
        webkit_script_message_reply_return_error_message(reply, "request table full");
        webkit_script_message_reply_unref(reply);
        free(body);
        return TRUE;
    }
    if (push_ev(slot->host, VELA_EVENT_IPC_MESSAGE, wid, rid, ng, main_f, orig, body) != VELA_OK) {
        WebKitScriptMessageReply *r = (WebKitScriptMessageReply *)pop_pending(slot->host, rid, 0, NULL);
        if (r) {
            webkit_script_message_reply_return_error_message(r, "event queue full");
            webkit_script_message_reply_unref(r);
        }
    }
    free(body);
    return TRUE;
}

static gboolean on_pump_timeout(gpointer user_data) {
    int32_t *fired = (int32_t *)user_data;
    if (fired) *fired = 1;
    return G_SOURCE_REMOVE;
}

/* Public C ABI v1 */
uint32_t vela_platform_abi_version(void) { return VELA_PLATFORM_ABI_VERSION; }

uint32_t vela_platform_probe_capabilities_u32(void) {
    return VELA_CAP_CUSTOM_SCHEME | VELA_CAP_SCRIPT_MESSAGE_REPLY | VELA_CAP_CUSTOM_CHROME | VELA_CAP_MULTI_WINDOW | VELA_CAP_HI_DPI;
}

int32_t vela_platform_probe_capabilities(uint32_t *out) {
    if (!out) return fail_err(VELA_ERR_INVALID_ARG, "out_flags is NULL");
    *out = vela_platform_probe_capabilities_u32();
    return fail_err(VELA_OK, "");
}

int32_t vela_last_error_code(void) { return g_last_err_code; }
const char *vela_last_error_message(void) { return g_last_err_msg; }

uint64_t vela_platform_create(uint32_t expected_abi) {
    if (expected_abi != VELA_PLATFORM_ABI_VERSION) {
        fail_err(VELA_ERR_ABI_MISMATCH, "ABI mismatch");
        return 0;
    }
    pthread_mutex_lock(&g_host_lock);
    if (g_host && !g_host->closed) {
        pthread_mutex_unlock(&g_host_lock);
        fail_err(VELA_ERR_INVALID_ARG, "host active");
        return 0;
    }
    free(g_host);
    g_host = calloc(1, sizeof(VelaHostState));
    if (!g_host) {
        pthread_mutex_unlock(&g_host_lock);
        fail_err(VELA_ERR_PLATFORM, "oom");
        return 0;
    }
    g_host->magic = VELA_HOST_MAGIC;
    g_host->handle_id = g_next_host_id++;
    g_host->next_window_id = 1;
    g_host->next_request_id = 1;
    g_host->main_thread = pthread_self();
    g_host->gtk_ready = gtk_init_check(0, NULL) ? 1 : 0;
    pthread_mutex_init(&g_host->lock, NULL);
    uint64_t id = g_host->handle_id;
    pthread_mutex_unlock(&g_host_lock);
    fail_err(VELA_OK, "");
    return id;
}

int32_t vela_platform_destroy(uint64_t h) {
    if (!h) return fail_err(VELA_ERR_INVALID_HANDLE, "null host");
    pthread_mutex_lock(&g_host_lock);
    if (!g_host || g_host->magic != VELA_HOST_MAGIC || g_host->handle_id != h) {
        pthread_mutex_unlock(&g_host_lock);
        return fail_err(VELA_ERR_INVALID_HANDLE, "unknown host");
    }
    if (g_host->closed) {
        pthread_mutex_unlock(&g_host_lock);
        return fail_err(VELA_OK, "");
    }
    g_host->closed = 1;
    VelaHostState *host = g_host;
    pthread_mutex_unlock(&g_host_lock);
    pthread_mutex_lock(&host->lock);
    for (uint32_t i = 0; i < VELA_MAX_WINDOWS; i++) destroy_slot_locked(host, &host->windows[i]);
    while (host->q_count > 0) {
        free_ev(&host->queue[host->q_head]);
        host->q_head = (host->q_head + 1u) % VELA_EVENT_QUEUE_CAP;
        host->q_count--;
    }
    if (host->has_current) {
        free_ev(&host->current_event);
        host->has_current = 0;
    }
    free(host->service_str);
    host->service_str = NULL;
    pthread_mutex_unlock(&host->lock);
    return fail_err(VELA_OK, "");
}

uint64_t vela_window_create(uint64_t h, const char *title, int32_t w, int32_t ht, uint32_t flags) {
    VelaHostState *host = lookup_host(h);
    if (!host) { fail_err(VELA_ERR_INVALID_HANDLE, "invalid host"); return 0; }
    if (!is_main_thread(host)) { fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required"); return 0; }
    if (!host->gtk_ready) { fail_err(VELA_ERR_PLATFORM, "GTK display unavailable"); return 0; }
    if (w <= 0 || ht <= 0) { fail_err(VELA_ERR_INVALID_ARG, "dimensions <= 0"); return 0; }

    pthread_mutex_lock(&host->lock);
    VelaWinSlot *slot = NULL;
    for (uint32_t i = 0; i < VELA_MAX_WINDOWS; i++) {
        if (!host->windows[i].active) { slot = &host->windows[i]; break; }
    }
    if (!slot) {
        pthread_mutex_unlock(&host->lock);
        fail_err(VELA_ERR_PLATFORM, "max windows");
        return 0;
    }
    uint64_t wid = host->next_window_id++;
    memset(slot, 0, sizeof(*slot));
    slot->window_id = wid;
    slot->nav_gen = 1;
    slot->active = 1;
    slot->host = host;
    pthread_mutex_unlock(&host->lock);

    WebKitWebContext *ctx = (flags & VELA_WIN_EPHEMERAL_PROFILE) ? webkit_web_context_new_ephemeral() : webkit_web_context_new();
    webkit_web_context_register_uri_scheme(ctx, "vela", on_uri_scheme, slot, NULL);
    WebKitSecurityManager *sm = webkit_web_context_get_security_manager(ctx);
    if (sm) {
        webkit_security_manager_register_uri_scheme_as_secure(sm, "vela");
        webkit_security_manager_register_uri_scheme_as_cors_enabled(sm, "vela");
    }

    WebKitUserContentManager *ucm = webkit_user_content_manager_new();
    webkit_user_content_manager_register_script_message_handler_with_reply(ucm, "vela", NULL);
    g_signal_connect(ucm, "script-message-with-reply-received::vela", G_CALLBACK(on_script_message_with_reply), slot);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), title ? title : "Vela");
    gtk_window_set_default_size(GTK_WINDOW(win), w, ht);
    gtk_window_set_resizable(GTK_WINDOW(win), (flags & VELA_WIN_RESIZABLE) ? TRUE : FALSE);
    if (flags & VELA_WIN_CUSTOM_CHROME) gtk_window_set_decorated(GTK_WINDOW(win), FALSE);

    WebKitWebView *wv = WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW, "web-context", ctx, "user-content-manager", ucm, NULL));
    g_object_unref(ctx);
    g_object_unref(ucm);

    g_signal_connect(win, "delete-event", G_CALLBACK(on_delete_event), slot);
    g_signal_connect(wv, "decide-policy", G_CALLBACK(on_decide_policy), slot);
    g_signal_connect(wv, "load-changed", G_CALLBACK(on_load_changed), slot);
    g_signal_connect(wv, "web-process-terminated", G_CALLBACK(on_web_process_terminated), slot);

    gtk_container_add(GTK_CONTAINER(win), GTK_WIDGET(wv));
    if (!(flags & VELA_WIN_HIDDEN)) {
        gtk_widget_show_all(win);
    } else {
        gtk_widget_show(GTK_WIDGET(wv));
        gtk_widget_realize(win);
    }

    pthread_mutex_lock(&host->lock);
    slot->window = win;
    slot->webview = wv;
    pthread_mutex_unlock(&host->lock);
    fail_err(VELA_OK, "");
    return wid;
}

int32_t vela_window_destroy(uint64_t h, uint64_t wid) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread");
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    if (!s) {
        pthread_mutex_unlock(&host->lock);
        return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    }
    destroy_slot_locked(host, s);
    pthread_mutex_unlock(&host->lock);
    return fail_err(VELA_OK, "");
}

int32_t vela_window_set_title(uint64_t h, uint64_t wid, const char *title) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    if (!title) return VELA_ERR_INVALID_ARG;
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    GtkWidget *w = s ? s->window : NULL;
    pthread_mutex_unlock(&host->lock);
    if (!w) return VELA_ERR_INVALID_HANDLE;
    gtk_window_set_title(GTK_WINDOW(w), title);
    return VELA_OK;
}

int32_t vela_window_set_bounds(uint64_t h, uint64_t wid, int32_t x, int32_t y, int32_t w, int32_t ht) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    if (w <= 0 || ht <= 0) return VELA_ERR_INVALID_ARG;
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    GtkWidget *win = s ? s->window : NULL;
    pthread_mutex_unlock(&host->lock);
    if (!win) return VELA_ERR_INVALID_HANDLE;
    gtk_window_move(GTK_WINDOW(win), x, y);
    gtk_window_resize(GTK_WINDOW(win), w, ht);
    return VELA_OK;
}

uint64_t vela_window_nav_generation(uint64_t h, uint64_t wid) {
    VelaHostState *host = lookup_host(h);
    if (!host) return 0;
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    uint64_t ng = s ? s->nav_gen : 0;
    pthread_mutex_unlock(&host->lock);
    return ng;
}

int32_t vela_webview_load_url(uint64_t h, uint64_t wid, const char *url) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    if (!url) return VELA_ERR_INVALID_ARG;
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    WebKitWebView *wv = s ? s->webview : NULL;
    pthread_mutex_unlock(&host->lock);
    if (!wv) return VELA_ERR_INVALID_HANDLE;
    webkit_web_view_load_uri(wv, url);
    return VELA_OK;
}

int32_t vela_webview_eval_bridge_event(uint64_t h, uint64_t wid, uint64_t expected_ng, const char *json) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    if (!json) return VELA_ERR_INVALID_ARG;
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    if (!s || !s->webview) { pthread_mutex_unlock(&host->lock); return VELA_ERR_INVALID_HANDLE; }
    if (s->nav_gen != expected_ng) { pthread_mutex_unlock(&host->lock); return VELA_ERR_STALE_GENERATION; }
    WebKitWebView *wv = s->webview;
    pthread_mutex_unlock(&host->lock);

    GString *js = g_string_new("if (window.__vela_dispatch_event) { window.__vela_dispatch_event(\"");
    for (const char *p = json; *p; p++) {
        if (*p == '\\') g_string_append(js, "\\\\");
        else if (*p == '\"') g_string_append(js, "\\\"");
        else if (*p == '\n') g_string_append(js, "\\n");
        else if (*p == '\r') g_string_append(js, "\\r");
        else if (*p == '<') g_string_append(js, "\\u003c");
        else g_string_append_c(js, *p);
    }
    g_string_append(js, "\"); }");
#if WEBKIT_CHECK_VERSION(2, 40, 0)
    webkit_web_view_evaluate_javascript(wv, js->str, (gssize)js->len, NULL, NULL, NULL, NULL, NULL);
#else
    webkit_web_view_run_javascript(wv, js->str, NULL, NULL, NULL);
#endif
    g_string_free(js, TRUE);
    return VELA_OK;
}

int32_t vela_webview_message_reply(uint64_t h, uint64_t rid, uint64_t expected_ng, const char *reply) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    if (!reply) return VELA_ERR_INVALID_ARG;
    uint64_t cur_ng = 0;
    WebKitScriptMessageReply *rep = (WebKitScriptMessageReply *)pop_pending(host, rid, 0, &cur_ng);
    if (!rep) return VELA_ERR_INVALID_HANDLE;
    if (cur_ng != expected_ng) {
        webkit_script_message_reply_return_error_message(rep, "stale navigation generation");
        webkit_script_message_reply_unref(rep);
        return VELA_ERR_STALE_GENERATION;
    }
    JSCContext *ctx = jsc_context_new();
    JSCValue *val = jsc_value_new_string(ctx, reply);
    webkit_script_message_reply_return_value(rep, val);
    g_object_unref(val);
    g_object_unref(ctx);
    webkit_script_message_reply_unref(rep);
    return VELA_OK;
}

static int32_t send_scheme_bytes(WebKitURISchemeRequest *req, int32_t status, const char *mime, const char *csp, GBytes *bytes) {
    gsize sz = 0;
    (void)g_bytes_get_data(bytes, &sz);
    GInputStream *stream = g_memory_input_stream_new_from_bytes(bytes);
    WebKitURISchemeResponse *resp = webkit_uri_scheme_response_new(stream, (gint64)sz);
    webkit_uri_scheme_response_set_status(resp, (guint)(status > 0 ? status : 200), NULL);
    webkit_uri_scheme_response_set_content_type(resp, mime ? mime : "application/octet-stream");
    SoupMessageHeaders *hdrs = soup_message_headers_new(SOUP_MESSAGE_HEADERS_RESPONSE);
    if (csp && csp[0]) soup_message_headers_append(hdrs, "Content-Security-Policy", csp);
    soup_message_headers_append(hdrs, "Cache-Control", "no-store");
    webkit_uri_scheme_response_set_http_headers(resp, hdrs);
    webkit_uri_scheme_request_finish_with_response(req, resp);
    g_object_unref(resp);
    g_object_unref(stream);
    g_bytes_unref(bytes);
    g_object_unref(req);
    return VELA_OK;
}

int32_t vela_webview_resource_reply(uint64_t h, uint64_t rid, int32_t status, const char *mime, const char *csp, const uint8_t *body, uint64_t len) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    WebKitURISchemeRequest *req = (WebKitURISchemeRequest *)pop_pending(host, rid, 1, NULL);
    if (!req) return VELA_ERR_INVALID_HANDLE;
    GBytes *bytes = g_bytes_new((body && len > 0) ? body : (const uint8_t *)"", (body && len > 0) ? (gsize)len : 0);
    return send_scheme_bytes(req, status, mime, csp, bytes);
}

int32_t vela_webview_resource_reply_file(uint64_t h, uint64_t rid, int32_t status, const char *mime, const char *csp, const char *path) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    if (!path) return VELA_ERR_INVALID_ARG;
    WebKitURISchemeRequest *req = (WebKitURISchemeRequest *)pop_pending(host, rid, 1, NULL);
    if (!req) return VELA_ERR_INVALID_HANDLE;
    gchar *contents = NULL;
    gsize len = 0;
    if (!g_file_get_contents(path, &contents, &len, NULL)) {
        GBytes *nf = g_bytes_new_static("Not Found", 9);
        return send_scheme_bytes(req, 404, "text/plain; charset=utf-8", csp, nf);
    }
    GBytes *bytes = g_bytes_new_take(contents, len);
    return send_scheme_bytes(req, status, mime, csp, bytes);
}

int32_t vela_webview_snapshot_png(uint64_t h, uint64_t wid, const char *png_path) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!png_path || !png_path[0]) return VELA_ERR_INVALID_ARG;
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    pthread_mutex_unlock(&host->lock);
    if (!s) return VELA_ERR_INVALID_HANDLE;
    return fail_err(VELA_ERR_UNSUPPORTED, "snapshot_png not implemented on Linux leaf shim");
}

int32_t vela_platform_wake(uint64_t h) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    g_main_context_wakeup(NULL);
    return VELA_OK;
}

int32_t vela_platform_pump_once(uint64_t h, int32_t timeout_ms) {
    VelaHostState *host = lookup_host(h);
    if (!host) return VELA_ERR_INVALID_HANDLE;
    if (!is_main_thread(host)) return VELA_ERR_NOT_MAIN_THREAD;
    GMainContext *ctx = g_main_context_default();
    if (timeout_ms <= 0) {
        while (g_main_context_pending(ctx)) g_main_context_iteration(ctx, FALSE);
        return VELA_OK;
    }
    int32_t timed_out = 0;
    guint tid = g_timeout_add((guint)timeout_ms, on_pump_timeout, &timed_out);
    g_main_context_iteration(ctx, TRUE);
    if (!timed_out) g_source_remove(tid);
    while (g_main_context_pending(ctx)) g_main_context_iteration(ctx, FALSE);
    return VELA_OK;
}

int32_t vela_platform_poll_event(uint64_t h) {
    VelaHostState *host = lookup_host(h);
    if (!host) return 0;
    pthread_mutex_lock(&host->lock);
    if (host->has_current) { free_ev(&host->current_event); host->has_current = 0; }
    if (host->q_count == 0) { pthread_mutex_unlock(&host->lock); return 0; }
    host->current_event = host->queue[host->q_head];
    memset(&host->queue[host->q_head], 0, sizeof(VelaQueuedEvent));
    host->q_head = (host->q_head + 1u) % VELA_EVENT_QUEUE_CAP;
    host->q_count--;
    host->has_current = 1;
    pthread_mutex_unlock(&host->lock);
    return 1;
}

int32_t vela_event_kind(uint64_t h) { VelaHostState *s = lookup_host(h); return (s && s->has_current) ? s->current_event.kind : VELA_EVENT_NONE; }
uint64_t vela_event_window_id(uint64_t h) { VelaHostState *s = lookup_host(h); return (s && s->has_current) ? s->current_event.window_id : 0; }
uint64_t vela_event_request_id(uint64_t h) { VelaHostState *s = lookup_host(h); return (s && s->has_current) ? s->current_event.request_id : 0; }
uint64_t vela_event_nav_gen(uint64_t h) { VelaHostState *s = lookup_host(h); return (s && s->has_current) ? s->current_event.nav_gen : 0; }
int32_t vela_event_is_main_frame(uint64_t h) { VelaHostState *s = lookup_host(h); return (s && s->has_current) ? s->current_event.is_main_frame : 0; }
const char *vela_event_origin(uint64_t h) { VelaHostState *s = lookup_host(h); return (s && s->has_current && s->current_event.origin) ? s->current_event.origin : ""; }
const char *vela_event_payload(uint64_t h) { VelaHostState *s = lookup_host(h); return (s && s->has_current && s->current_event.payload) ? s->current_event.payload : ""; }
int32_t vela_event_ack(uint64_t h) {
    VelaHostState *s = lookup_host(h);
    if (!s) return VELA_ERR_INVALID_HANDLE;
    pthread_mutex_lock(&s->lock);
    if (s->has_current) { free_ev(&s->current_event); s->has_current = 0; }
    pthread_mutex_unlock(&s->lock);
    return VELA_OK;
}

const char *vela_clipboard_get_text(uint64_t h) {
    if (!lookup_host(h)) { fail_err(VELA_ERR_INVALID_HANDLE, "invalid host"); return ""; }
    fail_err(VELA_ERR_UNSUPPORTED, "clipboard_get_text unsupported on Linux leaf shim");
    return "";
}

int32_t vela_clipboard_set_text(uint64_t h, const char *utf8_text) {
    if (!lookup_host(h)) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!utf8_text) return fail_err(VELA_ERR_INVALID_ARG, "utf8_text NULL");
    return fail_err(VELA_ERR_UNSUPPORTED, "clipboard_set_text unsupported on Linux leaf shim");
}

const char *vela_dialog_open_file(uint64_t h, const char *title, int32_t multiple) {
    (void)title; (void)multiple;
    if (!lookup_host(h)) { fail_err(VELA_ERR_INVALID_HANDLE, "invalid host"); return ""; }
    fail_err(VELA_ERR_UNSUPPORTED, "dialog_open_file unsupported on Linux leaf shim");
    return "";
}

const char *vela_dialog_save_file(uint64_t h, const char *title, const char *default_name) {
    (void)title; (void)default_name;
    if (!lookup_host(h)) { fail_err(VELA_ERR_INVALID_HANDLE, "invalid host"); return ""; }
    fail_err(VELA_ERR_UNSUPPORTED, "dialog_save_file unsupported on Linux leaf shim");
    return "";
}

int32_t vela_dialog_message_box(uint64_t h, const char *title, const char *body, const char *kind) {
    (void)title; (void)body; (void)kind;
    if (!lookup_host(h)) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    return fail_err(VELA_ERR_UNSUPPORTED, "dialog_message_box unsupported on Linux leaf shim");
}

int32_t vela_window_set_state(uint64_t h, uint64_t wid, int32_t state_op) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    if (state_op < VELA_WIN_OP_MINIMIZE || state_op > VELA_WIN_OP_ALWAYS_ON_TOP_OFF) {
        return fail_err(VELA_ERR_INVALID_ARG, "invalid window state_op");
    }
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    GtkWidget *w = s ? s->window : NULL;
    pthread_mutex_unlock(&host->lock);
    if (!w) return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    switch (state_op) {
        case VELA_WIN_OP_MINIMIZE: gtk_window_iconify(GTK_WINDOW(w)); break;
        case VELA_WIN_OP_MAXIMIZE: gtk_window_maximize(GTK_WINDOW(w)); break;
        case VELA_WIN_OP_RESTORE: gtk_window_deiconify(GTK_WINDOW(w)); gtk_window_unmaximize(GTK_WINDOW(w)); break;
        case VELA_WIN_OP_FULLSCREEN_ENTER: gtk_window_fullscreen(GTK_WINDOW(w)); break;
        case VELA_WIN_OP_FULLSCREEN_EXIT: gtk_window_unfullscreen(GTK_WINDOW(w)); break;
        case VELA_WIN_OP_FOCUS: gtk_window_present(GTK_WINDOW(w)); break;
        case VELA_WIN_OP_ALWAYS_ON_TOP_ON: gtk_window_set_keep_above(GTK_WINDOW(w), TRUE); break;
        case VELA_WIN_OP_ALWAYS_ON_TOP_OFF: gtk_window_set_keep_above(GTK_WINDOW(w), FALSE); break;
        default: return fail_err(VELA_ERR_INVALID_ARG, "invalid state_op");
    }
    return fail_err(VELA_OK, "");
}

int32_t vela_window_set_effect(uint64_t h, uint64_t wid, int32_t effect_kind) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    pthread_mutex_unlock(&host->lock);
    if (!s) return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    if (effect_kind == VELA_EFFECT_NONE) return fail_err(VELA_OK, "");
    if (effect_kind < VELA_EFFECT_NONE || effect_kind > VELA_EFFECT_ACRYLIC) {
        return fail_err(VELA_ERR_INVALID_ARG, "unknown effect_kind");
    }
    return fail_err(VELA_ERR_UNSUPPORTED, "blur/vibrancy/mica effects unsupported on Linux GTK3 leaf shim");
}

int32_t vela_platform_system_theme(uint64_t h) {
    VelaHostState *host = lookup_host(h);
    if (!host) { fail_err(VELA_ERR_INVALID_HANDLE, "invalid host"); return -VELA_ERR_INVALID_HANDLE; }
    if (!is_main_thread(host)) { fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required"); return -VELA_ERR_NOT_MAIN_THREAD; }
    if (!host->gtk_ready) { fail_err(VELA_OK, ""); return 0; }
    gboolean prefer_dark = FALSE;
    GtkSettings *settings = gtk_settings_get_default();
    if (settings) g_object_get(settings, "gtk-application-prefer-dark-theme", &prefer_dark, NULL);
    fail_err(VELA_OK, "");
    return prefer_dark ? 1 : 0;
}

int32_t vela_webview_set_zoom(uint64_t h, uint64_t wid, int32_t zoom_pct) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    if (zoom_pct < 25 || zoom_pct > 500) {
        return fail_err(VELA_ERR_INVALID_ARG, "zoom_pct must be between 25 and 500");
    }
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    WebKitWebView *wv = s ? s->webview : NULL;
    pthread_mutex_unlock(&host->lock);
    if (!wv) return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    webkit_web_view_set_zoom_level(wv, (gdouble)zoom_pct / 100.0);
    return fail_err(VELA_OK, "");
}

int32_t vela_webview_nav_action(uint64_t h, uint64_t wid, int32_t action) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    if (action < VELA_WEBVIEW_NAV_RELOAD || action > VELA_WEBVIEW_NAV_STOP) {
        return fail_err(VELA_ERR_INVALID_ARG, "invalid webview nav action");
    }
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    WebKitWebView *wv = s ? s->webview : NULL;
    pthread_mutex_unlock(&host->lock);
    if (!wv) return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    switch (action) {
        case VELA_WEBVIEW_NAV_RELOAD: webkit_web_view_reload(wv); break;
        case VELA_WEBVIEW_NAV_BACK:
            if (webkit_web_view_can_go_back(wv)) webkit_web_view_go_back(wv);
            break;
        case VELA_WEBVIEW_NAV_FORWARD:
            if (webkit_web_view_can_go_forward(wv)) webkit_web_view_go_forward(wv);
            break;
        case VELA_WEBVIEW_NAV_STOP: webkit_web_view_stop_loading(wv); break;
        default: return fail_err(VELA_ERR_INVALID_ARG, "invalid webview nav action");
    }
    return fail_err(VELA_OK, "");
}

static const char *set_linux_service_str(VelaHostState *host, const char *s) {
    pthread_mutex_lock(&host->lock);
    free(host->service_str);
    host->service_str = strdup(s ? s : "");
    const char *res = host->service_str ? host->service_str : "";
    pthread_mutex_unlock(&host->lock);
    return res;
}

int32_t vela_webview_clear_data(uint64_t h, uint64_t wid) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    WebKitWebView *wv = s ? s->webview : NULL;
    pthread_mutex_unlock(&host->lock);
    if (!wv) return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    WebKitWebsiteDataManager *dm = webkit_web_view_get_website_data_manager(wv);
    if (dm) webkit_website_data_manager_clear(dm, WEBKIT_WEBSITE_DATA_ALL, 0, NULL, NULL, NULL);
    return fail_err(VELA_OK, "");
}

int32_t vela_webview_print_pdf(uint64_t h, uint64_t wid, const char *pdf_path) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    if (!pdf_path || !pdf_path[0]) return fail_err(VELA_ERR_INVALID_ARG, "pdf_path required");
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    pthread_mutex_unlock(&host->lock);
    if (!s) return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    return fail_err(VELA_ERR_UNSUPPORTED, "print_pdf unsupported on Linux GTK3 leaf shim");
}

int32_t vela_window_set_drag_drop(uint64_t h, uint64_t wid, int32_t enabled) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *s = find_win_locked(host, wid);
    pthread_mutex_unlock(&host->lock);
    if (!s) return fail_err(VELA_ERR_INVALID_HANDLE, "unknown window");
    if (enabled == 0) return fail_err(VELA_OK, "");
    return fail_err(VELA_ERR_UNSUPPORTED, "drag_drop native hook not wired on Linux GTK3 leaf shim");
}

const char *vela_screen_get_monitors_json(uint64_t h) {
    VelaHostState *host = lookup_host(h);
    if (!host) { fail_err(VELA_ERR_INVALID_HANDLE, "invalid host"); return "[]"; }
    if (!is_main_thread(host)) { fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required"); return "[]"; }
    if (!host->gtk_ready) { fail_err(VELA_OK, ""); return set_linux_service_str(host, "[]"); }
    GdkDisplay *disp = gdk_display_get_default();
    if (!disp) { fail_err(VELA_OK, ""); return set_linux_service_str(host, "[]"); }
    int n = gdk_display_get_n_monitors(disp);
    char buf[2048];
    size_t off = 0;
    off += (size_t)snprintf(buf + off, sizeof(buf) - off, "[");
    for (int i = 0; i < n && off + 160 < sizeof(buf); i++) {
        GdkMonitor *m = gdk_display_get_monitor(disp, i);
        GdkRectangle geom = {0, 0, 0, 0};
        if (m) gdk_monitor_get_geometry(m, &geom);
        int scale = m ? gdk_monitor_get_scale_factor(m) : 1;
        gboolean prim = m ? gdk_monitor_is_primary(m) : (i == 0);
        off += (size_t)snprintf(buf + off, sizeof(buf) - off,
            "%s{\"id\":%d,\"name\":\"Monitor %d\",\"x\":%d,\"y\":%d,\"width\":%d,\"height\":%d,\"scale_pct\":%d,\"primary\":%s}",
            (i > 0) ? "," : "", i, i + 1, geom.x, geom.y, geom.width, geom.height, (scale > 0 ? scale * 100 : 100), prim ? "true" : "false");
    }
    snprintf(buf + off, sizeof(buf) - off, "]");
    fail_err(VELA_OK, "");
    return set_linux_service_str(host, buf);
}

const char *vela_screen_cursor_pos_json(uint64_t h) {
    VelaHostState *host = lookup_host(h);
    if (!host) { fail_err(VELA_ERR_INVALID_HANDLE, "invalid host"); return "{\"x\":0,\"y\":0}"; }
    if (!is_main_thread(host)) { fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required"); return "{\"x\":0,\"y\":0}"; }
    int x = 0, y = 0;
    if (host->gtk_ready) {
        GdkDisplay *disp = gdk_display_get_default();
        GdkSeat *seat = disp ? gdk_display_get_default_seat(disp) : NULL;
        GdkDevice *ptr_dev = seat ? gdk_seat_get_pointer(seat) : NULL;
        if (ptr_dev) gdk_device_get_position(ptr_dev, NULL, &x, &y);
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "{\"x\":%d,\"y\":%d}", x, y);
    fail_err(VELA_OK, "");
    return set_linux_service_str(host, buf);
}

int32_t vela_menu_set_app_menu(uint64_t h, const char *items_spec) {
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    if (!items_spec) return fail_err(VELA_ERR_INVALID_ARG, "items_spec NULL");
    return fail_err(VELA_ERR_UNSUPPORTED, "global app menu bar unsupported on Linux GTK3 leaf shim");
}

int32_t vela_tray_set(uint64_t h, int32_t visible, const char *tooltip) {
    (void)visible; (void)tooltip;
    VelaHostState *host = lookup_host(h);
    if (!host) return fail_err(VELA_ERR_INVALID_HANDLE, "invalid host");
    if (!is_main_thread(host)) return fail_err(VELA_ERR_NOT_MAIN_THREAD, "main thread required");
    return fail_err(VELA_ERR_UNSUPPORTED, "tray unsupported without AppIndicator portal");
}
