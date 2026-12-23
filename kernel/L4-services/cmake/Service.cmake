#[[
    Service.cmake - JANUS Services Layer (L4) Helper
    Provides janus_add_service() for creating service modules: shared facilities for subsystems,
    such as the kernel heap.

    Modules of this layer may only depend on lower layers; janus_validate_registry()
    enforces this (kernel/cmake/Registry.cmake).
]]

include_guard(GLOBAL)

if(NOT JANUS_PLATFORM_LOADED)
    message(FATAL_ERROR "platform/Detection.cmake must be included before Service.cmake")
endif()

if(NOT JANUS_REGISTRY_LOADED)
    message(FATAL_ERROR "Registry.cmake must be included before Service.cmake")
endif()

include(Module)

#
# Usage:
#   janus_add_service(name
#       SOURCES file1.c file2.c
#       [DEPENDENCIES dep1 dep2]   # lower layers only
#   )
#
function(janus_add_service NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDENCIES" ${ARGN})

    _janus_add_module("${NAME}" SERVICE
        SOURCES      ${ARG_SOURCES}
        DEPENDENCIES ${ARG_DEPENDENCIES}
    )
endfunction()
