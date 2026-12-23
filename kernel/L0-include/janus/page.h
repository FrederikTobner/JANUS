/*****************************************************************************
 * Copyright (C) 2025 by Frederik Tobner                                     *
 *                                                                           *
 * This file is part of JANUS                                                *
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

#ifndef JANUS_PAGE_H
#define JANUS_PAGE_H

#ifndef JANUS_KERNEL
#error "This header is designed to be used in the JANUS kernel code only. Do not include it from any user-space code!"
#endif

/// @file page.h
/// @brief Page size and page alignment helpers.
///
/// The one definition of the kernel's page size. Every architecture JANUS
/// supports uses 4 KiB pages (x86_64 always, aarch64 with the 4 KiB
/// translation granule), so the value is global; code that depends on it
/// in hardware terms (the page table code) checks that with STATIC_ASSERT.
///
/// The assembly entry code (L7-entry) cannot include this header and
/// spells the size out itself.

/// log2 of the page size.
#define PAGE_SHIFT            12

/// Page size in bytes, as an unsigned 64-bit constant.
#define PAGE_SIZE             (1UL << PAGE_SHIFT)

/// Mask that clears the offset within a page.
#define PAGE_MASK             (~(PAGE_SIZE - 1))

/// Round @p addr down to the start of its page.
#define PAGE_ALIGN_DOWN(addr) ((addr) & PAGE_MASK)

/// Round @p addr up to the next page boundary (unchanged if already aligned).
#define PAGE_ALIGN_UP(addr)   (((addr) + PAGE_SIZE - 1) & PAGE_MASK)

/// Whether @p addr is page-aligned.
#define PAGE_IS_ALIGNED(addr) (((addr) & (PAGE_SIZE - 1)) == 0)

#endif /* JANUS_PAGE_H */
