# Vela Roadmap

Detailed phase breakdown, acceptance gates, and evidence tracking are maintained in [`todo.md`](todo.md) and [`docs/status.md`](docs/status.md), governed by [`AGENTS.md`](AGENTS.md).

- **P0 (0.0.x)**: Feasibility, Nox toolchain/FFI probes, repo scaffold, ADRs, versioned C ABI (`vela_platform.h`), macOS arm64 WKWebView leaf shim prototype, source ratio accounting.
- **P1 (0.1.x)**: Native Nox core (`AppContext`, lifecycle, strict config, capability policy, CSP/path validation, asset provider, Wire 1 IPC, dispatcher, event bus, window registry), macOS adapter, CLI minimum (`version`, `doctor`, `check`, `measure-source`), vanilla `hello` & `counter` examples.
- **P2 (0.2.x–0.3.x)**: Streaming IPC, typed codegen/bindings, async tasks & cancellation, multi-window/profile isolation, `vela new/dev/bindings/build`.
- **P3 (0.4.x–0.5.x)**: Desktop services (`dialog`, `fs`, `menu`, `tray`, `clipboard`, `notifications`, `shortcuts`, `shell`, `storage`), optional Vela UI design tokens & components.
- **P4 (0.6.x–0.8.x)**: Nyx transport adapter, Nox `wasm32-freestanding` frontend template, P4 services, macOS/Windows/Linux packagers.
- **P5 (0.9.x)**: Optional signed updater, NNI plugin ABI, security audit, shim minimization, competitor benchmark suite, >=95% Nox source ratio gate.
- **P6 (1.0.0)**: Stable certification, frozen contracts, SBOM/provenance, Tier 1 signed releases.
