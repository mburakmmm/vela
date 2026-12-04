# ADR-0006: Native Shim Minimization and Nox Source Ratio Accounting

- Status: Proposed (P5 Review)
- Date: 2026-12-04

## Context

`AGENTS.md §3` sets a 1.0 target of `>= 95%` first-party executable source lines written in Nox (`>= 98%` stretch), while prohibiting artificial code inflation, moving generated/test code into the numerator, or weakening platform safety/ABI boundaries.

In P0–P4, `native/macos/vela_macos.m` (931 lines) + `native/include/vela_platform.h` (105 lines) accounted for 916 non-comment executable lines, bringing the P5 production Nox ratio to `79.97%` (`4233 / 5293` LOC).

## Actions Taken in P5

1. Refactored and tightened `native/macos/vela_macos.m` from `931` total lines down to `517` lines (`550` total executable LOC across `native/`, a `40.0%` reduction from `916`), while adding `VELA_WIN_EPHEMERAL_PROFILE` (`[WKWebsiteDataStore nonPersistentDataStore]`), `vela_webview_resource_reply_file`, and instant main-runloop wakeup (`NSEventTypeApplicationDefined`).
2. Production Nox source ratio increased to **`86.00%`** (`4265 / 4959` LOC; all hand-written executable source ratio **`87.36%`**).
3. Re-verified `-Wall -Wextra -Werror -fobjc-arc` and ASan/UBSan (`./build/vela_abi_test`) after reduction with zero warnings and zero regressions.

## Remaining Floor & Path to >=95%

- Objective-C AppKit/WebKit delegation (`NSWindowDelegate`, `WKNavigationDelegate`, `WKURLSchemeHandler`, `WKScriptMessageHandlerWithReply`), C ABI handle tables, and ARC bridging impose an irreducible native leaf floor (~350–450 executable LOC per desktop backend).
- As P3/P4 OS service adapters, P5 updater staging/recovery, and P6 tooling/tests expand in `.nox`, the Nox share increases naturally without artificial inflation.
- If multiple native platform shims (macOS + Windows + Linux) keep the combined native LOC above 5% at 1.0, `AGENTS.md §3` requires an explicit owner-approved ratio exception ADR rather than degrading ABI safety.
