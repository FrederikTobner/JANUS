# display

The protocol-agnostic display configuration, `struct display_info`: whether the bootloader left a linear framebuffer, VGA text mode or no display (`enum display_mode`), and for a framebuffer its addresses, geometry and pixel format.

The boot protocol libraries fill it, `kmain` passes it on, and `drivers` picks and sets up a console from it.

## The framebuffer fields

- **Two addresses:** `framebuffer` is where the kernel writes pixels (under Limine an HHDM address, under Multiboot2 the identity-mapped physical address). `framebuffer_phys` is the physical address, which the memory map and page tables need.
- **Geometry:** `width`, `height` and `pitch` are `u32`; each boot protocol narrows the bootloader's values once.
- **Pixel format:** `bpp` plus the bit position (`*_mask_shift`) and width (`*_mask_size`) of each channel, as both bootloaders report them.

## Functions

| Function | Purpose |
|---|---|
| `display_framebuffer_size()` | `pitch × height`, or 0 without a framebuffer. Both `boot_init()`s use it to reserve the framebuffer in the memory map. |
| `display_framebuffer_is_supported()` | Whether the kernel can draw on the framebuffer: 24 or 32 bpp with non-overlapping 8-bit channels, the formats `gfx` writes. The framebuffer console refuses anything else (e.g. 16-bit RGB565), so output falls back to serial instead of garbage on screen. |

## Tests

The ktest cases in `tests/display_test.c` (suite `display`) cover the framebuffer size and the supported and rejected formats.
