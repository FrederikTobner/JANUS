list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(Registry)
include(CompilerFlags)
include(Contract)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/L0-include/janus/config.h.in"
    "${CMAKE_BINARY_DIR}/include/janus/config.h"
    @ONLY
)

# Used to indicate that the kernel is being built (as opposed to userland code)
add_compile_definitions(JANUS_KERNEL=1)

# Only kmain sees the JANUS_ENABLE_KTEST define (kernel/L6-kmain/CMakeLists.txt), so
# toggling the option rebuilds kmain and the tests, not the whole kernel.
option(JANUS_ENABLE_KTEST "Compile and run the in-kernel ktest suite" OFF)

# In-kernel test helpers. Included before any module is added: every module's
# <module>/tests/ is picked up as it is created (see KtestRegistration.cmake).
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/tests/ktest/cmake")
include(KtestRegistration)
include(KtestCheck)

add_subdirectory(L1-asm)
add_subdirectory(L2-support)
add_subdirectory(L3-runtime)
add_subdirectory(L4-services)
add_subdirectory(L5-subsys)
add_subdirectory(tests)
add_subdirectory(L6-kmain)
add_subdirectory(L7-entry)

janus_validate_registry()
janus_validate_contracts()
janus_ktest_check_unbuilt()  # also writes the case list the post-link ktest check reads
janus_write_mermaid_diagram("${CMAKE_SOURCE_DIR}/docs/generated/deps-${JANUS_TARGET_ARCH}.md")
