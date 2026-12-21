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

/// @file mem.c
/// @brief Implementation of basic memory manipulation functions.

#include <mem/mem.h>

void * memset(void * dest, int value, size_t n)
{
    u8 * d = (u8 *) dest;
    for (size_t i = 0; i < n; ++i) {
        d[i] = (u8) value;
    }
    return dest;
}

void * memcpy(void * dest, void const * src, size_t n)
{
    u8 * d = (u8 *) dest;
    u8 const * s = (u8 const *) src;
    for (size_t i = 0; i < n; ++i) {
        d[i] = s[i];
    }
    return dest;
}

void * memmove(void * dest, void const * src, size_t n)
{
    u8 * d = (u8 *) dest;
    u8 const * s = (u8 const *) src;

    if (d == s || n == 0) {
        return dest;
    }

    if (d < s || d >= (s + n)) {
        for (size_t i = 0; i < n; ++i) {
            d[i] = s[i];
        }
    } else {
        for (size_t i = n; i > 0; --i) {
            d[i - 1] = s[i - 1];
        }
    }

    return dest;
}

int memcmp(void const * a, void const * b, size_t n)
{
    u8 const * aa = (u8 const *) a;
    u8 const * bb = (u8 const *) b;

    for (size_t i = 0; i < n; ++i) {
        if (aa[i] != bb[i]) {
            return (aa[i] < bb[i]) ? -1 : 1;
        }
    }
    return 0;
}
