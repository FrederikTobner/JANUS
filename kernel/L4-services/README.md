# L4-services — Services Layer

The services layer holds shared facilities that subsystems build on, such as the kernel heap.

## Dependency Rules

- Services may depend on the runtime layer (`L3-runtime`), the support layer, the asm layer and the global headers.
- Services must not depend on each other, nor on subsystems or `kmain`.
  A service that needs something from a subsystem declares it as a callback and lets `kmain` wire it,
  as `kmalloc` does with its page source (`kmalloc_register_page_source()`).
- Subsystems and `kmain` may depend on services.

These rules are enforced by the CMake registry validation (see [docs/02-architecture.md](../../docs/02-architecture.md)).

## Modules

- [kmalloc](./kmalloc/README.md) provides kernel heap allocation (`kmalloc`, `kcalloc`, `krealloc`, `kfree`).
