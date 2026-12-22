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

/// @file main.c
/// @brief JANUS Kernel Entry Point
///
/// Called from the assembly entry point after minimal hardware setup.
/// Populates the boot context via boot_init, then initializes subsystems
/// and enters the main loop.

#include <asm/cpu.h>
#include <boot/context.h>
#include <interrupts/init.h>
#include <janus/attributes.h>
#include <janus/config.h>
#include <janus/errno.h>
#include <janus/page.h>
#include <janus/types.h>
#include <kio/die.h>
#include <kio/output.h>
#include <kmain/boot_info.h>
#include <kmain/fault_test.h>
#include <kmain/output_sink.h>
#include <kmalloc/slab_allocator.h>
#include <memmap/memmap.h>
#include <mm/pmm.h>

#ifdef JANUS_ENABLE_KTEST
#include <ktest/ktest.h>
#endif

// Greeting message printed after booting has been completed and the console has been initialized
#define JANUS_HELLO_MESSAGE                  \
    "     _   _    _   _ _   _ ____  \n"     \
    "    | | / \\  | \\ | | | | / ___|\n"    \
    " _  | |/ _ \\ |  \\| | | | \\___ \\ \n" \
    "| |_| / ___ \\| |\\  | |_| |___) |\n"   \
    " \\___/_/   \\_\\_| \\_|\\___/|____/ \n"

/// Boot context populated by boot_init(). Static rather than on the boot stack:
/// it holds the full memory map (several KiB), and kmain_boot_context() hands it
/// out after kernel_main() has moved on to the ktest run.
static struct boot_context g_boot_context;

/// @brief Main kernel entry point (in C)
///
/// Called from the assembly entry point. At this point:
/// - Stack is configured
/// - CPU is in 64-bit long mode (x86_64) or EL1 (aarch64)
/// - Interrupts are disabled
/// - For Multiboot2: boot info has been stashed via boot_multiboot2_stash_bootinfo
///
/// Populates g_boot_context via boot_init, then passes the slices of it to
/// each subsystem initializer.
__noreturn void kernel_main(void)
{
    struct boot_context * const boot_context = &g_boot_context;
    if (boot_init(boot_context) != JANUS_OK) {
        kpanic("boot_init failed — cannot continue");
    }
    kmain_output_sink_init(boot_context);
    kprintf("%s\nVersion: %s\n\n", JANUS_HELLO_MESSAGE, JANUS_VERSION_STRING);
    if (UNLIKELY(boot_context->memmap.dropped != 0)) {
        kprintf("Warning: the memory map is incomplete, %u regions did not fit\n",
                (unsigned int) boot_context->memmap.dropped);
    }

    if (interrupts_init() != JANUS_OK) {
        kpanic("interrupts_init failed — cannot continue");
    }

#ifdef JANUS_TEST_FAULTS
    kmain_fault_test();
#endif
    error_t pmm_err = mm_pmm_init(&boot_context->memmap);
    if (pmm_err != JANUS_OK) {
        kpanic("mm_pmm_init failed: %d", pmm_err);
    }
    struct mm_pmm_stats pmm_stats;
    mm_pmm_get_stats(&pmm_stats);
    kprintf("Physical Memory Manager: %llu MiB free\n",
            (unsigned long long) (pmm_stats.free_pages * PAGE_SIZE / (1024ULL * 1024ULL)));

    kmalloc_register_page_source(mm_pmm_alloc_page, mm_pmm_free_page);
    error_t slab_allocator_err = kmalloc_init(boot_context->hhdm_offset);
    if (slab_allocator_err != JANUS_OK) {
        kpanic("kmalloc_init failed: %d", slab_allocator_err);
    }
    kprintf("Kernel heap allocator initialized\n");

#ifdef JANUS_ENABLE_KTEST
    ktest_run_all();
#else
    asm_cpu_halt_forever();
#endif
}

struct boot_context const * kmain_boot_context(void)
{
    return &g_boot_context;
}
