# gfx — kernel software-graphics library

Stateless pixel primitives operating on a `struct gfx_surface`.

`gfx_surface_scroll()` copies the whole surface for every new console line, so it copies 8 bytes at a time where both scanlines are 8-byte aligned.
A byte-wise loop has 8 times the iterations, and under QEMU it can become several times slower still when its code happens to span two 4 KiB pages.

The ktest cases in `tests/draw_test.c` (suite `gfx`) check scrolling byte by byte for aligned and unaligned rows.
