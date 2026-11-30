/*
 * rdcu_coexk.h - the kernel half of the start's check beside WINUSB's NT
 * driver (rdcu_coex.h; design record 0061, section 7 and step 5). Shared
 * by rdcuxhci.sys and rdcuehci.sys, each of which logs the verdict in its
 * own log and fails the start when RdcuCoexTakes says 0.
 *
 * Include after the kit's ntddk.h.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef RDCU_COEXK_H
#define RDCU_COEXK_H

#include "rdcu_coex.h"

/* The verdict for one controller's start (RdcuCoexVerdict): `nt` 1 when
 * the kernel is surely NT's (RdcuPlatIsNt). On the systems asked, the
 * version is read from the registry and \Device\WinUsbDev opened, then
 * \Device\UsbNtDev when the first is not there; each file object an open
 * gives is let go before the return. *status is the status of the open
 * that decided (0 when nothing was opened or neither name was there).
 * Asks again at every call, so a WINUSB loaded after an earlier start is
 * seen at the next. IRQL: PASSIVE_LEVEL (the registry, the I/O manager's
 * open and the close it sends); no lock held. */
ULONG RdcuCoexLook(ULONG nt, NTSTATUS *status);

/* The system's major version from CurrentVersion, as RdcuCoexLook reads
 * it: 1 with *major set when read, else 0 and *major 0. For a caller that
 * needs the version alone (rdcucm.sys, design record 0066, section 5.1).
 * IRQL: PASSIVE_LEVEL (the registry); no lock held. */
unsigned int RdcuCoexNtMajor(unsigned long *major);

#endif
