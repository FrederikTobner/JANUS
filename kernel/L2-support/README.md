# L2-support — Support Layer

Self-contained building blocks used by all layers above.
Support modules may depend on `janus_asm` and the global headers, but never on each other or on any layer above.

## Modules

### display

The display configuration the bootloader reports (`struct display_info`): no display, VGA text or a linear framebuffer. `boot` fills it, `drivers` sets up a console from it.

More information about the module can be found in its [README](display/README.md)

### fmt

Formatted output to an arbitrary sink.

More information about the module can be found in its [README](fmt/README.md)

### gfx

Provides stateless pixel primitives operating on a `struct gfx_surface`. like pixel write, filled-rectangle fill, mono-bitmap blit, and scanline-copy scroll.

More information about the module can be found in its [README](gfx/README.md)

### mem

Freestanding byte-level memory primitives.

More information about the module can be found in its [README](mem/README.md)

### memmap

The physical memory map (`struct memmap`): typed regions of physical memory. `boot` fills it, `mm` hands out the usable regions.

More information about the module can be found in its [README](memmap/README.md)

### page\_tables

MMU library for creating and managing 4-level page tables.
Maps physical addresses into the kernel virtual address space.

More information about the module can be found in its [README](page_tables/README.md)
