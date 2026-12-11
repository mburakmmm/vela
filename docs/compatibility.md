# Vela Platform & Toolchain Compatibility Matrix

> Last updated: 2026-12-11

## 1. Compiler & Toolchain

| Component | Version / Detail | Status | Notes |
|---|---|---|---|
| `noxc` | `2.9.0` (`/Users/melihburakmemis/.nox-lang/bin/noxc`) | Verified (macOS arm64 + CI matrix) | LLVM (default), `--backend qbe`, and `--target wasm32-freestanding --reactor` verified |
| Host OS | macOS (`arm64-apple-darwin`) | Verified | Apple clang 21.0.0 (`-framework Cocoa -framework WebKit -framework Security`) |
| System WebView (macOS) | `WKWebView` / `AppKit` (`-framework Cocoa -framework WebKit -framework Security`) | Verified live GUI | Live `WKWebView` IPC, Keychain, ephemeral profile, Web Worker & WASM `--reactor` verified |
| `noxc` QBE backend | `noxc --backend qbe` | Verified (macOS arm64) | Tested on `.dylib` FFI probe |

## 2. Target Matrix

| Target | WebView Engine | Minimum OS Candidate | Build / ABI | Unit / Contract | Live GUI / Package | Status |
|---|---|---|---|---|---|---|
| `macos-arm64` | `WKWebView` (System) | macOS 13+ | Verified (clang `-framework Security` + ASan/UBSan) | `32/32` unit + fuzz + live `WKWebView` contract tests | Verified (6-stack showcase + live Worker + `--reactor`) | Tier 1 (Verified on Apple M4) |
| `macos-x64` | `WKWebView` (System) | macOS 13+ | CI `macos-latest` | Unit tests pass | `NOT VERIFIED` | Tier 1 candidate |
| `windows-x64` | `WebView2` (Evergreen) | Windows 11 | Verified (MSVC DLL + `vela_abi_test.exe` CI) | Live `WebView2` IPC + `.msi`/NSIS + unit CI | Verified headless CI WebView2 IPC + `.msi` | Tier 1 (Live WebView2 CI PASS) |
| `linux-x64` | `WebKitGTK 4.1` (GTK3/libsoup3) | Ubuntu 24.04 LTS | Verified (GCC + ASan/UBSan + `xvfb-run` CI) | Live `WebKitGTK` IPC + `.deb`/`.rpm` + unit CI | Verified `xvfb-run` WebKitGTK + `.deb` `dpkg -i` | Tier 1 (Live WebKitGTK CI PASS) |
| `linux-arm64` | `WebKitGTK 4.1` | Ubuntu 24.04 LTS | `NOT VERIFIED` | `NOT VERIFIED` | `NOT VERIFIED` | Requires Linux arm64 |

## 3. Nox 2.9.0 FFI & Feature Findings

Verified on macOS arm64 (`noxc 2.9.0`):
- **Entry point**: Top-level statements are the program entry point; `def main()` is a reserved/disallowed name (`DuplicateDefinition`).
- **Dynamic library FFI**: `extern def sym(...) -> Ret from "build/libvela_macos.dylib"` works cleanly in both LLVM (default) and `--backend qbe` modes.
- **ObjC/Framework linking**: Compiling Objective-C ARC shims into a `.dylib` (`clang -shared -fobjc-arc -framework Cocoa -framework WebKit ...`) avoids requiring compiler-level `-framework` passthrough flags in `noxc`.
- **String/pointer marshaling**: `nox.ffi.cstr(ptr)` safely copies C `const char *` into Nox `str`.
- **Language constraints observed**:
  - No function overloading (use distinct typed names).
  - `.append()` receiver must be a bare local variable (`obj.field.append(x)` is unsupported; copy field to local, append, assign back).
  - Empty list literals require explicit type annotation (`xs: list[str] = []`).
  - `protocol` + class structural dispatch and `dict[str, T]` are supported.
