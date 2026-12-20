# JANUS Kernel Main Module

Core kernel initialization and orchestration.

This is the **only** module allowed to depend on subsystems.
It sits between the assembly entry points (`_start`) and the subsystem layer (`subsys/`).

## Tests

`tests/` holds ktest cases that check the wiring kmain is responsible for, using
the boot context through `kmain_boot_context()` (`internal/kmain/boot_info.h`).
`pmm_boot_memory_test.c` (suite `pmm_boot`) allocates every page the PMM hands
out and checks that each lies in usable memory per the boot memory map and
outside the kernel image, before writing to it.
