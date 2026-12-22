#[[
    Targets.cmake — x86_64 arch layer

    Sets the QEMU configuration variables and defines the arch-specific special
    target run-uefi. Included by the root Targets.cmake orchestrator.

    Must define:
      janus_configure_qemu_x86_64()        — sets QEMU variables in PARENT_SCOPE
    May define:
      janus_add_special_targets_x86_64()   — creates run-uefi
]]

function(janus_configure_qemu_x86_64)
    set(QEMU_BINARY qemu-system-x86_64 PARENT_SCOPE)
    set(QEMU_MACHINE_FLAGS "" PARENT_SCOPE)
    # How a ktest kernel ends QEMU with its exit status (kernel/tests/ktest/src/ktest_exit.c).
    set(QEMU_KTEST_EXIT_FLAGS -device isa-debug-exit,iobase=0xf4,iosize=0x04 PARENT_SCOPE)
    set(QEMU_INSTALL_HINT
        "Install QEMU:"
        "  Arch: sudo pacman -S qemu-system-x86"
        "  Debian/Ubuntu: sudo apt install qemu-system-x86"
        PARENT_SCOPE)

    set(QEMU_DEBUG_LOG "${CMAKE_BINARY_DIR}/qemu-debug.log" PARENT_SCOPE)
    set(QEMU_DEBUG_OPTS
        -d cpu_reset,guest_errors,unimp -D "${CMAKE_BINARY_DIR}/qemu-debug.log"
        PARENT_SCOPE)
    set(QEMU_DEBUG_OPTS_VERBOSE
        -d cpu_reset,guest_errors,unimp,int -D "${CMAKE_BINARY_DIR}/qemu-debug.log"
        PARENT_SCOPE)

    # UEFI firmware (OVMF) for run-uefi. The other targets boot through the BIOS,
    # so a missing firmware only disables run-uefi.
    set(UEFI_FIRMWARE_INSTALL_HINT
        "Install UEFI firmware (OVMF):"
        "  Arch: sudo pacman -S edk2-ovmf"
        "  Debian/Ubuntu: sudo apt install ovmf"
        "Or point -D X86_64_UEFI_FIRMWARE=<path> at an OVMF code image."
        PARENT_SCOPE)

    janus_find_uefi_firmware(X86_64_UEFI_FIRMWARE
        QEMU qemu-system-x86_64
        QEMU_IMAGE edk2-x86_64-code.fd
        MISSING "run-uefi is disabled"
        CANDIDATES
            /usr/share/OVMF/OVMF_CODE_4M.fd
            /usr/share/OVMF/OVMF_CODE.fd
            /usr/share/edk2/x64/OVMF_CODE.4m.fd
            /usr/share/edk2-ovmf/x64/OVMF_CODE.fd
            /usr/share/edk2/ovmf/OVMF_CODE.fd)
    set(X86_64_UEFI_FIRMWARE "${X86_64_UEFI_FIRMWARE}" PARENT_SCOPE)
endfunction()

function(janus_add_special_targets_x86_64)
    if(NOT JANUS_QEMU_FOUND)
        janus_error_target(run-uefi "QEMU not installed." ${QEMU_INSTALL_HINT})
        return()
    endif()
    if(NOT X86_64_UEFI_FIRMWARE)
        janus_error_target(run-uefi "x86_64 UEFI firmware (OVMF) not found." ${UEFI_FIRMWARE_INSTALL_HINT})
        return()
    endif()

    # Boots the Limine ISO through UEFI instead of the BIOS. OVMF is split into a
    # code and a variable store image; the code image goes into a read-only flash
    # device (QEMU's -bios cannot load it). Without a variable store, settings
    # changed at runtime are not kept, which the boot does not need.
    add_custom_target(run-uefi
        COMMAND ${CMAKE_COMMAND} -E echo "QEMU debug log: ${QEMU_DEBUG_LOG}"
        COMMAND ${QEMU_BINARY} ${QEMU_MACHINE_FLAGS}
            -drive if=pflash,format=raw,readonly=on,file=${X86_64_UEFI_FIRMWARE}
            -cdrom ${CMAKE_BINARY_DIR}/${JANUS_ISO_NAME}
            -boot d -serial stdio -m 256M
            ${QEMU_DEBUG_OPTS} ${QEMU_DISPLAY_ARG}
        DEPENDS iso-limine
        USES_TERMINAL
        COMMENT "Boots the JANUS ISO via Limine in UEFI mode"
    )
endfunction()
