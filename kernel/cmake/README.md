# kernel/cmake — Kernel-Only CMake Helpers

CMake helper functions used **only** by the freestanding kernel build. 
Nothing here is included outside `kernel/CMakeLists.txt` and files it transitively includes.
A hosted build (`tools/`, future `user/`) must never pick up `-nostdlib`/`-ffreestanding` or the kernel-registry wrappers below.

## Registry.cmake

Thin wrapper around [`cmake/Registry.cmake`](../../cmake/Registry.cmake)'s generic engine that sets up the `KERNEL` registry namespace.
It holds the layer table (`JANUS_KERNEL_LAYERS`): the level and directory of every registry type, from `ASM` (L1, `L1-asm`) to `EXEC` (L7, `L7-entry`).
`CONTRACT` is unranked, because contracts are shared types whose consumers `janus_validate_contracts()` checks.

- `janus_register(name type deps)` registers a module and fails if it is not defined inside its type's layer directory.
- `janus_register_protocol(name owner)` registers a boot protocol library as a part of its subsystem.
- `janus_register_add_dependencies(name deps...)` adds dependencies to a module, e.g. those of its arch library.
- `janus_validate_registry()` fails configure if any dependency does not point to a lower layer, or names a target outside the registry. A protocol library may depend on its own subsystem, and any module on the contracts it is allowed to use.
- `janus_write_mermaid_diagram()` writes the dependency graph to `docs/generated/`.

Mirrors [`tools/cmake/Registry.cmake`](../../tools/cmake/Registry.cmake), which has no layers.

## CompilerFlags.cmake

Common kernel compiler flags (`-nostdlib -ffreestanding -fno-builtin -fno-stack-protector`, warnings, build-type flags) plus `janus_apply_compile_flags(TARGET)`. 
Includes the kernel ABI flags for the current architecture from `arch/<arch>/CompilerFlags.cmake`.

## arch/\<arch\>/CompilerFlags.cmake

Kernel-only ABI flags per architecture (e.g. `-mcmodel=kernel`, `-mno-red-zone`, `-mno-sse*` on x86_64; `-mgeneral-regs-only` on aarch64).
Deliberately separate from [`cmake/arch/<arch>/BootProtocols.cmake`](../../cmake/arch/x86_64/BootProtocols.cmake),
which is a shared (not kernel-only) fact consumed by `kernel/L7-entry` and `cmake/image/` alike.

## Target helpers

Each layer keeps the helper for its modules in its own `cmake/` folder. All of them take `name SOURCES ... [DEPENDENCIES ...]` and register the module with the layer's type:

| Helper | File | Type, layer |
|---|---|---|
| `janus_add_support()` | `kernel/L2-support/cmake/Support.cmake` | `SUPPORT`, L2 |
| `janus_add_runtime()` | `kernel/L3-runtime/cmake/Runtime.cmake` | `RUNTIME`, L3 |
| `janus_add_service()` | `kernel/L4-services/cmake/Service.cmake` | `SERVICE`, L4 |
| `janus_add_subsys()` | `kernel/L5-subsys/cmake/Subsystem.cmake` | `SUBSYS`, L5; also adds an `arch/` subdirectory if present |
| `janus_add_composition_root()` | `kernel/L6-kmain/cmake/CompositionRoot.cmake` | `KMAIN`, L6 |

Each creates a STATIC library, or an INTERFACE library when no sources are given.

### `Contract.cmake` — `janus_add_contract(name [CONSUMERS ...])`

Used for creating a contract between some subsystems, that need to share a datastructure.

### `ArchSource.cmake` — `janus_add_arch_subsys(name SOURCES ... [DEPENDENCIES ...])`

Called from within `arch/<arch>/CMakeLists.txt`.
Creates a `${name}_arch` static library with the three-tier include hierarchy as PUBLIC paths.
The arch library is part of its subsystem: its dependencies are added to the subsystem's registry entry, and the contract check inspects it on the subsystem's behalf.

### `Executable.cmake` — `janus_add_kernel(TARGET ... LINKER_SCRIPT ... DEPENDENCIES ... OBJECTS ...)`

In `kernel/L7-entry/cmake/`. Links a kernel ELF from object libraries and dependencies.
Called from `L7-entry/<arch>/` to produce the final `kernel-<protocol>.elf`.

### `Module.cmake`

Private helper (`_janus_add_module`) shared by the layer helpers above. Not meant to be used directly.
With `JANUS_ENABLE_KTEST=ON` it also builds the module's in-kernel tests, `tests/*.c` and `arch/<arch>/tests/*.c`, as `<name>_ktests`, and `janus_add_kernel()` links them into every kernel image.
See [`kernel/tests/ktest/README.md`](../tests/ktest/README.md).

### `SmokeTests.cmake` — `janus_register_smoke_tests()`

Registers host-side CTest smoke tests that boot the built ISO in QEMU headless and assert on serial output. 
Called from `cmake/image/Targets.cmake` once the arch/protocol targets it depends on exist.
