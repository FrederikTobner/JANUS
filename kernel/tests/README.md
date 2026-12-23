# Kernel Tests

The kernel is tested in two ways. Both boot the real ISO in QEMU and read its serial output, and
both are off by default and enabled at configure time.

| Suite | What it checks | Enable with | Run with |
|---|---|---|---|
| [ktest](ktest/README.md) | In-kernel unit tests: `KTEST()` cases next to the code they test, run inside the kernel, one CTest test per case | `-D JANUS_ENABLE_KTEST=ON` | `ctest --preset <preset> -R ktest` |
| [smoke](smoke/README.md) | Black-box boot tests: the kernel boots cleanly (`nominal`), or a deliberate fault is trapped and panics cleanly (`fault`) | `-D JANUS_ENABLE_SMOKE_TESTS=ON` | `ctest --preset <preset> -R smoke` |

## Which one to use

- **ktest** for code with behavior you can check from inside the kernel: a function's results,
  the state of a module after a call, edge cases. Add a `KTEST()` case to the module's
  `tests/` directory.
- **smoke** for what only shows from outside: that the whole boot sequence completes, and that
  faults reach the panic path. Add markers to `smoke/profiles.lua`.

Both need Lua (5.3, 5.4 or LuaJIT), QEMU, and on aarch64 the UEFI firmware;
see [docs/01-getting-started.md](../../docs/01-getting-started.md#testing).
