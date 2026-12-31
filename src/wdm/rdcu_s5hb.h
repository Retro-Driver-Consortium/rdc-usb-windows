/*
 * rdcu_s5hb.h - whether the shutdown gives the xHCI controller back to its
 * firmware, the pure half (design record 0060, section 18; questions 1750
 * to 1755).
 *
 * Where the platform is VMM (Windows 95 under rdc-winwdm, 98 SE and ME),
 * the systems that return to MS-DOS, the shutdown's suspend with the
 * function still in D0 is followed by the stop, the release and
 * RdcuCtlBiosReturn (rdcu_hcd_ctl.c, HcdCtlShutHandBack). The first rule
 * says whether: 0 to give the controller back, otherwise the first reason
 * it is not, in the order below. Each reason is the shut.handback note's
 * low byte (rdcu_hcd_power.c, hcdShutWhy). The second says whether the
 * hand-back, reached after the stop, is too late to begin: past
 * RDCU_S5HB_LATE_MS after the shutdown's system IRP reached this driver,
 * rdc-winwdm may have given its stack up and may fence the controller at
 * Windows 95's exit (design record 0060, section 18.5).
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_S5HB_H
#define RDCU_S5HB_H

#include "xhci_types.h"

/* SYSTEM_POWER_STATE's PowerSystemShutdown; rdcu_hcd_power.c checks the
 * two agree. */
#define RDCU_S5HB_SYSTEM_SHUTDOWN   6UL

/* RdcuS5HandBackWhy's answers, in the order they are asked. */
#define RDCU_S5HB_YES               0UL /* give it back */
#define RDCU_S5HB_NOT_VMM           1UL /* NT, 2000 and later, or unsure */
#define RDCU_S5HB_NOT_SHUTDOWN      2UL /* a sleep, or working */
#define RDCU_S5HB_NOT_STARTED       3UL /* no lifetime, or no BAR mapped */
#define RDCU_S5HB_NOT_D0            4UL /* the registers not reached */
#define RDCU_S5HB_GONE              5UL /* told gone */
#define RDCU_S5HB_CONTAINED         6UL /* the window does not decode */
#define RDCU_S5HB_KEPT              7UL /* the controller's memory kept */
#define RDCU_S5HB_BUSY              8UL /* a completion waiting, or a
                                         * worker being made */

/* The hand-back's deadline after the shutdown's system IRP arrived:
 * rdc-winwdm's own bound for one stack's S5. */
#define RDCU_S5HB_LATE_MS           10000UL

/* `vmm` 1 when RdcuPlatIsVmm answers so; `system` the SYSTEM_POWER_STATE
 * the suspend serves; `started` 1 for a started lifetime with its BAR
 * mapped; `d0` 1 while the function is in D0 (the extension's state before
 * this IRP sets it); `gone` 1 when the cancel word says gone; `contained`
 * 1 when the tolerance found the window unreadable; `kept` 1 when the
 * core's memory is pinned; `busy` 1 when the completion pool has a claimed
 * IRP waiting or a worker being made (HcdSuspDoneShutBar answered 0).
 * Every flag is read as zero or not. IRQL: any; pure, no lock. */
ULONG RdcuS5HandBackWhy(ULONG vmm, ULONG system, ULONG started, ULONG d0,
                        ULONG gone, ULONG contained, ULONG kept, ULONG busy);

/* 1 when the hand-back is not to be begun: `seen` 0 (no arrival of the
 * shutdown's system IRP recorded), or `now` (RdcuSvcClockMs) at least
 * RDCU_S5HB_LATE_MS past `since`, the clock's value at that arrival,
 * counted modulo 2^32 so that a wrap between them is no error. IRQL: any;
 * pure, no lock. */
ULONG RdcuS5HandBackLate(ULONG now, ULONG since, ULONG seen);

/* 1 when the shutdown asks for no device power request: the platform is VMM
 * and the system request is the shutdown's. On 98 SE the completion of a
 * device D3 asked for with PoRequestPowerIrp makes Windows' PCI driver
 * write 0 to every address register of the function and set D3hot, whether
 * the request was passed down or not (read in a guest, issue 0129). MS-DOS
 * mode and the Windows start after it come without a pass of the firmware,
 * and a controller that is reset at its return to D0 then has no resources
 * at all (Code 29). Windows' own USB drivers leave theirs in D0 there.
 * rdcuehci.sys has the same rule, RdcuEhciShutNoDevice. IRQL: any; pure, no
 * lock. */
ULONG RdcuS5NoDevice(ULONG vmm, ULONG system);

#endif /* RDCU_S5HB_H */
