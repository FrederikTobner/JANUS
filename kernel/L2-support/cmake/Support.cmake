#[[
    Support.cmake - JANUS Support Layer (L2) Helper
    Provides janus_add_support() for creating support modules: self-contained building blocks
    that depend only on the asm layer and the global headers.

    Modules of this layer may only depend on lower layers; janus_validate_registry()
    enforces this (kernel/cmake/Registry.cmake).
]]

include_guard(GLOBAL)

if(NOT JANUS_PLATFORM_LOADED)
    message(FATAL_ERROR "platform/Detection.cmake must be included before Support.cmake")
endif()

if(NOT JANUS_REGISTRY_LOADED)
    message(FATAL_ERROR "Registry.cmake must be included before Support.cmake")
endif()

include(Module)

#
# Usage:
#   janus_add_support(name
#       SOURCES file1.c file2.c
#       [DEPENDENCIES dep1 dep2]   # lower layers only
#   )
#
function(janus_add_support NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDENCIES" ${ARGN})

    _janus_add_module("${NAME}" SUPPORT
        SOURCES      ${ARG_SOURCES}
        DEPENDENCIES ${ARG_DEPENDENCIES}
    )
endfunction()
