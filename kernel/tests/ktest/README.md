# Kernel KTest

This directory contains the optional in-kernel runtime test framework and the host-side runner used to validate it under QEMU.

## Layout

| File | Responsibility |
| --- | --- |
| `include/ktest/ktest.h` | Public `KTEST()` and assertion API used by kernel modules. |
| `src/ktest.c` | Registry walker and summary reporter. |
| `src/ktest_exit.c` | Ends QEMU after the verdict with exit status 33 (pass) or 35 (fail). |
| `run_ktest.lua` | Host-side Lua runner: boots the built ISO once and writes the serial log (CTest test `ktest_boot_<proto>`). |
| `check_ktest_case.lua` | Judges one case from that log (CTest test `ktest.<suite>.<name>-<proto>`). |
| `ktest_log.lua` | The serial output format, shared by both scripts. |
| `selftest/ktest_selftest.c` | Always-built cases proving the assertion macros mark failure and return early. |
| `selftest/control/ktest_negative_control.c` | Deliberately failing case, built only with `JANUS_KTEST_NEGATIVE_CONTROL=ON`. |
| `cmake/KtestTests.cmake` | Registers the boot test per ISO and, through a file CTest reads at startup, one test per case. |
| `cmake/KtestRegistration.cmake` | Builds each module's tests as `<module>_ktests` and links them into every kernel image. |
| `cmake/KtestCheck.cmake` | Configure-time check that every file defining ktest cases is actually built, and the hook that runs the post-link check below. |
| `cmake/KtestVerifyElf.cmake` | Post-link check that every defined case is in the kernel image's `ktests` section; writes the case list CTest uses. |

## Running the tests

```bash
cmake --preset x86_64-gcc -D JANUS_ENABLE_KTEST=ON
cmake --build --preset x86_64-gcc
ctest --preset x86_64-gcc -R ktest --output-on-failure
```

Every case is its own CTest test, named `ktest.<suite>.<name>-<proto>` (e.g. `ktest.mm.page_alloc_is_page_aligned-limine`), so `ctest` lists each one and `-R 'ktest\.mm\.'` selects a suite. A filter only selects which results are reported: the kernel always runs every case.

**Build before running `ctest`.** The list of cases comes from the build: after a kernel image is linked and verified (see below), the build writes its cases to `ktest/kernel-<proto>.elf.cases`, and CTest reads that list when it starts. Before the first build, `ctest` only shows a `ktest_cases_NOT_BUILT-<proto>` test that fails. If you change tests and run `ctest` without building, CTest still rebuilds the ISO, but it shows the cases of the previous build. Adding a case to an existing test file needs no reconfigure.

### How a run is judged

The kernel runs all cases in one boot, so the tests of one ISO share that boot:

- `build_iso-<proto>` builds the ISO (shared with the smoke tests).
- `ktest_boot_<proto>` boots it once in QEMU and writes the serial output to `ktest-<proto>.log` in the build directory. It fails only when the run gave no usable results: no ktest banner, a panic outside any case, no summary, an inconsistent summary or verdict, or a QEMU exit status that does not match the verdict (see below). A failing case does not fail it: when it fails, CTest reports every case test as "Not Run".
- `ktest.<suite>.<name>-<proto>` prints the case's own lines from the log, including the failed assertion with file and line, and passes on `[  OK  ]`. It fails on `[ FAIL ]`, when the run crashed or ended while the case was running, or when the run ended before the case was reached (the message names the case the run ended in, and how; see below).

After printing its verdict, the kernel ends QEMU itself: with exit status `33` after `KTEST: PASS` and `35` after `KTEST: FAIL`. It does this through `isa-debug-exit` on x86_64 and the semihosting `SYS_EXIT` call on aarch64. With `JANUS_ENABLE_KTEST=ON`, CMake appends the matching flags (`QEMU_KTEST_EXIT_FLAGS`, set in `cmake/image/arch/<arch>/Targets.cmake`) to `QEMU_MACHINE_FLAGS`, which this runner, the smoke runner and the `run-<proto>` / `debug-<proto>` targets use. So a `run-limine` of a ktest build also exits once the tests ran. The boot test reads until QEMU exits and fails if the status does not match the verdict, or if QEMU only stopped at the timeout, because then the exit path is broken. The runner does not pass `-no-shutdown`: since QEMU 9, `isa-debug-exit` ends the run as a guest shutdown, which that flag turns into a pause.

After a `KERNEL PANIC` or `CPU EXCEPTION` the runner keeps reading up to the `System halted.` line that ends every panic, so the reason and register dump are in the log and in the crashing case's output.

Not every crash reaches the panic path. QEMU runs with `-no-reboot`, so a triple fault, which never reaches the exception handler, resets the guest and ends QEMU with status `0`, and the log just stops inside the case. When a run ends without a verdict, the runner therefore appends one line of its own to the log, starting with `ktest-runner: `, that says how QEMU ended:

| QEMU's exit status | The runner's line |
|---|---|
| `0` | `QEMU exited with status 0 before the run finished (guest reset or shutdown, e.g. a triple fault)` |
| `124` or `137` (from `timeout`) | `stopped by the 60 s timeout` |
| `33` or `35` | `QEMU exited with status 33 before the run finished (the ktest exit device was used early)` |
| anything else | `QEMU exited with status <n> before the run finished` |

The case tests report the unfinished case with that cause, e.g. `FAIL: mm.page_alloc_is_page_aligned did not finish: QEMU exited with status 0 …`, and every later case as not reached because of it.

When QEMU or firmware is missing, the boot test and every case test report as skipped (exit code `77`). `--require-bios` marks a machine that cannot boot without firmware (aarch64 `virt`): without `--bios`, the run is skipped instead of timing out. CI treats a skipped test, or no registered test at all, as a failure, so the ktest jobs cannot pass without running.

On aarch64, CMake looks for UEFI firmware in the distribution paths (`/usr/share/AAVMF`, `/usr/share/edk2/aarch64`, `/usr/share/qemu-efi-aarch64`) and then for the `edk2-aarch64-code.fd` that QEMU ships in its own `share/qemu` folder. To use a specific image, configure with `-D AARCH64_UEFI_FIRMWARE=<path>`.

The host-side runner is deliberately kept separate from the smoke harness. Smoke tests remain focused on boot-level serial validation, while this ktest runner validates the runtime KTest registry itself.

### Running without CTest

```bash
lua kernel/tests/ktest/run_ktest.lua --qemu qemu-system-x86_64 \
    --machine "-device isa-debug-exit,iobase=0xf4,iosize=0x04" \
    --iso build-x86_64-gcc/janus_x86_64.iso --log /tmp/ktest.log
lua kernel/tests/ktest/check_ktest_case.lua --log /tmp/ktest.log --case mm.page_alloc_is_page_aligned
```

`--machine` must include the exit flags (on aarch64: `-M virt -cpu cortex-a72 -device ramfb -semihosting-config enable=on,target=native`, plus `--require-bios --bios <firmware>`). Without them the boot test fails: x86_64 waits for the timeout, and aarch64 takes a CPU exception on the semihosting trap. `ctest -V -R ktest_boot` prints the exact command line CMake uses.

Both exit with `0` on success, `1` on failure, `2` on usage errors and `77` when skipped.

## Writing a test

Put a `.c` file in the `tests/` folder of the module it tests. No CMake change is needed:

```c
// kernel/L5-subsys/mm/tests/pmm_test.c
#include <ktest/ktest.h>
#include <mm/pmm.h>

KTEST(mm, page_alloc_is_page_aligned)
{
    phys_addr_t page = mm_pmm_alloc_page();
    KTEST_ASSERT_NE(page, 0);
    KTEST_ASSERT_EQ(page & 0xFFF, 0);
    mm_pmm_free_page(page);
}
```

With `JANUS_ENABLE_KTEST=ON`, every module created with `janus_add_support()`, `janus_add_runtime()`, `janus_add_service()` or `janus_add_subsys()` builds `tests/*.c` and `arch/<target-arch>/tests/*.c` into an object library `<module>_ktests`. It is compiled with the module's own include paths and dependencies (it links the module), so a test sees exactly what the module sees, plus the module's private `internal/` headers (and `arch/<arch>/internal/`) for white-box tests. `janus_add_kernel()` links every such library into each kernel image. Adding or removing a test file re-runs CMake automatically.

`KTEST_ASSERT_*` and `KTEST_FAIL` return from the function they are written in. In a helper function, that is the helper, not the test: the test keeps running, and the failure still counts. A helper that uses the macros must take a parameter named exactly `struct ktest_ctx * ktest_ctx`. Test bodies are exempt from clang-tidy's function-size and cognitive-complexity checks, because every check expands to several statements and an `if`; a helper with many checks needs `// NOLINTNEXTLINE(readability-function-size,readability-function-cognitive-complexity)`.

### Checks

Every check comes in two forms. `KTEST_ASSERT_*` records the failure and returns from the function it is written in. `KTEST_EXPECT_*` records it and continues, so one run can report several problems. Either way, the case fails.

| Check (`KTEST_ASSERT_…` / `KTEST_EXPECT_…`) | Fails when | Prints on failure |
| --- | --- | --- |
| `TRUE(cond)` / `FALSE(cond)` | `cond` is false / true | the condition |
| `EQ(a, b)` / `NE(a, b)` | `a != b` / `a == b` | both values |
| `NULL(ptr)` / `NOT_NULL(ptr)` | `ptr` is not / is `NULL` | the pointer |
| `MEM_EQ(a, b, size)` | the first `size` bytes at `a` and `b` differ | how many bytes differ, and the first difference |

`KTEST_FAIL(fmt, ...)` fails unconditionally with a `kprintf()`-style message and returns, for conditions the checks cannot express (e.g. an unexpected `default:` branch).

Values print as signed or unsigned decimal plus hex in the operand's own width, pointers as hex only. An operand that is just an integer literal or `NULL` is not repeated. The `[ FAIL ]` line counts the failed checks:

```text
[ RUN  ] mm.page_alloc_is_page_aligned
    kernel/L5-subsys/mm/tests/pmm_test.c:24: ASSERT_EQ(page & 0xFFF, 0)
      page & 0xFFF == 291 (0x123)
[ FAIL ] mm.page_alloc_is_page_aligned (1 failed check)
```

Only the first 10 failed checks of a case (`KTEST_MAX_REPORTED_FAILURES`) are printed, so a failing `EXPECT` in a loop cannot flood the serial log. Later failures still count.

The operands of `EQ`, `NE`, `NULL` and `NOT_NULL` must be integers, enums, bools or pointers, and each is evaluated exactly once. The comparison happens in the operands' own types, so comparing a signed with an unsigned value fails to compile (`-Wsign-compare`), just like a plain `==`. Cast one side explicitly. Comparing an unsigned value with a literal such as `0` compiles.

Test files outside any module, such as the framework's self-tests here, are registered with `janus_ktest_add_cases(<name> SOURCES ...)`.

Code that only some kernel images contain, such as a boot protocol library, registers its tests with `janus_ktest_add_cases(<name> SOURCES ... LINK <lib> ONLY_WITH <lib>)`. Those cases are linked only into images whose `janus_add_kernel()` dependencies name `<lib>` directly (a library that only comes in through another one does not count), and only those images are expected to contain them. If no image matches, configuration stops and lists every image with its direct dependencies; otherwise every image would exclude the cases and they would silently never run. The Multiboot2 parser tests (`kernel/L5-subsys/boot/protocol/multiboot2/tests/`) work this way: they run in the Multiboot2 image only.

Local arrays, aggregate initializers such as `u64 values[16] = {0}` and struct copies are fine in tests: the compiler may turn them into calls to `memset` or `memcpy`, which the `mem` library provides to every kernel image (`kernel/L2-support/mem/README.md`). Keep large buffers `static` anyway, because the kernel stack is small.

## Where test files live

A test that is never compiled or never linked cannot fail, so with `JANUS_ENABLE_KTEST=ON` two checks make sure every test actually runs:

1. **At configure time**, every kernel `.c` file containing a line that starts with `KTEST(` (leading whitespace allowed) must be part of a test library. If one is not, for example because it sits outside a `tests/` folder, configuration stops and names the file.
2. **After each kernel image is linked**, every `KTEST(suite, name)` line in the registered files must match a `ktest_case_<suite>__<name>` symbol inside the image's `ktests` section, and every such symbol must match a line. On a mismatch the build fails, names the cases, and removes the image so no ISO is built from it. This catches a case hidden by `#if`, a case generated by a wrapper macro, a duplicate (suite, name) pair, a name containing `__`, and descriptors that end up outside the section.

The rules that keep these checks reliable:

- **Module tests** go in `<module>/tests/`, where they are built automatically.
- **Architecture-specific tests** go in `<module>/arch/<arch>/tests/`. The check skips every path that contains a folder named after another architecture, so an x86_64-only test does not fail an aarch64 build.
- **Never wrap a `KTEST` in `#ifdef`.** Put the case in an architecture folder instead. A tool cannot tell a deliberately excluded case from a forgotten one.
- **Opt-in test files** (built only by a separate option) go in their own folder, declared with `janus_ktest_optional_dir(<folder>)` next to the option. The check skips that folder. The boot subsystem declares the folders of protocols the current architecture does not build the same way, so the Multiboot2 tests do not fail an aarch64 build.
- **Write each test literally as `KTEST(suite, name)` on one line**, with no `__` in suite or name and no macro wrapping it. Each (suite, name) pair must be unique across all test sources.

Both checks read source text: a line of a block comment that starts with `KTEST(` is mistaken for a definition and reported. A newly added `.c` file triggers a reconfigure; adding the first `KTEST` to an existing non-test file only takes effect at the next configure. The post-link check needs `nm` from the toolchain (`CMAKE_NM`).

## Negative control

To prove the failure path reaches CTest, configure with `-D JANUS_KTEST_NEGATIVE_CONTROL=ON`. This adds the case `ktest_control.deliberate_failure`, whose test `ktest.ktest_control.deliberate_failure-<proto>` passes only when the case reports `[ FAIL ]`. Every other case must still pass, and the boot test must see QEMU exit with the failure status `35`, so a green run proves the whole failure path from the kernel to CTest.

CI (`.github/workflows/ktest.yaml`) runs the negative control in every ktest job, from a second build directory `build-<preset>-control`:

```bash
cmake --preset x86_64-gcc -B build-x86_64-gcc-control \
    -D JANUS_ENABLE_KTEST=ON -D JANUS_KTEST_NEGATIVE_CONTROL=ON
cmake --build build-x86_64-gcc-control
ctest --test-dir build-x86_64-gcc-control -R ktest --output-on-failure
```

It catches breakage that a normal run cannot: if a failing assertion stopped marking its case, the self-tests would pass too, because their own checks fail through the same path. Only the deliberately failing case would then show the problem.
