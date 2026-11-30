/*
 * rdcu_hcd_logx.c - IOCTL_RDCU_LOGX on the controller FDO (rdculogx.h;
 * design record 0064, section 4.1): rdc-usb-core's log export of this
 * device's controller, answered by RdcuLogExport into the system buffer.
 * The input is read and the answer made by the pure half, rdcu_lgx.c.
 *
 * This image gives the core no text ring (it links no shared layer and
 * never calls RdcuLogSetup), so every answer is flagged
 * RDCU_LGX_F_NO_TEXT_RING and holds the export's counts and the xHCI
 * core's four sections: the identity, the log state, the counters and the
 * notes, the notes being the ring IOCTL_RDCU_QUERY also serves.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_hcd_logx.h"
#include "rdcu_lgx.h"

/*
 * The request: its input copied out of the system buffer into the ask
 * first, the buffer being the output too; then the export under the door
 * gate, which the start and the stop hold for their whole run
 * (HcdStartController, HcdStopController), so that no export reads the
 * extension while a start zeroes it or a stop tears it down (rdc-usb-core's
 * rdcuhost.h, RdcuLogExport; its record 0060, section 6). The export takes
 * the controller lock itself for the copy of the controller's sections,
 * into the system buffer, which is nonpaged. IRQL: PASSIVE_LEVEL, the
 * caller inside HcdIoEnter; no spin lock held by the caller; takes the
 * door gate (an event) and, inside RdcuLogExport, the controller lock.
 */
NTSTATUS HcdDoorLogx(PHCD_CONTROLLER hc, PUCHAR buf, ULONG inLen, ULONG outLen,
                     PULONG_PTR info)
{
    RDCU_LGX_ASK ask;
    RDCU_SIZE bytes;
    RDCU_STATUS st;
    RDCU_U32 n;
    RDCU_U32 r;

    *info = 0;
    if (buf == NULL) {
        return STATUS_BUFFER_TOO_SMALL;
    }
    r = RdcuLgxMake(&ask, (const unsigned char *)buf, (RDCU_U32)inLen, (RDCU_U32)outLen, hc->Ctl);
    if (r == RDCU_LGX_ASK_SMALL) {
        return STATUS_BUFFER_TOO_SMALL;
    }
    if (r != RDCU_LGX_ASK_OK) {
        return STATUS_INVALID_PARAMETER;
    }
    bytes = 0;
    HcdDoorGateEnter(hc);
    st = RdcuLogExport(&ask.Ask, buf, (RDCU_SIZE)outLen, &bytes);
    HcdDoorGateLeave(hc);
    switch (RdcuLgxAnswer(st, bytes, (RDCU_U32)outLen, &n)) {
    case RDCU_LGX_ANS_OK:
        *info = (ULONG_PTR)n;
        return STATUS_SUCCESS;
    case RDCU_LGX_ANS_PARAM:
        return STATUS_INVALID_PARAMETER;
    case RDCU_LGX_ANS_NOT_SUP:
        return STATUS_NOT_SUPPORTED;
    default:
        return STATUS_UNSUCCESSFUL;
    }
}
