/*
 * rdcu_s5hb.c - whether the shutdown gives the xHCI controller back to its
 * firmware, the pure half (rdcu_s5hb.h; design record 0060, section 18).
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_s5hb.h"

/* IRQL: any; pure, no lock (rdcu_hcd_power.c calls it at PASSIVE_LEVEL,
 * the power gate held). */
ULONG RdcuS5HandBackWhy(ULONG vmm, ULONG system, ULONG started, ULONG d0,
                        ULONG gone, ULONG contained, ULONG kept, ULONG busy)
{
    /* Only the systems that return to MS-DOS; an unsure platform answer
     * keeps the shutdown as NT's (question 1584). */
    if (!vmm) {
        return RDCU_S5HB_NOT_VMM;
    }
    if (system != RDCU_S5HB_SYSTEM_SHUTDOWN) {
        return RDCU_S5HB_NOT_SHUTDOWN;
    }
    if (!started) {
        return RDCU_S5HB_NOT_STARTED;
    }
    /* A function already out of D0 decodes nothing: no register is
     * reached, and the controller stays as the bus left it. */
    if (!d0) {
        return RDCU_S5HB_NOT_D0;
    }
    if (gone) {
        return RDCU_S5HB_GONE;
    }
    if (contained) {
        return RDCU_S5HB_CONTAINED;
    }
    /* The core refuses the hand-back of a controller whose memory it keeps
     * (RDCU_E_FAILED); the stop is not made for it either. */
    if (kept) {
        return RDCU_S5HB_KEPT;
    }
    /* The stop's drain could wait for a thread made during S5. */
    if (busy) {
        return RDCU_S5HB_BUSY;
    }
    return RDCU_S5HB_YES;
}

/* IRQL: any; pure, no lock (hcdRelease calls it at PASSIVE_LEVEL). */
ULONG RdcuS5HandBackLate(ULONG now, ULONG since, ULONG seen)
{
    /* No arrival known: the deadline cannot be shown kept, so the side
     * that cannot meet rdc-winwdm's fence is taken. */
    if (!seen) {
        return 1;
    }
    return ((ULONG)(now - since) >= RDCU_S5HB_LATE_MS) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock (hcdSystemRequest calls it at or below
 * DISPATCH_LEVEL). */
ULONG RdcuS5NoDevice(ULONG vmm, ULONG system)
{
    return (vmm && system == RDCU_S5HB_SYSTEM_SHUTDOWN) ? 1UL : 0UL;
}
