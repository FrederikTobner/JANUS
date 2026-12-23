#[[
    Targets.cmake — aarch64 arch layer

    Sets the QEMU configuration variables and finds the UEFI firmware, which
    every aarch64 boot needs. Included by the root Targets.cmake orchestrator.

    Must define:
      janus_configure_qemu_aarch64()        — sets QEMU variables in PARENT_SCOPE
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

    janus_find_uefi_firmware(AARCH64_UEFI_FIRMWARE
        QEMU qemu-system-aarch64
        QEMU_IMAGE edk2-aarch64-code.fd
        MISSING "run-limine is disabled; QEMU tests will skip"
        CANDIDATES
            /usr/share/AAVMF/AAVMF_CODE.fd
            /usr/share/edk2/aarch64/QEMU_EFI.fd
            /usr/share/qemu-efi-aarch64/QEMU_EFI.fd)
    set(AARCH64_UEFI_FIRMWARE "${AARCH64_UEFI_FIRMWARE}" PARENT_SCOPE)
endfunction()
