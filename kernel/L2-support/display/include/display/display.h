/*****************************************************************************
 * Copyright (C) 2025 by Frederik Tobner                                     *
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

#ifndef DISPLAY_DISPLAY_H
#define DISPLAY_DISPLAY_H

/// @file display/display.h
/// @brief Protocol-agnostic display configuration.
///
/// The boot subsystem fills it from the bootloader's native format, and the
/// drivers subsystem picks and sets up a console from it; kmain passes it from
/// one to the other.

#include <janus/types.h>

/// @brief Display mode reported by the bootloader.
///
/// Distinguishes the three states a bootloader can leave us in:
/// no display at all, a linear RGB framebuffer, or VGA text hardware.
enum display_mode {
    DISPLAY_MODE_NONE = 0,    ///< No display information provided
    DISPLAY_MODE_FRAMEBUFFER, ///< Linear RGB framebuffer available
    DISPLAY_MODE_VGA_TEXT,    ///< VGA text mode confirmed (Multiboot2 EGA text)
};

/// @brief Display configuration.
///
/// Describes the display mode and, when in framebuffer mode, the linear
/// RGB framebuffer parameters. The fields other than @c mode are only valid
/// for DISPLAY_MODE_FRAMEBUFFER; for the other modes they are zero.
///
/// The framebuffer has two addresses: @c framebuffer is where the kernel
/// writes pixels today (under Limine an HHDM address, under Multiboot2 the
/// identity-mapped physical address), @c framebuffer_phys is where it lives in
/// physical memory, which page tables and the memory map need.
struct display_info {
    enum display_mode mode;       ///< What kind of display the bootloader provided
    void * framebuffer;           ///< Address the kernel writes pixels through (NULL without a framebuffer)
    phys_addr_t framebuffer_phys; ///< Physical address of the framebuffer
    u32 width;                    ///< Horizontal resolution in pixels
    u32 height;                   ///< Vertical resolution in pixels
    u32 pitch;                    ///< Bytes per scanline
    u16 bpp;                      ///< Bits per pixel
    u8 red_mask_shift;            ///< Red channel bit position
    u8 red_mask_size;             ///< Red channel width in bits
    u8 green_mask_shift;          ///< Green channel bit position
    u8 green_mask_size;           ///< Green channel width in bits
    u8 blue_mask_shift;           ///< Blue channel bit position
    u8 blue_mask_size;            ///< Blue channel width in bits
};

/// @brief Size of the framebuffer in bytes (@c pitch × @c height).
///
/// @return The size, or 0 if @p info has no framebuffer
u64 display_framebuffer_size(struct display_info const * info);

/// @brief Whether the kernel can draw on the framebuffer of @p info.
///
/// True for a framebuffer with 24 or 32 bits per pixel and 8-bit red, green
/// and blue channels that lie within a pixel and do not overlap, the formats
/// the gfx module writes. False for any other mode or format (e.g. 16-bit
/// RGB565), so the console can fall back to serial output instead of drawing
/// garbage.
bool display_framebuffer_is_supported(struct display_info const * info);

#endif /* DISPLAY_DISPLAY_H */
