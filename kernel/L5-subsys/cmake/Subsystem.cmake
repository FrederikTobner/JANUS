#[[
    Subsystem.cmake - JANUS Subsystem Layer (L5) Helper
    Provides janus_add_subsys() for creating kernel subsystems.

    Subsystems may only depend on lower layers, never on each other;
    janus_validate_registry() enforces this (kernel/cmake/Registry.cmake).
]]

include_guard(GLOBAL)

# Ensure platform is loaded
if(NOT JANUS_PLATFORM_LOADED)
    message(FATAL_ERROR "platform/Detection.cmake must be included before Subsystem.cmake")
endif()

if(NOT JANUS_REGISTRY_LOADED)
    message(FATAL_ERROR "Registry.cmake must be included before Subsystem.cmake")
endif()

include(Module)

#
# Add a kernel subsystem (like boot, drivers, mm)
#
# Usage:
#   janus_add_subsys(name
#       SOURCES file1.c file2.c
#       [DEPENDENCIES dep1 dep2]
#   )
#
# Architecture-specific code lives in the arch/ subdirectory with its own
# CMakeLists.txt, which builds <name>_arch with janus_add_arch_subsys().
#
function(janus_add_subsys NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDENCIES" ${ARGN})

    _janus_add_module("${NAME}" SUBSYS
        SOURCES      ${ARG_SOURCES}
        DEPENDENCIES ${ARG_DEPENDENCIES}
    )

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/arch/CMakeLists.txt")
        add_subdirectory(arch)
        target_link_libraries("${NAME}" PUBLIC "${NAME}_arch")
    endif()
endfunction()
