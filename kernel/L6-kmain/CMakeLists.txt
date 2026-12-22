# Composition root (L6): kernel_main(), the only module that may depend on subsystems.
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompositionRoot)

# Fault testing configuration. This is used to enable fault injection for testing purposes. 
option(JANUS_TEST_FAULTS "Enable fault injection for testing" OFF)
if(JANUS_TEST_FAULTS)
    add_compile_definitions(JANUS_TEST_FAULTS=1)
endif()

set(JANUS_FAULT_TEST_KIND 0 CACHE STRING "Fault injection test kind (0=page fault, 1 stack overflow (x86_64 only))")
add_compile_definitions(JANUS_FAULT_TEST_KIND=${JANUS_FAULT_TEST_KIND})

# A deliberate fault ends the boot in a panic, so ktest would never run.
if(JANUS_ENABLE_KTEST AND JANUS_TEST_FAULTS)
    message(FATAL_ERROR "JANUS_ENABLE_KTEST and JANUS_TEST_FAULTS are mutually exclusive")
endif()

file(GLOB_RECURSE INIT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")

# kmain wires the subsystems together - arch includes propagate automatically via PUBLIC
janus_add_composition_root(kmain SOURCES ${INIT_SOURCES}
    DEPENDENCIES
        drivers
        boot
        display
        memmap
        fmt
        interrupts
        kio
        kmalloc
        mm
)

# main.c calls ktest_run_all(); the test cases themselves are linked into each
# kernel image by janus_add_kernel(). main.c is the only reader of the define, so
# it is set for kmain alone rather than for the whole kernel.
if(JANUS_ENABLE_KTEST)
    target_compile_definitions(kmain PRIVATE JANUS_ENABLE_KTEST=1)
    target_include_directories(kmain PRIVATE "${CMAKE_SOURCE_DIR}/kernel/tests/ktest/include")
endif()

# Add kmain's own include directory and generated headers
target_include_directories(kmain
    PUBLIC
        ${CMAKE_BINARY_DIR}/include  # Generated headers
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/internal  
)

