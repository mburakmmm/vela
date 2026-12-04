# ADR-0001: Versioned Platform C ABI and Leaf Native Shims

- Status: Proposed (P0 Baseline)
- Date: 2026-12-04

## Context

Vela must bind to OS-native WebView and windowing APIs (`WKWebView`/AppKit on macOS, `WebView2`/Win32 on Windows, `WebKitGTK`/GTK on Linux) while keeping 100% of application logic, IPC routing, policy enforcement, and state machines in Nox (`.nox`). Direct Nox FFI cannot express Objective-C classes/blocks, COM vtables, or ARC lifetimes without a thin C ABI leaf layer, and private Nox runtime internals (ARC headers, object layouts) are prohibited across the boundary.

## Decision

1. Define a versioned, fixed-width C ABI in `native/include/vela_platform.h` (`VELA_PLATFORM_ABI_VERSION = 1`).
2. Use opaque `uint64_t` handles (`0` invalid), scalar return codes (`int32_t`), explicit `ptr` + `uint64_t` byte lengths, and `vela_last_error_code()` / `vela_last_error_message()` for rich error retrieval without complex out-structs across Nox FFI.
3. Native leaf shims (`native/macos/vela_macos.m`, future `native/windows/`, `native/linux/`) implement ONLY OS window/WebView creation, URL loading, resource response, script message capture, and event queuing. Zero permission, JSON parsing, IPC routing, or business logic may exist in native shims.
4. On macOS, compile `native/macos/vela_macos.m` into a shared library (`build/libvela_macos.dylib`) linked with `-framework Cocoa -framework WebKit -fobjc-arc` and bind from Nox via `extern def ... from "build/libvela_macos.dylib"`.
5. Every native handle uses monotonic generation tracking and idempotent once-only cleanup; foreign-thread OS callbacks never enter Nox ARC state directly.

## Consequences

- Clean, auditable C boundary testable independently via `clang -fsanitize=address,undefined`.
- Platform shims stay tiny (<350 LOC on macOS) and replaceable without touching Nox core.
- Requires shipping/loading the leaf native library alongside or statically linked into the host bundle when packaging (evaluated further in P4).
