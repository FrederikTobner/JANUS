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

/// @file asm/semihosting.h
/// @brief Public asm semihosting entry point.

#ifndef ASM_SEMIHOSTING_H
#define ASM_SEMIHOSTING_H

#include <asm/capabilities.h>

#if ASM_CAP_SEMIHOSTING
#include <arch/impl/asm/semihosting.h>
#include <janus/attributes.h>
#include <janus/types.h>

/// @brief Issue a semihosting call to the host (debugger or emulator).
///
/// Only safe when a semihosting host is attached (QEMU: `-semihosting-config
/// enable=on`); otherwise the trap instruction raises a CPU exception.
///
/// @param op    Semihosting operation number.
/// @param param Operation parameter, usually the address of a parameter block.
/// @return      The host's result.
static __always_inline u64 asm_semihosting_call(u64 op, u64 param)
{
    return arch_asm_semihosting_call(op, param);
}
#endif /* ASM_CAP_SEMIHOSTING */

#endif /* ASM_SEMIHOSTING_H */
