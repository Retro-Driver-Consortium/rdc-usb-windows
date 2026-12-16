#include "rdcu_nc_priv.h"

/* Any IRQL. Caller holds the core lock for shared counters. */
static void ncAddBytes(RDCU_U32 *lo, RDCU_U32 *hi, RDCU_U32 len)
{
    RDCU_U32 old = *lo;
    *lo += len;
    if (*lo < old) {
        ++*hi;
    }
}

/* <= DISPATCH_LEVEL. Core lock held. */
static void ncLinkDown(RDCU_NC *nc)
{
    nc->PeerStns = 0;
    nc->Link.Mbps = 0;
    if (nc->Link.LinkUp) {
        nc->Link.LinkUp = 0;
        nc->LinkDirty = 1;
        ++nc->LinkEpoch;
    }
    if (nc->TxBlocked && !nc->TxBusy) {
        nc->TxBlocked = 0;
        nc->Resources = 1;
    }
}

/* PASSIVE_LEVEL (CM thread). Takes the core lock; none held at entry. */
static VOID NTAPI ncLinkChange(PVOID context, BOOLEAN up)
{
    RDCU_NC *nc = context;
    XHCI_CM_NET_INFO info;

    NcLock(nc);
    if (nc->State == NcOpening || nc->State == NcOpen) {
        if (up) {
            info.Size = sizeof(info);
            if (nc->Table.QueryInfo(nc->Table.Header.Context, &info) ==
                XHCI_CM_NET_OK) {
                nc->PeerStns = info.PeerPrtcstns;
                nc->Link.Mbps = info.LinkMbps;
            }
            if (!nc->Link.LinkUp) {
                nc->Link.LinkUp = 1;
                nc->LinkDirty = 1;
            }
        } else {
            ncLinkDown(nc);
        }
        NcKick(nc);
    }
    NcUnlock(nc);
}

/* DISPATCH_LEVEL (CM DPC). Takes the core lock; none held at entry. */
static VOID NTAPI ncReceive(PVOID context, const VOID *frame, ULONG length,
                           ULONG flags)
{
    RDCU_NC *nc = context;
    const UCHAR *packet;
    ULONG len, why, i;
    NC_RX_SLOT *slot;

    NcLock(nc);
    if (nc->State == NcOpening || nc->State == NcOpen) {
        if (!nc->Link.LinkUp) {
            ++nc->Stats.RxNotUp;
        } else if (NetRxFrame(&nc->RxFrame, frame, length, flags, &packet,
                              &len, &why) != NET_RX_PACKET ||
                   len > NET_SMALL_MAX) {
            ++nc->Stats.RxErr;
        } else if (nc->RxCount == NC_DEPTH) {
            ++nc->Stats.RxNoBuf;
        } else {
            slot = &nc->Rx[(nc->RxHead + nc->RxCount) % NC_DEPTH];
            slot->Len = len;
            for (i = 0; i < len; ++i) {
                slot->Data[i] = packet[i];
            }
            ++nc->RxCount;
            ++nc->Stats.RxOk;
            ncAddBytes(&nc->Stats.RxBytesLo, &nc->Stats.RxBytesHi, len);
            NcKick(nc);
        }
    }
    NcUnlock(nc);
}

/* DISPATCH_LEVEL (CM DPC). Takes the core lock; none held at entry. */
static VOID NTAPI ncTxDone(PVOID context, ULONG count)
{
    RDCU_NC *nc = context;

    (void)count;
    NcLock(nc);
    if (nc->TxBlocked && !nc->TxBusy) {
        nc->TxBlocked = 0;
        nc->Resources = 1;
        NcKick(nc);
    }
    NcUnlock(nc);
}

/* PASSIVE_LEVEL (CM thread). Takes the core lock; none held at entry. */
static VOID NTAPI ncStats(PVOID context, PXHCI_CM_NET_STATS out)
{
    RDCU_NC *nc = context;
    RDCU_NC_STATS s;

    if (out->Size < sizeof(*out)) {
        return;
    }
    NcLock(nc);
    if (nc->State != NcOpening && nc->State != NcOpen) {
        NcUnlock(nc);
        return;
    }
    s = nc->Stats;
    NcUnlock(nc);
    /* The table has no native NDIS 3 driver identifier. */
    out->Driver = 0;
    out->Mtu = NET_MTU_DEFAULT;
    out->Flags = 0;
    out->TxPackets = s.TxOk;
    out->TxBytesLo = s.TxBytesLo;
    out->TxBytesHi = s.TxBytesHi;
    out->RxPackets = s.RxOk;
    out->RxBytesLo = s.RxBytesLo;
    out->RxBytesHi = s.RxBytesHi;
    out->TxErrors = s.TxErr;
    out->RxErrors = s.RxErr;
    out->RxNoBuffer = s.RxNoBuf;
    out->TxDown = s.TxDown;
    out->RxNotUp = s.RxNotUp;
    out->RxSplit = 0;
    out->TxFullWaits = s.TxFullWaits;
}

static const XHCI_CM_NET_CALLBACKS ncCallbacks = {
    sizeof(XHCI_CM_NET_CALLBACKS), ncLinkChange, ncReceive, ncTxDone, ncStats
};
static const XHCI_CM_NET_CONFIG ncConfig = {
    sizeof(XHCI_CM_NET_CONFIG), NET_SMALL_MAX
};

/* PASSIVE_LEVEL. No lock taken or held, the core is private. */
RDCU_U32 RdcuNcCreate(const RDCU_NC_HOST *host, RDCU_NC **out)
{
    RDCU_NC *nc;
    volatile RDCU_U8 *bytes;
    RDCU_U32 i;

    *out = NULL;
    if (host->Size < sizeof(*host) || !host->Alloc || !host->Free ||
        !host->Lock || !host->Unlock || !host->NowMs || !host->Kick ||
        !host->CopyPacket || !host->Indicate || !host->IndicateDone ||
        !host->SendDone || !host->SendResources || !host->LinkStatus) {
        return RDCU_NC_FAILURE;
    }
    nc = host->Alloc(host->EdgeContext, sizeof(*nc));
    if (!nc) {
        return RDCU_NC_FAILURE;
    }
    bytes = (RDCU_U8 *)nc;
    for (i = 0; i < sizeof(*nc); ++i) {
        bytes[i] = 0;
    }
    nc->Host = *host;
    nc->Link.Size = sizeof(nc->Link);
    nc->Link.MaxFrame = NET_SMALL_MAX;
    nc->Stats.Size = sizeof(nc->Stats);
    nc->Lookahead = NET_MTU_DEFAULT;
    NetTxInit(&nc->TxFrame);
    /* A standard Ethernet frame fits in one descriptor. */
    NetRxInit(&nc->RxFrame, NULL, 0);
    *out = nc;
    return RDCU_NC_OK;
}

/* PASSIVE_LEVEL after rundown. No lock taken or held. */
void RdcuNcDestroy(RDCU_NC *nc)
{
    nc->Host.Free(nc->Host.EdgeContext, nc, sizeof(*nc));
}

/* <= DISPATCH_LEVEL. Serialises lifecycle steps; no lock held at entry. */
static unsigned ncBeginStep(RDCU_NC *nc)
{
    unsigned available;

    NcLock(nc);
    available = !nc->StepBusy;
    if (available) {
        nc->StepBusy = 1;
    }
    NcUnlock(nc);
    return available;
}

/* <= DISPATCH_LEVEL. Core lock held at entry and released here. */
static RDCU_U32 ncEndStep(RDCU_NC *nc, RDCU_U32 status)
{
    nc->StepBusy = 0;
    NcUnlock(nc);
    return status;
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry or while
 * posting or polling service requests, which may invoke a callback. */
#if defined(XHCI_FLAVOUR_QEMU)
RDCU_U32 RdcuNcAttachStepTrace(RDCU_NC *nc, RDCU_LK *lk,
                              RDCU_NC_ATTACH_TRACE *trace)
#else
RDCU_U32 RdcuNcAttachStep(RDCU_NC *nc, RDCU_LK *lk)
#endif
{
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_INFO info;
    RDCU_U32 now, request;
    long status;
    unsigned i;

    if (!ncBeginStep(nc)) {
        return RDCU_NC_PENDING;
    }

    NcLock(nc);
    if (nc->State == NcIdle) {
        if (!RdcuLkReady(lk, &table)) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        nc->Table = table;
        nc->Lookup = lk;
        nc->MacStart = nc->Host.NowMs(nc->Host.EdgeContext);
#if defined(XHCI_FLAVOUR_QEMU)
        if (trace && !trace->SawTable) {
            trace->TableMs = nc->MacStart - trace->StartMs;
            trace->SawTable = 1;
        }
#endif
        nc->State = NcMac;
    }
    if (nc->Lookup != lk || RdcuLkGone(lk)) {
        return ncEndStep(nc, RDCU_NC_FAILURE);
    }
    if (nc->State == NcMac) {
        now = nc->Host.NowMs(nc->Host.EdgeContext);
        if (now - nc->MacStart >= 5000UL) {
            nc->State = NcFailed;
            return ncEndStep(nc, RDCU_NC_FAILURE);
        }
        info.Size = sizeof(info);
        if (nc->Table.QueryInfo(nc->Table.Header.Context, &info) !=
            XHCI_CM_NET_OK) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        for (i = 0; i < sizeof(info.Mac) && info.Mac[i] == 0; ++i) {
        }
        if (i == sizeof(info.Mac)) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        for (i = 0; i < sizeof(info.Mac); ++i) {
            nc->Link.Mac[i] = info.Mac[i];
        }
        nc->Link.Mbps = info.LinkMbps;
        nc->PeerStns = info.PeerPrtcstns;
#if defined(XHCI_FLAVOUR_QEMU)
        if (trace && !trace->SawMac) {
            trace->MacMs = nc->Host.NowMs(nc->Host.EdgeContext) - trace->StartMs;
            trace->SawMac = 1;
        }
#endif
        nc->State = NcOpening;
        NcUnlock(nc);
        request = RdcuLkServiceOpen(lk, &ncCallbacks, nc, &ncConfig);
        NcLock(nc);
        if (request == RDCU_NC_PENDING) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        if (request != RDCU_NC_OK) {
            nc->State = NcFailed;
        }
    }
    if (nc->State == NcOpening) {
        NcUnlock(nc);
        request = RdcuLkServiceDone(lk, &status);
        NcLock(nc);
        if (!request) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        if (status == XHCI_CM_NET_OK) {
            nc->State = NcOpen;
            if (nc->LinkDirty || nc->RxCount) {
                NcKick(nc);
            }
        } else {
            nc->State = NcFailed;
        }
    }
    return ncEndStep(nc, nc->State == NcOpen ? RDCU_NC_OK : RDCU_NC_FAILURE);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* <= DISPATCH_LEVEL. Caller holds no core or lookup lock. */
RDCU_U32 RdcuNcAttachStep(RDCU_NC *nc, RDCU_LK *lk)
{
    return RdcuNcAttachStepTrace(nc, lk, NULL);
}
#endif

/* <= DISPATCH_LEVEL. Core lock held at entry and released here.
 * StepBusy stays set across the optional log callback. */
static RDCU_U32 ncRetryClose(RDCU_NC *nc, RDCU_U32 status)
{
    nc->State = NcStopping;
    if (!nc->CloseLogged && nc->Host.Log) {
        nc->CloseLogged = 1;
        NcUnlock(nc);
        nc->Host.Log(nc->Host.EdgeContext, "ServiceClose", status);
        NcLock(nc);
    }
    return ncEndStep(nc, RDCU_NC_PENDING);
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry or while
 * posting or polling service requests. The caller owns the lookup.
 * The edge keeps calling RdcuNcRun from its timer during PENDING. */
RDCU_U32 RdcuNcDetachStep(RDCU_NC *nc)
{
    RDCU_LK *lk;
    RDCU_U32 done;
    long status;

    if (!ncBeginStep(nc)) {
        return RDCU_NC_PENDING;
    }
    NcLock(nc);
    lk = nc->Lookup;
    if (nc->State == NcOpening) {
        /* On REVOKED the 95 lookup must complete a pending Open locally
         * with a non-OK status. */
        NcUnlock(nc);
        done = RdcuLkServiceDone(lk, &status);
        NcLock(nc);
        if (!done) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        nc->State = status == XHCI_CM_NET_OK ? NcOpen : NcFailed;
    }
    if (nc->State == NcOpen) {
        nc->State = NcStopping;
        ncLinkDown(nc);
        if (nc->LinkDirty || nc->TxReady || nc->Resources) {
            NcKick(nc);
        }
    }
    if (nc->State == NcStopping) {
        if (nc->TxBusy) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        nc->State = NcClosing;
        NcUnlock(nc);
        done = RdcuLkServiceClose(lk);
        NcLock(nc);
        if (done == RDCU_NC_PENDING) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        if (done != RDCU_NC_OK) {
            return ncRetryClose(nc, done);
        }
    }
    if (nc->State == NcClosing) {
        NcUnlock(nc);
        done = RdcuLkServiceDone(lk, &status);
        NcLock(nc);
        if (!done) {
            return ncEndStep(nc, RDCU_NC_PENDING);
        }
        if (status != XHCI_CM_NET_OK) {
            return ncRetryClose(nc, (RDCU_U32)status);
        }
    }

    nc->State = NcClosed;
    if (nc->Running || nc->TxCount || nc->LinkDirty || nc->Resources) {
        if (nc->LinkDirty || nc->TxReady || nc->Resources) {
            NcKick(nc);
        }
        return ncEndStep(nc, RDCU_NC_PENDING);
    }
    nc->CloseLogged = 0;
    nc->RxCount = 0;
    nc->Lookup = NULL;
    nc->State = NcIdle;
    return ncEndStep(nc, RDCU_NC_OK);
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry. */
RDCU_U32 RdcuNcIsAttached(const RDCU_NC *nc)
{
    RDCU_U32 attached;

    NcLock(nc);
    attached = nc->State == NcOpen;
    NcUnlock(nc);
    return attached;
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry or during
 * CopyPacket. The busy flag serialises the table's single reservation.
 * A send refused with SEND_FULL while TxBusy is set marks TxBlocked.
 * The owner schedules SendResources through RdcuNcRun when it clears
 * TxBusy after a successful commit, an abort or a failed commit. */
RDCU_U32 RdcuNcSend(RDCU_NC *nc, RDCU_NC_TOKEN token, RDCU_U32 len)
{
    XHCI_CM_NET_TOKEN reservation;
    PVOID buf;
    ULONG count, why, length, id;
    PVOID context;
    unsigned epoch, blocked;
    RDCU_U32 result = RDCU_NC_SEND_DOWN;

    NcLock(nc);
    if (nc->State != NcOpen || !nc->Link.LinkUp || RdcuLkGone(nc->Lookup)) {
        ++nc->Stats.TxDown;
        NcUnlock(nc);
        return RDCU_NC_SEND_DOWN;
    }

    count = NetTxFrames(len, NET_SMALL_MAX, nc->PeerStns, &why);
    if (count != 1) {
        /* The edge completes SEND_DOWN with OK. Count the bad length here. */
        ++nc->Stats.TxErr;
        NcUnlock(nc);
        return RDCU_NC_SEND_DOWN;
    }
    context = nc->Table.Header.Context;
    if (nc->TxBusy || nc->TxCount == NC_DEPTH ||
        nc->Table.TxReserve(context, count, &buf, &reservation) != count) {
        ++nc->Stats.TxFullWaits;
        nc->TxBlocked = 1;
        /* A completion already queued can free a slot in the software FIFO. */
        if (!nc->TxBusy && nc->TxCount == NC_DEPTH && nc->TxReady != 0) {
            nc->TxBlocked = 0;
            nc->Resources = 1;
            NcKick(nc);
        }
        NcUnlock(nc);
        return RDCU_NC_SEND_FULL;
    }

    nc->TxBusy = 1;
    epoch = nc->LinkEpoch;
    id = NetTxPacketId(&nc->TxFrame, nc->PeerStns);
    NcUnlock(nc);

    length = NetTxHeader(buf, len, 0, count, id);
    nc->Host.CopyPacket(nc->Host.EdgeContext, token, 0,
                        (RDCU_U8 *)buf + NET_HDR_LEN, len);

    NcLock(nc);
    if (nc->State != NcOpen || epoch != nc->LinkEpoch ||
        RdcuLkGone(nc->Lookup)) {
        /* With the lookup reference held, table calls stay safe after Gone.
         * Operations that can fail return 0 or E_STATE on revoke. */
        nc->Table.TxAbort(context, &reservation);
        ++nc->Stats.TxDown;
    } else if (nc->Table.TxCommit(context, &reservation, count, &length) !=
               XHCI_CM_NET_OK) {
        ++nc->Stats.TxErr;
    } else {
        /* The ring owns the copied bytes. Reserve can reap without TxDone. */
        nc->Tx[(nc->TxHead + nc->TxCount) % NC_DEPTH] = token;
        ++nc->TxCount;
        ++nc->TxReady;
        ++nc->Stats.TxOk;
        ncAddBytes(&nc->Stats.TxBytesLo, &nc->Stats.TxBytesHi, len);
        result = RDCU_NC_SEND_ACCEPTED;
    }
    nc->TxBusy = 0;
    blocked = nc->TxBlocked;
    if (blocked) {
        nc->TxBlocked = 0;
        nc->Resources = 1;
    }
    if (blocked || result == RDCU_NC_SEND_ACCEPTED) {
        NcKick(nc);
    }
    NcUnlock(nc);
    return result;
}

/* DISPATCH_LEVEL. Takes the core lock; none held at entry or across edge
 * calls. Running keeps the receive slot pinned until Indicate returns. */
void RdcuNcRun(RDCU_NC *nc)
{
    RDCU_NC_TOKEN token;
    NC_RX_SLOT *slot;
    unsigned rx, done, i, link, up, resources;
    void *context = nc->Host.EdgeContext;

    NcLock(nc);
    if (nc->Running || nc->State == NcOpening) {
        NcUnlock(nc);
        return;
    }
    nc->Running = 1;
    rx = nc->RxCount;
    done = nc->TxReady;
    link = nc->LinkDirty;
    up = nc->Link.LinkUp;
    nc->LinkDirty = 0;
    resources = nc->Resources;
    nc->Resources = 0;

    for (i = 0; i < rx; ++i) {
        slot = &nc->Rx[nc->RxHead];
        NcUnlock(nc);
        nc->Host.Indicate(context, slot->Data, slot->Len);
        NcLock(nc);
        nc->RxHead = (nc->RxHead + 1) % NC_DEPTH;
        --nc->RxCount;
    }
    NcUnlock(nc);

    if (rx) {
        nc->Host.IndicateDone(context);
    }
    for (i = 0; i < done; ++i) {
        NcLock(nc);
        token = nc->Tx[nc->TxHead];
        nc->TxHead = (nc->TxHead + 1) % NC_DEPTH;
        --nc->TxCount;
        --nc->TxReady;
        NcUnlock(nc);
        nc->Host.SendDone(context, token, 1);
    }
    if (link) {
        nc->Host.LinkStatus(context, up);
    }
    if (resources) {
        nc->Host.SendResources(context);
    }

    NcLock(nc);
    nc->Running = 0;
    if (nc->RxCount || nc->TxReady || nc->LinkDirty || nc->Resources) {
        NcKick(nc);
    }
    NcUnlock(nc);
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry. */
void RdcuNcLinkInfo(RDCU_NC *nc, RDCU_NC_LINKINFO *out)
{
    NcLock(nc);
    *out = nc->Link;
    NcUnlock(nc);
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry. */
void RdcuNcGetStats(RDCU_NC *nc, RDCU_NC_STATS *out)
{
    NcLock(nc);
    *out = nc->Stats;
    NcUnlock(nc);
}
