# Contract layer

Used to explicitly declare dependencies between subsystems.
A contract is a header-only module of shared types; each one lists the subsystems that may use it, and CMake rejects any other user
(see [docs/02-architecture.md](../../../docs/02-architecture.md)).

## Contracts

| Contract  | Consumers      | Purpose                                                                                       |
|-----------|----------------|-----------------------------------------------------------------------------------------------|
| `memmap`  | boot, mm       | Physical memory map: `boot_memmap_t` of `mem_region_t` entries, typed by `mem_region_type_t` |
| `display` | boot, drivers  | Display configuration: `display_info_t` and its `display_mode`                                |
