# Entry point: aarch64
# Creates kernel binary for Limine boot protocol on ARM64
# - kernel-limine.elf: Limine protocol (higher-half, UEFI boot)
#
# Note: Multiboot2 is x86_64-specific and not supported on aarch64.
# GAS (GNU Assembler) is used instead of NASM for aarch64 assembly.

add_library(_start_limine_requests OBJECT
    ${CMAKE_SOURCE_DIR}/kernel/L7-entry/common/limine_requests.c
)
target_include_directories(_start_limine_requests PRIVATE
    ${CMAKE_SOURCE_DIR}/kernel/L0-include
    ${CMAKE_SOURCE_DIR}/kernel/L5-subsys/boot/protocol/limine
)
target_compile_options(_start_limine_requests PRIVATE ${JANUS_COMPILE_OPTIONS_COMMON})

add_library(_start_limine OBJECT
    limine/entry.S
)
target_compile_options(_start_limine PRIVATE ${JANUS_COMPILE_OPTIONS_COMMON})

include(Executable)

set(_limine_kernel_deps
    boot
    boot_limine
    drivers
    interrupts
    kmalloc
    mm
)

janus_add_kernel(
    TARGET kernel-limine.elf
    LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/limine/linker.ld
    DEPENDENCIES ${_limine_kernel_deps}
    OBJECTS
        _start_limine
        _start_limine_requests
        kmain
)
