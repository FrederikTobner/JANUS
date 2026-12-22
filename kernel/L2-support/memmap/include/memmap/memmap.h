/*****************************************************************************
 * Copyright (C) 2025 by Frederik Tobner                                     *
 *                                                                           *
 * This file is part of JANUS.                                              *
 *                                                                           *
 * Permission to use, copy, modify, and distribute this software and its     *
 * documentation under the terms of the GNU Affero General Public License is *
 * hereby granted.                                                           *
 * No representations are made about the suitability of this software for    *
 * any purpose.                                                              *
 * It is provided "as is" without express or implied warranty.               *
 * See the <https://www.gnu.org/licenses/agpl-3.0.en.html>                   *
 * GNU Affero General Public License                                         *
 * License for more details.                                                 *
 ****************************************************************************/

#ifndef MEMMAP_MEMMAP_H
#define MEMMAP_MEMMAP_H

/// @file memmap/memmap.h
/// @brief Protocol-agnostic physical memory map.
///
/// Defines the canonical memory region types and the memory map structure.
/// The boot subsystem fills the map from the bootloader's native format, and
/// the memory manager reads it; kmain passes it from one to the other.

#include <janus/types.h>

/// @brief Maximum number of memory map entries
///
/// 128 entries is sufficient for all real-world machines. Both Limine and
/// Multiboot2 produce far fewer entries in practice.
#define MEMMAP_MAX_ENTRIES 128

/// @brief Type of a physical memory region
///
/// Values mirror the Limine memory map types for directness; Multiboot2
/// types are translated at parse time.
enum memmap_region_type {
    MEMMAP_REGION_USABLE = 0,             ///< General-purpose usable RAM
    MEMMAP_REGION_RESERVED,               ///< Reserved — must not be touched
    MEMMAP_REGION_ACPI_RECLAIMABLE,       ///< ACPI tables — usable after ACPI init
    MEMMAP_REGION_ACPI_NVS,               ///< ACPI NVS — must be preserved
    MEMMAP_REGION_BAD,                    ///< Bad memory — hardware defect
    MEMMAP_REGION_BOOTLOADER_RECLAIMABLE, ///< Boot stack, page tables, responses — still in use
    MEMMAP_REGION_KERNEL_AND_MODULES,     ///< Kernel image and loaded modules
    MEMMAP_REGION_FRAMEBUFFER,            ///< Framebuffer memory
};

/// @brief A single physical memory region
struct memmap_region {
    phys_addr_t base;             ///< Physical start address (page-aligned)
    u64 length;                   ///< Length in bytes (page-aligned)
    enum memmap_region_type type; ///< Region type
};

/// @brief Physical memory map populated at boot time
struct memmap {
    struct memmap_region entries[MEMMAP_MAX_ENTRIES]; ///< Region array
    u32 count;                                        ///< Number of valid entries
};

#endif /* MEMMAP_MEMMAP_H */
