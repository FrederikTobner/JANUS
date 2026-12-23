# fmt — Formatted Output Library

Freestanding `printf`-style formatted output without `libc`. Consumers
supply a character-output callback; the library handles all format logic.

| Function | Output |
| --- | --- |
| `fmt_to` / `fmt_vformat_to` | any sink: a `putc`-style callback plus context (kio's `kprintf` uses this) |
| `fmt_snprintf` | a buffer of given size, always NUL-terminated; returns the full length |
| `fmt_sprintf` | a buffer without size limit |

## Format strings

fmt implements the integer, character, string and pointer subset of C's
`printf`, with the same results:

- flags `-` `0` `+` space `#`
- width and precision, each a number or `*`
- length modifiers `hh` `h` `l` `ll` `z` `t` `j`
- conversions `d` `i` `u` `o` `x` `X` `c` `s` `p` `%`

`%p` always prints `0x` and 16 hex digits. There is no floating point (the
kernel is built without FP registers), and `%n` never writes. Anything fmt
cannot print appears as `%!` plus the conversion character (for example `%!n`),
or as `%!` alone when the string ends inside a conversion. Every supported
conversion, and `%n`, consumes exactly the argument C would, so the arguments
after it stay aligned.

The functions carry `__attribute__((format(printf, …)))`, so the compiler
checks literal format strings against their arguments.

## Tests

`tests/fmt_test.c` holds the ktest cases (suite `fmt`). They check every flag,
width/precision form, length modifier and conversion against C's `printf`,
plus the `%!` markers, `fmt_snprintf` truncation, `fmt_sprintf` termination and
`fmt_to` with a custom sink. Run them with
`ctest --preset <preset> -R 'ktest\.fmt\.'` in a build configured with
`-D JANUS_ENABLE_KTEST=ON`.
