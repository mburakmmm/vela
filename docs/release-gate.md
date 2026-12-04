# Vela Release Gate & Benchmark Suite (`AGENTS.md §15`–`§16`)

Every version bump or release candidate **must** pass the repeatable release gate suite before bumping `version` or preparing a tagged release:

```bash
# 1. Build the Vela CLI
noxc build -o build/vela vela/cli/main.nox

# 2. Run the full Release Gate + 6-Stack Showcase + AGENTS.md §15 Benchmark Suite
./build/vela release-gate

# Fast smoke run during local iteration (5 cold launches, 10 create/close cycles)
./build/vela release-gate --quick
```

## What It Verifies

1. **Toolchain Doctor (`vela doctor --json`)** — verifies `noxc`, `clang`, host OS/arch, and platform shim.
2. **Static & Codegen Integrity** — `noxc check`, `vela check`, and `multiwindow` IDL codegen drift checks (`--bindings`).
3. **C ABI + Sanitizers** — compiles `build/libvela_macos.dylib` with `-Wall -Wextra -Werror` and runs `tests/abi/vela_abi_test.c` under ASan + UBSan.
4. **Full Nox Test Suite** — `noxc test tests/` (unit, contract, security/fuzz tests; 0 failures required).
5. **Nox WASM Freestanding Build** — `examples/wasm_app/frontend.nox` compiled to `wasm32-freestanding`.
6. **6-Stack Live Visual Showcase (`examples/release_showcase/main.nox`)** — serves offline over `vela://app` with strict CSP (no `unsafe-eval`, zero HTTP server) and verifies live `WKWebView` rendering + Wire 1 IPC on all 6 stacks:
   - Vanilla JS / DOM
   - Nox `wasm32` WASM
   - Nyx UI `nyx_v=1` RPC transport
   - React 19
   - Vue 3 runtime-only (`h()` render functions)
   - Svelte 5 precompiled client DOM
   Also captures a live Retina PNG snapshot (`build/screenshots/showcase_overview.png`).
7. **Packaging & Size Budgets** — builds `VelaHello.app` + `.tar.gz` and measures uncompressed and compressed footprints vs `<= 5 MiB` budget.
8. **`AGENTS.md §15` Live Benchmarks** — measures fresh/warm launch latencies, Wire 1 host throughput, live `WKWebView` 1 KiB E2E IPC (`p50`/`p95`/`p99`/`req/s`), 64 KiB payload roundtrip, idle CPU (`<= 0.5%`), idle/post-cycle host RSS (`<= 20 MiB` private budget vs `<= 100 MiB` process tree), and repeated create/close lifecycle cycles.
9. **Source Ratio (`AGENTS.md §3`)** — checks `vela measure-source --json` against the `>= 95%` Nox target (reporting `ADR-0006` status explicitly without hiding gaps).

## Equal-Workload Competitor Comparison (`Electron`, `Tauri v2`, `Wails v2`)

Run the 4-way benchmark suite on macOS arm64 (builds all 4 release apps into `build/bench_competitors/`):

```bash
bash benchmarks/competitors/build_all.sh
noxc run benchmarks/competitors/run_comparison.nox
```

Latest verified report: [`docs/performance/competitor-comparison-macos-arm64.md`](performance/competitor-comparison-macos-arm64.md).

Outputs are written to `build/release-gate-report.md`, `build/release-gate-report.json`, and `build/screenshots/showcase_overview.png`.
