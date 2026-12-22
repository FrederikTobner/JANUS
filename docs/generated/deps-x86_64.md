> *Generated for `x86_64` — run `cmake --preset <x86_64-preset>` to regenerate.*

```mermaid
graph TD
  subgraph l1_asm["L1 ASM"]
    janus_asm[("janus_asm")]
  end
  subgraph l2_support["L2 Support"]
    gfx("gfx")
    fmt("fmt")
    page_tables("page_tables")
    mem("mem")
    memmap("memmap")
    display("display")
  end
  subgraph l3_runtime["L3 Runtime"]
    kio(["kio"])
  end
  subgraph l4_services["L4 Services"]
    kmalloc(["kmalloc"])
  end
  subgraph l5_subsystems["L5 Subsystems"]
    boot["boot"]
    drivers["drivers"]
    interrupts["interrupts"]
    mm["mm"]
  end
  subgraph l5_protocol_libraries["L5 Protocol Libraries"]
    boot_multiboot2[["boot_multiboot2"]]
    boot_limine[["boot_limine"]]
  end
  subgraph l6_composition_root["L6 Composition Root"]
    kmain["kmain"]
  end
  subgraph l7_kernel_images["L7 Kernel Images"]
    kernel_limine_elf{{"kernel-limine.elf"}}
    kernel_multiboot2_elf{{"kernel-multiboot2.elf"}}
  end
  page_tables --> janus_asm
  kio --> fmt
  kio --> janus_asm
  kmalloc --> mem
  kmalloc --> kio
  boot --> memmap
  boot --> display
  boot_multiboot2 --> boot
  boot_multiboot2 --> display
  boot_multiboot2 --> memmap
  boot_limine --> boot
  boot_limine --> display
  boot_limine --> memmap
  drivers --> display
  drivers --> janus_asm
  drivers --> gfx
  interrupts --> kio
  interrupts --> janus_asm
  mm --> kio
  mm --> mem
  mm --> memmap
  kmain --> drivers
  kmain --> boot
  kmain --> display
  kmain --> memmap
  kmain --> fmt
  kmain --> interrupts
  kmain --> kio
  kmain --> kmalloc
  kmain --> mm
  kernel_limine_elf --> boot
  kernel_limine_elf --> boot_limine
  kernel_limine_elf --> drivers
  kernel_limine_elf --> interrupts
  kernel_limine_elf --> kmalloc
  kernel_limine_elf --> mm
  kernel_limine_elf --> kmain
  kernel_multiboot2_elf --> boot
  kernel_multiboot2_elf --> boot_multiboot2
  kernel_multiboot2_elf --> drivers
  kernel_multiboot2_elf --> interrupts
  kernel_multiboot2_elf --> kmalloc
  kernel_multiboot2_elf --> mm
  kernel_multiboot2_elf --> kmain
```
