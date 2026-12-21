> *Generated for `aarch64` — run `cmake --preset <aarch64-preset>` to regenerate.*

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
    boot_limine[["boot_limine"]]
  end
  subgraph l6_composition_root["L6 Composition Root"]
    kmain["kmain"]
  end
  subgraph l7_kernel_images["L7 Kernel Images"]
    kernel_limine_elf{{"kernel-limine.elf"}}
  end
  subgraph contracts["Contracts"]
    janus_contract_memmap(("memmap"))
    janus_contract_display(("display"))
  end
  page_tables --> janus_asm
  kio --> fmt
  kio --> janus_asm
  kmalloc --> mem
  kmalloc --> kio
  boot -.-> janus_contract_memmap
  boot -.-> janus_contract_display
  boot_limine --> boot
  drivers -.-> janus_contract_display
  drivers --> janus_asm
  drivers --> gfx
  drivers --> page_tables
  drivers --> kio
  interrupts --> kio
  interrupts --> janus_asm
  mm --> kio
  mm --> mem
  mm -.-> janus_contract_memmap
  kmain --> drivers
  kmain --> boot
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
```
