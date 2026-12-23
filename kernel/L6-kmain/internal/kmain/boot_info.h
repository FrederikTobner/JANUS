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

#ifndef KMAIN_BOOT_INFO_H
#define KMAIN_BOOT_INFO_H

/// @file kmain/boot_info.h
/// @brief Read-only access to the boot context kernel_main() populated.
///
/// kmain is the only place that sees the boot context as a whole: it hands each
/// subsystem the slice it needs. Code that checks the wiring between those
/// slices, such as the ktest cases in kmain/tests/, reads it through here.

#include <boot/context.h>

/// @brief The boot context populated by boot_init() in kernel_main().
///
/// Valid once boot_init() has succeeded; before that its fields are zero.
/// Note that the memory map describes memory at boot: it is not updated as
/// the PMM hands out pages.
///
/// @return Pointer to the boot context, never NULL.
struct boot_context const * kmain_boot_context(void);

#endif /* KMAIN_BOOT_INFO_H */
