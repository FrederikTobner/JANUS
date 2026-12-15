#[[
    Targets.cmake — aarch64 arch layer

    Sets QEMU configuration variables and defines arch-specific special targets.
    Included by the root Targets.cmake orchestrator.

    Must define:
      janus_configure_qemu_aarch64()        — sets QEMU variables in PARENT_SCOPE
      janus_add_special_targets_aarch64()   — creates run-elf, run-uefi, debug-elf
]]

function(janus_configure_qemu_aarch64)
    set(QEMU_BINARY qemu-system-aarch64 PARENT_SCOPE)
    set(QEMU_MACHINE_FLAGS -M virt -cpu cortex-a72 -device ramfb PARENT_SCOPE)
    # How a ktest kernel ends QEMU with its exit status (kernel/tests/ktest/src/ktest_exit.c):
    # the semihosting SYS_EXIT call. Semihosting also lets the guest open host
    # files, so it is only enabled for ktest builds, which only call SYS_EXIT.
    set(QEMU_KTEST_EXIT_FLAGS -semihosting-config enable=on,target=native PARENT_SCOPE)
    set(QEMU_INSTALL_HINT
        "Install QEMU:"
        "  Arch: sudo pacman -S qemu-system-aarch64"
        "  Debian/Ubuntu: sudo apt install qemu-system-arm"
        PARENT_SCOPE)

    set(QEMU_DEBUG_LOG "${CMAKE_BINARY_DIR}/qemu-debug.log" PARENT_SCOPE)
    set(QEMU_DEBUG_OPTS
        -d cpu_reset,guest_errors,unimp -D "${CMAKE_BINARY_DIR}/qemu-debug.log"
        PARENT_SCOPE)
    set(QEMU_DEBUG_OPTS_VERBOSE
        -d cpu_reset,guest_errors,unimp,int -D "${CMAKE_BINARY_DIR}/qemu-debug.log"
        PARENT_SCOPE)

    # Find UEFI firmware (searched once, used by run/debug targets and the QEMU test runners).
    set(UEFI_FIRMWARE_INSTALL_HINT
        "Install UEFI firmware:"
        "  Arch: sudo pacman -S edk2-aarch64"
        "  Debian/Ubuntu: sudo apt install qemu-efi-aarch64"
        "Or point -D AARCH64_UEFI_FIRMWARE=<path> at an edk2 aarch64 image."
        PARENT_SCOPE)

    # A path given on the command line wins over the search. Only that override
    # is cached; a searched result is not, so newly installed firmware is found.
    set(AARCH64_UEFI_FIRMWARE "" CACHE FILEPATH
        "aarch64 UEFI firmware image passed to QEMU with -bios (empty: search the usual locations)")
    if(AARCH64_UEFI_FIRMWARE)
        if(NOT EXISTS "${AARCH64_UEFI_FIRMWARE}")
            message(WARNING "AARCH64_UEFI_FIRMWARE does not exist: ${AARCH64_UEFI_FIRMWARE}")
        endif()
        message(STATUS "aarch64 UEFI firmware (from AARCH64_UEFI_FIRMWARE): ${AARCH64_UEFI_FIRMWARE}")
        set(AARCH64_UEFI_FIRMWARE "${AARCH64_UEFI_FIRMWARE}" PARENT_SCOPE)
        return()
    endif()

    # Distribution firmware packages first.
    set(_candidates
        "/usr/share/AAVMF/AAVMF_CODE.fd"
        "/usr/share/edk2/aarch64/QEMU_EFI.fd"
        "/usr/share/qemu-efi-aarch64/QEMU_EFI.fd")
    # Then the edk2 build QEMU itself ships in <prefix>/share/qemu. This covers
    # NixOS and Homebrew, where none of the paths above exist. Both the PATH entry
    # and its resolved target are tried, since the former is often a symlink.
    find_program(QEMU_EXECUTABLE qemu-system-aarch64)
    if(QEMU_EXECUTABLE)
        file(REAL_PATH "${QEMU_EXECUTABLE}" _qemu_real)
        foreach(_exe IN ITEMS "${QEMU_EXECUTABLE}" "${_qemu_real}")
            cmake_path(GET _exe PARENT_PATH _bin_dir)
            list(APPEND _candidates "${_bin_dir}/../share/qemu/edk2-aarch64-code.fd")
        endforeach()
    endif()
    list(APPEND _candidates "/usr/share/qemu/edk2-aarch64-code.fd")

    set(_found "")
    foreach(_fw IN LISTS _candidates)
        if(EXISTS "${_fw}")
            file(REAL_PATH "${_fw}" _found)
            break()
        endif()
    endforeach()

    if(_found)
        message(STATUS "aarch64 UEFI firmware: ${_found}")
    else()
        message(STATUS "aarch64 UEFI firmware: not found (run-limine is disabled; QEMU tests will skip)")
    endif()
    set(AARCH64_UEFI_FIRMWARE "${_found}" PARENT_SCOPE)
endfunction()

function(janus_add_special_targets_aarch64)
    if(NOT JANUS_QEMU_FOUND)
        janus_error_target(run-elf "QEMU not installed." ${QEMU_INSTALL_HINT})
        janus_error_target(run-uefi "QEMU not installed." ${QEMU_INSTALL_HINT})
        janus_error_target(debug-elf "QEMU not installed." ${QEMU_INSTALL_HINT})
        return()
    endif()

    # Direct kernel boot (bypasses Limine — for debugging only)
    add_custom_target(run-elf
        COMMAND ${CMAKE_COMMAND} -E echo
            "WARNING: Direct kernel boot bypasses Limine bootloader."
        COMMAND ${CMAKE_COMMAND} -E echo
            "         The kernel will not receive Limine protocol data."
        COMMAND ${CMAKE_COMMAND} -E echo
            "         Use the target 'run-limine' for proper Limine boot."
        COMMAND ${CMAKE_COMMAND} -E echo "QEMU debug log: ${QEMU_DEBUG_LOG}"
        COMMAND ${QEMU_BINARY}
            -M virt -cpu cortex-a72
            -m 256M -serial stdio
            -kernel $<TARGET_FILE:kernel-limine.elf>
            ${QEMU_DEBUG_OPTS} ${QEMU_DISPLAY_ARG}
        DEPENDS kernel-limine.elf
        USES_TERMINAL
        COMMENT "Boots kernel directly (no Limine — limited)"
    )

    # Direct kernel debug (bypasses Limine)
    add_custom_target(debug-elf
        COMMAND ${CMAKE_COMMAND} -E echo "QEMU debug log [verbose]: ${QEMU_DEBUG_LOG}"
        COMMAND ${QEMU_BINARY}
            -M virt -cpu cortex-a72
            -m 256M -serial stdio
            -kernel $<TARGET_FILE:kernel-limine.elf>
            -s -S ${QEMU_DEBUG_OPTS_VERBOSE} ${QEMU_DISPLAY_ARG}
        DEPENDS kernel-limine.elf
        USES_TERMINAL
        COMMENT "Debug kernel directly with GDB (no Limine)"
    )

    # run-uefi is the same as run-limine on aarch64 (always UEFI)
    add_custom_target(run-uefi DEPENDS run-limine)
endfunction()
