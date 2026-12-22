/*****************************************************************************
 * Copyright (C) 2026 by Frederik Tobner                                     *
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

/// @file kmalloc_test.c
/// @brief ktest cases for the slab-based kernel heap allocator.
///
/// The heap is initialized before ktest runs. Every case frees what it
/// allocates, so the stats-based cases can compare against a baseline.

#include <janus/types.h>
#include <kmalloc/slab_allocator.h>
#include <ktest/ktest.h>

/// @brief Batch size of the stats bookkeeping case.
#define KMALLOC_TEST_BATCH_SIZE          8

/// @brief Allocation count of the slab growth case.
///
/// KMALLOC_PAGE_USABLE (4048) / 16 bytes = 253 objects per slab; allocating
/// more than that forces the allocator to grow a second backing page.
#define KMALLOC_TEST_SLAB_OVERFLOW_COUNT 300

KTEST(kmalloc, alloc_write_and_read_back)
{
    u8 * const bytes = kmalloc(64);
    KTEST_ASSERT_NOT_NULL(bytes);

    for (u64 i = 0; i < 64; ++i) {
        bytes[i] = (u8) i;
    }
    for (u64 i = 0; i < 64; ++i) {
        KTEST_EXPECT_EQ(bytes[i], (u8) i);
    }

    kfree(bytes);
}

KTEST(kmalloc, every_size_class_is_16_byte_aligned)
{
    static u64 const sizes[] = {16, 32, 64, 128, 256, 512, 1024, 2048, 4048};
    u64 const count = sizeof(sizes) / sizeof(sizes[0]);
    void * ptrs[sizeof(sizes) / sizeof(sizes[0])]; // every entry is set below

    for (u64 i = 0; i < count; ++i) {
        ptrs[i] = kmalloc(sizes[i]);
        KTEST_EXPECT_NOT_NULL(ptrs[i]);
        KTEST_EXPECT_EQ((uintptr_t) ptrs[i] & 0xFU, 0U);
    }

    for (u64 i = 0; i < count; ++i) {
        kfree(ptrs[i]);
    }
}

KTEST(kmalloc, zero_size_is_rejected)
{
    KTEST_EXPECT_NULL(kmalloc(0));
    KTEST_EXPECT_NULL(kcalloc(0));
}

KTEST(kmalloc, oversized_request_is_rejected)
{
    KTEST_EXPECT_NULL(kmalloc(~0ULL));
}

KTEST(kmalloc, kcalloc_zero_fills)
{
    static u8 const zeros[128] = {0};

    u8 * const bytes = kcalloc(128);
    KTEST_ASSERT_NOT_NULL(bytes);
    KTEST_EXPECT_MEM_EQ(bytes, zeros, sizeof(zeros));

    kfree(bytes);
}

KTEST(kmalloc, krealloc_within_size_class_keeps_pointer)
{
    u8 * const ptr = kmalloc(10); // rounds up to the 16-byte class
    KTEST_ASSERT_NOT_NULL(ptr);
    *ptr = 0xAB;

    u8 * const grown = krealloc(ptr, 16); // still the 16-byte class: no move expected
    KTEST_ASSERT_NOT_NULL(grown);
    KTEST_EXPECT_EQ(grown, ptr);
    KTEST_EXPECT_EQ(*grown, 0xAB);

    kfree(grown);
}

KTEST(kmalloc, krealloc_across_size_classes_moves_data)
{
    u8 * const ptr = kmalloc(10); // 16-byte class
    KTEST_ASSERT_NOT_NULL(ptr);
    *ptr = 0xCD;

    u8 * const grown = krealloc(ptr, 100); // must move to the 128-byte class
    KTEST_ASSERT_NOT_NULL(grown);
    KTEST_EXPECT_EQ(*grown, 0xCD);

    kfree(grown);
}

KTEST(kmalloc, krealloc_null_allocates_and_zero_size_frees)
{
    struct kmalloc_stats before;
    kmalloc_get_stats(&before);

    void * const ptr = krealloc(NULL, 64);
    KTEST_ASSERT_NOT_NULL(ptr);
    KTEST_EXPECT_NULL(krealloc(ptr, 0));

    struct kmalloc_stats after;
    kmalloc_get_stats(&after);
    KTEST_EXPECT_EQ(after.bytes_in_use, before.bytes_in_use);
}

KTEST(kmalloc, kfree_null_changes_nothing)
{
    struct kmalloc_stats before;
    kmalloc_get_stats(&before);

    kfree(NULL);

    struct kmalloc_stats after;
    kmalloc_get_stats(&after);
    KTEST_EXPECT_MEM_EQ(&after, &before, sizeof(before));
}

KTEST(kmalloc, stats_count_a_batch_of_allocations)
{
    void * ptrs[KMALLOC_TEST_BATCH_SIZE]; // every entry is set below

    struct kmalloc_stats before;
    kmalloc_get_stats(&before);

    for (u64 i = 0; i < KMALLOC_TEST_BATCH_SIZE; ++i) {
        ptrs[i] = kmalloc(32);
        KTEST_EXPECT_NOT_NULL(ptrs[i]);
    }

    struct kmalloc_stats mid;
    kmalloc_get_stats(&mid);
    KTEST_EXPECT_EQ(mid.alloc_count - before.alloc_count, (u64) KMALLOC_TEST_BATCH_SIZE);

    for (u64 i = 0; i < KMALLOC_TEST_BATCH_SIZE; ++i) {
        kfree(ptrs[i]);
    }

    struct kmalloc_stats after;
    kmalloc_get_stats(&after);
    KTEST_EXPECT_EQ(after.free_count - mid.free_count, (u64) KMALLOC_TEST_BATCH_SIZE);
    KTEST_EXPECT_EQ(after.bytes_in_use, before.bytes_in_use);
}

KTEST(kmalloc, slab_grows_and_returns_its_pages)
{
    // Static: 300 pointers are too much for the kernel stack.
    static void * ptrs[KMALLOC_TEST_SLAB_OVERFLOW_COUNT];

    struct kmalloc_stats before;
    kmalloc_get_stats(&before);

    for (u64 i = 0; i < KMALLOC_TEST_SLAB_OVERFLOW_COUNT; ++i) {
        ptrs[i] = kmalloc(16);
        KTEST_EXPECT_NOT_NULL(ptrs[i]);
    }

    struct kmalloc_stats mid;
    kmalloc_get_stats(&mid);
    KTEST_EXPECT_TRUE(mid.pages_in_use > before.pages_in_use);

    for (u64 i = 0; i < KMALLOC_TEST_SLAB_OVERFLOW_COUNT; ++i) {
        kfree(ptrs[i]);
        ptrs[i] = NULL;
    }

    struct kmalloc_stats after;
    kmalloc_get_stats(&after);
    KTEST_EXPECT_EQ(after.pages_in_use, before.pages_in_use);
}
