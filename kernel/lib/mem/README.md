# mem

Freestanding byte-level memory primitives for kernel code.

## Tests

`tests/mem_test.c` holds the ktest cases (suite `mem`): exact lengths and return
values of `mem_set` and `mem_copy`, `mem_move` with overlap in both directions,
and `mem_compare` ordering (unsigned bytes, only the first `n` bytes count). Run
them with `ctest --preset <preset> -R 'ktest\.mem\.'` in a build configured with
`-D JANUS_ENABLE_KTEST=ON`.
