#[[
    Module.cmake - JANUS Module Helper — private

    Provides _janus_add_module(), the common implementation shared by
    janus_add_support(), janus_add_runtime(), janus_add_service(),
    janus_add_subsys() and janus_add_composition_root().
    Callers are responsible for any type-specific behaviour (arch subdirectory
    for subsystems).
]]

include_guard(GLOBAL)

if(NOT JANUS_PLATFORM_LOADED)
    message(FATAL_ERROR "platform/Detection.cmake must be included before Module.cmake")
endif()

if(NOT JANUS_REGISTRY_LOADED)
    message(FATAL_ERROR "Registry.cmake must be included before Module.cmake")
endif()

# ---------------------------------------------------------------------------
# _janus_add_module(NAME TYPE
#     [SOURCES      src1 src2 ...]
#     [DEPENDENCIES dep1 dep2 ...]
# )
#
# Registers NAME under TYPE in the kernel registry, then creates:
#   - an INTERFACE library (when SOURCES is empty)  or
#   - a STATIC   library (when SOURCES is provided)
#
# With JANUS_ENABLE_KTEST, test files in tests/*.c and arch/<arch>/tests/*.c of
# the calling directory are built as NAME_ktests and linked into every kernel.
#
# In both cases the standard two include directories are wired:
#   ${CMAKE_CURRENT_SOURCE_DIR}/include   (PUBLIC / INTERFACE)
#   ${CMAKE_SOURCE_DIR}/kernel/L0-include    (PUBLIC / INTERFACE)
# ---------------------------------------------------------------------------
function(_janus_add_module NAME TYPE)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDENCIES" ${ARGN})

    janus_register("${NAME}" "${TYPE}" "${ARG_DEPENDENCIES}")

    # In-kernel tests in tests/ and arch/<arch>/tests/ become NAME_ktests when
    # JANUS_ENABLE_KTEST is ON (kernel/tests/ktest/cmake/KtestRegistration.cmake).
    if(COMMAND janus_ktest_add_module_tests)
        janus_ktest_add_module_tests("${NAME}")
    endif()

    if(NOT ARG_SOURCES)
        add_library("${NAME}" INTERFACE)
        target_include_directories("${NAME}" INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_SOURCE_DIR}/kernel/L0-include"
        )
        if(ARG_DEPENDENCIES)
            target_link_libraries("${NAME}" INTERFACE ${ARG_DEPENDENCIES})
        endif()
        return()
    endif()

    add_library("${NAME}" STATIC ${ARG_SOURCES})
    target_include_directories("${NAME}" PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_SOURCE_DIR}/kernel/L0-include"
    )
    if(ARG_DEPENDENCIES)
        target_link_libraries("${NAME}" PUBLIC ${ARG_DEPENDENCIES})
    endif()
    janus_apply_compile_flags("${NAME}")
endfunction()
