# ADR-0003: Vela Wire 1 IPC and Origin Provenance Security

- Status: Proposed (P0 Baseline)
- Date: 2026-12-04

## Context

Renderer JavaScript is untrusted (vulnerable to XSS, unexpected subframes, or remote navigation). Relying on JS-reported window IDs, origins, or `file://` URLs creates trivial privilege escalation paths. Production apps also must not open loopback HTTP servers by default.

## Decision

1. **Custom local origin without HTTP listener**: Serve bundled assets via OS WebView interception (`WKURLSchemeHandler` with `vela://app/...` on macOS; `WebResourceRequested` virtual HTTPS origin on Windows; `WebKitURISchemeRequest` on Linux). Never expose `file://` disk access or start a production HTTP server.
2. **Host-verified provenance**: Every IPC message captured by the leaf shim records platform-supplied `is_main_frame`, `WKSecurityOrigin` (scheme/host/port), `window_id`, `webview_id`, and `nav_generation`. Any JS-supplied identity fields in the wire payload are ignored/rejected.
3. **Default-deny capability engine**: Empty capability set at startup; policy is frozen on `App.start()`. Explicit `deny` overrides `allow`. Non-main-frame, opaque `"null"` origin, mismatched origin, or stale `nav_generation` requests fail closed.
4. **Vela Wire 1 JSON-first protocol**: Versioned envelope (`v: 1`, `kind: "req"`, `id`, `cmd`, `args`), pre-parse byte cap (1 MiB default), max nesting depth 32, rejection of `__proto__`/`constructor`/`prototype` keys and `NaN`/`Infinity`, per-view rate limiting (200 req/s, burst 50) and in-flight limit (128).
5. **Strict CSP**: `default-src 'none'`, no `unsafe-inline`, no `unsafe-eval`, `object-src 'none'`, `frame-ancestors 'none'`.

## Consequences

- Deterministic, auditable security boundary independent of renderer JS integrity.
- Navigation/reload automatically invalidates in-flight promises and event subscriptions from prior `nav_generation`.
