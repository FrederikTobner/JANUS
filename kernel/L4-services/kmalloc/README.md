# kmalloc

Kernel heap allocator, a module of the services layer (L4).

## Responsibilities

- Provide `kmalloc`, `kcalloc`, `krealloc`, `kfree` and stats reporting.
- Manage slab caches and slab lifecycle.
- Stay decoupled from subsystems by consuming registered page-source callbacks.

## Dependency Rules

- May depend on support (`mem`) and runtime (`kio`) modules.
- Must not depend directly on subsystem modules.
- Physical page allocation is injected by `kmain` via registration API.

## Verification

The allocator's tests are ktest cases in `tests/kmalloc_test.c` (suite
`kmalloc`). They run after the heap is initialized and cover allocation and
alignment across size classes, rejected sizes, `kcalloc` zero-fill, `krealloc`
in place, across classes and with `NULL`/zero size, `kfree(NULL)`, the usage
statistics, and slab growth and page reclaim:

```bash
cmake --preset x86_64-gcc -D JANUS_ENABLE_KTEST=ON
cmake --build --preset x86_64-gcc
ctest --preset x86_64-gcc -R 'ktest\.kmalloc\.' --output-on-failure
```

See [kernel/tests/ktest/README.md](../../tests/ktest/README.md) for how ktest
runs and reports cases.
