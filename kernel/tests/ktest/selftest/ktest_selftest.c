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

#include <ktest/ktest.h>

enum assert_kind {
    ASSERT_KIND_NULL,
    ASSERT_KIND_NOT_NULL,
    ASSERT_KIND_MEM_EQ,
    ASSERT_KIND_FAIL,
    ASSERT_KIND_COUNT,
};

// Each helper runs one assertion on a private context; its failure line on the serial log is expected noise.

static void assert_true_body(struct ktest_ctx * ktest_ctx, bool * reached, int value);

static void assert_eq_body(struct ktest_ctx * ktest_ctx, bool * reached, int lhs, int rhs);

static void assert_ne_body(struct ktest_ctx * ktest_ctx, bool * reached, int lhs, int rhs);

/// Returns 1, 2, 3, ... and counts how often it was called.
static int count_call(int * calls);

/// Both operands count their own calls; with offset 0 they are equal, otherwise not.
static void assert_eq_counting_body(struct ktest_ctx * ktest_ctx, int * lhs_calls, int * rhs_calls, int offset);

// Every EXPECT variant fails once and execution continues past all of them.
static void expect_all_failing_body(struct ktest_ctx * ktest_ctx, bool * reached);

// Every check passes; nothing is recorded.
static void all_passing_body(struct ktest_ctx * ktest_ctx);

// Runs one failing ASSERT of the given kind; it must return before *reached is set.
static void assert_kind_body(struct ktest_ctx * ktest_ctx, bool * reached, enum assert_kind kind);

static void many_failures_body(struct ktest_ctx * ktest_ctx, int count);

KTEST(selftest, passing_assert_keeps_context_clean)
{
    struct ktest_ctx ctx = {.failed = false};
    bool reached = false;
    assert_true_body(&ctx, &reached, 1);
    KTEST_ASSERT_FALSE(ctx.failed);
    KTEST_ASSERT_TRUE(reached);
}

KTEST(selftest, failing_assert_true_marks_context_and_returns)
{
    struct ktest_ctx ctx = {.failed = false};
    bool reached = false;
    assert_true_body(&ctx, &reached, 0);
    KTEST_ASSERT_TRUE(ctx.failed);
    KTEST_ASSERT_FALSE(reached);
}

KTEST(selftest, failing_assert_eq_marks_context_and_returns)
{
    struct ktest_ctx ctx = {.failed = false};
    bool reached = false;
    assert_eq_body(&ctx, &reached, 1, 2);
    KTEST_ASSERT_TRUE(ctx.failed);
    KTEST_ASSERT_FALSE(reached);
}

KTEST(selftest, failing_assert_ne_marks_context_and_returns)
{
    struct ktest_ctx ctx = {.failed = false};
    bool reached = false;
    assert_ne_body(&ctx, &reached, 3, 3);
    KTEST_ASSERT_TRUE(ctx.failed);
    KTEST_ASSERT_FALSE(reached);
}

KTEST(selftest, assert_eq_evaluates_each_operand_once)
{
    struct ktest_ctx ctx = {.failed = false};
    int lhs_calls = 0;
    int rhs_calls = 0;

    // Passing comparison.
    assert_eq_counting_body(&ctx, &lhs_calls, &rhs_calls, 0);
    KTEST_ASSERT_FALSE(ctx.failed);
    KTEST_ASSERT_EQ(lhs_calls, 1);
    KTEST_ASSERT_EQ(rhs_calls, 1);

    // Failing comparison: printing the values must not evaluate the operands again.
    lhs_calls = 0;
    rhs_calls = 0;
    assert_eq_counting_body(&ctx, &lhs_calls, &rhs_calls, 1);
    KTEST_ASSERT_TRUE(ctx.failed);
    KTEST_ASSERT_EQ(lhs_calls, 1);
    KTEST_ASSERT_EQ(rhs_calls, 1);
}

// Mostly a compile-time check: these operand kinds must compile without warnings.
KTEST(selftest, assert_eq_accepts_common_operand_types)
{
    u64 const page = 0x1000;
    s32 const error = -1;
    u8 const byte = 0xFF;
    int value = 0;
    int * const pointer = &value;
    int const * const const_pointer = &value;
    bool const flag = true;

    KTEST_ASSERT_EQ(page & 0xFFF, 0);
    KTEST_ASSERT_NE(page, 0);
    KTEST_ASSERT_EQ(error, -1);
    KTEST_ASSERT_EQ(byte, 255);
    KTEST_ASSERT_EQ((u64) byte, (page >> 4) - 1);
    KTEST_ASSERT_NE(pointer, NULL);
    KTEST_ASSERT_EQ(const_pointer, pointer);
    KTEST_ASSERT_EQ(flag, true);
}

KTEST(selftest, failing_expects_mark_context_and_continue)
{
    struct ktest_ctx ctx = {.failed = false};
    bool reached = false;
    expect_all_failing_body(&ctx, &reached);
    KTEST_EXPECT_TRUE(ctx.failed);
    KTEST_EXPECT_EQ(ctx.failures, 7U);
    KTEST_EXPECT_TRUE(reached);
}

KTEST(selftest, passing_checks_keep_context_clean)
{
    struct ktest_ctx ctx = {.failed = false};
    all_passing_body(&ctx);
    KTEST_EXPECT_FALSE(ctx.failed);
    KTEST_EXPECT_EQ(ctx.failures, 0U);
}

KTEST(selftest, failing_asserts_and_fail_return)
{
    for (int kind = 0; kind < ASSERT_KIND_COUNT; ++kind) {
        struct ktest_ctx ctx = {.failed = false};
        bool reached = false;
        assert_kind_body(&ctx, &reached, (enum assert_kind) kind);
        KTEST_EXPECT_TRUE(ctx.failed);
        KTEST_EXPECT_EQ(ctx.failures, 1U);
        KTEST_EXPECT_FALSE(reached);
    }
}

KTEST(selftest, failures_beyond_the_print_limit_still_count)
{
    struct ktest_ctx ctx = {.failed = false};
    many_failures_body(&ctx, KTEST_MAX_REPORTED_FAILURES + 5);
    KTEST_EXPECT_TRUE(ctx.failed);
    KTEST_EXPECT_EQ(ctx.failures, (u32) (KTEST_MAX_REPORTED_FAILURES + 5));
}

static void assert_true_body(struct ktest_ctx * ktest_ctx, bool * reached, int value)
{
    KTEST_ASSERT_TRUE(value);
    *reached = true;
}

static void assert_eq_body(struct ktest_ctx * ktest_ctx, bool * reached, int lhs, int rhs)
{
    KTEST_ASSERT_EQ(lhs, rhs);
    *reached = true;
}

static void assert_ne_body(struct ktest_ctx * ktest_ctx, bool * reached, int lhs, int rhs)
{
    KTEST_ASSERT_NE(lhs, rhs);
    *reached = true;
}

static int count_call(int * calls)
{
    return ++*calls;
}

static void assert_eq_counting_body(struct ktest_ctx * ktest_ctx, int * lhs_calls, int * rhs_calls, int offset)
{
    KTEST_ASSERT_EQ(count_call(lhs_calls), count_call(rhs_calls) + offset);
}

// One statement block and branch per check macro, hence the NOLINT.
// NOLINTNEXTLINE(readability-function-size,readability-function-cognitive-complexity)
static void expect_all_failing_body(struct ktest_ctx * ktest_ctx, bool * reached)
{
    int value = 0;
    int * const pointer = &value;
    int * const null_pointer = NULL;

    KTEST_EXPECT_TRUE(value == 1);
    KTEST_EXPECT_FALSE(value == 0);
    KTEST_EXPECT_EQ(value, 1);
    KTEST_EXPECT_NE(value, 0);
    KTEST_EXPECT_NULL(pointer);
    KTEST_EXPECT_NOT_NULL(null_pointer);
    KTEST_EXPECT_MEM_EQ("abc", "abd", 3);
    *reached = true;
}

// One statement block and branch per check macro, hence the NOLINT.
// NOLINTNEXTLINE(readability-function-size,readability-function-cognitive-complexity)
static void all_passing_body(struct ktest_ctx * ktest_ctx)
{
    int value = 0;
    int * const pointer = &value;
    int * const null_pointer = NULL;

    KTEST_EXPECT_TRUE(value == 0);
    KTEST_EXPECT_FALSE(value == 1);
    KTEST_EXPECT_EQ(value, 0);
    KTEST_EXPECT_NE(value, 1);
    KTEST_EXPECT_NULL(null_pointer);
    KTEST_EXPECT_NOT_NULL(pointer);
    KTEST_EXPECT_MEM_EQ("abc", "abc", 3);
    KTEST_ASSERT_NULL(null_pointer);
    KTEST_ASSERT_NOT_NULL(pointer);
    KTEST_ASSERT_MEM_EQ("abc", "abc", 3);
}

static void assert_kind_body(struct ktest_ctx * ktest_ctx, bool * reached, enum assert_kind kind)
{
    int value = 0;
    int * const pointer = &value;
    int * const null_pointer = NULL;

    switch (kind) {
    case ASSERT_KIND_NULL:
        KTEST_ASSERT_NULL(pointer);
        break;
    case ASSERT_KIND_NOT_NULL:
        KTEST_ASSERT_NOT_NULL(null_pointer);
        break;
    case ASSERT_KIND_MEM_EQ:
        KTEST_ASSERT_MEM_EQ("abc", "abd", 3);
        break;
    case ASSERT_KIND_FAIL:
    default:
        KTEST_FAIL("deliberate failure %d", (int) kind);
    }
    *reached = true;
}

static void many_failures_body(struct ktest_ctx * ktest_ctx, int count)
{
    for (int i = 0; i < count; ++i) {
        KTEST_EXPECT_EQ(i, -1);
    }
}
