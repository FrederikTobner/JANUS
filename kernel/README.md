# Kernel Root Directory

Contains all the code needed to create the JANUS kernel.
The kernel is built as freestanding executables (`kernel-<protocol>.elf`): booted by Limine on x86\_64 and aarch64, and by GRUB through Multiboot2 on x86\_64.

## Layers

The directories `L0-…` to `L7-…` are the kernel's layers, listed bottom to top.
A module may only depend on lower layers, never on its own layer or above; CMake enforces this at configure time.
See [docs/02-architecture.md](../docs/02-architecture.md) for the rules.

### L0-include/

Global kernel headers: `janus/types.h`, `attributes.h`, `errno.h`, `page.h`, `config.h` (generated), and the user-space API types in `uapi/`.
See [L0-include/README.md](L0-include/README.md) for more details.

### L1-asm/

Inline assembly layer. The **only** permitted location for `__asm__ volatile` in kernel C code.
See [L1-asm/README.md](L1-asm/README.md) for more details.

### L2-support/

Self-contained building blocks (`fmt`, `gfx`, `mem`, `page_tables`) and the data types that subsystems exchange (`memmap`, `display`), that depend only on the asm layer and the global headers.
See [L2-support/README.md](L2-support/README.md) for more details.

### L3-runtime/

What all running code above relies on: kernel output and panic (`kio`).
See [L3-runtime/README.md](L3-runtime/README.md) for more details.

### L4-services/

Shared facilities for subsystems, such as the kernel heap (`kmalloc`).
See [L4-services/README.md](L4-services/README.md) for more details.

### L5-subsys/

The kernel subsystems (`boot`, `drivers`, `interrupts`, `mm`).
Each subsystem owns its hardware state and exposes a public API.
Subsystems are isolated from each other; only `kmain` may depend on several of them.
See [L5-subsys/README.md](L5-subsys/README.md) for more details.

### L6-kmain/

Kernel initialization and composition root.
Owns `kernel_main()`, the architecture and boot protocol agnostic main entry point of the kernel, and wires the subsystems together.
See [L6-kmain/README.md](L6-kmain/README.md) for more details.

### L7-entry/

Creates the `kernel-<protocol>.elf` images by linking all layers.
Organized by architecture and boot protocol.
Contains assembly entry points, linker scripts, and protocol-specific request structures.
See [L7-entry/README.md](L7-entry/README.md) for more details.

## Other Folders

### cmake/

Kernel-only CMake helpers: the registry and its layer check, the shared module helper, arch libraries and the kernel ABI compiler flags. Each layer keeps the helper for its own modules in `L<n>-<layer>/cmake/` (e.g. `janus_add_support()`, `janus_add_subsys()`). Only ever included from `kernel/CMakeLists.txt`. See [cmake/README.md](./cmake/README.md) for more details.

### tests/

Tests of the kernel: the in-kernel test framework ktest and the smoke tests.
See [tests/README.md](tests/README.md) for more details.
