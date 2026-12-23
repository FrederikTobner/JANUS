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

#include <asm/capabilities.h>
#include <asm/cpu.h>
#include <asm/io.h>
#include <asm/semihosting.h>
#include <janus/attributes.h>
#include <janus/types.h>
#include <ktest/ktest.h>

// QEMU's exit status for each verdict, the same on every architecture. The host
// runner checks it against the verdict line (EXIT_PASS / EXIT_FAIL in
// kernel/tests/ktest/ktest_log.lua). Both are odd because isa-debug-exit can
// only produce odd statuses.
#define KTEST_EXIT_STATUS_PASS 33
#define KTEST_EXIT_STATUS_FAIL 35

/// @brief Ask QEMU to exit with @p status through this architecture's exit device.
///
/// Returns if there is no exit device: no such device on this architecture,
/// QEMU started without it, or not running under QEMU.
static void ktest_qemu_exit(u32 status);

__noreturn void ktest_exit(bool passed)
{
    ktest_qemu_exit(passed ? KTEST_EXIT_STATUS_PASS : KTEST_EXIT_STATUS_FAIL);

    // Still running: QEMU was started without the exit device (x86), or this is
    // not QEMU. Stop here; the verdict line is already on the serial port.
#if ASM_CAP_IDLE_WAIT_INTERRUPT && ASM_CAP_LOCAL_IRQ_CONTROL
    asm_cpu_halt_forever();
#else
    for (;;) {
    }
#endif
}

#if ASM_CAP_PORT_IO

// x86: -device isa-debug-exit,iobase=0xf4,iosize=0x04. QEMU exits with
// (value << 1) | 1, so the value written is the status shifted right by one.
#define KTEST_DEBUG_EXIT_PORT 0xF4

STATIC_ASSERT((KTEST_EXIT_STATUS_PASS & 1) == 1 && (KTEST_EXIT_STATUS_FAIL & 1) == 1,
              "isa-debug-exit can only produce odd exit statuses");

static void ktest_qemu_exit(u32 status)
{
    asm_io_outb(KTEST_DEBUG_EXIT_PORT, (u8) (status >> 1));
}

#elif ASM_CAP_SEMIHOSTING

// AArch64: -semihosting-config enable=on. SYS_EXIT takes a two-word block
// {reason, subcode}; for ADP_Stopped_ApplicationExit QEMU exits with subcode.
#define KTEST_SEMIHOSTING_SYS_EXIT                     0x18
#define KTEST_SEMIHOSTING_ADP_STOPPED_APPLICATION_EXIT 0x20026

static void ktest_qemu_exit(u32 status)
{
    u64 const block[2] = {KTEST_SEMIHOSTING_ADP_STOPPED_APPLICATION_EXIT, status};
    asm_semihosting_call(KTEST_SEMIHOSTING_SYS_EXIT, (u64) (uintptr_t) block);
}

#else

static void ktest_qemu_exit(u32 status)
{
    (void) status;
}

#endif
