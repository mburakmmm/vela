# Equal-Workload Framework Benchmark: Vela vs Tauri v2 vs Wails v2 vs Electron 35

- **Hardware**: `Mac16,12` (`arm64`), macOS `27.2.1`
- **Toolchains**: `noxc 2.2.183` | `rustc 1.86.0 (05f9846f8 2025-03-31)` (Tauri v2) | `go version go1.27.4 darwin/arm64` (Wails v2.16.0) | Node `v26.13.1` (Electron `35.2.0`)
- **Equal Workload Contract**:
  - Hidden `480x320` WebView window, release/production build, DevTools disabled, strict isolation.
  - Cold launch (`--mode=cold`, 10 randomized interleaved runs): launch -> load local HTML/JS -> 1 verified `1 KiB` IPC echo roundtrip -> exit `0`.
  - IPC & Memory (`--mode=bench`, 3 randomized interleaved rounds): 10 warmup + 150 sequential `1 KiB` IPC echo roundtrips -> `1.5s` idle settle -> `ps -eo pid=,ppid=,rss=` tree sum.
  - System WebKit XPC helper RSS (`WebContent`/`Networking`/`GPU` outside app PPID): baseline `0.0 MiB` (`0` KiB), peak `0.0 MiB` (`0` KiB), post-run `0.0 MiB` (`0` KiB).

## 1. Measured Comparison Table (Median Across Runs)

| Metric | **Vela (`0.9.2-dev`)** | **Tauri v2** | **Wails v2.16** | **Electron 35.2** |
|---|---:|---:|---:|---:|
| **WebView Engine** | System `WKWebView` | System `WKWebView` | System `WKWebView` | Bundled Chromium + Node |
| **Uncompressed Artifact** | **0.71 MiB** (`746696` B) | 7.84 MiB (`8224528` B) | 7.86 MiB (`8251746` B) | 242.89 MiB |
| **Compressed `.tar.gz`** | **0.26 MiB** (`275552` B) | 2.57 MiB (`2699445` B) | 3.21 MiB (`3374453` B) | 99.90 MiB |
| **Cold Launch -> Ready IPC p50** | **1135 ms** | 1225 ms | 994 ms | 3591 ms |
| **Cold Launch -> Ready IPC p95** | **4613 ms** | 1485 ms | 1433 ms | 18884 ms |
| **1 KiB IPC Roundtrip p50** | **257 us** | 180 us | 256 us | 102 us |
| **1 KiB IPC Roundtrip p95** | **643 us** | 504 us | 671 us | 217 us |
| **1 KiB IPC Roundtrip p99** | **8479 us** | 8975 us | 6328 us | 289 us |
| **Sustained 1 KiB IPC Throughput** | **2199 req/s** | 2602 req/s | 2361 req/s | 7985 req/s |
| **Host Process RSS (idle 1.5s)** | **62.4 MiB** (`63904` KiB) | 95.8 MiB (`98160` KiB) | 102.1 MiB (`104576` KiB) | 127.0 MiB (`130128` KiB) |
| **Attributable Process Tree RSS** | **62.4 MiB** (`0` child) | 95.8 MiB (`0` child) | 102.1 MiB (`0` child) | 293.2 MiB (`3` children) |

## 2. Methodology & Fairness Disclosure (`AGENTS.md §15`)

- **System WebKit XPC services vs Electron child processes**: On macOS, `WKWebView` (used by **Vela**, **Tauri v2**, and **Wails v2** equally) runs WebContent/GPU/Networking helpers as launchd-managed system XPC processes outside the app's PPID tree, while **Electron 35** forks `Electron Helper (Renderer/GPU/Plugin)` directly as child processes of the main PID (reflected in Electron's `tree_rss_kib` & `child_procs`). Compare Vela/Tauri/Wails directly on equal footing, and compare Electron's total process tree honestly against system WebKit helpers.
- **Uncompressed / Compressed Electron size**: Electron's `Electron.app` runtime + tiny workload app bundle is included in full per `AGENTS.md §15`.
