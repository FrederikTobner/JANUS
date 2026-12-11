# Kernel Smoke Tests

Black-box tests.
They build the real ISO, boot it in QEMU headless, and assert on the serial console output.

## Layout

| File             | Responsibility                                                                  |
|------------------|---------------------------------------------------------------------------------|
| `run_smoke.lua`  | Launch QEMU under `timeout(1)`, scrape serial, assert, report.                  |
| `profiles.lua`   | The marker tables (`nominal`, `fault`, `kmalloc`)                               |

## Requirements

- A Lua interpreter (`lua` 5.3/5.4 or `luajit`).
- GNU coreutils (`timeout`, `kill`) — standard on Linux.
- QEMU for the target arch, and for aarch64 the UEFI firmware (see
  [`docs/01-getting-started.md`](../../../docs/01-getting-started.md)).

## Running via CTest (recommended)

Smoke tests are disabled by default, but they can be enabled at configure time:

```bash
# Nominal profile (clean boot) across every boot protocol for the preset:
cmake --preset x86_64-gcc -DJANUS_ENABLE_SMOKE_TESTS=ON
ctest --preset x86_64-gcc -R smoke

# Fault profile (deliberate fault must be trapped and panic cleanly).
# JANUS_TEST_FAULTS is a configure-time switch, so use a separate build dir:
cmake -S . -B build-x86_64-gcc-fault -G Ninja \
      --toolchain cmake/toolchains/x86_64-gcc.cmake \
      -D JANUS_TARGET_ARCH=x86_64 \
      -D JANUS_ENABLE_SMOKE_TESTS=ON -D JANUS_TEST_FAULTS=ON
ctest --test-dir build-x86_64-gcc-fault -R smoke --output-on-failure

# kmalloc profile (heap allocator self-test must pass with no panic).
# JANUS_TEST_KMALLOC is a configure-time switch, so use a separate build dir:
cmake -S . -B build-x86_64-gcc-kmalloc -G Ninja \
      --toolchain cmake/toolchains/x86_64-gcc.cmake \
      -D JANUS_TARGET_ARCH=x86_64 \
      -D JANUS_ENABLE_SMOKE_TESTS=ON -D JANUS_TEST_KMALLOC=ON
ctest --test-dir build-x86_64-gcc-kmalloc -R smoke --output-on-failure
```

The ISO is built automatically by a CTest setup fixture before each run.
If QEMU (or aarch64 firmware) is missing, the test reports as **skipped**, not failed.
On aarch64, firmware is searched in the distribution paths and then in QEMU's own `share/qemu` folder; `-D AARCH64_UEFI_FIRMWARE=<path>` overrides the search.

## Running the runner directly

Useful when iterating on the harness itself:

```bash
lua kernel/tests/smoke/run_smoke.lua \
    --qemu qemu-system-x86_64 \
    --iso  build-x86_64-gcc/janus_x86_64.iso \
    --profile nominal
```

Exit codes: `0` pass, `1` fail, `2` usage error, `77` skipped.
