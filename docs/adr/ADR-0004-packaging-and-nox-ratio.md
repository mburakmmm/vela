# ADR-0004: Packaging Policy and Nox Source Ratio Accounting

- Status: Proposed (P0 Baseline)
- Date: 2026-12-04

## Context

`AGENTS.md §3` targets `>= 95%` first-party executable source lines written in Nox (`>= 98%` stretch) for production code, with 100% of core/CLI/policy/asset/IPC logic in Nox, while never sacrificing security or resorting to artificial code inflation.

## Decision

1. Implement `scripts/measure_source.nox` (exposed via `vela measure-source`) in pure Nox to report exact non-empty, non-comment executable LOC across:
   - Production first-party executable code: `vela/**/*.nox`, `native/**/*.{c,h,m,mm,cpp}`, `bridge/**/*.{js,ts}`.
   - Separately reported categories: `tests/`, `examples/`, `scripts/`, and non-executable assets/docs (`.html`, `.css`, `.json`, `.md`, `.yaml`).
2. Never bundle Chromium, CEF, Skia, Node.js, or second language runtimes into end-user apps.
3. Do not count generated bindings, vendored code, tests, comments, or blank lines toward the production Nox ratio.
4. Track the ratio on every phase gate in `docs/status.md` and `todo.md`.

## Consequences

- Transparent, reproducible measurement of Nox-first compliance from P0 onward.
