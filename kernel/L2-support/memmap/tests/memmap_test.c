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

/// @file memmap_test.c
/// @brief ktest cases for building, sanitizing and querying the memory map.

#include <janus/errno.h>
#include <janus/types.h>
#include <ktest/ktest.h>
#include <memmap/memmap.h>

/// Static: a struct memmap holds MEMMAP_MAX_ENTRIES regions, too big for the kernel stack.
static struct memmap g_map;

/// Fail unless region @p index of g_map is [@p base, @p base + @p length) of @p type.
static void
expect_region(struct ktest_ctx * ktest_ctx, u32 index, phys_addr_t base, u64 length, enum memmap_region_type type);

KTEST(memmap, init_empties_the_map)
{
    g_map.count = 7;
    g_map.dropped = 3;
    memmap_init(&g_map);
    KTEST_EXPECT_EQ(g_map.count, 0U);
    KTEST_EXPECT_EQ(g_map.dropped, 0U);
}

KTEST(memmap, add_appends_in_order_and_ignores_empty_regions)
{
    memmap_init(&g_map);
    KTEST_EXPECT_EQ(memmap_add(&g_map, 0x200000, 0x1000, MEMMAP_REGION_USABLE), JANUS_OK);
    KTEST_EXPECT_EQ(memmap_add(&g_map, 0x300000, 0, MEMMAP_REGION_RESERVED), JANUS_OK);
    KTEST_EXPECT_EQ(memmap_add(&g_map, 0x100000, 0x2000, MEMMAP_REGION_RESERVED), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 2U);
    expect_region(ktest_ctx, 0, 0x200000, 0x1000, MEMMAP_REGION_USABLE);
    expect_region(ktest_ctx, 1, 0x100000, 0x2000, MEMMAP_REGION_RESERVED);
}

KTEST(memmap, add_rejects_a_region_that_wraps)
{
    // The end address must fit in 64 bits: the highest accepted region ends at ~0.
    memmap_init(&g_map);
    KTEST_EXPECT_EQ(memmap_add(&g_map, ~(phys_addr_t) 0 - 0xFFF, 0x1000, MEMMAP_REGION_USABLE), JANUS_EINVAL);
    KTEST_EXPECT_EQ(memmap_add(&g_map, ~(phys_addr_t) 0 - 0xFFF, 0xFFF, MEMMAP_REGION_USABLE), JANUS_OK);
    KTEST_EXPECT_EQ(g_map.count, 1U);
}

KTEST(memmap, add_counts_regions_that_do_not_fit)
{
    memmap_init(&g_map);
    for (u32 i = 0; i < MEMMAP_MAX_ENTRIES; ++i) {
        KTEST_ASSERT_EQ(memmap_add(&g_map, (phys_addr_t) i * 0x2000, 0x1000, MEMMAP_REGION_USABLE), JANUS_OK);
    }
    KTEST_EXPECT_EQ(memmap_add(&g_map, 0x10000000, 0x1000, MEMMAP_REGION_USABLE), JANUS_ENOSPC);
    KTEST_EXPECT_EQ(memmap_add(&g_map, 0x20000000, 0x1000, MEMMAP_REGION_USABLE), JANUS_ENOSPC);
    KTEST_EXPECT_EQ(g_map.count, (u32) MEMMAP_MAX_ENTRIES);
    KTEST_EXPECT_EQ(g_map.dropped, 2U);
}

KTEST(memmap, sanitize_sorts_by_base)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x300000, 0x1000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x100000, 0x1000, MEMMAP_REGION_RESERVED);
    (void) memmap_add(&g_map, 0x200000, 0x1000, MEMMAP_REGION_ACPI_NVS);
    KTEST_ASSERT_EQ(memmap_sanitize(&g_map), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 3U);
    expect_region(ktest_ctx, 0, 0x100000, 0x1000, MEMMAP_REGION_RESERVED);
    expect_region(ktest_ctx, 1, 0x200000, 0x1000, MEMMAP_REGION_ACPI_NVS);
    expect_region(ktest_ctx, 2, 0x300000, 0x1000, MEMMAP_REGION_USABLE);
}

KTEST(memmap, sanitize_merges_adjacent_regions_of_the_same_type_only)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x100000, 0x1000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x101000, 0x1000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x102000, 0x1000, MEMMAP_REGION_RESERVED);
    (void) memmap_add(&g_map, 0x104000, 0x1000, MEMMAP_REGION_RESERVED); // a gap before it: not merged
    KTEST_ASSERT_EQ(memmap_sanitize(&g_map), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 3U);
    expect_region(ktest_ctx, 0, 0x100000, 0x2000, MEMMAP_REGION_USABLE);
    expect_region(ktest_ctx, 1, 0x102000, 0x1000, MEMMAP_REGION_RESERVED);
    expect_region(ktest_ctx, 2, 0x104000, 0x1000, MEMMAP_REGION_RESERVED);
}

KTEST(memmap, sanitize_splits_a_usable_region_around_a_reserved_one)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x100000, 0x10000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x104000, 0x2000, MEMMAP_REGION_RESERVED);
    KTEST_ASSERT_EQ(memmap_sanitize(&g_map), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 3U);
    expect_region(ktest_ctx, 0, 0x100000, 0x4000, MEMMAP_REGION_USABLE);
    expect_region(ktest_ctx, 1, 0x104000, 0x2000, MEMMAP_REGION_RESERVED);
    expect_region(ktest_ctx, 2, 0x106000, 0xA000, MEMMAP_REGION_USABLE);
}

KTEST(memmap, sanitize_lets_the_more_restrictive_type_win_in_either_order)
{
    // The same partial overlap, entered in both orders.
    for (u32 order = 0; order < 2; ++order) {
        memmap_init(&g_map);
        if (order == 0) {
            (void) memmap_add(&g_map, 0x100000, 0x3000, MEMMAP_REGION_BAD);
            (void) memmap_add(&g_map, 0x102000, 0x3000, MEMMAP_REGION_USABLE);
        } else {
            (void) memmap_add(&g_map, 0x102000, 0x3000, MEMMAP_REGION_USABLE);
            (void) memmap_add(&g_map, 0x100000, 0x3000, MEMMAP_REGION_BAD);
        }
        KTEST_ASSERT_EQ(memmap_sanitize(&g_map), JANUS_OK);
        KTEST_ASSERT_EQ(g_map.count, 2U);
        expect_region(ktest_ctx, 0, 0x100000, 0x3000, MEMMAP_REGION_BAD);
        expect_region(ktest_ctx, 1, 0x103000, 0x2000, MEMMAP_REGION_USABLE);
    }
}

KTEST(memmap, sanitize_collapses_duplicates_and_drops_empty_regions)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x100000, 0x1000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x100000, 0x1000, MEMMAP_REGION_USABLE);
    g_map.entries[g_map.count].base = 0x500000; // written directly, as a bootloader parser could
    g_map.entries[g_map.count].length = 0;
    g_map.entries[g_map.count].type = MEMMAP_REGION_RESERVED;
    ++g_map.count;
    KTEST_ASSERT_EQ(memmap_sanitize(&g_map), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 1U);
    expect_region(ktest_ctx, 0, 0x100000, 0x1000, MEMMAP_REGION_USABLE);
}

KTEST(memmap, sanitize_of_an_empty_map_keeps_it_empty)
{
    memmap_init(&g_map);
    KTEST_EXPECT_EQ(memmap_sanitize(&g_map), JANUS_OK);
    KTEST_EXPECT_EQ(g_map.count, 0U);
}

KTEST(memmap, sanitize_counts_regions_that_no_longer_fit)
{
    // A full map of usable regions, each split in two by a reserved region, needs
    // more entries than there are; the excess at the top is dropped.
    memmap_init(&g_map);
    for (u32 i = 0; i < MEMMAP_MAX_ENTRIES / 2; ++i) {
        phys_addr_t const base = (phys_addr_t) i * 0x10000;
        (void) memmap_add(&g_map, base, 0x3000, MEMMAP_REGION_USABLE);
        (void) memmap_add(&g_map, base + 0x1000, 0x1000, MEMMAP_REGION_RESERVED);
    }
    KTEST_EXPECT_EQ(memmap_sanitize(&g_map), JANUS_ENOSPC);
    KTEST_EXPECT_EQ(g_map.count, (u32) MEMMAP_MAX_ENTRIES);
    KTEST_EXPECT_EQ(g_map.dropped, (u32) MEMMAP_MAX_ENTRIES / 2);
    expect_region(ktest_ctx, 0, 0x0, 0x1000, MEMMAP_REGION_USABLE); // the lowest regions are kept
}

KTEST(memmap, reserve_carves_the_kernel_out_of_usable_memory)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x100000, 0x400000, MEMMAP_REGION_USABLE);
    KTEST_ASSERT_EQ(memmap_reserve(&g_map, 0x200000, 0x80000, MEMMAP_REGION_KERNEL_AND_MODULES), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 3U);
    expect_region(ktest_ctx, 0, 0x100000, 0x100000, MEMMAP_REGION_USABLE);
    expect_region(ktest_ctx, 1, 0x200000, 0x80000, MEMMAP_REGION_KERNEL_AND_MODULES);
    expect_region(ktest_ctx, 2, 0x280000, 0x280000, MEMMAP_REGION_USABLE);
}

KTEST(memmap, reserve_cannot_make_memory_more_usable)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x100000, 0x1000, MEMMAP_REGION_RESERVED);
    KTEST_ASSERT_EQ(memmap_reserve(&g_map, 0x100000, 0x1000, MEMMAP_REGION_USABLE), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 1U);
    expect_region(ktest_ctx, 0, 0x100000, 0x1000, MEMMAP_REGION_RESERVED);
}

KTEST(memmap, reserve_into_a_full_map_makes_room_by_merging_first)
{
    memmap_init(&g_map);
    for (u32 i = 0; i < MEMMAP_MAX_ENTRIES; ++i) { // adjacent regions of one type: merge into one
        (void) memmap_add(&g_map, (phys_addr_t) i * 0x1000, 0x1000, MEMMAP_REGION_USABLE);
    }
    KTEST_ASSERT_EQ(memmap_reserve(&g_map, 0x0, 0x1000, MEMMAP_REGION_KERNEL_AND_MODULES), JANUS_OK);
    KTEST_ASSERT_EQ(g_map.count, 2U);
    expect_region(ktest_ctx, 0, 0x0, 0x1000, MEMMAP_REGION_KERNEL_AND_MODULES);
    expect_region(ktest_ctx, 1, 0x1000, (u64) (MEMMAP_MAX_ENTRIES - 1) * 0x1000, MEMMAP_REGION_USABLE);
    KTEST_EXPECT_EQ(g_map.dropped, 0U);
}

KTEST(memmap, find_returns_the_containing_region_or_null)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x100000, 0x1000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x200000, 0x1000, MEMMAP_REGION_RESERVED);
    // Compared as void pointers: the check macros take the size of their operands.
    void const * const first = &g_map.entries[0];
    void const * const second = &g_map.entries[1];
    KTEST_EXPECT_EQ((void const *) memmap_find(&g_map, 0x100000), first);
    KTEST_EXPECT_EQ((void const *) memmap_find(&g_map, 0x100FFF), first);
    KTEST_EXPECT_EQ((void const *) memmap_find(&g_map, 0x200800), second);
    KTEST_EXPECT_NULL((void const *) memmap_find(&g_map, 0x101000)); // one past the end
    KTEST_EXPECT_NULL((void const *) memmap_find(&g_map, 0x0));
}

KTEST(memmap, bytes_of_sums_the_regions_of_one_type)
{
    memmap_init(&g_map);
    (void) memmap_add(&g_map, 0x100000, 0x1000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x200000, 0x3000, MEMMAP_REGION_USABLE);
    (void) memmap_add(&g_map, 0x300000, 0x5000, MEMMAP_REGION_RESERVED);
    KTEST_EXPECT_EQ(memmap_bytes_of(&g_map, MEMMAP_REGION_USABLE), 0x4000);
    KTEST_EXPECT_EQ(memmap_bytes_of(&g_map, MEMMAP_REGION_RESERVED), 0x5000);
    KTEST_EXPECT_EQ(memmap_bytes_of(&g_map, MEMMAP_REGION_BAD), 0);
}

KTEST(memmap, region_type_names)
{
    // MEM_EQ over the length including the terminator compares the whole string.
    KTEST_EXPECT_MEM_EQ(memmap_region_type_name(MEMMAP_REGION_USABLE), "usable", sizeof("usable"));
    KTEST_EXPECT_MEM_EQ(memmap_region_type_name(MEMMAP_REGION_FRAMEBUFFER), "framebuffer", sizeof("framebuffer"));
    // A value outside the enum on purpose: that is the case under test.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    KTEST_EXPECT_MEM_EQ(memmap_region_type_name((enum memmap_region_type) 99), "unknown", sizeof("unknown"));
}

static void
expect_region(struct ktest_ctx * ktest_ctx, u32 index, phys_addr_t base, u64 length, enum memmap_region_type type)
{
    struct memmap_region const * const region = &g_map.entries[index];
    KTEST_EXPECT_EQ(region->base, base);
    KTEST_EXPECT_EQ(region->length, length);
    KTEST_EXPECT_EQ(region->type, type);
}
