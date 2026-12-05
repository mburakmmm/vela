# Vela Upgrade & Migration Guide

## `0.9.x -> 0.11.x` (Faz 0 Core Hardening & Faz 1 Desktop/WebView APIs)
- **Async Event Loop Wakeup**: `App` now wakes the OS runloop directly upon background `spawn` task completion (`vela_platform_wake`). No manual timer polling is required in user command handlers.
- **New Desktop / WebView Primitives**:
  - Window state ops & visual effects: `set_window_state`, `set_window_effect` (`EFFECT_VIBRANCY_*` on macOS, explicit `ERR_UNSUPPORTED` on unsupported backends), `system_theme`.
  - WebView controls: `set_webview_zoom(25..500%)`, `webview_nav`, `clear_webview_data`, `print_webview_pdf`, and pure-Nox `vela.webview.policy` (`CookiePolicy`, default-deny `DownloadPolicy`).
  - Screen, Menu, Tray, Drag-Drop: `vela.services.screen` (`parse_monitors_json`, `parse_cursor_pos_json`), `serialize_menu_spec`, `set_app_menu`, `set_tray`, `set_drag_drop_enabled`.

## `0.11.x -> 0.12.x` (Modular Plugin Ecosystem)
- Core apps remain minimal by keeping optional APIs out of the default binary.
- Discover official modular plugins and manage `vela.plugins.json`:
  ```sh
  vela plugin list
  vela plugin add fs
  vela plugin enable fs --grant fs.read,fs.write
  vela permissions --json
  ```
- Every newly added plugin defaults to `enabled: false` and `granted_permissions: []`. Runtime loading (`load_and_authorize_project_plugins`) rejects any enabled plugin missing an explicit permission grant.

## `0.12.x -> 0.15.x` (DX CLI, Packaging 2.0 & Supply Chain)
- **Unified Packaging & Signing**:
  - macOS: `vela package --format macos-dmg --name MyApp` builds `.app` + UDZO `.dmg`; `vela sign <bundle>` + `vela verify <bundle_or_dmg>` wrap `/usr/bin/codesign` and `/usr/bin/hdiutil`.
  - Windows / Linux generators: `--format windows-msi` (`.wxs`), `--format linux-rpm` (`.spec`), `--format linux-appimage` (`AppRun`).
- **Supply Chain Artifacts**:
  - Generate CycloneDX 1.5 SBOM + SHA-256 hashes with `vela sbom --out build/vela.cdx.json`.
