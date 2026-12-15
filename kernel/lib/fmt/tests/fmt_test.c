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

/// @file fmt_test.c
/// @brief ktest cases for the kernel's printf-style formatter.
///
/// The expected strings follow C's printf for the conversions fmt supports.

#include <fmt/output.h>
#include <janus/attributes.h>
#include <janus/types.h>
#include <ktest/ktest.h>

#define FMT_TEST_BUFFER 64

static u64 string_length(char const * text)
{
    u64 length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

// By hand: the kernel has no memcmp/strcmp for the compiler to call.
static bool strings_equal(char const * a, char const * b)
{
    u64 i = 0;
    while (a[i] != '\0' && a[i] == b[i]) {
        ++i;
    }
    return a[i] == b[i];
}

/// Fail (and return from this helper only) unless @p actual equals @p expected
/// and @p returned is its length.
static void
expect_formatted(ktest_ctx_t * ktest_ctx, int line, char const * expected, char const * actual, s32 returned)
{
    u64 const length = string_length(expected);
    if (!strings_equal(actual, expected) || returned != (s32) length) {
        KTEST_FAIL("line %d: expected \"%s\" (%llu), got \"%s\" (%d)",
                   line,
                   expected,
                   (unsigned long long) length,
                   actual,
                   returned);
    }
}

/// snprintf into a fresh buffer and compare the result with @p expected.
#define EXPECT_FORMAT(expected, ...)                                                 \
    do {                                                                             \
        char fmt_out_[FMT_TEST_BUFFER];                                              \
        s32 const fmt_returned_ = snprintf(fmt_out_, sizeof(fmt_out_), __VA_ARGS__); \
        expect_formatted(ktest_ctx, __LINE__, (expected), fmt_out_, fmt_returned_);  \
    } while (0)

KTEST(fmt, signed_decimal)
{
    EXPECT_FORMAT("0", "%d", 0);
    EXPECT_FORMAT("42", "%d", 42);
    EXPECT_FORMAT("-42", "%i", -42);
    EXPECT_FORMAT("-2147483648", "%d", (int) (-2147483647 - 1));
    EXPECT_FORMAT("-9223372036854775808", "%lld", (long long) (-9223372036854775807LL - 1));
    EXPECT_FORMAT("123456789012", "%ld", 123456789012L);
}

KTEST(fmt, unsigned_decimal_and_hex)
{
    EXPECT_FORMAT("4294967295", "%u", 4294967295U);
    EXPECT_FORMAT("18446744073709551615", "%llu", 18446744073709551615ULL);
    EXPECT_FORMAT("ff", "%x", 255U);
    EXPECT_FORMAT("FF", "%X", 255U);
    EXPECT_FORMAT("deadbeefcafebabe", "%llx", 0xDEADBEEFCAFEBABEULL);
    EXPECT_FORMAT("0", "%x", 0U);
}

KTEST(fmt, width_padding_and_alignment)
{
    EXPECT_FORMAT("   42", "%5d", 42);
    EXPECT_FORMAT("00042", "%05d", 42);
    EXPECT_FORMAT("42   |", "%-5d|", 42);
    EXPECT_FORMAT("0000001f", "%08x", 0x1FU);
    EXPECT_FORMAT("42", "%1d", 42); // width smaller than the number
}

KTEST(fmt, width_with_negative_numbers)
{
    EXPECT_FORMAT("  -42", "%5d", -42);
    EXPECT_FORMAT("-0042", "%05d", -42);
    EXPECT_FORMAT("-42  |", "%-5d|", -42);
}

KTEST(fmt, strings_and_characters)
{
    // volatile: keeps the compiler from diagnosing a known NULL %s argument.
    static char const * volatile missing = NULL;

    EXPECT_FORMAT("abc", "%s", "abc");
    EXPECT_FORMAT("  abc", "%5s", "abc");
    EXPECT_FORMAT("abc  |", "%-5s|", "abc");
    EXPECT_FORMAT("(null)", "%s", missing);
    EXPECT_FORMAT("x", "%c", 'x');
    EXPECT_FORMAT("100%", "%d%%", 100);
    EXPECT_FORMAT("7-x-ok", "%d-%c-%s", 7, 'x', "ok");
}

KTEST(fmt, pointer_prints_16_hex_digits)
{
    EXPECT_FORMAT("0x0000000000001234", "%p", (void *) 0x1234);
}

KTEST(fmt, snprintf_truncates_and_returns_the_full_length)
{
    static char small[4];
    s32 const returned = snprintf(small, sizeof(small), "%s", "abcdef");
    KTEST_EXPECT_EQ(returned, 6);
    KTEST_EXPECT_MEM_EQ(small, "abc", 4); // 3 characters and the terminator
}

KTEST(fmt, snprintf_with_zero_length_writes_nothing)
{
    static char untouched[] = "keep";
    s32 const returned = snprintf(untouched, 0, "%s", "abcdef");
    KTEST_EXPECT_EQ(returned, 6);
    KTEST_EXPECT_MEM_EQ(untouched, "keep", 5);
}

KTEST(fmt, sprintf_terminates_its_output)
{
    static char buffer[FMT_TEST_BUFFER];
    s32 const returned = sprintf(buffer, "%s=%u", "pages", 12U);
    KTEST_EXPECT_EQ(returned, 8);
    KTEST_EXPECT_MEM_EQ(buffer, "pages=12", 9);
}

typedef struct {
    char text[FMT_TEST_BUFFER];
    u64 length;
} capture_t;

static void capture_putc(char c, void * context)
{
    capture_t * const capture = context;
    if (capture->length < sizeof(capture->text) - 1) {
        capture->text[capture->length] = c;
    }
    ++capture->length;
}

KTEST(fmt, fmt_to_sends_every_character_to_the_sink)
{
    static capture_t capture;
    capture.length = 0;

    s32 const returned = fmt_to(capture_putc, &capture, "[%3u]", 7U);
    capture.text[capture.length] = '\0';

    KTEST_EXPECT_EQ(returned, 5);
    KTEST_EXPECT_EQ(capture.length, 5U);
    KTEST_EXPECT_MEM_EQ(capture.text, "[  7]", 6);
}
