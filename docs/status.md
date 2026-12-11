# Vela Engineering Status & Evidence Log

> Governed by [`AGENTS.md`](../AGENTS.md) and [`todo.md`](../todo.md).
>
> Only verified commands and observed outputs are recorded here. Unrun targets or skipped environments are explicitly marked `NOT VERIFIED`.

## Current Phase Summary

- **Completed in this milestone**: P0–P4 plus P5 core hardening (`vela/updater/verifier.nox` Ed25519, `vela/plugin/manager.nox` NNI v1, `tests/fuzz/`, `vela bench` Wire 1 harness on macOS arm64; external security audit, competitor benchmarks, and `>=95%` Nox ratio gate remain open/`NOT VERIFIED`)
- **Next Planned Phase**: Close remaining P5 gates (`>=95%` Nox ratio / shim reduction, competitor benchmark fixtures, independent security audit) -> P6 (1.0 Stable Certification)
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


## P2 Verification Evidence (2026-12-04)

### 1. P2 Test Suite (`noxc test tests/` & `./build/vela_abi_test`)
- `./build/vela_abi_test`: `vela_abi_test: PASS (ABI v1, caps=0xff)` (exit code 0).
- `noxc test tests/`: `12 passed, 0 failed (12 total)` (exit code 0), adding:
  - `tests/unit/stream_backpressure_test.nox`: PASS (credit flow control, `ERR_STREAM_BACKPRESSURE`, chunk/total quota, stale nav & window revocation)
  - `tests/unit/tasks_cancellation_test.nox`: PASS (`CancellationToken`, `TaskDeadline` expiry sweep, 512 queue limit, shutdown drain)
  - `tests/unit/multiwindow_profile_test.nox`: PASS (isolated profiles, cross-trust-domain `ERR_PERMISSION_DENIED`, per-window grants)
  - `tests/unit/codegen_bindings_test.nox`: PASS (IDL schema validation, Nox/TS/JS generation, `ERR_DRIFT_DETECTED` on tampered file)
  - `tests/contract/p2_load_and_resilience_test.nox`: PASS (1000-req sustained IPC load, burst flood limit, malformed payload rejection, mid-flight stream/task nav revocation, renderer crash state, clean shutdown)

### 2. CLI, Codegen Drift & Build Verification
- `./build/vela bindings examples/multiwindow/commands.json --out-dir examples/multiwindow/generated --check` -> `vela bindings: OK (no drift in examples/multiwindow/generated)`
- `./build/vela check examples/multiwindow/vela.json --bindings examples/multiwindow/commands.json examples/multiwindow/generated` -> `vela check: OK (dev.vela.multiwindow 0.2.0, origin=vela://app, dev_mode=false)`
- Smoke tested `vela new demo-app --template vanilla` -> `vela check` -> `vela bindings` -> `vela check --bindings` -> `vela init` (non-overwrite) -> cleaned temp dir.
- Binary footprints (`ls -lh`):
  - `build/libvela_macos.dylib`: `76K`
  - `build/vela`: `650K`
  - `build/vela-hello`: `581K`
  - `build/vela-counter`: `581K`
  - `build/vela-multiwindow`: `616K`

### 3. Updated Source Ratio (`./build/vela measure-source --json`)
- Observed output:
  `{"prod_nox_loc":2801,"prod_native_loc":916,"prod_js_loc":144,"prod_total_loc":3861,"prod_nox_pct":"72.54%","all_nox_loc":3772,"all_exec_loc":4935,"all_nox_pct":"76.43%","test_nox_loc":762,"test_native_loc":30,"example_nox_loc":199,"example_web_loc":73,"script_nox_loc":10,"docs_and_config_lines":253}`
- Progress: Production Nox ratio rose from `60.81%` (P1) to `72.54%` (P2).
- `NOT VERIFIED` in P2: native `WKWebsiteDataStore` non-default profile persistence in Objective-C, file-watcher hot-reload loop, `Nox WASM` client generation (scheduled for P4), and bare-engine/Tauri startup benchmark comparison (scheduled for P5).


## P3 Verification Evidence (2026-12-04)

### 1. P3 Services & UI Test Suite (`noxc test tests/`)
- `./build/vela_abi_test`: `vela_abi_test: PASS (ABI v1, caps=0xff)` (exit code 0).
- `noxc test tests/`: `15 passed, 0 failed (15 total)` (exit code 0), adding:
  - `tests/unit/services_fs_and_storage_test.nox`: PASS (scoped FS read/write_atomic/stat/list, traversal escape blocked, read-only `FsScope` denial, versioned `SettingsStore` migrations & atomic reload, `resolve_app_dir`)
  - `tests/unit/services_desktop_test.nox`: PASS (expiring `DialogGrant`, explicit `ERR_UNSUPPORTED`, default-deny `clipboard.read` + byte cap, `TrayState` `CAP_UNSUPPORTED`, notification OS permission gate, shortcut conflict & global consent gate, `javascript:`/`file://` URL rejection, allowlisted exec + shell injection rejection)
  - `tests/unit/vela_ui_tokens_test.nox`: PASS (`color-scheme: light dark`, `prefers-reduced-motion`, `prefers-contrast`, `:focus-visible`, ARIA live region, and `examples/hello/main.nox` tree-shaking verification)

### 2. Dashboard Build & Source Ratio (`./build/vela measure-source --json`)
- `noxc build -o build/vela-dashboard examples/dashboard/main.nox`: built `597K` binary (`build/vela-hello` remains `581K`).
- `./build/vela check examples/dashboard/vela.json`: `vela check: OK (dev.vela.dashboard 0.5.0-dev, origin=vela://app, dev_mode=false)`
- Source ratio:
  `{"prod_nox_loc":3357,"prod_native_loc":916,"prod_js_loc":144,"prod_total_loc":4417,"prod_nox_pct":"76.00%","all_nox_loc":4594,"all_exec_loc":5829,"all_nox_pct":"78.81%","test_nox_loc":1002,"test_native_loc":30,"example_nox_loc":225,"example_web_loc":145,"script_nox_loc":10,"docs_and_config_lines":305}`
- `NOT VERIFIED` in P3: native Objective-C/Win32/GTK bindings for OS file dialogs/tray/notifications, 100/150/200% HiDPI pixel snapshots, VoiceOver/Narrator/Orca screen-reader smoke, IME composition, and 60Hz/120Hz hardware frame traces.


## P4 Verification Evidence (2026-12-04)

### 1. Nox WASM, Adapters, P4 Services & Packagers (`noxc test tests/`)
- `noxc check --profile freestanding examples/wasm_app/frontend.nox`: `no type errors`.
- `noxc build --target wasm32-freestanding -o build/wasm_frontend.wasm examples/wasm_app/frontend.nox`: built `34K` WASM binary.
- `./build/vela_abi_test`: `vela_abi_test: PASS (ABI v1, caps=0xff)`.
- `noxc test tests/`: `18 passed, 0 failed (18 total)`, adding:
  - `tests/unit/adapters_nyx_wasm_test.nox`: PASS (Nyx RPC allowlist, wildcard rejection, idempotency replay, WASM probe & loader)
  - `tests/unit/services_p4_test.nox`: PASS (Keychain metadata/policy, DeepLink & SingleInstanceGuard, DragDrop grants, Autostart consent & Power throttle, SSRF defense blocking `127.0.0.1`, `169.254.169.254`, `[::1]`, `localhost`, `10.*`, `172.16.*`, Sidecar allowlist)
  - `tests/unit/packager_test.nox`: PASS (macOS `.app` bundle layout, Windows DPI manifest/NSIS script, Linux `.desktop`/`control`)

### 2. macOS `.app` Bundle Packaging & Source Ratio (`./build/vela measure-source --json`)
- `./build/vela package --format macos-app --name VelaHello --bin build/vela-hello --out-dir dist`: created `dist/VelaHello.app` with `Info.plist`, `entitlements.plist`, `Contents/MacOS/VelaHello` (`755` executable, `594728` bytes), and `Contents/Frameworks/libvela_macos.dylib` (`77920` bytes) rewritten via `install_name_tool` to `@executable_path/../Frameworks/libvela_macos.dylib`.
- Source ratio:
  `{"prod_nox_loc":3964,"prod_native_loc":916,"prod_js_loc":144,"prod_total_loc":5024,"prod_nox_pct":"78.90%","all_nox_loc":5451,"all_exec_loc":6686,"all_nox_pct":"81.52%","test_nox_loc":1210,"test_native_loc":30,"example_nox_loc":267,"example_web_loc":145,"script_nox_loc":10,"docs_and_config_lines":305}`
- `NOT VERIFIED` in P4: authorized codesign/notarization (`vela sign`/`verify`), clean-machine VM install/uninstall verification, Windows NSIS/WiX and Linux `.deb`/AppImage execution on target hosts, and live WebView JS-to-WASM execution smoke.


## P5 Verification Evidence (2026-12-04)

### 1. Updater Ed25519, NNI v1 Plugin & Fuzz Suite (`noxc test tests/`)
- `./build/vela_abi_test`: `vela_abi_test: PASS (ABI v1, caps=0xff)`.
- `noxc test tests/`: `21 passed, 0 failed (21 total)`, adding:
  - `tests/unit/updater_ed25519_test.nox`: PASS (RFC 8032 Ed25519 key fingerprint + signature verify, tamper/rollback/expiration/target/revocation/SHA-256 rejection)
  - `tests/unit/plugin_manager_test.nox`: PASS (signed NNI v1 plugin verification, ABI/target/consent/IPC-policy enforcement)
  - `tests/fuzz/wire_and_path_fuzz_test.nox`: `PASS (320+ adversarial cases)` (Wire 1, asset path traversal, SSRF, deep-link, config fuzzing)

### 2. Measured Host Wire 1 IPC Benchmark (`./build/vela bench --iterations 1000`)
- Text run: `Payload bytes: 985`, `p50: 9 us`, `p95: 11 us`, `p99: 14 us`, `Total: 9 ms`, `Throughput: 103455 req/s`.
- JSON run: `{"benchmark":"wire1_1kib_echo_host","iterations":1000,"payload_bytes":985,"p50_us":8,"p95_us":8,"p99_us":13,"total_ms":7,"throughput_rps":127129}`.
- Scope note: measures in-process Nox `App` + `PolicyEngine` + `CommandDispatcher` + Wire 1 JSON parse/encode on macOS arm64 (excluding WebView JS bridge roundtrip).

### 3. Source Ratio (`./build/vela measure-source --json`)
- Observed output:
  `{"prod_nox_loc":4233,"prod_native_loc":916,"prod_js_loc":144,"prod_total_loc":5293,"prod_nox_pct":"79.97%","all_nox_loc":5901,"all_exec_loc":7136,"all_nox_pct":"82.69%","test_nox_loc":1391,"test_native_loc":30,"example_nox_loc":267,"example_web_loc":145,"script_nox_loc":10,"docs_and_config_lines":305}`
- Open P5 gates (`NOT VERIFIED`): external independent security audit, equal-workload Electron/Tauri/Wails/Vela benchmark runs (with real WebView UI + memory footprints), and closing the `79.97%` -> `>=95%` production Nox ratio target (or ADR exception).


## P5 Optimization, Live WKWebView WASM & Apple M4 Benchmark Evidence (2026-12-04)

- **macOS Shim Reduction (`ADR-0006`)**: `native/` executable LOC cut from `916` to `550` (`40.0%` reduction), raising Production Nox ratio to **`86.00%`** (`4265 / 4959` LOC; all hand-written exec **`87.36%`**).
- **CSP Fix & Live WKWebView Ephemeral WASM Test**: Fixed `connect-src 'self' <origin>` in `vela/security/csp.nox` so `fetch('/wasm_frontend.wasm')` succeeds inside `WKWebView` while blocking external hosts; `tests/contract/macos_live_wasm_and_profile_test.nox` (`WKWebsiteDataStore.nonPersistentDataStore` + `34 KiB` Nox WASM binary) passed (`22 passed, 0 failed (22 total)`).
- **Watch Mode (`./build/vela dev --entry examples/hello/main.nox --watch --max-cycles 1`)**: verified (`no type errors`, `built: build/vela-dev`, `watching examples/hello/main.nox`).
- **Live Apple M4 Benchmarks (`docs/performance/macos-arm64-baseline.md`)**:
  - `WKWebView` E2E 1 KiB IPC roundtrip (199 samples): improved from `p50 = 11,096 us` to **`p50 = 89 us`**, **`p95 = 106 us`**, **`p99 = 340 us`** via `NSEventTypeApplicationDefined` runloop wakeup.
- **Cold launch to interactive (`build/vela-cold-probe`, 10 fresh processes)**: **`min = 188 ms`, `p50 = 194 ms`, `p95 = 274 ms`**.
  - **Live host RSS (`ps -axo rss` with active hidden `WKWebView`)**: **`67,632 KiB`** (`~66.0 MiB`).
- **Measured `build/` Artifacts**: `libvela_macos.dylib` (`93K`), `vela` (`813K`), `vela-hello` (`581K`), `vela-counter` (`581K`), `vela-cold-probe` (`581K`), `vela-dashboard` (`597K`), `vela-multiwindow` (`616K`), `wasm_frontend.wasm` (`34K`).


## Repeatable Release Gate & 6-Stack Live Visual Showcase (2026-12-04)

- **CLI Command & Orchestrator**: Added `vela release-gate [--quick] [--skip-screenshots] [--out <json>]` ([`vela/cli/release_gate.nox`](file:///Users/melihburakmemis/Documents/nox-packages/vela/vela/cli/release_gate.nox), [`scripts/release_gate.nox`](file:///Users/melihburakmemis/Documents/nox-packages/vela/scripts/release_gate.nox), [`docs/release-gate.md`](file:///Users/melihburakmemis/Documents/nox-packages/vela/docs/release-gate.md)).
- **6-Stack Offline Visual Showcase (`examples/release_showcase/main.nox`)**: Renders all 6 frontend stacks simultaneously inside a single offline `vela://app` `WKWebView` (strict CSP, zero `unsafe-eval`, zero HTTP server, ephemeral `WKWebsiteDataStore`) with live Retina PNG snapshot (`vela_webview_snapshot_png`):
  1. Vanilla JS / DOM
  2. Nox `wasm32-freestanding` WASM (`build/wasm_frontend.wasm`)
  3. Nyx UI `nyx_v=1` allowlisted RPC adapter (`NyxTransportAdapter`)
  4. React 19.1.0 (`createRoot`)
  5. Vue 3.5.13 runtime-only (`h()` render fn)
  6. Svelte 5.25.3 precompiled client DOM (`runes`)
- **Live macOS Release Metrics (`benchmarks/macos_release_metrics.nox`)**: Evaluates `AGENTS.md §15` package footprint, fresh/warm launch p50/p95, live `WKWebView` 1 KiB E2E IPC + 64 KiB payload + req/s, idle CPU (`0.0%`), idle/post-cycle host RSS (`~69 MiB` / `~75.5 MiB` — explicitly tagged `OVER_BUDGET` against `<= 20 MiB` native host private budget while passing `<= 100 MiB` tree cap), 50 create/close window cycles (`0` errors), and `measure-source --json` (`TRACKED_ADR (ADR-0006)`).


## Linux (WebKitGTK 4.1) & Windows (Win32 + WebView2) Leaf Adapters (2026-12-04)

- **Shared ABI v1 + Cross-OS Bridge**: Added `VELA_API` DLL export/import macro to `native/include/vela_platform.h` and Wire 1 request-reply correlation (`window.chrome.webview.addEventListener("message", ...)`) in `bridge/vela_bridge.js`.
- **Linux (`native/linux/vela_linux.c`, `vela/platform/linux/adapter.nox`)**: Implemented GTK3 + WebKitGTK 4.1 leaf shim (`vela://` URI scheme, `webkit_user_content_manager_register_script_message_handler_with_reply`, fail-closed `decide-policy`, `ephemeral` WebKitWebContext) and Nox adapter; GitHub Actions `linux-native-abi` (`ubuntu-latest`, GCC `-Wall -Wextra -Werror`, ASan/UBSan `vela_abi_test` under `xvfb-run -a`, `noxc check`) passed `success`.
- **Windows (`native/windows/vela_windows.cpp`, `vela/platform/windows/adapter.nox`)**: Implemented Win32 HWND + COM STA + WebView2 leaf shim (dynamic `WebView2Loader.dll` resolution, `https://vela.app/*` resource interception + fail-closed `NavigationStarting`, `PostWebMessageAsString` IPC) and Nox adapter; GitHub Actions `windows-native-abi` (`windows-latest`, MSVC `/W3` + `WebView2.h 1.0.2903.40`, `vela_abi_test.exe`, `noxc check`) passed `success`.
- Live interactive GUI execution on real Linux X11/Wayland and Windows 11 WebView2 desktops remains `NOT VERIFIED` until run on target GUI hosts.


## Equal-Workload Competitor Comparison — Apple M4 (2026-12-04)

Executed identical-contract release builds (`benchmarks/competitors/`) on `Mac16,12` (`arm64`, macOS `27.2.1`) — full report at [`docs/performance/competitor-comparison-macos-arm64.md`](performance/competitor-comparison-macos-arm64.md):
- **Uncompressed / `.tar.gz`**: **Vela** `0.71 MiB` / `0.26 MiB` vs **Tauri 2.4.1** `7.84 MiB` / `2.57 MiB` vs **Wails 2.16.0** `7.86 MiB` / `3.21 MiB` vs **Electron 35.2.0** `242.89 MiB` / `99.90 MiB`.
- **Cold Launch p50 (`--mode=cold`)**: **Vela** `325 ms`, **Tauri** `346 ms`, **Wails** `330 ms`, **Electron** `284 ms`.
- **1 KiB IPC Roundtrip (`--mode=bench`)**: **Vela** `p50=88 us` / `p99=251 us` (`8805 req/s`) vs **Tauri** `p50=79 us` / `p99=2886 us` (`8261 req/s`) vs **Wails** `p50=101 us` / `p99=604 us` (`8127 req/s`) vs **Electron** `p50=47 us` / `p99=68 us` (`20762 req/s`).
- **Attributable Process Tree RSS**: **Vela** `68.7 MiB` vs **Tauri** `96.9 MiB` vs **Wails** `102.5 MiB` vs **Electron** `340.9 MiB` (`3` helper processes).


## Post-v0.9.0 P0 Core & Security Hardening (2026-12-05)

- **Real Non-Blocking Async IPC (`vela/ipc/dispatcher.nox`, `vela/core/app.nox`, `vela/tasks/executor.nox`)**: Added `AsyncCommandHandler`, `register_async_command`, `process_pending_events_async`, `poll_async_completions`, cooperative `spawn` fiber execution, real `CommandSpec.timeout_ms` deadline enforcement (`ERR_TIMEOUT`), `nav_generation` + `close_window` in-flight cancellation, and automatic `tasks.prune_finished()`. Verified live in `tests/contract/async_ipc_nonblocking_test.nox` (slow 70ms async task does not block fast sync reply).
- **Post-DNS SSRF Defense (`vela/services/http_sidecar.nox`)**: Added `nox.ip.parse` IP classification (blocking IPv4-mapped IPv6 `::ffff:127.0.0.1`, NAT64 `64:ff9b::/96`, CGNAT, octal tricks) plus `resolve_and_validate_outbound_url` / `verify_resolved_ips_global` (`nox.dns.resolve` + per-IP global check returning pinned IP). Verified in `tests/unit/services_p4_test.nox`.
- **Real OS Symlink Escape Containment (`tests/unit/services_fs_and_storage_test.nox`)**: Verified real POSIX symlink pointing outside `FsScope` root is rejected with `ERR_PATH_INVALID` on both read and atomic write via `nox.path.safe_join`.
- **Plugin Binary Hash & Atomic Updater Swap/Rollback (`vela/plugin/manager.nox`, `vela/updater/verifier.nox`)**: Added on-disk plugin SHA-256 verification (`register_and_verify_with_file` with `nox.crypto.constant_time_eq`) and atomic update apply + `.bak` backup + `rollback_update`. Verified with RFC 8032 Ed25519 signatures in `tests/unit/plugin_manager_test.nox` and `tests/unit/updater_ed25519_test.nox`.
- **Docs Consistency**: Synced `README.md`, `README.tr.md`, and `ADR-0006` (reporting 3-OS ~69% vs single-OS ~86–90% breakdown).


## Post-v0.9.0 P1 Hardening, Binary Asset Embedding & Native macOS Services (2026-12-05)

- **`vela embed` Static Asset Codegen (`vela/codegen/embed.nox`, `vela/cli/main.nox`)**: Implemented 100% Nox deterministic directory walker, `validate_asset_path` enforcement, UTF-8 Nox string literal escaping, SHA-256 manifest hashing, drift checking (`--check`), and CLI integration (`vela embed <assets_dir> -o <out.nox> [--bridge <path>] [--bridge-mount <url>] [--check]`). Verified in `tests/unit/codegen_embed_test.nox` + live CLI smoke against `examples/hello/assets` (`noxc check` on generated module passes cleanly).
- **Real OS Sidecar Execution (`vela/services/http_sidecar.nox`)**: Added `SidecarManager.run_sidecar` backed by `nox.process.Command` with `timeout_ms` enforcement and `SIDECAR_STOPPED`/`SIDECAR_CRASHED` exit-status tracking. Verified with real subprocess runs in `tests/unit/services_p4_test.nox`.
- **Real macOS Native Clipboard & Dialog Backends (`native/include/vela_platform.h`, `native/macos/vela_macos.m`, `vela/platform/macos/services.nox`)**: Added 5 additive C ABI v1 leaf functions (`vela_clipboard_get_text`, `vela_clipboard_set_text`, `vela_dialog_open_file`, `vela_dialog_save_file`, `vela_dialog_message_box`) using `NSPasteboard`, `NSOpenPanel`, `NSSavePanel`, and `NSAlert` on macOS and explicit `VELA_ERR_UNSUPPORTED` on Linux/Windows leaf shims. Verified:
  - `./build/vela_abi_test` (ASan + UBSan): `vela_abi_test: PASS (ABI v1, caps=0xff)`.
  - `tests/contract/macos_native_services_test.nox`: live `NSPasteboard` write/read/restore roundtrip + provenance/capability denials (`ERR_INVALID_ORIGIN`, `ERR_PERMISSION_DENIED`) `PASS`.
- **Upgraded Competitor Benchmark (`benchmarks/competitors/run_comparison.nox` -> [`docs/performance/competitor-comparison-macos-arm64.md`](performance/competitor-comparison-macos-arm64.md))**: Re-run with `--cold-runs 10 --bench-rounds 3`, per-round Fisher-Yates randomized framework ordering, and system WebKit XPC RSS probe (`0.0 MiB` baseline/peak/post-run outside direct run window). Measured medians: **Vela** `0.71 MiB` (`0.26 MiB` `.tar.gz`), `1135 ms` cold p50, `257 us` IPC p50 (`2199 req/s`), `62.4 MiB` host RSS vs **Tauri 2.4.1** `7.84 MiB`, `1225 ms`, `180 us`, `95.8 MiB` vs **Wails 2.16.0** `7.86 MiB`, `994 ms`, `256 us`, `102.1 MiB` vs **Electron 35.2.0** `242.89 MiB`, `3591 ms`, `102 us`, `293.2 MiB` tree (`3` children). Note headless `NSOpenPanel`/`NSSavePanel`/`NSAlert` modal UI interactions and Linux/Windows desktop GUI runs remain `NOT VERIFIED`.
- **Full Suite & Release Gate**:
  - `noxc test tests/`: **`25 passed, 0 failed (25 total)`**.
  - `./build/vela measure-source --json`: `{"prod_nox_loc":5527,"prod_native_loc":2149,"prod_js_loc":176,"prod_total_loc":7852,"prod_nox_pct":"70.38%","all_nox_loc":8102,"all_exec_loc":10611,"all_nox_pct":"76.35%"}` (`TRACKED_ADR (ADR-0006)`).
  - `./build/vela release-gate --quick`: **`RELEASE GATE PASS`** (uncompressed `.app` `0.74 MiB`, `.tar.gz` `0.26 MiB`, 6/6 live showcase stacks).


## Async IPC Runtime Loop Integration & Live WKWebView Verification (2026-12-05)

- **Double-Decrement Fix & Quota Hardening (`vela/ipc/dispatcher.nox`, `vela/core/app.nox`)**:
  - Fixed `_cancel_pending_async()` calling both `release_async_slot()` and `complete_async_error()` (which already calls `release_async_slot()`) on navigation generation changes; exposed `CommandDispatcher.in_flight_count(webview_id)`.
  - Added global active async task quota check (`len(self.in_flight_async) >= self.tasks.max_queued` -> `ERR_RATE_LIMITED`) before spawning handlers in `_dispatch_ipc_event()`, plus clean slot release & task cancellation across `shutdown()`.
- **Standard Synchronous `App.run()` / `process_pending_events()` Integration (`vela/core/app.nox`)**:
  - Wired `App.process_pending_events()` to automatically drive async dispatch and `poll_async_completions()` whenever async commands are registered (`has_async_commands()` or active tasks remain), and tightened `App.run()` / `run_steps()` pump slice to `2 ms` while async tasks are in flight; added `App.run_async()` helper.
- **Contract Verification (without benchmarks)**:
  - `tests/contract/async_ipc_nonblocking_test.nox`: verified exact `in_flight_count` (`1 -> 0` on completion/timeout, `2 -> 0` on nav cancellation without double-decrement) and standard synchronous `app.process_pending_events()` async drive (`PASS`).
  - `tests/contract/macos_live_async_ipc_test.nox`: verified real hidden `NSWindow` + `WKWebView` + `WKScriptMessageHandlerWithReply` executing `slow.op` (`80 ms` `spawn` fiber) and `fast.ping` concurrently (`PASS (order=fast:true,slow:v1-1)`, `in_flight_count == 0`, `active_count == 0`).
  - `noxc test tests/`: **`26 passed, 0 failed (26 total)`**.
  - `./build/vela measure-source --json`: `{"prod_nox_loc":5562,"prod_native_loc":2149,"prod_js_loc":176,"prod_total_loc":7887,"prod_nox_pct":"70.52%","all_nox_loc":8236,"all_exec_loc":10745,"all_nox_pct":"76.64%"}`.
- **Default Vela Brand Icons (`assets/brand/`, `vela/core/config.nox`, `vela/packager/`, `vela/cli/main.nox`)**:
  - Generated compact default brand icons under `assets/brand/` (`vela-icon.icns` `694K`, `vela-icon.ico` `71K`, `vela-icon-512.png` `261K`, `vela-icon-256.png` `71K`) from `/Users/melihburakmemis/Desktop/marka/vela/velaikon.png`.
  - Added optional `icon` config key + `--icon` CLI flag; when omitted, `package_macos_app` bundles `Contents/Resources/AppIcon.icns` (`CFBundleIconFile=AppIcon`), and `linux-deb` / `windows-nsis` stage default icons cleanly (`tests/unit/packager_test.nox` + `./build/vela package` smoke + `noxc test tests/` **`26/26 PASS`**).
- **Clean-Environment 10-Round Randomized Competitor Benchmark ([`docs/performance/competitor-comparison-macos-arm64.md`](performance/competitor-comparison-macos-arm64.md))**:
  - Applied hot-path optimizations: macOS synthetic wakeup coalescing (`VELA_WAKE_SUBTYPE`), skipping `[NSApp sendEvent:]`/`updateWindows` on wake events, `q_count > 0` fast-path in `pump_once`, hidden-window activation policy bypass, lock-free main-thread event getters (`lookup_host_main`), `"vela://app"` origin interning (`native/macos/vela_macos.m`), single-pass Wire 1 scanner & fast number check (`vela/ipc/wire.nox`), and shared deadline sweep timer eliminating per-call `setTimeout`/`clearTimeout` churn (`bridge/vela_bridge.js`). Verified `vela_abi_test` (ASan+UBSan `PASS`) and `noxc test tests/` (**`26/26 PASS`**).
  - Post-optimization benchmark (`--cold-runs 10 --bench-rounds 3`, randomized per-round order):
    - **Vela (`0.9.1`)**: `0.82 MiB` / `0.30 MiB .tar.gz` | Cold p50 **`326 ms`** (p95 `527 ms`) | IPC p50 **`90 us`**, p95 **`119 us`**, p99 **`146 us`** (**`8635 req/s`**) | Host RSS **`69.2 MiB`**
    - **Tauri 2.4.1**: `7.84 MiB` / `2.57 MiB` | Cold p50 `350 ms` (p95 `361 ms`) | IPC p50 `81 us`, p95 `116 us`, p99 `699 us` (`7741 req/s`) | Host RSS `96.1 MiB`
    - **Wails 2.16.0**: `7.86 MiB` / `3.21 MiB` | Cold p50 `329 ms` (p95 `352 ms`) | IPC p50 `103 us`, p95 `133 us`, p99 `660 us` (`8021 req/s`) | Host RSS `103.0 MiB`
    - **Electron 35.2.0**: `242.89 MiB` / `99.90 MiB` | Cold p50 `276 ms` (p95 `284 ms`) | IPC p50 `47 us`, p95 `58 us`, p99 `69 us` (`20756 req/s`) | Tree RSS `341.8 MiB` (`3` children)
  - Note: WebKit XPC helper RSS (`ps` run between exits) measured `0.0 MiB`; sampling during an active WebKit window lifetime remains open.
- **v0.9.2 Cross-OS Release Gate Fix & Source Ratio**:
  - Replaced hardcoded `/tmp/` temporary paths in `plugin_manager_test.nox`, `updater_ed25519_test.nox`, and `services_fs_and_storage_test.nox` with `build/` paths (`services_fs_and_storage_test.nox` gates `/bin/ln` cleanly on Unix) so Windows Release Gate CI runs cleanly.
  - Added `pendingReplies.delete(reqId)` on timeout in `bridge/vela_bridge.js` and included `assets/brand/` in `.github/workflows/release.yml` release archives.
  - Final `measure-source --json` ratio before `v0.9.2`: `{"prod_nox_loc":5688,"prod_native_loc":2175,"prod_js_loc":208,"prod_total_loc":8071,"prod_nox_pct":"70.47%","all_nox_loc":8390,"all_exec_loc":10957,"all_nox_pct":"76.57%"}`.


## Vela 2.0 Roadmap & Faz 0 Package 1 Verification (2026-12-05)

- **Master Roadmap (`ROADMAP.md`, `todo.md`)**: Recorded the Vela 2.0 plan (`0.10.x` Core Hardening -> `0.11.x` Native Desktop -> `0.12.x–0.14.x` Modular Plugins -> `0.15.x–0.16.x` DX/Installers -> `0.17.x–0.18.x` FFI 2.0 `BLOCKED` -> `0.19.x–2.0.0` Mobile `BLOCKED`).
- **Completion-Driven Event Loop Wakeup (`vela_platform_wake`)**:
  - Added thread-safe `vela_platform_wake(uint64_t host_handle)` to `native/include/vela_platform.h` and implemented it across `native/macos/vela_macos.m` (`VELA_WAKE_SUBTYPE` / `CFRunLoopWakeUp`), `native/linux/vela_linux.c` (`g_main_context_wakeup`), and `native/windows/vela_windows.cpp` (`PostThreadMessageW`), plus `PlatformAdapter.wake()` and `App._await_and_wake()` in `vela/core/app.nox`.
  - `./build/vela_abi_test` (ASan + UBSan): `vela_abi_test: PASS (ABI v1, caps=0xff)`.
- **Binary-Safe `vela embed` & `AssetProvider` (`vela/assets/provider.nox`, `vela/codegen/embed.nox`)**:
  - Added `register_base64` / `register_asset_base64` (`nox.base64.decode`) and automatic binary detection (`_is_binary_asset`) in `vela/codegen/embed.nox`; verified byte-for-byte `byte_len` and `sha256` roundtrip on a `71K` PNG (`assets/brand/vela-icon-256.png`) and an embedded-NUL `.bin` asset in `tests/unit/codegen_embed_test.nox`.
- **Async IPC Concurrency Stress & Wakeup Test (`tests/contract/async_ipc_stress_test.nox`)**:
  - Verified 64 concurrent `spawn` tasks (`wake_calls=96`), 65th overflow rejection (`ERR_RATE_LIMITED`), and 32-task navigation cancellation storm (`in_flight_count=0`, `active_count=0`): `async_ipc_stress_test: PASS (64 concurrent, wake_calls=96)`.
- **Full Suite**: `noxc test tests/` -> **`27 passed, 0 failed (27 total)`** (no benchmarks run).


## Vela 2.0 Faz 0 Package 2 — Binary Updater Recovery, XPC RSS Hook & Linux Xvfb CI Probe (2026-12-05)

- **Binary Executable Updater Swap & Auto-Rollback (`vela/updater/verifier.nox`, `tests/unit/updater_ed25519_test.nox`)**: Added `preserve_exec_bit` (`chmod 755`) on `apply_verified_update_atomic` and `verify_post_update_or_rollback(target_path, expected_sha256)`. Verified byte-for-byte backup/recovery on binary NUL-containing bytes after simulated on-disk corruption (`updater_ed25519_test: PASS`).
- **Active-Window WebKit XPC Helper RSS Instrumentation (`benchmarks/competitors/vela_app/main.nox`, `run_comparison.nox`)**: Added live `_sample_webkit_xpc_rss_kib()` during the 1.5s active-window idle window and `webkit_xpc_active_vela_kib` reporting (`noxc check` + `vela-app` rebuilt; live benchmark run `NOT VERIFIED` until user requests benchmark).
- **Linux Live WebKitGTK 4.1 Xvfb CI Probe (`tests/linux/xvfb_webview_probe.nox`, `.github/workflows/ci.yml`)**: Added live GTK + WebKitGTK `vela://app` echo probe and wired `xvfb-run -a` execution into `linux-native-abi` CI (`noxc check` passed locally; remote Linux CI execution `NOT VERIFIED` until pushed).
- **Full Suite**: `noxc test tests/` -> **`27 passed, 0 failed (27 total)`**.


## Active-Window WebKit XPC Memory Measurement & Faz 1 Package 1 (2026-12-05)

- **Clean Benchmark with Live WebKit XPC Helper RSS ([`docs/performance/competitor-comparison-macos-arm64.md`](performance/competitor-comparison-macos-arm64.md))**:
  - Observed active-window `WebKit.WebContent`/`Networking`/`GPU` XPC helper median RSS while Vela's hidden `WKWebView` window was alive: **`71.5 MiB` (`73,296 KiB`)** (baseline `0.0 MiB`, post-run `0.0 MiB`). Combined host (`69.5 MiB`) + XPC helpers (`71.5 MiB`) = **`141.0 MiB`** total footprint vs Electron 35 (`341.8 MiB` attributable tree, 3 children).
  - Updated 10-round medians: **Vela** `0.83 MiB` / `0.30 MiB .tar.gz` | Cold p50 **`318 ms`** (vs Tauri `340 ms`, Wails `332 ms`, Electron `268 ms`) | IPC p50 **`89 us`**, p99 **`165 us`** (vs Tauri `710 us`, Wails `639 us`), `7619 req/s` | Host RSS **`69.5 MiB`**.
- **Faz 1 Package 1 — Window Controls, Vibrancy Effects & System Theme (`0.11.x`)**:
  - Added `vela_window_set_state`, `vela_window_set_effect`, and `vela_platform_system_theme` across `native/include/vela_platform.h`, `native/macos/vela_macos.m` (`NSVisualEffectView` `SIDEBAR`/`HUD`, `NSWindow` state ops, `effectiveAppearance` light/dark), `native/linux/vela_linux.c`, and `native/windows/vela_windows.cpp` (`ERR_UNSUPPORTED` on unimplemented backdrop effects), plus `vela/platform/{adapter,macos/adapter,linux/adapter,windows/adapter}.nox`.
  - `./build/vela_abi_test` (ASan + UBSan): `vela_abi_test: PASS (ABI v1, caps=0xff)`.
  - `tests/contract/macos_window_effects_test.nox`: `macos_window_effects_test: PASS (theme=0)` (`ALWAYS_ON_TOP`, `MAXIMIZE`/`RESTORE`, `VIBRANCY_SIDEBAR`/`HUD`, `NONE`, explicit `ERR_UNSUPPORTED` on `EFFECT_MICA`).
  - `noxc test tests/`: **`28 passed, 0 failed (28 total)`**.


## Faz 1 Package 2 (`vela.webview` Zoom/Nav) & Faz 2/3 Plugin SDK Foundation (2026-12-05)

- **Faz 1 Package 2 — WebView Zoom & Navigation Controls (`0.11.x`)**:
  - Added `VelaWebViewNavAction`, `vela_webview_set_zoom(25..500%)`, and `vela_webview_nav_action(RELOAD|BACK|FORWARD|STOP)` across `native/include/vela_platform.h`, `native/macos/vela_macos.m` (`WKWebView.pageZoom`, `reload`/`goBack`/`goForward`/`stopLoading`), `native/linux/vela_linux.c` (`webkit_web_view_*`), `native/windows/vela_windows.cpp` (`ICoreWebView2Controller::put_ZoomFactor`, `ICoreWebView2` nav actions with explicit `ERR_UNSUPPORTED` if uninitialized), plus `vela/platform/{adapter,macos/adapter,linux/adapter,windows/adapter}.nox`.
  - `./build/vela_abi_test` (ASan + UBSan): `vela_abi_test: PASS (ABI v1, caps=0xff)` (including invalid handle, out-of-range zoom `10`/`999`, and invalid action checks).
  - `tests/contract/macos_window_effects_test.nox`: `macos_window_effects_test: PASS (theme=0)` (adds live `WKWebView` zoom `125` -> `100`, `10` rejection, `WEBVIEW_NAV_STOP`, `WEBVIEW_NAV_RELOAD`).
- **Faz 2/3 Foundation — Modular Plugin SDK & CLI (`0.12.x`)**:
  - Added [`vela/plugin/sdk.nox`](../vela/plugin/sdk.nox) (`PLUGIN_EXEC_IN_PROCESS`, `PLUGIN_EXEC_NNI`, `PLUGIN_EXEC_WASM`, `VelaPluginSpec`, `parse_plugin_manifest_json`, `audit_plugin_manifest`, `scaffold_plugin_package`) and wired `vela plugin new|inspect|audit` into [`vela/cli/main.nox`](../vela/cli/main.nox) + `.github/workflows/ci.yml`.
  - Smoke tested `./build/vela plugin new smoke-ext --model wasm --dir build/smoke_plg` -> `vela plugin inspect` -> `vela plugin audit --json` -> `{"ok":true,"plugin_id":"smoke-ext","execution_model":"wasm","warnings":[],"errors":[]}` (cleaned temp dir).
- **Full Verification & Source Ratio**:
  - `noxc check` passed on all modified/created `.nox` modules + `noxc build -o build/vela vela/cli/main.nox` built cleanly.
  - `noxc test tests/`: **`29 passed, 0 failed (29 total)`** (includes `tests/unit/plugin_sdk_test.nox`).
  - `./build/vela measure-source --json`: `{"prod_nox_loc":6222,"prod_native_loc":2575,"prod_js_loc":209,"prod_total_loc":9006,"prod_nox_pct":"69.08%","all_nox_loc":9273,"all_exec_loc":12259,"all_nox_pct":"75.64%"}`.


## Faz 1 Completion (`0.11.x` Screen, Menu, Tray, Drag-Drop, Cookies/Downloads, Print PDF) (2026-12-05)

- **C ABI v1 & Native Leaf Shims**:
  - Extended [`native/include/vela_platform.h`](../native/include/vela_platform.h) (`VELA_EVENT_FILE_DROP = 6`, `VELA_EVENT_MENU_CLICK = 7`, `vela_webview_clear_data`, `vela_webview_print_pdf`, `vela_window_set_drag_drop`, `vela_screen_get_monitors_json`, `vela_screen_cursor_pos_json`, `vela_menu_set_app_menu`, `vela_tray_set`).
  - Implemented all 7 macOS AppKit/`WKWebView` leaf hooks in [`native/macos/vela_macos.m`](../native/macos/vela_macos.m) (`WKWebsiteDataStore removeDataOfTypes`, `WKWebView createPDFWithConfiguration`, `registerForDraggedTypes`, `NSScreen`, `NSEvent.mouseLocation`, `NSMenu`, `NSStatusBar` cleanup), plus explicit Linux GTK3 (`native/linux/vela_linux.c`) and Windows (`native/windows/vela_windows.cpp`) leaf implementations (`NOT VERIFIED` locally; queued for CI).
  - `./build/vela_abi_test` (ASan + UBSan): `vela_abi_test: PASS (ABI v1, caps=0xff)`.
- **Pure-Nox Services & Policy**:
  - Added [`vela/services/screen.nox`](../vela/services/screen.nox) (`MonitorInfo`, `CursorPos`, `parse_monitors_json`, `parse_cursor_pos_json`, `primary_monitor`), [`vela/webview/policy.nox`](../vela/webview/policy.nox) (`CookiePolicy`, default-deny `DownloadPolicy`), and `serialize_menu_spec` in [`vela/services/menu_tray.nox`](../vela/services/menu_tray.nox), plus adapters across `vela/platform/{adapter,macos/adapter,linux/adapter,windows/adapter}.nox` and `.github/workflows/ci.yml`.
- **Full Verification & Source Ratio**:
  - `tests/contract/macos_window_effects_test.nox`: `macos_window_effects_test: PASS (theme=0)` (includes live macOS screen/cursor query, `NSMenu`, `NSStatusItem` tray toggle, drag-drop registration, `WKWebsiteDataStore` clear data, and live `WKWebView` `%PDF-` print verification).
  - `noxc check` passed on all modified/created `.nox` modules + `noxc build -o build/vela vela/cli/main.nox`.
  - `noxc test tests/`: **`30 passed, 0 failed (30 total)`** (adds [`tests/unit/faz1_screen_and_webview_policy_test.nox`](../tests/unit/faz1_screen_and_webview_policy_test.nox)).
  - `./build/vela measure-source --json`: `{"prod_nox_loc":6514,"prod_native_loc":2966,"prod_js_loc":209,"prod_total_loc":9689,"prod_nox_pct":"67.23%","all_nox_loc":9649,"all_exec_loc":13056,"all_nox_pct":"73.90%"}`.


## Release `v0.11.0` & Faz 2 Package 1 — Official Modular Plugins (`0.12.x`) (2026-12-05)

- **Release `v0.11.0`**:
  - Bumped `nox.json` & `VELA_CLI_VERSION` to `0.11.0`, updated `CHANGELOG.md`, committed (`ac4a216`), pushed `main` + tag `v0.11.0`, and submitted via `noxc publish mburakmmm/vela --ref v0.11.0 ... --source mixed` (`submitted: vela (id=a0a0afa4-220e-4f52-b1a9-947886451d51) as @mburakmmm — awaiting approval`).
- **Faz 2 Package 1 — Official Modular Plugin Packages (`packages/vela-plugin-*`)**:
  - Created [`vela/plugin/registry.nox`](../vela/plugin/registry.nox) (`official_plugin_catalog`, `find_official_plugin`, `add_plugin_to_project`, `remove_plugin_from_project`, `list_project_plugins`) managing `vela.plugins.json` with default-deny defaults (`enabled: false`, `granted_permissions: []`).
  - Wired `vela plugin list|add|remove` into [`vela/cli/main.nox`](../vela/cli/main.nox).
  - Created 8 standalone modular plugin packages under `packages/`: `vela-plugin-fs`, `vela-plugin-clipboard`, `vela-plugin-dialog`, `vela-plugin-store`, `vela-plugin-os`, `vela-plugin-http`, `vela-plugin-shell`, `vela-plugin-notification` (`plugin.json`, `nox.json`, `src/plugin.nox`, registered in `.github/workflows/ci.yml`).
  - Verified: `noxc check` across all 8 plugins + registry + CLI, `./build/vela plugin list`, `./build/vela plugin audit packages/vela-plugin-fs/plugin.json --json` (`{"ok":true,...,"warnings":[],"errors":[]}`), `noxc test tests/` -> **`31 passed, 0 failed (31 total)`** (`official_plugins_test: PASS (8/8 official plugins audited)`), and `./build/vela measure-source --json` (`prod_nox_pct: "68.00%"`, `all_nox_pct: "74.47%"`).


## Faz 2 Package 2 — Full 16-Plugin Catalog, Runtime Authorization & WASM Boundary (2026-12-05)

- **16 Official Modular Plugin Packages (`packages/vela-plugin-*`)**:
  - Expanded catalog to 16 packages by adding `sql`, `websocket`, `shortcut`, `autostart`, `deeplink`, `single-instance`, `log`, and `updater` (each audited with `0` errors and `0` warnings).
- **Runtime Loader, CLI & Isolated WASM Boundary**:
  - Created [`vela/plugin/runtime.nox`](../vela/plugin/runtime.nox): `load_and_authorize_project_plugins` (skips disabled plugins, enforces exact `granted_permissions` against `plugin.json`, adds allow grants to `PolicyEngine`) and `WasmPluginBoundary` (verifies `execution_model == "wasm"`, manifest audit, `8..4MiB` size limit, `\x00asm` magic bytes, and constant-time SHA-256).
  - Extended [`vela/plugin/registry.nox`](../vela/plugin/registry.nox) (`set_plugin_enabled`, `read_installed_plugins`), [`vela/cli/main.nox`](../vela/cli/main.nox) (`vela plugin enable <id> [--grant ...]`, `vela plugin disable <id>`), and `.github/workflows/ci.yml`.
- **Full Verification & Source Ratio**:
  - `noxc check` across all 16 plugins, `registry.nox`, `runtime.nox`, `cli/main.nox`, `tests/unit/official_plugins_test.nox`, and `tests/unit/plugin_runtime_and_wasm_boundary_test.nox`, plus `noxc build -o build/vela vela/cli/main.nox`.
  - `./build/vela plugin list` (16/16 listed cleanly).
  - `noxc test tests/`: **`32 passed, 0 failed (32 total)`** (`official_plugins_test: PASS (16/16 official plugins audited)` + `plugin_runtime_and_wasm_boundary_test: PASS`).
  - `./build/vela measure-source --json`: `{"prod_nox_loc":6881,"prod_native_loc":2966,"prod_js_loc":209,"prod_total_loc":10056,"prod_nox_pct":"68.42%","all_nox_loc":10137,"all_exec_loc":13544,"all_nox_pct":"74.84%"}`.


## Release `v0.12.0` & Faz 4 DX CLI + Packaging 2.0 (`0.15.x–0.16.x`) (2026-12-05)

- **Release `v0.12.0`**:
  - Bumped `nox.json` & `VELA_CLI_VERSION` to `0.12.0`, updated `CHANGELOG.md`, committed (`0e3521c`), pushed `main` + tag `v0.12.0`, and submitted via `noxc publish mburakmmm/vela --ref v0.12.0 ... --source mixed` (`submitted: vela (id=a0a0afa4-220e-4f52-b1a9-947886451d51) as @mburakmmm — awaiting approval`).
- **Faz 4 DX CLI & Cross-OS Packaging 2.0**:
  - Extended [`vela/packager/macos.nox`](../vela/packager/macos.nox) (`sign_macos_bundle`, `verify_macos_signature`, `create_macos_dmg`, `verify_macos_dmg` using `/usr/bin/codesign` & `/usr/bin/hdiutil`), [`vela/packager/windows.nox`](../vela/packager/windows.nox) (`render_wix_msi_manifest`), and [`vela/packager/linux.nox`](../vela/packager/linux.nox) (`render_appimage_apprun`, `render_rpm_spec`).
  - Created [`vela/cli/permissions.nox`](../vela/cli/permissions.nox) (`audit_project_permissions`) and wired `vela create`, `vela bundle`, `vela permissions`, `vela icon`, `vela sign`, `vela verify`, plus `--format macos-dmg|windows-msi|linux-rpm|linux-appimage` into [`vela/cli/main.nox`](../vela/cli/main.nox) and `.github/workflows/ci.yml`.
- **Full Verification & Source Ratio**:
  - Live macOS packaging & code-signing contract test ([`tests/contract/macos_dmg_and_sign_test.nox`](../tests/contract/macos_dmg_and_sign_test.nox)): `macos_dmg_and_sign_test: PASS (bytes=1483983)` (Windows `.msi`/NSIS, Linux `.deb`/`.rpm`/AppImage install, and Apple notarization remain `NOT VERIFIED` locally).
  - CLI smoke tests (`./build/vela permissions --json`, `./build/vela icon`), `noxc check` across all Faz 4 files, and `noxc build -o build/vela vela/cli/main.nox` passed.
  - `noxc test tests/`: **`34 passed, 0 failed (34 total)`** (adds `faz4_packaging_and_dx_test` & `macos_dmg_and_sign_test`).
  - `./build/vela measure-source --json`: `{"prod_nox_loc":7141,"prod_native_loc":2966,"prod_js_loc":209,"prod_total_loc":10316,"prod_nox_pct":"69.22%","all_nox_loc":10462,"all_exec_loc":13869,"all_nox_pct":"75.43%"}`.


## P6 Desktop Certification & Supply-Chain Readiness (`NOTICE`, CycloneDX SBOM, 1000-Cycle Endurance) (2026-12-05)

- **Supply-Chain & Legal Artifacts**:
  - Created root [`NOTICE`](../NOTICE), [`vela/packager/sbom.nox`](../vela/packager/sbom.nox) (`generate_cyclonedx_sbom_json`, `generate_sha256_manifest`), and CLI `vela sbom [--out ...] [--artifacts ...]` (wired into [`.github/workflows/ci.yml`](../.github/workflows/ci.yml)).
  - Verified `./build/vela sbom --out build/vela.cdx.json`: `vela sbom: wrote CycloneDX 1.5 SBOM to build/vela.cdx.json`.
- **Frozen Stability & Migration Docs**:
  - Added [`docs/api-stability.md`](api-stability.md) (frozen `noxc 2.2.183+`, `ABI v1`, `Wire 1`, manifest `schema_version = 1`, SemVer/deprecation policy), [`docs/migration.md`](migration.md), and updated [`README.md`](../README.md) / [`README.tr.md`](../README.tr.md).
- **Certification Endurance & Full Suite Verification**:
  - `tests/contract/lifecycle_1000_cycles_test.nox`: `lifecycle_1000_cycles_test: PASS (1000/1000 cycles, 0 leaks)`.
  - `tests/unit/sbom_and_checksum_test.nox`: `sbom_and_checksum_test: PASS (components=19)`.
  - `noxc test tests/`: **`36 passed, 0 failed (36 total)`**.
  - `./build/vela measure-source --json`: `{"prod_nox_loc":7249,"prod_native_loc":2966,"prod_js_loc":209,"prod_total_loc":10424,"prod_nox_pct":"69.54%","all_nox_loc":10687,"all_exec_loc":14094,"all_nox_pct":"75.82%"}`.
  - Remaining `NOT VERIFIED` / deferred items: 30-minute continuous soak, interactive live GUI & installer runs on `windows-x64` / `linux-x64`, Apple notarization, external security audit, and `BLOCKED` Faz 5–6 (`FFI 2.0` + Mobile).


## Linux Live WebKitGTK 4.1 Xvfb & 6/6 Cross-OS CI Green (2026-12-05)

- **Root Cause & Fix ([`native/linux/vela_linux.c`](../native/linux/vela_linux.c))**:
  - Nox runs `.nox` user code on an alternate green-thread stack outside Linux `pthread_getattr_np` bounds, triggering `JSC::sanitizeStackForVM` -> `SIGABRT` inside `WebKitWebView` initialization.
  - Routed all GTK3 / WebKitGTK / JSC calls synchronously onto a dedicated `8 MiB` OS pthread (`gtk_thread` / `gtk_run_sync`) and registered `vela://` as secure + CORS-enabled via `WebKitSecurityManager` (`de53e82`).
- **Observed GitHub Actions Proof (Run `47548583940` + `Security Gates` `47548583979`)**:
  - **6/6 CI jobs passed (`✓`)**: `Windows Leaf Shim (Win32 + WebView2) & C ABI`, `Linux Leaf Shim (WebKitGTK 4.1) & ASan/UBSan ABI`, `macOS Leaf Shim, ASan/UBSan ABI & Contract Suite`, and `Core Nox & Unit Tests` (`ubuntu-latest`, `windows-latest`, `macos-latest`).
  - Live Linux WebKitGTK 4.1 probe (`tests/linux/xvfb_webview_probe.nox` under `xvfb-run`):
    - `vela_abi_test: PASS (ABI v1, caps=0xd3)`
    - `xvfb_webview_probe diag: elapsed_ms=665 step=21 done=true ok=true crashed=false nav_gen=2 calls=1 origin=vela://app args={"ok":true,"echo":{"msg":"live-linux"}}`
    - `xvfb_webview_probe: PASS (origin=vela://app, nav_gen=2)`
  - Live Windows (`WebView2`) interactive GUI and cross-OS installer execution remain `NOT VERIFIED`.


## v0.16.0 P0 Hardening & Executable Plugin Execution (`MIT` Unification, 16-Plugin Handlers, Native Stress, Windows Probe) (2026-12-05)

- **1. License Unification to `MIT`**:
  - Aligned [`NOTICE`](../NOTICE), [`vela/packager/sbom.nox`](../vela/packager/sbom.nox), [`vela/packager/linux.nox`](../vela/packager/linux.nox), [`vela/plugin/sdk.nox`](../vela/plugin/sdk.nox), all 16 `packages/vela-plugin-*/plugin.json` manifests, and test fixtures with root [`LICENSE`](../LICENSE) (`MIT`).
  - Verified `grep -rn "Apache" --exclude-dir=.git --exclude-dir=build --exclude-dir=.nox .` returns `0` matches.
- **2. Real Executable Official Plugin Handlers (`16/16` Plugins, `37` Commands)**:
  - Created [`vela/plugin/official_handlers.nox`](../vela/plugin/official_handlers.nox) (`OfficialPluginServices`, `register_official_plugin_handlers`) wiring all 16 official plugins (`fs`, `clipboard`, `dialog`, `store`, `os`, `http`, `shell`, `notification`, `sql`, `websocket`, `shortcut`, `autostart`, `deeplink`, `single-instance`, `log`, `updater`) to real policy-enforced service execution (SSRF-hardened `http`/`websocket`, allowlisted `shell.exec`, secret-redacting `log`, Ed25519 `updater`, parameterized `sql`, scoped `fs`/`store`).
  - Extended [`vela/plugin/runtime.nox`](../vela/plugin/runtime.nox) with `load_authorize_and_register_project_plugins` bridging verified `vela.plugins.json` grants to `app.dispatcher` and `app.policy`.
  - Added [`tests/unit/official_plugins_e2e_test.nox`](../tests/unit/official_plugins_e2e_test.nox): `official_plugins_e2e_test: PASS (16/16 plugins executed via App + PolicyEngine + CommandDispatcher)`.
- **3. Rate-Limit Bucket Cleanup & Native macOS WKWebView Lifecycle Stress**:
  - Updated `clear_view_limits` in [`vela/ipc/dispatcher.nox`](../vela/ipc/dispatcher.nox) to delete closed WebView buckets (`del self.buckets[webview_id]`) and added `active_bucket_count()`.
  - [`tests/contract/lifecycle_1000_cycles_test.nox`](../tests/contract/lifecycle_1000_cycles_test.nox) now asserts `active_bucket_count() == 0` (`PASS (1000/1000 cycles, 0 leaks)`).
  - Added [`tests/contract/macos_native_lifecycle_stress_test.nox`](../tests/contract/macos_native_lifecycle_stress_test.nox): `macos_native_lifecycle_stress_test: PASS (15/15 live WKWebView cycles, 0 leaks)` exercising 15 real hidden `NSWindow` + `WKWebView` create/JS-Wire-1/teardown cycles.
- **4. Windows WebView2 Live Probe & Origin Normalization (VERIFIED IN CI `47551984029`)**:
  - Fixed `vela://app/` -> `https://vela.app/` URL mapping and `https://vela.app` -> `vela://app` origin normalization in [`native/windows/vela_windows.cpp`](../native/windows/vela_windows.cpp).
  - Created [`tests/windows/webview2_live_probe.nox`](../tests/windows/webview2_live_probe.nox) and wired `WebView2Loader.dll` + `webview2_probe.exe` into [`.github/workflows/ci.yml`](../.github/workflows/ci.yml).
  - Added a strictly-scoped first-chance Vectored Exception Handler (`vela_win_dbg_print_veh`) for `0x40010006` / `0x4001000A` (`DBG_PRINTEXCEPTION_C` / `DBG_PRINTEXCEPTION_WIDE_C` raised by `OutputDebugStringA/W` inside Edge WebView2), working around Nox's Windows VEH exiting on informational debug-print codes (`upstream Nox issue note`: real fault codes continue returning `EXCEPTION_CONTINUE_SEARCH`).
- **5. Full Local Verification (`noxc test tests/` & `measure-source`)**:
  - `noxc test tests/`: **`38 passed, 0 failed (38 total)`**.
  - `./build/vela measure-source --json`: `{"prod_nox_loc":8281,"prod_native_loc":3189,"prod_js_loc":209,"prod_total_loc":11679,"prod_nox_pct":"70.90%","all_nox_loc":12073,"all_exec_loc":15703,"all_nox_pct":"76.88%"}`.


## v0.16.0 P1 Platform Parity, Project-Scoped SBOM & Real `.deb` Packager (2026-12-05)

- **1. Windows Native Clipboard, Dialog, App Menu & Tray ([`native/windows/vela_windows.cpp`](../native/windows/vela_windows.cpp)) (COMPILED & ABI-VERIFIED IN CI `47551984029`)**:
  - Implemented `vela_clipboard_get_text` / `vela_clipboard_set_text` (`OpenClipboard`/`CF_UNICODETEXT`), `vela_dialog_open_file` / `vela_dialog_save_file` (`GetOpenFileNameW`/`GetSaveFileNameW`), `vela_dialog_message_box` (`MessageBoxW`), `vela_menu_set_app_menu` (`CreateMenu` + `WM_COMMAND` -> `VELA_EVENT_MENU_CLICK`), and `vela_tray_set` (`Shell_NotifyIconW` with teardown in `vela_platform_destroy`). Interactive modal file/message dialog UI remains `NOT VERIFIED` in headless CI.
- **2. Linux Native Clipboard & Dialog ([`native/linux/vela_linux.c`](../native/linux/vela_linux.c)) (COMPILED `-Werror` & ASan/UBSan ABI-VERIFIED IN CI `47551984029`)**:
  - Implemented GTK3 `vela_clipboard_get_text` / `vela_clipboard_set_text` (`gtk_clipboard_get` / `gtk_clipboard_wait_for_text`), `vela_dialog_open_file` / `vela_dialog_save_file` (`GtkFileChooserNative`), and `vela_dialog_message_box` (`GtkMessageDialog`), all routed synchronously onto the dedicated GTK pthread via `gtk_run_sync`.
- **3. Project-Scoped CycloneDX 1.5 SBOM ([`vela/packager/sbom.nox`](../vela/packager/sbom.nox), [`vela/cli/main.nox`](../vela/cli/main.nox))**:
  - Added `--dir <project_dir>` support: when `vela.plugins.json` exists, emits only the project's installed plugins with `vela:enabled`, `vela:manifest_sha256`, and `vela:entry_sha256` (`src/plugin.nox`) hashes; framework fallback still hashes both `plugin.json` and `src/plugin.nox`.
  - Updated [`tests/unit/sbom_and_checksum_test.nox`](../tests/unit/sbom_and_checksum_test.nox): verified `2` components for a 1-plugin project, omission of uninstalled plugins, and `vela:entry_sha256` presence.
- **4. Real Linux `.deb` Package Builder & Ubuntu CI Gate ([`vela/packager/linux.nox`](../vela/packager/linux.nox), [`.github/workflows/ci.yml`](../.github/workflows/ci.yml))**:
  - Added `package_linux_deb` creating `DEBIAN/control`, `.desktop`, `usr/bin/<name>`, optional `hicolor` icon, and invoking `/usr/bin/dpkg-deb --build` (raising `ERR_UNSUPPORTED` on non-Debian hosts).
  - Updated [`tests/unit/packager_test.nox`](../tests/unit/packager_test.nox) (`packager_test: PASS`) and wired `vela package --format linux-deb` + `dpkg-deb --info` / `--contents` into Ubuntu CI (**VERIFIED GREEN** in CI `47551984029`: `velademo_0.16.0_amd64.deb` containing `./usr/bin/velademo`, `./usr/share/applications/velademo.desktop`, and `./usr/share/icons/hicolor/512x512/apps/dev.vela.demo.png`).
- **5. Local & Cross-OS CI Verification (`47551984029` + `Security Gates` `47551984117`)**:
  - **6/6 CI jobs passed (`✓`)**: Windows (`vela_abi_test: PASS (ABI v1, caps=0xd3)` + `webview2_live_probe: PASS (origin=vela://app, nav_gen=1)`, `elapsed_ms=2581`), Linux (`xvfb_webview_probe: PASS` + `.deb` verified), macOS (ASan/UBSan + `38/38` tests), and `Core Nox & Unit Tests` (`ubuntu-latest`, `macos-latest`, `windows-latest`).
  - `./build/vela sbom --out build/vela.cdx.json`: `vela sbom: wrote CycloneDX 1.5 SBOM to build/vela.cdx.json`.
  - `./build/vela measure-source --json`: `{"prod_nox_loc":8396,"prod_native_loc":3561,"prod_js_loc":209,"prod_total_loc":12166,"prod_nox_pct":"69.01%","all_nox_loc":12228,"all_exec_loc":16230,"all_nox_pct":"75.34%"}`.

---

## v0.17.0 Security Boundaries, IDE Foundation & Linux .deb Distribution (2026-12-05)

- **1. Trust Boundaries & Atomic Plugin Activation**:
  - Added `HostConsentPolicy` and host-side `updater_now_ms_override` in [`vela/plugin/official_handlers.nox`](../vela/plugin/official_handlers.nox), blocking renderer payload spoofing (`now_ms`, `user_consented`) for updater, global shortcuts, and autostart.
  - Refactored `load_and_authorize_project_plugins` and `load_authorize_and_register_project_plugins` in [`vela/plugin/runtime.nox`](../vela/plugin/runtime.nox) to strict two-phase atomic `_validate_enabled_plugins` before mutating `dispatcher`/`policy`.
- **2. Cross-OS Folder Dialog & `EV_FILE_DROP` / `EV_MENU_CLICK` Routing**:
  - Added `vela_dialog_open_folder` in [`native/include/vela_platform.h`](../native/include/vela_platform.h), [`native/macos/vela_macos.m`](../native/macos/vela_macos.m), [`native/linux/vela_linux.c`](../native/linux/vela_linux.c), and [`native/windows/vela_windows.cpp`](../native/windows/vela_windows.cpp) plus Windows `WM_DROPFILES` -> `VELA_EVENT_FILE_DROP` routing.
  - Wired `"vela.file_drop"` and `"vela.menu_click"` event dispatch into [`vela/core/app.nox`](../vela/core/app.nox) and exposed `dialog.open_folder` + `fs.{mkdir,remove,rename,exists}` across plugin manifests, registry, and handlers.
- **3. IDE Foundation (`ScopedFsService`, `ScopedFsWatcher`, `StreamingProcessRunner`)**:
  - Extended [`vela/services/fs.nox`](../vela/services/fs.nox) (`exists`, `is_dir`, `mkdir`, `remove_file`, `remove_dir`, `rename`, `read_bytes_base64`, `write_bytes_base64`).
  - Created [`vela/services/fs_watch.nox`](../vela/services/fs_watch.nox) and [`vela/services/process_runner.nox`](../vela/services/process_runner.nox), verified via [`tests/unit/ide_services_and_security_test.nox`](../tests/unit/ide_services_and_security_test.nox).
- **4. Linux `.deb` Shim Bundling & Benchmark Version Sync**:
  - Updated [`vela/packager/linux.nox`](../vela/packager/linux.nox) (`shim_path`), [`vela/cli/main.nox`](../vela/cli/main.nox) (`--shim`), and [`.github/workflows/ci.yml`](../.github/workflows/ci.yml) (`dpkg -i` verification), and dynamically synced [`benchmarks/competitors/run_comparison.nox`](../benchmarks/competitors/run_comparison.nox) to `nox.json`.
- **5. Local & Cross-OS CI Verification (COMPLETE — `CI` `47561834343` 6/6 PASS, `Security Gates` `47561834413` PASS)**:
  - **Local (macOS arm64 — PASS)**: `noxc check`, ASan/UBSan `vela_abi_test: PASS (ABI v1, caps=0xff)`, `noxc test tests/` -> `39 passed, 0 failed (39 total)`, `noxc build -o build/vela vela/cli/main.nox`, and `./build/vela measure-source --json` (`prod_nox_loc: 8781` / `69.39%`, `all_nox_pct: 75.77%`).
  - **Cross-OS CI (`47561834343`, commit `7cacd6c`) — 6/6 PASS**: Windows (`vela_abi_test: PASS (ABI v1, caps=0xd3)` + `webview2_live_probe: PASS (origin=vela://app, nav_gen=1)`), Linux (`vela_abi_test: PASS (ABI v1, caps=0xd3)` + `xvfb_webview_probe: PASS (origin=vela://app, nav_gen=2)` + `dpkg -i velademo_0.17.0_amd64.deb` bundling `/usr/lib/velademo/libvela_linux.so` + `/usr/bin/velademo version` -> `vela 0.17.0`), macOS (`✓`), and `Core Nox & Unit Tests` (`ubuntu-latest`, `macos-latest`, `windows-latest`). Tagged `v0.17.0` and submitted via `noxc publish mburakmmm/vela --ref v0.17.0 --source mixed` (`id=a0a0afa4-220e-4f52-b1a9-947886451d51`).

---

## v0.18.0 Real Backends, Embedded PTY, Bounds & Windows MSI (2026-12-05)

- **1. Real `nox.sqlite`, `nox.http`, and `nox.websocket` Backends**:
  - Created [`vela/services/sqlite_store.nox`](../vela/services/sqlite_store.nox) (`ScopedSqliteStore`) and wired real SQLite persistence + `websocket.recv` ([`vela/services/ws_client.nox`](../vela/services/ws_client.nox)) into [`vela/plugin/official_handlers.nox`](../vela/plugin/official_handlers.nox), [`vela/plugin/registry.nox`](../vela/plugin/registry.nox), and [`packages/vela-plugin-websocket/plugin.json`](../packages/vela-plugin-websocket/plugin.json).
  - Added `NoxHttpExecutor` (`nox.http.request` + DNS pinning + response cap) in [`vela/services/http_sidecar.nox`](../vela/services/http_sidecar.nox).
- **2. Cross-OS Window Bounds & Embedded PTY Terminal (`forkpty` / `ConPTY`)**:
  - Extended [`native/include/vela_platform.h`](../native/include/vela_platform.h), [`native/macos/vela_macos.m`](../native/macos/vela_macos.m), [`native/linux/vela_linux.c`](../native/linux/vela_linux.c), [`native/windows/vela_windows.cpp`](../native/windows/vela_windows.cpp), and [`tests/abi/vela_abi_test.c`](../tests/abi/vela_abi_test.c) with `vela_window_get_bounds_json` and `vela_pty_{spawn,write,read,resize,is_alive,close}`.
  - Created [`vela/platform/windows/services.nox`](../vela/platform/windows/services.nox), [`vela/platform/linux/services.nox`](../vela/platform/linux/services.nox), [`vela/services/pty.nox`](../vela/services/pty.nox) (`PtySessionManager`), added `MacOSPtyBackend` in [`vela/platform/macos/services.nox`](../vela/platform/macos/services.nox), `get_bounds_json` in platform `adapter.nox` files, and `resize_window` / `set_window_bounds` in [`vela/core/app.nox`](../vela/core/app.nox).
- **3. Real Windows MSI Packaging & CI Matrix**:
  - Added `render_wix_v3_msi_manifest` + `package_windows_msi` (`candle.exe`/`light.exe`) in [`vela/packager/windows.nox`](../vela/packager/windows.nox), `--format windows-msi` in [`vela/cli/main.nox`](../vela/cli/main.nox), and `VelaDemo-0.18.0.msi` build verification + `-lutil` in [`.github/workflows/ci.yml`](../.github/workflows/ci.yml).
- **4. Verification (COMPLETE — `CI` `47563513431` 6/6 PASS, `Security Gates` `47563513523` PASS)**:
  - **Local (macOS arm64 — PASS)**: `noxc check`, ASan/UBSan `vela_abi_test: PASS (ABI v1, caps=0xff)`, `noxc test tests/` -> `41 passed, 0 failed (41 total)` (including [`v018_backends_and_pty_test.nox`](../tests/unit/v018_backends_and_pty_test.nox) & [`macos_live_pty_and_bounds_test.nox`](../tests/contract/macos_live_pty_and_bounds_test.nox)), `noxc build -o build/vela vela/cli/main.nox` (`vela 0.18.0`), and `./build/vela measure-source --json` (`prod_nox_loc: 9571` / `67.70%`, `all_nox_pct: 74.19%`).
  - **Cross-OS CI (`47563513431`, commit `01b7a0e`) — 6/6 PASS**: Windows (`vela_abi_test: PASS (ABI v1, caps=0xd3)` + `webview2_live_probe: PASS` + WiX Toolset v3.14 **`VelaDemo-0.18.0.msi` (`2236416 bytes`)**), Linux (`velademo_0.18.0_amd64.deb` + `dpkg -i` verified), macOS (`✓`), and `Core Nox & Unit Tests` (`ubuntu-latest`, `macos-latest`, `windows-latest`). Tagged `v0.18.0` and submitted via `noxc publish mburakmmm/vela --ref v0.18.0 --source mixed` (`Release Gate & Publish`: `47564413931`).

---

## v0.19.0 Tauri-Parity Desktop Services, Window Events, SDK & Live Watch (2026-12-05)

- **1. Native Window Lifecycle Events, Drag Region, DevTools & Context Menus**:
  - Extended [`native/include/vela_platform.h`](../native/include/vela_platform.h), [`native/macos/vela_macos.m`](../native/macos/vela_macos.m), [`native/windows/vela_windows.cpp`](../native/windows/vela_windows.cpp), [`native/linux/vela_linux.c`](../native/linux/vela_linux.c), and [`vela/core/app.nox`](../vela/core/app.nox) with `EV_WINDOW_{RESIZED,MOVED,FOCUSED,BLURRED}`, `EV_TRAY_CLICK`, `EV_SHORTCUT`, `vela_window_start_drag`, `vela_webview_open_devtools`, and `vela_menu_popup`.
- **2. Windows & Linux Parity + OS Desktop Backends**:
  - Wired Windows `DwmSetWindowAttribute` (Mica/Acrylic), WebView2 `ClearBrowsingDataAll` / `PrintToPdf` / `CapturePreview`, `CreateMutexW`, `CredWriteW`, `RegisterHotKey`; Linux GTK `drag_drop`, WebKit `webkit_print_operation_print`, `flock`, `notify-send`; macOS `flock`, `Security.framework` Keychain, `NSEvent` shortcut monitor; plus [`vela/services/autostart_power.nox`](../vela/services/autostart_power.nox) (`OsAutostartBackend`) and [`vela/services/shell.nox`](../vela/services/shell.nox) (`open_external_url_live`).
- **3. Typed Frontend SDK & Workspace `vela dev --watch`**:
  - Added `[data-vela-drag-region]` to [`bridge/vela_bridge.js`](../bridge/vela_bridge.js), created [`bridge/vela_sdk.js`](../bridge/vela_sdk.js) & [`bridge/vela_sdk.d.ts`](../bridge/vela_sdk.d.ts), and upgraded [`vela/cli/main.nox`](../vela/cli/main.nox) `_cmd_dev` to workspace-wide `ScopedFsWatcher`.
- **4. Verification**:
  - **Local (macOS arm64 — PASS)**: `noxc check`, `node --check`, ASan/UBSan `vela_abi_test: PASS (ABI v1, caps=0xff)`, `noxc test tests/` -> `43 passed, 0 failed (43 total)` (including [`v019_tauri_parity_test.nox`](../tests/unit/v019_tauri_parity_test.nox) & [`macos_live_v019_parity_test.nox`](../tests/contract/macos_live_v019_parity_test.nox)), `noxc build -o build/vela vela/cli/main.nox` (`vela 0.19.0`), and `./build/vela measure-source --json` (`prod_nox_loc: 10004` / `63.53%`, `all_nox_pct: 70.71%`).
  - **Windows & Linux CI Verification (COMPLETE — `CI` `47631977020` 6/6 PASS, `Security Gates` `47631976966` PASS, `Release Gate & Publish` `47632320637` 4/4 PASS)**:
    - Windows `webview2_live_probe: PASS (origin=vela://app, nav_gen=2)` + `VelaDemo-0.19.0.msi (2260992 bytes)`; Linux `xvfb_webview_probe: PASS (origin=vela://app, nav_gen=2)` + `velademo_0.19.0_amd64.deb` (`dpkg -i` verified). Tagged & released `v0.19.0`.

---

## v0.20.0 Built-in SDK Commands, Custom Protocols, Binary Channels, Capability Globs & Multi-OS Parity (2026-12-06)

- **1. Phase 1 — Built-in SDK Commands, Production Wiring & 3-OS GitHub Release (`1ecba0d`, `CI` `47633616016` 6/6 PASS)**:
  - Added [`vela/core/builtin_commands.nox`](../vela/core/builtin_commands.nox), `WindowControlAdapter` / `MonitorSource`, `OfficialPluginServices.use_production_backends`, `bind_{macos,windows,linux}_plugin_services`, and 3-OS packaging in [`.github/workflows/release.yml`](../.github/workflows/release.yml).
- **2. Phase 2 — Custom Protocols, Binary Channels, Capabilities, Deep-Link C ABI & Unified Build/Dev (`408c154`, `CI` `47635121259` 6/6 PASS)**:
  - Added [`vela/assets/protocol.nox`](../vela/assets/protocol.nox) (`200/206/416`), [`vela/ipc/channel.nox`](../vela/ipc/channel.nox), [`vela/security/capabilities.nox`](../vela/security/capabilities.nox), [`vela/updater/downloader.nox`](../vela/updater/downloader.nox), ESM [`bridge/vela_sdk.esm.js`](../bridge/vela_sdk.esm.js) (`@vela-apps/api`), 3-OS `vela_platform_emit_{deep_link,second_instance}` + macOS `application:openURLs:`, and `vela build` / `vela dev` automation flags in [`vela/cli/main.nox`](../vela/cli/main.nox).
- **3. Phase 3 — Linux GTK Menu/Snapshot/Keychain/Shortcut, Notification Fallbacks & Multi-WebView**:
  - Implemented Linux `GtkMenuBar`, `webkit_web_view_get_snapshot` PNG export, `secret-tool` keychain, and `key-press-event` shortcuts in [`native/linux/vela_linux.c`](../native/linux/vela_linux.c); Windows/macOS notification fallbacks; Multi-WebView `ChildWebViewRecord` lifecycle in [`vela/window/registry.nox`](../vela/window/registry.nox) & [`vela/core/app.nox`](../vela/core/app.nox); bumped manifests to `0.20.0` and updated [`ADR-0006`](adr/ADR-0006-source-ratio-and-shim-budget.md).
- **4. Verification (COMPLETE — `CI` `47638200359` 6/6 PASS, `Security Gates` `47638200527` 2/2 PASS, `Release Gate & Publish` `47638656903` 7/7 PASS)**:
  - **Local (macOS arm64 — PASS)**: `vela_abi_test: PASS (ABI v1, caps=0xff)`, `./build/vela version` -> `vela 0.20.0`, `./build/vela measure-source --json` -> `prod_nox_loc: 11077` (`63.98%`), `all_nox_pct: 71.22%`, `noxc test tests/` -> `47 passed, 0 failed`.

---

## Nox 2.9.0 Integration & Nox Studio Blockers Closure (`VELA-001` & `VELA-002`) (2026-12-11)

- **1. VELA-001 Closed (`README.md`, `README.tr.md`)**:
  - Added `-framework Security` to the macOS shim `clang` quickstart command, synced Nox prerequisites/badges to `2.9.0`, and updated stale `v0.9.0` status text to `v0.20.0+`. Verified exact `README.md` build + ASan/UBSan `./build/vela_abi_test` (`PASS (ABI v1, caps=0xff)`) + `noxc run vela/cli/main.nox -- doctor --json` (`"ok":true,"noxc":"noxc 2.9.0"`).
- **2. VELA-002 Closed — CSP `worker-src`, Real Local-Asset WASM Web Worker & `--reactor` (`vela/security/csp.nox`, `vela/adapters/wasm/bridge.nox`)**:
  - Added `worker-src 'self' <origin>;` to `build_default_csp()` (forbidding `blob:`/`data:` workers).
  - Added `render_wasm_worker_js()` and upgraded `render_wasm_loader_js()` to spawn real `new Worker(...)` handles with `maxPayloadBytes` bounds, `AbortSignal`/timeout cancellation, clean `terminate()`, and Nox 2.9.0 `--target wasm32-freestanding --reactor` (`_initialize`, `nox_reactor_alloc`, `nox_reactor_free`, JS `Number -> BigInt` coercion).
  - Verified live in [`tests/contract/macos_live_wasm_worker_and_reactor_test.nox`](../tests/contract/macos_live_wasm_worker_and_reactor_test.nox) (`PASS ({"ok":true,"mode":"worker","hasReactorAlloc":true,"v1":10,"v2":15,"v3":22,"quotaErr":true,"afterTermErr":true})`).
- **3. Nox 2.9.0 Runtime & Stdlib Integration**:
  - Upgraded [`vela/services/process_runner.nox`](../vela/services/process_runner.nox) from blocking `cmd.run()` to `Command.launch()` -> `Process` with cooperative `proc.try_wait()`, live `proc.kill()` cancellation, and `read_stdout`/`read_stderr` draining (`v021_nox29_and_worker_test: PASS`).
  - Upgraded [`vela/packager/sbom.nox`](../vela/packager/sbom.nox) (`sha256_file` + `create_dir_all`) and [`vela/updater/verifier.nox`](../vela/updater/verifier.nox) (`sha256_file`) for streaming NUL-safe hashing.
  - Updated [`nox.json`](../nox.json) with Nox 2.8.0+ publish metadata (`"ready":true,"problems":[]` on `noxc publish --dry-run --json`), bumped workflows (`ci.yml`, `security.yml`, `release.yml`) to `NOX_VERSION: v2.9.0`, and updated [`nox-hizlandirma.md`](../nox-hizlandirma.md) & [`docs/compatibility.md`](compatibility.md).
- **4. Local Verification on `noxc 2.9.0`**:
  - `noxc test tests/unit/` -> **`32 passed, 0 failed (32 total)`** (`tests/unit/`).
  - Live WASM / Worker / Fuzz -> **`3 passed, 0 failed (3 total)`** (`macos_live_wasm_and_profile_test`, `macos_live_wasm_worker_and_reactor_test`, `wire_and_path_fuzz_test`).
  - `noxc publish --dry-run --json` -> `"ready":true`, `"problems":[]`.
