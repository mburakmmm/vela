## Summary

<!-- Describe what this PR changes and which phase/item in todo.md it addresses. -->

## Checklist (from `AGENTS.md §18`)

- [ ] Platform-independent behavior is implemented in `.nox` only (native shims remain leaf ABI adapters).
- [ ] All public APIs are statically typed; no private runtime ABI or undocumented compiler flags used.
- [ ] Renderer provenance, default-deny policy, typed validation, and quotas are preserved or strengthened.
- [ ] `noxc fmt` and `noxc check` pass on all changed `.nox` files.
- [ ] Relevant unit, contract, security (negative), and C ABI sanitizer tests ran and passed.
- [ ] `todo.md` and `docs/status.md` updated with exact command evidence (`NOT VERIFIED` stated for untested platforms).
