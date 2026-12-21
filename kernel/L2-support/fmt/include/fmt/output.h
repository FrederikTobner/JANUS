/*****************************************************************************
 * Copyright (C) 2025 by Frederik Tobner                                     *
 *                                                                           *
 * This file is part of JANUS                                              *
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

/// @file output.h
/// @brief Formatted output functions
///
/// The format strings follow C's printf for integers, characters, strings and
/// pointers:
///
///   %[flags][width][.precision][length]conversion
///
/// - flags: `-` (left-align), `0` (zero-pad numbers), `+` / space (sign of
///   signed conversions), `#` (0x/0X prefix for x/X, leading 0 for o)
/// - width and precision: a number or `*` (taken from an int argument)
/// - length: hh, h, l, ll, z, t, j
/// - conversions: d i u o x X c s p %
///
/// `%p` always prints `0x` and 16 hex digits. Floating point is not supported
/// (the kernel is built without FP registers), and `%n` never writes. A
/// conversion fmt cannot print appears as `%!` plus its character (for example
/// `%!n`, `%!f`, or `%!` alone when the string ends inside a conversion). Every
/// supported conversion, and `%n`, consumes exactly the argument C would, so
/// later arguments stay aligned.
#ifndef JANUS_FMT_OUTPUT_H
#define JANUS_FMT_OUTPUT_H

#include <janus/attributes.h>
#include <janus/types.h>
#include <janus/va_arg.h>

/// Output callback type for fmt_to and fmt_vformat_to
typedef void (*fmt_putc_fn)(char c, void * context);

/// @brief Formatted output to an arbitrary sink.
/// @param putc Output callback (emits one character)
/// @param context Opaque context passed to putc
/// @param format Format string
/// @param ... Arguments
/// @return Number of characters written
s32 fmt_to(fmt_putc_fn putc, void * context, char const * format, ...) __attribute__((format(printf, 3, 4)));

/// @brief Formatted output to an arbitrary sink (va_list variant).
/// @param putc Output callback (emits one character)
/// @param context Opaque context passed to putc
/// @param format Format string
/// @param ap va_list
/// @return Number of characters written
s32 fmt_vformat_to(fmt_putc_fn putc, void * context, char const * format, va_list ap);

/// @brief Printf-style formatted output to a buffer (with size limit).
/// @param out_buffer Output buffer
/// @param buflen Buffer size
/// @param format Format string
/// @param ... Arguments
/// @return Length of the full output (excluding the NUL terminator), even if it was truncated
s32 fmt_snprintf(char * out_buffer, u64 buflen, char const * format, ...) __attribute__((format(printf, 3, 4)));

/// @brief Printf-style formatted output to a buffer (no size limit).
/// @param out_buffer Output buffer
/// @param format Format string
/// @param ... Arguments
/// @return Number of characters written (excluding NUL terminator)
s32 fmt_sprintf(char * out_buffer, char const * format, ...) __attribute__((format(printf, 2, 3)));

#endif /* JANUS_FMT_OUTPUT_H */
