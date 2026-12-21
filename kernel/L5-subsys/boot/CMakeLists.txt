# Boot subsystem: protocol-agnostic core
janus_add_subsys(boot
    DEPENDENCIES
        janus_contract_memmap
        janus_contract_display
)

# Specific boot protocol implementations
foreach(protocol IN LISTS JANUS_BOOT_PROTOCOLS)
    add_subdirectory(protocol/${protocol})
endforeach()

# Protocols this architecture does not use are not built, so neither are their
# tests: keep the ktest check for unbuilt test files from reporting them.
file(GLOB _protocol_dirs LIST_DIRECTORIES true "${CMAKE_CURRENT_SOURCE_DIR}/protocol/*")
foreach(_dir IN LISTS _protocol_dirs)
    cmake_path(GET _dir FILENAME _protocol)
    if(IS_DIRECTORY "${_dir}" AND NOT _protocol IN_LIST JANUS_BOOT_PROTOCOLS)
        janus_ktest_optional_dir("${_dir}")
    endif()
endforeach()
