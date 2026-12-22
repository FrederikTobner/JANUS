# Conventions

## Coding Style

### Multi-Dimensional Memory Access

When accessing a multi-dimensional data structure, prefer explicit pointer arithmetic over chained array subscripts.
This convention exists because the arithmetic makes the memory layout and access stride immediately visible at the
point of use, which is where cache behaviour and correctness are most easily audited:

```c
// Preferred: the pitch and the resulting offset are stated explicitly
u32 * pixel_ptr = framebuffer + (y * pitch) + x;
*pixel_ptr = color;

// Avoid: the pitch is hidden inside the subscript operator and invisible to
// the reader without knowledge of how framebuffer is declared
u32 color = framebuffer[y][x];
```

For plain one-dimensional arrays, standard subscript notation is perfectly acceptable and should be used.

### Structure Encapsulation

Structures are defined publicly in their owning module's header by default, rather than being hidden behind opaque pointer typedefs.
The practical rule is that a struct should only be made opaque when its internal representation genuinely varies at runtime and that variation needs to be hidden from consumers.
An opaque type is also the only kind of struct that may get a typedef (see [Type Names](#type-names)).

A header that only passes a struct by pointer declares it (`struct boot_context;`) instead of including the header that defines it.

### East-Const

`const` is placed to the right of the type specifier throughout the codebase.
This placement reads consistently from left to right and eliminates the ambiguity that arises when `const` precedes a pointer type:

```c
char const * message;              // pointer to const char
struct boot_context const * ctx;   // pointer to const struct boot_context
char * const fixed_ptr;            // const pointer to mutable char
```

### Documentation

Every public structure in a public header must carry a Doxygen `@brief` comment that describes its purpose, documents each field, and states any invariants or layout constraints that a reader cannot infer from the field types alone.

### Static Function Layout

Within every `.c` file, the sections appear in the following order:

1. `static` forward declarations — establishes at a glance which internal helpers
   exist without requiring the reader to scan to the bottom of the file.
2. Public function definitions — the externally visible API, which is what most
   readers are looking for first.
3. `static` function definitions — the implementations of the helpers declared
   at the top.

A helper's documentation comment sits on its forward declaration, not on its definition.

This applies to test files too: `KTEST` cases count as public definitions, so helpers are
declared above the first case and defined after the last one. A helper whose implementation
differs per architecture (`#if`/`#elif` blocks) gets one forward declaration, and its variants
go at the end of the file.

## Naming

### Type Names

Structs and enums are not typedef'd, as in the Linux kernel. Every use spells out the keyword, so a reader always sees whether a name is a struct, an enum or something else:

```c
struct boot_context {
    enum boot_protocol protocol;
    /* ... */
};

error_t boot_init(struct boot_context * boot_context);
```

Packing and alignment attributes follow the closing brace (`struct gdt_ptr { ... } __packed;`).

Typedefs remain for three kinds of types:

- **Integer types** carry the `_t` suffix. Address types distinguish physical from virtual to prevent the silent bugs that arise from mixing them:

  ```c
  typedef __u64 phys_addr_t;  // physical address
  typedef __u64 virt_addr_t;  // virtual address
  ```

- **Callback types** (function pointers) carry the `_fn` suffix, e.g. `typedef void (*kio_putc_fn)(char c);`.
- **Opaque types**, whose definition is hidden from consumers, may be a typedef (see [Structure Encapsulation](#structure-encapsulation)). The kernel has none today.

C++ code (the tool tests) refers to the same types without the keyword, as C++ allows.

### Function Prefixes

Every global (non-`static`) function is prefixed with the abbreviation of its owning module, making the origin of a call immediately apparent at every use site.
`static` helpers are only visible inside their file and need no prefix.

```c
mm_pmm_init(...)                    // memory management — PMM
drivers_serial_putc(...)            // Generic serial driver, putc function
arch_serial_write(...)              // Arch specific serial driver write implementation
boot_multiboot2_parse_info(...)     // boot protocol library boot_multiboot2
fmt_to(...), fmt_vformat_to(...)    // fmt; the va_list variant also carries the prefix
```

- **Arch-specific code** (in a module's `arch/` folder) uses `arch_<component>_<action>`, e.g. `arch_serial_write`, `arch_gdt_install`, `arch_fb_console_init`.
- **A library that is part of a module** uses its own name as the prefix, e.g. `boot_multiboot2_` for the Multiboot2 protocol library of `boot`.

The following names are exempt, because they are idiomatic or required by the compiler:

- `kmalloc`, `kfree`, `kcalloc`, `krealloc` (heap) and `kprintf`, `vkprintf`, `kpanic_impl` (kernel output and panic, behind the `kpanic()` macro), following the kernel-wide `k` convention;
- `memset`, `memcpy`, `memmove`, `memcmp`, which the compiler may call implicitly;
- `kernel_main`, the entry point called from assembly, and the `_start*` entry symbols in `L7-entry` that the linker scripts name;
- `mmu_*` in the `page_tables` module.

### File Naming

A file must be named after its **responsibility**, not its containing module.
A file `kio/kio.c` carries no more information than its directory path already does, so split it into two parts in order to name it for what it does: `kio/output.c` and `kio/input.c` for example.
The same applies to public headers: `<kio/output.h>` states what it contains; `<kio/kio.h>` does not.

**Exception — contracts:** contract headers are intentionally named after the contract itself (`contracts/memmap.h`, `contracts/display.h`) because the header *is* the named type definition. The module and the responsibility are one and the same in this case.
