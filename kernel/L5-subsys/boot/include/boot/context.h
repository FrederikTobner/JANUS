/*****************************************************************************
 * Copyright (C) 2025 by Frederik Tobner                                     *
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

#ifndef BOOT_CONTEXT_H
#define BOOT_CONTEXT_H

/// @file context.h
/// @brief Boot context — protocol-agnostic boot information
///
/// Provides boot protocol types and the boot_init() entry point.
/// struct boot_context is public (see "Structure Encapsulation" in
/// docs/03-conventions.md): consumers access its fields directly.

#include <display/display.h>
#include <janus/attributes.h>
#include <janus/types.h>
#include <memmap/memmap.h>

/// @brief Boot protocol identifier
enum boot_protocol {
    BOOT_PROTOCOL_UNKNOWN = 0,
    BOOT_PROTOCOL_MULTIBOOT2,
    BOOT_PROTOCOL_LIMINE,
};

/// @brief Boot context — populated once during init, immutable after
///
/// Contains all boot-protocol-derived information needed by the kernel.
/// Public struct: consumers access its fields directly.
struct boot_context {
    enum boot_protocol protocol;  ///< Which boot protocol was used
    u64 hhdm_offset;              ///< Higher Half Direct Map offset (0 for identity-mapped)
    phys_addr_t kernel_phys_base; ///< Kernel physical base address
    virt_addr_t kernel_virt_base; ///< Kernel virtual base address
    struct display_info display;  ///< Display config (check display.mode for availability)
    phys_addr_t kernel_phys_end;  ///< Physical end address of kernel image
    struct memmap memmap;         ///< Physical memory map (sanitized, kernel image reserved)
};

/// @brief Initialize boot context from the active boot protocol
///
/// Each protocol library (boot_limine, boot_multiboot2) provides its own
/// implementation of this symbol. Only one is linked per kernel binary.
/// The implementation must set every field unconditionally.
///
/// The memory map it returns is sanitized (memmap_sanitize(): sorted, no
/// overlaps), and the kernel image is marked in it as
/// MEMMAP_REGION_KERNEL_AND_MODULES, so consumers can trust its types.
///
/// @param boot_context Boot context to populate
/// @return JANUS_OK on success, or a negative JANUS_E* error code on failure
error_t boot_init(struct boot_context * boot_context);

#endif /* BOOT_CONTEXT_H */
