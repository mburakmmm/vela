# Vela Platform & Toolchain Compatibility Matrix

> Last updated: 2026-12-04

## 1. Compiler & Toolchain

| Component | Version / Detail | Status | Notes |
|---|---|---|---|
| `noxc` | `2.2.183` (`/Users/melihburakmemis/.nox-lang/bin/noxc`) | Verified (macOS arm64) | Default LLVM backend and `--backend qbe` verified |
| Host OS | macOS 27.2.1 (`arm64-apple-darwin27.2.0`) | Verified | Apple clang 21.0.0 |
| System WebView (macOS) | `WKWebView` / `AppKit` (`-framework Cocoa -framework WebKit`) | Verified compile/ABI | `NSClassFromString("WKWebView")` verified via Nox FFI |
| `noxc` QBE backend | `noxc --backend qbe` | Verified (macOS arm64) | Tested on `.dylib` FFI probe |

## 2. Target Matrix

| Target | WebView Engine | Minimum OS Candidate | Build / ABI | Unit / Contract | Live GUI / Package | Status |
|---|---|---|---|---|---|---|
| `macos-arm64` | `WKWebView` (System) | macOS 13+ | Verified (clang + ASan/UBSan) | `22/22` passed | Verified (6-stack showcase + bench) | Tier 1 (Verified on Apple M4) |
| `macos-x64` | `WKWebView` (System) | macOS 13+ | CI `macos-latest` | Unit tests pass | `NOT VERIFIED` | Tier 1 candidate |
| `windows-x64` | `WebView2` (Evergreen) | Windows 11 | `native/windows/vela_windows.cpp` added (CI pending) | `vela/platform/windows/adapter.nox` (`noxc check`) | `NOT VERIFIED` | Pending Windows GUI run |
| `linux-x64` | `WebKitGTK 4.1` (GTK3/libsoup3) | Ubuntu 24.04 LTS | `native/linux/vela_linux.c` added (CI pending) | `vela/platform/linux/adapter.nox` (`noxc check`) | `NOT VERIFIED` | Pending Linux X11/Wayland GUI run |
| `linux-arm64` | `WebKitGTK 4.1` | Ubuntu 24.04 LTS | `NOT VERIFIED` | `NOT VERIFIED` | `NOT VERIFIED` | Requires Linux arm64 |

## 3. Nox 2.2.183 FFI & Feature Findings

Verified on macOS arm64 (`noxc 2.2.183`):
- **Entry point**: Top-level statements are the program entry point; `def main()` is a reserved/disallowed name (`DuplicateDefinition`).
- **Dynamic library FFI**: `extern def sym(...) -> Ret from "build/libvela_macos.dylib"` works cleanly in both LLVM (default) and `--backend qbe` modes.
- **ObjC/Framework linking**: Compiling Objective-C ARC shims into a `.dylib` (`clang -shared -fobjc-arc -framework Cocoa -framework WebKit ...`) avoids requiring compiler-level `-framework` passthrough flags in `noxc`.
- **String/pointer marshaling**: `nox.ffi.cstr(ptr)` safely copies C `const char *` into Nox `str`.
- **Language constraints observed**:
  - No function overloading (use distinct typed names).
  - `.append()` receiver must be a bare local variable (`obj.field.append(x)` is unsupported; copy field to local, append, assign back).
  - Empty list literals require explicit type annotation (`xs: list[str] = []`).
  - `protocol` + class structural dispatch and `dict[str, T]` are supported.
