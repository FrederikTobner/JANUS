# Kernel init module - the final assembly point
# Fault testing configuration. This is used to enable fault injection for testing purposes. 
option(JANUS_TEST_FAULTS "Enable fault injection for testing" OFF)
if(JANUS_TEST_FAULTS)
    add_compile_definitions(JANUS_TEST_FAULTS=1)
endif()

set(JANUS_FAULT_TEST_KIND 0 CACHE STRING "Fault injection test kind (0=page fault, 1 stack overflow (x86_64 only))")
add_compile_definitions(JANUS_FAULT_TEST_KIND=${JANUS_FAULT_TEST_KIND})

# kmalloc heap allocator self-test. Runs in-kernel right after the heap allocator initializes.
option(JANUS_TEST_KMALLOC "Enable the kmalloc heap allocator self-test" OFF)
if(JANUS_TEST_KMALLOC)
    if(JANUS_TEST_FAULTS)
        message(FATAL_ERROR "JANUS_TEST_FAULTS and JANUS_TEST_KMALLOC are mutually exclusive")
    endif()
    if(JANUS_ENABLE_KTEST)
        message(FATAL_ERROR "JANUS_ENABLE_KTEST is mutually exclusive with JANUS_TEST_FAULTS and JANUS_TEST_KMALLOC")
    endif()
    add_compile_definitions(JANUS_TEST_KMALLOC=1)
endif()

if(JANUS_TEST_FAULTS AND JANUS_ENABLE_KTEST)
    message(FATAL_ERROR "JANUS_ENABLE_KTEST is mutually exclusive with JANUS_TEST_FAULTS and JANUS_TEST_KMALLOC")
endif()

file(GLOB_RECURSE INIT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")

# kmain links to subsystems - arch includes propagate automatically via PUBLIC
janus_add_subsys(kmain SOURCES ${INIT_SOURCES}
    DEPENDENCIES
        drivers
        boot
        fmt
        interrupts
        kio
        kmalloc
        mm
)

# main.c calls ktest_run_all(); the test cases themselves are linked into each
# kernel image by janus_add_kernel().
if(JANUS_ENABLE_KTEST)
    target_include_directories(kmain PRIVATE "${CMAKE_SOURCE_DIR}/kernel/tests/ktest/include")
endif()

# Add kmain's own include directory and generated headers
target_include_directories(kmain
    PUBLIC
        ${CMAKE_BINARY_DIR}/include  # Generated headers
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/internal  
)

