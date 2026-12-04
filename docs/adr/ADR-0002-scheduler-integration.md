# ADR-0002: OS Main-Loop Primary and Scheduler Integration

- Status: Proposed (P0 Baseline)
- Date: 2026-12-04

## Context

Desktop GUI toolkits (AppKit `NSApplication`, Win32 message loop, GLib `GMainContext`) require window and WebView operations to run on the OS main thread. Nox tasks/fibers run on Nox's scheduler. Foreign threads calling directly into Nox ARC object graphs would violate Nox's ABI and memory safety rules.

## Decision

1. The OS UI main thread owns all native window and WebView API calls.
2. Native leaf shims push OS events (IPC message, resource request, navigation committed, window close requested, renderer crashed) into a bounded, thread-safe native event ring/queue with generation counters.
3. Nox drives the loop from the main thread via `vela_platform_pump_once(host_handle, timeout_ms)`, draining queued events synchronously on the main thread inside a bounded dispatch slice (initial target <=2ms per UI turn) without nested event loops or unbounded busy polling.
4. Long-running CPU/disk/network command handlers execute asynchronously off the UI turn, never blocking `pump_once`.
5. Shutdown cancels pending work, unregisters native delegates/handlers before releasing views, destroys windows cleanly, and exits with zero orphan threads.

## Consequences

- Foreign OS/WebKit callbacks never touch Nox ARC objects or runtime state.
- Main-thread affinity is guaranteed by construction.
- Future P2 async tasks will wake the main loop via OS wake primitives rather than busy-wait timers.
