/*
 * Vela macOS Leaf Platform Shim (AppKit + WKWebView)
 *
 * Strictly leaf OS/ABI adaptation only:
 * - Zero permission checks, zero JSON parsing, zero IPC routing, zero business logic.
 * - Reports platform-observed isMainFrame, WKSecurityOrigin, and monotonic nav_gen.
 * - Fails closed on non-vela:// navigation requests.
 * - Queues events in a bounded mutex-guarded ring buffer drained on the main thread.
 */
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include "vela_platform.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VELA_EVENT_QUEUE_CAP 1024u
#define VELA_MAX_WINDOWS 128u
#define VELA_MAX_PENDING_REQS 512u

static int32_t g_last_err_code = VELA_OK;
static char g_last_err_msg[512] = "";

static void set_err(int32_t code, const char *msg) {
    g_last_err_code = code;
    if (msg != NULL) {
        snprintf(g_last_err_msg, sizeof(g_last_err_msg), "%s", msg);
    } else {
        g_last_err_msg[0] = '\0';
    }
}

typedef struct VelaQueuedEvent {
    int32_t kind;
    uint64_t window_id;
    uint64_t request_id;
    uint64_t nav_gen;
    int32_t is_main_frame;
    char *origin;
    char *payload;
} VelaQueuedEvent;

typedef struct VelaPendingReq {
    uint64_t request_id;
    uint64_t window_id;
    uint64_t nav_gen;
    int32_t is_resource;
    void *retained_handler; /* id<WKURLSchemeTask> or void (^)(id, NSString*) via CFBridgingRetain */
} VelaPendingReq;

@class VelaWindowDelegateBridge;

typedef struct VelaWinSlot {
    uint64_t window_id;
    uint64_t nav_gen;
    int32_t active;
    void *ns_window;       /* NSWindow* */
    void *wk_webview;      /* WKWebView* */
    void *delegate_bridge; /* VelaWindowDelegateBridge* */
} VelaWinSlot;

typedef struct VelaHostState {
    uint64_t magic;
    uint64_t handle_id;
    int32_t closed;
    uint64_t next_window_id;
    uint64_t next_request_id;
    pthread_mutex_t lock;
    VelaWinSlot windows[VELA_MAX_WINDOWS];
    VelaPendingReq pending[VELA_MAX_PENDING_REQS];
    VelaQueuedEvent queue[VELA_EVENT_QUEUE_CAP];
    uint32_t q_head;
    uint32_t q_tail;
    uint32_t q_count;
    VelaQueuedEvent current_event;
    int32_t has_current;
} VelaHostState;

#define VELA_HOST_MAGIC 0x56454C41484F5354ULL

static pthread_mutex_t g_host_lock = PTHREAD_MUTEX_INITIALIZER;
static VelaHostState *g_host_singleton = NULL;
static uint64_t g_next_host_id = 1;

static VelaHostState *lookup_host(uint64_t host_handle) {
    if (host_handle == 0) {
        return NULL;
    }
    pthread_mutex_lock(&g_host_lock);
    VelaHostState *h = g_host_singleton;
    if (h != NULL && h->magic == VELA_HOST_MAGIC && h->handle_id == host_handle && !h->closed) {
        pthread_mutex_unlock(&g_host_lock);
        return h;
    }
    pthread_mutex_unlock(&g_host_lock);
    return NULL;
}

static char *dup_cstr(const char *s) {
    if (s == NULL) {
        return strdup("");
    }
    return strdup(s);
}

static void free_queued_event(VelaQueuedEvent *ev) {
    if (ev->origin != NULL) {
        free(ev->origin);
        ev->origin = NULL;
    }
    if (ev->payload != NULL) {
        free(ev->payload);
        ev->payload = NULL;
    }
    memset(ev, 0, sizeof(*ev));
}

static int32_t push_event(VelaHostState *host, int32_t kind, uint64_t window_id, uint64_t request_id,
                          uint64_t nav_gen, int32_t is_main_frame, const char *origin, const char *payload) {
    pthread_mutex_lock(&host->lock);
    if (host->q_count >= VELA_EVENT_QUEUE_CAP) {
        pthread_mutex_unlock(&host->lock);
        return VELA_ERR_QUEUE_FULL;
    }
    VelaQueuedEvent *slot = &host->queue[host->q_tail];
    slot->kind = kind;
    slot->window_id = window_id;
    slot->request_id = request_id;
    slot->nav_gen = nav_gen;
    slot->is_main_frame = is_main_frame;
    slot->origin = dup_cstr(origin);
    slot->payload = dup_cstr(payload);
    host->q_tail = (host->q_tail + 1u) % VELA_EVENT_QUEUE_CAP;
    host->q_count += 1u;
    pthread_mutex_unlock(&host->lock);
    return VELA_OK;
}

static VelaWinSlot *find_window_locked(VelaHostState *host, uint64_t window_id) {
    for (uint32_t i = 0; i < VELA_MAX_WINDOWS; i++) {
        if (host->windows[i].active && host->windows[i].window_id == window_id) {
            return &host->windows[i];
        }
    }
    return NULL;
}

static uint64_t register_pending_locked(VelaHostState *host, uint64_t window_id, uint64_t nav_gen,
                                        int32_t is_resource, void *retained_obj) {
    for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
        if (host->pending[i].request_id == 0) {
            uint64_t rid = host->next_request_id++;
            host->pending[i].request_id = rid;
            host->pending[i].window_id = window_id;
            host->pending[i].nav_gen = nav_gen;
            host->pending[i].is_resource = is_resource;
            host->pending[i].retained_handler = retained_obj;
            return rid;
        }
    }
    return 0;
}

static NSString *format_security_origin(WKSecurityOrigin *secOrigin) {
    if (secOrigin == nil) {
        return @"";
    }
    NSString *proto = secOrigin.protocol ?: @"";
    NSString *host = secOrigin.host ?: @"";
    if (proto.length == 0) {
        return @"null";
    }
    if (secOrigin.port != 0) {
        return [NSString stringWithFormat:@"%@://%@:%ld", proto, host, (long)secOrigin.port];
    }
    return [NSString stringWithFormat:@"%@://%@", proto, host];
}

@interface VelaWindowDelegateBridge : NSObject <NSWindowDelegate, WKNavigationDelegate, WKURLSchemeHandler, WKScriptMessageHandlerWithReply>
@property (nonatomic, assign) VelaHostState *host;
@property (nonatomic, assign) uint64_t windowId;
@end

@implementation VelaWindowDelegateBridge

- (BOOL)windowShouldClose:(NSWindow *)sender {
    (void)sender;
    if (self.host != NULL && !self.host->closed) {
        pthread_mutex_lock(&self.host->lock);
        VelaWinSlot *slot = find_window_locked(self.host, self.windowId);
        uint64_t ng = slot ? slot->nav_gen : 0;
        pthread_mutex_unlock(&self.host->lock);
        push_event(self.host, VELA_EVENT_WINDOW_CLOSE_REQUESTED, self.windowId, 0, ng, 1, "", "");
    }
    return NO; /* Nox lifecycle decides close-veto and destroys via vela_window_destroy. */
}

- (void)webView:(WKWebView *)webView decidePolicyForNavigationAction:(WKNavigationAction *)navigationAction
    decisionHandler:(void (^)(WKNavigationActionPolicy))decisionHandler {
    (void)webView;
    NSURL *url = navigationAction.request.URL;
    NSString *scheme = url.scheme ?: @"";
    if ([scheme isEqualToString:@"vela"] || [scheme isEqualToString:@"about"]) {
        if ([scheme isEqualToString:@"vela"] && navigationAction.targetFrame.isMainFrame) {
            if (self.host != NULL && !self.host->closed) {
                pthread_mutex_lock(&self.host->lock);
                VelaWinSlot *slot = find_window_locked(self.host, self.windowId);
                if (slot != NULL) {
                    slot->nav_gen += 1;
                }
                pthread_mutex_unlock(&self.host->lock);
            }
        }
        decisionHandler(WKNavigationActionPolicyAllow);
        return;
    }
    /* Fail closed on external or file:// navigation. */
    decisionHandler(WKNavigationActionPolicyCancel);
}

- (void)webView:(WKWebView *)webView didCommitNavigation:(WKNavigation *)navigation {
    (void)navigation;
    if (self.host == NULL || self.host->closed) {
        return;
    }
    pthread_mutex_lock(&self.host->lock);
    VelaWinSlot *slot = find_window_locked(self.host, self.windowId);
    uint64_t ng = slot ? slot->nav_gen : 0;
    pthread_mutex_unlock(&self.host->lock);
    NSString *urlStr = webView.URL.absoluteString ?: @"";
    push_event(self.host, VELA_EVENT_NAV_COMMITTED, self.windowId, 0, ng, 1, urlStr.UTF8String, "");
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView {
    (void)webView;
    if (self.host == NULL || self.host->closed) {
        return;
    }
    pthread_mutex_lock(&self.host->lock);
    VelaWinSlot *slot = find_window_locked(self.host, self.windowId);
    uint64_t ng = slot ? slot->nav_gen : 0;
    pthread_mutex_unlock(&self.host->lock);
    push_event(self.host, VELA_EVENT_RENDERER_CRASHED, self.windowId, 0, ng, 1, "", "WebContent process terminated");
}

- (void)webView:(WKWebView *)webView startURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    (void)webView;
    if (self.host == NULL || self.host->closed) {
        return;
    }
    pthread_mutex_lock(&self.host->lock);
    VelaWinSlot *slot = find_window_locked(self.host, self.windowId);
    uint64_t ng = slot ? slot->nav_gen : 0;
    void *retained = (void *)CFBridgingRetain(urlSchemeTask);
    uint64_t rid = register_pending_locked(self.host, self.windowId, ng, 1, retained);
    pthread_mutex_unlock(&self.host->lock);
    if (rid == 0) {
        CFRelease(retained);
        return;
    }
    NSString *path = urlSchemeTask.request.URL.path ?: @"/";
    if (path.length == 0) {
        path = @"/";
    }
    NSString *origin = [NSString stringWithFormat:@"%@://%@",
                        urlSchemeTask.request.URL.scheme ?: @"",
                        urlSchemeTask.request.URL.host ?: @""];
    push_event(self.host, VELA_EVENT_RESOURCE_REQUEST, self.windowId, rid, ng, 1, origin.UTF8String, path.UTF8String);
}

- (void)webView:(WKWebView *)webView stopURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    if (self.host == NULL) {
        return;
    }
    pthread_mutex_lock(&self.host->lock);
    for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
        if (self.host->pending[i].request_id != 0 &&
            self.host->pending[i].is_resource &&
            self.host->pending[i].retained_handler == (__bridge void *)urlSchemeTask) {
            CFRelease(self.host->pending[i].retained_handler);
            memset(&self.host->pending[i], 0, sizeof(self.host->pending[i]));
            break;
        }
    }
    pthread_mutex_unlock(&self.host->lock);
    (void)webView;
}

- (void)userContentController:(WKUserContentController *)userContentController
      didReceiveScriptMessage:(WKScriptMessage *)message
                 replyHandler:(void (^)(id _Nullable reply, NSString * _Nullable errorMessage))replyHandler {
    (void)userContentController;
    if (self.host == NULL || self.host->closed) {
        replyHandler(nil, @"host closed");
        return;
    }
    NSString *bodyStr = nil;
    if ([message.body isKindOfClass:[NSString class]]) {
        bodyStr = (NSString *)message.body;
    } else {
        replyHandler(nil, @"wire payload must be UTF-8 string");
        return;
    }
    int32_t isMain = message.frameInfo.isMainFrame ? 1 : 0;
    NSString *originStr = format_security_origin(message.frameInfo.securityOrigin);

    pthread_mutex_lock(&self.host->lock);
    VelaWinSlot *slot = find_window_locked(self.host, self.windowId);
    uint64_t ng = slot ? slot->nav_gen : 0;
    id copiedBlock = [replyHandler copy];
    void *retained = (void *)CFBridgingRetain(copiedBlock);
    uint64_t rid = register_pending_locked(self.host, self.windowId, ng, 0, retained);
    pthread_mutex_unlock(&self.host->lock);

    if (rid == 0) {
        CFRelease(retained);
        replyHandler(nil, @"pending request table full");
        return;
    }
    int32_t qres = push_event(self.host, VELA_EVENT_IPC_MESSAGE, self.windowId, rid, ng, isMain,
                              originStr.UTF8String, bodyStr.UTF8String);
    if (qres != VELA_OK) {
        pthread_mutex_lock(&self.host->lock);
        for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
            if (self.host->pending[i].request_id == rid) {
                CFRelease(self.host->pending[i].retained_handler);
                memset(&self.host->pending[i], 0, sizeof(self.host->pending[i]));
                break;
            }
        }
        pthread_mutex_unlock(&self.host->lock);
        replyHandler(nil, @"event queue full");
    }
}

@end

uint32_t vela_platform_abi_version(void) {
    return VELA_PLATFORM_ABI_VERSION;
}

uint32_t vela_platform_probe_capabilities_u32(void) {
    uint32_t flags = VELA_CAP_CUSTOM_SCHEME |
                     VELA_CAP_SCRIPT_MESSAGE_REPLY |
                     VELA_CAP_CONTENT_WORLDS |
                     VELA_CAP_VIBRANCY |
                     VELA_CAP_CUSTOM_CHROME |
                     VELA_CAP_MULTI_WINDOW |
                     VELA_CAP_HI_DPI;
    if (NSClassFromString(@"NSStatusBar") != Nil) {
        flags |= VELA_CAP_TRAY;
    }
    return flags;
}

int32_t vela_platform_probe_capabilities(uint32_t *out_flags) {
    if (out_flags == NULL) {
        set_err(VELA_ERR_INVALID_ARG, "out_flags must not be NULL");
        return VELA_ERR_INVALID_ARG;
    }
    *out_flags = vela_platform_probe_capabilities_u32();
    set_err(VELA_OK, "");
    return VELA_OK;
}

int32_t vela_last_error_code(void) {
    return g_last_err_code;
}

const char *vela_last_error_message(void) {
    return g_last_err_msg;
}

uint64_t vela_platform_create(uint32_t expected_abi_version) {
    if (expected_abi_version != VELA_PLATFORM_ABI_VERSION) {
        set_err(VELA_ERR_ABI_MISMATCH, "ABI version mismatch");
        return 0;
    }
    pthread_mutex_lock(&g_host_lock);
    if (g_host_singleton != NULL && !g_host_singleton->closed) {
        pthread_mutex_unlock(&g_host_lock);
        set_err(VELA_ERR_PLATFORM, "host platform already active");
        return 0;
    }
    VelaHostState *host = (VelaHostState *)calloc(1, sizeof(VelaHostState));
    if (host == NULL) {
        pthread_mutex_unlock(&g_host_lock);
        set_err(VELA_ERR_PLATFORM, "out of memory allocating host state");
        return 0;
    }
    host->magic = VELA_HOST_MAGIC;
    host->handle_id = g_next_host_id++;
    host->next_window_id = 1;
    host->next_request_id = 1;
    pthread_mutex_init(&host->lock, NULL);

    if (g_host_singleton != NULL) {
        free(g_host_singleton);
    }
    g_host_singleton = host;
    uint64_t handle = host->handle_id;
    pthread_mutex_unlock(&g_host_lock);

    set_err(VELA_OK, "");
    return handle;
}

static void destroy_window_slot_locked(VelaHostState *host, VelaWinSlot *slot) {
    if (!slot->active) {
        return;
    }
    uint64_t wid = slot->window_id;
    slot->active = 0;

    for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
        if (host->pending[i].request_id != 0 && host->pending[i].window_id == wid) {
            if (host->pending[i].retained_handler != NULL) {
                if (!host->pending[i].is_resource) {
                    void (^cb)(id, NSString *) = (__bridge void (^)(id, NSString *))host->pending[i].retained_handler;
                    cb(nil, @"window destroyed");
                }
                CFRelease(host->pending[i].retained_handler);
            }
            memset(&host->pending[i], 0, sizeof(host->pending[i]));
        }
    }

    if (slot->wk_webview != NULL) {
        WKWebView *wv = (__bridge_transfer WKWebView *)slot->wk_webview;
        [wv.configuration.userContentController removeScriptMessageHandlerForName:@"vela"];
        wv.navigationDelegate = nil;
        slot->wk_webview = NULL;
    }
    if (slot->ns_window != NULL) {
        NSWindow *win = (__bridge_transfer NSWindow *)slot->ns_window;
        win.delegate = nil;
        [win orderOut:nil];
        [win close];
        slot->ns_window = NULL;
    }
    if (slot->delegate_bridge != NULL) {
        VelaWindowDelegateBridge *br = (__bridge_transfer VelaWindowDelegateBridge *)slot->delegate_bridge;
        br.host = NULL;
        slot->delegate_bridge = NULL;
    }
}

int32_t vela_platform_destroy(uint64_t host_handle) {
    if (host_handle == 0) {
        set_err(VELA_ERR_INVALID_HANDLE, "invalid host handle 0");
        return VELA_ERR_INVALID_HANDLE;
    }
    pthread_mutex_lock(&g_host_lock);
    VelaHostState *host = g_host_singleton;
    if (host == NULL || host->magic != VELA_HOST_MAGIC || host->handle_id != host_handle) {
        pthread_mutex_unlock(&g_host_lock);
        set_err(VELA_ERR_INVALID_HANDLE, "unknown host handle");
        return VELA_ERR_INVALID_HANDLE;
    }
    if (host->closed) {
        pthread_mutex_unlock(&g_host_lock);
        set_err(VELA_OK, "");
        return VELA_OK; /* Idempotent cleanup. */
    }
    host->closed = 1;
    pthread_mutex_unlock(&g_host_lock);

    pthread_mutex_lock(&host->lock);
    for (uint32_t i = 0; i < VELA_MAX_WINDOWS; i++) {
        if (host->windows[i].active) {
            destroy_window_slot_locked(host, &host->windows[i]);
        }
    }
    while (host->q_count > 0) {
        free_queued_event(&host->queue[host->q_head]);
        host->q_head = (host->q_head + 1u) % VELA_EVENT_QUEUE_CAP;
        host->q_count -= 1u;
    }
    if (host->has_current) {
        free_queued_event(&host->current_event);
        host->has_current = 0;
    }
    pthread_mutex_unlock(&host->lock);

    set_err(VELA_OK, "");
    return VELA_OK;
}

uint64_t vela_window_create(uint64_t host_handle, const char *title, int32_t width, int32_t height, uint32_t flags) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        set_err(VELA_ERR_INVALID_HANDLE, "invalid host handle");
        return 0;
    }
    if (![NSThread isMainThread]) {
        set_err(VELA_ERR_NOT_MAIN_THREAD, "vela_window_create requires main thread");
        return 0;
    }
    if (width <= 0 || height <= 0) {
        set_err(VELA_ERR_INVALID_ARG, "window dimensions must be positive");
        return 0;
    }

    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

        pthread_mutex_lock(&host->lock);
        VelaWinSlot *slot = NULL;
        for (uint32_t i = 0; i < VELA_MAX_WINDOWS; i++) {
            if (!host->windows[i].active) {
                slot = &host->windows[i];
                break;
            }
        }
        if (slot == NULL) {
            pthread_mutex_unlock(&host->lock);
            set_err(VELA_ERR_PLATFORM, "max windows reached");
            return 0;
        }
        uint64_t wid = host->next_window_id++;
        slot->window_id = wid;
        slot->nav_gen = 1;
        slot->active = 1;
        pthread_mutex_unlock(&host->lock);

        VelaWindowDelegateBridge *bridge = [[VelaWindowDelegateBridge alloc] init];
        bridge.host = host;
        bridge.windowId = wid;

        WKWebViewConfiguration *cfg = [[WKWebViewConfiguration alloc] init];
        [cfg setURLSchemeHandler:bridge forURLScheme:@"vela"];
        [cfg.userContentController addScriptMessageHandlerWithReply:bridge contentWorld:WKContentWorld.pageWorld name:@"vela"];

        NSUInteger style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable;
        if (flags & VELA_WIN_RESIZABLE) {
            style |= NSWindowStyleMaskResizable;
        }
        if (flags & VELA_WIN_CUSTOM_CHROME) {
            style |= NSWindowStyleMaskFullSizeContentView;
        }

        NSRect rect = NSMakeRect(0, 0, (CGFloat)width, (CGFloat)height);
        NSWindow *win = [[NSWindow alloc] initWithContentRect:rect
                                                    styleMask:style
                                                      backing:NSBackingStoreBuffered
                                                        defer:NO];
        [win setReleasedWhenClosed:NO];
        [win setTitle:[NSString stringWithUTF8String:(title != NULL ? title : "Vela")]];
        [win center];
        win.delegate = bridge;

        WKWebView *wv = [[WKWebView alloc] initWithFrame:rect configuration:cfg];
        wv.navigationDelegate = bridge;
        [win setContentView:wv];
        if (!(flags & VELA_WIN_HIDDEN)) {
            [win makeKeyAndOrderFront:nil];
            [NSApp activateIgnoringOtherApps:YES];
        }

        pthread_mutex_lock(&host->lock);
        slot->delegate_bridge = (void *)CFBridgingRetain(bridge);
        slot->ns_window = (void *)CFBridgingRetain(win);
        slot->wk_webview = (void *)CFBridgingRetain(wv);
        pthread_mutex_unlock(&host->lock);

        set_err(VELA_OK, "");
        return wid;
    }
}

int32_t vela_window_destroy(uint64_t host_handle, uint64_t window_id) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        set_err(VELA_ERR_INVALID_HANDLE, "invalid host handle");
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        set_err(VELA_ERR_NOT_MAIN_THREAD, "vela_window_destroy requires main thread");
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    @autoreleasepool {
        pthread_mutex_lock(&host->lock);
        VelaWinSlot *slot = find_window_locked(host, window_id);
        if (slot == NULL) {
            pthread_mutex_unlock(&host->lock);
            set_err(VELA_ERR_INVALID_HANDLE, "unknown window handle");
            return VELA_ERR_INVALID_HANDLE;
        }
        destroy_window_slot_locked(host, slot);
        pthread_mutex_unlock(&host->lock);
    }
    set_err(VELA_OK, "");
    return VELA_OK;
}

int32_t vela_window_set_title(uint64_t host_handle, uint64_t window_id, const char *title) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    if (title == NULL) {
        return VELA_ERR_INVALID_ARG;
    }
    @autoreleasepool {
        pthread_mutex_lock(&host->lock);
        VelaWinSlot *slot = find_window_locked(host, window_id);
        NSWindow *win = (slot && slot->ns_window) ? (__bridge NSWindow *)slot->ns_window : nil;
        pthread_mutex_unlock(&host->lock);
        if (win == nil) {
            return VELA_ERR_INVALID_HANDLE;
        }
        [win setTitle:[NSString stringWithUTF8String:title]];
    }
    return VELA_OK;
}

int32_t vela_window_set_bounds(uint64_t host_handle, uint64_t window_id, int32_t x, int32_t y, int32_t w, int32_t h) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    if (w <= 0 || h <= 0) {
        return VELA_ERR_INVALID_ARG;
    }
    @autoreleasepool {
        pthread_mutex_lock(&host->lock);
        VelaWinSlot *slot = find_window_locked(host, window_id);
        NSWindow *win = (slot && slot->ns_window) ? (__bridge NSWindow *)slot->ns_window : nil;
        pthread_mutex_unlock(&host->lock);
        if (win == nil) {
            return VELA_ERR_INVALID_HANDLE;
        }
        [win setFrame:NSMakeRect((CGFloat)x, (CGFloat)y, (CGFloat)w, (CGFloat)h) display:YES];
    }
    return VELA_OK;
}

uint64_t vela_window_nav_generation(uint64_t host_handle, uint64_t window_id) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return 0;
    }
    pthread_mutex_lock(&host->lock);
    VelaWinSlot *slot = find_window_locked(host, window_id);
    uint64_t ng = slot ? slot->nav_gen : 0;
    pthread_mutex_unlock(&host->lock);
    return ng;
}

int32_t vela_webview_load_url(uint64_t host_handle, uint64_t window_id, const char *url) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    if (url == NULL) {
        return VELA_ERR_INVALID_ARG;
    }
    @autoreleasepool {
        pthread_mutex_lock(&host->lock);
        VelaWinSlot *slot = find_window_locked(host, window_id);
        WKWebView *wv = (slot && slot->wk_webview) ? (__bridge WKWebView *)slot->wk_webview : nil;
        pthread_mutex_unlock(&host->lock);
        if (wv == nil) {
            return VELA_ERR_INVALID_HANDLE;
        }
        NSURL *nsurl = [NSURL URLWithString:[NSString stringWithUTF8String:url]];
        if (nsurl == nil) {
            return VELA_ERR_INVALID_ARG;
        }
        [wv loadRequest:[NSURLRequest requestWithURL:nsurl]];
    }
    return VELA_OK;
}

int32_t vela_webview_eval_bridge_event(uint64_t host_handle, uint64_t window_id, uint64_t expected_nav_gen, const char *json_payload) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    if (json_payload == NULL) {
        return VELA_ERR_INVALID_ARG;
    }
    @autoreleasepool {
        pthread_mutex_lock(&host->lock);
        VelaWinSlot *slot = find_window_locked(host, window_id);
        if (slot == NULL || slot->wk_webview == NULL) {
            pthread_mutex_unlock(&host->lock);
            return VELA_ERR_INVALID_HANDLE;
        }
        if (slot->nav_gen != expected_nav_gen) {
            pthread_mutex_unlock(&host->lock);
            return VELA_ERR_STALE_GENERATION;
        }
        WKWebView *wv = (__bridge WKWebView *)slot->wk_webview;
        pthread_mutex_unlock(&host->lock);

        /* Pass payload as structured argument via callAsyncJavaScript; never interpolate into code. */
        NSString *payloadStr = [NSString stringWithUTF8String:json_payload];
        [wv callAsyncJavaScript:@"if (window.__vela_dispatch_event) { window.__vela_dispatch_event(payload); }"
                      arguments:@{@"payload": payloadStr ?: @""}
                        inFrame:nil
                 inContentWorld:WKContentWorld.pageWorld
              completionHandler:nil];
    }
    return VELA_OK;
}

int32_t vela_webview_message_reply(uint64_t host_handle, uint64_t request_id, uint64_t expected_nav_gen, const char *json_reply) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    if (json_reply == NULL) {
        return VELA_ERR_INVALID_ARG;
    }
    @autoreleasepool {
        pthread_mutex_lock(&host->lock);
        VelaPendingReq *req = NULL;
        for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
            if (host->pending[i].request_id == request_id && !host->pending[i].is_resource) {
                req = &host->pending[i];
                break;
            }
        }
        if (req == NULL) {
            pthread_mutex_unlock(&host->lock);
            return VELA_ERR_INVALID_HANDLE;
        }
        VelaWinSlot *slot = find_window_locked(host, req->window_id);
        uint64_t current_ng = slot ? slot->nav_gen : 0;
        void *retained = req->retained_handler;
        memset(req, 0, sizeof(*req));
        pthread_mutex_unlock(&host->lock);

        void (^cb)(id, NSString *) = (__bridge_transfer void (^)(id, NSString *))retained;
        if (current_ng != expected_nav_gen) {
            cb(nil, @"stale navigation generation");
            return VELA_ERR_STALE_GENERATION;
        }
        cb([NSString stringWithUTF8String:json_reply], nil);
    }
    return VELA_OK;
}

int32_t vela_webview_resource_reply(uint64_t host_handle, uint64_t request_id, int32_t status_code,
                                    const char *mime_type, const char *csp_header, const uint8_t *body, uint64_t body_len) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    @autoreleasepool {
        pthread_mutex_lock(&host->lock);
        VelaPendingReq *req = NULL;
        for (uint32_t i = 0; i < VELA_MAX_PENDING_REQS; i++) {
            if (host->pending[i].request_id == request_id && host->pending[i].is_resource) {
                req = &host->pending[i];
                break;
            }
        }
        if (req == NULL) {
            pthread_mutex_unlock(&host->lock);
            return VELA_ERR_INVALID_HANDLE;
        }
        void *retained = req->retained_handler;
        memset(req, 0, sizeof(*req));
        pthread_mutex_unlock(&host->lock);

        id<WKURLSchemeTask> task = (__bridge_transfer id<WKURLSchemeTask>)retained;
        NSMutableDictionary *headers = [NSMutableDictionary dictionary];
        if (mime_type != NULL && mime_type[0] != '\0') {
            headers[@"Content-Type"] = [NSString stringWithUTF8String:mime_type];
        } else {
            headers[@"Content-Type"] = @"application/octet-stream";
        }
        headers[@"X-Content-Type-Options"] = @"nosniff";
        if (csp_header != NULL && csp_header[0] != '\0') {
            headers[@"Content-Security-Policy"] = [NSString stringWithUTF8String:csp_header];
        }
        headers[@"Content-Length"] = [NSString stringWithFormat:@"%llu", (unsigned long long)body_len];

        NSHTTPURLResponse *resp = [[NSHTTPURLResponse alloc] initWithURL:task.request.URL
                                                              statusCode:(NSInteger)status_code
                                                             HTTPVersion:@"HTTP/1.1"
                                                            headerFields:headers];
        NSData *data = (body != NULL && body_len > 0)
            ? [NSData dataWithBytes:body length:(NSUInteger)body_len]
            : [NSData data];
        [task didReceiveResponse:resp];
        [task didReceiveData:data];
        [task didFinish];
    }
    return VELA_OK;
}

int32_t vela_platform_pump_once(uint64_t host_handle, int32_t timeout_ms) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    if (![NSThread isMainThread]) {
        return VELA_ERR_NOT_MAIN_THREAD;
    }
    @autoreleasepool {
        NSDate *until = (timeout_ms > 0)
            ? [NSDate dateWithTimeIntervalSinceNow:((double)timeout_ms / 1000.0)]
            : [NSDate distantPast];
        NSEvent *ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                         untilDate:until
                                            inMode:NSDefaultRunLoopMode
                                           dequeue:YES];
        if (ev != nil) {
            [NSApp sendEvent:ev];
            [NSApp updateWindows];
        }
    }
    return VELA_OK;
}

int32_t vela_platform_poll_event(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return 0;
    }
    pthread_mutex_lock(&host->lock);
    if (host->has_current) {
        free_queued_event(&host->current_event);
        host->has_current = 0;
    }
    if (host->q_count == 0) {
        pthread_mutex_unlock(&host->lock);
        return 0;
    }
    host->current_event = host->queue[host->q_head];
    memset(&host->queue[host->q_head], 0, sizeof(VelaQueuedEvent));
    host->q_head = (host->q_head + 1u) % VELA_EVENT_QUEUE_CAP;
    host->q_count -= 1u;
    host->has_current = 1;
    pthread_mutex_unlock(&host->lock);
    return 1;
}

int32_t vela_event_kind(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL || !host->has_current) {
        return VELA_EVENT_NONE;
    }
    return host->current_event.kind;
}

uint64_t vela_event_window_id(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL || !host->has_current) {
        return 0;
    }
    return host->current_event.window_id;
}

uint64_t vela_event_request_id(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL || !host->has_current) {
        return 0;
    }
    return host->current_event.request_id;
}

uint64_t vela_event_nav_gen(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL || !host->has_current) {
        return 0;
    }
    return host->current_event.nav_gen;
}

int32_t vela_event_is_main_frame(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL || !host->has_current) {
        return 0;
    }
    return host->current_event.is_main_frame;
}

const char *vela_event_origin(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL || !host->has_current || host->current_event.origin == NULL) {
        return "";
    }
    return host->current_event.origin;
}

const char *vela_event_payload(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL || !host->has_current || host->current_event.payload == NULL) {
        return "";
    }
    return host->current_event.payload;
}

int32_t vela_event_ack(uint64_t host_handle) {
    VelaHostState *host = lookup_host(host_handle);
    if (host == NULL) {
        return VELA_ERR_INVALID_HANDLE;
    }
    pthread_mutex_lock(&host->lock);
    if (host->has_current) {
        free_queued_event(&host->current_event);
        host->has_current = 0;
    }
    pthread_mutex_unlock(&host->lock);
    return VELA_OK;
}
