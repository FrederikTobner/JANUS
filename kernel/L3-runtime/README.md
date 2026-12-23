# L3-runtime — Runtime Layer

The runtime layer holds what all running code in the layers above relies on: kernel output and panic.
It stays deliberately small, because every layer above depends on it.

## Dependency Rules

- Runtime modules may depend on the support layer (`L2-support`), the asm layer and the global headers.
- Runtime modules must not depend on each other, nor on services, subsystems or `kmain`.
- Services, subsystems and `kmain` may depend on runtime modules.

These rules are enforced by the CMake registry validation (see [docs/02-architecture.md](../../docs/02-architecture.md)).

## Modules

- [kio](./kio/README.md) provides formatted kernel output and panic (`kprintf`, `vkprintf`, `kpanic`).
