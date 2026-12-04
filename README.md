<div align="center">

# Vela

**Native power. Web freedom. Built with Nox.**

[![CI](https://github.com/mburakmmm/vela/actions/workflows/ci.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/ci.yml)
[![Security](https://github.com/mburakmmm/vela/actions/workflows/security.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/security.yml)
[![Release](https://github.com/mburakmmm/vela/actions/workflows/release.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/release.yml)
[![Nox](https://img.shields.io/badge/Nox-2.2.183-blue)](https://github.com/mburakmmm/nox-lang)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

[English](README.md) · [Türkçe](README.tr.md) · [Roadmap](todo.md) · [Status & Evidence](docs/status.md) · [Threat Model](docs/security/threat-model.md)

</div>

---

Vela is a security-first, ahead-of-time (AOT) compiled desktop application framework written in [Nox](https://github.com/mburakmmm/nox-lang). It pairs native Nox binaries with OS system WebViews (`WKWebView` on macOS, `WebView2` on Windows, `WebKitGTK` on Linux) — shipping **zero bundled Chromium**, **zero Node.js runtime**, and **no hidden local HTTP server** in production apps.

> **Current Stage:** `v0.9.0` (P5 prerelease published to Nox package index, pre-1.0 hardening in progress) — Live GUI, async IPC, WASM (`34 KiB`), 6-stack showcase (Vanilla, Nox WASM, Nyx, React 19, Vue 3, Svelte 5), and equal-workload competitor benchmarks verified on `macos-arm64`; Linux (`WebKitGTK 4.1`) & Windows (`WebView2`) C ABI + unit tests verified in CI. See [`docs/compatibility.md`](docs/compatibility.md).

## Why Vela?

| Pillar | What Vela Enforces |
|---|---|
| **Nox-First Architecture** | 100% of app lifecycle, strict config, capability policy, CSP, asset routing, Wire 1 IPC, and CLI logic lives in statically typed `.nox` modules. |
| **System WebView Only** | Uses OS WebViews via a tiny versioned C ABI ([`vela_platform.h`](native/include/vela_platform.h)) with zero permission or business logic in native shims. |
| **Default-Deny Security** | Empty capability set at boot, frozen policy on `start()`, host-verified main-frame + origin + `nav_generation` provenance, and strict Wire 1 quotas. |
| **Zero-Server Origin** | Assets are served over custom platform origins (`vela://app/...`) via `WKURLSchemeHandler` — no `file://` disk escape, no production HTTP listener. |
| **Tiny Native Footprint** | Measured `0.9.0` minimal `macos-arm64` bundle: `0.65 MiB` uncompressed (`vela-hello` + `libvela_macos.dylib`), `0.23 MiB` `.tar.gz`, `88–97 us` live `WKWebView` 1 KiB IPC p50. |

## Architecture

```mermaid
flowchart LR
    UI["Renderer WebView\n(vela://app)"] -->|"Wire 1 JSON"| Bridge["bridge/vela_bridge.js\n(No Policy Logic)"]
    Bridge -->|"WKScriptMessageHandlerWithReply"| Shim["native/macos/vela_macos.m\n(Leaf C ABI v1)"]
    Shim -->|"Main-Frame + Origin + nav_gen"| Policy["vela/security/policy.nox\n(Default-Deny + Frozen)"]
    Policy -->|"Rate & Quota Check"| Dispatch["vela/ipc/dispatcher.nox\n(Typed CommandHandler)"]
    Dispatch --> Handler["Nox App Handlers\n(examples/hello, counter)"]
    Assets["vela/assets/provider.nox\n(Canonical Path + CSP)"] -->|"WKURLSchemeHandler"| UI
```

## Example (`examples/hello/main.nox`)

```nox
import nox.fs
import nox.json
from nox.json import JsonValue
from vela.core.app import App
from vela.core.config import AppConfig, WindowSpec
from vela.ipc.dispatcher import CMD_READ, CommandContext, CommandSpec
from vela.platform.macos.adapter import MacOSPlatformAdapter

class EchoHandler:
    def handle(self, ctx: CommandContext) -> str:
        msg: str = "hello"
        v: JsonValue = nox.json.parse(ctx.args_json)
        if nox.json.is_object(v):
            v_msg: JsonValue = nox.json.get_or_null(v, "message")
            if nox.json.is_string(v_msg):
                msg = nox.json.read_str(v_msg)
        return "{\"echo\":" + nox.json.dump_string(msg) + ",\"runtime\":\"nox-aot\"}"

win: WindowSpec = WindowSpec("main", "Vela Hello", 900, 620)
cfg: AppConfig = AppConfig("dev.vela.hello", "0.1.0", win)
app: App = App(cfg, MacOSPlatformAdapter())

app.register_command(CommandSpec("app.echo", CMD_READ), EchoHandler())
app.grant_command("app.echo", "main")
app.register_asset("/index.html", nox.fs.read_to_string("examples/hello/assets/index.html"))
app.register_asset("/vela_bridge.js", nox.fs.read_to_string("bridge/vela_bridge.js"))

app.start()
app.create_window(win)
app.run()
```

## Quick Start (macOS arm64)

Prerequisites: [`noxc 2.2.183+`](https://github.com/mburakmmm/nox-lang) and Xcode Command Line Tools (`clang`).

```sh
# 1. Build the macOS leaf native shim
mkdir -p build
clang -shared -fobjc-arc -Wall -Wextra -Werror \
  -framework Cocoa -framework WebKit \
  -I native/include native/macos/vela_macos.m \
  -o build/libvela_macos.dylib

# 2. Run C ABI ASan/UBSan conformance tests
clang -Wall -Wextra -Werror -fsanitize=address,undefined \
  -I native/include tests/abi/vela_abi_test.c build/libvela_macos.dylib \
  -Wl,-rpath,@loader_path/../../build -o build/vela_abi_test
./build/vela_abi_test

# 3. Run all Nox unit, contract, and live WKWebView tests
noxc test tests/

# 4. Build the Vela CLI and inspect environment & source ratio
noxc build -o build/vela vela/cli/main.nox
./build/vela doctor
./build/vela check examples/hello/vela.json
./build/vela measure-source
```

## Platform Support Matrix

| Target | WebView Backend | Build / ABI | Tests & Evidence | Status |
|---|---|---|---|---|
| `macos-arm64` | `WKWebView` / `AppKit` | `libvela_macos.dylib` (`93K`) | ASan/UBSan C ABI + `23/23` Nox tests + Release Gate + 6-stack live GUI | **Verified (P0–P5)** |
| `macos-x64` | `WKWebView` / `AppKit` | CI `macos-latest` | Core Nox unit tests | Candidate (`NOT VERIFIED` full GUI) |
| `windows-x64` | `WebView2` / `Win32` | `vela_windows.dll` (MSVC CI) | C ABI test + Core Nox CI passed | ABI CI PASS (live GUI `NOT VERIFIED`) |
| `linux-x64` | `WebKitGTK 4.1` / `GTK3` | `libvela_linux.so` (GCC CI) | ASan/UBSan (`xvfb-run`) + Core Nox CI passed | ABI CI PASS (live GUI `NOT VERIFIED`) |
| `linux-arm64` | `WebKitGTK 4.1` / `GTK3` | — | — | `NOT VERIFIED` |

## Roadmap & Documentation

| Phase | Scope | Status |
|---|---|---|
| **P0–P1** | Feasibility, C ABI v1, `App`, policy, CSP, Wire 1, vanilla examples | Done on `macos-arm64` ([`docs/status.md`](docs/status.md)) |
| **P2** | Streaming IPC, typed codegen (`vela bindings`), non-blocking async tasks, multi-window/profiles, `vela new/dev/build` | Core + macOS done ([`todo.md`](todo.md)) |
| **P3–P4** | Capability services, `vela/ui/`, Nyx RPC + `wasm32`, macOS/Windows/Linux packagers, Linux & Windows leaf shims | Implemented; macOS live + Linux/Windows ABI CI pass |
| **P5** | Ed25519 updater (atomic swap/rollback), NNI v1 plugin hash verifier, release gate, competitor benchmarks (`Tauri`/`Wails`/`Electron`) | **Published `v0.9.0`**; P0 security/async hardening active |
| **P6** | Freeze public API/ABI, full 3-OS live GUI/installer verification, CycloneDX SBOM, `1.0.0` certification | Next |

Key references: [`AGENTS.md`](AGENTS.md) · [`todo.md`](todo.md) · [`docs/status.md`](docs/status.md) · [`docs/compatibility.md`](docs/compatibility.md) · [`docs/security/threat-model.md`](docs/security/threat-model.md) · [`CONTRIBUTING.md`](CONTRIBUTING.md)
