#[[
    Targets.cmake — Image-assembly orchestrator

    Three-layer target system mirroring the kernel source structure:
      cmake/image/Targets.cmake                ← this file: orchestration + shared helpers
      cmake/image/arch/<arch>/Targets.cmake    ← QEMU config + special targets (run-uefi)
      cmake/image/boot/<proto>/Targets.cmake   ← iso/run/debug per boot protocol

    Protocols are discovered by convention: a protocol exists if and only if
    cmake/image/boot/<proto>/Targets.cmake is present. JANUS_BOOT_PROTOCOLS
    (set per-arch in cmake/arch/<arch>/BootProtocols.cmake) selects which
    protocols to enable. Validation ensures consistency.

    Limine is fetched automatically via FetchContent.
]]

include(FetchContent)
FetchContent_Declare(
    limine
    GIT_REPOSITORY https://github.com/limine-bootloader/limine.git
    GIT_TAG        v8.x-binary
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(limine)

# Discover all known protocols from cmake/image/boot/*/Targets.cmake
file(GLOB _proto_modules
     "${CMAKE_SOURCE_DIR}/cmake/image/boot/*/Targets.cmake")

set(JANUS_ALL_PROTOCOLS "")
foreach(_mod IN LISTS _proto_modules)
    get_filename_component(_dir "${_mod}" DIRECTORY)
    get_filename_component(_proto "${_dir}" NAME)
    list(APPEND JANUS_ALL_PROTOCOLS "${_proto}")
endforeach()

# Validate: every arch-selected protocol must have a module file
foreach(_proto IN LISTS JANUS_BOOT_PROTOCOLS)
    if(NOT _proto IN_LIST JANUS_ALL_PROTOCOLS)
        message(FATAL_ERROR
            "Protocol '${_proto}' listed in JANUS_BOOT_PROTOCOLS but "
            "cmake/image/boot/${_proto}/Targets.cmake does not exist.")
    endif()
endforeach()

# Create a target that prints an error message and fails.
function(janus_error_target TARGET_NAME ERROR_MSG)
    set(_cmds COMMAND ${CMAKE_COMMAND} -E echo "ERROR: ${ERROR_MSG}")
    foreach(_hint IN LISTS ARGN)
        list(APPEND _cmds COMMAND ${CMAKE_COMMAND} -E echo "${_hint}")
    endforeach()
    list(APPEND _cmds COMMAND ${CMAKE_COMMAND} -E false)
    add_custom_target(${TARGET_NAME} ${_cmds}
        USES_TERMINAL
        COMMENT "${ERROR_MSG}")
endfunction()

# Register the CTest test that builds iso-<PROTO> and return its fixture name in
# OUT_FIXTURE. Every QEMU test harness (smoke, ktest) boots the same ISO, so the
# test is registered once and shared: CTest test names must be unique.
function(janus_add_iso_build_test PROTO OUT_FIXTURE)
    set(_test "build_iso-${PROTO}")
    set(_fixture "iso_${PROTO}")
    if(NOT TEST ${_test})
        add_test(NAME ${_test}
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target iso-${PROTO})
        set_tests_properties(${_test} PROPERTIES FIXTURES_SETUP ${_fixture})
    endif()
    set(${OUT_FIXTURE} "${_fixture}" PARENT_SCOPE)
endfunction()

# Check for required external tools and provide helpful error messages.
function(janus_check_required_tools)
    set(MISSING_TOOLS "")
    set(INSTALL_HINTS "")

    # NASM (assembler)
    find_program(NASM_EXECUTABLE nasm)
    if(NOT NASM_EXECUTABLE)
        list(APPEND MISSING_TOOLS "nasm")
        list(APPEND INSTALL_HINTS "  nasm:\n    Arch: sudo pacman -S nasm\n    Debian/Ubuntu: sudo apt install nasm")
    endif()

    # xorriso (ISO creation)
    find_program(XORRISO_EXECUTABLE xorriso)
    if(NOT XORRISO_EXECUTABLE)
        list(APPEND MISSING_TOOLS "xorriso")
        list(APPEND INSTALL_HINTS "  xorriso:\n    Arch: sudo pacman -S libisoburn\n    Debian/Ubuntu: sudo apt install xorriso")
    endif()

    # QEMU (emulation) — binary name comes from arch layer
    find_program(QEMU_EXECUTABLE ${QEMU_BINARY})
    if(NOT QEMU_EXECUTABLE)
        list(APPEND MISSING_TOOLS "${QEMU_BINARY}")
        string(REPLACE ";" "\n" _hint "${QEMU_INSTALL_HINT}")
        list(APPEND INSTALL_HINTS "  ${QEMU_BINARY}:\n${_hint}")
    endif()

    # Check whether GRUB is needed for the current boot protocols
    if("multiboot2" IN_LIST JANUS_BOOT_PROTOCOLS)
        # grub-mkrescue (GRUB ISO creation)
        find_program(GRUB_MKRESCUE_EXECUTABLE grub-mkrescue)
        if(NOT GRUB_MKRESCUE_EXECUTABLE)
            list(APPEND MISSING_TOOLS "grub-mkrescue")
            list(APPEND INSTALL_HINTS "  grub-mkrescue:\n    Arch: sudo pacman -S grub\n    Debian/Ubuntu: sudo apt install grub-pc-bin grub-common xorriso mtools")
        endif()
    endif() # if("multiboot2" IN LISTS JANUS_BOOT_PROTOCOLS)

    # Limine is fetched automatically via FetchContent (no system install needed)

    # Report missing tools
    if(MISSING_TOOLS)
        string(REPLACE ";" ", " MISSING_LIST "${MISSING_TOOLS}")
        string(REPLACE ";" "\n" HINTS_TEXT "${INSTALL_HINTS}")
        message(WARNING
            "The following tools are not installed: ${MISSING_LIST}\n"
            "Some build targets may fail.\n\n"
            "Installation instructions:\n${HINTS_TEXT}\n"
        )
    endif()

    # Export found tools to parent scope
    set(JANUS_XORRISO_FOUND ${XORRISO_EXECUTABLE} PARENT_SCOPE)
    set(JANUS_QEMU_FOUND ${QEMU_EXECUTABLE} PARENT_SCOPE)
    set(JANUS_GRUB_MKRESCUE_FOUND ${GRUB_MKRESCUE_EXECUTABLE} PARENT_SCOPE)
endfunction()

# Find a UEFI firmware image for QEMU and store its path in <VAR> (empty if none).
#
#   janus_find_uefi_firmware(<VAR>
#       QEMU        <qemu-system binary>      # its share/qemu folder is searched
#       QEMU_IMAGE  <file in share/qemu>      # e.g. edk2-x86_64-code.fd
#       MISSING     <status note when not found>
#       CANDIDATES  <distribution path>...)   # tried first, in order
#
# A path given with -D <VAR>=<path> wins over the search. Only that override is
# cached; a searched result is not, so newly installed firmware is found.
function(janus_find_uefi_firmware VAR)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "QEMU;QEMU_IMAGE;MISSING" "CANDIDATES")

    set(${VAR} "" CACHE FILEPATH
        "UEFI firmware image for QEMU (empty: search the usual locations)")
    if(${VAR})
        if(NOT EXISTS "${${VAR}}")
            message(WARNING "${VAR} does not exist: ${${VAR}}")
        endif()
        message(STATUS "UEFI firmware (from ${VAR}): ${${VAR}}")
        set(${VAR} "${${VAR}}" PARENT_SCOPE)
        return()
    endif()

    # Distribution firmware packages first, then the edk2 build QEMU itself
    # ships in <prefix>/share/qemu. The latter covers NixOS and Homebrew, where
    # no distribution path exists. Both the PATH entry and its resolved target
    # are tried, since the former is often a symlink.
    set(_candidates ${ARG_CANDIDATES})
    find_program(_qemu_exe_${VAR} ${ARG_QEMU})
    if(_qemu_exe_${VAR})
        file(REAL_PATH "${_qemu_exe_${VAR}}" _qemu_real)
        foreach(_exe IN ITEMS "${_qemu_exe_${VAR}}" "${_qemu_real}")
            cmake_path(GET _exe PARENT_PATH _bin_dir)
            list(APPEND _candidates "${_bin_dir}/../share/qemu/${ARG_QEMU_IMAGE}")
        endforeach()
    endif()
    list(APPEND _candidates "/usr/share/qemu/${ARG_QEMU_IMAGE}")

    set(_found "")
    foreach(_fw IN LISTS _candidates)
        if(EXISTS "${_fw}")
            file(REAL_PATH "${_fw}" _found)
            break()
        endif()
    endforeach()

    if(_found)
        message(STATUS "UEFI firmware: ${_found}")
    else()
        message(STATUS "UEFI firmware: not found (${ARG_MISSING})")
    endif()
    set(${VAR} "${_found}" PARENT_SCOPE)
endfunction()

# Set up Limine data directory and CLI tool from FetchContent.
function(janus_find_limine)
    # Limine fetched via FetchContent — data files live at the source root
    set(LIMINE_DATA_DIR "${limine_SOURCE_DIR}" PARENT_SCOPE)

    # Build the Limine CLI tool from source (needed for bios-install on x86_64).
    # The binary branch ships limine.c + a Makefile that compiles it with the host CC.
    if(JANUS_TARGET_ARCH STREQUAL "x86_64")
        set(LIMINE_EXECUTABLE "${limine_SOURCE_DIR}/limine" PARENT_SCOPE)
        add_custom_command(
            OUTPUT "${limine_SOURCE_DIR}/limine"
            COMMAND make -C "${limine_SOURCE_DIR}"
            COMMENT "Building Limine CLI tool"
        )
        add_custom_target(limine-cli DEPENDS "${limine_SOURCE_DIR}/limine")
    endif()
endfunction()

# Detect QEMU display backend for tiling WMs.
function(janus_configure_qemu_display)
    if(DEFINED ENV{XDG_CURRENT_DESKTOP} AND "$ENV{XDG_CURRENT_DESKTOP}" STREQUAL "i3")
        find_program(SDL2_CONFIG_EXECUTABLE sdl2-config)
        find_program(PKG_CONFIG_EXECUTABLE pkg-config)

        if(SDL2_CONFIG_EXECUTABLE)
            set(QEMU_DISPLAY_ARG -display sdl PARENT_SCOPE)
        elseif(PKG_CONFIG_EXECUTABLE)
            execute_process(
                COMMAND ${PKG_CONFIG_EXECUTABLE} --exists gtk+-3.0
                RESULT_VARIABLE GTK3_NOT_FOUND
            )
            if(NOT GTK3_NOT_FOUND)
                set(QEMU_DISPLAY_ARG -display gtk PARENT_SCOPE)
            else()
                message(WARNING "Neither SDL2 nor GTK3 development libraries found. "
                    "QEMU display argument will not be set. QEMU may start a VNC server under i3.")
                set(QEMU_DISPLAY_ARG "" PARENT_SCOPE)
            endif()
        else()
            message(WARNING "Neither SDL2 nor GTK3 development libraries found. "
                "QEMU display argument will not be set. QEMU may start a VNC server under i3.")
            set(QEMU_DISPLAY_ARG "" PARENT_SCOPE)
        endif()
    else()
        set(QEMU_DISPLAY_ARG "" PARENT_SCOPE)
    endif()
endfunction()

function(janus_add_targets)
    set(JANUS_ISO_NAME "janus_${JANUS_TARGET_ARCH}.iso")

    # Configure boot protocol templates
    if("limine" IN_LIST JANUS_BOOT_PROTOCOLS)
        configure_file(
            ${CMAKE_SOURCE_DIR}/cmake/image/boot/limine/limine.conf.in
            ${CMAKE_BINARY_DIR}/limine.conf
            @ONLY
        )
    endif()
    if("multiboot2" IN_LIST JANUS_BOOT_PROTOCOLS)
        configure_file(
            ${CMAKE_SOURCE_DIR}/cmake/image/boot/multiboot2/grub.cfg.in
            ${CMAKE_BINARY_DIR}/grub.cfg
            @ONLY
        )
    endif()

    # Include and call per-protocol modules for enabled protocols
    foreach(_proto IN LISTS JANUS_BOOT_PROTOCOLS)
        include("${CMAKE_SOURCE_DIR}/cmake/image/boot/${_proto}/Targets.cmake")
        cmake_language(CALL janus_iso_${_proto})
        cmake_language(CALL janus_run_${_proto})
        cmake_language(CALL janus_debug_${_proto})
    endforeach()

    # Error stubs for protocols not supported on this architecture
    foreach(_proto IN LISTS JANUS_ALL_PROTOCOLS)
        if(NOT _proto IN_LIST JANUS_BOOT_PROTOCOLS)
            janus_error_target(iso-${_proto}
                "${_proto} not supported on ${JANUS_TARGET_ARCH}.")
            janus_error_target(run-${_proto}
                "${_proto} not supported on ${JANUS_TARGET_ARCH}.")
            janus_error_target(debug-${_proto}
                "${_proto} not supported on ${JANUS_TARGET_ARCH}.")
        endif()
    endforeach()

    # Umbrella iso target
    set(_iso_deps)
    foreach(_proto IN LISTS JANUS_BOOT_PROTOCOLS)
        list(APPEND _iso_deps iso-${_proto})
    endforeach()
    add_custom_target(iso DEPENDS ${_iso_deps})

    # Arch-specific special targets (x86_64: run-uefi)
    if(COMMAND janus_add_special_targets_${JANUS_TARGET_ARCH})
        cmake_language(CALL janus_add_special_targets_${JANUS_TARGET_ARCH})
    endif()

    # Host side smoke tests
    if(COMMAND janus_register_smoke_tests)
        janus_register_smoke_tests()
    endif()

    # Host side runner for the in-kernel ktest suite
    if(COMMAND janus_register_ktest_tests)
        janus_register_ktest_tests()
    endif()
endfunction()

function(janus_setup_targets)
    # 1. Include arch layer — sets QEMU variables
    include("${CMAKE_SOURCE_DIR}/cmake/image/arch/${JANUS_TARGET_ARCH}/Targets.cmake")
    cmake_language(CALL janus_configure_qemu_${JANUS_TARGET_ARCH})

    # A ktest kernel ends QEMU itself once its tests ran. Every QEMU invocation
    # (run/debug targets and the test runners) gets the exit device, so the run
    # stops with the verdict as its exit status instead of halting or, on
    # aarch64, faulting on the semihosting trap.
    if(JANUS_ENABLE_KTEST)
        list(APPEND QEMU_MACHINE_FLAGS ${QEMU_KTEST_EXIT_FLAGS})
    endif()

    # 2. Check external tools (uses QEMU_BINARY from arch layer)
    janus_check_required_tools()

    # 3. Set up Limine FetchContent paths
    janus_find_limine()

    # 4. Detect QEMU display backend
    janus_configure_qemu_display()

    # 5. Create all targets (protocol + arch-specific)
    janus_add_targets()
endfunction()

function(janus_print_targets)

    message(STATUS "Available targets:")
    # Compute the widest command column so every " - " separator aligns.
    # Column width = length of the longest "<cmd>" string.
    set(_max_col 5) # bare "ninja"
    foreach(_cmd IN ITEMS "iso" "run-uefi")
        string(LENGTH "${_cmd}" _len)
        math(EXPR _col "6 + ${_len}")
        if(_col GREATER _max_col)
            set(_max_col ${_col})
        endif()
    endforeach()
    foreach(_proto IN LISTS JANUS_BOOT_PROTOCOLS)
        foreach(_pfx IN ITEMS "iso-" "run-" "debug-")
            string(LENGTH "${_pfx}${_proto}" _len)
            math(EXPR _col "6 + ${_len}")
            if(_col GREATER _max_col)
                set(_max_col ${_col})
            endif()
        endforeach()
    endforeach()
    # Print one aligned target line: "  [<cmd>]<pad> - <desc>"
    macro(_janus_msg _cmd _desc)
        if("${_cmd}" STREQUAL "")
            math(EXPR _pad "${_max_col} - 5 + 1")
            string(REPEAT " " ${_pad} _sp)
            message(STATUS "  ${_sp}- ${_desc}")
        else()
            string(LENGTH "${_cmd}" _clen)
            math(EXPR _pad "${_max_col} - 6 - ${_clen} + 1")
            string(REPEAT " " ${_pad} _sp)
            message(STATUS "  ${_cmd}${_sp}- ${_desc}")
        endif()
    endmacro()
    _janus_msg("all" "Build all kernel ELFs")
    _janus_msg("iso" "Create all ISOs for this architecture")
    foreach(_proto IN LISTS JANUS_BOOT_PROTOCOLS)
        _janus_msg("iso-${_proto}" "Create ISO for the ${_proto} boot protocol")
        _janus_msg("run-${_proto}" "Run ISO for the ${_proto} boot protocol")
        _janus_msg("debug-${_proto}" "Debug ISO for the ${_proto} boot protocol")
    endforeach()
    if(JANUS_TARGET_ARCH STREQUAL "x86_64")
        _janus_msg("run-uefi" "Run the Limine ISO in UEFI mode (OVMF)")
    endif()
    message(STATUS "================================================================================")
endfunction()
