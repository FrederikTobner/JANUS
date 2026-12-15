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

#include <ktest/ktest.h>
#include <mm/pmm.h>

#define PMM_TEST_PAGE_SIZE  0x1000ULL
#define PMM_TEST_LOW_MEMORY 0x100000ULL    // the first 1 MiB is never handed out
#define PMM_TEST_TRACKED    0x100000000ULL // the bitmap covers 4 GiB
#define PMM_TEST_BATCH      16

KTEST(mm, page_alloc_is_page_aligned)
{
    phys_addr_t const page = mm_pmm_alloc_page();
    KTEST_ASSERT_NE(page, 0);
    KTEST_EXPECT_EQ(page & (PMM_TEST_PAGE_SIZE - 1), 0);
    KTEST_EXPECT_TRUE(page >= PMM_TEST_LOW_MEMORY);
    KTEST_EXPECT_TRUE(page < PMM_TEST_TRACKED);
    mm_pmm_free_page(page);
}

KTEST(mm, alloc_and_free_update_stats)
{
    mm_pmm_stats_t before;
    mm_pmm_get_stats(&before);
    KTEST_EXPECT_EQ(before.free_pages + before.used_pages, before.total_pages);

    phys_addr_t const page = mm_pmm_alloc_page();
    KTEST_ASSERT_NE(page, 0);

    mm_pmm_stats_t during;
    mm_pmm_get_stats(&during);
    mm_pmm_free_page(page);

    KTEST_EXPECT_EQ(during.total_pages, before.total_pages);
    KTEST_EXPECT_EQ(during.free_pages, before.free_pages - 1);
    KTEST_EXPECT_EQ(during.used_pages, before.used_pages + 1);

    mm_pmm_stats_t after;
    mm_pmm_get_stats(&after);
    KTEST_EXPECT_MEM_EQ(&after, &before, sizeof(before));
}

// The PMM is first-fit and freeing a page lowers its search start, so a page
// freed right after its allocation is the next one handed out.
KTEST(mm, freed_page_is_handed_out_again)
{
    phys_addr_t const first = mm_pmm_alloc_page();
    KTEST_ASSERT_NE(first, 0);
    mm_pmm_free_page(first);

    phys_addr_t const second = mm_pmm_alloc_page();
    KTEST_ASSERT_NE(second, 0);
    mm_pmm_free_page(second);

    KTEST_EXPECT_EQ(second, first);
}

KTEST(mm, batch_of_pages_is_distinct)
{
    phys_addr_t pages[PMM_TEST_BATCH]; // every entry is set below; an = {0} would call memset

    mm_pmm_stats_t before;
    mm_pmm_get_stats(&before);

    for (int i = 0; i < PMM_TEST_BATCH; ++i) {
        pages[i] = mm_pmm_alloc_page();
        KTEST_EXPECT_NE(pages[i], 0);
        KTEST_EXPECT_EQ(pages[i] & (PMM_TEST_PAGE_SIZE - 1), 0);
    }
    for (int i = 0; i < PMM_TEST_BATCH; ++i) {
        for (int j = i + 1; j < PMM_TEST_BATCH; ++j) {
            KTEST_EXPECT_NE(pages[i], pages[j]);
        }
    }

    mm_pmm_stats_t during;
    mm_pmm_get_stats(&during);
    KTEST_EXPECT_EQ(during.free_pages, before.free_pages - PMM_TEST_BATCH);

    for (int i = 0; i < PMM_TEST_BATCH; ++i) {
        if (pages[i] != 0) {
            mm_pmm_free_page(pages[i]);
        }
    }

    mm_pmm_stats_t after;
    mm_pmm_get_stats(&after);
    KTEST_EXPECT_EQ(after.free_pages, before.free_pages);
}
