# Security Policy

## Reporting a Vulnerability

Please do not open public issues with exploit details for security vulnerabilities in Vela. Report findings privately to the repository maintainers with:

- Affected component, platform, and version (`vela version`, `noxc --version`).
- Reproduction steps or minimal proof-of-concept.
- Expected security invariant (see `AGENTS.md §10` and `docs/security/threat-model.md`).

## Security Design Guarantees

- Renderer JavaScript is untrusted; default capability set is empty (default-deny).
- Host validates frame provenance (`is_main_frame`), platform-reported origin, and navigation generation on every IPC message.
- Production builds never start an HTTP listener or expose `file://` disk access.
- Secrets, signing keys, and unredacted internal paths/stack traces are never exposed to the renderer in release mode.
