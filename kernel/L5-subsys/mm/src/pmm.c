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

/// @file pmm.c
/// @brief Physical Memory Manager implementation
///
/// Bitmap-based PMM covering up to 4 GiB of physical address space.
/// The bitmap lives in .bss (128 KiB).
/// Each bit represents one 4 KiB frame.
/// 1 = free, 0 = used.
/// The bitmap is initialised with all frames used,
/// then usable regions from the boot memory map are marked free.
/// Bootloader-reclaimable regions stay used (see mm_pmm_init()).
///
/// Design choices following Linux/FreeBSD conventions:
/// - Static allocation (no dynamic allocation in core PMM)
/// - All frames in the first 1 MiB are permanently reserved (DMA, BIOS, VGA)
/// - The kernel image frames are permanently reserved
/// - mm_pmm_alloc_page() returns 0 on OOM (reserved physical address)

#include <mm/pmm.h>

#include <janus/attributes.h>
#include <janus/errno.h>
#include <kio/die.h>
#include <mem/mem.h>

/// Page size in bytes (4 KiB)
#define PAGE_SIZE           4096ULL

/// Number of bits in a byte
#define BITS_PER_BYTE       8ULL

/// Total physical address space covered by the bitmap: 4 GiB
#define PMM_COVERAGE        (4ULL * 1024ULL * 1024ULL * 1024ULL)

/// Number of page frames tracked (1,048,576)
#define PMM_BITMAP_BITS     (PMM_COVERAGE / PAGE_SIZE)

/// Size of the bitmap in bytes (131,072 = 128 KiB)
#define PMM_BITMAP_BYTES    (PMM_BITMAP_BITS / BITS_PER_BYTE)

/// End of the low 1 MiB reserved region (kept for BIOS, ISA DMA, VGA)
#define PMM_LOW_MEMORY_END  (1024ULL * 1024ULL)

/// Frame index of the first allocatable frame (frame 256 = 1 MiB)
#define PMM_MIN_ALLOC_FRAME (PMM_LOW_MEMORY_END / PAGE_SIZE)

/// Mark all page-aligned frames within [base, base+length) as free.
/// Frames below PMM_LOW_MEMORY_END or beyond PMM_COVERAGE are skipped.
static void pmm_mark_range_free(phys_addr_t base, u64 length);

/// Mark all page-aligned frames within [base, base+length) as used.
/// Used to punch holes in usable regions for reserved areas.
static void pmm_mark_range_used(phys_addr_t base, u64 length);

/// Convert a physical address to a frame index
static u64 phys_to_frame(phys_addr_t addr);

/// Convert a frame index to a physical address
static phys_addr_t frame_to_phys(u64 frame);

/// Test whether a frame is free (bit == 1)
static bool pmm_is_free(u8 const * bitmap, u64 frame);

/// Mark a frame free (set bit to 1)
static void pmm_mark_free(u8 * bitmap, u64 frame);

/// Mark a frame used (clear bit to 0)
static void pmm_mark_used(u8 * bitmap, u64 frame);

/// Private PMM state allocated in .bss and zero-initialized.
typedef struct {
    u8 bitmap[PMM_BITMAP_BYTES]; ///< Allocation bitmap (1 = free, 0 = used)
    u64 total_pages;             ///< Total usable page frames
    u64 free_pages;              ///< Currently free page frames
    u64 first_free_hint;         ///< Lowest frame that might be free (lowered again by mm_pmm_free_page())
    bool initialized;            ///< Set true after successful mm_pmm_init()
} pmm_state_t;

static pmm_state_t g_pmm;

__cold error_t mm_pmm_init(boot_memmap_t const * memmap, phys_addr_t kernel_phys_base, phys_addr_t kernel_phys_end)
{
    if (UNLIKELY(memmap == NULL)) {
        return JANUS_EINVAL;
    }

    // Clear the allocation bitmap to avoid any problems upon re-initialization (for any future test cases)
    memset(g_pmm.bitmap, 0, sizeof(g_pmm.bitmap));

    g_pmm.free_pages = 0;
    g_pmm.total_pages = 0;
    g_pmm.first_free_hint = PMM_MIN_ALLOC_FRAME;

    // Only usable regions are free. Bootloader-reclaimable memory stays used: it
    // holds the stack the kernel is running on, the active page tables and the
    // bootloader's responses (Limine). It may be handed out only once the kernel
    // has its own stack and page tables and has copied what it needs.
    for (u32 i = 0; i < memmap->count; i++) {
        mem_region_t const * region = &memmap->entries[i];
        if (region->type == MEM_REGION_USABLE) {
            pmm_mark_range_free(region->base, region->length);
        }
    }
    if (UNLIKELY(g_pmm.total_pages == 0)) {
        return JANUS_ENOMEM;
    }

    // Mark the kernel image region as used (reserved)
    if (kernel_phys_end > kernel_phys_base) {
        u64 const kernel_length = kernel_phys_end - kernel_phys_base;
        pmm_mark_range_used(kernel_phys_base, kernel_length);
    }

    g_pmm.initialized = true;
    return JANUS_OK;
}

phys_addr_t mm_pmm_alloc_page(void)
{
    if (UNLIKELY(!g_pmm.initialized)) {
        kpanic("mm_pmm_alloc_page: PMM not initialized");
    }

    // Scan from hint, looking for a non-zero bitmap byte (any free frame)
    u64 const start_byte = g_pmm.first_free_hint >> 3;

    for (u64 byte = start_byte; byte < PMM_BITMAP_BYTES; byte++) {
        if (g_pmm.bitmap[byte] == 0) {
            continue;
        }
        // Found a byte with at least one free frame
        u8 const bits = g_pmm.bitmap[byte];
        u8 const bit = (u8) __builtin_ctz((unsigned) bits);
        u64 const frame = (byte << 3) | bit;

        if (frame < PMM_MIN_ALLOC_FRAME) {
            continue;
        }

        pmm_mark_used(g_pmm.bitmap, frame);
        g_pmm.free_pages--;
        g_pmm.first_free_hint = frame + 1;
        return frame_to_phys(frame);
    }

    // Out of physical memory — return 0 (reserved address, never a valid frame)
    return 0;
}

void mm_pmm_free_page(phys_addr_t phys)
{
    if (UNLIKELY(!g_pmm.initialized)) {
        kpanic("mm_pmm_free_page: PMM not initialized");
    }
    if (UNLIKELY(phys & (PAGE_SIZE - 1))) {
        kpanic("mm_pmm_free_page: unaligned address 0x%lx", phys);
    }

    u64 const frame = phys_to_frame(phys);

    if (UNLIKELY(frame >= PMM_BITMAP_BITS)) {
        kpanic("mm_pmm_free_page: address 0x%lx out of tracked range", phys);
    }
    if (UNLIKELY(frame < PMM_MIN_ALLOC_FRAME)) {
        kpanic("mm_pmm_free_page: attempt to free reserved low-memory frame at 0x%lx", phys);
    }
    if (UNLIKELY(pmm_is_free(g_pmm.bitmap, frame))) {
        kpanic("mm_pmm_free_page: double-free detected at 0x%lx", phys);
    }

    pmm_mark_free(g_pmm.bitmap, frame);
    g_pmm.free_pages++;

    if (frame < g_pmm.first_free_hint) {
        g_pmm.first_free_hint = frame;
    }
}

void mm_pmm_get_stats(mm_pmm_stats_t * stats)
{
    if (UNLIKELY(!g_pmm.initialized)) {
        kpanic("mm_pmm_get_stats: PMM not initialized");
    }
    if (UNLIKELY(stats == NULL)) {
        kpanic("mm_pmm_get_stats: NULL stats pointer");
    }

    stats->total_pages = g_pmm.total_pages;
    stats->free_pages = g_pmm.free_pages;
    stats->used_pages = g_pmm.total_pages - g_pmm.free_pages;
}

static void pmm_mark_range_free(phys_addr_t base, u64 length)
{
    // Round base up to page boundary
    phys_addr_t const aligned_base = (base + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    if (aligned_base >= base + length) {
        return; // region smaller than one aligned page
    }
    u64 const adjusted_length = length - (aligned_base - base);

    // Round length down so we only mark fully-covered frames
    u64 const frame_start = phys_to_frame(aligned_base);
    u64 const frame_end = phys_to_frame(aligned_base + adjusted_length); // exclusive

    for (u64 frame = frame_start; frame < frame_end && frame < PMM_BITMAP_BITS; frame++) {
        // Never free low-memory frames (< 1 MiB)
        if (frame < PMM_MIN_ALLOC_FRAME) {
            continue;
        }
        if (!pmm_is_free(g_pmm.bitmap, frame)) {
            pmm_mark_free(g_pmm.bitmap, frame);
            g_pmm.free_pages++;
            g_pmm.total_pages++;
            if (frame < g_pmm.first_free_hint) {
                g_pmm.first_free_hint = frame;
            }
        }
    }
}

static void pmm_mark_range_used(phys_addr_t base, u64 length)
{
    u64 const frame_start = phys_to_frame(base);
    u64 const frame_end = (base + length + PAGE_SIZE - 1) / PAGE_SIZE; // round up

    for (u64 frame = frame_start; frame < frame_end && frame < PMM_BITMAP_BITS; frame++) {
        if (pmm_is_free(g_pmm.bitmap, frame)) {
            pmm_mark_used(g_pmm.bitmap, frame);
            g_pmm.free_pages--;
        }
    }
}

static __always_inline u64 phys_to_frame(phys_addr_t addr)
{
    return addr / PAGE_SIZE;
}

static __always_inline phys_addr_t frame_to_phys(u64 frame)
{
    return (phys_addr_t) (frame * PAGE_SIZE);
}

static __always_inline bool pmm_is_free(u8 const * bitmap, u64 frame)
{
    return (bitmap[frame >> 3] & (1U << (frame & 7U))) != 0;
}

static __always_inline void pmm_mark_free(u8 * bitmap, u64 frame)
{
    bitmap[frame >> 3] |= (u8) (1U << (frame & 7U));
}

static __always_inline void pmm_mark_used(u8 * bitmap, u64 frame)
{
    bitmap[frame >> 3] &= (u8) ~(1U << (frame & 7U));
}
