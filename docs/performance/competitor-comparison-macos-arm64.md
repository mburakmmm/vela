# Equal-Workload Framework Benchmark: Vela vs Tauri v2 vs Wails v2 vs Electron 35

- **Hardware**: `Mac16,12` (`arm64`), macOS `27.2.1`
- **Toolchains**: `noxc 2.2.183` | `rustc 1.86.0 (05f9846f8 2025-03-31)` (Tauri v2) | `go version go1.27.4 darwin/arm64` (Wails v2.16.0) | Node `v26.13.1` (Electron `35.2.0`)
- **Equal Workload Contract**:
  - Hidden `480x320` WebView window, release/production build, DevTools disabled, strict isolation.
  - Cold launch (`--mode=cold`, 10 randomized interleaved runs): launch -> load local HTML/JS -> 1 verified `1 KiB` IPC echo roundtrip -> exit `0`.
  - IPC & Memory (`--mode=bench`, 3 randomized interleaved rounds): 10 warmup + 150 sequential `1 KiB` IPC echo roundtrips -> `1.5s` idle settle -> `ps -eo pid=,ppid=,rss=` tree sum.
  - System WebKit XPC helper RSS (`WebContent`/`Networking`/`GPU` outside app PPID): baseline `0.0 MiB` (`0` KiB), active Vela window median `71.5 MiB` (`73296` KiB), post-run `0.0 MiB` (`0` KiB).

## 1. Measured Comparison Table (Median Across Runs)

| Metric | **Vela (`0.9.1`)** | **Tauri v2** | **Wails v2.16** | **Electron 35.2** |
|---|---:|---:|---:|---:|
| **WebView Engine** | System `WKWebView` | System `WKWebView` | System `WKWebView` | Bundled Chromium + Node |
| **Uncompressed Artifact** | **0.83 MiB** (`870376` B) | 7.84 MiB (`8224528` B) | 7.86 MiB (`8251746` B) | 242.89 MiB |
| **Compressed `.tar.gz`** | **0.30 MiB** (`317359` B) | 2.57 MiB (`2699445` B) | 3.21 MiB (`3374453` B) | 99.90 MiB |
| **Cold Launch -> Ready IPC p50** | **318 ms** | 340 ms | 332 ms | 268 ms |
| **Cold Launch -> Ready IPC p95** | **535 ms** | 362 ms | 351 ms | 302 ms |
| **1 KiB IPC Roundtrip p50** | **89 us** | 81 us | 104 us | 46 us |
| **1 KiB IPC Roundtrip p95** | **119 us** | 115 us | 136 us | 64 us |
| **1 KiB IPC Roundtrip p99** | **165 us** | 710 us | 639 us | 76 us |
| **Sustained 1 KiB IPC Throughput** | **7619 req/s** | 7701 req/s | 7968 req/s | 20339 req/s |
| **Host Process RSS (idle 1.5s)** | **69.5 MiB** (`71200` KiB) | 96.0 MiB (`98352` KiB) | 103.0 MiB (`105472` KiB) | 142.7 MiB (`146224` KiB) |
| **Attributable Process Tree RSS** | **69.5 MiB** (`0` child) | 96.0 MiB (`0` child) | 103.0 MiB (`0` child) | 341.8 MiB (`3` children) |

## 2. Methodology & Fairness Disclosure (`AGENTS.md §15`)

- **System WebKit XPC services vs Electron child processes**: On macOS, `WKWebView` (used by **Vela**, **Tauri v2**, and **Wails v2** equally) runs WebContent/GPU/Networking helpers as launchd-managed system XPC processes outside the app's PPID tree, while **Electron 35** forks `Electron Helper (Renderer/GPU/Plugin)` directly as child processes of the main PID (reflected in Electron's `tree_rss_kib` & `child_procs`). Compare Vela/Tauri/Wails directly on equal footing, and compare Electron's total process tree honestly against system WebKit helpers.
- **Uncompressed / Compressed Electron size**: Electron's `Electron.app` runtime + tiny workload app bundle is included in full per `AGENTS.md §15`.
