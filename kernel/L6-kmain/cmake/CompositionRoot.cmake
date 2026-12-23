#[[
    CompositionRoot.cmake - JANUS Composition Root (L6) Helper
    Provides janus_add_composition_root() for creating the composition root (kmain), the only
    module that may depend on subsystems.

    Modules of this layer may only depend on lower layers; janus_validate_registry()
    enforces this (kernel/cmake/Registry.cmake).
]]

include_guard(GLOBAL)

if(NOT JANUS_PLATFORM_LOADED)
    message(FATAL_ERROR "platform/Detection.cmake must be included before CompositionRoot.cmake")
endif()

if(NOT JANUS_REGISTRY_LOADED)
    message(FATAL_ERROR "Registry.cmake must be included before CompositionRoot.cmake")
endif()

include(Module)

#
# Usage:
#   janus_add_composition_root(name
#       SOURCES file1.c file2.c
#       [DEPENDENCIES dep1 dep2]   # lower layers only
#   )
#
function(janus_add_composition_root NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDENCIES" ${ARGN})

    _janus_add_module("${NAME}" KMAIN
        SOURCES      ${ARG_SOURCES}
        DEPENDENCIES ${ARG_DEPENDENCIES}
    )
endfunction()
