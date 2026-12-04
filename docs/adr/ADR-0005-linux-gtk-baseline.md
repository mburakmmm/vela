# ADR-0005: Linux WebKitGTK 4.1 Baseline

- Status: Proposed (P0 Baseline; Linux host NOT VERIFIED)
- Date: 2026-12-04

## Context

Linux desktops support both GTK3 (`webkit2gtk-4.1` / `libsoup3`) and GTK4 (`webkitgtk-6.0`). Mixing ABIs in one binary causes symbol conflicts and packaging fragility.

## Decision

1. Target `webkit2gtk-4.1` (GTK3 + libsoup3) as the initial Linux baseline adapter when Linux implementation begins.
2. Treat GTK4 / `webkitgtk-6.0` as a separate, independently tested backend post-1.0 rather than mixing GTK3/GTK4 symbols.
3. Use XDG Desktop Portals / D-Bus for dialogs, open URI, and notifications without bypassing portal restrictions; explicitly report Wayland limitations (such as window positioning or tray unavailability) via capability probes.

## Consequences

- Clear distro compatibility baseline; exact build and X11/Wayland tests remain `NOT VERIFIED` until executed on a Linux host.
