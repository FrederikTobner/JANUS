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

/// @file output.c
/// @brief Kernel formatted output: the printf-style formatter behind fmt_to().
///
/// Implements the integer and string subset of C's printf (see fmt/output.h).
/// Every conversion consumes exactly the argument C would, so an unsupported or
/// malformed conversion cannot shift the arguments that follow it.

#include <fmt/output.h>
#include <janus/types.h>
#include <janus/va_arg.h>

/// Most digits a u64 needs in any base fmt prints: 22 in octal.
#define FMT_MAX_DIGITS     22

/// Digits %p always prints (a 64-bit address in hex).
#define FMT_POINTER_DIGITS 16

/// Length modifier of a conversion (hh, h, l, ll, z, t, j).
enum fmt_length {
    FMT_LENGTH_NONE,
    FMT_LENGTH_HH,
    FMT_LENGTH_H,
    FMT_LENGTH_L,
    FMT_LENGTH_LL,
    FMT_LENGTH_Z,
    FMT_LENGTH_T,
    FMT_LENGTH_J,
};

/// One parsed conversion specification: %[flags][width][.precision][length]conversion.
struct fmt_spec {
    bool left;          ///< '-': pad on the right
    bool zero;          ///< '0': pad numbers with zeros (ignored with '-' or a precision)
    bool plus;          ///< '+': always print a sign for signed conversions
    bool space;         ///< ' ': print a space where '+' would print a plus
    bool alternate;     ///< '#': 0x/0X prefix for x/X, leading 0 for o
    u32 width;          ///< Minimum field width (0 = none)
    bool has_precision; ///< Whether a precision was given
    u32 precision;      ///< Minimum digits for integers, maximum characters for %s
    enum fmt_length length;
    char conversion; ///< Conversion character; '\0' if the format string ended inside the spec
};

/// An output callback and the number of characters sent to it so far.
struct fmt_sink {
    fmt_putc_fn putc;
    void * context;
    s32 count;
};

/// Buffer sink for fmt_snprintf/fmt_sprintf.
struct buffer_ctx {
    char * out_buffer;
    u64 position;
    u64 max;
};

/// @brief Core of fmt_to()/fmt_vformat_to(): parse @p format and emit the result.
/// @param putc Output callback
/// @param context Opaque context passed to putc
/// @param format Format string (printf-style)
/// @param ap Arguments (initialized by the caller via va_start)
/// @return Number of characters emitted
static s32 vfmt_impl(fmt_putc_fn putc, void * context, char const * format, va_list ap);

/// @brief Parse a conversion specification; @p format points just past the '%'.
///
/// Consumes the int arguments of '*' width and precision from @p args.
/// @return Pointer just past the conversion character, or to the terminating
///         NUL if the format string ended inside the specification.
static char const * fmt_parse_spec(char const * format, va_list * args, struct fmt_spec * spec);

/// @brief Parse the flags (- 0 + space #). @return Pointer past the last flag.
static char const * fmt_parse_flags(char const * format, struct fmt_spec * spec);

/// @brief Parse the width: digits, or '*' taking an int argument (negative means '-').
/// @return Pointer past the width.
static char const * fmt_parse_width(char const * format, va_list * args, struct fmt_spec * spec);

/// @brief Parse the precision: '.' and digits, or ".*" taking an int argument
/// (negative means none). @return Pointer past the precision.
static char const * fmt_parse_precision(char const * format, va_list * args, struct fmt_spec * spec);

/// @brief Parse a run of decimal digits into @p value. @return Pointer past the digits.
static char const * fmt_parse_digits(char const * format, u32 * value);

/// @brief Parse the length modifier (hh h l ll z t j). @return Pointer past it.
static char const * fmt_parse_length(char const * format, enum fmt_length * length);

/// @brief Emit one conversion, consuming exactly the argument C's printf would.
static void fmt_convert(struct fmt_sink * sink, struct fmt_spec const * spec, va_list * args);

/// @brief Emit %c: one character, padded to the width.
static void fmt_format_char(struct fmt_sink * sink, struct fmt_spec const * spec, char c);

/// @brief Emit %p: "0x" and 16 hex digits, padded to the width.
static void fmt_format_pointer(struct fmt_sink * sink, struct fmt_spec const * spec, void const * pointer);

/// @brief Read the argument of a d/i conversion with the spec's length modifier.
static s64 fmt_read_signed(enum fmt_length length, va_list * args);

/// @brief Read the argument of an o/u/x/X conversion with the spec's length modifier.
static u64 fmt_read_unsigned(enum fmt_length length, va_list * args);

/// @brief Emit an integer: sign or prefix, precision zeros, width padding, digits.
/// @param magnitude Absolute value to print
/// @param negative Whether a minus sign is printed
/// @param base 8, 10 or 16
static void
fmt_format_integer(struct fmt_sink * sink, struct fmt_spec const * spec, u64 magnitude, bool negative, u32 base);

/// @brief Choose what precedes an integer's digits: a sign (d/i only) or a 0x/0X prefix.
/// @param prefix Receives up to two characters
/// @return Number of characters stored in @p prefix
static u32 fmt_integer_prefix(struct fmt_spec const * spec, u64 magnitude, bool negative, u32 base, char prefix[2]);

/// @brief Emit a string, at most precision characters, padded to the width.
static void fmt_format_string(struct fmt_sink * sink, struct fmt_spec const * spec, char const * str);

/// @brief Emit the marker for an unsupported or malformed conversion: "%!" and the conversion character.
static void fmt_format_invalid(struct fmt_sink * sink, char conversion);

/// @brief Emit one character and count it.
static void fmt_emit(struct fmt_sink * sink, char c);

/// @brief Emit @p c @p count times.
static void fmt_emit_repeat(struct fmt_sink * sink, char c, u32 count);

/// @brief Buffer sink callback for fmt_snprintf/fmt_sprintf.
/// @param c Character to write
/// @param context Pointer to struct buffer_ctx
static void buffer_putc(char c, void * context);

s32 fmt_to(fmt_putc_fn putc, void * context, char const * format, ...)
{
    va_list ap;
    va_start(ap, format);
    s32 ret = vfmt_impl(putc, context, format, ap);
    va_end(ap);
    return ret;
}

s32 fmt_vformat_to(fmt_putc_fn putc, void * context, char const * format, va_list ap)
{
    return vfmt_impl(putc, context, format, ap);
}

s32 fmt_snprintf(char * out_buffer, u64 buflen, char const * format, ...)
{
    va_list ap;
    va_start(ap, format);
    struct buffer_ctx bctx = {.out_buffer = out_buffer, .position = 0, .max = buflen};
    s32 ret = vfmt_impl(buffer_putc, &bctx, format, ap);
    va_end(ap);
    if (buflen > 0) {
        out_buffer[(bctx.position < buflen) ? bctx.position : (buflen - 1)] = '\0';
    }
    return ret;
}

s32 fmt_sprintf(char * out_buffer, char const * format, ...)
{
    va_list ap;
    va_start(ap, format);
    // Use a very large max for 'infinite' buffer
    struct buffer_ctx bctx = {.out_buffer = out_buffer, .position = 0, .max = (u64) -1};
    s32 ret = vfmt_impl(buffer_putc, &bctx, format, ap);
    va_end(ap);
    out_buffer[bctx.position] = '\0';
    return ret;
}

// clang-analyzer-valist.Uninitialized: false positive — ap is always initialized via va_start by every caller.
// NOLINTNEXTLINE(clang-analyzer-valist.Uninitialized)
static s32 vfmt_impl(fmt_putc_fn putc, void * context, char const * format, va_list ap)
{
    struct fmt_sink sink = {.putc = putc, .context = context, .count = 0};

    // A copy, so the helpers can take its address: a va_list parameter may have
    // decayed to a pointer, and &ap would then not be a va_list pointer.
    va_list args;
    va_copy(args, ap);

    while (*format != '\0') {
        if (*format != '%') {
            fmt_emit(&sink, *format++);
            continue;
        }
        struct fmt_spec spec;
        format = fmt_parse_spec(format + 1, &args, &spec);
        if (spec.conversion == '\0') {
            fmt_format_invalid(&sink, '\0'); // the string ended inside the spec: stop at its NUL
            break;
        }
        fmt_convert(&sink, &spec, &args);
    }

    va_end(args);
    return sink.count;
}

static char const * fmt_parse_spec(char const * format, va_list * args, struct fmt_spec * spec)
{
    struct fmt_spec const empty = {.length = FMT_LENGTH_NONE};
    *spec = empty;

    format = fmt_parse_flags(format, spec);
    format = fmt_parse_width(format, args, spec);
    format = fmt_parse_precision(format, args, spec);
    format = fmt_parse_length(format, &spec->length);

    spec->conversion = *format;
    return (*format != '\0') ? format + 1 : format;
}

static char const * fmt_parse_flags(char const * format, struct fmt_spec * spec)
{
    for (;; ++format) {
        switch (*format) {
        case '-':
            spec->left = true;
            break;
        case '0':
            spec->zero = true;
            break;
        case '+':
            spec->plus = true;
            break;
        case ' ':
            spec->space = true;
            break;
        case '#':
            spec->alternate = true;
            break;
        default:
            return format;
        }
    }
}

static char const * fmt_parse_width(char const * format, va_list * args, struct fmt_spec * spec)
{
    if (*format != '*') {
        return fmt_parse_digits(format, &spec->width);
    }
    int const width = va_arg(*args, int);
    if (width < 0) { // a negative '*' width means '-' and its magnitude
        spec->left = true;
        spec->width = (u32) - (s64) width;
    } else {
        spec->width = (u32) width;
    }
    return format + 1;
}

static char const * fmt_parse_precision(char const * format, va_list * args, struct fmt_spec * spec)
{
    if (*format != '.') {
        return format;
    }
    ++format;
    if (*format != '*') {
        spec->has_precision = true;
        return fmt_parse_digits(format, &spec->precision); // "." alone means 0
    }
    int const precision = va_arg(*args, int);
    spec->has_precision = precision >= 0; // a negative '*' precision counts as none
    spec->precision = (precision >= 0) ? (u32) precision : 0;
    return format + 1;
}

static char const * fmt_parse_digits(char const * format, u32 * value)
{
    while (*format >= '0' && *format <= '9') {
        *value = (*value * 10) + (u32) (*format++ - '0');
    }
    return format;
}

static char const * fmt_parse_length(char const * format, enum fmt_length * length)
{
    switch (*format) {
    case 'h':
        *length = (format[1] == 'h') ? FMT_LENGTH_HH : FMT_LENGTH_H;
        return format + ((format[1] == 'h') ? 2 : 1);
    case 'l':
        *length = (format[1] == 'l') ? FMT_LENGTH_LL : FMT_LENGTH_L;
        return format + ((format[1] == 'l') ? 2 : 1);
    case 'z':
        *length = FMT_LENGTH_Z;
        return format + 1;
    case 't':
        *length = FMT_LENGTH_T;
        return format + 1;
    case 'j':
        *length = FMT_LENGTH_J;
        return format + 1;
    default:
        return format;
    }
}

static void fmt_convert(struct fmt_sink * sink, struct fmt_spec const * spec, va_list * args)
{
    switch (spec->conversion) {
    case 'd':
    case 'i':
        {
            s64 const value = fmt_read_signed(spec->length, args);
            u64 const magnitude = (value < 0) ? -(u64) value : (u64) value;
            fmt_format_integer(sink, spec, magnitude, value < 0, 10);
            break;
        }
    case 'u':
        fmt_format_integer(sink, spec, fmt_read_unsigned(spec->length, args), false, 10);
        break;
    case 'o':
        fmt_format_integer(sink, spec, fmt_read_unsigned(spec->length, args), false, 8);
        break;
    case 'x':
    case 'X':
        fmt_format_integer(sink, spec, fmt_read_unsigned(spec->length, args), false, 16);
        break;
    case 'p':
        {
            void const * const pointer = va_arg(*args, void const *);
            if (spec->length != FMT_LENGTH_NONE) {
                fmt_format_invalid(sink, 'p');
                break;
            }
            fmt_format_pointer(sink, spec, pointer);
            break;
        }
    case 'c':
        {
            char const c = (char) va_arg(*args, int); // wint_t for %lc is int-sized too
            if (spec->length != FMT_LENGTH_NONE) {
                fmt_format_invalid(sink, 'c');
                break;
            }
            fmt_format_char(sink, spec, c);
            break;
        }
    case 's':
        {
            char const * const str = va_arg(*args, char const *);
            if (spec->length != FMT_LENGTH_NONE) {
                fmt_format_invalid(sink, 's'); // %ls: wide strings are not supported
                break;
            }
            fmt_format_string(sink, spec, str);
            break;
        }
    case 'n':
        // Writing the count through a pointer is never needed in the kernel and a
        // classic exploit primitive: consume the pointer, write nothing.
        (void) va_arg(*args, void *);
        fmt_format_invalid(sink, 'n');
        break;
    case '%':
        fmt_emit(sink, '%');
        break;
    default:
        // Floating point (the kernel is built without FP registers, so such an
        // argument cannot even be passed) or an unknown conversion. Its argument
        // type is unknown, so nothing is consumed.
        fmt_format_invalid(sink, spec->conversion);
        break;
    }
}

static void fmt_format_char(struct fmt_sink * sink, struct fmt_spec const * spec, char c)
{
    u32 const pad = (spec->width > 1) ? spec->width - 1 : 0;
    if (!spec->left) {
        fmt_emit_repeat(sink, ' ', pad);
    }
    fmt_emit(sink, c);
    if (spec->left) {
        fmt_emit_repeat(sink, ' ', pad);
    }
}

static void fmt_format_pointer(struct fmt_sink * sink, struct fmt_spec const * spec, void const * pointer)
{
    // Always "0x" and 16 digits, whatever flags and precision say.
    struct fmt_spec pointer_spec = *spec;
    pointer_spec.has_precision = true;
    pointer_spec.precision = FMT_POINTER_DIGITS;
    fmt_format_integer(sink, &pointer_spec, (u64) (uintptr_t) pointer, false, 16);
}

static s64 fmt_read_signed(enum fmt_length length, va_list * args)
{
    // bugprone-branch-clone: false positive, it ignores the type argument of va_arg.
    // NOLINTBEGIN(bugprone-branch-clone)
    switch (length) {
    case FMT_LENGTH_HH:
        return (signed char) va_arg(*args, int);
    case FMT_LENGTH_H:
        return (short) va_arg(*args, int);
    case FMT_LENGTH_L:
    case FMT_LENGTH_Z: // the signed counterpart of size_t
    case FMT_LENGTH_T: // ptrdiff_t
        return va_arg(*args, long);
    case FMT_LENGTH_LL:
    case FMT_LENGTH_J: // intmax_t
        return va_arg(*args, long long);
    case FMT_LENGTH_NONE:
    default:
        return va_arg(*args, int);
    }
    // NOLINTEND(bugprone-branch-clone)
}

static u64 fmt_read_unsigned(enum fmt_length length, va_list * args)
{
    // bugprone-branch-clone: false positive, it ignores the type argument of va_arg.
    // NOLINTBEGIN(bugprone-branch-clone)
    switch (length) {
    case FMT_LENGTH_HH:
        return (unsigned char) va_arg(*args, unsigned int);
    case FMT_LENGTH_H:
        return (unsigned short) va_arg(*args, unsigned int);
    case FMT_LENGTH_L:
    case FMT_LENGTH_Z: // size_t
    case FMT_LENGTH_T: // the unsigned counterpart of ptrdiff_t
        return va_arg(*args, unsigned long);
    case FMT_LENGTH_LL:
    case FMT_LENGTH_J: // uintmax_t
        return va_arg(*args, unsigned long long);
    case FMT_LENGTH_NONE:
    default:
        return va_arg(*args, unsigned int);
    }
    // NOLINTEND(bugprone-branch-clone)
}

static void
fmt_format_integer(struct fmt_sink * sink, struct fmt_spec const * spec, u64 magnitude, bool negative, u32 base)
{
    char const * const alphabet = (spec->conversion == 'X') ? "0123456789ABCDEF" : "0123456789abcdef";

    // Digits, least significant first. A precision of 0 prints no digits for 0.
    char digits[FMT_MAX_DIGITS];
    u32 digit_count = 0;
    if (magnitude != 0 || !spec->has_precision || spec->precision != 0) {
        u64 rest = magnitude;
        do {
            digits[digit_count++] = alphabet[rest % base];
            rest /= base;
        } while (rest != 0);
    }

    char prefix[2];
    u32 const prefix_length = fmt_integer_prefix(spec, magnitude, negative, base, prefix);

    // Leading zeros from the precision; '#' with 'o' makes the first digit a 0.
    u32 zeros = (spec->has_precision && spec->precision > digit_count) ? spec->precision - digit_count : 0;
    if (spec->alternate && base == 8 && zeros == 0 && (digit_count == 0 || digits[digit_count - 1] != '0')) {
        zeros = 1;
    }

    u32 const length = prefix_length + zeros + digit_count;
    u32 pad = (spec->width > length) ? spec->width - length : 0;
    if (spec->zero && !spec->left && !spec->has_precision) {
        zeros += pad; // the '0' flag pads between the sign or prefix and the digits
        pad = 0;
    }

    if (!spec->left) {
        fmt_emit_repeat(sink, ' ', pad);
    }
    for (u32 i = 0; i < prefix_length; ++i) {
        fmt_emit(sink, prefix[i]);
    }
    fmt_emit_repeat(sink, '0', zeros);
    while (digit_count > 0) {
        fmt_emit(sink, digits[--digit_count]);
    }
    if (spec->left) {
        fmt_emit_repeat(sink, ' ', pad);
    }
}

static u32 fmt_integer_prefix(struct fmt_spec const * spec, u64 magnitude, bool negative, u32 base, char prefix[2])
{
    bool const is_signed = spec->conversion == 'd' || spec->conversion == 'i';
    if (is_signed && negative) {
        prefix[0] = '-';
        return 1;
    }
    if (is_signed && spec->plus) {
        prefix[0] = '+';
        return 1;
    }
    if (is_signed && spec->space) {
        prefix[0] = ' ';
        return 1;
    }
    if (spec->conversion == 'p' || (spec->alternate && base == 16 && magnitude != 0)) {
        prefix[0] = '0';
        prefix[1] = (spec->conversion == 'X') ? 'X' : 'x';
        return 2;
    }
    return 0;
}

static void fmt_format_string(struct fmt_sink * sink, struct fmt_spec const * spec, char const * str)
{
    char const * const s = (str != NULL) ? str : "(null)";
    // With a precision, never read past it: the array need not be NUL-terminated.
    u32 length = 0;
    while ((!spec->has_precision || length < spec->precision) && s[length] != '\0') {
        ++length;
    }
    u32 const pad = (spec->width > length) ? spec->width - length : 0;
    if (!spec->left) {
        fmt_emit_repeat(sink, ' ', pad);
    }
    for (u32 i = 0; i < length; ++i) {
        fmt_emit(sink, s[i]);
    }
    if (spec->left) {
        fmt_emit_repeat(sink, ' ', pad);
    }
}

static void fmt_format_invalid(struct fmt_sink * sink, char conversion)
{
    fmt_emit(sink, '%');
    fmt_emit(sink, '!');
    if (conversion != '\0') {
        fmt_emit(sink, conversion);
    }
}

static void fmt_emit(struct fmt_sink * sink, char c)
{
    sink->putc(c, sink->context);
    ++sink->count;
}

static void fmt_emit_repeat(struct fmt_sink * sink, char c, u32 count)
{
    for (u32 i = 0; i < count; ++i) {
        fmt_emit(sink, c);
    }
}

static void buffer_putc(char c, void * context)
{
    struct buffer_ctx * b = (struct buffer_ctx *) context;
    // Guard against b->max == 0: subtracting 1 from a u64 zero would underflow.
    if (b->max > 0 && b->position < b->max - 1) {
        b->out_buffer[b->position] = c;
    }
    b->position++;
}
