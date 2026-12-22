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


/// @file display.c
/// @brief Queries on the display configuration.

#include <display/display.h>

/// The only channel width the gfx module writes.
#define DISPLAY_CHANNEL_BITS 8

/// Bit mask of a channel at @p shift with @p size bits in a pixel of @p bpp bits.
/// @return The mask, or 0 if the channel is not 8 bits wide or does not fit in the pixel
static u32 display_channel_mask(u8 shift, u8 size, u16 bpp);

u64 display_framebuffer_size(struct display_info const * info)
{
    if (info->mode != DISPLAY_MODE_FRAMEBUFFER || info->framebuffer == NULL) {
        return 0;
    }
    return (u64) info->pitch * info->height;
}

bool display_framebuffer_is_supported(struct display_info const * info)
{
    if (info->mode != DISPLAY_MODE_FRAMEBUFFER || info->framebuffer == NULL) {
        return false;
    }
    if (info->bpp != 24 && info->bpp != 32) {
        return false;
    }
    if (info->width == 0 || info->height == 0 || info->pitch < (u64) info->width * (info->bpp / 8U)) {
        return false;
    }
    u32 const red = display_channel_mask(info->red_mask_shift, info->red_mask_size, info->bpp);
    u32 const green = display_channel_mask(info->green_mask_shift, info->green_mask_size, info->bpp);
    u32 const blue = display_channel_mask(info->blue_mask_shift, info->blue_mask_size, info->bpp);
    if (red == 0 || green == 0 || blue == 0) {
        return false;
    }
    return (red & green) == 0 && (red & blue) == 0 && (green & blue) == 0;
}

static u32 display_channel_mask(u8 shift, u8 size, u16 bpp)
{
    if (size != DISPLAY_CHANNEL_BITS || (u32) shift + size > bpp) {
        return 0;
    }
    return ((1U << DISPLAY_CHANNEL_BITS) - 1U) << shift;
}
