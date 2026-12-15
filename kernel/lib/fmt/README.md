# fmt — Formatted Output Library

Freestanding `printf`-style formatted output without `libc`. Consumers
supply a character-output callback; the library handles all format logic.

## Tests

`tests/fmt_test.c` holds the ktest cases (suite `fmt`). They check every
supported conversion against C's `printf`, including width, zero padding and
left alignment with negative numbers, plus `snprintf` truncation, `sprintf`
termination and `fmt_to` with a custom sink. Run them with
`ctest --preset <preset> -R 'ktest\.fmt\.'` in a build configured with
`-D JANUS_ENABLE_KTEST=ON`.
