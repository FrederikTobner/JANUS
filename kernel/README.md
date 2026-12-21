# Kernel Root Directory

Contains all the code needed to create the JANUS kernel.
The kernel is built as a freestanding executable (`kernel-<protocol>.elf`) that can be booted by Limine or GRUB under x86\_64 using the multiboot2 boot protocol.

## Sub Folders

### cmake/

Kernel-only CMake helpers: the registry and its layer check, the shared module helper, contracts, arch libraries and the kernel ABI compiler flags. Each layer keeps the helper for its own modules in `L<n>-<layer>/cmake/` (e.g. `janus_add_support()`, `janus_add_subsys()`). Only ever included from `kernel/CMakeLists.txt`. See [cmake/README.md](./cmake/README.md) for more details.

### asm

Inline assembly layer. The **only** permitted location for `__asm__ volatile` in kernel C code.
See [asm/README.md](L1-asm/README.md) for more details

### _start/

Entry point module that creates `kernel.elf` by linking all subsystems.
Organized by architecture and boot protocol.
Contains assembly entry points, linker scripts, and protocol-specific request structures.
See [_start/README.md](L7-entry/README.md) for more details

### kmain/

Kernel initialization and composition root.
Owns `kernel_main()`, which acts as the architecture and boot protocol agnostic main entry point of the kernel.
See [kmain/README.md](L6-kmain/README.md) for more details.

### lib/

Freestanding utility libraries shared across subsystems
See [lib/README.md](L2-support/README.md) for more details.

### core/

Shared kernel core services used by multiple subsystems without introducing subsystem-to-subsystem dependencies.
See [core/README.md](L3-runtime/README.md)for more details.

### subsys/

The main kernel subsystems (`boot`, `drivers`, `mm`).
Each subsystem owns its hardware state and exposes a public API.
Subsystems are isolated from each other — only `kmain` may depend on multiple subsystems.
See [subsys/README.md](L5-subsys/README.md)for more details.

### include/janus/

Global kernel headers: `types.h`, `attributes.h`, `config.h` (generated).
These have no dependencies and are visible everywhere.
See [include/README.md](L0-include/README.md)for more details.

### tests

Tests of the kernel.
See [tests/README.md](tests/README.md) for more details.

## Layer Order

```
_start → kmain → subsys → core → lib → asm → include
```

Each layer may only depend on layers lower in the stack.
`kmain` is the sole subsystem that is permitted to combine multiple subsystems.
