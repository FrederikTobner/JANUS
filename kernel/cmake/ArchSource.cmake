#[[
    ArchSource.cmake - JANUS Architecture-Specific Source Helper
    Provides janus_add_arch_subsys() for building the architecture-specific half
    of a subsystem.
]]

include_guard(GLOBAL)

#
# Add the architecture-specific implementation of a subsystem.
#
# Usage (from <subsystem>/arch/<arch>/CMakeLists.txt):
#   janus_add_arch_subsys(<subsystem_name>
#       SOURCES      file1.c file2.c ...
#       [DEPENDENCIES dep1 dep2 ...]
#   )
#
# - Builds the static library <subsystem_name>_arch, which janus_add_subsys()
#   links into the subsystem.
# - Each arch declares all of its sources explicitly; sources shared between
#   architectures are referenced via ../shared/...
# - The arch library is part of its subsystem: its DEPENDENCIES are added to the
#   subsystem's registry entry, so the layer check, the contract check and the
#   dependency diagram cover them like the subsystem's own dependencies.
#
# Example:
#   janus_add_arch_subsys(drivers
#       SOURCES
#           foo.c
#           ../shared/base.c
#       DEPENDENCIES
#           janus_asm
#   )
#

if(NOT JANUS_PLATFORM_LOADED)
    message(FATAL_ERROR "platform/Detection.cmake must be included before ArchSource.cmake")
endif()

function(janus_add_arch_subsys NAME)
    cmake_parse_arguments(
        ARG
        ""
        ""
        "SOURCES;DEPENDENCIES"
        ${ARGN}
    )

    set(ARCH_LIB_NAME "${NAME}_arch")
    add_library(${ARCH_LIB_NAME} STATIC ${ARG_SOURCES})
    target_include_directories(${ARCH_LIB_NAME}
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../shared/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/internal"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
    )
    if(ARG_DEPENDENCIES)
        target_link_libraries(${ARCH_LIB_NAME} PUBLIC ${ARG_DEPENDENCIES})
        janus_register_add_dependencies("${NAME}" ${ARG_DEPENDENCIES})
    endif()

    janus_apply_compile_flags(${ARCH_LIB_NAME})
endfunction()
