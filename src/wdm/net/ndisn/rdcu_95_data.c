/* Windows 95 NDIS packet handling and core callbacks.
 * Based on rdc-winwdm src/ndis/wkn95.c, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_95.h"
#include "rdcu_95_vmm.h"
#include "rdcu_nc_oid.h"

#define RDCU95_ETH_HEADER 14

/* <= DISPATCH, no lock required. */
static void CopyBytes(RDCU_U8 *dst, const RDCU_U8 *src, RDCU_U32 n)
{
    while (n-- != 0)
        *dst++ = *src++;
}

/* <= DISPATCH, edge context, no lock. */
static void *HostAlloc(void *ctx, RDCU_U32 bytes)
{
    void *p;

    RDCU95_ADAPTER *a = ctx;

    if (a->Halted || NdisAllocateMemory(&p, (unsigned)bytes, 0, ~0UL, -1) != RDCU_NC_OK)
        return 0;
    return p;
}

/* <= DISPATCH, edge context, no lock. */
static void HostFree(void *ctx, void *p, RDCU_U32 bytes)
{
    (void)ctx;
    NdisFreeMemory(p, (unsigned)bytes, 0);
}

/* Any IRQL, no core lock on entry. */
static void HostLock(void *ctx)
{
    RDCU95_ADAPTER *a = ctx;

    a->LockFlags = Rdcu95Lock();
}

/* Any IRQL, core lock held on entry. */
static void HostUnlock(void *ctx)
{
    RDCU95_ADAPTER *a = ctx;

    Rdcu95Unlock(a->LockFlags);
}

/* Any IRQL, including with the core lock held. */
static RDCU_U32 HostNowMs(void *ctx)
{
    (void)ctx;
    return Rdcu95NowMs();
}

/* Any IRQL, with or without the core lock. Foreign callbacks must leave
 * timer scheduling to the edge; restore the incoming interrupt state. */
static void HostKick(void *ctx)
{
    RDCU95_ADAPTER *a = ctx;
    unsigned long flags;

    if (a->Halted)
        return;
    flags = Rdcu95Lock();
    a->Kicked = 1;
    Rdcu95Unlock(flags);
}

/* <= DISPATCH, on the edge's send path. NdisQueryBuffer maps each fragment
 * so an offset can cross buffers (including zero-length buffers). */
static void HostCopyPacket(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 offset,
    RDCU_U8 *dst, RDCU_U32 n)
{
    RDCU95_PACKET *packet = token;
    RDCU95_BUFFER *buffer;
    void *address;
    unsigned length;
    RDCU_U32 part;

    RDCU95_ADAPTER *a = ctx;

    if (a->Halted)
        return;
    for (buffer = packet->Head; buffer != 0 && n != 0; buffer = buffer->Next) {
        NdisQueryBuffer(buffer, &address, &length);
        if (offset >= length) {
            offset -= length;
            continue;
        }
        part = length - offset;
        if (part > n)
            part = n;
        CopyBytes(dst, (const RDCU_U8 *)address + offset, part);
        dst += part;
        n -= part;
        offset = 0;
    }
}

/* DISPATCH, inside RdcuNcRun, core lock released. EthDB is the only
 * miniport block field needed. The receive ID keeps old contexts stale
 * even when the core reuses the frame storage for the next indication. */
static void HostIndicate(void *ctx, const RDCU_U8 *frame, RDCU_U32 len)
{
    RDCU95_ADAPTER *a = ctx;
    void *filter;
    unsigned payload;

    if (a->Halted || a->MacMismatch || len < RDCU95_ETH_HEADER)
        return;
    filter = ((RDCU95_MINIPORT *)a->Handle)->EthDB;
    if (filter == 0)
        return;

    if (++a->ReceiveId == 0)
        ++a->ReceiveId;
    a->ReceiveFrame = frame;
    a->ReceiveLength = len;
    a->ReceiveFilter = filter;
    payload = (unsigned)(len - RDCU95_ETH_HEADER);
    EthFilterDprIndicateReceive(filter, (RDCU95_HANDLE)a->ReceiveId,
        (char *)frame, (void *)frame, RDCU95_ETH_HEADER,
        (void *)(frame + RDCU95_ETH_HEADER), payload, payload);
    a->ReceiveFrame = 0;
}

/* DISPATCH, inside RdcuNcRun, core lock released. An indication can have
 * been skipped if NDIS has no Ethernet filter. */
static void HostIndicateDone(void *ctx)
{
    RDCU95_ADAPTER *a = ctx;
    void *filter;

    if (a->Halted)
        return;
    filter = a->ReceiveFilter;
    a->ReceiveFilter = 0;
    if (filter != 0)
        EthFilterDprIndicateReceiveComplete(filter);
}

/* DISPATCH, inside RdcuNcRun, core lock released. NDIS already owns the
 * packet again after synchronous Send success; the core retires the token. */
static void HostSendDone(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 ok)
{
    (void)ctx;
    (void)token;
    (void)ok;
}

/* DISPATCH, inside RdcuNcRun, core lock released. */
static void HostSendResources(void *ctx)
{
    RDCU95_ADAPTER *a = ctx;

    if (!a->Halted)
        NdisMSendResourcesAvailable(a->Handle);
}

/* DISPATCH, inside RdcuNcRun, core lock released. NDIS 3.1 has no
 * media connect/disconnect indications (rdc-winwdm question 210). */
static void HostLinkStatus(void *ctx, RDCU_U32 up)
{
    (void)ctx;
    (void)up;
}

/* Any IRQL, with or without the core lock. Preserve one diagnostic value
 * for the NDIS error log, whose API takes numeric values. */
static void HostLog(void *ctx, const char *what, RDCU_U32 value)
{
    RDCU95_ADAPTER *a = ctx;
    unsigned long flags;

    (void)what;
    flags = Rdcu95Lock();
    a->LogValue = value;
    a->LogPending = 1;
    Rdcu95Unlock(flags);
}

/* <= DISPATCH, serialized timer or Halt, no core lock. */
void Rdcu95FlushLog(RDCU95_ADAPTER *a)
{
    unsigned long flags = Rdcu95Lock();
    unsigned char pending = a->LogPending;
    RDCU_U32 value = a->LogValue;

    a->LogPending = 0;
    Rdcu95Unlock(flags);
    if (pending)
        NdisWriteErrorLogEntry(a->Handle, RDCU95_ERROR_DRIVER_FAILURE, 1UL, value);
}

/* PASSIVE, no lock. The callback table lives through core destruction. */
void Rdcu95InitHost(RDCU95_ADAPTER *a)
{
    a->Host.Size = sizeof(a->Host);
    a->Host.EdgeContext = a;
    a->Host.Alloc = HostAlloc;
    a->Host.Free = HostFree;
    a->Host.Lock = HostLock;
    a->Host.Unlock = HostUnlock;
    a->Host.NowMs = HostNowMs;
    a->Host.Kick = HostKick;
    a->Host.CopyPacket = HostCopyPacket;
    a->Host.Indicate = HostIndicate;
    a->Host.IndicateDone = HostIndicateDone;
    a->Host.SendDone = HostSendDone;
    a->Host.SendResources = HostSendResources;
    a->Host.LinkStatus = HostLinkStatus;
    a->Host.Log = HostLog;
}

/* <= DISPATCH, serialized by NDIS, no core lock on entry. */
RDCU95_STATUS RDCU95_API Rdcu95Send(void *context, RDCU95_PACKET *packet, unsigned flags)
{
    RDCU95_ADAPTER *a = context;
    RDCU95_BUFFER *buffer;
    RDCU_U32 length = 0;
    unsigned part;
    void *address;

    (void)flags;
    if (a->Halted)
        return RDCU_NC_FAILURE;
    for (buffer = packet->Head; buffer != 0; buffer = buffer->Next) {
        NdisQueryBuffer(buffer, &address, &part);
        length += part;
    }
    switch (RdcuNcSend(a->Nc, packet, length)) {
    case RDCU_NC_SEND_ACCEPTED:
        return RDCU_NC_OK;
    case RDCU_NC_SEND_FULL:
        return RDCU_NC_RESOURCES;
    case RDCU_NC_SEND_DOWN:
        return RDCU_NC_OK;
    default:
        return RDCU_NC_FAILURE;
    }
}

/* DISPATCH, synchronous within the NDIS indication, no core lock.
 * The protocol's offset starts after the Ethernet header. */
RDCU95_STATUS RDCU95_API Rdcu95Transfer(RDCU95_PACKET *packet, unsigned *transferred,
    void *context, RDCU95_HANDLE receiveContext, unsigned offset, unsigned bytes)
{
    RDCU95_ADAPTER *a = context;
    RDCU95_BUFFER *buffer;
    RDCU_U32 payload;
    void *address;
    unsigned length;

    *transferred = 0;
    if (a->Halted || a->ReceiveFrame == 0 || receiveContext != (RDCU95_HANDLE)a->ReceiveId)
        return RDCU_NC_FAILURE;

    payload = a->ReceiveLength - RDCU95_ETH_HEADER;
    if (offset >= payload)
        return RDCU_NC_OK;
    if (bytes > payload - offset)
        bytes = (unsigned)(payload - offset);
    for (buffer = packet->Head; buffer != 0 && bytes != 0; buffer = buffer->Next) {
        NdisQueryBuffer(buffer, &address, &length);
        if (length > bytes)
            length = bytes;
        CopyBytes(address, a->ReceiveFrame + RDCU95_ETH_HEADER + offset, length);
        offset += length;
        bytes -= length;
        *transferred += length;
    }
    return RDCU_NC_OK;
}

/* <= DISPATCH, serialized by NDIS, no core lock on entry. */
RDCU95_STATUS RDCU95_API Rdcu95Query(void *context, unsigned long oid, void *buffer,
    unsigned long length, unsigned long *written, unsigned long *needed)
{
    RDCU95_ADAPTER *a = context;
    RDCU95_STATUS status;
    RDCU_U8 *bytes = buffer;

    if (a->Halted) {
        *written = *needed = 0;
        return RDCU_NC_FAILURE;
    }
    if (oid == NC_OID_802_3_PERMANENT_ADDRESS || oid == NC_OID_802_3_CURRENT_ADDRESS) {
        *written = 0;
        *needed = sizeof(a->Station);
        if (length < sizeof(a->Station))
            return RDCU_NC_BUF_TOO_SHORT;
        CopyBytes(bytes, a->Station, sizeof(a->Station));
        *written = sizeof(a->Station);
        *needed = 0;
        return RDCU_NC_OK;
    }
    if (oid == NC_OID_GEN_VENDOR_ID) {
        *written = 0;
        *needed = sizeof(RDCU_U32);
        if (length < sizeof(RDCU_U32))
            return RDCU_NC_BUF_TOO_SHORT;
        *(RDCU_U32 *)buffer = ((RDCU_U32)a->Station[0] << 16) |
                             ((RDCU_U32)a->Station[1] << 8) | a->Station[2];
        *written = sizeof(RDCU_U32);
        *needed = 0;
        return RDCU_NC_OK;
    }
    if (oid == RDCU95_OID_DRIVER_VERSION) {
        *written = 0;
        *needed = 2;
        if (length < 2)
            return RDCU_NC_INVALID_LEN;
        bytes[0] = 0x0A;
        bytes[1] = 3;
        *written = 2;
        *needed = 0;
        return RDCU_NC_OK;
    }
    status = RdcuNcQuery(a->Nc, oid, buffer, length, written, needed);
    if (status == RDCU_NC_OK && oid == RDCU95_OID_MAC_OPTIONS && *written >= 4) {
        bytes[0] = (RDCU_U8)((bytes[0] & RDCU95_MAC_OPTIONS_31) | RDCU95_MAC_OPTIONS_OURS);
        bytes[1] = bytes[2] = bytes[3] = 0;
    }
    return status;
}

/* <= DISPATCH, serialized by NDIS, no core lock on entry. */
RDCU95_STATUS RDCU95_API Rdcu95Set(void *context, unsigned long oid, void *buffer,
    unsigned long length, unsigned long *read, unsigned long *needed)
{
    RDCU95_ADAPTER *a = context;

    if (a->Halted) {
        *read = *needed = 0;
        return RDCU_NC_FAILURE;
    }
    return RdcuNcSet(a->Nc, oid, buffer, length, read, needed);
}
