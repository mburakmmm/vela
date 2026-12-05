# Changelog

## 0.9.2 (2026-12-05 — Cross-OS Release Gate Fix & Bridge Cleanup)

- Fixed hardcoded `/tmp/` temporary paths in `tests/unit/plugin_manager_test.nox`, `tests/unit/updater_ed25519_test.nox`, and `tests/unit/services_fs_and_storage_test.nox` (gating `/bin/ln -s` cleanly on Unix) so the full unit suite runs portably across Windows, Linux, and macOS Release Gate CI.
- Added `pendingReplies.delete(reqId)` on timeout inside `bridge/vela_bridge.js` to prevent timed-out WebView2 promises from remaining in the reply map.
- Included `assets/brand` default icons inside `.github/workflows/release.yml` release archives, synced benchmark version label (`0.9.1`), and updated CLI/package version to `0.9.2`.

## 0.9.1 (2026-12-05 — Async IPC Loop, Default Brand Icons & Hot-Path Optimizations)

- Integrated non-blocking `spawn` async IPC execution into standard `App.run()` / `App.process_pending_events()`, fixed navigation cancellation `in_flight` double-decrement, enforced global `max_queued` async task quota, and verified live `NSWindow` + `WKWebView` concurrent async+sync execution (`tests/contract/macos_live_async_ipc_test.nox`, `26/26` tests passing).
- Added default Vela brand icons under `assets/brand/` (`vela-icon.icns`, `vela-icon.ico`, `vela-icon-512.png`, `vela-icon-256.png`) with optional `AppConfig.icon` and `vela package --icon` fallback across macOS, Linux, and Windows packagers (`tests/unit/packager_test.nox`).
- Applied hot-path IPC/runloop optimizations: macOS `VELA_WAKE_SUBTYPE` wakeup coalescing, `q_count > 0` fast-path in `pump_once`, hidden-window activation policy bypass, lock-free main-thread event getters (`lookup_host_main`), `"vela://app"` origin interning, single-pass Wire 1 scanner (`vela/ipc/wire.nox`), and shared JS bridge timeout sweep timer (`bridge/vela_bridge.js`).
- Clean-environment 10-round randomized Apple M4 benchmark (`docs/performance/competitor-comparison-macos-arm64.md`): `0.82 MiB` uncompressed (`0.30 MiB` `.tar.gz`), `326 ms` cold p50, `90 us` IPC p50, **`146 us` IPC p99** (`8,635 req/s`), `69.2 MiB` host RSS.

## 0.9.0 (2026-12-04 — P5 Hardened Platform, 3-OS Leaf ABI & Benchmarks)

- Signed updater verifier (`vela/updater/verifier.nox`) backed by `nox.ed25519` and `nox.crypto.sha256` with key rotation/revocation, expiration, and rollback protection.
- Optional NNI v1 plugin ABI & consent manager (`vela/plugin/manager.nox`).
- Minimized `native/macos/vela_macos.m` (`916 -> 550` native executable LOC, `ADR-0006`) with `VELA_WIN_EPHEMERAL_PROFILE` (`nonPersistentDataStore`), `vela_webview_resource_reply_file`, `vela_webview_snapshot_png`, and instant runloop wakeup (`88–89 us` E2E WKWebView p50 IPC).
- Added Linux (`native/linux/vela_linux.c`, GTK3 + WebKitGTK 4.1) and Windows (`native/windows/vela_windows.cpp`, Win32 + COM STA + WebView2) leaf platform adapters + cross-OS `vela_bridge.js` WebView2 reply correlation; verified C ABI builds across Ubuntu (`linux-native-abi`), Windows (`windows-native-abi`), and macOS (`macos-native-abi`) CI jobs.
- Repeatable release gate (`vela release-gate`) and 6-stack offline visual showcase (`examples/release_showcase/main.nox`: Vanilla, Nox WASM, Nyx RPC, React 19, Vue 3, Svelte 5).
- Live `WKWebView` WASM + ephemeral profile integration test (`tests/contract/macos_live_wasm_and_profile_test.nox`), `vela dev --watch`, deterministic Wire 1 & Apple M4 benchmark suite (`benchmarks/`, `docs/performance/macos-arm64-baseline.md`), equal-workload competitor benchmark (`docs/performance/competitor-comparison-macos-arm64.md`: Vela vs Tauri v2 vs Wails v2 vs Electron 35), and 320+ case fuzz suite (`tests/fuzz/`).

## 0.6.0-dev (P4 Nox-First Frontend & Packaging)

- In-process Nyx UI transport adapter (`vela/adapters/nyx/transport.nox`) and Nox `wasm32-freestanding` loader bridge (`vela/adapters/wasm/bridge.nox`) + `examples/wasm_app/frontend.nox`.
- Capability-gated P4 services (`vela/services/`): `keychain`, `deeplink` (`SingleInstanceGuard`), `drag_drop`, `autostart_power`, and SSRF-hardened `http_sidecar`.
- Production packagers (`vela/packager/`): macOS `.app` bundle builder (`Info.plist`, least-privilege `entitlements.plist`, `@executable_path/../Frameworks` dylib linking), Windows manifest/NSIS generator, Linux `.desktop`/`deb` generator, and CLI `package`/`inspect`/`clean`.

## 0.4.0-dev (P3 Desktop Services & Vela UI)

- Capability-gated P3 services in pure Nox (`vela/services/`): `fs`, `storage` (atomic JSON + versioned migrations), `shell` (URL & process allowlist), `dialog` (expiring grants), `clipboard`, `menu_tray`, `notifications`, and `shortcuts`.
- Optional `vela/ui/` design tokens (`tokens.nox`) and semantic component builders (`components.nox`), kept isolated from minimal `hello` binaries.
- Modern `examples/dashboard/` app with 10,000-row virtualized table, command palette, and dark/light/high-contrast adaptation.

## 0.2.0-dev (P2 Core & Typed IPC)

- Wire 1 chunked streaming with credit-based backpressure, chunk/total byte quotas, and navigation/close revocation (`vela/ipc/stream.nox`).
- Cooperative `CancellationToken`, `TaskDeadline`, and `BoundedTaskExecutor` (max 512 queued tasks, shutdown draining) (`vela/tasks/executor.nox`).
- Multi-window `ProfileRegistry` enforcing trust-domain isolation (`vela/window/profile.nox`) and `examples/multiwindow/`.
- Single-source IDL schema (`vela/codegen/schema.nox`) and deterministic Nox/TypeScript/JS bindings generator with drift detection (`vela/codegen/generator.nox`).
- Expanded Vela CLI (`vela new`, `vela init`, `vela bindings`, `vela check --bindings`, `vela build`, `vela dev`) in `vela/cli/`.

## 0.1.0-dev (P0–P1 Foundation)

- Initial repository scaffold, ADRs (`docs/adr/`), threat model (`docs/security/threat-model.md`), compatibility matrix (`docs/compatibility.md`), and master tracker (`todo.md`).
- Versioned C ABI (`native/include/vela_platform.h`) and macOS arm64 `WKWebView` leaf shim (`native/macos/vela_macos.m`).
- Nox-first core modules (`vela/core`, `vela/security`, `vela/assets`, `vela/ipc`, `vela/events`, `vela/window`, `vela/platform`), minimal JS bridge (`bridge/vela_bridge.js`), CLI (`vela/cli/main.nox`), source ratio tool (`scripts/measure_source.nox`), and vanilla examples (`examples/hello`, `examples/counter`).
