# Changelog

## 0.2.0-dev (Unreleased — P2 Core & Typed IPC)

- Wire 1 chunked streaming with credit-based backpressure, chunk/total byte quotas, and navigation/close revocation (`vela/ipc/stream.nox`).
- Cooperative `CancellationToken`, `TaskDeadline`, and `BoundedTaskExecutor` (max 512 queued tasks, shutdown draining) (`vela/tasks/executor.nox`).
- Multi-window `ProfileRegistry` enforcing trust-domain isolation (`vela/window/profile.nox`) and `examples/multiwindow/`.
- Single-source IDL schema (`vela/codegen/schema.nox`) and deterministic Nox/TypeScript/JS bindings generator with drift detection (`vela/codegen/generator.nox`).
- Expanded Vela CLI (`vela new`, `vela init`, `vela bindings`, `vela check --bindings`, `vela build`, `vela dev`) in `vela/cli/`.

## 0.1.0-dev (P0–P1 Foundation)

- Initial repository scaffold, ADRs (`docs/adr/`), threat model (`docs/security/threat-model.md`), compatibility matrix (`docs/compatibility.md`), and master tracker (`todo.md`).
- Versioned C ABI (`native/include/vela_platform.h`) and macOS arm64 `WKWebView` leaf shim (`native/macos/vela_macos.m`).
- Nox-first core modules (`vela/core`, `vela/security`, `vela/assets`, `vela/ipc`, `vela/events`, `vela/window`, `vela/platform`), minimal JS bridge (`bridge/vela_bridge.js`), CLI (`vela/cli/main.nox`), source ratio tool (`scripts/measure_source.nox`), and vanilla examples (`examples/hello`, `examples/counter`).
