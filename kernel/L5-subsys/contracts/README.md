# Contract layer

Used to explicitly declare dependencies between subsystems.
A contract is a header-only module of shared types; each one lists the subsystems that may use it, and CMake rejects any other user
(see [docs/02-architecture.md](../../../docs/02-architecture.md)).

## Contracts

| Contract  | Consumers     | Purpose                                                                                                   |
|-----------|---------------|-----------------------------------------------------------------------------------------------------------|
| `memmap`  | boot, mm      | Physical memory map: `struct boot_memmap` of `struct mem_region` entries, typed by `enum mem_region_type` |
| `display` | boot, drivers | Display configuration: `struct display_info` and its mode, `enum display_mode`                            |
