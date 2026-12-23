# JANUS — Overview

JANUS is a freestanding kernel written in C using the C17 standard, targeting the x86_64 and aarch64 architectures.

## Design Principles

### Strict Layering

JANUS is organised into numbered layers with one-directional dependencies, from the global headers (`kernel/L0-include`) up to the kernel images (`kernel/L7-entry`); the directory tree lists them in that order.
No module may depend on anything in the same layer or above it.
CMake rejects any violation at configuration time.
When two modules of one layer need each other, the dependency is inverted and wired through the composition root `kmain`; see [the architecture](02-architecture.md).

A detailed view of the dependency graph is generated automatically during each CMake configure run and written to `docs/generated/`.

### Modular, Co-located Architecture

Each module has clear boundaries, explicit dependencies, and a public header interface that is the sole point of contact with the rest of the kernel.
Rather than centralising all platform code in a single `arch/` tree, like it is done in the Linux kernel for example, every subsystem and support module that has platform code contains its own `arch/` subdirectory.
This means a module's complete implementation, generic logic and platform-specific code alike, is navigable as a single unit without jumping between distant directories.
