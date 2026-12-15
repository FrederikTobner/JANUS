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

/// @file arch/impl/asm/semihosting.h
/// @brief AArch64 semihosting trap.
///
/// Raw inline-assembly wrapper for the A64 semihosting instruction.
/// This is the only permitted site for __asm__ volatile on AArch64 for semihosting.

#ifndef AARCH64_IMPL_ASM_SEMIHOSTING_H
#define AARCH64_IMPL_ASM_SEMIHOSTING_H

#include <janus/attributes.h>
#include <janus/types.h>

/// @brief Issue a semihosting call (Arm semihosting specification, A64: HLT #0xF000).
///
/// The operation number goes in X0 and the parameter (usually the address of a
/// parameter block) in X1; the result comes back in X0. Without a semihosting
/// host the instruction raises an exception instead.
///
/// @param op    Semihosting operation number.
/// @param param Operation parameter.
/// @return      The value the host returns in X0.
static __always_inline u64 arch_asm_semihosting_call(u64 op, u64 param)
{
    register u64 x0 __asm__("x0") = op;
    register u64 x1 __asm__("x1") = param;
    __asm__ volatile("hlt #0xf000" : "+r"(x0) : "r"(x1) : "memory");
    return x0;
}

#endif /* AARCH64_IMPL_ASM_SEMIHOSTING_H */
