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

    /* Destroy & double-destroy idempotency */
    assert(vela_platform_destroy(host) == VELA_OK);
    assert(vela_platform_destroy(host) == VELA_OK);
    assert(vela_platform_destroy(0) == VELA_ERR_INVALID_HANDLE);

    /* Stale handle after destroy fails cleanly */
    assert(vela_window_destroy(host, 1ULL) == VELA_ERR_INVALID_HANDLE);

    printf("vela_abi_test: PASS (ABI v%u, caps=0x%x)\n", vela_platform_abi_version(), caps);
    return 0;
}
