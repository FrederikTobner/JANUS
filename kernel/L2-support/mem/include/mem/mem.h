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

/// @file mem.h
/// @brief Interface for basic memory manipulation functions.
///
/// These are the four C library functions that GCC and Clang require even in a
/// freestanding build: the compiler emits calls to them for aggregate
/// initializers, struct copies and recognized loops, at any optimization level.
/// They therefore carry the standard names and prototypes instead of the
/// module prefix, and every kernel image links this library's objects directly
/// (see janus_add_kernel() in kernel/L7-entry/cmake/Executable.cmake), so such
/// calls resolve from any module.

#ifndef JANUS_MEM_H
#define JANUS_MEM_H

#include <janus/types.h>

/// @brief Fill a memory region with a single byte value.
/// @param dest Destination pointer
/// @param value Byte value to store (converted to unsigned char, as in C)
/// @param n Number of bytes to write
/// @return destination pointer (dest)
void * memset(void * dest, int value, size_t n);

/// @brief Copy bytes from src to dest. Source and destination must not overlap.
/// @param dest Destination pointer
/// @param src Source pointer
/// @param n Number of bytes to copy
/// @return destination pointer (dest)
void * memcpy(void * dest, void const * src, size_t n);

/// @brief Copy bytes from src to dest. Handles overlapping regions.
/// @param dest Destination pointer
/// @param src Source pointer
/// @param n Number of bytes to move
/// @return destination pointer (dest)
void * memmove(void * dest, void const * src, size_t n);

/// @brief Compare two byte ranges lexicographically, as unsigned bytes.
/// @param a First pointer
/// @param b Second pointer
/// @param n Number of bytes to compare
/// @return -1 if a < b, 0 if equal, 1 if a > b
int memcmp(void const * a, void const * b, size_t n);

#endif // JANUS_MEM_H
