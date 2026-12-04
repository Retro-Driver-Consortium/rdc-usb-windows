/*
 * test_m4gate.c - the host test of rdcu_m4gate.c: where interrupt mode 4
 * (msi4nt) may run, the system class from the platform answer and the
 * hosted resource-map exception (design record 0009,
 * section 13), legacy reporter gate and claim sharing.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include "../wdm/rdcu_m4gate.h"
#include "test_harness.h"

/* The system class: every pair of the two facts. */
static void test_class(void)
{
    /* Not surely NT: 98 SE, ME, Windows 95 under WINWDM.386, or facts that
     * disagree. A 4 runs as 0 there, whatever the level says. */
    CHECK_EQ(RdcuM4SystemClass(0, 0), XHCI_MSG4_SYS_9X,
             "VMM or unsure, no WDM 6.0: the class of 98 SE and ME");
    CHECK_EQ(RdcuM4SystemClass(0, 1), XHCI_MSG4_SYS_9X,
             "VMM or unsure with WDM 6.0 answered: still not NT");
    /* NT: 2000 to XP x64, and NT 3.1 to 4.0 under WDMHOST.SYS, whatever
     * level they answer (1.10, or 1.0 when lowered). */
    CHECK_EQ(RdcuM4SystemClass(1, 0), XHCI_MSG4_SYS_NT5,
             "NT without WDM 6.0: msi4nt's class");
    CHECK_EQ(RdcuM4SystemClass(1, 1), XHCI_MSG4_SYS_NT6,
             "NT with WDM 6.0: Vista and later");
    CHECK_EQ(RdcuM4SystemClass(2, 0), XHCI_MSG4_SYS_NT5,
             "any non-zero is NT");
}

/* Every missing-name combination must retain the map check. */
static void test_kernel(void)
{
    ULONG major, found, names, hosted;

    for (major = 0; major < 16; major++) {
        for (found = 0; found < 2; found++) {
            for (names = 0; names < 8; names++) {
                hosted = (found && (major == 3 || major == 4) &&
                          names == 7) ? 1UL : 0UL;
                CHECK_EQ(RdcuM4Hosted(found, major, names), hosted,
                         "map exception requires version and all names");
            }
        }
    }
    CHECK_EQ(RdcuM4Hosted(1, 0xFFFFFFFFUL, 7), 0,
             "future major retains map check");
    CHECK_EQ(RdcuM4PinPrivate(0), 0, "default claim asserts no privacy");
    CHECK_EQ(RdcuM4PinPrivate(1), 1, "explicit borrow asserts privacy");
    CHECK_EQ(RdcuM4PinPrivate(2), 0, "invalid strategy asserts no privacy");
    CHECK_EQ(RdcuM4PinPrivate(0xFFFFFFFFUL), 0, "absent asserts no privacy");
}

/* Every hosted verdict crossed with each dispatch class and an unknown. */
static void test_legacy_report(void)
{
    static const ULONG classes[] = {
        XHCI_MSG4_SYS_9X, XHCI_MSG4_SYS_NT5, XHCI_MSG4_SYS_NT6, 0xFFFFFFFFUL
    };
    ULONG hosted, i, expose;

    for (hosted = 0; hosted < 2; hosted++) {
        for (i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
            expose = hosted && classes[i] == XHCI_MSG4_SYS_NT5;
            CHECK_EQ(RdcuM4ExposeLegacyReport(hosted, classes[i]), expose,
                     "legacy reporter requires hosted NT in the NT 5 class");
        }
    }
}

/* Every effective registry value, including the default and both bounds. */
static void test_claim_share(void)
{
    ULONG share;

    for (share = 0; share <= XHCI_MSG4_SHARE_MAX; share++) {
        CHECK_EQ(RdcuM4ClaimShare(1, share), 0,
                 "hosted claim is exclusive for every share value");
        CHECK_EQ(RdcuM4ClaimShare(0, share), share,
                 "other systems retain every share value");
    }
    CHECK_EQ(RdcuM4ClaimShare(2, 0xFFFFFFFFUL), 0,
             "any hosted verdict forces an exclusive claim");
    CHECK_EQ(RdcuM4ClaimShare(0, 0xFFFFFFFFUL), 0xFFFFFFFFUL,
             "unqualified claim leaves the input to the existing cap");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_class();
    test_kernel();
    test_legacy_report();
    test_claim_share();
    printf("test_m4gate: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
