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
/// Defines the canonical memory region types, the memory map structure and the
/// functions that build and query it. The boot subsystem fills the map from the
/// bootloader's native format, and the memory manager reads it; kmain passes it
/// from one to the other.
///
/// A bootloader's map may be unsorted and contain overlapping regions (a BIOS
/// e820 map often does). memmap_sanitize() turns it into the form every reader
/// can rely on: sorted by address, no overlaps, no empty regions, and adjacent
/// regions of the same type merged. Where regions overlap, the more restrictive
/// type wins, so memory is never reported as usable when any source says it is
/// not.

#include <janus/errno.h>
#include <janus/types.h>

/// @brief Maximum number of memory map entries
///
/// 128 entries is sufficient for all real-world machines. Both Limine and
/// Multiboot2 produce far fewer entries in practice. Regions that do not fit
/// are counted in memmap::dropped.
#define MEMMAP_MAX_ENTRIES 128

/// @brief Type of a physical memory region
///
/// Values mirror the Limine memory map types for directness; Multiboot2
/// types are translated at parse time. Where regions overlap, memmap_sanitize()
/// keeps the most restrictive type, in this order (least restrictive first):
/// USABLE, BOOTLOADER_RECLAIMABLE, ACPI_RECLAIMABLE, FRAMEBUFFER,
/// KERNEL_AND_MODULES, ACPI_NVS, RESERVED, BAD.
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
///
/// Bootloaders do not guarantee page alignment; consumers that work in pages
/// (the PMM) round inwards themselves.
struct memmap_region {
    phys_addr_t base;             ///< Physical start address
    u64 length;                   ///< Length in bytes
    enum memmap_region_type type; ///< Region type
};

/// @brief Physical memory map populated at boot time
struct memmap {
    struct memmap_region entries[MEMMAP_MAX_ENTRIES]; ///< Region array
    u32 count;                                        ///< Number of valid entries
    u32 dropped;                                      ///< Regions that did not fit; 0 means the map is complete
};

/// @brief End address of a region (one past its last byte).
static inline phys_addr_t memmap_region_end(struct memmap_region const * region)
{
    return region->base + region->length;
}

/// @brief Make @p map empty.
void memmap_init(struct memmap * map);

/// @brief Append a region to @p map.
///
/// The map is not kept sorted; call memmap_sanitize() once all regions are in.
/// An empty region (@p length 0) is ignored.
///
/// @return JANUS_OK on success, JANUS_EINVAL if the end address
///         (@p base + @p length) does not fit in a phys_addr_t, JANUS_ENOSPC
///         if the map is full (the region is then counted in memmap::dropped)
error_t memmap_add(struct memmap * map, phys_addr_t base, u64 length, enum memmap_region_type type);

/// @brief Sort @p map, resolve overlaps and merge neighbours.
///
/// Afterwards the regions are sorted by base address, do not overlap, are not
/// empty, and adjacent regions of the same type are merged. Where regions
/// overlap, the more restrictive type wins (see enum memmap_region_type).
/// Splitting an overlap can produce more regions than before; those that do
/// not fit are dropped from the top of the address space and counted in
/// memmap::dropped.
///
/// Uses a static scratch buffer, so it must not run concurrently with itself
/// (it is meant for boot time).
///
/// @return JANUS_OK on success, JANUS_ENOSPC if regions had to be dropped
error_t memmap_sanitize(struct memmap * map);

/// @brief Mark a range of @p map with @p type, e.g. the kernel image.
///
/// Adds the range and sanitizes the map. Parts of the range that a more
/// restrictive type already covers keep that type, so a range can be reserved
/// but never made more usable than the map says.
///
/// @return As memmap_add(), or JANUS_ENOSPC from memmap_sanitize()
error_t memmap_reserve(struct memmap * map, phys_addr_t base, u64 length, enum memmap_region_type type);

/// @brief Find the region that contains @p addr.
///
/// @return The region, or NULL if @p addr lies in a gap of the map
struct memmap_region const * memmap_find(struct memmap const * map, phys_addr_t addr);

/// @brief Total length in bytes of all regions of @p type.
///
/// Counts overlapping regions twice; sanitize the map first for exact numbers.
u64 memmap_bytes_of(struct memmap const * map, enum memmap_region_type type);

/// @brief Short human-readable name of @p type, e.g. "usable" (for logging).
///
/// @return The name, or "unknown" for a value outside the enum
char const * memmap_region_type_name(enum memmap_region_type type);

#endif /* MEMMAP_MEMMAP_H */
