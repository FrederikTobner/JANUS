/*****************************************************************************
 * Copyright (C) 2026 by Frederik Tobner                                     *
 *                                                                           *
 * This file is part of JANUS.                                               *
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

/// @file memmap.c
/// @brief Building, sanitizing and querying the physical memory map.
///
/// memmap_sanitize() sweeps over the region boundaries: every start and end
/// address of a region is a boundary point, and between two neighbouring
/// points the type is constant. Each such interval gets the most restrictive
/// type of the regions covering it, and neighbouring intervals of the same type
/// are merged.

#include <memmap/memmap.h>

#include <janus/attributes.h>

/// At most two boundary points per region: its start and its end.
#define MEMMAP_MAX_POINTS (2 * MEMMAP_MAX_ENTRIES)

/// Scratch buffers of memmap_sanitize(), static because they are too large for
/// the early boot stack (2 KiB of points and 3 KiB of regions).
static phys_addr_t g_points[MEMMAP_MAX_POINTS];
static struct memmap_region g_sanitized[MEMMAP_MAX_ENTRIES];

/// Restrictiveness of @p type: where regions overlap, the higher rank wins.
/// Unknown values rank like MEMMAP_REGION_RESERVED.
static u32 memmap_rank(enum memmap_region_type type);

/// End of @p region, clamped to the top of the address space, so a region that
/// was written without memmap_add() cannot wrap around.
static phys_addr_t memmap_clamped_end(struct memmap_region const * region);

/// Sort @p points in ascending order and remove duplicates.
/// @return The number of distinct points, now at the start of @p points
static u32 memmap_sort_unique(phys_addr_t * points, u32 count);

/// The most restrictive region of @p map that covers [@p start, @p end).
/// @return The region, or NULL if none covers it (a gap in the map)
static struct memmap_region const * memmap_winner(struct memmap const * map, phys_addr_t start, phys_addr_t end);

void memmap_init(struct memmap * map)
{
    map->count = 0;
    map->dropped = 0;
}

error_t memmap_add(struct memmap * map, phys_addr_t base, u64 length, enum memmap_region_type type)
{
    if (length == 0) {
        return JANUS_OK;
    }
    if (UNLIKELY(length > ~(phys_addr_t) 0 - base)) {
        return JANUS_EINVAL;
    }
    if (UNLIKELY(map->count >= MEMMAP_MAX_ENTRIES)) {
        ++map->dropped;
        return JANUS_ENOSPC;
    }
    struct memmap_region const region = {.base = base, .length = length, .type = type};
    map->entries[map->count] = region;
    ++map->count;
    return JANUS_OK;
}

__cold error_t memmap_sanitize(struct memmap * map)
{
    u32 points = 0;
    for (u32 i = 0; i < map->count; ++i) {
        struct memmap_region const * const region = &map->entries[i];
        if (region->length != 0) {
            g_points[points++] = region->base;
            g_points[points++] = memmap_clamped_end(region);
        }
    }
    points = memmap_sort_unique(g_points, points);

    u32 count = 0;
    u32 dropped = 0;
    for (u32 i = 0; i + 1 < points; ++i) {
        phys_addr_t const start = g_points[i];
        phys_addr_t const end = g_points[i + 1];
        struct memmap_region const * const winner = memmap_winner(map, start, end);
        if (winner == NULL) {
            continue; // a gap between regions
        }
        struct memmap_region * const last = count > 0 ? &g_sanitized[count - 1] : NULL;
        if (last != NULL && last->type == winner->type && memmap_region_end(last) == start) {
            last->length += end - start;
            continue;
        }
        if (count == MEMMAP_MAX_ENTRIES) {
            ++dropped;
            continue;
        }
        struct memmap_region const region = {.base = start, .length = end - start, .type = winner->type};
        g_sanitized[count] = region;
        ++count;
    }

    for (u32 i = 0; i < count; ++i) {
        map->entries[i] = g_sanitized[i];
    }
    map->count = count;
    map->dropped += dropped;
    return dropped == 0 ? JANUS_OK : JANUS_ENOSPC;
}

__cold error_t memmap_reserve(struct memmap * map, phys_addr_t base, u64 length, enum memmap_region_type type)
{
    if (map->count == MEMMAP_MAX_ENTRIES) {
        (void) memmap_sanitize(map); // merging may free an entry for the new range
    }
    error_t const err = memmap_add(map, base, length, type);
    if (err != JANUS_OK) {
        return err;
    }
    return memmap_sanitize(map);
}

struct memmap_region const * memmap_find(struct memmap const * map, phys_addr_t addr)
{
    for (u32 i = 0; i < map->count; ++i) {
        struct memmap_region const * const region = &map->entries[i];
        if (addr >= region->base && addr < memmap_clamped_end(region)) {
            return region;
        }
    }
    return NULL;
}

u64 memmap_bytes_of(struct memmap const * map, enum memmap_region_type type)
{
    u64 total = 0;
    for (u32 i = 0; i < map->count; ++i) {
        if (map->entries[i].type == type) {
            total += map->entries[i].length;
        }
    }
    return total;
}

char const * memmap_region_type_name(enum memmap_region_type type)
{
    switch (type) {
    case MEMMAP_REGION_USABLE:
        return "usable";
    case MEMMAP_REGION_RESERVED:
        return "reserved";
    case MEMMAP_REGION_ACPI_RECLAIMABLE:
        return "ACPI reclaimable";
    case MEMMAP_REGION_ACPI_NVS:
        return "ACPI NVS";
    case MEMMAP_REGION_BAD:
        return "bad";
    case MEMMAP_REGION_BOOTLOADER_RECLAIMABLE:
        return "bootloader reclaimable";
    case MEMMAP_REGION_KERNEL_AND_MODULES:
        return "kernel and modules";
    case MEMMAP_REGION_FRAMEBUFFER:
        return "framebuffer";
    default:
        return "unknown";
    }
}

static u32 memmap_rank(enum memmap_region_type type)
{
    switch (type) {
    case MEMMAP_REGION_USABLE:
        return 0;
    case MEMMAP_REGION_BOOTLOADER_RECLAIMABLE:
        return 1;
    case MEMMAP_REGION_ACPI_RECLAIMABLE:
        return 2;
    case MEMMAP_REGION_FRAMEBUFFER:
        return 3;
    case MEMMAP_REGION_KERNEL_AND_MODULES:
        return 4;
    case MEMMAP_REGION_ACPI_NVS:
        return 5;
    case MEMMAP_REGION_BAD:
        return 7;
    case MEMMAP_REGION_RESERVED:
    default:
        return 6;
    }
}

static phys_addr_t memmap_clamped_end(struct memmap_region const * region)
{
    phys_addr_t const room = ~(phys_addr_t) 0 - region->base;
    return region->length > room ? ~(phys_addr_t) 0 : region->base + region->length;
}

static u32 memmap_sort_unique(phys_addr_t * points, u32 count)
{
    // Insertion sort: at most MEMMAP_MAX_POINTS points, sorted once per call.
    for (u32 i = 1; i < count; ++i) {
        phys_addr_t const point = points[i];
        u32 j = i;
        while (j > 0 && points[j - 1] > point) {
            points[j] = points[j - 1];
            --j;
        }
        points[j] = point;
    }
    u32 unique = 0;
    for (u32 i = 0; i < count; ++i) {
        if (unique == 0 || points[unique - 1] != points[i]) {
            points[unique++] = points[i];
        }
    }
    return unique;
}

static struct memmap_region const * memmap_winner(struct memmap const * map, phys_addr_t start, phys_addr_t end)
{
    // [start, end) lies between two neighbouring boundary points, so a region
    // either covers it completely or not at all.
    struct memmap_region const * winner = NULL;
    for (u32 i = 0; i < map->count; ++i) {
        struct memmap_region const * const region = &map->entries[i];
        bool const covers = region->length != 0 && region->base <= start && memmap_clamped_end(region) >= end;
        if (covers && (winner == NULL || memmap_rank(region->type) > memmap_rank(winner->type))) {
            winner = region;
        }
    }
    return winner;
}
