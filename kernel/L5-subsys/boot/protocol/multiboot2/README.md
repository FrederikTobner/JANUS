# Multiboot2

- `multiboot2_boot.c` — implements `boot_init()`, `boot_multiboot2_stash_bootinfo()`
  and `boot_multiboot2_parse_info()`: the stash function saves the magic/info pointer
  from CPU registers (called by assembly before `kernel_main`), then `boot_init()`
  hands them to `boot_multiboot2_parse_info()`, which validates and parses the
  Multiboot2 tag list
- `multiboot2_protocol.h` — Multiboot2 structures, tag constants, tag
  iteration helpers and the `boot_multiboot2_parse_info()` declaration
- `tests/multiboot2_test.c` — ktest cases (suite `multiboot2`) that build
  information structures and parse them: magic and structure validation, memory
  map translation, entry stride and capacity, framebuffer tags, skipped and
  malformed tags. They are linked only into `kernel-multiboot2.elf`
  (`ONLY_WITH boot_multiboot2` in `CMakeLists.txt`); run them with
  `ctest --preset <x86_64 preset> -R 'ktest\.multiboot2\.'` in a build
  configured with `-D JANUS_ENABLE_KTEST=ON`
