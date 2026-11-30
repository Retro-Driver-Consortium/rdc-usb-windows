/*
 * test_m4gate.c - the host test of rdcu_m4gate.c: where interrupt mode 4
 * (msi4nt) may run, the system class from the platform answer and the
 * hosted resource-map exception (design record 0009,
 * section 13).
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

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_class();
    test_kernel();
    printf("test_m4gate: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
