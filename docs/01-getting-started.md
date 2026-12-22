# Getting Started

## Dependencies

The following tools are required to configure, build, and run JANUS.
Where a distribution-specific install command is given, Debian/Ubuntu and Arch Linux are covered; other distributions may follow in the future.

### Build System

CMake 3.25 or later is required for the presets (`CMakePresets.json` uses schema version 6); configuring without presets works from CMake 3.20.

```bash
sudo apt install cmake ninja-build      # Debian
sudo pacman -S cmake ninja              # Arch Linux
```

Ninja is the recommended generator, but others should work as well.

```bash
sudo apt install ninja-build            # Debian
sudo pacman -S ninja                    # Arch Linux
```

### Compilers

Both GCC and Clang are supported for x86_64.
Cross-compiling for aarch64 requires the ARM64 GCC toolchain.
Clang can cross-compile natively but still needs the GNU linker from the cross-binutils package.

```bash
# x86_64
sudo apt install gcc clang
sudo pacman -S gcc clang

# aarch64 cross-toolchain
sudo apt install gcc-aarch64-linux-gnu llvm
sudo pacman -S aarch64-linux-gnu-gcc
```

### Assembler

NASM is required for x86_64 assembly. aarch64 on the other hand uses GAS, which ships with the cross-compiler toolchain and therefore requires no separate installation.

```bash
sudo apt install nasm
sudo pacman -S nasm
```

### Debugger

For the debugging workflow I use lldb, but you can use whatever debugger you prefer.
The repository includes a `.lldbinit` that automates connection to QEMU's debug server.

```bash
sudo apt install lldb gdb-multiarch
sudo pacman -S lldb gdb
```

### Emulator

QEMU is used to run the kernel in a virtual machine.
The `qemu-system-x86` and `qemu-system-arm` packages are required for x86_64 and aarch64 respectively.

```bash
sudo apt install qemu-system-x86 qemu-system-arm
sudo pacman -S qemu-system-x86 qemu-system-aarch64
```

On aarch64, the QEMU `virt` machine always boots through UEFI firmware.
On x86_64, the kernel boots through the BIOS; UEFI firmware (OVMF) is only needed for the optional `run-uefi` target.
CMake looks for the firmware in the distribution paths and in QEMU's own `share/qemu` folder; `-D AARCH64_UEFI_FIRMWARE=<path>` or `-D X86_64_UEFI_FIRMWARE=<path>` selects a specific image.

```bash
sudo apt install qemu-efi-aarch64 ovmf
sudo pacman -S edk2-aarch64 edk2-ovmf
```

### ISO and Bootloader Tools

xorriso and mtools are needed to produce bootable ISO images for Limine.
Multiboot2 (x86_64 only) additionally requires GRUB.

```bash
sudo apt install xorriso mtools grub-pc-bin
sudo pacman -S xorriso mtools grub
```

Limine itself is fetched automatically by CMake via `FetchContent` and does not need to be installed separately.

### Lua

The test harnesses (ktest and the smoke tests) are Lua scripts.
Lua 5.3, 5.4 or LuaJIT works.

```bash
sudo apt install lua5.4
sudo pacman -S lua
```

### Language Server

clangd provides IDE features such as autocompletion and jump-to-definition.
The repository includes a `.clangd` configuration file that points clangd at the root of the repository.
CMake also generates `compile_commands.json` in each build directory; the recommended setup is a symbolic link to the one of the preset you work with, e.g. `ln -s build-x86_64-gcc/compile_commands.json`.

```bash
sudo apt install clangd
sudo pacman -S clang   # includes clangd on Arch
```

## Building

The recommended workflow uses CMake presets, which bundle the generator, toolchain file, and build directory into a single named configuration:

```bash
cmake --preset x86_64-gcc
cmake --build --preset x86_64-gcc
```

Each preset writes to its own build directory (`build-x86_64-gcc/`, etc.), so all four configurations can coexist on disk simultaneously.
If configure fails after a compiler or tool update because a cached path no longer exists, reconfigure from scratch with `cmake --preset <preset> --fresh`.

## Testing

The kernel has two test suites, both off by default; see [kernel/tests/README.md](../kernel/tests/README.md) for when to use which.
Enable them at configure time, build, and run them through the preset's CTest configuration:

```bash
cmake --preset x86_64-gcc -D JANUS_ENABLE_KTEST=ON -D JANUS_ENABLE_SMOKE_TESTS=ON
cmake --build --preset x86_64-gcc
ctest --preset x86_64-gcc -R ktest     # in-kernel unit tests, one CTest test per case
ctest --preset x86_64-gcc -R smoke     # boot tests on the serial output
```

Build before running `ctest`: the list of ktest cases comes from the linked kernel images.
Both suites boot the ISO in QEMU, so they need QEMU, Lua and, on aarch64, the UEFI firmware.
Without Lua, CMake warns at configure time and registers no tests; without QEMU or the firmware, the tests are reported as skipped.

The host tools in `tools/` have their own GoogleTest suite; see [docs/04-tools.md](04-tools.md).
