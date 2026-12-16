/*
 * Host services and data handlers for the NT NDIS 3.0 edge.
 * Adapted from rdc-winwdm src/ndis/wkn3mini.c, src/ndis/wkntr.c
 * and src/ndis/wkntrnt.c (905ac1928).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_nt.h"

#if defined(XHCI_FLAVOUR_QEMU) && (defined(_X86_) || defined(_M_IX86) || defined(RDCU_NT_EDGE_TEST))
#ifndef RDCU_NT_EDGE_TEST
/* An intrinsic keeps the QEMU debugcon write independent of HAL imports. */
int __cdecl _outp(unsigned short port, int value);
#pragma intrinsic(_outp)
#endif

/* DISPATCH_LEVEL. No driver lock held. */
static void ntTraceText(const char *text)
{
    while (*text != '\0') {
        _outp(0xE9, *text++);
    }
}

/* DISPATCH_LEVEL. No driver lock held. */
static void ntTraceHex(RDCU_U32 value)
{
    unsigned shift;

    _outp(0xE9, ' ');
    for (shift = 32; shift != 0; shift -= 4) {
        _outp(0xE9, "0123456789abcdef"[(value >> (shift - 4)) & 0x0F]);
    }
}

/* DISPATCH_LEVEL. No driver lock held. */
static void ntTrace(const char *name, RDCU_U32 value)
{
    ntTraceText(name);
    ntTraceHex(value);
    _outp(0xE9, '\n');
}

#define RDCU_NT_BLOCK_DUMP_START 0xC0
typedef char RdcuNtBlockDumpBounds[
    (RDCU_NT_BLOCK_DUMP_START < RDCU_NT_BLOCK_ETHDB &&
     (RDCU_NT_BLOCK_DUMP_START & 3) == 0 &&
     (RDCU_NT_BLOCK_ETHDB & 3) == 0) ? 1 : -1];

/* DISPATCH_LEVEL, serialized by NDIS. No driver lock held. */
static void ntDumpBlock(RDCU_NT *adapter)
{
    const RDCU_U8 *block = adapter->Adapter;
    unsigned offset;

    if (adapter->BlockDumped) {
        return;
    }
    adapter->BlockDumped = TRUE;
    ntTrace("nt.block", (RDCU_U32)adapter->Adapter);
    /* Stop after the EthDB DWORD that the release path itself reads. */
    for (offset = RDCU_NT_BLOCK_DUMP_START;
         offset < RDCU_NT_BLOCK_ETHDB + 4; offset += 4) {
        ntTraceText("nt.block.word");
        ntTraceHex(offset);
        ntTraceHex(*(const RDCU_U32 *)(block + offset));
        _outp(0xE9, '\n');
    }
}
#else
#define ntTrace(name, value) ((void)0)
#define ntDumpBlock(adapter) ((void)0)
#endif

/* <= DISPATCH_LEVEL. Caller holds no lock. */
void *RdcuNtAlloc(void *context, RDCU_U32 bytes)
{
    NDIS_PHYSICAL_ADDRESS highest;
    PVOID memory = NULL;

    (void)context;
    highest.HighPart = -1;
    highest.LowPart = (ULONG)-1;
    if (NdisAllocateMemory(&memory, bytes, 0, highest) != NDIS_STATUS_SUCCESS) {
        return NULL;
    }
    return memory;
}

/* <= DISPATCH_LEVEL. Caller holds no lock. */
void RdcuNtFree(void *context, void *memory, RDCU_U32 bytes)
{
    (void)context;
    NdisFreeMemory(memory, bytes, 0);
}

/* <= DISPATCH_LEVEL. Caller does not hold the core lock. */
static void ntLock(void *context)
{
    NdisAcquireSpinLock(&((RDCU_NT *)context)->CoreLock);
}

/* DISPATCH_LEVEL. Caller holds the core lock. */
static void ntUnlock(void *context)
{
    NdisReleaseSpinLock(&((RDCU_NT *)context)->CoreLock);
}

/* Any IRQL. Takes no lock. Subtraction of timestamps tolerates wrap. */
RDCU_U32 RdcuNtNowMs(void *context)
{
    LARGE_INTEGER ticks;
    LARGE_INTEGER time;
    LARGE_INTEGER ms;

    (void)context;
    KeQueryTickCount(&ticks);
    time = RtlExtendedIntegerMultiply(ticks, KeQueryTimeIncrement());
    ms = RtlExtendedLargeIntegerDivide(time, 10000, NULL);
    return ms.LowPart;
}

/* DISPATCH_LEVEL. Caller holds no driver lock. */
static void ntLinkStatus(void *context, RDCU_U32 up)
{
    RDCU_NT *adapter = context;

    ntLock(adapter);
    if (!adapter->Closing) {
        adapter->LinkUp = up;
    }
    ntUnlock(adapter);
}

/* DISPATCH_LEVEL, core lock held by the frozen core. Queue an edge DPC
 * so the CM DPC never enters NDIS, even to arm the NDIS timer. */
static void ntKick(void *context)
{
    RDCU_NT *adapter = context;

    if (!adapter->Closing && !adapter->KickQueued) {
        adapter->KickQueued = TRUE;
        (void)KeInsertQueueDpc(&adapter->KickDpc, NULL, NULL);
    }
}

/* DISPATCH_LEVEL, caller holds CoreLock. */
VOID RdcuNtArmData(RDCU_NT *adapter)
{
    if (!adapter->DataPending) {
        adapter->DataPending = TRUE;
        NdisMSetTimer(&adapter->DataTimer, 0);
    }
}

/* DISPATCH_LEVEL. Takes CoreLock; no lock held at entry. */
VOID RdcuNtKickDpc(PKDPC dpc, PVOID context, PVOID arg1, PVOID arg2)
{
    RDCU_NT *adapter = context;

    (void)dpc;
    (void)arg1;
    (void)arg2;
    ntLock(adapter);
    if (!adapter->Closing) {
        if (adapter->Started) {
            RdcuNtArmData(adapter);
        } else {
            adapter->KickDeferred = TRUE;
        }
    }
    adapter->KickQueued = FALSE;
    ntUnlock(adapter);
}

/* DISPATCH_LEVEL. No driver lock held. NDIS serializes packet ownership. */
static void ntCopyPacket(void *context, RDCU_NC_TOKEN token, RDCU_U32 offset,
                         RDCU_U8 *dest, RDCU_U32 bytes)
{
    PNDIS_BUFFER buffer;
    PVOID address;
    UINT length;
    RDCU_U32 copy;

    (void)context;
    NdisQueryPacket((PNDIS_PACKET)token, NULL, NULL, &buffer, NULL);
    while (buffer != NULL && bytes != 0) {
        NdisQueryBuffer(buffer, &address, &length);
        if (offset < length) {
            copy = length - offset;
            if (copy > bytes) {
                copy = bytes;
            }
            NdisMoveMemory(dest, (const RDCU_U8 *)address + offset, copy);
            dest += copy;
            bytes -= copy;
            offset = 0;
        } else {
            offset -= length;
        }
        NdisGetNextBuffer(buffer, &buffer);
    }
}

/* DISPATCH_LEVEL in RdcuNcRun. No driver lock held. */
static PETH_FILTER RdcuNtEthDb(const RDCU_NT *adapter)
{
    const RDCU_U8 *block = adapter->Adapter;

    return *(PETH_FILTER const *)(block + RDCU_NT_BLOCK_ETHDB);
}

/* DISPATCH_LEVEL in RdcuNcRun. No driver lock held. */
static int ntValidEthDb(const RDCU_NT *adapter, PETH_FILTER filter)
{
    RDCU_U32 address = (RDCU_U32)filter;

    /* Kernel addresses on the supported x86 NT versions start at 80000000h
     * or higher. MmSystemRangeStart is absent from the early kernels. */
    return address >= 0x80000000UL && (address & 3) == 0 &&
           (NDIS_HANDLE)filter != adapter->Adapter;
}

/* DISPATCH_LEVEL, serialized receive path. No driver lock held. */
static void ntReceiveError(RDCU_NT *adapter, RDCU_U32 *counter, ULONG reason)
{
    if (++*counter == 1 && !adapter->ReceiveErrorLogged) {
        adapter->ReceiveErrorLogged = TRUE;
        NdisWriteErrorLogEntry(adapter->Adapter, NDIS_ERROR_CODE_DRIVER_FAILURE,
                               1UL, reason);
    }
}

/* DISPATCH_LEVEL in RdcuNcRun. No driver lock held. */
static void ntIndicate(void *context, const RDCU_U8 *frame, RDCU_U32 length)
{
    RDCU_NT *adapter = context;
    PETH_FILTER filter;
    UINT payload = (UINT)(length - 14);

    if (!adapter->Started || adapter->Closing) {
        return;
    }
    filter = RdcuNtEthDb(adapter);
    if (!filter) {
        return;
    }
    ntDumpBlock(adapter);
    if (!ntValidEthDb(adapter, filter)) {
        ntReceiveError(adapter, &adapter->BadEthDb, RDCU_NT_RX_BAD_ETHDB);
        ntTrace("nt.ind.skip", (RDCU_U32)filter);
        return;
    }
    adapter->ReceiveFrame = frame;
    adapter->ReceiveLength = payload;
    ntTrace("nt.ind.pre", (RDCU_U32)filter);
    EthFilterDprIndicateReceive(filter, adapter, (PCHAR)frame, (PVOID)frame, 14,
                               (PVOID)(frame + 14), payload, payload);
    ntTrace("nt.ind.post", (RDCU_U32)filter);
    adapter->ReceiveFrame = NULL;
}

/* DISPATCH_LEVEL in RdcuNcRun. No driver lock held. */
static void ntIndicateDone(void *context)
{
    RDCU_NT *adapter = context;
    PETH_FILTER filter;

    if (adapter->Started && !adapter->Closing) {
        filter = RdcuNtEthDb(adapter);
        if (ntValidEthDb(adapter, filter)) {
            ntTrace("nt.ic.pre", (RDCU_U32)filter);
            EthFilterDprIndicateReceiveComplete(filter);
            ntTrace("nt.ic.post", (RDCU_U32)filter);
        }
    }
}

/* DISPATCH_LEVEL in RdcuNcRun. No driver lock held. */
static void ntSendDone(void *context, RDCU_NC_TOKEN token, RDCU_U32 ok)
{
    RDCU_NT *adapter = context;
    NDIS_STATUS status = ok ? NDIS_STATUS_SUCCESS : NDIS_STATUS_FAILURE;

    ntTrace("nt.sc.pre", (RDCU_U32)token);
    NdisMSendComplete(adapter->Adapter, (PNDIS_PACKET)token, status);
    ntTrace("nt.sc.post", (RDCU_U32)token);
}

/* DISPATCH_LEVEL in RdcuNcRun. No driver lock held. */
static void ntSendResources(void *context)
{
    RDCU_NT *adapter = context;

    if (!adapter->Closing) {
        ntTrace("nt.sr.pre", (RDCU_U32)adapter->Adapter);
        NdisMSendResourcesAvailable(adapter->Adapter);
        ntTrace("nt.sr.post", (RDCU_U32)adapter->Adapter);
    }
}

/* PASSIVE_LEVEL. Caller holds no driver lock. */
void RdcuNtInitHost(RDCU_NT *adapter, RDCU_NC_HOST *host)
{
    NdisZeroMemory(host, sizeof(*host));
    host->Size = sizeof(*host);
    host->EdgeContext = adapter;
    host->Alloc = RdcuNtAlloc;
    host->Free = RdcuNtFree;
    host->Lock = ntLock;
    host->Unlock = ntUnlock;
    host->NowMs = RdcuNtNowMs;
    host->LinkStatus = ntLinkStatus;
    host->Kick = ntKick;
    host->CopyPacket = ntCopyPacket;
    host->Indicate = ntIndicate;
    host->IndicateDone = ntIndicateDone;
    host->SendDone = ntSendDone;
    host->SendResources = ntSendResources;
}

/* DISPATCH_LEVEL, serialized by NDIS. No driver lock held at entry. */
NDIS_STATUS RdcuNtSend(NDIS_HANDLE context, PNDIS_PACKET packet, UINT flags)
{
    RDCU_NT *adapter = context;
    PNDIS_BUFFER buffer;
    PVOID address;
    UINT bytes;
    RDCU_U32 length = 0;
    RDCU_U32 result;

    (void)flags;
    /* The newer NdisQueryPacket count path imports NdisQueryBufferOffset,
     * which NT 3.50 does not export. The first-buffer path is inline. */
    NdisQueryPacket(packet, NULL, NULL, &buffer, NULL);
    while (buffer != NULL) {
        NdisQueryBuffer(buffer, &address, &bytes);
        length += bytes;
        NdisGetNextBuffer(buffer, &buffer);
    }
    result = RdcuNcSend(adapter->Core, packet, length);
    switch (result) {
    case RDCU_NC_SEND_ACCEPTED:
        /* The commit queued SendDone for a serialized timer. */
        return NDIS_STATUS_PENDING;
    case RDCU_NC_SEND_FULL:
        return NDIS_STATUS_RESOURCES;
    default:
        /* SEND_DOWN includes bad lengths and completes synchronously. */
        return NDIS_STATUS_SUCCESS;
    }
}

/* DISPATCH_LEVEL, nested in the serialized receive indication. No driver
 * lock held. NDIS gives an offset relative to the end of the Ethernet header. */
NDIS_STATUS RdcuNtTransfer(PNDIS_PACKET packet, PUINT transferred,
                           NDIS_HANDLE context, NDIS_HANDLE receiveContext,
                           UINT offset, UINT bytes)
{
    RDCU_NT *adapter = context;
    PNDIS_BUFFER buffer;
    PVOID address;
    UINT length;
    const RDCU_U8 *source;

    *transferred = 0;
    if (receiveContext != adapter || adapter->ReceiveFrame == NULL) {
        return NDIS_STATUS_FAILURE;
    }
    if (offset >= adapter->ReceiveLength) {
        return NDIS_STATUS_SUCCESS;
    }
    if (bytes > adapter->ReceiveLength - offset) {
        bytes = (UINT)(adapter->ReceiveLength - offset);
    }
    source = adapter->ReceiveFrame + 14 + offset;
    NdisQueryPacket(packet, NULL, NULL, &buffer, NULL);
    while (buffer != NULL && bytes != 0) {
        NdisQueryBuffer(buffer, &address, &length);
        if (length > bytes) {
            length = bytes;
        }
        if (length != 0) {
            if (address == NULL) {
                ntReceiveError(adapter, &adapter->NullTransferBuffer,
                               RDCU_NT_RX_NULL_BUFFER);
                ntTrace("nt.td.null", length);
                /* Only the prefix through the last mapped buffer is valid. */
                break;
            }
            ntTrace("nt.td.pre", length);
            NdisMoveMemory(address, source, length);
            ntTrace("nt.td.post", length);
            source += length;
            bytes -= length;
            *transferred += length;
        }
        NdisGetNextBuffer(buffer, &buffer);
    }
    return NDIS_STATUS_SUCCESS;
}
