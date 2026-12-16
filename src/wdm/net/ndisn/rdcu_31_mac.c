/* NT 3.1 NDIS 3.0 full MAC edge (design record 0267, section 6).
 * Adapted from rdc-winwdm src/ndis/wkn31mac.c, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_31_nt.h"
#include "rdcu_31_image.h"

/* Statuses and OIDs from the Windows 2000 DDK ndis.h and ntddndis.h. */
#define RDCU31_UNSUPPORTED_MEDIA  0xC0010019UL
#define RDCU31_CLOSING_INDICATING  0xC001000EUL
#define RDCU31_ADAPTER_NOT_FOUND  0xC0010006UL
#define RDCU31_NDIS_PENDING       0x00000103UL
#define RDCU31_MULTICAST_FULL     0xC0010009UL
#define RDCU31_OID_PACKET_FILTER  0x0001010EUL
#define RDCU31_OID_MAC_OPTIONS    0x00010113UL
#define RDCU31_OID_PERMANENT_MAC  0x01010101UL
#define RDCU31_OID_CURRENT_MAC    0x01010102UL
#define RDCU31_OID_MULTICAST      0x01010103UL
#define RDCU31_NO_LOOPBACK        0x00000008UL
#define RDCU31_MULTICAST_MAX      32U

#define RDCU31_ETH_HEADER         14U
#define RDCU31_MAX_FRAME          1514U
#define RDCU31_LOOP_SLOTS         8U
#define RDCU31_POLL_MS            100U
#define RDCU31_WATCHDOG_MS        250U
#define RDCU31_REMOVE_POLLS       600U
#define RDCU31_REMOVE_MS          6000U
#define RDCU31_STARTUP_MAX_SECONDS 60U

typedef struct RDCU31_OPEN RDCU31_OPEN;
typedef enum { Idle, Attached, Detaching } RDCU31_ATTACH_STATE;

typedef struct {
    unsigned Length;
    RDCU31_U8 Frame[RDCU31_MAX_FRAME];
} RDCU31_LOOP_FRAME;

typedef struct {
    RDCU_NC *Core;
    RDCU_LK *Lookup;
    RDCU_NC_HOST Host;
    RDCU31_HANDLE NdisAdapter;
    void *Filter;
    /* Lock order: FilterLock -> AdapterLock. Core and lookup calls enter
     * without AdapterLock. Only the non-reentrant filter setters enter
     * the core with FilterLock held, as required by the NDIS callbacks. */
    RDCU31_SPIN_LOCK FilterLock;
    RDCU31_SPIN_LOCK AdapterLock;
    RDCU31_NDIS_TIMER Timer;
    RDCU31_SETTINGS Settings;
    RDCU31_U8 Address[6];
    RDCU31_OPEN *Opens;                  /* FilterLock */
    volatile RDCU31_U32 KickSeq;
    volatile int Stopping;             /* writes under FilterLock */
    unsigned InFlight;                 /* FilterLock */
    volatile int TimerEnabled;
    int RunBusy, RunAgain;              /* AdapterLock */
    RDCU31_ATTACH_STATE AttachState;    /* current drain owner only */
    unsigned LoopHead, LoopCount;       /* AdapterLock */
    RDCU31_U32 LoopDrops;
    RDCU31_U32 NullTransferBuffer;     /* AdapterLock */
    int ReceiveErrorLogged;            /* AdapterLock */
    RDCU31_LOOP_FRAME Loop[RDCU31_LOOP_SLOTS];
} RDCU31_ADAPTER;

struct RDCU31_OPEN {
    RDCU31_OPEN *Next;
    RDCU31_ADAPTER *Adapter;
    RDCU31_HANDLE BindingContext;
    RDCU31_HANDLE FilterHandle;
    RDCU31_U32 PacketFilter;
    unsigned MulticastLength;
    RDCU31_U8 Multicast[RDCU31_MULTICAST_MAX * 6];
};

/* The indication will pass this as its receive context for the duration
 * of EthFilterIndicateReceive. NDIS byte offsets exclude the MAC header. */
typedef struct {
    const RDCU31_U8 *Frame;
    unsigned Length;
} RDCU31_RECEIVE;

static RDCU31_HANDLE wrapper;
static RDCU31_HANDLE macHandle;
/* DriverEntry may free the relocated copy on registration failure only
 * if no timer, lookup worker or service callback can still use it. */
static int retired;

/* <= DISPATCH_LEVEL, no lock required. */
static void zero(void *p, unsigned n)
{
    RDCU31_U8 *bytes = p;
    while (n--) *bytes++ = 0;
}

/* <= DISPATCH_LEVEL, no lock required. */
static void copyBytes(void *destination, const void *source, unsigned n)
{
    RDCU31_U8 *to = destination;
    const RDCU31_U8 *from = source;
    while (n--) *to++ = *from++;
}

/* <= DISPATCH_LEVEL, no adapter lock required. Core allocation hook. */
static void *hostAlloc(void *context, RDCU_U32 bytes)
{
    (void)context;
    return Rdcu31Allocate((unsigned)bytes);
}

/* <= DISPATCH_LEVEL, no adapter lock required. Core free hook. */
static void hostFree(void *context, void *p, RDCU_U32 bytes)
{
    (void)context;
    Rdcu31Free(p, (unsigned)bytes);
}

/* <= DISPATCH_LEVEL, adapter lock not held. */
static void hostLock(void *context)
{
    Rdcu31AcquireLock(&((RDCU31_ADAPTER *)context)->AdapterLock);
}

/* DISPATCH_LEVEL, adapter lock held. */
static void hostUnlock(void *context)
{
    Rdcu31ReleaseLock(&((RDCU31_ADAPTER *)context)->AdapterLock);
}

/* Any IRQL, may be called with the adapter lock held. */
static RDCU_U32 hostNowMs(void *context)
{
    (void)context;
    return Rdcu31NowMs();
}

/* <= DISPATCH_LEVEL, may be called with the adapter lock held. */
static void hostKick(void *context)
{
    RDCU31_ADAPTER *adapter = context;
    ++adapter->KickSeq;
    if (adapter->TimerEnabled && !adapter->Stopping) NdisSetTimer(&adapter->Timer, 0);
}

/* DISPATCH_LEVEL, no adapter lock required. Core packet reader. */
static void hostCopyPacket(void *context, RDCU_NC_TOKEN token, RDCU_U32 offset,
    RDCU_U8 *destination, RDCU_U32 bytes)
{
    (void)context;
    Rdcu31ReadPacket(token, (unsigned)offset, destination, (unsigned)bytes);
}

/* DISPATCH_LEVEL, neither lock held. */
static void hostIndicate(void *context, const RDCU_U8 *frame, RDCU_U32 length)
{
    RDCU31_ADAPTER *adapter = context;
    RDCU31_RECEIVE receive;
    unsigned payload;
    if (adapter->Stopping || !adapter->Filter) return;
    if (length < RDCU31_ETH_HEADER || length > RDCU31_MAX_FRAME) return;
    receive.Frame = frame;
    receive.Length = (unsigned)length;
    payload = receive.Length - RDCU31_ETH_HEADER;
    EthFilterIndicateReceive(adapter->Filter, &receive, (char *)frame, (void *)frame,
        RDCU31_ETH_HEADER, (void *)(frame + RDCU31_ETH_HEADER), payload, payload);
}

/* DISPATCH_LEVEL, neither lock held. */
static void hostIndicateDone(void *context)
{
    RDCU31_ADAPTER *adapter = context;
    if (adapter->Stopping || !adapter->Filter) return;
    EthFilterIndicateReceiveComplete(adapter->Filter);
}

/* DISPATCH_LEVEL, neither lock held. The synchronous send already returned. */
static void hostSendDone(void *context, RDCU_NC_TOKEN token, RDCU_U32 ok)
{
    (void)context;
    (void)token;
    (void)ok;
}

/* DISPATCH_LEVEL, neither lock held. The protocol retries refused sends. */
static void hostSendResources(void *context)
{
    (void)context;
}

/* DISPATCH_LEVEL, neither lock held. NDIS 3.0 has no link indication. */
static void hostLinkStatus(void *context, RDCU_U32 up)
{
    (void)context;
    DbgPrint("rdcunet31: link %lu\n", up);
}

/* <= DISPATCH_LEVEL, adapter lock released. */
static void hostLog(void *context, const char *what, RDCU_U32 value)
{
    (void)context;
    DbgPrint("rdcunet31: %s (%08lx)\n", what, value);
}

/* DISPATCH_LEVEL, neither lock held. The drain owns the head slot until the
 * synchronous indication returns, including any reentrant send. */
static void drainLoopback(RDCU31_ADAPTER *adapter)
{
    unsigned count, i;
    Rdcu31AcquireLock(&adapter->AdapterLock);
    count = adapter->LoopCount;
    Rdcu31ReleaseLock(&adapter->AdapterLock);
    for (i = 0; i < count; ++i) {
        RDCU31_LOOP_FRAME *slot = &adapter->Loop[adapter->LoopHead];
        hostIndicate(adapter, slot->Frame, slot->Length);
        Rdcu31AcquireLock(&adapter->AdapterLock);
        adapter->LoopHead = (adapter->LoopHead + 1) % RDCU31_LOOP_SLOTS;
        --adapter->LoopCount;
        Rdcu31ReleaseLock(&adapter->AdapterLock);
    }
    if (count) hostIndicateDone(adapter);
}

/* DISPATCH_LEVEL, neither lock held. The bound address is immutable. */
static void checkLinkAddress(RDCU31_ADAPTER *adapter)
{
    RDCU_NC_LINKINFO info;
    unsigned i;
    info.Size = sizeof(info);
    RdcuNcLinkInfo(adapter->Core, &info);
    for (i = 0; i < sizeof(adapter->Address); ++i) {
        if (adapter->Address[i] != info.Mac[i]) {
            DbgPrint("rdcunet31: link MAC changed, keeping the bound address\n");
            break;
        }
    }
}

/* DISPATCH_LEVEL, neither lock held. Only the owner may advance attach or
 * drain frames. A competing DPC asks for another pass instead. */
static void RDCU31_API drainTimer(void *unused1, void *context, void *unused2, void *unused3)
{
    RDCU31_ADAPTER *adapter = context;
    RDCU31_U32 kick = adapter->KickSeq;
    RDCU_U32 status;
    int again;

    (void)unused1;
    (void)unused2;
    (void)unused3;
    Rdcu31AcquireLock(&adapter->AdapterLock);
    if (!adapter->TimerEnabled || adapter->Stopping) {
        Rdcu31ReleaseLock(&adapter->AdapterLock);
        return;
    }
    if (adapter->RunBusy) {
        adapter->RunAgain = 1;
        Rdcu31ReleaseLock(&adapter->AdapterLock);
        return;
    }
    adapter->RunBusy = 1;
    Rdcu31ReleaseLock(&adapter->AdapterLock);

    if (!adapter->Stopping) {
        if (adapter->AttachState == Attached && RdcuLkGone(adapter->Lookup))
            adapter->AttachState = Detaching;
        if (adapter->AttachState == Idle && adapter->Lookup) {
            status = RdcuNcAttachStep(adapter->Core, adapter->Lookup);
            if (status == RDCU_NC_OK) {
                checkLinkAddress(adapter);
                adapter->AttachState = Attached;
            } else if (status != RDCU_NC_PENDING) {
                adapter->AttachState = Detaching;
            }
        }
        if (adapter->AttachState == Detaching) {
            status = RdcuNcDetachStep(adapter->Core);
            if (status == RDCU_NC_OK) {
                RdcuNtLookupDetached(adapter->Lookup);
                adapter->AttachState = Idle;
            } else if (status == RDCU_NC_PENDING) {
                RdcuNcRun(adapter->Core);
            }
        }
        if (!adapter->Stopping) drainLoopback(adapter);
        if (!adapter->Stopping && adapter->AttachState == Attached) RdcuNcRun(adapter->Core);
    }

    if (!adapter->Stopping)
        NdisSetTimer(&adapter->Timer, adapter->AttachState == Attached ?
            RDCU31_WATCHDOG_MS : RDCU31_POLL_MS);
    Rdcu31AcquireLock(&adapter->AdapterLock);
    again = adapter->RunAgain;
    adapter->RunAgain = 0;
    adapter->RunBusy = 0;
    Rdcu31ReleaseLock(&adapter->AdapterLock);
    /* A Kick that armed zero before the watchdog was set must win. */
    if (!adapter->Stopping && (again || adapter->KickSeq != kick))
        NdisSetTimer(&adapter->Timer, 0);
}

/* <= DISPATCH_LEVEL, neither lock held. */
static void endCoreCall(RDCU31_ADAPTER *adapter)
{
    Rdcu31AcquireLock(&adapter->FilterLock);
    --adapter->InFlight;
    Rdcu31ReleaseLock(&adapter->FilterLock);
}

/* DISPATCH_LEVEL, filter lock held by NDIS. These two core OID setters
 * only copy state under AdapterLock and cannot call back into NDIS. */
static RDCU31_STATUS setCombinedFilter(RDCU31_ADAPTER *adapter, RDCU31_U32 oid,
    const void *value, unsigned length)
{
    RDCU_U32 read, needed;
    /* NDIS can change the combined filter while closing an open. */
    if (adapter->Stopping) return RDCU_NC_OK;
    return RdcuNcSet(adapter->Core, oid, value, length, &read, &needed);
}

/* DISPATCH_LEVEL, filter lock held by NDIS, adapter lock not held. */
static RDCU31_STATUS RDCU31_API filterChange(unsigned oldFilters, unsigned newFilters,
    RDCU31_HANDLE binding, RDCU31_REQUEST *request, RDCU31_U8 set)
{
    RDCU31_OPEN *open = binding;
    RDCU_U32 value = newFilters;
    (void)oldFilters;
    (void)request;
    (void)set;
    return setCombinedFilter(open->Adapter, RDCU31_OID_PACKET_FILTER, &value, sizeof(value));
}

/* DISPATCH_LEVEL, filter lock held by NDIS, adapter lock not held. */
static RDCU31_STATUS RDCU31_API addressChange(unsigned oldCount, char (*oldAddresses)[6],
    unsigned newCount, char (*newAddresses)[6], RDCU31_HANDLE binding, RDCU31_REQUEST *request,
    RDCU31_U8 set)
{
    RDCU31_OPEN *open = binding;
    (void)oldCount;
    (void)oldAddresses;
    (void)request;
    (void)set;
    return setCombinedFilter(open->Adapter, RDCU31_OID_MULTICAST, newAddresses, newCount * 6);
}

/* DISPATCH_LEVEL, filter lock held by NDIS on entry and return. */
static void RDCU31_API closeAction(RDCU31_HANDLE binding)
{
    RDCU31_OPEN *open = binding;
    RDCU31_ADAPTER *adapter = open->Adapter;
    /* The protocol may reenter the MAC from completion. */
    Rdcu31ReleaseLock(&adapter->FilterLock);
    NdisCompleteCloseAdapter(open->BindingContext, RDCU_NC_OK);
    Rdcu31Free(open, sizeof(*open));
    Rdcu31AcquireLock(&adapter->FilterLock);
}

/* <= DISPATCH_LEVEL, neither lock held. */
static RDCU31_STATUS RDCU31_API openAdapter(RDCU31_STATUS *openError, RDCU31_HANDLE *macBinding,
    unsigned *selected, int *media, unsigned count, RDCU31_HANDLE bindingContext,
    RDCU31_HANDLE macAdapterContext, unsigned options, void *addressing)
{
    RDCU31_ADAPTER *adapter = macAdapterContext;
    RDCU31_OPEN *open;
    unsigned i;
    (void)options;
    (void)addressing;
    *openError = RDCU_NC_OK;
    for (i = 0; i < count && media[i] != 0; ++i) {}
    if (i == count) return RDCU31_UNSUPPORTED_MEDIA;
    open = Rdcu31Allocate(sizeof(*open));
    if (!open) return RDCU_NC_RESOURCES;
    zero(open, sizeof(*open));
    open->Adapter = adapter;
    open->BindingContext = bindingContext;
    Rdcu31AcquireLock(&adapter->FilterLock);
    if (!EthNoteFilterOpenAdapter(adapter->Filter, open, bindingContext, &open->FilterHandle)) {
        Rdcu31ReleaseLock(&adapter->FilterLock);
        Rdcu31Free(open, sizeof(*open));
        return RDCU_NC_RESOURCES;
    }
    open->Next = adapter->Opens;
    adapter->Opens = open;
    Rdcu31ReleaseLock(&adapter->FilterLock);
    *selected = i;
    *macBinding = open;
    return RDCU_NC_OK;
}

/* <= DISPATCH_LEVEL, neither lock held. */
static RDCU31_STATUS RDCU31_API closeAdapter(RDCU31_HANDLE macBinding)
{
    RDCU31_OPEN *open = macBinding;
    RDCU31_ADAPTER *adapter = open->Adapter;
    RDCU31_OPEN **link;
    RDCU31_STATUS status;
    Rdcu31AcquireLock(&adapter->FilterLock);
    for (link = &adapter->Opens; *link && *link != open; link = &(*link)->Next) {}
    if (!*link) {
        Rdcu31ReleaseLock(&adapter->FilterLock);
        return RDCU_NC_FAILURE;
    }
    *link = open->Next;
    status = EthDeleteFilterOpenAdapter(adapter->Filter, open->FilterHandle, NULL);
    if (status != RDCU_NC_OK && status != RDCU31_CLOSING_INDICATING) {
        open->Next = *link;
        *link = open;
    }
    Rdcu31ReleaseLock(&adapter->FilterLock);
    if (status == RDCU31_CLOSING_INDICATING) return RDCU31_NDIS_PENDING;
    if (status == RDCU_NC_OK) Rdcu31Free(open, sizeof(*open));
    return status;
}

/* <= DISPATCH_LEVEL, neither lock held. The protocol owns the packet. */
static RDCU31_STATUS RDCU31_API macSend(RDCU31_HANDLE macBinding, RDCU31_PACKET *packet)
{
    RDCU31_OPEN *open = macBinding, *current;
    RDCU31_ADAPTER *adapter = open->Adapter;
    RDCU31_U8 destination[6];
    unsigned length;
    int loopback;
    RDCU_U32 result;

    Rdcu31AcquireLock(&adapter->FilterLock);
    for (current = adapter->Opens; current && current != open; current = current->Next) {}
    length = current && packet ? Rdcu31PacketLength(packet, RDCU31_MAX_FRAME) : 0;
    if (length < RDCU31_ETH_HEADER || length > RDCU31_MAX_FRAME || adapter->Stopping) {
        Rdcu31ReleaseLock(&adapter->FilterLock);
        return RDCU_NC_FAILURE;
    }
    Rdcu31ReadPacket(packet, 0, destination, sizeof(destination));
    loopback = EthShouldAddressLoopBack(adapter->Filter, (char *)destination);
    ++adapter->InFlight;
    Rdcu31ReleaseLock(&adapter->FilterLock);

    result = RdcuNcSend(adapter->Core, packet, length);
    if (result != RDCU_NC_SEND_FULL && loopback) {
        Rdcu31AcquireLock(&adapter->AdapterLock);
        if (adapter->LoopCount < RDCU31_LOOP_SLOTS) {
            unsigned tail = (adapter->LoopHead + adapter->LoopCount) % RDCU31_LOOP_SLOTS;
            RDCU31_LOOP_FRAME *slot = &adapter->Loop[tail];
            Rdcu31ReadPacket(packet, 0, slot->Frame, length);
            slot->Length = length;
            ++adapter->LoopCount;
        } else {
            ++adapter->LoopDrops;
            loopback = 0;
        }
        Rdcu31ReleaseLock(&adapter->AdapterLock);
        if (loopback) hostKick(adapter);
    }
    endCoreCall(adapter);
    return result == RDCU_NC_SEND_FULL ? RDCU_NC_RESOURCES : RDCU_NC_OK;
}

/* <= DISPATCH_LEVEL, neither lock held. The indication owns the context. */
static RDCU31_STATUS RDCU31_API transferData(RDCU31_HANDLE macBinding, RDCU31_HANDLE receiveContext,
    unsigned offset, unsigned bytes, RDCU31_PACKET *packet, unsigned *transferred)
{
    RDCU31_ADAPTER *adapter = ((RDCU31_OPEN *)macBinding)->Adapter;
    const RDCU31_RECEIVE *receive = receiveContext;
    unsigned length = receive->Length - RDCU31_ETH_HEADER;
    int nullBuffer = 0, logError;

    *transferred = 0;
    if (offset < length) {
        if (bytes > length - offset) bytes = length - offset;
        *transferred = Rdcu31WritePacket(packet,
            receive->Frame + RDCU31_ETH_HEADER + offset, bytes, &nullBuffer);
    }
    if (nullBuffer) {
        Rdcu31AcquireLock(&adapter->AdapterLock);
        logError = ++adapter->NullTransferBuffer == 1 && !adapter->ReceiveErrorLogged;
        if (logError) adapter->ReceiveErrorLogged = 1;
        Rdcu31ReleaseLock(&adapter->AdapterLock);
        if (logError) {
            NdisWriteErrorLogEntry(adapter->NdisAdapter, RDCU31_ERROR_DRIVER_FAILURE,
                                  1UL, RDCU31_RX_NULL_BUFFER);
        }
    }
    return RDCU_NC_OK;
}

/* <= DISPATCH_LEVEL, neither lock held. */
static RDCU31_STATUS RDCU31_API reset(RDCU31_HANDLE macBinding)
{
    (void)macBinding;
    return RDCU_NC_OK;
}

/* <= DISPATCH_LEVEL, neither lock held on entry. */
static RDCU31_STATUS openRequest(RDCU31_OPEN *open, RDCU31_REQUEST *r)
{
    RDCU31_ADAPTER *adapter = open->Adapter;
    int filter = r->Oid == RDCU31_OID_PACKET_FILTER;
    unsigned length = r->InformationBufferLength;
    RDCU31_STATUS status = RDCU_NC_OK;
    RDCU31_U32 value = 0;

    if (r->RequestType == RDCU31_REQUEST_SET) {
        if (filter) {
            if (length < sizeof(value)) {
                r->BytesNeeded = sizeof(value);
                return RDCU_NC_INVALID_LEN;
            }
            copyBytes(&value, r->InformationBuffer, sizeof(value));
            if (value & ~0x2FUL) return RDCU_NC_NOT_SUPPORTED;
        }
        if (!filter && length % 6) {
            if (length <= (unsigned)-1 - 5) r->BytesNeeded = length + (6 - length % 6);
            return RDCU_NC_INVALID_LEN;
        }
        if (!filter && length > sizeof(open->Multicast)) return RDCU31_MULTICAST_FULL;
    }
    Rdcu31AcquireLock(&adapter->FilterLock);
    if (adapter->Stopping) {
        status = RDCU_NC_FAILURE;
    } else if (r->RequestType != RDCU31_REQUEST_SET) {
        unsigned bytes = filter ? sizeof(open->PacketFilter) : open->MulticastLength;
        if (length < bytes) {
            r->BytesNeeded = bytes;
            status = RDCU_NC_INVALID_LEN;
        } else {
            const void *data = filter ? (const void *)&open->PacketFilter : open->Multicast;
            copyBytes(r->InformationBuffer, data, bytes);
            r->BytesDone = bytes;
        }
    } else if (filter) {
        status = EthFilterAdjust(adapter->Filter, open->FilterHandle, r, (unsigned)value, 1);
        if (status == RDCU_NC_OK) {
            open->PacketFilter = value;
            r->BytesDone = sizeof(value);
        }
    } else {
        status = EthChangeFilterAddresses(adapter->Filter, open->FilterHandle, r, length / 6,
            r->InformationBuffer, 1);
        if (status == RDCU_NC_OK) {
            copyBytes(open->Multicast, r->InformationBuffer, length);
            open->MulticastLength = length;
            r->BytesDone = length;
        }
    }
    Rdcu31ReleaseLock(&adapter->FilterLock);
    return status;
}

/* <= DISPATCH_LEVEL, neither lock held. */
static RDCU31_STATUS answer(RDCU31_ADAPTER *adapter, RDCU31_OPEN *open, RDCU31_REQUEST *r)
{
    RDCU_U32 done = 0, needed = 0;
    RDCU31_STATUS status;
    r->BytesDone = 0;
    r->BytesNeeded = 0;
    if (open && (r->Oid == RDCU31_OID_PACKET_FILTER || r->Oid == RDCU31_OID_MULTICAST))
        return openRequest(open, r);

    Rdcu31AcquireLock(&adapter->FilterLock);
    if (adapter->Stopping) {
        Rdcu31ReleaseLock(&adapter->FilterLock);
        return RDCU_NC_FAILURE;
    }
    ++adapter->InFlight;
    Rdcu31ReleaseLock(&adapter->FilterLock);

    if (r->RequestType == RDCU31_REQUEST_SET) {
        status = RdcuNcSet(adapter->Core, r->Oid, r->InformationBuffer,
            r->InformationBufferLength, &done, &needed);
    } else if (r->Oid == RDCU31_OID_CURRENT_MAC || r->Oid == RDCU31_OID_PERMANENT_MAC) {
        if (r->InformationBufferLength < sizeof(adapter->Address)) {
            needed = sizeof(adapter->Address);
            status = RDCU_NC_BUF_TOO_SHORT;
        } else {
            copyBytes(r->InformationBuffer, adapter->Address, sizeof(adapter->Address));
            done = sizeof(adapter->Address);
            status = RDCU_NC_OK;
        }
    } else {
        status = RdcuNcQuery(adapter->Core, r->Oid, r->InformationBuffer,
            r->InformationBufferLength, &done, &needed);
        if (status == RDCU_NC_OK && r->Oid == RDCU31_OID_MAC_OPTIONS && done >= sizeof(RDCU31_U32)) {
            /* The full MAC is responsible for software loopback. */
            ((RDCU31_U8 *)r->InformationBuffer)[0] &= (RDCU31_U8)(0xFFU ^ RDCU31_NO_LOOPBACK);
        }
    }
    endCoreCall(adapter);
    r->BytesDone = (unsigned)done;
    r->BytesNeeded = (unsigned)needed;
    return status;
}

/* <= DISPATCH_LEVEL, neither lock held. */
static RDCU31_STATUS RDCU31_API request(RDCU31_HANDLE macBinding, RDCU31_REQUEST *r)
{
    RDCU31_OPEN *open = macBinding;
    return answer(open->Adapter, open, r);
}

/* <= DISPATCH_LEVEL, neither lock held. */
static RDCU31_STATUS RDCU31_API queryGlobalStatistics(RDCU31_HANDLE macAdapterContext, RDCU31_REQUEST *r)
{
    return answer(macAdapterContext, NULL, r);
}

/* PASSIVE_LEVEL, neither lock held. NDIS owns MAC registration teardown. */
static void RDCU31_API unloadMac(RDCU31_HANDLE macContext)
{
    /* This callback is executing inside the nonpaged image copy. */
    (void)macContext;
}

/* PASSIVE_LEVEL, neither lock held. The timer is still disabled. */
static int detachStartupStep(RDCU31_ADAPTER *adapter)
{
    RDCU_U32 status = RdcuNcDetachStep(adapter->Core);
    KIRQL oldIrql;

    if (status == RDCU_NC_OK) {
        if (adapter->Lookup) RdcuNtLookupDetached(adapter->Lookup);
        return 1;
    }
    if (status == RDCU_NC_PENDING) {
        /* A revoked Open can leave link work pending before the timer starts. */
        KeRaiseIrql(DISPATCH_LEVEL, &oldIrql);
        RdcuNcRun(adapter->Core);
        KeLowerIrql(oldIrql);
    }
    return 0;
}

/* PASSIVE_LEVEL, neither lock held. The timer is still disabled. */
static int attachBeforeRegister(RDCU31_ADAPTER *adapter)
{
    RDCU31_U32 started = Rdcu31NowMs();
    RDCU31_U32 seconds = adapter->Settings.WaitSeconds;
    RDCU31_U32 waitMs;
    RDCU_U32 status;
    int detaching = 0;

    if (!adapter->Lookup) return 0;
    if (!seconds) seconds = RDCU31_WAIT_DEFAULT_SECONDS;
    if (seconds > RDCU31_STARTUP_MAX_SECONDS) seconds = RDCU31_STARTUP_MAX_SECONDS;
    waitMs = seconds * 1000;
    do {
        if (!detaching) {
            status = RdcuNcAttachStep(adapter->Core, adapter->Lookup);
            if (status == RDCU_NC_OK) return 1;
            detaching = status != RDCU_NC_PENDING;
        }
        if (detaching && detachStartupStep(adapter)) detaching = 0;
        if (Rdcu31NowMs() - started >= waitMs) break;
        Rdcu31Delay10Ms();
    } while (Rdcu31NowMs() - started < waitMs);
    return 0;
}

/* PASSIVE_LEVEL, neither lock held. No registered filter can receive here. */
static int detachBeforeFree(RDCU31_ADAPTER *adapter)
{
    unsigned poll;
    RDCU31_U32 started = Rdcu31NowMs();
    for (poll = 0; ; ++poll) {
        if (detachStartupStep(adapter)) return 1;
        if (poll == RDCU31_REMOVE_POLLS || Rdcu31NowMs() - started >= RDCU31_REMOVE_MS)
            return 0;
        Rdcu31Delay10Ms();
    }
}

/* PASSIVE_LEVEL, neither lock held. */
static RDCU31_STATUS RDCU31_API addAdapter(RDCU31_HANDLE macContext, RDCU31_HANDLE configuration,
    RDCU31_USTRING *name)
{
    RDCU31_ADAPTER *adapter;
    RDCU31_ADAPTER_INFORMATION info;
    RDCU_NC_LINKINFO link;
    RDCU_NC_HOST *host;
    RDCU31_STATUS status;
    (void)macContext;

    adapter = Rdcu31Allocate(sizeof(*adapter));
    if (!adapter) return RDCU_NC_RESOURCES;
    zero(adapter, sizeof(*adapter));
    Rdcu31ReadSettings(configuration, &adapter->Settings);
    KeInitializeSpinLock(&adapter->FilterLock.SpinLock);
    KeInitializeSpinLock(&adapter->AdapterLock.SpinLock);

    host = &adapter->Host;
    host->Size = sizeof(*host);
    host->EdgeContext = adapter;
    host->Alloc = hostAlloc;
    host->Free = hostFree;
    host->Lock = hostLock;
    host->Unlock = hostUnlock;
    host->NowMs = hostNowMs;
    host->Kick = hostKick;
    host->CopyPacket = hostCopyPacket;
    host->Indicate = hostIndicate;
    host->IndicateDone = hostIndicateDone;
    host->SendDone = hostSendDone;
    host->SendResources = hostSendResources;
    host->LinkStatus = hostLinkStatus;
    host->Log = hostLog;
    status = RdcuNcCreate(host, &adapter->Core);
    if (status != RDCU_NC_OK) goto freeAdapter;
    /* The startup deadline belongs to AddAdapter. Discovery can outlast it. */
    status = RdcuNtLookupOpen(adapter->Settings.AdapterNumber, 0, TRUE, &adapter->Lookup);
    if (status != RDCU_NC_OK && status != RDCU31_ADAPTER_NOT_FOUND) goto closeLookup;
    if (status == RDCU31_ADAPTER_NOT_FOUND || !attachBeforeRegister(adapter)) {
        DbgPrint("rdcunet31: adapter %lu attach timed out\n", adapter->Settings.AdapterNumber);
        status = RDCU31_ADAPTER_NOT_FOUND;
        goto detachCore;
    }

    link.Size = sizeof(link);
    RdcuNcLinkInfo(adapter->Core, &link);
    copyBytes(adapter->Address, link.Mac, sizeof(adapter->Address));
    adapter->AttachState = Attached;

    if (!EthCreateFilter(RDCU31_MULTICAST_MAX, addressChange, filterChange, closeAction,
            adapter->Address, &adapter->FilterLock, &adapter->Filter)) {
        status = RDCU_NC_RESOURCES;
        goto detachCore;
    }

    /* Internal adapter with no ports, DMA or map registers. */
    zero(&info, sizeof(info));
    status = NdisRegisterAdapter(&adapter->NdisAdapter, macHandle, adapter, configuration, name, &info);
    if (status != RDCU_NC_OK) {
        EthDeleteFilter(adapter->Filter);
        adapter->Filter = NULL;
        goto detachCore;
    }
    NdisInitializeTimer(&adapter->Timer, drainTimer, adapter);
    adapter->TimerEnabled = 1;
    NdisSetTimer(&adapter->Timer, RDCU31_WATCHDOG_MS);
    return RDCU_NC_OK;

detachCore:
    if (!detachBeforeFree(adapter)) {
        /* The service can still enter the core and its image. */
        retired = 1;
        DbgPrint("rdcunet31: startup detach timed out\n");
        return status;
    }
closeLookup:
    if (adapter->Lookup) {
        /* Keep the relocated code resident if the worker outlives Close. */
        retired = 1;
        RdcuLkClose(adapter->Lookup);
    }
    RdcuNcDestroy(adapter->Core);
freeAdapter:
    Rdcu31Free(adapter, sizeof(*adapter));
    return status;
}

/* PASSIVE_LEVEL, neither lock held. */
static void RDCU31_API removeAdapter(RDCU31_HANDLE macAdapterContext)
{
    RDCU31_ADAPTER *adapter = macAdapterContext;
    unsigned poll;
    RDCU31_U32 started;
    int ownsDrain = 0, callsDone = 0, detached = 0;
    RDCU_U32 status;
    KIRQL oldIrql;

    retired = 1;
    Rdcu31AcquireLock(&adapter->FilterLock);
    adapter->Stopping = 1;
    Rdcu31ReleaseLock(&adapter->FilterLock);
    Rdcu31CancelTimer(&adapter->Timer);
    started = Rdcu31NowMs();

    for (poll = 0; poll <= RDCU31_REMOVE_POLLS; ++poll) {
        if (!ownsDrain) {
            Rdcu31AcquireLock(&adapter->AdapterLock);
            if (!adapter->RunBusy) {
                adapter->TimerEnabled = 0;
                ownsDrain = 1;
            }
            Rdcu31ReleaseLock(&adapter->AdapterLock);
        }
        if (!callsDone) {
            Rdcu31AcquireLock(&adapter->FilterLock);
            callsDone = adapter->InFlight == 0;
            Rdcu31ReleaseLock(&adapter->FilterLock);
        }
        if (ownsDrain && callsDone) {
            status = RdcuNcDetachStep(adapter->Core);
            if (status == RDCU_NC_OK) {
                if (adapter->Lookup) RdcuNtLookupDetached(adapter->Lookup);
                detached = 1;
                break;
            }
            if (status == RDCU_NC_PENDING) {
                /* The stopped timer can no longer drain accepted sends. */
                KeRaiseIrql(DISPATCH_LEVEL, &oldIrql);
                RdcuNcRun(adapter->Core);
                KeLowerIrql(oldIrql);
            }
        }
        /* The kernel can round a 10 ms delay up to a clock tick. */
        if (poll == RDCU31_REMOVE_POLLS || Rdcu31NowMs() - started >= RDCU31_REMOVE_MS) break;
        Rdcu31Delay10Ms();
    }

    if (!ownsDrain) {
        /* The DPC may still be indicating through the filter. */
        hostLog(adapter, "timer drain timed out", poll);
        return;
    }
    if (detached) {
        if (adapter->Lookup) RdcuLkClose(adapter->Lookup);
        RdcuNcDestroy(adapter->Core);
    } else {
        /* The service may still hold the core's callbacks and lookup. */
        hostLog(adapter, callsDone ? "detach timed out" : "core calls did not drain", poll);
    }
    EthDeleteFilter(adapter->Filter);
    NdisDeregisterAdapter(adapter->NdisAdapter);
    /* NDIS 3.0 offers no way to join a cancelled but queued DPC. */
}

/* PASSIVE_LEVEL, no lock. Runs from the relocated image. */
static NTSTATUS NTAPI macEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path)
{
    static const WCHAR macName[] = L"RDCUNET31";
    RDCU31_MAC_CHARS chars;
    RDCU31_STATUS status;
    NdisInitializeWrapper(&wrapper, driver, path, NULL);
    if (!wrapper) return STATUS_INSUFFICIENT_RESOURCES;

    zero(&chars, sizeof(chars));
    chars.MajorNdisVersion = 3;
    chars.OpenAdapterHandler = openAdapter;
    chars.CloseAdapterHandler = closeAdapter;
    chars.SendHandler = macSend;
    chars.TransferDataHandler = transferData;
    chars.ResetHandler = reset;
    chars.RequestHandler = request;
    chars.QueryGlobalStatisticsHandler = queryGlobalStatistics;
    chars.UnloadMacHandler = unloadMac;
    chars.AddAdapterHandler = addAdapter;
    chars.RemoveAdapterHandler = removeAdapter;
    chars.Name.Buffer = (void *)macName;
    chars.Name.Length = sizeof(macName) - sizeof(WCHAR);
    chars.Name.MaximumLength = sizeof(macName);
    NdisRegisterMac(&status, &macHandle, wrapper, driver, &chars, sizeof(chars));
    if (status != RDCU_NC_OK) NdisTerminateWrapper(wrapper, NULL);
    return (NTSTATUS)status;
}

/* PASSIVE_LEVEL, no lock. NT 3.1 can call the MAC in a process that has
 * no mapping of the loader's original image. */
NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path)
{
    unsigned long macAddress = (unsigned long)macEntry;
    const RDCU31_U8 *base = Rdcu31ImageBase((const RDCU31_U8 *)macAddress);
    unsigned long size;
    RDCU31_U8 *copy;
    NTSTATUS status;
    NTSTATUS (NTAPI *entry)(PDRIVER_OBJECT, PUNICODE_STRING);

    if (!base) return STATUS_UNSUCCESSFUL;
    size = Rdcu31ImageSize(base);
    copy = Rdcu31Allocate(size);
    if (!copy) return STATUS_INSUFFICIENT_RESOURCES;
    copyBytes(copy, base, size);
    if (!Rdcu31ImageRelocate(copy, size, (unsigned long)copy - (unsigned long)base)) {
        Rdcu31Free(copy, size);
        return STATUS_UNSUCCESSFUL;
    }
    entry = (NTSTATUS (NTAPI *)(PDRIVER_OBJECT, PUNICODE_STRING))
        ((unsigned long)copy + (macAddress - (unsigned long)base));
    status = entry(driver, path);
    if (!NT_SUCCESS(status)) {
        /* The flag belongs to the copy, where the registered MAC ran. */
        const int *copyRetired = (const int *)(copy + ((unsigned long)&retired - (unsigned long)base));
        if (!*copyRetired) Rdcu31Free(copy, size);
    }
    return status;
}
