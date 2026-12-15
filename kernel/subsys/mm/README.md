# mm — Memory Management Subsystem

The `mm` subsystem owns physical memory allocation and memory-management lifecycle.

## Responsibilities

- **Physical memory manager (PMM)**
- **Virtual memory manager (VMM)**
- **TLB management**

## Verification

The PMM's tests are ktest cases in `tests/pmm_test.c` (suite `mm`): page
alignment and range, usage statistics across alloc and free, reuse of a freed
page, and a batch of distinct pages. Run them with
`ctest --preset <preset> -R 'ktest\.mm\.'` in a build configured with
`-D JANUS_ENABLE_KTEST=ON` (see
[kernel/tests/ktest/README.md](../../tests/ktest/README.md)).

The heap allocator lives in the core-layer `kmalloc` module and has its own
tests; see [kernel/core/kmalloc/README.md](../../core/kmalloc/README.md).
