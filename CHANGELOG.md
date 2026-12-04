# Changelog

## 0.9.0-dev (Unreleased — P5 Hardened Platform, Fuzzing & Optimization)

- Signed updater verifier (`vela/updater/verifier.nox`) backed by `nox.ed25519` and `nox.crypto.sha256` with key rotation/revocation, expiration, and rollback protection.
- Optional NNI v1 plugin ABI & consent manager (`vela/plugin/manager.nox`).
- Minimized `native/macos/vela_macos.m` (`916 -> 550` native executable LOC, `ADR-0006`) with `VELA_WIN_EPHEMERAL_PROFILE` (`nonPersistentDataStore`), `vela_webview_resource_reply_file`, and instant runloop wakeup (`89 us` E2E WKWebView p50 IPC).
- Live `WKWebView` WASM + ephemeral profile integration test (`tests/contract/macos_live_wasm_and_profile_test.nox`), `vela dev --watch`, deterministic Wire 1 & Apple M4 benchmark suite (`benchmarks/`, `docs/performance/macos-arm64-baseline.md`), and 320+ case fuzz suite (`tests/fuzz/`).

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
