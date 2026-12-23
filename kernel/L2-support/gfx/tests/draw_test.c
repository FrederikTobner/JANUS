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

/// @file draw_test.c
/// @brief ktest cases for scrolling a surface.
///
/// Every case scrolls a surface in ordinary memory and compares the whole
/// buffer byte by byte, including the padding after the pixels of a scanline
/// and guard bytes around the surface.

#include <gfx/draw.h>
#include <gfx/surface.h>
#include <janus/attributes.h>
#include <janus/types.h>
#include <ktest/ktest.h>

#define GFX_TEST_BUFFER    512
#define GFX_TEST_GUARD     8
#define GFX_TEST_HEIGHT    6
/// Every channel has the same value, so a filled pixel is this byte repeated.
#define GFX_TEST_FILL_BYTE 0x5A
#define GFX_TEST_FILL_RGB  0x5A5A5A

static u8 g_actual[GFX_TEST_BUFFER] __aligned(8);
static u8 g_expected[GFX_TEST_BUFFER];

/// Scroll a surface of GFX_TEST_HEIGHT rows, whose first pixel is @p offset
/// bytes into an 8-byte aligned buffer, and check every byte of the buffer.
static void check_scroll(struct ktest_ctx * ktest_ctx, u32 offset, u32 width, u32 pitch, u16 bpp, u32 dy);

KTEST(gfx, scroll_with_aligned_rows)
{
    check_scroll(ktest_ctx, GFX_TEST_GUARD, 8, 32, 32, 1);
    check_scroll(ktest_ctx, GFX_TEST_GUARD, 8, 32, 32, 4);
}

KTEST(gfx, scroll_copies_the_padding_after_the_pixels)
{
    check_scroll(ktest_ctx, GFX_TEST_GUARD, 6, 40, 32, 2);
}

KTEST(gfx, scroll_with_a_pitch_that_is_no_multiple_of_8)
{
    check_scroll(ktest_ctx, GFX_TEST_GUARD, 5, 15, 24, 1); // no two rows are aligned together
    check_scroll(ktest_ctx, GFX_TEST_GUARD, 5, 20, 32, 2); // every other row is, with 4 bytes left over
}

KTEST(gfx, scroll_with_an_unaligned_base)
{
    check_scroll(ktest_ctx, GFX_TEST_GUARD + 4, 8, 32, 32, 1);
}

KTEST(gfx, scroll_by_the_height_or_more_fills_the_surface)
{
    check_scroll(ktest_ctx, GFX_TEST_GUARD, 8, 32, 32, GFX_TEST_HEIGHT);
    check_scroll(ktest_ctx, GFX_TEST_GUARD, 8, 32, 32, GFX_TEST_HEIGHT + 3);
}

static void check_scroll(struct ktest_ctx * ktest_ctx, u32 offset, u32 width, u32 pitch, u16 bpp, u32 dy)
{
    KTEST_ASSERT_TRUE(offset + (pitch * GFX_TEST_HEIGHT) + GFX_TEST_GUARD <= GFX_TEST_BUFFER);
    for (u32 i = 0; i < GFX_TEST_BUFFER; ++i) {
        g_actual[i] = (u8) ((i * 7) + (i >> 8) + 1); // differs between neighbouring bytes and rows
        g_expected[i] = g_actual[i];
    }
    for (u32 row = 0; row < GFX_TEST_HEIGHT; ++row) {
        for (u32 i = 0; i < pitch; ++i) {
            u32 const at = offset + (row * pitch) + i;
            if (row + dy < GFX_TEST_HEIGHT) {
                g_expected[at] = g_actual[at + (dy * pitch)];
            } else if (i < width * (bpp / 8U)) {
                g_expected[at] = GFX_TEST_FILL_BYTE;
            }
        }
    }
    // 32-bpp pixels have an unused top byte, which a fill writes as 0.
    if (bpp == 32) {
        for (u32 row = dy < GFX_TEST_HEIGHT ? GFX_TEST_HEIGHT - dy : 0; row < GFX_TEST_HEIGHT; ++row) {
            for (u32 col = 0; col < width; ++col) {
                g_expected[offset + (row * pitch) + (col * 4) + 3] = 0;
            }
        }
    }

    struct gfx_surface surface;
    gfx_surface_init(&surface, &g_actual[offset], width, GFX_TEST_HEIGHT, pitch, bpp, 16, 8, 0);
    gfx_surface_scroll(&surface, dy, GFX_TEST_FILL_RGB);
    KTEST_EXPECT_MEM_EQ(g_actual, g_expected, GFX_TEST_BUFFER);
}
