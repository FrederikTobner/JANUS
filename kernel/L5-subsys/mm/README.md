# mm — Memory Management Subsystem

The `mm` subsystem owns physical memory allocation and memory-management lifecycle.

## Responsibilities

- **Physical memory manager (PMM)**
- **Virtual memory manager (VMM)**
- **TLB management**

## Which memory the PMM hands out

`mm_pmm_init()` marks only `MEMMAP_REGION_USABLE` regions of the boot memory map
free, minus the first 1 MiB. It relies on `boot_init()` for a sanitized map (no
overlaps) in which the kernel image is marked `MEMMAP_REGION_KERNEL_AND_MODULES`.
Bootloader-reclaimable memory is **not** handed out: under Limine it holds the
stack the kernel runs on, the active page tables and the request responses.
Reclaiming it needs the kernel to have its own stack and page tables first;
until then those pages stay used.

## Verification

The PMM's tests are ktest cases in `tests/pmm_test.c` (suite `mm`): page
alignment and range, usage statistics across alloc and free, reuse of a freed
page, and a batch of distinct pages. That the PMM hands out only free memory
per the boot memory map is checked by `pmm_boot.every_page_handed_out_is_free_memory`
in `kernel/L6-kmain/tests/`, because only kmain sees both. Run them with
`ctest --preset <preset> -R 'ktest\.mm\.'` in a build configured with
`-D JANUS_ENABLE_KTEST=ON` (see
[kernel/tests/ktest/README.md](../../tests/ktest/README.md)).

The heap allocator lives in the services-layer `kmalloc` module and has its own
tests; see [kernel/L4-services/kmalloc/README.md](../../L4-services/kmalloc/README.md).
