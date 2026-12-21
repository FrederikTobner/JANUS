# PSF2C

`psf2c` converts PC Screen Font files (`.psf`, `.psf.gz`) into a C header and source file that compile directly into the kernel binary.
The tool supports PSF1 and PSF2 format variants and gzip-compressed input, allowing the user to embed a complete bitmap font at compile time without requiring a filesystem or a runtime font loading step.

The kernel framebuffer text renderer uses the generated files directly.
At link time the glyph data is part of the image, resident in memory as soon as the kernel is loaded, with no indirection and no dynamic allocation.

```
psf2c <input> <header> <source> [prefix] [OPTIONS]

Arguments:
  <FILE>                Input PSF font file (.psf or .psf.gz)
  <FILE>                Output C header file (dimension macros, table declaration)
  <FILE>                Output C source file (table definition)
  [STRING]              Symbol prefix for generated identifiers [default: font]

Options:
  -i, --include-as <PATH> Include the header as <PATH> in the source file (default: "<header file name>")
  -v, --verbose         Print font information after conversion
      --help            Print help
      --version         Print version information
```

The generated header defines four dimension macros and declares the glyph table:

- `<PREFIX>_WIDTH`, `<PREFIX>_HEIGHT`: dimensions in pixels of a single glyph
- `<PREFIX>_GLYPH_COUNT`: number of glyphs in the font
- `<PREFIX>_BYTES_PER_GLYPH`: size of one glyph bitmap
- `extern u8 const <prefix>_glyphs[COUNT][BYTES_PER_GLYPH]`: all glyph bitmaps, rows top to bottom

The source file includes the header and holds the one definition of `<prefix>_glyphs`.
Keeping the table out of the header matters: a table defined in a header would be copied into every file that includes it.
Use `--include-as` when the source includes the header through an include path, e.g. `--include-as arch/shared/drivers/terminus.h` writes `#include <arch/shared/drivers/terminus.h>`.

Both files name the font file they were generated from. The output follows the kernel's conventions (east-const, `///` comments); run clang-format on it afterwards for the final layout.
For the kernel's built-in font, see [kernel/L5-subsys/drivers/arch/shared/README.md](../../kernel/L5-subsys/drivers/arch/shared/README.md).
