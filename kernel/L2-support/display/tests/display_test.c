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

/// @file display_test.c
/// @brief ktest cases for the display configuration queries.

#include <display/display.h>
#include <janus/types.h>
#include <ktest/ktest.h>

/// Never dereferenced: the queries only check that the address is set.
#define DISPLAY_TEST_FRAMEBUFFER ((void *) 0xFD000000UL)

/// A supported 1024x768 framebuffer, 32 bpp with the usual x8r8g8b8 layout.
static struct display_info display_xrgb8888(void);

KTEST(display, framebuffer_size_is_pitch_times_height)
{
    struct display_info info = display_xrgb8888();
    info.pitch = 4352; // a pitch with padding beyond width * 4
    KTEST_EXPECT_EQ(display_framebuffer_size(&info), 4352ULL * 768);
}

KTEST(display, framebuffer_size_is_zero_without_a_framebuffer)
{
    struct display_info const none = {.mode = DISPLAY_MODE_NONE};
    struct display_info const vga = {.mode = DISPLAY_MODE_VGA_TEXT};
    KTEST_EXPECT_EQ(display_framebuffer_size(&none), 0);
    KTEST_EXPECT_EQ(display_framebuffer_size(&vga), 0);
}

KTEST(display, the_usual_32_and_24_bit_formats_are_supported)
{
    struct display_info info = display_xrgb8888();
    KTEST_EXPECT_TRUE(display_framebuffer_is_supported(&info));

    info.bpp = 24;
    info.pitch = 1024 * 3;
    KTEST_EXPECT_TRUE(display_framebuffer_is_supported(&info));

    info.red_mask_shift = 0; // BGR order
    info.blue_mask_shift = 16;
    KTEST_EXPECT_TRUE(display_framebuffer_is_supported(&info));
}

KTEST(display, other_modes_are_not_supported)
{
    struct display_info const none = {.mode = DISPLAY_MODE_NONE};
    struct display_info const vga = {.mode = DISPLAY_MODE_VGA_TEXT};
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&none));
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&vga));
}

KTEST(display, rgb565_is_not_supported)
{
    struct display_info info = display_xrgb8888();
    info.bpp = 16;
    info.pitch = 1024 * 2;
    info.red_mask_shift = 11;
    info.red_mask_size = 5;
    info.green_mask_shift = 5;
    info.green_mask_size = 6;
    info.blue_mask_shift = 0;
    info.blue_mask_size = 5;
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&info));
}

KTEST(display, malformed_framebuffers_are_not_supported)
{
    struct display_info info = display_xrgb8888();
    info.framebuffer = NULL;
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&info));

    info = display_xrgb8888();
    info.pitch = (1024 * 4) - 1; // a scanline shorter than the pixels in it
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&info));

    info = display_xrgb8888();
    info.red_mask_shift = 25; // the channel would end past bit 31
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&info));

    info = display_xrgb8888();
    info.green_mask_shift = 12; // overlaps red (bits 16-23)
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&info));

    info = display_xrgb8888();
    info.width = 0;
    KTEST_EXPECT_FALSE(display_framebuffer_is_supported(&info));
}

static struct display_info display_xrgb8888(void)
{
    struct display_info const info = {
        .mode = DISPLAY_MODE_FRAMEBUFFER,
        .framebuffer = DISPLAY_TEST_FRAMEBUFFER,
        .framebuffer_phys = 0xFD000000UL,
        .width = 1024,
        .height = 768,
        .pitch = 1024 * 4,
        .bpp = 32,
        .red_mask_shift = 16,
        .red_mask_size = 8,
        .green_mask_shift = 8,
        .green_mask_size = 8,
        .blue_mask_shift = 0,
        .blue_mask_size = 8,
    };
    return info;
}
