#[[
    KtestRegistration.cmake - Build ktest cases and link them into every kernel

    Test files are found by location, so adding a test needs no CMake change:
      <module>/tests/*.c                  portable tests of a module
      <module>/arch/<arch>/tests/*.c      tests for the architecture being built
    where <module> is any directory that creates a module with janus_add_library(),
    janus_add_core() or janus_add_subsys(). _janus_add_module() calls
    janus_ktest_add_module_tests() for each of them.

    Each module's tests become one OBJECT library, <module>_ktests, compiled with
    the module's own include paths and dependencies (it links the module) plus the
    module's private internal/ headers. janus_add_kernel() then adds every such
    library's objects to each kernel image via janus_ktest_link_kernel().

    The libraries must be OBJECT libraries handed to the link as objects: test
    objects define no symbol anything references, so a linker would never pull
    them out of a static archive, and KEEP(*(ktests)) only applies to objects
    already in the link. The post-link check (KtestVerifyElf.cmake) would report
    that, but it is better not to build it that way.

    Everything here is a no-op unless JANUS_ENABLE_KTEST is ON. This file must be
    included before any module is added (see kernel/CMakeLists.txt).
]]

include_guard(GLOBAL)

# Build SOURCES as the OBJECT library NAME and register it for every kernel image.
#
#   janus_ktest_add_cases(<name>
#       SOURCES  file.c ...
#       [LINK     target ...]   # targets whose usage requirements the tests need
#       [INCLUDES dir ...]      # extra private include directories
#   )
#
# Modules do not call this directly; their tests are found by location (see
# above). It is for test files outside any module, such as the ktest self-tests.
function(janus_ktest_add_cases NAME)
    if(NOT JANUS_ENABLE_KTEST)
        return()
    endif()
    cmake_parse_arguments(ARG "" "" "SOURCES;LINK;INCLUDES" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "janus_ktest_add_cases(${NAME}): SOURCES is required")
    endif()

    add_library(${NAME} OBJECT ${ARG_SOURCES})
    # ktest_runtime provides <ktest/ktest.h>; it is linked into the kernel separately.
    target_link_libraries(${NAME} PRIVATE ktest_runtime ${ARG_LINK})
    if(ARG_INCLUDES)
        target_include_directories(${NAME} PRIVATE ${ARG_INCLUDES})
    endif()
    janus_apply_compile_flags(${NAME})

    set_property(GLOBAL APPEND PROPERTY JANUS_KTEST_TARGETS ${NAME})
    foreach(_src IN LISTS ARG_SOURCES)
        cmake_path(ABSOLUTE_PATH _src BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
        set_property(GLOBAL APPEND PROPERTY JANUS_KTEST_SOURCES "${_src}")
    endforeach()
endfunction()

# Find the tests of MODULE, which is being created in the current directory.
# Called by _janus_add_module() for every library, core and subsystem module.
function(janus_ktest_add_module_tests MODULE)
    if(NOT JANUS_ENABLE_KTEST)
        return()
    endif()

    set(_dir "${CMAKE_CURRENT_SOURCE_DIR}")
    set(_arch_dir "${_dir}/arch/${JANUS_TARGET_ARCH}")
    # CONFIGURE_DEPENDS: adding or removing a test file re-runs CMake.
    file(GLOB _sources CONFIGURE_DEPENDS "${_dir}/tests/*.c" "${_arch_dir}/tests/*.c")
    if(NOT _sources)
        return()
    endif()

    # Tests may use the module's private headers (white-box testing).
    set(_includes "")
    foreach(_inc IN ITEMS "${_dir}/internal" "${_arch_dir}/internal")
        if(IS_DIRECTORY "${_inc}")
            list(APPEND _includes "${_inc}")
        endif()
    endforeach()

    janus_ktest_add_cases(${MODULE}_ktests
        SOURCES  ${_sources}
        LINK     ${MODULE}
        INCLUDES ${_includes})
endfunction()

# Link every registered test library and the ktest runtime into the kernel
# image TARGET, and verify the result after linking. Called by janus_add_kernel().
function(janus_ktest_link_kernel TARGET)
    if(NOT JANUS_ENABLE_KTEST)
        return()
    endif()

    get_property(_targets GLOBAL PROPERTY JANUS_KTEST_TARGETS)
    foreach(_lib IN LISTS _targets)
        target_sources(${TARGET} PRIVATE $<TARGET_OBJECTS:${_lib}>)
    endforeach()
    target_link_libraries(${TARGET} PRIVATE ktest_runtime)

    # A library registered after this point would be missing from TARGET; the
    # post-link check reports that as missing cases.
    janus_ktest_verify_kernel(${TARGET})
endfunction()
