# Changelog

## 0.21.0 (2026-12-11 — Nox 2.9.0 Integration, Real WASM Web Worker + --reactor & Studio Blockers)

- **VELA-001 (macOS Quickstart & Docs Sync)**:
  - Added `-framework Security` to the macOS shim `clang` build command in [`README.md`](README.md) and [`README.tr.md`](README.tr.md), updated Nox badge/prerequisites to `2.9.0`, and aligned platform status descriptions (`v0.20.0+`).
- **VELA-002 (CSP `worker-src`, Real WASM Web Worker & Nox 2.9.0 `--reactor`)**:
  - Updated [`build_default_csp`](vela/security/csp.nox) to emit `worker-src 'self' <origin>;` while continuing to forbid `blob:`/`data:` workers.
  - Added `render_wasm_worker_js()` and upgraded `render_wasm_loader_js()` in [`vela/adapters/wasm/bridge.nox`](vela/adapters/wasm/bridge.nox) to spawn real `new Worker(...)` handles with bounded payloads, `AbortSignal`/timeout cancellation, clean `terminate()`, and Nox 2.9.0 `--target wasm32-freestanding --reactor` (`_initialize`, `nox_reactor_alloc`, `nox_reactor_free`, JS `BigInt` coercion).
  - Verified live in [`tests/contract/macos_live_wasm_worker_and_reactor_test.nox`](tests/contract/macos_live_wasm_worker_and_reactor_test.nox).
- **Nox 2.9.0 Runtime, Stdlib & CI Integration**:
  - Upgraded [`StreamingProcessRunner`](vela/services/process_runner.nox) to `Command.launch()` -> `Process` (`try_wait()`, live `proc.kill()`, `read_stdout`/`read_stderr`), [`sbom.nox`](vela/packager/sbom.nox) and [`verifier.nox`](vela/updater/verifier.nox) to streaming NUL-safe `nox.crypto.sha256_file`, and [`nox.json`](nox.json) with Nox 2.8.0+ publish metadata.
  - Upgraded GitHub Actions workflows ([`ci.yml`](.github/workflows/ci.yml), [`security.yml`](.github/workflows/security.yml), [`release.yml`](.github/workflows/release.yml)) to `NOX_VERSION: v2.9.0` with LLVM `lld` (`wasm-ld`) linking; verified `CI` (`6/6 PASS`) and `Security Gates` (`2/2 PASS`).

## 0.20.0 (2026-12-06 — Built-in SDK Commands, Custom Protocols, Binary Channels, Capability Globs, 3-OS Release & Linux/Multi-WebView Parity)

- **Phase 1 — Built-in SDK Commands, Production Plugin Wiring & 3-OS Release Pipeline**:
  - Added [`vela/core/builtin_commands.nox`](vela/core/builtin_commands.nox) (`vela.window.{start_drag,set_title,set_bounds,close,open_devtools}` + `pty.{spawn,write,read,resize,close}`) and [`WindowControlAdapter`](vela/platform/adapter.nox) / [`MonitorSource`](vela/platform/adapter.nox).
  - Added `OfficialPluginServices.use_production_backends` / `use_real_network_backends` in [`vela/plugin/official_handlers.nox`](vela/plugin/official_handlers.nox) plus `bind_{macos,windows,linux}_plugin_services` in `vela/platform/*/services.nox`.
  - Expanded [`.github/workflows/release.yml`](.github/workflows/release.yml) into parallel macOS, Linux (`.deb` + `.tar.gz`), and Windows (`.msi` + `.zip`) packaging jobs merged into unified GitHub Releases.
- **Phase 2 — Core Protocols, Binary Channels, Capabilities & Dev/Build DX**:
  - Added [`vela/assets/protocol.nox`](vela/assets/protocol.nox) (`CustomProtocolRegistry`, `slice_range_response` HTTP 200/206/416) and [`vela/ipc/channel.nox`](vela/ipc/channel.nox) (`ChannelRegistry` JSON + binary streaming frames) integrated into [`vela/core/app.nox`](vela/core/app.nox).
  - Added [`vela/security/capabilities.nox`](vela/security/capabilities.nox) (`parse_capability_json`, ReDoS-safe `glob_match`, `ScopeRegistry`) and [`vela/updater/downloader.nox`](vela/updater/downloader.nox) (`UpdaterRunner` + `NoxHttpUpdateFetcher` + `UpdateProgressSink`).
  - Extended [`bridge/vela_bridge.js`](bridge/vela_bridge.js) (`invokeBinary`, `createChannel`), [`bridge/vela_sdk.js`](bridge/vela_sdk.js) (`channelsApi`, `updaterApi`, `onDeepLink`, `onSecondInstance`), and created ESM [`bridge/vela_sdk.esm.js`](bridge/vela_sdk.esm.js) + [`bridge/package.json`](bridge/package.json) (`@vela-apps/api`).
  - Added `vela_platform_emit_deep_link` & `vela_platform_emit_second_instance` across all 3 C ABI shims (`application:openURLs:` on macOS) and upgraded `vela build` (`--embed-dir`, `--bindings`) & `vela dev` (`--before-dev`, `--auto-embed`) in [`vela/cli/main.nox`](vela/cli/main.nox).
- **Phase 3 — Linux Parity, Windows/macOS Notification Fallbacks & Multi-WebView Architecture**:
  - Implemented Linux GTK3 `GtkMenuBar` (`vela_menu_set_app_menu`), `webkit_web_view_get_snapshot` PNG export (`vela_webview_snapshot_png`), `secret-tool` keychain backend (`vela_keychain_{set,has,delete}`), and `key-press-event` shortcuts (`vela_shortcut_{register,unregister}`) in [`native/linux/vela_linux.c`](native/linux/vela_linux.c).
  - Added active-HWND balloon notification fallback on Windows ([`native/windows/vela_windows.cpp`](native/windows/vela_windows.cpp)) and `VELA_ALLOW_OSASCRIPT_NOTIFY=1` opt-in `osascript` notification fallback on unbundled macOS binaries ([`native/macos/vela_macos.m`](native/macos/vela_macos.m)).
  - Added Multi-WebView child registry (`ChildWebViewRecord`, `attach_child_webview`, `resize_child_webview`, `detach_child_webview`, cascade cleanup) in [`vela/window/registry.nox`](vela/window/registry.nox) & [`vela/core/app.nox`](vela/core/app.nox), and documented source ratio measurements in [`ADR-0006`](docs/adr/ADR-0006-source-ratio-and-shim-budget.md).
- **Verification**:
  - Added `tests/unit/v020_builtin_and_production_wiring_test.nox`, `tests/contract/macos_live_v020_sdk_wiring_test.nox`, `tests/unit/v020_phase2_dx_and_core_test.nox`, and `tests/unit/v020_phase3_multiwebview_and_parity_test.nox` (`47 passed, 0 failed`).

## 0.19.0 (2026-12-05 — Tauri-Parity Desktop Services, Window Events, SDK & Live Watch)

- **Native Window Events, Drag Region, DevTools & Context Menu / Tray Click**:
  - Extended `native/include/vela_platform.h` (`VELA_EVENT_WINDOW_{RESIZED,MOVED,FOCUSED,BLURRED}`, `VELA_EVENT_TRAY_CLICK`, `VELA_EVENT_SHORTCUT`) and wired all 6 events through `vela/core/app.nox` (`EventBus`) across macOS, Windows, and Linux.
  - Added `vela_window_start_drag` (`performWindowDragWithEvent:`, `WM_NCLBUTTONDOWN`/`HTCAPTION`, `gtk_window_begin_move_drag`), `vela_webview_open_devtools`, and `vela_menu_popup` + tray click events across all 3 OS shims and `adapter.nox`.
- **Windows & Linux Native Feature Parity**:
  - Windows (`native/windows/vela_windows.cpp`): implemented DWM Mica/Acrylic system backdrop (`DwmSetWindowAttribute`), WebView2 `ClearBrowsingDataAll`, `PrintToPdf`, and `CapturePreview` PNG snapshot.
  - Linux (`native/linux/vela_linux.c`): implemented GTK file drag-drop (`gtk_drag_dest_set` + `text/uri-list`) and WebKitGTK `webkit_print_operation_print` PDF export.
- **Real OS Services (`single-instance`, `keychain`, `notification`, `shortcut`, `autostart`, `shell`)**:
  - Implemented OS `flock` / Windows `CreateMutexW` single-instance lock, macOS `Security.framework` Keychain / Windows `CredWriteW` Credential Manager, tray/notify-send notifications, Windows `RegisterHotKey` / macOS local key monitor shortcuts, `OsAutostartBackend` (`LaunchAgents` / XDG autostart / `HKCU\...\Run` in `vela/services/autostart_power.nox`), and metacharacter-hardened `open_external_url_live` (`vela/services/shell.nox`).
- **Typed Frontend SDK & Workspace `vela dev --watch`**:
  - Added `[data-vela-drag-region]` support to `bridge/vela_bridge.js` and created `bridge/vela_sdk.js` + `bridge/vela_sdk.d.ts` (`windowApi`, `fsApi`, `dialogApi`, `clipboardApi`, `shellApi`, `notificationApi`, `storeApi`, `eventsApi`, `ptyApi`).
  - Upgraded `vela dev --watch` (`vela/cli/main.nox`) to workspace-wide `ScopedFsWatcher` monitoring with `--dir` and `--dev-url`.
- **Verification**:
  - Added `tests/unit/v019_tauri_parity_test.nox` and `tests/contract/macos_live_v019_parity_test.nox`.

## 0.18.0 (2026-12-05 — Real SQLite/HTTP/WebSocket Backends, Embedded PTY, Bounds & Windows MSI)

- **Real Nox Stdlib Plugin Backends (`nox.sqlite`, `nox.http`, `nox.websocket`)**:
  - Created `vela/services/sqlite_store.nox` (`ScopedSqliteStore` backed by `nox.sqlite` with 0-based positional `?` parameter binding and strict identifier validation) and wired it into `sql.execute` / `sql.query` in `vela/plugin/official_handlers.nox`.
  - Added `NoxHttpExecutor` (`nox.http.request` + DNS pinning + response byte cap) in `vela/services/http_sidecar.nox`.
  - Created `vela/services/ws_client.nox` (`WebSocketTransport`, `InMemoryWebSocketTransport`, `NoxWebSocketTransport` via `nox.websocket`) and added `websocket.recv` to `packages/vela-plugin-websocket` and `vela/plugin/registry.nox`.
- **Cross-OS Embedded PTY Terminal & Window Bounds**:
  - Added `vela_window_get_bounds_json` and `vela_pty_{spawn,write,read,resize,is_alive,close}` to `native/include/vela_platform.h`, `native/macos/vela_macos.m` (`forkpty` + `NSWindow`), `native/linux/vela_linux.c` (`forkpty` + GTK pthread bounds), and `native/windows/vela_windows.cpp` (`ConPTY` `CreatePseudoConsole` + `GetWindowRect`).
  - Created `vela/platform/windows/services.nox`, `vela/platform/linux/services.nox`, `vela/services/pty.nox` (`PtySessionManager` with shell allowlist, scoped `cwd`, capability policy, and `close_all()`), updated `vela/platform/macos/services.nox` (`MacOSPtyBackend`) and platform `adapter.nox` (`get_bounds_json`), and added `resize_window` / `set_window_bounds` to `vela/core/app.nox`.
- **Real Windows WiX v3.14 MSI Packager & CI Verification**:
  - Added `render_wix_v3_msi_manifest` and `package_windows_msi` (`candle.exe` / `light.exe`) to `vela/packager/windows.nox`, wired `--format windows-msi` in `vela/cli/main.nox`, and added real `VelaDemo-0.18.0.msi` packaging verification in `.github/workflows/ci.yml`.
- **Verification**:
  - Added `tests/unit/v018_backends_and_pty_test.nox` and `tests/contract/macos_live_pty_and_bounds_test.nox`.

## 0.17.0 (2026-12-05 — Security Boundaries, IDE Foundation & Linux .deb Distribution)

- **Trust Boundaries & Two-Phase Atomic Plugin Loading**:
  - Added host-managed `HostConsentPolicy` and `updater_now_ms_override` in `vela/plugin/official_handlers.nox` so updater cooldowns, global shortcuts, and autostart consent can no longer be spoofed via renderer payload fields (`now_ms`, `user_consented`).
  - Refactored `load_and_authorize_project_plugins` and `load_authorize_and_register_project_plugins` in `vela/plugin/runtime.nox` into strict two-phase atomic validation (`_validate_enabled_plugins` before mutating `dispatcher`/`policy`).
- **End-to-End Native Event Routing & Cross-OS Folder Dialog**:
  - Wired `EV_FILE_DROP` (`"vela.file_drop"`) and `EV_MENU_CLICK` (`"vela.menu_click"`) into `vela/core/app.nox` (`EventBus` dispatch in `process_pending_events` and `process_pending_events_async`).
  - Added `vela_dialog_open_folder` across `native/include/vela_platform.h`, `native/macos/vela_macos.m` (`NSOpenPanel`), `native/linux/vela_linux.c` (`GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER` on GTK pthread), and `native/windows/vela_windows.cpp` (`IFileOpenDialog` `FOS_PICKFOLDERS`), plus `WM_DROPFILES` -> `VELA_EVENT_FILE_DROP` on Windows.
  - Exposed `dialog.open_folder` and `fs.{mkdir,remove,rename,exists}` in official plugin manifests, registry, and handlers.
- **IDE Foundation Services**:
  - Extended `ScopedFsService` (`vela/services/fs.nox`) with `exists`, `is_dir`, `mkdir`, `remove_file`, `remove_dir`, `rename`, `read_bytes_base64`, and `write_bytes_base64`.
  - Added `ScopedFsWatcher` (`vela/services/fs_watch.nox`) for workspace snapshot/diff polling (skipping `.git`, `build`, `node_modules`, `.nox`, `dist`) and `StreamingProcessRunner` (`vela/services/process_runner.nox`) for allowlisted async command streaming & cancellation.
- **Linux `.deb` Shim Packaging & Benchmark Sync**:
  - Updated `package_linux_deb` (`vela/packager/linux.nox`) and `vela package --shim` (`vela/cli/main.nox`) to bundle `libvela_linux.so` into `usr/lib/<app>/`, and added `sudo dpkg -i` runtime verification in `.github/workflows/ci.yml`.
  - Updated `benchmarks/competitors/run_comparison.nox` to read the Vela version dynamically from `nox.json` and synced `docs/performance/competitor-comparison-macos-arm64.md` to `0.16.0`.

## 0.16.0 (2026-12-05 — P0/P1 Hardening, Executable Plugins, Cross-OS Parity & Packaging)

- **Unified License (`MIT`) & Project-Scoped CycloneDX SBOM**:
  - Unified `NOTICE`, `vela/packager/sbom.nox`, `vela/packager/linux.nox`, `vela/plugin/sdk.nox`, and all 16 official `packages/vela-plugin-*/plugin.json` manifests to `MIT`.
  - Updated `vela sbom [--dir <project_dir>]` to emit only project-installed plugins from `vela.plugins.json` with `vela:enabled`, `vela:manifest_sha256`, and `vela:entry_sha256` digests.
- **Executable Official Plugin Handlers (`16/16` Plugins, `37` Commands)**:
  - Added `vela/plugin/official_handlers.nox` (`OfficialPluginServices`, `register_official_plugin_handlers`) and `load_authorize_and_register_project_plugins` in `vela/plugin/runtime.nox`, wiring all 16 official plugins end-to-end through `App`, `PolicyEngine`, and `CommandDispatcher` (`tests/unit/official_plugins_e2e_test.nox`).
- **Endurance & Rate-Limit Leak Fixes**:
  - Fixed `CommandDispatcher.clear_view_limits` to delete closed WebView buckets (`active_bucket_count() == 0` verified in `lifecycle_1000_cycles_test.nox`) and added `tests/contract/macos_native_lifecycle_stress_test.nox` (`15/15` live hidden `NSWindow`/`WKWebView` create/Wire-1/close cycles, `0` leaks).
- **Cross-OS Leaf Parity & Live Probes**:
  - Windows (`native/windows/vela_windows.cpp`): fixed `vela://app/` URL mapping + `https://vela.app` -> `vela://app` origin normalization, added `tests/windows/webview2_live_probe.nox`, and implemented Win32 Clipboard, File/Message Dialogs, App Menu (`WM_COMMAND`), and System Tray (`Shell_NotifyIconW`).
  - Linux (`native/linux/vela_linux.c`, `vela/packager/linux.nox`): implemented GTK3 Clipboard and `GtkFileChooserNative`/`GtkMessageDialog` routed on the dedicated GTK pthread, plus `package_linux_deb` (`dpkg-deb --build`) wired into Ubuntu CI (`38/38` local tests passing).

## 0.15.0 (2026-12-05 — Faz 4 DX/Packaging 2.0 & P6 Certification Readiness)

- **Faz 4 DX CLI & Cross-OS Packaging 2.0 (`0.15.x`)**:
  - Extended `vela/packager/macos.nox` (`sign_macos_bundle`, `verify_macos_signature`, `create_macos_dmg` UDZO, `verify_macos_dmg` — live macOS `.app` + ad-hoc `codesign` + `.dmg` verified at `1.49 MB` in `tests/contract/macos_dmg_and_sign_test.nox`), `vela/packager/windows.nox` (`render_wix_msi_manifest` WiX v4 `.wxs`), and `vela/packager/linux.nox` (`render_appimage_apprun`, `render_rpm_spec`).
  - Added `vela/cli/permissions.nox` (`audit_project_permissions`) and wired `vela create`, `vela bundle`, `vela permissions`, `vela icon`, `vela sign`, `vela verify`, and `macos-dmg|windows-msi|linux-rpm|linux-appimage` package formats (`tests/unit/faz4_packaging_and_dx_test.nox`).
- **P6 Supply Chain, Stability Contracts & 1000-Cycle Endurance**:
  - Created `NOTICE`, `vela/packager/sbom.nox` (`vela sbom` CLI outputting CycloneDX 1.5 JSON with SHA-256 checksums for artifacts + all 16 official plugins), `docs/api-stability.md`, `docs/migration.md`, and updated `README.md` / `README.tr.md`.
  - Added `tests/unit/sbom_and_checksum_test.nox` and `tests/contract/lifecycle_1000_cycles_test.nox` (`1000/1000 cycles, 0 leaks`; `36/36` tests passing).

## 0.12.0 (2026-12-05 — Faz 2 & Faz 3 Official Modular Plugins, Runtime Loader & WASM Boundary)

- **Official Modular Plugin Packages (`packages/vela-plugin-*`)**:
  - Added 16 standalone modular official plugin packages (`fs`, `clipboard`, `dialog`, `store`, `os`, `http`, `shell`, `notification`, `sql`, `websocket`, `shortcut`, `autostart`, `deeplink`, `single-instance`, `log`, `updater`), each passing `audit_plugin_manifest` with `0` errors and `0` warnings.
- **Runtime Authorization, Project Catalog & WASM Boundary**:
  - Created `vela/plugin/registry.nox` (`official_plugin_catalog`, `find_official_plugin`, `add_plugin_to_project`, `remove_plugin_from_project`, `set_plugin_enabled`, managing `vela.plugins.json` with default-deny `enabled: false` and `granted_permissions: []`).
  - Created `vela/plugin/runtime.nox` (`load_and_authorize_project_plugins` enforcing explicit consent before `PolicyEngine.add_allow`, and `WasmPluginBoundary` validating `\x00asm` magic bytes, `8..4MiB` limits, and constant-time SHA-256).
  - Wired `vela plugin list|add|remove|enable|disable` into `vela/cli/main.nox` (`32/32` tests passing).

## 0.11.0 (2026-12-05 — Vela 2.0 Faz 0 Core Hardening, Faz 1 Desktop/WebView APIs & Plugin SDK)

- **Faz 0 Core Hardening (`0.10.x`)**:
  - Added completion-driven main-thread event loop wakeup (`vela_platform_wake` across macOS, Linux, Windows + `App._await_and_wake`), binary-safe `vela embed` / `AssetProvider.register_base64`, 64-task concurrent async IPC stress & navigation cancellation storm verification (`tests/contract/async_ipc_stress_test.nox`), atomic binary updater swap with auto-rollback (`verify_post_update_or_rollback`), active-window `WKWebView` XPC helper RSS measurement (`71.5 MiB` median XPC RSS / `141.0 MiB` combined vs Electron `341.8 MiB`), and headless Xvfb WebKitGTK CI probe (`tests/linux/xvfb_webview_probe.nox`).
- **Faz 1 Desktop & WebView APIs (`0.11.x`)**:
  - Implemented `vela_window_set_state` (minimize/maximize/restore/fullscreen/focus/always-on-top), `vela_window_set_effect` (macOS `NSVisualEffectView` sidebar/HUD/none + explicit `ERR_UNSUPPORTED` on Mica/Acrylic), `vela_platform_system_theme`, `vela_webview_set_zoom` (`25..500%`), `vela_webview_nav_action` (reload/back/forward/stop), `vela_webview_clear_data`, `vela_webview_print_pdf`, `vela_window_set_drag_drop`, `vela_screen_get_monitors_json`, `vela_screen_cursor_pos_json`, `vela_menu_set_app_menu`, and `vela_tray_set`.
  - Added pure-Nox `vela/services/screen.nox`, `vela/services/menu_tray.nox` (`serialize_menu_spec`), `vela/webview/policy.nox` (`CookiePolicy`, default-deny `DownloadPolicy`), and verified live macOS AppKit/`WKWebView` + `%PDF-` print behavior (`tests/contract/macos_window_effects_test.nox`, `30/30` tests passing).
- **Faz 2/3 Plugin SDK CLI Foundation**:
  - Added `vela/plugin/sdk.nox` (`in-process`, `nni`, `wasm`) and `vela plugin new|inspect|audit` CLI commands (`tests/unit/plugin_sdk_test.nox`).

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
