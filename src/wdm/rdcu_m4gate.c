/*
 * rdcu_m4gate.c - where interrupt mode 4 may run, the pure half
 * (rdcu_m4gate.h; design record 0009, section 13).
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_m4gate.h"

/* IRQL: any; pure, no lock (HcdMsg4SystemClass calls it at
 * PASSIVE_LEVEL). */
ULONG RdcuM4SystemClass(ULONG nt, ULONG wdm60)
{
    /* Not surely NT: VMM's class, where mode 4 has no path and a 4 runs
     * as 0; an unsure answer takes the path that cannot program a
     * message. */
    if (!nt) {
        return XHCI_MSG4_SYS_9X;
    }
    return wdm60 ? XHCI_MSG4_SYS_NT6 : XHCI_MSG4_SYS_NT5;
}

/* IRQL: any; pure, no lock. */
ULONG RdcuM4Hosted(ULONG found, ULONG major, ULONG names)
{
    return (found && (major == 3 || major == 4) &&
            names == RDCU_M4_NAMES_ALL) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock. Only hosted NT needs the legacy fallback. */
ULONG RdcuM4ExposeLegacyReport(ULONG hosted, ULONG systemClass)
{
    return (hosted && systemClass == XHCI_MSG4_SYS_NT5) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock. The one-CPU PIC rejects shared claims. */
ULONG RdcuM4ClaimShare(ULONG hosted, ULONG share)
{
    return hosted ? 0UL : share;
}

/* IRQL: any; pure, no lock. The resource's sharing flag is no evidence. */
ULONG RdcuM4PinPrivate(ULONG strategy)
{
    return strategy == XHCI_MSG4_STRATEGY_BORROW ? 1UL : 0UL;
}
