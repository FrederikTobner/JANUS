list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Host-side runner registration; invoked later from janus_add_targets() once the
# QEMU settings are known (see KtestTests.cmake). The build-side helpers
# (KtestRegistration, KtestCheck) are included by kernel/CMakeLists.txt, because
# they must exist before the first module is added.
include(KtestTests)

if(NOT JANUS_ENABLE_KTEST)
    return()
endif()

# The runtime is kept under the test tree and linked only when the optional
# in-kernel suite is enabled. This makes the framework explicit and isolated from
# the normal production runtime while still guaranteeing the registration section
# survives into the final kernel image.
add_library(ktest_runtime STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ktest.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ktest_exit.c"
)

target_include_directories(ktest_runtime
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_SOURCE_DIR}/kernel/L0-include"
)
target_link_libraries(ktest_runtime
    PUBLIC
        kio
        janus_asm
)
janus_apply_compile_flags(ktest_runtime)

# Opt-in: adds a case that must fail, proving the failure path reaches CTest.
option(JANUS_KTEST_NEGATIVE_CONTROL "Add a deliberately failing ktest case (expects the runner to report it)" OFF)

# The framework's own tests live outside any module, so they are registered
# explicitly rather than found in a tests/ folder.
janus_ktest_add_cases(ktest_selftest SOURCES selftest/ktest_selftest.c)

# selftest/control/ holds cases only JANUS_KTEST_NEGATIVE_CONTROL builds.
janus_ktest_optional_dir(selftest/control)
if(JANUS_KTEST_NEGATIVE_CONTROL)
    janus_ktest_add_cases(ktest_control SOURCES selftest/control/ktest_negative_control.c)
endif()
