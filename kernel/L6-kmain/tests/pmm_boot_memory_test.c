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

/// @file pmm_boot_memory_test.c
/// @brief ktest cases for the wiring of the boot memory map into the PMM.
///
/// These live in kmain because only kmain sees both sides: the memory map the
/// boot protocol reported (kmain_boot_context()) and the PMM it was handed to.

#include <boot/context.h>
#include <janus/types.h>
#include <kmain/boot_info.h>
#include <ktest/ktest.h>
#include <mm/pmm.h>

#define PMM_BOOT_TEST_PAGE_SIZE    0x1000ULL

/// Rejected pages are kept here, untouched, so they can be returned at the end.
/// When it is full the case stops allocating: the failure is clear by then.
#define PMM_BOOT_TEST_MAX_REJECTED 64

static phys_addr_t g_rejected[PMM_BOOT_TEST_MAX_REJECTED];

/// Whether the page at @p page may be handed out: it lies entirely inside a
/// usable region, overlaps no other region, and is not part of the kernel image.
static bool page_is_free_memory(boot_context_t const * boot, phys_addr_t page);

// Allocates until the PMM runs out. A page is checked before it is written: if
// the PMM hands out memory that is still in use, writing to it could destroy the
// running stack or page tables.
KTEST(pmm_boot, every_page_handed_out_is_free_memory)
{
    boot_context_t const * const boot = kmain_boot_context();
    u64 const hhdm = boot->hhdm_offset;

    mm_pmm_stats_t before;
    mm_pmm_get_stats(&before);

    phys_addr_t chain = 0; // accepted pages, linked through their first word
    u64 allocated = 0;
    u32 rejected = 0;
    for (;;) {
        phys_addr_t const page = mm_pmm_alloc_page();
        if (page == 0) {
            break;
        }
        ++allocated;
        if (!page_is_free_memory(boot, page)) {
            g_rejected[rejected++] = page;
            if (rejected == PMM_BOOT_TEST_MAX_REJECTED) {
                break;
            }
            continue;
        }
        *(phys_addr_t *) (uintptr_t) (page + hhdm) = chain;
        chain = page;
    }

    while (chain != 0) {
        phys_addr_t const next = *(phys_addr_t const *) (uintptr_t) (chain + hhdm);
        mm_pmm_free_page(chain);
        chain = next;
    }
    for (u32 i = 0; i < rejected; ++i) {
        mm_pmm_free_page(g_rejected[i]);
    }

    mm_pmm_stats_t after;
    mm_pmm_get_stats(&after);
    KTEST_EXPECT_EQ(after.free_pages, before.free_pages);

    // Reported only now: KTEST_FAIL returns, and every page must be freed first.
    if (rejected > 0) {
        KTEST_FAIL("%u of %llu pages handed out are not free memory per the boot memory map%s; first at 0x%llx",
                   rejected,
                   (unsigned long long) allocated,
                   rejected == PMM_BOOT_TEST_MAX_REJECTED ? " (stopped counting)" : "",
                   (unsigned long long) g_rejected[0]);
    }
    KTEST_EXPECT_EQ(allocated, before.free_pages); // ran out exactly when the stats said
}

static bool page_is_free_memory(boot_context_t const * boot, phys_addr_t page)
{
    phys_addr_t const end = page + PMM_BOOT_TEST_PAGE_SIZE;
    if (page < boot->kernel_phys_end && end > boot->kernel_phys_base) {
        return false;
    }

    bool inside_usable = false;
    for (u32 i = 0; i < boot->memmap.count; ++i) {
        mem_region_t const * region = &boot->memmap.entries[i];
        phys_addr_t const region_end = region->base + region->length;
        if (region->type == MEM_REGION_USABLE) {
            inside_usable = inside_usable || (page >= region->base && end <= region_end);
        } else if (page < region_end && end > region->base) {
            return false; // any other region (e.g. the bootloader's stack and page tables)
        }
    }
    return inside_usable;
}
