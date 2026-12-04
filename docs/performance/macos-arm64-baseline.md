# Vela Performance Baseline — macOS arm64 (Apple Silicon)

> Recorded: 2026-12-04 (P5 Optimization & Hardware Measurement)
>
> Only real measurements taken on this host are reported. Competitor comparisons (Electron / Tauri / Wails) remain `NOT VERIFIED` until equal-workload fixtures are executed on the same host.

## 1. Environment

- **CPU**: `Apple M4`
- **OS**: `macOS 27.2.1` (`Build 26B131`, `arm64-apple-darwin27.2.0`)
- **Compiler**: `noxc 2.2.183` (default LLVM backend), Apple `clang 21.0.0`
- **WebView Engine**: System `WKWebView` (no bundled Chromium or Node.js)

## 2. Measured Metrics

### A. Host Wire 1 Dispatch (`./build/vela bench --iterations 1000`, 985-byte echo)
- Text run: `p50 = 9 us`, `p95 = 11 us`, `p99 = 14 us`, `total = 9 ms`, `throughput = 103,455 req/s`
- JSON run: `p50 = 8 us`, `p95 = 8 us`, `p99 = 13 us`, `total = 7 ms`, `throughput = 127,129 req/s`

### B. Live End-to-End `WKWebView` 1 KiB IPC Roundtrip (`benchmarks/macos_wkwebview_bench.nox`, 199 measured samples after 10 warmup calls)
Includes `window.vela.invoke` JS -> `WKScriptMessageHandlerWithReply` -> native event queue -> Nox `PolicyEngine` + Wire 1 parse/validate + `CommandDispatcher` + reply -> JS Promise resolution:

| Measurement | Before Runloop Wakeup Fix | After `NSEventTypeApplicationDefined` Wakeup | `AGENTS.md §15` 1.0 Budget |
|---|---:|---:|---:|
| `p50` roundtrip | `11,096 us` | **`89 us` (0.089 ms)** | `<= 1 ms` |
| `p95` roundtrip | `11,307 us` | **`106 us` (0.106 ms)** | `<= 5 ms` |
| `p99` roundtrip | `98,631 us` | **`340 us` (0.340 ms)** | `<= 10 ms` |

### C. Cold Launch to Interactive (`benchmarks/run_macos_cold_bench.nox`, 10 independent process launches)
Process spawn (`build/vela-cold-probe`) -> AppKit + `WKWebView` creation -> `vela://app` load -> first validated Wire 1 `app.ready` echo -> clean shutdown:
- Before wakeup optimization: `p50 = 223 ms`, `p95 = 494 ms`
- After wakeup optimization: **`min = 188 ms`, `p50 = 194 ms`, `p95 = 274 ms`, `max = 274 ms`** (beats `<= 300 ms` p50 and `<= 600 ms` p95 stretch budgets).

### D. Native Binary Sizes & Host RSS
- `build/libvela_macos.dylib`: `93 KiB`
- `build/vela-hello`: `581 KiB`
- `build/vela-counter`: `581 KiB`
- `build/vela-cold-probe`: `581 KiB`
- `build/vela-dashboard`: `597 KiB`
- `build/vela-multiwindow`: `616 KiB`
- `build/vela` (full CLI): `813 KiB`
- `build/wasm_frontend.wasm` (`wasm32-freestanding`): `34 KiB`
- Live host RSS (`ps -axo rss` with active hidden `WKWebView`): `67,632 KiB` (`~66.0 MiB`, includes shared macOS AppKit/WebKit pages; separate `WebContent` child process footprint and 30-min steady load remain `NOT VERIFIED`).
