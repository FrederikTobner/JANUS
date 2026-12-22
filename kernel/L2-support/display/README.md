# display

The protocol-agnostic display configuration, `struct display_info`: whether the bootloader left a linear framebuffer, VGA text mode or no display (`enum display_mode`), and for a framebuffer its address, geometry and pixel format.

The boot protocol libraries fill it, `kmain` passes it on, and `drivers` picks and sets up a console from it.
