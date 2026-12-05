# Vela Roadmap

Detailed phase breakdown, acceptance gates, and evidence tracking are maintained in [`todo.md`](todo.md) and [`docs/status.md`](docs/status.md), governed by [`AGENTS.md`](AGENTS.md).

## Vela 1.0 Foundation (`0.0.x` – `0.9.x`, Verified Core Baseline)

- **P0 (`0.0.x`)**: Feasibility, Nox toolchain/FFI probes, repo scaffold, ADRs, versioned C ABI (`vela_platform.h`), macOS arm64 WKWebView leaf shim prototype, source ratio accounting.
- **P1 (`0.1.x`)**: Native Nox core (`AppContext`, lifecycle, strict config, capability policy, CSP/path validation, asset provider, Wire 1 IPC, dispatcher, event bus, window registry), macOS adapter, CLI minimum (`version`, `doctor`, `check`, `measure-source`), vanilla `hello` & `counter` examples.
- **P2 (`0.2.x–0.3.x`)**: Streaming IPC, typed codegen/bindings, async tasks & cancellation, multi-window/profile isolation, `vela new/dev/bindings/build`.
- **P3 (`0.4.x–0.5.x`)**: Desktop services (`dialog`, `fs`, `menu`, `tray`, `clipboard`, `notifications`, `shortcuts`, `shell`, `storage`), optional Vela UI design tokens & components.
- **P4 (`0.6.x–0.8.x`)**: Nyx transport adapter, Nox `wasm32-freestanding` frontend template, P4 services, macOS/Windows/Linux packagers.
- **P5 (`0.9.x`, current `0.9.2`)**: Optional signed updater, NNI plugin ABI, non-blocking `spawn` async IPC loop integration, `vela embed`, default brand icons, 3-OS C ABI adapters, Apple M4 equal-workload competitor benchmark suite (`0.82 MiB`, `326 ms` cold p50, `90 us` IPC p50, `146 us` IPC p99, `69.2 MiB` host RSS).

---

## Vela 2.0 Master Roadmap — Full Native Application Framework (`0.10.x` – `2.0.0`)

**Identity:** *Native power. Web freedom. One framework. Five platforms (`macOS`, `Windows`, `Linux`, `iOS`, `Android`). Built with Nox.*

**Architectural Guardrails:**
- Keep **Vela Core** minimal (`<= 1 MiB` uncompressed binary + shim excl. optional brand icons) and free of unused features via modular plugins.
- System WebView everywhere (no Chromium/Node bundling); default-deny capabilities everywhere.
- Reach Tauri 2.x functional parity across desktop & mobile while letting developers build both backend and frontend (Nyx / Nox WASM / JS frameworks) in Nox.

### Faz 0 (`0.10.x`) — Core Hardening & Acceptance Gates
- Completion-driven OS event loop wakeup (`vela_platform_wake`) replacing polling delays.
- Binary-safe `vela embed` + `AssetProvider.register_base64` (PNG/WASM/WOFF2/NUL-byte exact fidelity).
- Async IPC concurrency, quota, cancellation storm, and error propagation stress suite.
- Full active-window WebKit XPC helper RSS profiling, executable swap/recovery updater tests, and live Windows/Linux desktop WebView contract verification.

### Faz 1 (`0.11.x`) — Native Desktop Window, Effects, Menu & Tray
- `vela.window` (minimize, maximize, fullscreen, focus, always-on-top, state/bounds persistence).
- `vela.webview` (zoom, cookies, print, download isolation, navigation controls).
- `vela.menu`, `vela.tray`, `vela.effects` (macOS vibrancy, Windows Mica/blur, explicit unsupported fallback), `vela.screen`, `vela.theme`, `vela.dragdrop`.

### Faz 2 (`0.12.x–0.14.x`) — Modular Official Plugin Ecosystem
- ~30 independent, capability-gated Nox plugins (`vela-fs`, `vela-dialog`, `vela-clipboard`, `vela-store`, `vela-sql`, `vela-secure-store`, `vela-keychain`, `vela-http`, `vela-websocket`, `vela-upload`, `vela-shell`, `vela-process`, `vela-sidecar`, `vela-opener`, `vela-notification`, `vela-shortcut`, `vela-autostart`, `vela-deeplink`, `vela-single-instance`, `vela-os`, `vela-power`, `vela-window-state`, `vela-positioner`, `vela-updater`, `vela-log`, `vela-args`, plus mobile device plugins).
- Optional integrations with sibling Nox libraries (`Nova`, `Noxen`, `Nyx`, `Feather`, `Vault`, `Quartz`, `Pulse`, `Rune`) without coupling Core.

### Faz 3 — Plugin SDK & Execution Security
- `vela plugin new|add|remove|inspect|audit` CLI workflows and plugin capability manifests.
- Explicit trust distinction: trusted **Nox Native / NNI** plugins vs isolated **WASM** capability-sandboxed plugins.

### Faz 4 (`0.15.x–0.16.x`) — Developer Experience, Bundler & Installers
- `vela create`, HMR `vela dev`, `vela bundle`, `vela icon`, `vela permissions`, `vela sign`, `vela publish`.
- Real installable/uninstallable artifacts: macOS `.app`/`.dmg`/`.pkg` (+ notarization), Windows `.exe`/`.msi`/`.msix`, Linux `.deb`/`.rpm`/`AppImage`.

### Faz 5 (`0.17.x–0.18.x`) — Nox FFI 2.0 & Shim Migration *(Upstream Dependency)*
- Gradually migrate Objective-C, C++, and C platform shims into Nox once upstream Nox FFI 2.0 stabilizes, targeting `>= 95%` production Nox LOC (`>= 98%` stretch) without weakening safety.

### Faz 6 (`0.19.x–2.0.0`) — Vela Mobile (`iOS` & `Android`) *(Upstream Dependency)*
- Android (`System WebView` + JNI + Gradle `.apk`/`.aab`) and iOS (`WKWebView` + UIKit + Xcode `.xcarchive`/`.ipa`) plus mobile device plugins (`biometric`, `geolocation`, `barcode`, `nfc`, `haptics`, `camera`, `share`).
- **2.0 Performance Targets (Apple M4 Minimal Desktop):** `<= 1 MiB` binary+shim (`<= 750 KiB` stretch), `<= 400 KiB` `.tar.gz`, Cold p50 `<= 300 ms`, IPC p50 `<= 100 us` / p99 `<= 200 us`, `>= 10,000 req/s`, Host RSS `<= 65 MiB`, Idle CPU `<= 0.5%`.
