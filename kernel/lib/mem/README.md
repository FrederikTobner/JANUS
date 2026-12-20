# mem

Freestanding byte-level memory primitives for kernel code: `memset`, `memcpy`,
`memmove` and `memcmp`.

They carry the standard C names and prototypes instead of the `mem_` module
prefix because GCC and Clang require exactly these four functions even in a
freestanding build: the compiler emits calls to them for aggregate
initializers (`u64 values[16] = {0}`), struct copies and recognized loops, at
any optimization level and from any module. For the same reason,
`janus_add_kernel()` links this library's objects into every kernel image
directly, so such a call resolves even from a module that does not depend on
`mem`. On GCC, `src/mem.c` is compiled with `-fno-tree-loop-distribute-patterns`
so the byte loops are not turned into calls to the functions they implement.

## Tests

`tests/mem_test.c` holds the ktest cases (suite `mem`): exact lengths and return
values of `memset` and `memcpy`, `memmove` with overlap in both directions,
and `memcmp` ordering (unsigned bytes, only the first `n` bytes count). Run
them with `ctest --preset <preset> -R 'ktest\.mem\.'` in a build configured with
`-D JANUS_ENABLE_KTEST=ON`.
