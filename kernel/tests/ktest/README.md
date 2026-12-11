# Kernel KTest

This directory contains the optional in-kernel runtime test framework and the host-side runner used to validate it under QEMU.

## Layout

| File | Responsibility |
| --- | --- |
| `include/ktest/ktest.h` | Public `KTEST()` and assertion API used by kernel modules. |
| `src/ktest.c` | Registry walker and summary reporter. |
| `src/ktest_exit.c` | QEMU exit handling for pass/fail exit codes. |
| `run_ktest.lua` | Host-side Lua runner that boots the built ISO and asserts on the runtime ktest output. |
| `selftest/ktest_selftest.c` | Always-built cases proving the assertion macros mark failure and return early. |
| `selftest/control/ktest_negative_control.c` | Deliberately failing case, built only with `JANUS_KTEST_NEGATIVE_CONTROL=ON`. |
| `cmake/KtestTests.cmake` | Registers the CTest cases that run `run_ktest.lua` against each ISO. |
| `cmake/KtestCheck.cmake` | Configure-time check that every file defining ktest cases is actually built. |

## Running directly

```bash
lua kernel/tests/ktest/run_ktest.lua \
    --qemu qemu-system-x86_64 \
    --iso build-x86_64-gcc/janus_x86_64.iso \
    --timeout 60
```

The runner exits with `0` on success, `1` on a failing kernel test, `2` on usage errors, and `77` when QEMU or firmware is unavailable. `--require-bios` marks a machine that cannot boot without firmware (aarch64 `virt`): without `--bios`, the run is skipped instead of timing out.

On aarch64, CMake looks for UEFI firmware in the distribution paths (`/usr/share/AAVMF`, `/usr/share/edk2/aarch64`, `/usr/share/qemu-efi-aarch64`) and then for the `edk2-aarch64-code.fd` that QEMU ships in its own `share/qemu` folder. To use a specific image, configure with `-D AARCH64_UEFI_FIRMWARE=<path>`.

The runner fails immediately on `KERNEL PANIC` / `CPU EXCEPTION` output (naming the running case), reports failing case names, and treats an empty registry as a failure. `--expect-fail <suite.name>` inverts the verdict: it passes only if exactly that case failed.

The host-side runner is deliberately kept separate from the smoke harness. Smoke tests remain focused on boot-level serial validation, while this ktest runner validates the runtime KTest registry itself.

## Enabling the suite

```bash
cmake --preset x86_64-gcc -D JANUS_ENABLE_KTEST=ON
ctest --preset x86_64-gcc -R ktest --output-on-failure
```

## Where test files live

A test file that is never compiled cannot fail, so configuring with `JANUS_ENABLE_KTEST=ON` checks that every kernel `.c` file containing a line that starts with `KTEST(` (leading whitespace allowed) is listed in `JANUS_KTEST_CASE_SOURCES`. If one is not, configuration stops and names the file. The rules that keep this check reliable:

- **Module tests** go in `<module>/tests/` and are added to `JANUS_KTEST_CASE_SOURCES` in the module's `CMakeLists.txt` (see `kernel/subsys/mm/CMakeLists.txt`).
- **Architecture-specific tests** go in `<module>/arch/<arch>/tests/`. The check skips every path that contains a folder named after another architecture, so an x86_64-only test does not fail an aarch64 build.
- **Never wrap a `KTEST` in `#ifdef`.** Put the case in an architecture folder instead. A tool cannot tell a deliberately excluded case from a forgotten one.
- **Opt-in test files** (built only by a separate option) go in their own folder, declared with `janus_ktest_optional_dir(<folder>)` next to the option. The check skips that folder.

The check reads source text, not compiled code: a `KTEST` hidden behind another macro or an `#if` is not seen, and a line of a block comment that starts with `KTEST(` is mistaken for a definition. A newly added `.c` file triggers a reconfigure; adding the first `KTEST` to an existing non-test file only takes effect at the next configure.

## Negative control

To prove the failure path reaches CTest, configure with `-D JANUS_KTEST_NEGATIVE_CONTROL=ON`; the registered `ktest_control_<proto>` tests then pass only when the deliberate failure is reported.
