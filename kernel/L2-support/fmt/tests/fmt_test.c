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

/// What capture_putc() collected: the text (truncated to fit) and the full length.
struct capture {
    char text[FMT_TEST_BUFFER];
    u64 length;
};

static u64 string_length(char const * text);

// By hand: the kernel has no strcmp.
static bool strings_equal(char const * a, char const * b);

/// Fail (and return from this helper only) unless @p actual equals @p expected
/// and @p returned is its length.
static void
expect_formatted(struct ktest_ctx * ktest_ctx, int line, char const * expected, char const * actual, s32 returned);

static void capture_putc(char c, void * context);

/// fmt_snprintf into a fresh buffer and compare the result with @p expected.
#define EXPECT_FORMAT(expected, ...)                                                     \
    do {                                                                                 \
        char fmt_out_[FMT_TEST_BUFFER];                                                  \
        s32 const fmt_returned_ = fmt_snprintf(fmt_out_, sizeof(fmt_out_), __VA_ARGS__); \
        expect_formatted(ktest_ctx, __LINE__, (expected), fmt_out_, fmt_returned_);      \
    } while (0)

/// Like EXPECT_FORMAT, with a format string the compiler cannot see: for formats
/// that its -Wformat check rejects or warns about, which fmt must still handle.
/// Pass at least one argument (the compiler warns about a non-literal format
/// without any).
#define EXPECT_FORMAT_RUNTIME(expected, format, ...)          \
    do {                                                      \
        char const * volatile fmt_runtime_ = (format);        \
        EXPECT_FORMAT((expected), fmt_runtime_, __VA_ARGS__); \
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
    s32 const returned = fmt_snprintf(small, sizeof(small), "%s", "abcdef");
    KTEST_EXPECT_EQ(returned, 6);
    KTEST_EXPECT_MEM_EQ(small, "abc", 4); // 3 characters and the terminator
}

KTEST(fmt, snprintf_with_zero_length_writes_nothing)
{
    static char untouched[] = "keep";
    s32 const returned = fmt_snprintf(untouched, 0, "%s", "abcdef");
    KTEST_EXPECT_EQ(returned, 6);
    KTEST_EXPECT_MEM_EQ(untouched, "keep", 5);
}

KTEST(fmt, sprintf_terminates_its_output)
{
    static char buffer[FMT_TEST_BUFFER];
    s32 const returned = fmt_sprintf(buffer, "%s=%u", "pages", 12U);
    KTEST_EXPECT_EQ(returned, 8);
    KTEST_EXPECT_MEM_EQ(buffer, "pages=12", 9);
}

KTEST(fmt, fmt_to_sends_every_character_to_the_sink)
{
    static struct capture capture;
    capture.length = 0;

    s32 const returned = fmt_to(capture_putc, &capture, "[%3u]", 7U);
    capture.text[(capture.length < sizeof(capture.text)) ? capture.length : sizeof(capture.text) - 1] = '\0';

    KTEST_EXPECT_EQ(returned, 5);
    KTEST_EXPECT_EQ(capture.length, 5U);
    KTEST_EXPECT_MEM_EQ(capture.text, "[  7]", 6);
}

KTEST(fmt, snprintf_with_one_byte_writes_only_the_terminator)
{
    static char one[1] = {'x'};
    s32 const returned = fmt_snprintf(one, sizeof(one), "%d", 12345);
    KTEST_EXPECT_EQ(returned, 5);
    KTEST_EXPECT_EQ(one[0], '\0');
}

// A '%' at the very end used to read the terminating NUL as its conversion and
// then continue past it, printing whatever followed in memory.
KTEST(fmt, format_ending_inside_a_conversion_stops_at_the_terminator)
{
    EXPECT_FORMAT_RUNTIME("100%!", "100%\0LEAK", 0);
    EXPECT_FORMAT_RUNTIME("abc%!", "abc%-5\0LEAK", 0);
    EXPECT_FORMAT_RUNTIME("abc%!", "abc%l\0LEAK", 0);
}

// Each of these consumes the argument C would, so the %d after it still gets 7.
KTEST(fmt, unsupported_conversions_print_a_marker_and_keep_arguments_aligned)
{
    static int count = -1;
    EXPECT_FORMAT_RUNTIME("%!n|7", "%n|%d", &count, 7);
    KTEST_EXPECT_EQ(count, -1); // %n never writes

    EXPECT_FORMAT_RUNTIME("%!s|7", "%ls|%d", "wide", 7);
    EXPECT_FORMAT_RUNTIME("%!p|7", "%lp|%d", (void *) 0, 7);
    EXPECT_FORMAT_RUNTIME("%!y|7", "%y|%d", 7); // unknown: its type is unknown, nothing consumed
}

KTEST(fmt, length_modifiers)
{
    EXPECT_FORMAT("-1", "%hhd", (signed char) -1);
    EXPECT_FORMAT("200", "%hhu", (unsigned char) 200);
    EXPECT_FORMAT("-2", "%hd", (short) -2);
    EXPECT_FORMAT("65535", "%hu", (unsigned short) 65535);
    EXPECT_FORMAT("12345", "%zu", (size_t) 12345);
    EXPECT_FORMAT("ffffffffffffffff", "%zx", (size_t) -1);
    EXPECT_FORMAT("-7", "%td", (__PTRDIFF_TYPE__) -7);
    EXPECT_FORMAT("-9223372036854775808", "%jd", (__INTMAX_TYPE__) (-9223372036854775807LL - 1));
    EXPECT_FORMAT("18446744073709551615", "%ju", (__UINTMAX_TYPE__) -1);
}

// hh and h convert the promoted int argument back to char and short, as C does.
KTEST(fmt, short_lengths_truncate_like_c)
{
    EXPECT_FORMAT_RUNTIME("ab", "%hhx", 0x1ABU);
    EXPECT_FORMAT_RUNTIME("-1", "%hhd", 255);
    EXPECT_FORMAT_RUNTIME("-32768", "%hd", 0x18000);
}

KTEST(fmt, sign_flags)
{
    EXPECT_FORMAT("+5", "%+d", 5);
    EXPECT_FORMAT("-5", "%+d", -5);
    EXPECT_FORMAT(" 5", "% d", 5);
    EXPECT_FORMAT("+0", "%+d", 0);
    EXPECT_FORMAT("   +5", "%+5d", 5);
    EXPECT_FORMAT("+0005", "%+05d", 5);
    EXPECT_FORMAT("+5   |", "%-+5d|", 5);
}

KTEST(fmt, alternate_form_and_octal)
{
    EXPECT_FORMAT("0xff", "%#x", 255U);
    EXPECT_FORMAT("0XFF", "%#X", 255U);
    EXPECT_FORMAT("0", "%#x", 0U); // no prefix for zero, as in C
    EXPECT_FORMAT("0x0000ff", "%#08x", 255U);
    EXPECT_FORMAT("10", "%o", 8U);
    EXPECT_FORMAT("010", "%#o", 8U);
    EXPECT_FORMAT("0", "%#o", 0U);
    EXPECT_FORMAT("1777777777777777777777", "%llo", 18446744073709551615ULL); // the longest u64
}

KTEST(fmt, precision_for_integers)
{
    EXPECT_FORMAT("007", "%.3d", 7);
    EXPECT_FORMAT("-007", "%.3d", -7);
    EXPECT_FORMAT("1234", "%.3u", 1234U);
    EXPECT_FORMAT("", "%.0d", 0); // precision 0 prints no digits for 0
    EXPECT_FORMAT("", "%.0x", 0U);
    EXPECT_FORMAT("0", "%#.0o", 0U);
    EXPECT_FORMAT("  007", "%5.3d", 7);
    EXPECT_FORMAT("007   |", "%-6.3d|", 7);
    EXPECT_FORMAT("0x000a", "%#.4x", 0xAU);
    EXPECT_FORMAT_RUNTIME("  007", "%05.3d", 7); // a precision overrides the '0' flag
}

KTEST(fmt, precision_for_strings_and_star_arguments)
{
    // Not NUL-terminated: with a precision, fmt must not read past it.
    static char const unterminated[3] = {'a', 'b', 'c'};

    EXPECT_FORMAT("ab", "%.2s", "abc");
    EXPECT_FORMAT("", "%.0s", "abc");
    EXPECT_FORMAT("abc", "%.3s", unterminated);
    EXPECT_FORMAT("abc", "%.*s", 3, "abcdef");
    EXPECT_FORMAT("   42", "%*d", 5, 42);
    EXPECT_FORMAT("42   |", "%*d|", -5, 42); // a negative width means '-'
    EXPECT_FORMAT("42", "%.*d", -1, 42);     // a negative precision means none
    EXPECT_FORMAT("ab  |", "%-*s|", 4, "ab");
}

KTEST(fmt, width_for_characters_and_pointers)
{
    EXPECT_FORMAT("  x", "%3c", 'x');
    EXPECT_FORMAT("x  |", "%-3c|", 'x');
    EXPECT_FORMAT("0x0000000000000000", "%p", (void *) 0);
    EXPECT_FORMAT("  0x0000000000001234", "%20p", (void *) 0x1234);
    EXPECT_FORMAT("0x0000000000001234  |", "%-20p|", (void *) 0x1234);
}

static u64 string_length(char const * text)
{
    u64 length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

static bool strings_equal(char const * a, char const * b)
{
    u64 i = 0;
    while (a[i] != '\0' && a[i] == b[i]) {
        ++i;
    }
    return a[i] == b[i];
}

static void
expect_formatted(struct ktest_ctx * ktest_ctx, int line, char const * expected, char const * actual, s32 returned)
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

static void capture_putc(char c, void * context)
{
    struct capture * const capture = context;
    if (capture->length < sizeof(capture->text) - 1) {
        capture->text[capture->length] = c;
    }
    ++capture->length;
}
