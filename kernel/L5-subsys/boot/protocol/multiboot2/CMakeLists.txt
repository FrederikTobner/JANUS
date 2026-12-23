# Multiboot2 boot protocol implementation (x86_64 only)
# Plain library (not janus_add_subsys) — sub-library of the boot subsystem

add_library(boot_multiboot2 STATIC
    multiboot2_boot.c
)

janus_register_protocol(boot_multiboot2 boot)
janus_register_add_dependencies(boot_multiboot2 display memmap)

target_link_libraries(boot_multiboot2 PUBLIC boot display memmap)
target_include_directories(boot_multiboot2
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

janus_apply_compile_flags(boot_multiboot2)

# ktest cases for the parser. This is not a janus module, so its tests/ folder is
# registered here; ONLY_WITH links them only into the Multiboot2 kernel image,
# the only one that contains the parser.
janus_ktest_add_cases(boot_multiboot2_ktests
    SOURCES   tests/multiboot2_test.c
    LINK      boot_multiboot2
    ONLY_WITH boot_multiboot2
)
