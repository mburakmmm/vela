# Vela API, ABI, Wire & Schema Stability Contract

> Applies to Vela `0.15.x` / `1.0` desktop certification track.

## 1. Pinned Toolchain & Core Floors
- **Compiler floor**: `noxc 2.2.183+` (tested on macOS arm64; Linux & Windows CI use the pinned `NOX_VERSION` in `.github/workflows/ci.yml`).
- **OS Baselines**:
  - `macos-arm64`: macOS 13+, AppKit + `WKWebView` (verified locally with ASan/UBSan + live hidden `NSWindow`/`WKWebView` + `codesign`/`hdiutil`).
  - `windows-x64`: Windows 11 / 10 supported builds, Win32 + `WebView2` (`vela_windows.dll` MSVC CI built; live desktop GUI `NOT VERIFIED`).
  - `linux-x64`: GTK 3 + `WebKitGTK 4.1` (`libsoup3`) (`libvela_linux.so` GCC + Xvfb CI wired; desktop distro install `NOT VERIFIED`).

## 2. Frozen Binary & Protocol Contracts (`v1`)
1. **Native Leaf C ABI (`native/include/vela_platform.h`)**:
   - `VELA_PLATFORM_ABI_VERSION = 1`
   - Opaque `uint64_t` host/window handles, fixed-width scalars, bounded explicit-length byte buffers, zero C++ types or exceptions across ABI, zero policy/JSON/business logic inside leaf shims.
2. **Wire Protocol (`vela/ipc/wire.nox`)**:
   - `Vela Wire 1` (`v: 1`), `1 MiB` pre-check ceiling, max JSON depth `32`, `__proto__`/`constructor`/`prototype` rejection, `NaN`/`Infinity` rejection, and platform-observed `is_main_frame` + `origin` + monotonic `nav_generation` checks.
3. **Manifest Schemas (`schema_version = 1`)**:
   - `vela.json` (`AppConfig`: unknown keys fail closed, `dev_mode` defaults to `false`).
   - `commands.json` (`BindingsSchema`: IDL single source of truth for `.nox`, `.js`, `.d.ts`).
   - `plugin.json` (`api_version = 1`, `execution_model`: `"in-process" | "nni" | "wasm"`).
   - `vela.plugins.json` (project plugin lock list: newly added plugins start `enabled: false` with `granted_permissions: []`).

## 3. SemVer & Deprecation Policy
- Additive C ABI functions keep existing symbols and enums binary-compatible within `ABI v1`.
- Breaking changes to Wire 1 framing, C ABI signatures, or `schema_version: 1` formats require a major version bump (`v2`) and explicit migration notes in `docs/migration.md`.
- Experimental FFI 2.0 (`>= 95%` production Nox target) and Mobile (`iOS`/`Android`) tracks remain explicitly `BLOCKED` on upstream Nox compiler targets and will not break `1.0` desktop stability guarantees.
