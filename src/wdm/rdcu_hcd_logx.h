/*
 * rdcu_hcd_logx.h - IOCTL_RDCU_LOGX on the controller FDO, the log's
 * combined export (rdcu_hcd_logx.c; rdculogx.h; design record 0064,
 * section 4.1), for rdcu_hcd_door.c's dispatch.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_HCD_LOGX_H
#define RDCU_HCD_LOGX_H

#include "rdcu_hcd.h"
#include "rdculogx.h"

/* The request on the controller FDO: buf the system buffer, inLen and
 * outLen its input and output lengths; *info the bytes to return. IRQL:
 * PASSIVE_LEVEL, the caller inside HcdIoEnter, no spin lock held; takes the
 * door gate (an event) and, inside RdcuLogExport, the controller lock. */
NTSTATUS HcdDoorLogx(PHCD_CONTROLLER hc, PUCHAR buf, ULONG inLen, ULONG outLen,
                     PULONG_PTR info);

#endif /* RDCU_HCD_LOGX_H */
