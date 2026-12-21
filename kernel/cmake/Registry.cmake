# JANUS Kernel Registry
# Thin wrapper around cmake/Registry.cmake that sets up the KERNEL registry.
# The shared implementation lives at the repo root in cmake/Registry.cmake.
# Mirrors tools/cmake/Registry.cmake — see that file for the TOOLS registry
# and use both as the template for a future user/cmake/Registry.cmake.
#
# Every registry type belongs to one numbered layer, and every layer lives in
# its own directory kernel/L<n>-<name>. Dependencies may only point to a lower
# layer (janus_validate_registry()). Contracts are shared types outside the
# layering; their consumers are checked by janus_validate_contracts().

include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/Registry.cmake")

janus_registry_init(KERNEL)

# Level and directory of each registry type.
set(JANUS_KERNEL_LAYERS
    "ASM=1=L1-asm"
    "SUPPORT=2=L2-support"
    "RUNTIME=3=L3-runtime"
    "SERVICE=4=L4-services"
    "SUBSYS=5=L5-subsys"
    "PROTOCOL_LIB=5=L5-subsys"  # part of a subsystem (janus_register_protocol())
    "KMAIN=6=L6-kmain"
    "EXEC=7=L7-entry"
    "CONTRACT=-=L5-subsys"      # unranked: shared types, consumers checked separately
)

# Register an entry in the kernel registry. It must be registered from the
# directory of its type's layer, so a module cannot sit in the wrong layer.
function(janus_register NAME TYPE DEPENDENCIES)
    set(_layer_dir "")
    foreach(_entry IN LISTS JANUS_KERNEL_LAYERS)
        string(REPLACE "=" ";" _fields "${_entry}")
        list(GET _fields 0 _type)
        if(_type STREQUAL TYPE)
            list(GET _fields 2 _layer_dir)
        endif()
    endforeach()
    if(NOT _layer_dir)
        message(FATAL_ERROR "janus_register(${NAME}): unknown type '${TYPE}'")
    endif()
    set(_expected "${CMAKE_SOURCE_DIR}/kernel/${_layer_dir}")
    cmake_path(IS_PREFIX _expected "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE _inside)
    if(NOT _inside)
        cmake_path(RELATIVE_PATH CMAKE_CURRENT_SOURCE_DIR BASE_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE _here)
        message(FATAL_ERROR
            "LAYER VIOLATION: '${NAME}' has type ${TYPE}, whose modules live in kernel/${_layer_dir}, "
            "but it is defined in ${_here}.")
    endif()
    janus_registry_register(KERNEL "${NAME}" "${TYPE}" ${DEPENDENCIES})
endfunction()

# Register a boot protocol library: a part of the subsystem OWNER that is linked
# only into the kernel images using that protocol. It may depend on its owner.
function(janus_register_protocol NAME OWNER)
    janus_register("${NAME}" PROTOCOL_LIB "${OWNER}")
    janus_registry_set_owner(KERNEL "${NAME}" "${OWNER}")
endfunction()

# Add dependencies to a registered module, e.g. those of its arch library
# (janus_add_arch_subsys()), which is a separate target but part of the module.
function(janus_register_add_dependencies NAME)
    janus_registry_add_dependencies(KERNEL "${NAME}" ${ARGN})
endfunction()

# Validate that every dependency points to a lower layer.
function(janus_validate_registry)
    set(_levels "")
    set(_unranked "")
    foreach(_entry IN LISTS JANUS_KERNEL_LAYERS)
        string(REPLACE "=" ";" _fields "${_entry}")
        list(GET _fields 0 _type)
        list(GET _fields 1 _level)
        if(_level STREQUAL "-")
            list(APPEND _unranked "${_type}")
        else()
            list(APPEND _levels "${_type}=${_level}")
        endif()
    endforeach()
    janus_registry_validate(
        REGISTRY       KERNEL
        LEVELS         ${_levels}
        UNRANKED_TYPES ${_unranked}
    )
endfunction()

# Generate the kernel dependency diagram.
function(janus_write_mermaid_diagram OUTPUT_FILE)
    janus_registry_write_diagram(
        REGISTRY     KERNEL
        OUTPUT_FILE  "${OUTPUT_FILE}"
        NOTE         "> *Generated for \`${JANUS_TARGET_ARCH}\` — run \`cmake --preset <${JANUS_TARGET_ARCH}-preset>\` to regenerate.*"
        DASHED_TYPES CONTRACT
        LABEL_PREFIX JANUS_CONTRACT_LABEL
        LAYERS
            "L1 ASM|CYLINDER|ASM"
            "L2 Support|ROUNDED_RECT|SUPPORT"
            "L3 Runtime|STADIUM|RUNTIME"
            "L4 Services|STADIUM|SERVICE"
            "L5 Subsystems|RECT|SUBSYS"
            "L5 Protocol Libraries|SUBROUTINE|PROTOCOL_LIB"
            "L6 Composition Root|RECT|KMAIN"
            "L7 Kernel Images|HEX|EXEC"
            "Contracts|CIRCLE|CONTRACT"
    )
endfunction()

# Guard variable checked by the layer helpers (Support.cmake, Runtime.cmake, ...).
set(JANUS_REGISTRY_LOADED TRUE CACHE INTERNAL "Janus registry loaded")
