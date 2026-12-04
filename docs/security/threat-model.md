# Vela Threat Model (P0 Baseline)

> Reference: [`AGENTS.md §10`](../../AGENTS.md)

## 1. Assets & Trust Boundaries

- **Trusted Compute Base (TCB)**: Native Nox host process, `PolicyEngine`, `CommandDispatcher`, `AssetProvider`, OS window/WebView host delegates (`native/*`), and signed native packages.
- **Untrusted Boundary**: WebView renderer process, DOM/JavaScript (including potential XSS payloads), third-party frontend dependencies, subframes/iframes, remote documents, crafted `vela://` URLs, deep links, and external files.
- **Out-of-process / OS Assumption**: Native app code and authorized in-process native plugins share process memory and are trusted by the app author; Vela IPC capabilities constrain *renderer* access, not arbitrary native code.

## 2. Threat Actors & Mitigations

| Threat | Mitigation in Vela P0/P1 | Verification |
|---|---|---|
| Unauthorized IPC call from compromised JS | Default-deny `PolicyEngine`; policy frozen at boot; explicit `deny` overrides `allow`. | `tests/unit/security_policy_test.nox` |
| Iframe or remote page calling IPC | Host shim reads `WKFrameInfo.isMainFrame` & `WKSecurityOrigin`; non-main-frame and non-matching/opaque `"null"` origins rejected; navigation outside `vela://app` blocked fail-closed. | `tests/unit/security_policy_test.nox`, `native/macos/vela_macos.m` |
| Stale reply / post-navigation race | Monotonic `nav_generation` per WebView incremented on navigation; stale messages/replies/events rejected and subscriptions cleared. | `tests/contract/app_lifecycle_cycles_test.nox` |
| Path traversal / encoded asset bypass | `validate_asset_path` rejects `..`, `.`, `%2e`, `%2f`, `%5c`, `%25` double-encoding, NUL bytes, backslashes, drive/UNC prefixes before manifest lookup. | `tests/unit/path_and_assets_test.nox` |
| DoS via huge/deep/flood IPC payloads | Pre-parse 1 MiB byte check, nesting depth cap 32, per-view sliding/token rate limit (200/s, burst 50), max 128 in-flight. | `tests/unit/ipc_wire_and_dispatch_test.nox` |
| Prototype pollution / NaN injection | Reject `"__proto__"`, `"constructor"`, `"prototype"` keys and `NaN`/`Infinity` tokens in Wire 1 validation. | `tests/unit/ipc_wire_and_dispatch_test.nox` |
| Release error/secret leakage | `dev_mode == False` redacts internal exception details into generic public error messages. | `tests/unit/ipc_wire_and_dispatch_test.nox` |
| Memory safety across C ABI | Opaque `uint64_t` handles, idempotent cleanup, zero ARC internals exposed, C test suite compiled with `-fsanitize=address,undefined`. | `tests/abi/vela_abi_test.c` |

## 3. Residual Risks & Explicit Gaps (Current Phase)

- **Windows (`WebView2`) & Linux (`WebKitGTK`)**: `NOT VERIFIED` on current macOS arm64 host.
- **Interactive live WebView rendering/XSS harness**: requires desktop WindowServer GUI session; documented in `docs/status.md`.
- **Signed updater & NNI runtime plugin consent**: deferred to P5; not enabled in P0/P1.
