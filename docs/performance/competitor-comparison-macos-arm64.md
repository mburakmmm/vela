# Equal-Workload Framework Benchmark: Vela vs Tauri v2 vs Wails v2 vs Electron 35

- **Hardware**: `Mac16,12` (`arm64`), macOS `27.2.1`
- **Toolchains**: `noxc 2.2.183` | `rustc 1.86.0 (05f9846f8 2025-03-31)` (Tauri v2) | `go version go1.27.4 darwin/arm64` (Wails v2.16.0) | Node `v26.13.1` (Electron `35.2.0`)
- **Equal Workload Contract**:
  - Hidden `480x320` WebView window, release/production build, DevTools disabled, strict isolation.
  - Cold launch (`--mode=cold`, 5 interleaved runs): launch -> load local HTML/JS -> 1 verified `1 KiB` IPC echo roundtrip -> exit `0`.
  - IPC & Memory (`--mode=bench`, 3 interleaved rounds): 10 warmup + 150 sequential `1 KiB` IPC echo roundtrips -> `1.5s` idle settle -> `ps -eo pid=,ppid=,rss=` tree sum.

## 1. Measured Comparison Table (Median Across Runs)

| Metric | **Vela (`0.9.0-dev`)** | **Tauri v2** | **Wails v2.16** | **Electron 35.2** |
|---|---:|---:|---:|---:|
| **WebView Engine** | System `WKWebView` | System `WKWebView` | System `WKWebView` | Bundled Chromium + Node |
| **Uncompressed Artifact** | **0.71 MiB** (`744808` B) | 7.84 MiB (`8224528` B) | 7.86 MiB (`8251746` B) | 242.89 MiB |
| **Compressed `.tar.gz`** | **0.26 MiB** (`273084` B) | 2.57 MiB (`2699445` B) | 3.21 MiB (`3374453` B) | 99.90 MiB |
| **Cold Launch -> Ready IPC p50** | **325 ms** | 346 ms | 330 ms | 284 ms |
| **Cold Launch -> Ready IPC p95** | **538 ms** | 414 ms | 611 ms | 312 ms |
| **1 KiB IPC Roundtrip p50** | **88 us** | 79 us | 101 us | 47 us |
| **1 KiB IPC Roundtrip p95** | **108 us** | 108 us | 131 us | 55 us |
| **1 KiB IPC Roundtrip p99** | **251 us** | 2886 us | 604 us | 68 us |
| **Sustained 1 KiB IPC Throughput** | **8805 req/s** | 8261 req/s | 8127 req/s | 20762 req/s |
| **Host Process RSS (idle 1.5s)** | **68.7 MiB** (`70400` KiB) | 96.9 MiB (`99232` KiB) | 102.5 MiB (`105056` KiB) | 142.3 MiB (`145808` KiB) |
| **Attributable Process Tree RSS** | **68.7 MiB** (`0` child) | 96.9 MiB (`0` child) | 102.5 MiB (`0` child) | 340.9 MiB (`3` children) |

## 2. Methodology & Fairness Disclosure (`AGENTS.md §15`)

- **System WebKit XPC services vs Electron child processes**: On macOS, `WKWebView` (used by **Vela**, **Tauri v2**, and **Wails v2** equally) runs WebContent/GPU/Networking helpers as launchd-managed system XPC processes outside the app's PPID tree, while **Electron 35** forks `Electron Helper (Renderer/GPU/Plugin)` directly as child processes of the main PID (reflected in Electron's `tree_rss_kib` & `child_procs`). Compare Vela/Tauri/Wails directly on equal footing, and compare Electron's total process tree honestly against system WebKit helpers.
- **Uncompressed / Compressed Electron size**: Electron's `Electron.app` runtime + tiny workload app bundle is included in full per `AGENTS.md §15`.
