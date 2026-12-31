/*
 * test_s5hb.c - the host test of rdcu_s5hb.c: whether the shutdown gives
 * the xHCI controller back to its firmware (design record 0060, section
 * 18; questions 1750 to 1755).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include "../wdm/rdcu_s5hb.h"
#include "test_harness.h"

#define S5 RDCU_S5HB_SYSTEM_SHUTDOWN

/* Every fact that allows it held: the one answer that gives it back. */
static void test_yes(void)
{
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 0, 0, 0, 0), RDCU_S5HB_YES,
             "VMM, S5, started, in D0, none of the refusals: given back");
    CHECK_EQ(RdcuS5HandBackWhy(2, S5, 7, 0x80000000UL, 0, 0, 0, 0),
             RDCU_S5HB_YES, "any non-zero flag is held");
    CHECK(RDCU_S5HB_YES == 0, "the answer that gives it back is 0");
    CHECK(RDCU_S5HB_SYSTEM_SHUTDOWN == 6,
          "PowerSystemShutdown's value");
}

/* Each refusal alone. */
static void test_alone(void)
{
    CHECK_EQ(RdcuS5HandBackWhy(0, S5, 1, 1, 0, 0, 0, 0), RDCU_S5HB_NOT_VMM,
             "NT, 2000 and later, or an unsure platform: not VMM");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 0, 1, 0, 0, 0, 0),
             RDCU_S5HB_NOT_STARTED, "no started lifetime");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 0, 0, 0, 0, 0), RDCU_S5HB_NOT_D0,
             "the function already out of D0");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 1, 0, 0, 0), RDCU_S5HB_GONE,
             "told gone");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 0, 1, 0, 0), RDCU_S5HB_CONTAINED,
             "the window does not decode");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 0, 0, 1, 0), RDCU_S5HB_KEPT,
             "the core's memory kept");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 0, 0, 0, 1), RDCU_S5HB_BUSY,
             "a completion waiting or a worker being made");
}

/* Every system state from working to shutdown, and past it: only S5
 * gives it back. */
static void test_states(void)
{
    ULONG s;

    for (s = 0; s <= 8; s++) {
        CHECK_EQ(RdcuS5HandBackWhy(1, s, 1, 1, 0, 0, 0, 0),
                 (s == 6) ? RDCU_S5HB_YES : RDCU_S5HB_NOT_SHUTDOWN,
                 "each system state: S5 alone");
    }
    CHECK_EQ(RdcuS5HandBackWhy(1, 5, 1, 1, 0, 0, 0, 0),
             RDCU_S5HB_NOT_SHUTDOWN, "S4 (hibernate, 5) keeps its suspend");
    CHECK_EQ(RdcuS5HandBackWhy(1, 0xFFFFFFFFUL, 1, 1, 0, 0, 0, 0),
             RDCU_S5HB_NOT_SHUTDOWN, "no state above S5 is taken for it");
}

/* The order: every pair of facts, the first refusal in the rule's order
 * answers. */
static void test_order(void)
{
    ULONG bits;
    ULONG want;
    ULONG got;
    ULONG vmm, sys, started, d0, gone, contained, kept, busy;

    /* Eight facts, each held or not: 256 cases; a fact is "bad" when its
     * bit is set. */
    for (bits = 0; bits < 256; bits++) {
        vmm = (bits & 1) ? 0 : 1;
        sys = (bits & 2) ? 3 : S5;
        started = (bits & 4) ? 0 : 1;
        d0 = (bits & 8) ? 0 : 1;
        gone = (bits & 16) ? 1 : 0;
        contained = (bits & 32) ? 1 : 0;
        kept = (bits & 64) ? 1 : 0;
        busy = (bits & 128) ? 1 : 0;
        if (bits & 1) {
            want = RDCU_S5HB_NOT_VMM;
        } else if (bits & 2) {
            want = RDCU_S5HB_NOT_SHUTDOWN;
        } else if (bits & 4) {
            want = RDCU_S5HB_NOT_STARTED;
        } else if (bits & 8) {
            want = RDCU_S5HB_NOT_D0;
        } else if (bits & 16) {
            want = RDCU_S5HB_GONE;
        } else if (bits & 32) {
            want = RDCU_S5HB_CONTAINED;
        } else if (bits & 64) {
            want = RDCU_S5HB_KEPT;
        } else if (bits & 128) {
            want = RDCU_S5HB_BUSY;
        } else {
            want = RDCU_S5HB_YES;
        }
        got = RdcuS5HandBackWhy(vmm, sys, started, d0, gone, contained,
                                kept, busy);
        CHECK_EQ(got, want, "every combination: the first refusal answers");
    }
    /* Named pairs, for the readings. */
    CHECK_EQ(RdcuS5HandBackWhy(0, 3, 0, 0, 1, 1, 1, 0), RDCU_S5HB_NOT_VMM,
             "on NT nothing else is asked");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 0, 1, 0, 0, 0), RDCU_S5HB_NOT_D0,
             "out of D0 before gone");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 1, 1, 0, 0), RDCU_S5HB_GONE,
             "gone before contained");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 0, 1, 1, 0), RDCU_S5HB_CONTAINED,
             "contained before kept");
    CHECK_EQ(RdcuS5HandBackWhy(1, S5, 1, 1, 0, 0, 1, 1), RDCU_S5HB_KEPT,
             "kept before busy");
}

/* The reasons are distinct, each fits the note's low byte. */
static void test_values(void)
{
    ULONG v[9];
    ULONG i;
    ULONG j;

    v[0] = RDCU_S5HB_YES;
    v[1] = RDCU_S5HB_NOT_VMM;
    v[2] = RDCU_S5HB_NOT_SHUTDOWN;
    v[3] = RDCU_S5HB_NOT_STARTED;
    v[4] = RDCU_S5HB_NOT_D0;
    v[5] = RDCU_S5HB_GONE;
    v[6] = RDCU_S5HB_CONTAINED;
    v[7] = RDCU_S5HB_KEPT;
    v[8] = RDCU_S5HB_BUSY;
    for (i = 0; i < 9; i++) {
        CHECK(v[i] <= 0xFFUL, "each reason fits the note's low byte");
        for (j = i + 1; j < 9; j++) {
            CHECK(v[i] != v[j], "each reason distinct");
        }
    }
}

/* The deadline after the shutdown's system IRP arrived. */
static void test_late(void)
{
    ULONG t;

    CHECK(RDCU_S5HB_LATE_MS == 10000UL, "rdc-winwdm's bound for one stack");
    CHECK_EQ(RdcuS5HandBackLate(5000, 5000, 1), 0, "at once: in time");
    CHECK_EQ(RdcuS5HandBackLate(14999, 5000, 1), 0, "9.999 s: in time");
    CHECK_EQ(RdcuS5HandBackLate(15000, 5000, 1), 1, "10 s: late");
    CHECK_EQ(RdcuS5HandBackLate(15001, 5000, 1), 1, "past 10 s: late");
    CHECK_EQ(RdcuS5HandBackLate(5000, 5000, 0), 1,
             "no arrival recorded: late, whatever the clock");
    CHECK_EQ(RdcuS5HandBackLate(0, 0, 0), 1, "no arrival at time 0: late");
    /* The clock wraps between the arrival and now. */
    CHECK_EQ(RdcuS5HandBackLate(100, 0xFFFFFF00UL, 1), 0,
             "356 ms across the wrap: in time");
    CHECK_EQ(RdcuS5HandBackLate(10000, 0xFFFFFF00UL, 1), 1,
             "10.256 s across the wrap: late");
    CHECK_EQ(RdcuS5HandBackLate(9999 - 256, 0xFFFFFF00UL, 1), 0,
             "9.999 s across the wrap: in time");
    CHECK_EQ(RdcuS5HandBackLate(10000 - 256, 0xFFFFFF00UL, 1), 1,
             "exactly 10 s across the wrap: late");
    /* A clock read behind the arrival is a wrap of almost 2^32 ms: late. */
    CHECK_EQ(RdcuS5HandBackLate(4999, 5000, 1), 1,
             "now one ms before the arrival: taken as a wrap, late");
    for (t = 0; t < 20000; t += 500) {
        CHECK_EQ(RdcuS5HandBackLate(1000 + t, 1000, 1),
                 (t >= 10000) ? 1UL : 0UL, "each half second from 0 to 20 s");
    }
    CHECK_EQ(RdcuS5HandBackLate(5000, 5000, 7), 0, "any non-zero seen");
}

/* No device request at the shutdown of a VMM system alone. */
static void test_no_device(void)
{
    ULONG system;

    CHECK_EQ(RdcuS5NoDevice(1, S5), 1UL, "VMM, S5: none asked for");
    CHECK_EQ(RdcuS5NoDevice(0x80000000UL, S5), 1UL,
             "any non-zero flag is held");
    for (system = 0; system <= 9; system++) {
        CHECK_EQ(RdcuS5NoDevice(0, system), 0UL, "NT: asked for as before");
        if (system != S5) {
            CHECK_EQ(RdcuS5NoDevice(1, system), 0UL,
                     "VMM, a sleep or a wake: asked for as before");
        }
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_no_device();
    test_yes();
    test_alone();
    test_states();
    test_order();
    test_values();
    test_late();
    printf("test_s5hb: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
