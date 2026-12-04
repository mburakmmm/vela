# Changelog

## 0.1.0-dev (Unreleased)

- Initial repository scaffold, ADRs (`docs/adr/`), threat model (`docs/security/threat-model.md`), compatibility matrix (`docs/compatibility.md`), and master tracker (`todo.md`).
- Versioned C ABI (`native/include/vela_platform.h`) and macOS arm64 `WKWebView` leaf shim (`native/macos/vela_macos.m`).
- Nox-first core modules (`vela/core`, `vela/security`, `vela/assets`, `vela/ipc`, `vela/events`, `vela/window`, `vela/platform`), minimal JS bridge (`bridge/vela_bridge.js`), CLI (`vela/cli/main.nox`), source ratio tool (`scripts/measure_source.nox`), and vanilla examples (`examples/hello`, `examples/counter`).
