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

/// @file multiboot2_boot.c
/// @brief Multiboot2 boot protocol initialization
///
/// Parses the Multiboot2 information structure and populates the boot
/// context. Called from kernel_main via the common boot_init() symbol.
///
/// Multiboot2 passes magic/info via CPU registers (EAX/EBX). These are
/// stashed by assembly (boot_multiboot2_stash_bootinfo) before kernel_main
/// runs. boot_init reads from the stashed values.

#include "multiboot2_protocol.h"

#include <boot/context.h>
#include <display/display.h>
#include <janus/errno.h>
#include <memmap/memmap.h>

/// Physical start and end of the kernel image, from the Multiboot2 linker script
/// (named kernel_start / kernel_end there; identity-mapped, so also virtual).
extern char kernel_start[];
extern char kernel_end[];

/// Protocol-private stash — written by assembly via boot_multiboot2_stash_bootinfo,
/// read by boot_init. Correctness relies on write-before-read ordering,
/// not on .bss being zeroed.
static u32 g_mb2_magic;
static void const * g_mb2_info;

/// Parse a Multiboot2 framebuffer tag and populate the display field
///
/// @param boot_context Boot context to populate
/// @param fb Multiboot2 framebuffer tag to parse
static __cold void parse_framebuffer_tag(struct boot_context * boot_context,
                                         struct multiboot_tag_framebuffer const * fb);

/// Translate a single Multiboot2 memory type to enum memmap_region_type.
///
///@param mb2_type Multiboot2 memory type (from struct multiboot_mmap_entry.type)
/// @return Canonical enum memmap_region_type
static enum memmap_region_type translate_mmap_type(u32 mb2_type);

/// Parse a Multiboot2 memory-map tag and populate boot_context->memmap
///
/// @param boot_context Boot context to populate
/// @param mmap_tag Multiboot2 memory-map tag to parse
static __cold void parse_mmap_tag(struct boot_context * boot_context, struct multiboot_tag_mmap const * mmap_tag);

/// @brief Stash Multiboot2 boot info from CPU registers
///
/// Called by assembly before kernel_main to save the magic number and
/// info pointer that Multiboot2 provides in EAX/EBX.
///
/// @param magic Value from EAX at boot (should be MULTIBOOT2_BOOTLOADER_MAGIC)
/// @param info  Pointer to the Multiboot2 information structure
void boot_multiboot2_stash_bootinfo(u32 magic, void const * info)
{
    g_mb2_magic = magic;
    g_mb2_info = info;
}

/// @brief Initialize the boot context from Multiboot2 info
///
/// Parses the magic number and info pointer stashed by assembly (see
/// boot_multiboot2_parse_info()), then turns the memory map into its sanitized
/// form: a BIOS e820 map may be unsorted and overlapping, and it marks neither
/// the kernel image nor the framebuffer, so both are reserved here.
///
/// @param boot_context Boot context to populate
/// @return JANUS_OK on success, or the error of boot_multiboot2_parse_info()
__cold error_t boot_init(struct boot_context * boot_context)
{
    error_t const err = boot_multiboot2_parse_info(boot_context, g_mb2_magic, g_mb2_info);
    if (err != JANUS_OK) {
        return err;
    }
    (void) memmap_sanitize(&boot_context->memmap);
    (void) memmap_reserve(&boot_context->memmap,
                          (phys_addr_t) (uintptr_t) kernel_start,
                          (u64) ((uintptr_t) kernel_end - (uintptr_t) kernel_start),
                          MEMMAP_REGION_KERNEL_AND_MODULES);
    if (boot_context->display.mode == DISPLAY_MODE_FRAMEBUFFER) {
        (void) memmap_reserve(&boot_context->memmap,
                              boot_context->display.framebuffer_phys,
                              display_framebuffer_size(&boot_context->display),
                              MEMMAP_REGION_FRAMEBUFFER);
    }
    return JANUS_OK;
}

__cold error_t boot_multiboot2_parse_info(struct boot_context * boot_context, u32 magic, void const * info)
{
    if (UNLIKELY(magic != MULTIBOOT2_BOOTLOADER_MAGIC)) {
        return JANUS_ENODEV; // Magic number mismatch - not booted by a Multiboot2-compliant bootloader
    }
    if (UNLIKELY(info == NULL)) {
        return JANUS_EINVAL; // Info pointer is NULL - invalid Multiboot2 information structure
    }

    boot_context->protocol = BOOT_PROTOCOL_MULTIBOOT2;
    boot_context->hhdm_offset = 0;
    boot_context->kernel_phys_base = 0;
    boot_context->kernel_virt_base = 0;
    boot_context->kernel_phys_end = (phys_addr_t) kernel_end;
    memmap_init(&boot_context->memmap);
    struct display_info const none_display = {.mode = DISPLAY_MODE_NONE};
    boot_context->display = none_display;

    struct multiboot_info * const mb2_info = (struct multiboot_info *) (phys_addr_t) info;
    if (UNLIKELY(mb2_info->total_size < sizeof(struct multiboot_info))) {
        return JANUS_EINVAL; // Truncated info block — cannot contain even a well-formed end tag
    }

    u8 const * const tags_end = (u8 const *) mb2_info + mb2_info->total_size;
    struct multiboot_tag * tag = multiboot_first_tag(mb2_info);
    while ((u8 const *) tag + sizeof(struct multiboot_tag) <= tags_end) {
        if (multiboot_is_end_tag(tag)) {
            break;
        }
        // A tag smaller than its own header would never advance the cursor so we reject it to avoid an infinite loop.
        if (UNLIKELY(tag->size < sizeof(struct multiboot_tag))) {
            return JANUS_EINVAL;
        }
        if (tag->type == MULTIBOOT2_TAG_FRAMEBUFFER) {
            parse_framebuffer_tag(boot_context, (struct multiboot_tag_framebuffer const *) tag);
        } else if (tag->type == MULTIBOOT2_TAG_MMAP) {
            parse_mmap_tag(boot_context, (struct multiboot_tag_mmap const *) tag);
        }
        tag = multiboot_next_tag(tag);
    }

    return JANUS_OK;
}

static __cold void parse_framebuffer_tag(struct boot_context * boot_context,
                                         struct multiboot_tag_framebuffer const * fb)
{
    if (fb->fb_type == MULTIBOOT2_FRAMEBUFFER_TYPE_RGB) {
        // Identity-mapped: the physical address is also the one to write through.
        struct display_info const fb_display = {
            .mode = DISPLAY_MODE_FRAMEBUFFER,
            .framebuffer = (u8 *) (uintptr_t) fb->addr,
            .framebuffer_phys = (phys_addr_t) fb->addr,
            .width = fb->width,
            .height = fb->height,
            .pitch = fb->pitch,
            .bpp = fb->bpp,
            .red_mask_shift = fb->red_field_position,
            .red_mask_size = fb->red_mask_size,
            .green_mask_shift = fb->green_field_position,
            .green_mask_size = fb->green_mask_size,
            .blue_mask_shift = fb->blue_field_position,
            .blue_mask_size = fb->blue_mask_size,
        };
        boot_context->display = fb_display;
    } else if (fb->fb_type == MULTIBOOT2_FRAMEBUFFER_TYPE_EGA_TEXT) {
        struct display_info const vga_display = {.mode = DISPLAY_MODE_VGA_TEXT};
        boot_context->display = vga_display;
    }
}

static enum memmap_region_type translate_mmap_type(u32 mb2_type)
{
    switch (mb2_type) {
    case MULTIBOOT2_MEMORY_AVAILABLE:
        return MEMMAP_REGION_USABLE;
    case MULTIBOOT2_MEMORY_ACPI_RECLAIMABLE:
        return MEMMAP_REGION_ACPI_RECLAIMABLE;
    case MULTIBOOT2_MEMORY_NVS:
        return MEMMAP_REGION_ACPI_NVS;
    case MULTIBOOT2_MEMORY_BADRAM:
        return MEMMAP_REGION_BAD;
    case MULTIBOOT2_MEMORY_RESERVED:
    default:
        return MEMMAP_REGION_RESERVED;
    }
}

static __cold void parse_mmap_tag(struct boot_context * boot_context, struct multiboot_tag_mmap const * mmap_tag)
{
    u32 const entry_size = mmap_tag->entry_size;
    u8 const * cursor = (u8 const *) mmap_tag->entries;
    u8 const * const end = (u8 const *) mmap_tag + mmap_tag->size;

    if (entry_size < sizeof(struct multiboot_mmap_entry)) {
        return; // Invalid entry size - cannot parse memory map
    }

    // Entries that do not fit are counted in memmap.dropped.
    while (cursor + entry_size <= end) {
        struct multiboot_mmap_entry const * src = (struct multiboot_mmap_entry const *) cursor;
        (void) memmap_add(&boot_context->memmap, (phys_addr_t) src->addr, src->len, translate_mmap_type(src->type));
        cursor += entry_size;
    }
}