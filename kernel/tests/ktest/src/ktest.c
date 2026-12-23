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

#include <janus/va_arg.h>
#include <kio/output.h>
#include <ktest/ktest.h>

extern struct ktest_case const __start_ktests[];
extern struct ktest_case const __stop_ktests[];

/// Mark @p ctx as failed and count the failure.
/// @return Whether this failure is printed (see KTEST_MAX_REPORTED_FAILURES).
static bool ktest_record_failure(struct ktest_ctx * ctx);

/// Record a failure and print its location line.
/// @return Whether the failure is printed, so its details should follow.
static bool ktest_report(struct ktest_ctx * ctx, char const * file, int line, char const * expr);

/// Whether @p text is `NULL` or an integer literal such as `0`, `-1`, `0x1000` or
/// `4096UL`, whose value the check line already shows.
static bool ktest_is_literal(char const * text);

/// Print one operand as `<expr> == <decimal> (<hex>)`, or `<expr> == <hex>` for a pointer.
static void ktest_print_value(struct ktest_value const * value);

void ktest_fail_impl(struct ktest_ctx * ctx, char const * file, int line, char const * expr)
{
    (void) ktest_report(ctx, file, line, expr);
}

void ktest_fail_message_impl(struct ktest_ctx * ctx, char const * file, int line, char const * fmt, ...)
{
    if (!ktest_record_failure(ctx)) {
        return;
    }
    kprintf("    %s:%d: FAIL: ", file, line);
    va_list args;
    va_start(args, fmt);
    vkprintf(fmt, args);
    va_end(args);
    kprintf("\n");
}

bool ktest_mem_eq_impl(
    struct ktest_ctx * ctx, char const * file, int line, char const * expr, void const * a, void const * b, u64 size)
{
    u8 const * const bytes_a = a;
    u8 const * const bytes_b = b;
    u64 differing = 0;
    u64 first = 0;
    for (u64 i = 0; i < size; ++i) {
        if (bytes_a[i] != bytes_b[i]) {
            if (differing == 0) {
                first = i;
            }
            ++differing;
        }
    }
    if (differing == 0) {
        return true;
    }
    if (ktest_report(ctx, file, line, expr)) {
        kprintf("      %llu of %llu bytes differ, first at offset %llu: 0x%02x vs 0x%02x\n",
                (unsigned long long) differing,
                (unsigned long long) size,
                (unsigned long long) first,
                (unsigned int) bytes_a[first],
                (unsigned int) bytes_b[first]);
    }
    return false;
}

void ktest_fail_compare_impl(struct ktest_ctx * ctx,
                             char const * file,
                             int line,
                             char const * expr,
                             struct ktest_value lhs,
                             struct ktest_value rhs)
{
    if (ktest_report(ctx, file, line, expr)) {
        ktest_print_value(&lhs);
        ktest_print_value(&rhs);
    }
}

__noreturn void ktest_run_all(void)
{
    u64 total = 0;
    u64 passed = 0;
    u64 failed = 0;

    kprintf("\n==== ktest ====\n");
    for (struct ktest_case const * current = __start_ktests; current < __stop_ktests; ++current) {
        struct ktest_ctx ctx = {.failed = false, .failures = 0};
        kprintf("[ RUN  ] %s.%s\n", current->suite, current->name);
        current->fn(&ctx);
        ++total;

        if (ctx.failed) {
            ++failed;
            // The host scripts read only the name after the marker; the count is for people.
            kprintf("[ FAIL ] %s.%s (%u failed %s)\n",
                    current->suite,
                    current->name,
                    ctx.failures,
                    ctx.failures == 1 ? "check" : "checks");
        } else {
            ++passed;
            kprintf("[  OK  ] %s.%s\n", current->suite, current->name);
        }
    }

    kprintf("\nKTEST SUMMARY: %llu run, %llu passed, %llu failed\n",
            (unsigned long long) total,
            (unsigned long long) passed,
            (unsigned long long) failed);

    if (total == 0) {
        kprintf("KTEST: FAIL no tests registered\n");
        ktest_exit(false);
    }

    if (failed == 0) {
        kprintf("KTEST: PASS\n");
        ktest_exit(true);
    }

    kprintf("KTEST: FAIL %llu\n", (unsigned long long) failed);
    ktest_exit(false);
}

static bool ktest_record_failure(struct ktest_ctx * ctx)
{
    ctx->failed = true;
    ++ctx->failures;
    if (ctx->failures == KTEST_MAX_REPORTED_FAILURES + 1) {
        kprintf("    (more failures in this case are counted but not printed)\n");
    }
    return ctx->failures <= KTEST_MAX_REPORTED_FAILURES;
}

static bool ktest_report(struct ktest_ctx * ctx, char const * file, int line, char const * expr)
{
    if (!ktest_record_failure(ctx)) {
        return false;
    }
    kprintf("    %s:%d: %s\n", file, line, expr);
    return true;
}

static bool ktest_is_literal(char const * text)
{
    if (text[0] == 'N' && text[1] == 'U' && text[2] == 'L' && text[3] == 'L' && text[4] == '\0') {
        return true;
    }
    if (*text == '-') {
        ++text;
    }
    if (*text < '0' || *text > '9') {
        return false;
    }
    for (; *text != '\0'; ++text) {
        char const c = *text;
        bool const digit = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        bool const marker = c == 'x' || c == 'X' || c == 'u' || c == 'U' || c == 'l' || c == 'L';
        if (!digit && !marker) {
            return false;
        }
    }
    return true;
}

static void ktest_print_value(struct ktest_value const * value)
{
    if (ktest_is_literal(value->expr)) {
        return;
    }
    // Hex in the operand's own width, so an s32 of -1 reads 0xffffffff.
    u64 const mask = value->size >= sizeof(u64) ? ~(u64) 0 : ((u64) 1 << (value->size * 8U)) - 1;
    unsigned long long const hex = value->bits & mask;
    if (value->is_pointer) {
        kprintf("      %s == 0x%llx\n", value->expr, hex);
    } else if (value->is_signed) {
        kprintf("      %s == %lld (0x%llx)\n", value->expr, (long long) (s64) value->bits, hex);
    } else {
        kprintf("      %s == %llu (0x%llx)\n", value->expr, (unsigned long long) value->bits, hex);
    }
}
