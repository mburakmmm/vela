# Vela Engineering Status & Evidence Log

> Governed by [`AGENTS.md`](../AGENTS.md) and [`todo.md`](../todo.md).
>
> Only verified commands and observed outputs are recorded here. Unrun targets or skipped environments are explicitly marked `NOT VERIFIED`.

## Current Phase Summary

- **Completed in this milestone**: P0 (Feasibility / Architecture on macOS arm64) and P1 (Native Core / Secure Minimum on macOS arm64)
- **Next Planned Phase**: P2 (Developer Platform and Typed IPC — streaming, bindings codegen, async tasks, `vela new/dev/bindings/build`)
- **Host Environment**: macOS 27.2.1 (`arm64-apple-darwin27.2.0`), `noxc 2.2.183`, Apple clang 21.0.0
- **Unverified Targets (`NOT VERIFIED`)**: `windows-x64` (`WebView2`), `linux-x64` (`WebKitGTK 4.1`), `macos-x64`, `linux-arm64`, interactive visible-window GUI smoke, and signed/notarized installers.

## Verification Evidence (2026-12-04)

### 1. macOS Leaf Native Shim & C ABI Sanitizer Suite
- Command:
  ```sh
  clang -shared -fobjc-arc -Wall -Wextra -Werror -framework Cocoa -framework WebKit -I native/include native/macos/vela_macos.m -o build/libvela_macos.dylib
  clang -Wall -Wextra -Werror -fsanitize=address,undefined -I native/include tests/abi/vela_abi_test.c build/libvela_macos.dylib -Wl,-rpath,@loader_path/../../build -o build/vela_abi_test
  ./build/vela_abi_test
  ```
- Observed output:
  `vela_abi_test: PASS (ABI v1, caps=0xff)` (exit code 0, ASan + UBSan clean).

### 2. Nox Formatter & Type-Check
- Commands:
  ```sh
  find vela scripts examples tests -name '*.nox' | while read f; do noxc fmt "$f" || exit 1; done
  for f in vela/cli/main.nox examples/hello/main.nox examples/counter/main.nox scripts/measure_source.nox; do noxc check "$f" || exit 1; done
  ```
- Observed output:
  `no type errors` on all checked targets (exit code 0).

### 3. Nox Unit, Contract & Live Hidden WKWebView Tests
- Command:
  `noxc test tests/`
- Observed output (exit code 0, `7 passed, 0 failed (7 total)`):
  - `tests/unit/lifecycle_test.nox`: PASS
  - `tests/unit/config_test.nox`: PASS
  - `tests/unit/security_policy_test.nox`: PASS
  - `tests/unit/path_and_assets_test.nox`: PASS
  - `tests/unit/ipc_wire_and_dispatch_test.nox`: PASS
  - `tests/contract/app_lifecycle_cycles_test.nox`: PASS (includes real `MacOSPlatformAdapter` ABI/cap check + 100 window create-close cycles with 0 leaked handles/subscriptions)
  - `tests/contract/macos_hidden_wkwebview_test.nox`: `PASS (origin=vela://app, nav_gen=2)` (real `NSWindow` + `WKWebView` + `WKURLSchemeHandler` + `WKScriptMessageHandlerWithReply` + Wire 1 `app.echo` roundtrip)

### 4. CLI & Example Native Builds + Measured Binary Sizes
- Commands:
  ```sh
  noxc build -o build/vela vela/cli/main.nox
  noxc build -o build/vela-hello examples/hello/main.nox
  noxc build -o build/vela-counter examples/counter/main.nox
  ./build/vela doctor --json
  ./build/vela check examples/hello/vela.json
  ```
- Observed outputs:
  - `./build/vela doctor --json`: `{"ok":true,"os":"Darwin","arch":"arm64","noxc":"noxc 2.2.183","clang":"Apple clang version 21.0.0 (clang-2100.4.1.1)","macos_shim_present":true}`
  - `./build/vela check examples/hello/vela.json`: `vela check: OK (dev.vela.hello 0.1.0, origin=vela://app, dev_mode=false)`
  - Binary footprints (`ls -lh`):
    - `build/libvela_macos.dylib`: `76K`
    - `build/vela`: `516K`
    - `build/vela-hello`: `562K`
    - `build/vela-counter`: `562K`

### 5. Source Ratio Measurement (`./build/vela measure-source --json`)
- Observed output:
  `{"prod_nox_loc":1645,"prod_native_loc":916,"prod_js_loc":144,"prod_total_loc":2705,"prod_nox_pct":"60.81%","all_nox_loc":2170,"all_exec_loc":3294,"all_nox_pct":"65.87%","test_nox_loc":440,"test_native_loc":30,"example_nox_loc":75,"example_web_loc":34,"script_nox_loc":10,"docs_and_config_lines":170}`
- Note: At P0/P1, the core Nox layer (`1645` LOC) is concise while the macOS AppKit/WKWebView C ABI leaf shim (`916` LOC) has a fixed baseline floor; reaching the 1.0 `>=95%` production Nox target is tracked across P2–P5 as CLI, codegen, services, packager, and UI modules are implemented in Nox.
