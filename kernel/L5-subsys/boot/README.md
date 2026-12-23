# JANUS Boot Subsystem

Protocol-agnostic boot context definitions and protocol-specific initialization
implementations.

## Current Implementations

| Protocol   | Supported Architectures | Entry point setup                                              |
|------------|-------------------------|----------------------------------------------------------------|
| Limine     | x86_64, aarch64         | Assembly calls `kernel_main` directly                          |
| Multiboot2 | x86_64                  | Assembly calls `boot_multiboot2_stash_bootinfo`, then `kernel_main` |

## Responsibilities

- Defines the `struct boot_context` structure that captures all boot-time information the kernel needs
- Provides a common `boot_init(struct boot_context *)` entry point, which is implemented by each protocol
- Parses protocol-specific data into a uniform boot context

## Architecture

The boot subsystem is an **INTERFACE library**.
The actual initialization code lives in the protocol libraries under `protocol/`, which are static libraries that link against `boot`.

## Adding a New Boot Protocol

1. Create `protocol/<name>/` with a `CMakeLists.txt` that builds a static library (e.g., `boot_<name>`) and links `PUBLIC boot`
2. Implement `int boot_init(struct boot_context * ctx)` — populate all fields of the    context unconditionally (no reliance on zero-initialization)
3. Add assembly entry point(s) under `L7-entry/<arch>/<name>/`
4. Wire the protocol into `cmake/image/boot/` via the `JANUS_BOOT_PROTOCOLS` variable in cmake, so it becomes a selectable build target
