/*
 * rdcu_cm_hpsvc.h - x86 hot plug services, shared with the host fixture.
 * Included after the CM handle and synchronous PDO request declarations.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_CM_HPSVC_H
#define RDCU_CM_HPSVC_H

/* IRQL: PASSIVE_LEVEL (synchronous requests); cmHpGate held by the caller. */
static ULONG cmHpTransfer(PCM_HP h, ULONG operation, ULONG bus, ULONG device,
                          ULONG function, ULONG offset, PVOID data, ULONG length)
{
    RDCU_WH_PCI_TUNNEL r;
    NTSTATUS status;
    ULONG k;

    for (k = 0; k < h->Count; k++) {
        CmZero(&r, sizeof(r));
        r.Size = sizeof(r);
        r.Version = RDCU_WH_TUNNEL_VERSION;
        r.Operation = operation;
        r.Grant = h->Route[k].Grant;
        r.Bus = bus;
        r.Device = device;
        r.Function = function;
        r.Offset = offset;
        r.Length = length;
        if (operation == RDCU_WH_TUNNEL_WRITE) RtlCopyMemory(r.Data, data, length);
        status = cmHpPdoRequest(h->Route[k].Pdo, RDCU_WH_IOCTL_TUNNEL, &r, sizeof(r));
        /* These statuses mean the target was never touched. A short or
         * uncertain transfer must not repeat through another route. */
        switch (CmHpTransferResult(status == STATUS_NOT_FOUND ||
                                  status == STATUS_INVALID_DEVICE_STATE,
                                  NT_SUCCESS(status), r.Moved, length)) {
        case CM_HP_XFER_NEXT:
            continue;
        case CM_HP_XFER_FAIL:
            return 0;
        }
        if (operation == RDCU_WH_TUNNEL_READ) RtlCopyMemory(data, r.Data, length);
        return length;
    }
    return 0;
}

/* The NHI's state does not prove that the granted bridge is gone. A
 * running core call can finish its restore through that separate route.
 * IRQL: any (reads the active call's state); no lock held. */
RDCU_U32 RdcuSvcWaitCancelled(RDCU_HOST *host)
{
    PCM_HP h = (PCM_HP)host;

    if (h == NULL || host->Nhi == NULL || h->FinalWork) return RDCU_CANCEL_GONE;
    return CmNhiHwAccess(host->Nhi) ? RDCU_CANCEL_NONE : RDCU_CANCEL_STOPPING;
}

/* Core access uses the private bridge grant. The member's eligibility probe
 * uses the ordinary HAL route before any grant exists. IRQL: PASSIVE_LEVEL
 * (the domain's thread); cmHpGate held for accesses with a host. */
RDCU_STATUS RdcuSvcPciReadAt(RDCU_HOST *host, RDCU_U32 bus, RDCU_U32 device,
                             RDCU_U32 function, RDCU_U32 offset,
                             void *buffer, RDCU_U32 length, RDCU_U32 *moved)
{
    UCHAR data[256];
    ULONG got;
    unsigned int ok;

    if (moved != NULL) {
        *moved = 0;
    }
    if (buffer == NULL || bus > 255UL || device > 31UL || function > 7UL ||
        !CmHpReadOk(offset, length)) {
        return RDCU_E_PARAM;
    }
    if (host != NULL) {
        got = cmHpTransfer((PCM_HP)host, RDCU_WH_TUNNEL_READ, bus, device,
                            function, offset, buffer, length);
        ok = got == length;
        if (!ok) CmZero(buffer, length);
    } else {
        got = HalGetBusData(PCIConfiguration, bus, device | (function << 5),
                            data, offset + length);
        CmHpSlice(data, got, offset, length, (unsigned char *)buffer, &ok);
    }
    if (!ok) {
        return RDCU_E_IO;
    }
    if (moved != NULL) {
        *moved = length;
    }
    return RDCU_OK;
}

/* IRQL: PASSIVE_LEVEL (work context, the domain's thread); no lock held. */
RDCU_STATUS RdcuSvcPciWriteAt(RDCU_HOST *host, RDCU_U32 bus, RDCU_U32 device,
                              RDCU_U32 function, RDCU_U32 offset,
                              const void *buffer, RDCU_U32 length,
                              RDCU_U32 *moved)
{
    unsigned int w;
    ULONG put;

    if (moved != NULL) {
        *moved = 0;
    }
    w = CmHpWriteOk(offset, length);
    if (w == CM_HP_W_PROBE) {
        return host != NULL && ((PCM_HP)host)->Count ? RDCU_OK : RDCU_E_NOT_SUPPLIED;
    }
    if (w != CM_HP_W_OK || buffer == NULL || bus > 255UL || device > 31UL ||
        function > 7UL) {
        return RDCU_E_PARAM;
    }
    if (host == NULL) return RDCU_E_NOT_SUPPLIED;
    put = cmHpTransfer((PCM_HP)host, RDCU_WH_TUNNEL_WRITE, bus, device,
                        function, offset, (PVOID)buffer, length);
    if (put < length) {
        return RDCU_E_IO;
    }
    if (moved != NULL) {
        *moved = length;
    }
    return RDCU_OK;
}

#endif
