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

/// @file multiboot2_test.c
/// @brief ktest cases for the Multiboot2 information parser.
///
/// Each case builds a Multiboot2 information structure in a static buffer and
/// hands it to boot_multiboot2_parse_info(). Linked only into the Multiboot2 kernel
/// image (see this protocol's CMakeLists.txt).

#include "multiboot2_protocol.h"

#include <boot/context.h>
#include <display/display.h>
#include <janus/errno.h>
#include <janus/types.h>
#include <ktest/ktest.h>

/// Room for a header, a memory map one entry over MEMMAP_MAX_ENTRIES and an end tag.
#define MB2_TEST_BUFFER_SIZE 4096

// Bytes, like the data a bootloader hands over; tags are 8-byte aligned.
static u8 g_buffer[MB2_TEST_BUFFER_SIZE] __aligned(8);
// Static: a boot context holds a full memory map, too big for the kernel stack.
static struct boot_context g_context;

/// Writes tags one after another, 8-byte aligned as the specification requires.
struct mb2_builder {
    u8 * base;
    u32 used;
};

static struct mb2_builder mb2_begin(void);

/// Start a tag of the given type and size; returns where it begins.
static u8 * mb2_tag(struct mb2_builder * builder, u32 type, u32 size);

/// Add a memory map tag with @p count entries spaced @p entry_size bytes apart.
static void
mb2_mmap(struct mb2_builder * builder, u32 entry_size, struct multiboot_mmap_entry const * entries, u32 count);

/// Close the tag list with an end tag and record the total size.
static void const * mb2_end(struct mb2_builder * builder);

/// Fill the context with values the parser must overwrite.
static void poison_context(void);

/// Initializer of one memory map entry.
#define MMAP_ENTRY(address, length, mb2_type) {.addr = (address), .len = (length), .type = (mb2_type), .reserved = 0}

KTEST(multiboot2, wrong_magic_is_rejected)
{
    struct mb2_builder builder = mb2_begin();
    void const * const info = mb2_end(&builder);
    KTEST_EXPECT_EQ(boot_multiboot2_parse_info(&g_context, 0x12345678U, info), JANUS_ENODEV);
}

KTEST(multiboot2, null_info_is_rejected)
{
    KTEST_EXPECT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, NULL), JANUS_EINVAL);
}

KTEST(multiboot2, truncated_info_is_rejected)
{
    struct mb2_builder builder = mb2_begin();
    void const * const info = mb2_end(&builder);
    ((struct multiboot_info *) g_buffer)->total_size = 4; // smaller than the header itself
    KTEST_EXPECT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_EINVAL);
}

KTEST(multiboot2, minimal_info_resets_the_context)
{
    struct mb2_builder builder = mb2_begin();
    void const * const info = mb2_end(&builder);
    poison_context();

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_EXPECT_EQ(g_context.protocol, BOOT_PROTOCOL_MULTIBOOT2);
    KTEST_EXPECT_EQ(g_context.hhdm_offset, 0);
    KTEST_EXPECT_EQ(g_context.kernel_phys_base, 0);
    KTEST_EXPECT_EQ(g_context.kernel_virt_base, 0);
    KTEST_EXPECT_NE(g_context.kernel_phys_end, 0);
    KTEST_EXPECT_EQ(g_context.display.mode, DISPLAY_MODE_NONE);
    KTEST_EXPECT_EQ(g_context.memmap.count, 0U);
    KTEST_EXPECT_EQ(g_context.memmap.dropped, 0U);
}

KTEST(multiboot2, memory_map_types_are_translated)
{
    static struct multiboot_mmap_entry const entries[] = {
        MMAP_ENTRY(0x0, 0x9F000, MULTIBOOT2_MEMORY_AVAILABLE),
        MMAP_ENTRY(0x9F000, 0x1000, MULTIBOOT2_MEMORY_RESERVED),
        MMAP_ENTRY(0x100000, 0x2000, MULTIBOOT2_MEMORY_ACPI_RECLAIMABLE),
        MMAP_ENTRY(0x102000, 0x3000, MULTIBOOT2_MEMORY_NVS),
        MMAP_ENTRY(0x105000, 0x4000, MULTIBOOT2_MEMORY_BADRAM),
        MMAP_ENTRY(0x109000, 0x5000, 99), // unknown types count as reserved
    };
    static enum memmap_region_type const expected[] = {
        MEMMAP_REGION_USABLE,
        MEMMAP_REGION_RESERVED,
        MEMMAP_REGION_ACPI_RECLAIMABLE,
        MEMMAP_REGION_ACPI_NVS,
        MEMMAP_REGION_BAD,
        MEMMAP_REGION_RESERVED,
    };
    u32 const count = sizeof(entries) / sizeof(entries[0]);

    struct mb2_builder builder = mb2_begin();
    mb2_mmap(&builder, sizeof(struct multiboot_mmap_entry), entries, count);
    void const * const info = mb2_end(&builder);

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_ASSERT_EQ(g_context.memmap.count, count);
    for (u32 i = 0; i < count; ++i) {
        KTEST_EXPECT_EQ(g_context.memmap.entries[i].base, entries[i].addr);
        KTEST_EXPECT_EQ(g_context.memmap.entries[i].length, entries[i].len);
        KTEST_EXPECT_EQ(g_context.memmap.entries[i].type, expected[i]);
    }
}

// A bootloader may use entries larger than the structure; the parser must step by entry_size.
KTEST(multiboot2, memory_map_steps_by_entry_size)
{
    static struct multiboot_mmap_entry const entries[] = {
        MMAP_ENTRY(0x100000, 0x1000, MULTIBOOT2_MEMORY_AVAILABLE),
        MMAP_ENTRY(0x200000, 0x2000, MULTIBOOT2_MEMORY_RESERVED),
    };

    struct mb2_builder builder = mb2_begin();
    mb2_mmap(&builder, 32, entries, 2);
    void const * const info = mb2_end(&builder);

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_ASSERT_EQ(g_context.memmap.count, 2U);
    KTEST_EXPECT_EQ(g_context.memmap.entries[1].base, 0x200000);
    KTEST_EXPECT_EQ(g_context.memmap.entries[1].type, MEMMAP_REGION_RESERVED);
}

KTEST(multiboot2, memory_map_with_too_small_entries_is_ignored)
{
    static struct multiboot_mmap_entry const entries[] = {MMAP_ENTRY(0x100000, 0x1000, MULTIBOOT2_MEMORY_AVAILABLE)};

    struct mb2_builder builder = mb2_begin();
    mb2_mmap(&builder, 16, entries, 1); // smaller than an entry
    void const * const info = mb2_end(&builder);

    KTEST_EXPECT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_EXPECT_EQ(g_context.memmap.count, 0U);
}

KTEST(multiboot2, memory_map_is_capped_at_the_maximum)
{
    static struct multiboot_mmap_entry entries[MEMMAP_MAX_ENTRIES + 1];
    for (u32 i = 0; i < MEMMAP_MAX_ENTRIES + 1; ++i) {
        entries[i].addr = (u64) i * 0x1000;
        entries[i].len = 0x1000;
        entries[i].type = MULTIBOOT2_MEMORY_AVAILABLE;
        entries[i].reserved = 0;
    }

    struct mb2_builder builder = mb2_begin();
    mb2_mmap(&builder, sizeof(struct multiboot_mmap_entry), entries, MEMMAP_MAX_ENTRIES + 1);
    void const * const info = mb2_end(&builder);

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_EXPECT_EQ(g_context.memmap.count, (u32) MEMMAP_MAX_ENTRIES);
    KTEST_EXPECT_EQ(g_context.memmap.dropped, 1U); // the one entry that did not fit
    KTEST_EXPECT_EQ(g_context.memmap.entries[MEMMAP_MAX_ENTRIES - 1].base, (u64) (MEMMAP_MAX_ENTRIES - 1) * 0x1000);
}

KTEST(multiboot2, rgb_framebuffer_is_reported)
{
    struct mb2_builder builder = mb2_begin();
    struct multiboot_tag_framebuffer * const fb = (struct multiboot_tag_framebuffer *) mb2_tag(
        &builder, MULTIBOOT2_TAG_FRAMEBUFFER, sizeof(struct multiboot_tag_framebuffer));
    fb->addr = 0xFD000000ULL;
    fb->pitch = 4096;
    fb->width = 1024;
    fb->height = 768;
    fb->bpp = 32;
    fb->fb_type = MULTIBOOT2_FRAMEBUFFER_TYPE_RGB;
    fb->red_field_position = 16;
    fb->red_mask_size = 8;
    fb->green_field_position = 8;
    fb->green_mask_size = 8;
    fb->blue_field_position = 0;
    fb->blue_mask_size = 8;
    void const * const info = mb2_end(&builder);

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_ASSERT_EQ(g_context.display.mode, DISPLAY_MODE_FRAMEBUFFER);
    KTEST_EXPECT_EQ(g_context.display.framebuffer, (void *) 0xFD000000ULL);
    KTEST_EXPECT_EQ(g_context.display.framebuffer_phys, 0xFD000000ULL);
    KTEST_EXPECT_EQ(g_context.display.width, 1024);
    KTEST_EXPECT_EQ(g_context.display.height, 768);
    KTEST_EXPECT_EQ(g_context.display.pitch, 4096);
    KTEST_EXPECT_EQ(g_context.display.bpp, 32);
    KTEST_EXPECT_EQ(g_context.display.red_mask_shift, 16);
    KTEST_EXPECT_EQ(g_context.display.green_mask_shift, 8);
    KTEST_EXPECT_EQ(g_context.display.blue_mask_shift, 0);
    KTEST_EXPECT_EQ(g_context.display.red_mask_size, 8);
    KTEST_EXPECT_EQ(g_context.display.green_mask_size, 8);
    KTEST_EXPECT_EQ(g_context.display.blue_mask_size, 8);
    KTEST_EXPECT_TRUE(display_framebuffer_is_supported(&g_context.display));
}

KTEST(multiboot2, ega_text_framebuffer_reports_vga_text)
{
    struct mb2_builder builder = mb2_begin();
    struct multiboot_tag_framebuffer * const fb = (struct multiboot_tag_framebuffer *) mb2_tag(
        &builder, MULTIBOOT2_TAG_FRAMEBUFFER, sizeof(struct multiboot_tag_framebuffer));
    fb->fb_type = MULTIBOOT2_FRAMEBUFFER_TYPE_EGA_TEXT;
    void const * const info = mb2_end(&builder);

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_EXPECT_EQ(g_context.display.mode, DISPLAY_MODE_VGA_TEXT);
}

KTEST(multiboot2, unknown_tags_are_skipped)
{
    static struct multiboot_mmap_entry const entries[] = {MMAP_ENTRY(0x100000, 0x1000, MULTIBOOT2_MEMORY_AVAILABLE)};

    struct mb2_builder builder = mb2_begin();
    (void) mb2_tag(&builder, MULTIBOOT2_TAG_BOOT_CMD_LINE, 13); // unaligned size: the next tag starts at 16
    mb2_mmap(&builder, sizeof(struct multiboot_mmap_entry), entries, 1);
    void const * const info = mb2_end(&builder);

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_OK);
    KTEST_EXPECT_EQ(g_context.memmap.count, 1U);
}

// Such a tag would never advance the cursor; the parser must reject it, not loop forever.
KTEST(multiboot2, tag_smaller_than_its_header_is_rejected)
{
    struct mb2_builder builder = mb2_begin();
    struct multiboot_tag * const tag = (struct multiboot_tag *) mb2_tag(&builder, MULTIBOOT2_TAG_BOOT_CMD_LINE, 8);
    void const * const info = mb2_end(&builder);
    tag->size = 4;

    KTEST_EXPECT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, info), JANUS_EINVAL);
}

KTEST(multiboot2, missing_end_tag_stops_at_total_size)
{
    static struct multiboot_mmap_entry const entries[] = {MMAP_ENTRY(0x100000, 0x1000, MULTIBOOT2_MEMORY_AVAILABLE)};

    struct mb2_builder builder = mb2_begin();
    mb2_mmap(&builder, sizeof(struct multiboot_mmap_entry), entries, 1);
    // A second memory map tag lies past total_size and must not be read.
    u32 const total_size = builder.used;
    mb2_mmap(&builder, sizeof(struct multiboot_mmap_entry), entries, 1);
    ((struct multiboot_info *) g_buffer)->total_size = total_size;

    KTEST_ASSERT_EQ(boot_multiboot2_parse_info(&g_context, MULTIBOOT2_BOOTLOADER_MAGIC, g_buffer), JANUS_OK);
    KTEST_EXPECT_EQ(g_context.memmap.count, 1U);
}

static struct mb2_builder mb2_begin(void)
{
    struct mb2_builder const builder = {.base = g_buffer, .used = sizeof(struct multiboot_info)};
    struct multiboot_info * const info = (struct multiboot_info *) g_buffer;
    info->reserved = 0;
    return builder;
}

static u8 * mb2_tag(struct mb2_builder * builder, u32 type, u32 size)
{
    u8 * const tag_start = builder->base + builder->used;
    struct multiboot_tag * const tag = (struct multiboot_tag *) tag_start;
    tag->type = type;
    tag->size = size;
    builder->used += (size + 7U) & ~7U;
    return tag_start;
}

static void
mb2_mmap(struct mb2_builder * builder, u32 entry_size, struct multiboot_mmap_entry const * entries, u32 count)
{
    u32 const size = (u32) sizeof(struct multiboot_tag_mmap) + (count * entry_size);
    struct multiboot_tag_mmap * const tag = (struct multiboot_tag_mmap *) mb2_tag(builder, MULTIBOOT2_TAG_MMAP, size);
    tag->entry_size = entry_size;
    tag->entry_version = 0;
    u8 * cursor = (u8 *) tag->entries;
    for (u32 i = 0; i < count; ++i) {
        *(struct multiboot_mmap_entry *) cursor = entries[i];
        cursor += entry_size;
    }
}

static void const * mb2_end(struct mb2_builder * builder)
{
    (void) mb2_tag(builder, MULTIBOOT2_TAG_TYPE_END, sizeof(struct multiboot_tag));
    ((struct multiboot_info *) builder->base)->total_size = builder->used;
    return builder->base;
}

static void poison_context(void)
{
    g_context.protocol = BOOT_PROTOCOL_LIMINE;
    g_context.hhdm_offset = 0xDEAD;
    g_context.kernel_phys_base = 0xDEAD;
    g_context.kernel_virt_base = 0xDEAD;
    g_context.kernel_phys_end = 0;
    g_context.display.mode = DISPLAY_MODE_FRAMEBUFFER;
    g_context.memmap.count = 99;
    g_context.memmap.dropped = 7;
}
