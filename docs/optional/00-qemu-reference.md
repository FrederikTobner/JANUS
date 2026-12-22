# QEMU Reference

The following document provides a reference for running JANUS in QEMU, including useful flags and commands for debugging.

## Invocation

The `run-<protocol>` and `debug-<protocol>` CMake targets invoke QEMU with the correct flags for the selected preset; on x86_64, `run-uefi` boots the Limine ISO through UEFI instead of the BIOS.
Direct invocation is rarely necessary, but the underlying commands are:

```bash
# x86_64 Limine ISO (BIOS)
qemu-system-x86_64 -cdrom build-x86_64-gcc/janus_x86_64.iso -serial stdio -m 256M

# x86_64 Limine ISO (UEFI): OVMF's code image as a read-only flash device
qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file=<OVMF_CODE.fd> \
    -cdrom build-x86_64-gcc/janus_x86_64.iso -serial stdio -m 256M

# aarch64 Limine ISO (always UEFI)
qemu-system-aarch64 -M virt -cpu cortex-a72 -device ramfb -bios <edk2-aarch64-code.fd> \
    -cdrom build-aarch64-gcc/janus_aarch64.iso -serial stdio -m 256M
```

For the firmware, use the path CMake prints at configure time (`UEFI firmware: ...`), or the one you passed with `-D X86_64_UEFI_FIRMWARE=` / `-D AARCH64_UEFI_FIRMWARE=`.
The kernel cannot be booted with `-kernel`: it needs Limine or GRUB to pass it the boot information.

## Useful Flags

| Flag                                 | Effect                                                       |
|--------------------------------------|--------------------------------------------------------------|
| `-serial stdio`                      | Redirect the virtual serial port to the host terminal        |
| `-m 256M`                            | Set guest RAM size                                           |
| `-no-reboot`                         | Exit the VM instead of rebooting on triple fault             |
| `-no-shutdown`                       | Keep QEMU open after the guest halts                         |
| `-d int,cpu_reset`                   | Log all interrupts and CPU resets to stderr                  |
| `-D qemu.log`                        | Write debug log to a file instead of stderr                  |
| `-s`                                 | Start a GDB server on `localhost:1234`                       |
| `-S`                                 | Freeze the CPU at startup and wait for a debugger connection |
| `-drive if=pflash,...,file=<OVMF>`   | Boot in UEFI mode (x86_64, see above)                        |

## QEMU Monitor

The QEMU monitor is accessible by pressing `Ctrl+A C` when running with `-serial stdio`.
It provides direct inspection of the emulated machine state without stopping the guest CPU:

| Command             | Description                                                    |
|---------------------|----------------------------------------------------------------|
| `info registers`    | Dump all CPU registers                                         |
| `info mem`          | Show active virtual memory mappings                            |
| `xp /16xw 0x100000` | Read 16 words from physical address 0x100000 (bypasses paging) |
| `info mtree`        | Print the full memory region tree                              |
| `info irq`          | Show IRQ statistics                                            |
| `quit`              | Terminate QEMU immediately                                     |
