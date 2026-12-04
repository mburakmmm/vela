# Contributing to Vela

Thank you for contributing to Vela. Before opening a pull request, read [`AGENTS.md`](AGENTS.md) and [`todo.md`](todo.md).

## Engineering Rules

1. **Nox-First**: All platform-independent logic belongs in `.nox` modules under `vela/`. Native shims (`native/`) must remain thin OS/ABI leaf adapters with zero permission, JSON, or routing logic.
2. **No Invented APIs**: Use only verified `noxc` capabilities (`noxc 2.2.183+`) and documented stdlib/FFI interfaces.
3. **Security Invariants**: Never weaken default-deny capability checks, origin/frame/generation provenance verification, CSP restrictions, or Wire 1 limits.
4. **Honest Verification**: Do not mark items complete without exact command outputs, and never skip or relax tests to make CI green.

## Local Checks Before Opening a PR

```sh
# Format and type-check Nox sources
find vela scripts examples tests -name '*.nox' -exec noxc fmt {} +
noxc check vela/cli/main.nox

# Build macOS leaf shim & run C ABI ASan/UBSan test (on macOS)
clang -shared -fobjc-arc -Wall -Wextra -Werror -framework Cocoa -framework WebKit \
  -I native/include native/macos/vela_macos.m -o build/libvela_macos.dylib
clang -Wall -Wextra -Werror -fsanitize=address,undefined \
  -I native/include tests/abi/vela_abi_test.c build/libvela_macos.dylib \
  -Wl,-rpath,@loader_path/../../build -o build/vela_abi_test
./build/vela_abi_test

# Run Nox test suite and measure source ratio
noxc test tests/
noxc run scripts/measure_source.nox
```

## Security Disclosures

See [`SECURITY.md`](SECURITY.md) — never open public issues containing exploit details for unpatched vulnerabilities.
