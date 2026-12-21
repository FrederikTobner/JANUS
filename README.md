<p align="center"><a href="https://github.com/FrederikTobner/JANUS"><img src="./images/JANUS_Logo_Small.jpg" alt="JANUS Logo" height="180"/></a></p>
<p align="center">A small monolithic kernel, supporting x86_64 and aarch64.</p>

[![Kernel](https://img.shields.io/github/actions/workflow/status/FrederikTobner/JANUS/kernel.yaml?branch=main&label=Kernel&logo=github)](https://github.com/FrederikTobner/JANUS/actions/workflows/kernel.yaml)
[![Tools](https://img.shields.io/github/actions/workflow/status/FrederikTobner/JANUS/tools.yaml?branch=main&label=Tools&logo=github)](https://github.com/FrederikTobner/JANUS/actions/workflows/tools.yaml)
[![Doxygen](https://img.shields.io/github/actions/workflow/status/FrederikTobner/JANUS/doxygen.yaml?branch=main&label=Doxygen&logo=github)](https://github.com/FrederikTobner/JANUS/actions/workflows/doxygen.yaml)
[![Smoke](https://img.shields.io/github/actions/workflow/status/FrederikTobner/JANUS/smoke.yaml?branch=main&label=Smoke&logo=github)](https://github.com/FrederikTobner/JANUS/actions/workflows/smoke.yaml)
[![KTest](https://img.shields.io/github/actions/workflow/status/FrederikTobner/JANUS/ktest.yaml?branch=main&label=KTest&logo=github)](https://github.com/FrederikTobner/JANUS/actions/workflows/ktest.yaml)
[![Coverage](https://codecov.io/gh/FrederikTobner/JANUS/graph/badge.svg)](https://codecov.io/gh/FrederikTobner/JANUS)
[![C Standard](https://img.shields.io/badge/C-C17%20freestanding-blue?logo=c)](https://en.cppreference.com/w/c/17)

## Features

* Higher half kernel
* TTY driver
* Framebuffer graphics
* VGA graphics
* Output using the serial port
* Paging
* Physical memory manager
* Kernel heap (slab allocator)
* In-kernel test framework (ktest), with QEMU-based boot tests

## Quick Start

For building the kernel the usage of one of the presets is recommended to simplify the configuration.

```bash
# Using presets (recommended):
cmake --preset x86_64-gcc        # or x86_64-clang, aarch64-gcc, aarch64-clang
cmake --build --preset x86_64-gcc
```

Currently the following presets are defined:

| Architecture | Compiler | Preset name   |
|--------------|----------|---------------|
| x86_64       | clang    | x86_64-clang  |
| x86_64       | gcc      | x86_64-gcc    |
| aarch64      | clang    | aarch64-clang |
| aarch64      | gcc      | aarch64-gcc   |

For creating all bootable ISOs for the current architecture with the supported boot protocols, the following command can be used:

```bash
cmake --build --preset x86_64-clang --target iso
```

For running the kernel in QEMU every supported boot protocol defines its own target:

```bash
cmake --build --preset x86_64-gcc --target run-<protocol>  # e.g. cmake --build --preset x86_64-gcc --target run-limine
```

The following boot protocols are supported by JANUS (per cpu architecture):

| Architecture | Supported Boot Protocols |
|--------------|--------------------------|
| x86_64       | limine, multiboot2       |
| aarch64      | limine                   |

A more detailed setup guide can be found in the [documentation](./docs/01-getting-started.md).

## License

This project is licensed under the [GNU AFFERO GENERAL PUBLIC LICENSE](LICENSE)
