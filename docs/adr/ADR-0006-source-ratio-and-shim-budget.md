# ADR-0006: Native Shim Minimization and Nox Source Ratio Accounting

- Status: Proposed (P5 Review)
- Date: 2026-12-04

## Context

`AGENTS.md §3` sets a 1.0 target of `>= 95%` first-party executable source lines written in Nox (`>= 98%` stretch), while prohibiting artificial code inflation, moving generated/test code into the numerator, or weakening platform safety/ABI boundaries.

In P0–P4, `native/macos/vela_macos.m` (931 lines) + `native/include/vela_platform.h` (105 lines) accounted for 916 non-comment executable lines, bringing the P5 production Nox ratio to `79.97%` (`4233 / 5293` LOC).

## Actions Taken in P5

1. Refactored and tightened `native/macos/vela_macos.m` from `931` total lines down to `517` lines (`550` total executable LOC across `native/`, a `40.0%` reduction from `916`), while adding `VELA_WIN_EPHEMERAL_PROFILE` (`[WKWebsiteDataStore nonPersistentDataStore]`), `vela_webview_resource_reply_file`, and instant main-runloop wakeup (`NSEventTypeApplicationDefined`).
2. Production Nox source ratio on the macOS-only baseline reached **`86.00%`** (`4265 / 4959` LOC; **`86.60%`** after adding the release gate).
3. After adding Linux (`native/linux/vela_linux.c`, GTK3 + WebKitGTK 4.1) and Windows (`native/windows/vela_windows.cpp`, Win32 + WebView2) leaf shims so all three desktop OSes compile against `vela_platform.h`, combined 3-OS production Nox ratio is **`~69.3%`** (`~75.1%` all hand-written executable source, measured via `./build/vela measure-source --json`). Because every shipping app compiles only **one** OS shim (`macOS` OR `Windows` OR `Linux`) alongside **all** shared Nox core/service code, per-target Nox source ratio stays in the **~86%–90%** range rather than 69%.
4. Re-verified `-Wall -Wextra -Werror -fobjc-arc` and ASan/UBSan (`./build/vela_abi_test`) after reduction with zero warnings and zero regressions.

## Remaining Floor & Path to >=95%

- Objective-C AppKit/WebKit delegation (`NSWindowDelegate`, `WKNavigationDelegate`, `WKURLSchemeHandler`, `WKScriptMessageHandlerWithReply`), Win32/WebView2 COM handlers, GTK3/WebKitGTK callbacks, and C ABI handle tables impose an irreducible native leaf floor (~400–550 executable LOC per OS backend).
- **Important principle (`AGENTS.md §3`)**: We retain `>= 95%` as the aspirational Nox target while explicitly **rejecting** unsafe `lowlevel` hacks or moving business logic around solely to inflate LOC counts. Keeping 100% of app lifecycle, security policy, IPC, streaming, packaging, and CLI logic in Nox is the non-negotiable invariant; any final 1.0 gap across three combined native backends will remain documented under this ADR pending owner sign-off.
