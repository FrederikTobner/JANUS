#[[ 
    Registry.cmake — JANUS Generic Registry
    Parameterised registry functions shared across every build space (kernel,
    tools, and future user/stdlib spaces). Each registry is identified by a
    short REGISTRY name (e.g. KERNEL, TOOLS).
    All CMake cache variables are namespaced as JANUS_REG_<REGISTRY>_*.

    This file only contains the generic engine. Each space wraps it with its
    own thin file that calls janus_registry_init(<NAME>) and defines
    conveniently-named functions — see kernel/cmake/Registry.cmake and
    tools/cmake/Registry.cmake for the two existing wrappers, which are
    identical in shape and are the template for a future user/cmake/Registry.cmake.
]]

include_guard(GLOBAL)

# Reset a named registry.  Call once per configure before any
# janus_registry_register() calls for that registry.
function(janus_registry_init REGISTRY)
    set("JANUS_REG_${REGISTRY}_NAMES" "" CACHE INTERNAL "" FORCE)
endfunction()

# Register a named entry.
#   janus_registry_register(<registry> <name> <type> [<dep> ...])
function(janus_registry_register REGISTRY NAME TYPE)
    set(_pfx "JANUS_REG_${REGISTRY}")
    set(_names "${${_pfx}_NAMES}")
    list(APPEND _names "${NAME}")
    set("${_pfx}_NAMES"          "${_names}" CACHE INTERNAL "" FORCE)
    set("${_pfx}_TYPE_${NAME}"   "${TYPE}"   CACHE INTERNAL "" FORCE)
    set("${_pfx}_DEPS_${NAME}"   ${ARGN}     CACHE INTERNAL "" FORCE)
endfunction()

# Add dependencies to an entry that is already registered, e.g. those of a
# separate target that is part of the entry's module.
#   janus_registry_add_dependencies(<registry> <name> <dep>...)
function(janus_registry_add_dependencies REGISTRY NAME)
    set(_pfx "JANUS_REG_${REGISTRY}")
    if(NOT NAME IN_LIST ${_pfx}_NAMES)
        message(FATAL_ERROR "janus_registry_add_dependencies: '${NAME}' is not registered in ${REGISTRY}")
    endif()
    set(_deps ${${_pfx}_DEPS_${NAME}} ${ARGN})
    list(REMOVE_DUPLICATES _deps)
    set("${_pfx}_DEPS_${NAME}" ${_deps} CACHE INTERNAL "" FORCE)
endfunction()

# Declare that an entry is part of another entry's module (e.g. a protocol
# library of a subsystem). A part may depend on its owner although both have
# the same level.
#   janus_registry_set_owner(<registry> <name> <owner>)
function(janus_registry_set_owner REGISTRY NAME OWNER)
    set("JANUS_REG_${REGISTRY}_OWNER_${NAME}" "${OWNER}" CACHE INTERNAL "" FORCE)
endfunction()

# Validate that every dependency points to a lower layer.
#   janus_registry_validate(REGISTRY <r> LEVELS <TYPE>=<n>... [UNRANKED_TYPES <t>...])
#
# LEVELS assigns a level to each type. An entry may only depend on entries with
# a strictly lower level, so dependencies within a layer are rejected too.
# Exceptions:
#   * dependencies on entries whose type is in UNRANKED_TYPES (e.g. contracts,
#     which are checked by their own allowlist);
#   * a dependency of a part on its owner (janus_registry_set_owner()).
# A type in neither list, or a dependency that is not registered, is an error,
# so nothing bypasses the check.
function(janus_registry_validate)
    cmake_parse_arguments(ARG "" "REGISTRY" "LEVELS;UNRANKED_TYPES" ${ARGN})
    message(STATUS "Validating layer dependencies...")
    set(_pfx "JANUS_REG_${ARG_REGISTRY}")
    set(_names "${${_pfx}_NAMES}")

    foreach(_entry IN LISTS ARG_LEVELS)
        string(REPLACE "=" ";" _pair "${_entry}")
        list(GET _pair 0 _type)
        list(GET _pair 1 _level)
        set(_level_of_${_type} "${_level}")
    endforeach()

    foreach(name IN LISTS _names)
        set(_type "${${_pfx}_TYPE_${name}}")
        if(_type IN_LIST ARG_UNRANKED_TYPES)
            continue()
        endif()
        if(NOT DEFINED _level_of_${_type})
            message(FATAL_ERROR "Registry ${ARG_REGISTRY}: '${name}' has type '${_type}', which has no level.")
        endif()
        set(_level "${_level_of_${_type}}")

        foreach(dep IN LISTS ${_pfx}_DEPS_${name})
            if(NOT dep IN_LIST _names)
                message(FATAL_ERROR
                    "LAYER VIOLATION: '${name}' depends on '${dep}', which is not in the registry, "
                    "so its layer cannot be checked.")
            endif()
            set(_dep_type "${${_pfx}_TYPE_${dep}}")
            if(_dep_type IN_LIST ARG_UNRANKED_TYPES OR dep STREQUAL "${${_pfx}_OWNER_${name}}")
                continue()
            endif()
            set(_dep_level "${_level_of_${_dep_type}}")
            if(NOT _dep_level LESS _level)
                message(FATAL_ERROR
                    "LAYER VIOLATION: '${name}' (${_type}, L${_level}) depends on '${dep}' "
                    "(${_dep_type}, L${_dep_level}). Dependencies must point to a lower layer, "
                    "not to the same layer or above. To use a module of the same layer, invert the "
                    "dependency and wire it through kmain (see docs/02-architecture.md).")
            endif()
        endforeach()
    endforeach()
endfunction()

# Internal: sanitize a name into a valid Mermaid node ID.
function(_janus_registry_mermaid_id NAME OUT_VAR)
    string(REPLACE "-" "_" _id "${NAME}")
    string(REPLACE "." "_" _id "${_id}")
    set(${OUT_VAR} "${_id}" PARENT_SCOPE)
endfunction()

# Internal: map a shape alias to Mermaid open/close delimiters.
# Supported aliases:
#   ROUNDED_RECT  name("label")     — rounded rectangle
#   STADIUM       name(["label"])   — stadium / pill
#   RECT          name["label"]     — rectangle
#   SUBROUTINE    name[["label"]]   — subroutine / double rectangle
#   HEX           name{{"label"}}   — hexagon
#   CYLINDER      name[("label")]   — cylinder / database
#   CIRCLE        name(("label"))   — circle
function(_janus_registry_mermaid_shape SHAPE OUT_OPEN OUT_CLOSE)
    if("${SHAPE}" STREQUAL "ROUNDED_RECT")
        set(${OUT_OPEN}  "("  PARENT_SCOPE)
        set(${OUT_CLOSE} ")"  PARENT_SCOPE)
    elseif("${SHAPE}" STREQUAL "STADIUM")
        set(${OUT_OPEN}  "([" PARENT_SCOPE)
        set(${OUT_CLOSE} "])" PARENT_SCOPE)
    elseif("${SHAPE}" STREQUAL "RECT")
        set(${OUT_OPEN}  "["  PARENT_SCOPE)
        set(${OUT_CLOSE} "]"  PARENT_SCOPE)
    elseif("${SHAPE}" STREQUAL "SUBROUTINE")
        set(${OUT_OPEN}  "[[" PARENT_SCOPE)
        set(${OUT_CLOSE} "]]" PARENT_SCOPE)
    elseif("${SHAPE}" STREQUAL "HEX")
        set(${OUT_OPEN}  "{{" PARENT_SCOPE)
        set(${OUT_CLOSE} "}}" PARENT_SCOPE)
    elseif("${SHAPE}" STREQUAL "CYLINDER")
        set(${OUT_OPEN}  "[(" PARENT_SCOPE)
        set(${OUT_CLOSE} ")]" PARENT_SCOPE)
    elseif("${SHAPE}" STREQUAL "CIRCLE")
        set(${OUT_OPEN}  "((" PARENT_SCOPE)
        set(${OUT_CLOSE} "))" PARENT_SCOPE)
    else()
        message(FATAL_ERROR
            "Unknown Mermaid shape alias '${SHAPE}'. "
            "Valid: ROUNDED_RECT STADIUM RECT SUBROUTINE HEX CYLINDER CIRCLE")
    endif()
endfunction()

# Generate a Mermaid dependency graph and write it to OUTPUT_FILE.
#
# LAYERS is a list of layer specification strings, each with the format:
#   "Layer Label|SHAPE_ALIAS|TYPE1,TYPE2,..."
# SHAPE_ALIAS must be one of the aliases accepted by
# _janus_registry_mermaid_shape.
#
# DASHED_TYPES  — types whose incoming edges are rendered as dashed arrows.
# LABEL_PREFIX  — CMake variable prefix used for per-node label overrides.
#                 For each node <n>, if ${LABEL_PREFIX}_<n> is non-empty,
#                 that value is used as the display label instead of <n>.
# NOTE          — optional header line written above the fenced code block.
function(janus_registry_write_diagram)
    cmake_parse_arguments(
        ARG
        ""
        "REGISTRY;OUTPUT_FILE;NOTE;LABEL_PREFIX"
        "DASHED_TYPES;LAYERS"
        ${ARGN}
    )

    set(_pfx "JANUS_REG_${ARG_REGISTRY}")
    set(_names "${${_pfx}_NAMES}")

    set(_d "graph TD\n")

    # One subgraph per layer spec.
    foreach(_spec ${ARG_LAYERS})
        # Parse "Label|SHAPE|TYPE1,TYPE2"
        string(REPLACE "|" ";" _parts "${_spec}")
        list(GET _parts 0 _layer_label)
        list(GET _parts 1 _shape_name)
        list(GET _parts 2 _types_csv)
        string(REPLACE "," ";" _layer_types "${_types_csv}")

        _janus_registry_mermaid_shape("${_shape_name}" _open _close)

        set(_layer_nodes "")
        foreach(name ${_names})
            if("${${_pfx}_TYPE_${name}}" IN_LIST _layer_types)
                list(APPEND _layer_nodes "${name}")
            endif()
        endforeach()

        if(NOT _layer_nodes)
            continue()
        endif()

        string(REPLACE " " "_" _subgraph_id "${_layer_label}")
        string(TOLOWER "${_subgraph_id}" _subgraph_id)

        string(APPEND _d "  subgraph ${_subgraph_id}[\"${_layer_label}\"]\n")
        foreach(_n ${_layer_nodes})
            _janus_registry_mermaid_id("${_n}" _id)
            set(_label "${_n}")
            if(ARG_LABEL_PREFIX)
                set(_label_var "${ARG_LABEL_PREFIX}_${_n}")
                if(${_label_var})
                    set(_label "${${_label_var}}")
                endif()
            endif()
            string(APPEND _d "    ${_id}${_open}\"${_label}\"${_close}\n")
        endforeach()
        string(APPEND _d "  end\n")
    endforeach()

    # Edges — skip deps not present in this registry.
    foreach(name ${_names})
        _janus_registry_mermaid_id("${name}" _from)
        foreach(dep ${${_pfx}_DEPS_${name}})
            if(dep IN_LIST _names)
                _janus_registry_mermaid_id("${dep}" _to)
                if("${${_pfx}_TYPE_${dep}}" IN_LIST ARG_DASHED_TYPES)
                    string(APPEND _d "  ${_from} -.-> ${_to}\n")
                else()
                    string(APPEND _d "  ${_from} --> ${_to}\n")
                endif()
            endif()
        endforeach()
    endforeach()

    if(ARG_NOTE)
        set(_header "${ARG_NOTE}\n\n")
    else()
        set(_header "")
    endif()

    set(_content "${_header}\`\`\`mermaid\n${_d}\`\`\`\n")

    get_filename_component(_dir "${ARG_OUTPUT_FILE}" DIRECTORY)
    file(MAKE_DIRECTORY "${_dir}")
    file(WRITE "${ARG_OUTPUT_FILE}" "${_content}")
    message(STATUS "Generated dependency graph in: ${ARG_OUTPUT_FILE}")
endfunction()
