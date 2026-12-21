#[[
    Runtime.cmake - JANUS Runtime Layer (L3) Helper
    Provides janus_add_runtime() for creating runtime modules: what all running code above
    relies on, such as panic and kernel output.

    Modules of this layer may only depend on lower layers; janus_validate_registry()
    enforces this (kernel/cmake/Registry.cmake).
]]

include_guard(GLOBAL)

if(NOT JANUS_PLATFORM_LOADED)
    message(FATAL_ERROR "platform/Detection.cmake must be included before Runtime.cmake")
endif()

if(NOT JANUS_REGISTRY_LOADED)
    message(FATAL_ERROR "Registry.cmake must be included before Runtime.cmake")
endif()

include(Module)

#
# Usage:
#   janus_add_runtime(name
#       SOURCES file1.c file2.c
#       [DEPENDENCIES dep1 dep2]   # lower layers only
#   )
#
function(janus_add_runtime NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDENCIES" ${ARGN})

    _janus_add_module("${NAME}" RUNTIME
        SOURCES      ${ARG_SOURCES}
        DEPENDENCIES ${ARG_DEPENDENCIES}
    )
endfunction()
