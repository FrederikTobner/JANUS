# memmap

The protocol-agnostic physical memory map, `struct memmap`: up to `MEMMAP_MAX_ENTRIES` regions, each with a base, a length and a type (`enum memmap_region_type`).

The boot protocol libraries translate the bootloader's map into it, `kmain` passes it on, and `mm` marks the usable regions free.

## Functions

| Function | Purpose |
|---|---|
| `memmap_init()` | Make a map empty. |
| `memmap_add()` | Append a region. A region that does not fit is counted in `memmap.dropped` instead of being lost silently. |
| `memmap_sanitize()` | Sort the regions, resolve overlaps and merge neighbours of the same type. |
| `memmap_reserve()` | Mark a range with a type, e.g. the kernel image, splitting the regions it overlaps. |
| `memmap_find()` | The region that contains an address. |
| `memmap_bytes_of()` | Total size of all regions of one type. |
| `memmap_region_type_name()` | A short name of a type, for logging. |
| `memmap_region_end()` | One past the last byte of a region. |

## The sanitized form

A bootloader's map can be unsorted and overlapping; a BIOS e820 map, which Multiboot2 passes on, often is. After `memmap_sanitize()` the map is sorted by base address, has no overlaps and no empty regions, and adjacent regions of the same type are merged.

Where regions overlap, the more restrictive type wins, in this order (least restrictive first): usable, bootloader reclaimable, ACPI reclaimable, framebuffer, kernel and modules, ACPI NVS, reserved, bad. So memory is never reported as usable when any source says it is not, and `memmap_reserve()` can mark a range but never make it more usable than the map says.

Every `boot_init()` returns a sanitized map with the kernel image reserved, which is what `mm_pmm_init()` relies on.

## Limits

- **Fixed size:** the map holds `MEMMAP_MAX_ENTRIES` (128) regions without any allocation. Sanitizing can split regions; what no longer fits is dropped from the top of the address space and counted in `memmap.dropped`, and `kmain` prints a warning.
- **Not reentrant:** `memmap_sanitize()` uses static scratch buffers, which suits its use at boot time.
- **No printing:** the module sits in L2, below `kio`, so callers print what they need.

## Tests

The ktest cases in `tests/memmap_test.c` (suite `memmap`) cover appending and the drop count, sorting, merging, splitting around a reserved region, overlaps in both orders, reserving, and the queries.
