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

/// @file mem_test.c
/// @brief ktest cases for the freestanding memory primitives.
///
/// Buffers are filled with per-byte patterns, so a wrong length or offset in
/// the function under test shows up as a mismatch.

#include <janus/types.h>
#include <ktest/ktest.h>
#include <mem/mem.h>

#define MEM_TEST_SIZE 32

/// Large enough that GCC and Clang copy it with a memcpy call instead of inline moves.
struct mem_test_block {
    u64 words[32];
};

/// The pattern byte stored at index @p i.
static u8 pattern(u64 i);

static void fill_pattern(u8 * buffer, u64 size);

/// memcmp, called through a function: the check macros evaluate their operand
/// behind a comma operator, and clang-tidy (bugprone-suspicious-string-compare)
/// reports a memcmp result used there.
static int compare(void const * a, void const * b, size_t n);

KTEST(mem, set_fills_exactly_n_bytes)
{
    static u8 buffer[MEM_TEST_SIZE];
    fill_pattern(buffer, MEM_TEST_SIZE);

    KTEST_EXPECT_EQ(memset(buffer + 4, 0xAB, 8), (void *) (buffer + 4));

    for (u64 i = 0; i < MEM_TEST_SIZE; ++i) {
        u8 const expected = (i >= 4 && i < 12) ? (u8) 0xAB : pattern(i);
        KTEST_EXPECT_EQ(buffer[i], expected);
    }
}

KTEST(mem, set_with_zero_length_writes_nothing)
{
    static u8 buffer[MEM_TEST_SIZE];
    static u8 original[MEM_TEST_SIZE];
    fill_pattern(buffer, MEM_TEST_SIZE);
    fill_pattern(original, MEM_TEST_SIZE);

    // A named length: Clang's -Wmemset-transposed-args rejects a literal 0.
    size_t const length = 0;
    memset(buffer, 0xAB, length);
    KTEST_EXPECT_MEM_EQ(buffer, original, MEM_TEST_SIZE);
}

KTEST(mem, copy_copies_exactly_n_bytes)
{
    static u8 source[MEM_TEST_SIZE];
    static u8 dest[MEM_TEST_SIZE];
    fill_pattern(source, MEM_TEST_SIZE);
    for (u64 i = 0; i < MEM_TEST_SIZE; ++i) {
        dest[i] = (u8) ~pattern(i);
    }

    KTEST_EXPECT_EQ(memcpy(dest, source, 16), (void *) dest);

    KTEST_EXPECT_MEM_EQ(dest, source, 16);
    for (u64 i = 16; i < MEM_TEST_SIZE; ++i) {
        KTEST_EXPECT_EQ(dest[i], (u8) ~pattern(i));
    }
}

// dest after src inside the same buffer: a naive forward copy would overwrite
// source bytes before reading them.
KTEST(mem, move_handles_overlap_towards_higher_addresses)
{
    static u8 buffer[MEM_TEST_SIZE];
    fill_pattern(buffer, MEM_TEST_SIZE);

    KTEST_EXPECT_EQ(memmove(buffer + 4, buffer, 16), (void *) (buffer + 4));

    for (u64 i = 0; i < 16; ++i) {
        KTEST_EXPECT_EQ(buffer[i + 4], pattern(i));
    }
}

KTEST(mem, move_handles_overlap_towards_lower_addresses)
{
    static u8 buffer[MEM_TEST_SIZE];
    fill_pattern(buffer, MEM_TEST_SIZE);

    KTEST_EXPECT_EQ(memmove(buffer, buffer + 4, 16), (void *) buffer);

    for (u64 i = 0; i < 16; ++i) {
        KTEST_EXPECT_EQ(buffer[i], pattern(i + 4));
    }
}

KTEST(mem, move_without_overlap_or_length_behaves_like_copy)
{
    static u8 source[MEM_TEST_SIZE];
    static u8 dest[MEM_TEST_SIZE];
    fill_pattern(source, MEM_TEST_SIZE);

    memmove(dest, source, MEM_TEST_SIZE);
    KTEST_EXPECT_MEM_EQ(dest, source, MEM_TEST_SIZE);

    dest[0] = (u8) ~source[0];
    memmove(dest, source, 0);
    KTEST_EXPECT_EQ(dest[0], (u8) ~source[0]);

    memmove(source, source, MEM_TEST_SIZE); // same pointer: no change
    for (u64 i = 0; i < MEM_TEST_SIZE; ++i) {
        KTEST_EXPECT_EQ(source[i], pattern(i));
    }
}

KTEST(mem, compare_orders_by_the_first_differing_byte)
{
    static u8 const low[] = {1, 2, 3, 4};
    static u8 const high[] = {1, 2, 4, 0};

    KTEST_EXPECT_EQ(compare(low, low, sizeof(low)), 0);
    KTEST_EXPECT_EQ(compare(low, high, sizeof(low)), -1);
    KTEST_EXPECT_EQ(compare(high, low, sizeof(low)), 1);
    KTEST_EXPECT_EQ(compare(low, high, 2), 0); // the difference is past n
    KTEST_EXPECT_EQ(compare(low, high, 0), 0);
}

KTEST(mem, compare_treats_bytes_as_unsigned)
{
    static u8 const above[] = {0x80};
    static u8 const below[] = {0x01};

    KTEST_EXPECT_EQ(compare(above, below, 1), 1);
    KTEST_EXPECT_EQ(compare(below, above, 1), -1);
}

// No explicit call here: the compiler itself emits memset for the zeroed local
// array and memcpy for the struct copy (Clang even at -O0). The case proves that
// these calls link in every kernel image and do the right thing.
KTEST(mem, compiler_generated_calls_work)
{
    u64 zeros[32] = {0};
    for (u64 i = 0; i < 32; ++i) {
        KTEST_EXPECT_EQ(zeros[i], 0U);
    }

    static struct mem_test_block source;
    fill_pattern((u8 *) &source, sizeof(source));
    struct mem_test_block const copy = source;
    KTEST_EXPECT_MEM_EQ(&copy, &source, sizeof(source));
}

static u8 pattern(u64 i)
{
    return (u8) ((i * 7U) + 1U);
}

static void fill_pattern(u8 * buffer, u64 size)
{
    for (u64 i = 0; i < size; ++i) {
        buffer[i] = pattern(i);
    }
}

static int compare(void const * a, void const * b, size_t n)
{
    return memcmp(a, b, n);
}
