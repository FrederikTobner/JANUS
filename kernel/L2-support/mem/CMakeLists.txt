# mem - freestanding memory primitives (memset/memcpy/memmove/memcmp)

janus_add_library(mem
    SOURCES
        src/mem.c
)

# GCC recognizes the byte loops in mem.c as memset/memcpy idioms and would
# replace them with calls to the very functions they implement (infinite
# recursion). Clang already skips this for functions with these names.
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(mem PRIVATE -fno-tree-loop-distribute-patterns)
endif()
