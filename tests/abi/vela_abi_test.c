/*
 * C ABI Conformance & Sanitizer Test (tests/abi/vela_abi_test.c)
 */
#include "vela_platform.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    /* 1. ABI version check */
    assert(vela_platform_abi_version() == VELA_PLATFORM_ABI_VERSION);

    /* 2. Capability probe & NULL arg handling */
    uint32_t caps = 0;
    assert(vela_platform_probe_capabilities(NULL) == VELA_ERR_INVALID_ARG);
    assert(vela_last_error_code() == VELA_ERR_INVALID_ARG);
    assert(vela_platform_probe_capabilities(&caps) == VELA_OK);
    assert((caps & VELA_CAP_CUSTOM_SCHEME) != 0);
    assert((caps & VELA_CAP_SCRIPT_MESSAGE_REPLY) != 0);
    assert(vela_platform_probe_capabilities_u32() == caps);

    /* 3. ABI mismatch rejected */
    assert(vela_platform_create(999u) == 0);
    assert(vela_last_error_code() == VELA_ERR_ABI_MISMATCH);

    /* 4. Host create / invalid handle / idempotent destroy */
    uint64_t host = vela_platform_create(VELA_PLATFORM_ABI_VERSION);
    assert(host != 0);

    /* Creating a second simultaneous host fails cleanly */
    assert(vela_platform_create(VELA_PLATFORM_ABI_VERSION) == 0);

    /* Invalid window handles fail cleanly */
    assert(vela_window_destroy(host, 999999ULL) == VELA_ERR_INVALID_HANDLE);
    assert(vela_window_set_title(host, 999999ULL, "x") == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_snapshot_png(host, 999999ULL, "/tmp/nope.png") == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_snapshot_png(host, 1ULL, "") == VELA_ERR_INVALID_ARG);
    assert(vela_window_nav_generation(host, 999999ULL) == 0);
    assert(vela_platform_poll_event(host) == 0);
    assert(vela_event_kind(host) == VELA_EVENT_NONE);
    assert(vela_platform_wake(0) == VELA_ERR_INVALID_HANDLE);
    assert(vela_platform_wake(host) == VELA_OK);

    /* Clipboard & dialog leaf ABI validation (invalid handle / NULL arg without UI modal) */
    assert(vela_clipboard_set_text(0, "x") == VELA_ERR_INVALID_HANDLE);
    assert(vela_clipboard_set_text(host, NULL) == VELA_ERR_INVALID_ARG);
    assert(strcmp(vela_clipboard_get_text(0), "") == 0);
    assert(vela_last_error_code() == VELA_ERR_INVALID_HANDLE);
    assert(strcmp(vela_dialog_open_file(0, "Pick", 0), "") == 0);
    assert(strcmp(vela_dialog_save_file(0, "Save", "out.txt"), "") == 0);
    assert(vela_dialog_message_box(0, "T", "B", "info") == VELA_ERR_INVALID_HANDLE);

    /* Faz 1 window state, effects, and theme ABI checks */
    assert(vela_window_set_state(0, 1ULL, VELA_WIN_OP_MINIMIZE) == VELA_ERR_INVALID_HANDLE);
    assert(vela_window_set_state(host, 999999ULL, 999) == VELA_ERR_INVALID_ARG);
    assert(vela_window_set_state(host, 999999ULL, VELA_WIN_OP_MAXIMIZE) == VELA_ERR_INVALID_HANDLE);
    assert(vela_window_set_effect(0, 1ULL, VELA_EFFECT_NONE) == VELA_ERR_INVALID_HANDLE);
    assert(vela_window_set_effect(host, 999999ULL, 999) == VELA_ERR_INVALID_ARG || vela_window_set_effect(host, 999999ULL, 999) == VELA_ERR_INVALID_HANDLE);
    assert(vela_platform_system_theme(0) == -VELA_ERR_INVALID_HANDLE);
    int32_t theme = vela_platform_system_theme(host);
    assert(theme == 0 || theme == 1);

    /* Faz 1 webview zoom and navigation ABI checks */
    assert(vela_webview_set_zoom(0, 1ULL, 100) == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_set_zoom(host, 999999ULL, 10) == VELA_ERR_INVALID_ARG);
    assert(vela_webview_set_zoom(host, 999999ULL, 999) == VELA_ERR_INVALID_ARG);
    assert(vela_webview_set_zoom(host, 999999ULL, 125) == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_nav_action(0, 1ULL, VELA_WEBVIEW_NAV_RELOAD) == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_nav_action(host, 999999ULL, 0) == VELA_ERR_INVALID_ARG);
    assert(vela_webview_nav_action(host, 999999ULL, 99) == VELA_ERR_INVALID_ARG);
    assert(vela_webview_nav_action(host, 999999ULL, VELA_WEBVIEW_NAV_STOP) == VELA_ERR_INVALID_HANDLE);

    /* Faz 1 screen, menu, tray, drag-drop, data clear, print PDF ABI checks */
    assert(vela_webview_clear_data(0, 1ULL) == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_clear_data(host, 999999ULL) == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_print_pdf(0, 1ULL, "x.pdf") == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_print_pdf(host, 999999ULL, NULL) == VELA_ERR_INVALID_ARG);
    assert(vela_webview_print_pdf(host, 999999ULL, "x.pdf") == VELA_ERR_INVALID_HANDLE);
    assert(vela_window_set_drag_drop(0, 1ULL, 1) == VELA_ERR_INVALID_HANDLE);
    assert(vela_window_set_drag_drop(host, 999999ULL, 1) == VELA_ERR_INVALID_HANDLE);

    assert(strcmp(vela_screen_get_monitors_json(0), "[]") == 0);
    const char *mons = vela_screen_get_monitors_json(host);
    assert(mons && mons[0] == '[');
    const char *cpos = vela_screen_cursor_pos_json(host);
    assert(cpos && cpos[0] == '{');

    assert(vela_menu_set_app_menu(0, "") == VELA_ERR_INVALID_HANDLE);
    assert(strcmp(vela_dialog_open_folder(0, "t"), "") == 0);
    assert(vela_menu_set_app_menu(host, NULL) == VELA_ERR_INVALID_ARG);
    int32_t rc_menu = vela_menu_set_app_menu(host, "quit\tQuit Vela\tq\t1\n---\t\t\t0\n");
#ifdef __APPLE__
    assert(rc_menu == VELA_OK);
#else
    assert(rc_menu == VELA_OK || rc_menu == VELA_ERR_UNSUPPORTED);
#endif
    assert(vela_tray_set(0, 1, "x") == VELA_ERR_INVALID_HANDLE);
    int32_t rc_tray_on = vela_tray_set(host, 1, "Vela ABI Probe");
    int32_t rc_tray_off = vela_tray_set(host, 0, "");
#ifdef __APPLE__
    assert(rc_tray_on == VELA_OK);
    assert(rc_tray_off == VELA_OK);
#else
    assert(rc_tray_on == VELA_OK || rc_tray_on == VELA_ERR_UNSUPPORTED);
    assert(rc_tray_off == VELA_OK || rc_tray_off == VELA_ERR_UNSUPPORTED);
#endif

    /* Phase 2 deep-link and second-instance C ABI event checks */
    assert(vela_platform_emit_deep_link(0ULL, "vela://open/x") == VELA_ERR_INVALID_HANDLE);
    assert(vela_platform_emit_deep_link(host, "") == VELA_ERR_INVALID_ARG);
    assert(vela_platform_emit_deep_link(host, "velaapp://doc/42") == VELA_OK);
    assert(vela_platform_poll_event(host) == 1);
    assert(vela_event_kind(host) == VELA_EVENT_DEEP_LINK);
    assert(strcmp(vela_event_payload(host), "velaapp://doc/42") == 0);
    assert(vela_event_ack(host) == VELA_OK);

    assert(vela_platform_emit_second_instance(0ULL, "--focus") == VELA_ERR_INVALID_HANDLE);
    assert(vela_platform_emit_second_instance(host, "--open=main.nox") == VELA_OK);
    assert(vela_platform_poll_event(host) == 1);
    assert(vela_event_kind(host) == VELA_EVENT_SECOND_INSTANCE);
    assert(strcmp(vela_event_payload(host), "--open=main.nox") == 0);
    assert(vela_event_ack(host) == VELA_OK);

    /* Destroy & double-destroy idempotency */
    assert(vela_platform_destroy(host) == VELA_OK);
    assert(vela_platform_destroy(host) == VELA_OK);
    assert(vela_platform_destroy(0) == VELA_ERR_INVALID_HANDLE);

    /* Stale handle after destroy fails cleanly */
    /* Null-host / invalid-handle checks for v0.18.0 & v0.19.0 hooks */
    const char *bounds_zero = vela_window_get_bounds_json(0ULL, 1ULL);
    assert(bounds_zero != NULL);
    assert(vela_last_error_code() == VELA_ERR_INVALID_HANDLE);
    assert(vela_pty_spawn(0ULL, "/bin/sh", "", 80, 24) == 0ULL);
    assert(vela_pty_close(0ULL, 1ULL) == VELA_ERR_INVALID_HANDLE);
    assert(vela_window_start_drag(0ULL, 1ULL) == VELA_ERR_INVALID_HANDLE);
    assert(vela_webview_open_devtools(0ULL, 1ULL) == VELA_ERR_INVALID_HANDLE);
    assert(vela_menu_popup(0ULL, 1ULL, "") == VELA_ERR_INVALID_HANDLE);
    assert(vela_single_instance_try_lock(0ULL, "test") < 0);
    assert(vela_single_instance_unlock(0ULL) == VELA_ERR_INVALID_HANDLE);
    assert(vela_notification_send(0ULL, "t", "b", 0) == VELA_ERR_INVALID_HANDLE);
    assert(vela_keychain_has(0ULL, "s", "a") < 0);
    assert(vela_shortcut_unregister(0ULL, 1u) == VELA_ERR_INVALID_HANDLE);
    assert(vela_child_webview_attach(0ULL, 1ULL, 0, 0, 100, 100, "about:blank") == 0ULL);
    assert(vela_child_webview_set_bounds(0ULL, 1ULL, 0, 0, 100, 100) == VELA_ERR_INVALID_HANDLE);
    assert(vela_child_webview_detach(0ULL, 1ULL) == VELA_ERR_INVALID_HANDLE);

    assert(vela_window_destroy(host, 1ULL) == VELA_ERR_INVALID_HANDLE);

    printf("vela_abi_test: PASS (ABI v%u, caps=0x%x)\n", vela_platform_abi_version(), caps);
    return 0;
}
