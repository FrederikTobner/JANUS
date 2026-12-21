# Architecture

## Layer Model

The kernel source tree is divided into numbered layers, and each layer is a directory `kernel/L<n>-<name>/`.
The single governing rule is that dependencies may only point downward: a module may depend on anything in a lower layer, but never on a module in the same layer or on anything above it.
A violation causes a configure-time fatal error by CMake, before any compiler is invoked.

| Level | Directory | Layer | Contains | May depend on |
|-------|-----------|-------|----------|---------------|
| L0 | `kernel/L0-include/` | Global headers | `janus/types.h`, `attributes.h`, `errno.h`, `page.h`, `config.h`; `uapi/` | nothing |
| L1 | `kernel/L1-asm/` | ASM | `janus_asm`: wrappers around privileged instructions | L0 |
| L2 | `kernel/L2-support/` | Support | self-contained building blocks: `fmt`, `mem`, `gfx`, `page_tables` | L0, L1 |
| L3 | `kernel/L3-runtime/` | Runtime | what all running code above relies on: `kio` (panic, kernel output) | L0–L2 |
| L4 | `kernel/L4-services/` | Services | shared facilities for subsystems: `kmalloc` | L0–L3 |
| L5 | `kernel/L5-subsys/` | Subsystems | isolated subsystems: `boot`, `drivers`, `interrupts`, `mm`; and the contracts | L0–L4, allowed contracts |
| L6 | `kernel/L6-kmain/` | Composition root | `kmain`: `kernel_main()` and the wiring of all subsystems | L0–L5 |
| L7 | `kernel/L7-entry/` | Entry | assembly entry points, linker scripts, the `kernel-<protocol>.elf` images | L0–L6 |

`kernel/cmake/` (build helpers) and `kernel/tests/` (test harnesses) are not part of the kernel image and have no level.

### Key Invariants

**No dependencies within a layer.** Two modules of the same layer never depend on each other, in any layer.
When a module needs something from a module of its own layer, resolve it in this order:

1. **Invert the dependency and wire it through `kmain`:** the module declares what it needs (a callback or an ops struct), and `kmain` connects it to the module that provides it.
   `kmalloc` gets its pages this way: `kmain` registers `mm`'s page allocator through `kmalloc_register_page_source()`.
2. **Move the needed piece down a layer,** if it is a self-contained primitive (e.g. a spinlock that only needs the asm layer belongs in L2).
3. **Merge the two modules,** if they always change together.

A new layer is a last resort, for a whole group of modules that genuinely sits between two layers.

**L7 Entry** links `kmain` and all subsystem libraries into the final `kernel-<boot protocol>.elf` executables.
It owns the architecture-specific entry points in assembly, the boot protocol headers, and the linker scripts that define the memory layout.

**L6 `kmain`** is the composition root, the only module that may depend on subsystems.
All data flow between subsystems is mediated through `kmain`, which acts as an explicit wiring point rather than allowing subsystems to reach one another directly.

**L5 Subsystems** are isolated from one another: `boot` cannot call into `drivers`, and `drivers` cannot call into `mm`.
When two subsystems need to exchange data, it travels through `kmain` as an explicit parameter, typically of a type defined in a contract.
Two kinds of targets count as part of their subsystem:

- the **arch library** `<subsystem>_arch` (see below); its dependencies are checked as the subsystem's own;
- the **protocol libraries** of `boot` (`boot_limine`, `boot_multiboot2`); each kernel image links only the one for its boot protocol, and they may depend on `boot` itself.

**Contracts** (`kernel/L5-subsys/contracts/`) share types across subsystem boundaries.
They contain no code and sit outside the level order; instead, every contract lists the subsystems that may use it, which CMake enforces.

**L4 Services** are shared facilities used by subsystems, such as the kernel heap.
They build on the runtime and support layers, but never on each other.

**L3 Runtime** holds what every layer above relies on while running: panic and kernel output (`kio`).
It stays small, because everything above depends on it.

**L2 Support** modules are the basic building blocks of the kernel.
Each one is self-contained, depending only on the asm layer and the global headers.

**L1 ASM** is the only layer that may contain inline assembly.
All higher layers call into `janus_asm` rather than embedding instructions directly.

**L0 Global headers** define the types and attributes every file uses, plus the generated `config.h`.

## Directory Layout

```
kernel/
├── L0-include/             Global headers: janus/types.h, attributes.h, errno.h, page.h, config.h; uapi/
├── L1-asm/                 Instruction wrappers (janus_asm)
├── L2-support/             Self-contained building blocks
│   ├── fmt/                Formatted output to an arbitrary sink
│   ├── gfx/                Pixel primitives on a surface
│   ├── mem/                Memory primitives (memset, memcpy, ...)
│   └── page_tables/        Page table management
├── L3-runtime/
│   └── kio/                Kernel output and panic
├── L4-services/
│   └── kmalloc/            Kernel heap
├── L5-subsys/
│   ├── boot/               Boot protocol parsing and context population
│   ├── contracts/          Cross-subsystem type contracts (allowlist-enforced)
│   ├── drivers/            Device drivers
│   ├── interrupts/         Interrupt handling
│   └── mm/                 Memory management
├── L6-kmain/               Composition root: kernel_main(), init sequence
├── L7-entry/               Entry points, linker scripts, kernel images
├── cmake/                  Kernel-only build helpers (no level)
└── tests/                  ktest and smoke test harnesses (no level)
```

Architecture-specific code is co-located with the module that needs it rather than being aggregated in a centralised `arch/` tree.
A subsystem's complete implementation, both the platform-agnostic logic and the per-architecture code, is therefore navigable as a single unit.

## Enforcement

Every module is registered with a type that belongs to one level (`kernel/cmake/Registry.cmake`).
At configure time CMake fails if:

- a dependency points to the same layer or above (except a protocol library depending on its own subsystem),
- a dependency names a target outside the registry, so its layer cannot be checked,
- a module is defined outside its layer's directory,
- a module uses a contract it is not listed for.

Each layer has its own CMake helper for its modules, e.g. `janus_add_support()` or `janus_add_subsys()`; see [kernel/cmake/README.md](../kernel/cmake/README.md).

## Dependency Graph

A Mermaid dependency diagram is generated automatically during each CMake configure run and written to `docs/generated/`, grouped by layer. Contract edges are rendered with dashed arrows to distinguish type-sharing relationships from module dependencies.

See:

- [deps-x86_64.md](generated/deps-x86_64.md)
- [deps-aarch64.md](generated/deps-aarch64.md)
