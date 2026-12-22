# memmap

The protocol-agnostic physical memory map, `struct memmap`: up to `MEMMAP_MAX_ENTRIES` regions, each with a base, a length and a type (`enum memmap_region_type`).

The boot protocol libraries translate the bootloader's map into it, `kmain` passes it on, and `mm` marks the usable regions free.
