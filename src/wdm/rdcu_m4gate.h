/*
 * rdcu_m4gate.h - where interrupt mode 4 (msi4nt, design record 0009) may
 * run, the pure half: the two gates for rdc-winwdm
 * (design record 0009, section 13).
 *
 *   - The system class (HcdMsg4SystemClass, rdcu_hcd_msg4.c): from the
 *     platform answer (rdcuplat.h, design record 0025), not from the WDM
 *     level. A kernel that is not surely NT's (98 SE and ME, Windows 95
 *     under WINWDM.386, or facts that disagree) is the class of 98 SE and
 *     ME, where a 4 runs as 0: no message path, the line or the automatic
 *     choice.
 *   - The library decides whether a kernel is supported. The separate
 *     hosted qualification controls the unavailable NT 5 PnP map
 *     exception (design record 0009, section 13.1) and the legacy
 *     resource reporter and exclusive claim for strategy 0.
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_M4GATE_H
#define RDCU_M4GATE_H

#include "rdcu_msg4.h"

/* Resolved standard names, in msg4.kernel bits 16 to 18. */
#define RDCU_M4_NAME_AFFINITY      1UL
#define RDCU_M4_NAME_ACTIVE        2UL
#define RDCU_M4_NAME_PROCESSOR     4UL
#define RDCU_M4_NAMES_ALL          7UL

/* XHCI_MSG4_SYS_*: `nt` is 1 when the kernel is surely NT's
 * (RdcuPlatIsNt), `wdm60` 1 when WDM 6.0 is answered. IRQL: any; pure, no
 * lock. */
ULONG RdcuM4SystemClass(ULONG nt, ULONG wdm60);

/* Hosted qualification: version found, major 3/4 and all three standard
 * names resolved. IRQL: any; pure, no lock. */
ULONG RdcuM4Hosted(ULONG found, ULONG major, ULONG names);

/* Legacy reporter exposure within the NT 5 dispatch class.
 * IRQL: any; pure, no lock. */
ULONG RdcuM4ExposeLegacyReport(ULONG hosted, ULONG systemClass);

/* Effective claim sharing for qualified hosted NT (record 0231, section 6).
 * IRQL: any; pure, no lock. */
ULONG RdcuM4ClaimShare(ULONG hosted, ULONG share);

/* Only explicit strategy 1 asserts privacy; IRQL: any, pure, no lock. */
ULONG RdcuM4PinPrivate(ULONG strategy);

#endif
