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

/// @file limine_boot.c
/// @brief Limine boot protocol initialization
///
/// Reads Limine request responses and populates the boot context.
/// Called from kernel_main via the common boot_init() symbol.

#include "limine_protocol.h"

#include <boot/context.h>
#include <display/display.h>
#include <janus/errno.h>
#include <memmap/memmap.h>

// Extern request symbols (defined in limine_requests.c)
extern struct limine_hhdm_request volatile limine_hhdm_request;
extern struct limine_framebuffer_request volatile limine_framebuffer_request;
extern struct limine_executable_address_request volatile limine_executable_address_request;
extern struct limine_memmap_request volatile limine_memmap_request;

/// Translate Limine memmap entry type to canonical enum memmap_region_type.
static enum memmap_region_type limine_translate_memmap_type(u64 limine_type);

extern char kernel_phys_start[];

extern char kernel_size[];

/// @brief Initialize the boot context from Limine responses
///
/// Reads the response pointers from each Limine request structure,
/// validates them, and populates the boot context. Sets every field
/// unconditionally to avoid uninitialized reads.
///
/// @param boot_context Boot context to populate
/// @return 0 on success, non-zero on failure (missing required responses)
__cold error_t boot_init(struct boot_context * boot_context)
{
    // Set safe defaults for ALL fields unconditionally
    boot_context->protocol = BOOT_PROTOCOL_LIMINE;
    boot_context->hhdm_offset = 0;
    boot_context->kernel_phys_base = 0;
    boot_context->kernel_virt_base = 0;
    boot_context->kernel_phys_end = 0;
    memmap_init(&boot_context->memmap);
    struct display_info const none_display = {.mode = DISPLAY_MODE_NONE};
    boot_context->display = none_display;
    boot_context->kernel_phys_end = (phys_addr_t) kernel_phys_start;

    // HHDM offset is required for address translation
    struct limine_hhdm_response const * hhdm = limine_hhdm_request.response;
    if (UNLIKELY(hhdm == NULL)) {
        return JANUS_ENODEV; // HHDM is mandatory - bootloader did not provide it
    }
    boot_context->hhdm_offset = hhdm->offset;

    // Executable address (required on aarch64, optional on x86_64)
    struct limine_executable_address_response const * executable_address = limine_executable_address_request.response;
    if (executable_address != NULL) {
        boot_context->kernel_phys_base = executable_address->physical_base;
        boot_context->kernel_virt_base = executable_address->virtual_base;
    }

    // Framebuffer is optional — if not present, display.mode stays DISPLAY_MODE_NONE
    struct limine_framebuffer_response const * framebuffer_response = limine_framebuffer_request.response;
    if (framebuffer_response != NULL && framebuffer_response->framebuffer_count > 0) {
        struct limine_framebuffer const * primary_framebuffer = framebuffer_response->framebuffers[0];
        // Limine reports the framebuffer by its HHDM address.
        struct display_info const fb_display = {
            .mode = DISPLAY_MODE_FRAMEBUFFER,
            .framebuffer = primary_framebuffer->address,
            .framebuffer_phys = (phys_addr_t) (uintptr_t) primary_framebuffer->address - boot_context->hhdm_offset,
            .width = (u32) primary_framebuffer->width,
            .height = (u32) primary_framebuffer->height,
            .pitch = (u32) primary_framebuffer->pitch,
            .bpp = primary_framebuffer->bpp,
            .red_mask_shift = primary_framebuffer->red_mask_shift,
            .red_mask_size = primary_framebuffer->red_mask_size,
            .green_mask_shift = primary_framebuffer->green_mask_shift,
            .green_mask_size = primary_framebuffer->green_mask_size,
            .blue_mask_shift = primary_framebuffer->blue_mask_shift,
            .blue_mask_size = primary_framebuffer->blue_mask_size,
        };
        boot_context->display = fb_display;
    }

    // Physical end of the kernel image (linker-provided symbol)
    boot_context->kernel_phys_end = (phys_addr_t) (boot_context->kernel_phys_base + (uintptr_t) kernel_size);

    // Physical memory map. Entries that do not fit are counted in memmap.dropped.
    struct limine_memmap_response const * memmap_response = limine_memmap_request.response;
    if (memmap_response != NULL) {
        for (u64 i = 0; i < memmap_response->entry_count; i++) {
            struct limine_memmap_entry const * src = memmap_response->entries[i];
            (void) memmap_add(
                &boot_context->memmap, (phys_addr_t) src->base, src->length, limine_translate_memmap_type(src->type));
        }
    }

    // Limine's map is already sorted and marks the kernel; sanitizing and
    // reserving the kernel image again keep the guarantees independent of that.
    (void) memmap_sanitize(&boot_context->memmap);
    if (boot_context->kernel_phys_end > boot_context->kernel_phys_base) {
        (void) memmap_reserve(&boot_context->memmap,
                              boot_context->kernel_phys_base,
                              boot_context->kernel_phys_end - boot_context->kernel_phys_base,
                              MEMMAP_REGION_KERNEL_AND_MODULES);
    }
    if (boot_context->display.mode == DISPLAY_MODE_FRAMEBUFFER) {
        (void) memmap_reserve(&boot_context->memmap,
                              boot_context->display.framebuffer_phys,
                              display_framebuffer_size(&boot_context->display),
                              MEMMAP_REGION_FRAMEBUFFER);
    }

    return JANUS_OK;
}

static enum memmap_region_type limine_translate_memmap_type(u64 limine_type)
{
    switch (limine_type) {
    case LIMINE_MEMMAP_USABLE:
        return MEMMAP_REGION_USABLE;
    case LIMINE_MEMMAP_RESERVED:
        return MEMMAP_REGION_RESERVED;
    case LIMINE_MEMMAP_ACPI_RECLAIMABLE:
        return MEMMAP_REGION_ACPI_RECLAIMABLE;
    case LIMINE_MEMMAP_ACPI_NVS:
        return MEMMAP_REGION_ACPI_NVS;
    case LIMINE_MEMMAP_BAD_MEMORY:
        return MEMMAP_REGION_BAD;
    case LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE:
        return MEMMAP_REGION_BOOTLOADER_RECLAIMABLE;
    case LIMINE_MEMMAP_KERNEL_AND_MODULES:
        return MEMMAP_REGION_KERNEL_AND_MODULES;
    case LIMINE_MEMMAP_FRAMEBUFFER:
        return MEMMAP_REGION_FRAMEBUFFER;
    default:
        return MEMMAP_REGION_RESERVED;
    }
}
