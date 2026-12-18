/*
 * n5_data.c - xhcinet.sys's data path (design record 35 sections 7.2 to
 * 7.6 and 7.8): the send queue and its one sender, the reset, the receive
 * callback's reassembly, segmentation and indication, the link, and on
 * 98 SE and ME the deferral of every upcall to an NDIS timer's routine.
 *
 * Locks: TxLock over the send queue, the sender's flags and the reset's;
 * RxLock over the receive packets' free list and RxOut; UpLock (98 SE
 * and ME) over the deferred queues and the routine's flags, a leaf taken
 * under TxLock or alone. None is held across a call into NDIS's
 * completion or indication routines or into the connection manager. The
 * NET_RX and NET_SEG state is the receive callback's alone, which the
 * connection manager runs in one DPC.
 */

#include "rdcunet.h"
#include "rdcuplat.h"

#define NET_NEXT(p) (*(PNDIS_PACKET *)&(p)->MiniportReserved[0])
#if NET_DEFER
#define NET_DONE_STATUS(p) \
    (*(NDIS_STATUS *)&(p)->MiniportReserved[sizeof(PVOID)])
#endif

/* IRQL: any. */
/* The destination volatile: an optimising compiler (WDK 7.1's cl 15 at
 * /Oxs) otherwise turns the loop into a call to the C runtime's memcpy, an
 * import no driver here may carry. Pure: takes no lock, any may be held;
 * touches only the two buffers. */
VOID NetCopy(PUCHAR dst, const UCHAR *src, ULONG n)
{
    volatile UCHAR *d = (volatile UCHAR *)dst;

    while (n >= 4 && (((ULONG_PTR)d | (ULONG_PTR)src) & 3) == 0) {
        *(volatile ULONG *)d = *(const ULONG *)src;
        d += 4;
        src += 4;
        n -= 4;
    }
    while (n != 0) {
        *d = *src;
        d++;
        src++;
        n--;
    }
}

/* IRQL: any. */
/* The destination volatile: an optimising compiler (WDK 7.1's cl 15 at
 * /Oxs) otherwise turns the loop into a call to the C runtime's memset, an
 * import no driver here may carry. Pure: takes no lock, any may be held;
 * touches only the buffer. */
VOID NetZero(PVOID dst, ULONG n)
{
    volatile UCHAR *p = (volatile UCHAR *)dst;

    while (n != 0) {
        *p = 0;
        p++;
        n--;
    }
}

/* ------------------------------------------------------------------ */
/* The qemu flavour's checks                                           */
/* ------------------------------------------------------------------ */

#if NET_DIAG
/* A breach of the data path's invariants: counted, the first eight
 * logged with their value. IRQL: <= DISPATCH_LEVEL. Takes no lock itself;
 * runs under the caller's (TxLock from netDgAccept, RxLock from
 * netDgRxState, none from netDgComplete and netIndicateUp). */
static VOID netDgBad(PNET_ADAPTER a, const char *label, ULONG value)
{
    a->DgBad++;
    if (a->DgBad <= 8) {
        NetCmLog(a, label, value);
    }
}

/* Every 4096 upcalls, the sequence numbers and the counters. IRQL:
 * <= DISPATCH_LEVEL. Takes no lock; none held by its caller, netIndicateUp. */
static VOID netDgTick(PNET_ADAPTER a)
{
    ULONG n = a->DgIndSeq + a->DgCmpSeq;

    if ((LONG)(n - a->DgNextLog) < 0) {
        return;
    }
    a->DgNextLog = n + 4096UL;
    NetCmLog(a, "net.dg.ind", a->DgIndSeq);
    NetCmLog(a, "net.dg.cmp", a->DgCmpSeq);
    NetCmLog(a, "net.dg.acc", a->DgAccSeq);
    NetCmLog(a, "net.dg.cbup", a->DgCbUpcalls);
    NetCmLog(a, "net.dg.sendind", a->DgSendInInd);
    NetCmLog(a, "net.dg.bad", a->DgBad);
    NetCmLog(a, "net.dg.full", a->DgFull);
#if NET_DEFER
    NetCmLog(a, "net.dg.upruns", a->Upq.Runs);
#endif
}

/* An upcall about to be made. IRQL: any; takes no lock, none held by its
 * callers (netDgComplete, after its release, and netIndicateUp). */
static VOID netDgUpcall(PNET_ADAPTER a)
{
    if (a->DgInCb != 0) {
        a->DgCbUpcalls++;
    }
}

/* A send accepted: tracked until its completion; a packet accepted again
 * before that is a breach. TxLock held. IRQL: DISPATCH_LEVEL (TxLock held
 * by its one caller, NetSendPackets); takes no lock. */
static VOID netDgAccept(PNET_ADAPTER a, PNDIS_PACKET p)
{
    ULONG i;
    ULONG slot = NET_DIAG_SENDS;

    a->DgAccSeq++;
    if (a->DgInInd != 0) {
        a->DgSendInInd++;
    }
    for (i = 0; i < NET_DIAG_SENDS; i++) {
        if (a->DgSends[i] == p) {
            netDgBad(a, "net.dg.dupsend", a->DgAccSeq);
            return;
        }
        if (a->DgSends[i] == NULL && slot == NET_DIAG_SENDS) {
            slot = i;
        }
    }
    if (slot == NET_DIAG_SENDS) {
        a->DgFull++;
        return;
    }
    a->DgSends[slot] = p;
}

/* A send about to be completed: one not tracked (a second completion)
 * is a breach while the table never overflowed. No lock held. IRQL: <=
 * DISPATCH_LEVEL; takes TxLock around the table alone, released before
 * anything is called. */
static VOID netDgComplete(PNET_ADAPTER a, PNDIS_PACKET p)
{
    ULONG i;
    ULONG found = 0;

    NdisAcquireSpinLock(&a->TxLock);
    a->DgCmpSeq++;
    for (i = 0; i < NET_DIAG_SENDS; i++) {
        if (a->DgSends[i] == p) {
            a->DgSends[i] = NULL;
            found = 1;
            break;
        }
    }
    NdisReleaseSpinLock(&a->TxLock);
    if (!found && a->DgFull == 0) {
        netDgBad(a, "net.dg.cmpunk", a->DgCmpSeq);
    }
    netDgUpcall(a);
}

/* The receive packet's state, 1 from its take to its return. RxLock
 * held. IRQL: DISPATCH_LEVEL (RxLock held by its callers, netRxTake and
 * NetReturnPacket); takes no lock. */
static VOID netDgRxState(PNET_ADAPTER a, PNDIS_PACKET p, ULONG from,
                         ULONG to, const char *label)
{
    ULONG i;

    for (i = 0; i < a->RxPackets; i++) {
        if (a->RxAll[i] == p) {
            break;
        }
    }
    if (i == a->RxPackets) {
        netDgBad(a, label, 0xFFFFFFFFUL);
        return;
    }
    if (a->RxState[i] != from) {
        netDgBad(a, label, i);
    }
    a->RxState[i] = to;
}
#endif

/* ------------------------------------------------------------------ */
/* The upcalls, and their deferral on 98 SE and ME                     */
/* ------------------------------------------------------------------ */

/* One send completion made. IRQL: <= DISPATCH_LEVEL, no lock held. */
static VOID netSendUp(PNET_ADAPTER a, PNDIS_PACKET p, NDIS_STATUS status)
{
#if NET_DIAG
    netDgComplete(a, p);
#endif
#if NET_DP_TRACE
    if (status != NDIS_STATUS_SUCCESS) {
        NET_TRACE_COUNT(a->TraceSendFail);
    }
#endif
    NET_TRACE_SAMPLE({
        netEarlyTrace("net.dp.tx.complete", (ULONG)status);
        netEarlyTrace("net.dp.tx.sent", a->TxOk);
        netEarlyTrace("net.dp.tx.fail", a->TraceSendFail);
    });
    NdisMSendComplete(a->Handle, p, status);
}

/* One receive indication made: a packet of the pool filled with `len`
 * bytes, sent up with NDIS_STATUS_RESOURCES when the pool runs low, so
 * the protocols copy it and it is back on return, and a long split never
 * empties the pool. Always use RESOURCES on 98 FE or an unread 4.10
 * build. On FE, NDIS may give a packet indicated with SUCCESS back at
 * the return, without MiniportReturnPacket (record 0267 section 4.2.2). IRQL:
 * DISPATCH_LEVEL, no lock held. */
static VOID netIndicateUp(PNET_ADAPTER a, PNDIS_PACKET p, ULONG len,
                          ULONG low)
{
#if NET_DEFER
    if (a->CopyReceives) {
        low = 1;
    }
#endif
    NDIS_SET_PACKET_STATUS(p, low ? NDIS_STATUS_RESOURCES
                                  : NDIS_STATUS_SUCCESS);
#if NET_DIAG
    if (len < NET_ETH_HDR || len > a->MaxFrame) {
        netDgBad(a, "net.dg.len", len);
    }
    a->DgIndSeq++;
    netDgUpcall(a);
    a->DgInInd++;
#else
    UNREFERENCED_PARAMETER(len);
#endif
    NET_TRACE_SAMPLE({
        netEarlyTrace("net.dp.rx.ind.len", len);
        netEarlyTrace("net.dp.rx.ind.status", (ULONG)NDIS_GET_PACKET_STATUS(p));
    });
    NdisMIndicateReceivePacket(a->Handle, &p, 1);
#if NET_DIAG
    a->DgInInd--;
    netDgTick(a);
#endif
    if (low) {
        NetReturnPacket(a, p);
    }
}

#if NET_DEFER
/*
 * Why the upcalls are deferred on 98 SE and ME (record 35 section 7.8):
 * made straight from the connection manager's service DPC, a kernel DPC
 * that NTKERN runs, the indications and completions faulted the 98
 * TCP/IP (exceptions 0E in MSTCP) under sustained traffic with this
 * driver's own state intact, as the usb-wdm-free network drivers' did
 * from their USB completions until the same change there
 * (the 98 SE TCP/IP record in that repository). An NDIS
 * miniport timer's routine runs in NDIS's own context. Why the DPC
 * context is unsafe was not read: no Microsoft binary is.
 */

/* The completed sends' link (net_upq.h). IRQL: any; pure, no lock; called
 * through NetUpqDone by netUpDone with UpLock held. */
static PVOID *netUpLink(PVOID item)
{
    return (PVOID *)&((PNDIS_PACKET)item)->MiniportReserved[0];
}

/* Sets the timer the queues asked for: the other one from the last set,
 * since a routine that has just found the queues empty may not have
 * returned yet. UpLock held. IRQL: DISPATCH_LEVEL (UpLock held by its
 * callers); takes no lock. */
static VOID netUpSet(PNET_ADAPTER a)
{
    NdisMSetTimer(&a->UpTimer[a->UpNext], 0);
    a->UpNext ^= 1UL;
}

/* Arm for adapter-local control work using the data queue's timer state.
 * IRQL: DISPATCH_LEVEL, UpLock held, no lock taken. */
static VOID netUpKick(PNET_ADAPTER a)
{
    if (!a->Upq.Armed && !a->Upq.Stopped) {
        a->Upq.Armed = 1;
        netUpSet(a);
    }
}

/* Publish LinkUp with its pending indication before a receive can queue
 * behind it. IRQL: DISPATCH_LEVEL, TxLock held; takes UpLock under it. */
VOID NetUpMedia(PNET_ADAPTER a, BOOLEAN up)
{
    NdisAcquireSpinLock(&a->UpLock);
    a->UpMedia = up ? NDIS_STATUS_MEDIA_CONNECT : NDIS_STATUS_MEDIA_DISCONNECT;
    a->LinkUp = up ? 1UL : 0UL;
    netUpKick(a);
    NdisReleaseSpinLock(&a->UpLock);
}

/* Only one power set is outstanding. A further sleep request can arrive
 * with delivery already stopped, so open the queue for this final drain.
 * IRQL: PASSIVE_LEVEL, no lock at entry; takes UpLock. */
VOID NetUpPowerDone(PNET_ADAPTER a, NDIS_STATUS status, ULONG stop)
{
    NdisAcquireSpinLock(&a->UpLock);
    a->UpPowerStatus = status;
    a->UpPowerStop = stop;
    a->UpPowerPending = 1;
    if (NetUpqResume(&a->Upq) == 1) {
        netUpSet(a);
    } else {
        netUpKick(a);
    }
    NdisReleaseSpinLock(&a->UpLock);
}

/* An assembled Ethernet frame copied into the ring for the routine, which
 * passes it up (split when longer than the maximum) as the receive
 * callback does elsewhere; refused and counted when the ring is full.
 * The receive packets are taken only by the routine, so a burst between
 * two of its runs costs ring bytes, not packets of the pool. IRQL:
 * DISPATCH_LEVEL (the receive callback). Takes UpLock, released before it
 * returns; no lock held at entry (NetCbReceive takes none). */
static VOID netUpRx(PNET_ADAPTER a, const UCHAR *frame, ULONG len)
{
    ULONG r;

    NdisAcquireSpinLock(&a->UpLock);
    r = NetUpqRx(&a->Upq, frame, len, a->UpGen);
    if (r == 1) {
        netUpSet(a);
    }
    NdisReleaseSpinLock(&a->UpLock);
    if (r == 2) {
        a->RxNoBuffer++;
        NET_TRACE_COUNT(a->TraceRxDropOther);
        NET_TRACE_EVENT(len == 0 || len > a->Upq.Size ?
                        "net.dp.rx.drop.ringlen" : "net.dp.rx.drop.ring", len);
#if NET_DP_TRACE
    } else {
        NET_TRACE_EVENT("net.dp.rx.queued", len);
#endif
    }
}

/* A completed send queued for the routine, in order. IRQL:
 * <= DISPATCH_LEVEL. Takes UpLock, released before it returns; no lock held
 * at entry (netSendDone). */
static VOID netUpDone(PNET_ADAPTER a, PNDIS_PACKET p, NDIS_STATUS status)
{
    NET_DONE_STATUS(p) = status;
    NdisAcquireSpinLock(&a->UpLock);
    if (NetUpqDone(&a->Upq, p, netUpLink) == 1) {
        netUpSet(a);
    }
    NdisReleaseSpinLock(&a->UpLock);
}

/* The reset's completion, queued behind every send completion queued
 * before it; the reset gate stays closed until the routine has made it.
 * TxLock held (UpLock is taken under it, never the other way). IRQL:
 * DISPATCH_LEVEL (TxLock held by its callers, netTxEnd and NetReset); takes
 * UpLock under it. */
static VOID netUpReset(PNET_ADAPTER a)
{
    NdisAcquireSpinLock(&a->UpLock);
    if (NetUpqReset(&a->Upq) == 1) {
        netUpSet(a);
    }
    NdisReleaseSpinLock(&a->UpLock);
}

static VOID netDeliver(PNET_ADAPTER a, const UCHAR *pkt, ULONG len);

/*
 * Serialized link status precedes the next frame and a power completion
 * follows the drain. Each data pass delivers queued send completions, the
 * oldest frame (dropped once a halt or D3 began), then the reset completion
 * and sends gathered behind its gate. Until the queues are empty they
 * ask for no timer (a timer set again from inside its own routine is not
 * relied on), and what is queued meanwhile is delivered here. The final
 * release of UpLock is its last access to the adapter.
 * IRQL: DISPATCH_LEVEL (an NDIS timer routine); no lock held at entry or
 * exit; takes UpLock for each queue step and TxLock for the reset gate,
 * each released before the upcall that follows.
 */
static VOID netUpcalls(PVOID s1, PVOID ctx, PVOID s2, PVOID s3)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    PVOID item;
    PNDIS_PACKET done;
    PNDIS_PACKET next;
    const UCHAR *frame;
    ULONG len;
    ULONG tag;
    ULONG gen;
    ULONG more;
    ULONG reset;
    ULONG resumed;
    NDIS_STATUS status;

    UNREFERENCED_PARAMETER(s1);
    UNREFERENCED_PARAMETER(s2);
    UNREFERENCED_PARAMETER(s3);
    NdisAcquireSpinLock(&a->UpLock);
    NetUpqEnter(&a->Upq);
    NdisReleaseSpinLock(&a->UpLock);
    for (;;) {
        NdisAcquireSpinLock(&a->UpLock);
        if (a->Serialized) {
            if (a->Upq.Stopped) {
                /* D3 completed. D0 or halt can arm for work left here. */
                a->Upq.Armed = 0;
                a->Upq.Running = 0;
                NdisReleaseSpinLock(&a->UpLock);
                return;
            }
            /* NDIS must see D0 before its link indication, and the D3
             * disconnect before delivery stops. */
            if (a->UpPowerPending && (!a->UpPowerStop || a->UpMedia == 0) &&
                !NetUpqPending(&a->Upq)) {
                status = a->UpPowerStatus;
                a->UpPowerPending = 0;
                resumed = !a->UpPowerStop && status == NDIS_STATUS_SUCCESS;
                if (a->UpPowerStop) {
                    NetUpqStop(&a->Upq);
                }
                NdisReleaseSpinLock(&a->UpLock);
                if (resumed) {
                    /* Pair the D0 state change with worker admission. */
                    NdisAcquireSpinLock(&a->TxLock);
                    a->PowerD3 = 0;
                    NdisReleaseSpinLock(&a->TxLock);
                }
                NdisMSetInformationComplete(a->Handle, status);
                if (resumed) {
                    /* A deferred startup Open can run again in D0. */
                    (VOID)KeSetEvent(&a->WorkEvent, IO_NO_INCREMENT, FALSE);
                }
                continue;
            }
            if (a->UpMedia != 0 && (!a->UpPowerPending || a->UpPowerStop)) {
                status = a->UpMedia;
                a->UpMedia = 0;
                NdisReleaseSpinLock(&a->UpLock);
                NET_TRACE_EVENT("net.dp.media.timer", status);
                NdisMIndicateStatus(a->Handle, status, NULL, 0);
                NdisMIndicateStatusComplete(a->Handle);
                continue;
            }
        }
        more = NetUpqTake(&a->Upq, &item, &reset, &frame, &len, &tag);
        gen = a->UpGen;
        NdisReleaseSpinLock(&a->UpLock);
        if (!more) {
            return;
        }
        done = (PNDIS_PACKET)item;

        while (done != NULL) {
            next = NET_NEXT(done);
            NET_NEXT(done) = NULL;
            netSendUp(a, done, NET_DONE_STATUS(done));
            done = next;
        }
        if (frame != NULL) {
            /* A frame from before a D3 is never passed up after it. */
            if (tag == gen && !a->Halting && !a->PowerD3) {
                netDeliver(a, frame, len);
#if NET_DP_TRACE
            } else {
                NET_TRACE_COUNT(a->TraceRxDropOther);
                NET_TRACE_EVENT("net.dp.rx.drop.stale", len);
#endif
            }
            NdisAcquireSpinLock(&a->UpLock);
            NetUpqRxPop(&a->Upq);
            NdisReleaseSpinLock(&a->UpLock);
        }
        if (reset) {
            /* The gate retired before the upcall, as netTxEnd does, so a
             * reset NDIS issues from inside it keeps its own gate. */
            NdisAcquireSpinLock(&a->TxLock);
            a->ResetGate = 0;
            NdisReleaseSpinLock(&a->TxLock);
            NdisMResetComplete(a->Handle, NDIS_STATUS_SUCCESS, FALSE);
            NetCmLog(a, "net.reset.done", 1);
            NetServe(a);
        }
    }
}

/* MiniportInitialize, after NdisMSetAttributesEx: the choice, the lock
 * and, on 98 SE and ME, the frame ring (512 KiB, the most one pass of the
 * connection manager's 128-frame receive ring carries, halved while it
 * cannot be had, down to 128 KiB, which holds the largest frame twice)
 * and the two timers. IRQL: PASSIVE_LEVEL. Takes no lock; none held by
 * netInitialize; UpLock is allocated here before the queue is shared. */
NDIS_STATUS NetUpInit(PNET_ADAPTER a)
{
    NDIS_PHYSICAL_ADDRESS high = NDIS_PHYSICAL_ADDRESS_CONST(-1, -1);
    ULONG size;

    NdisAllocateSpinLock(&a->UpLock);
    a->UpRing = NULL;
    a->UpRingSize = 0;
    NetUpqInit(&a->Upq, NULL, 0);
    a->Defer = (!a->Serialized && RdcuPlatIsNt() &&
                IoIsWdmVersionAvailable(1, 0x10)) ? 0UL : 1UL;
    if (!a->Defer) {
        return NDIS_STATUS_SUCCESS;
    }
    for (size = NET_UP_RING_MAX; size >= NET_UP_RING_MIN; size /= 2) {
        if (NdisAllocateMemory((PVOID *)&a->UpRing, size, 0, high) ==
            NDIS_STATUS_SUCCESS) {
            a->UpRingSize = size;
            break;
        }
        a->UpRing = NULL;
    }
    if (a->UpRing == NULL) {
        return NDIS_STATUS_RESOURCES;
    }
    NetUpqInit(&a->Upq, a->UpRing, a->UpRingSize);
    NdisMInitializeTimer(&a->UpTimer[0], a->Handle, netUpcalls, a);
    NdisMInitializeTimer(&a->UpTimer[1], a->Handle, netUpcalls, a);
    return NDIS_STATUS_SUCCESS;
}

/* The frame ring freed (netFreeAdapter). IRQL: PASSIVE_LEVEL. Takes no
 * lock; none held by its caller, netFreeAdapter. */
VOID NetUpFree(PNET_ADAPTER a)
{
    if (a->UpRing != NULL) {
        NdisFreeMemory(a->UpRing, a->UpRingSize, 0);
        a->UpRing = NULL;
    }
}

/* Until no timer is set and the routine is not running. IRQL:
 * PASSIVE_LEVEL. Takes UpLock for each look and sleeps with it released; no
 * lock held at entry (netUpQuiesce). */
static VOID netUpWait(PNET_ADAPTER a)
{
    ULONG busy;

    for (;;) {
        NdisAcquireSpinLock(&a->UpLock);
        busy = NetUpqBusy(&a->Upq);
        NdisReleaseSpinLock(&a->UpLock);
        if (!busy) {
            break;
        }
        NdisMSleep(1000);
    }
}

/*
 * A D3's or a halt's quiescence (after Close and the sends quiet): a
 * timer set again for anything queued while delivery was stopped; then,
 * however long it takes, until the routine has made every queued
 * completion and returned and no timer is set, logged as `label` every
 * NET_UP_HALT_MS of waiting; the queues stopped in that same locked step,
 * so no timer is asked for after it; then both timers cancelled and a
 * routine still returning waited for. Nothing is completed here.
 * IRQL: PASSIVE_LEVEL.
 * No lock held at entry (NetUpQuiet, NetUpStop). Takes UpLock for queue
 * steps, released before logging, sleeping, cancelling timers and
 * netUpWait.
 */
static VOID netUpQuiesce(PNET_ADAPTER a, const char *label)
{
    BOOLEAN c0 = FALSE;
    BOOLEAN c1 = FALSE;
    ULONG quiet;
    ULONG waited;

    NdisAcquireSpinLock(&a->UpLock);
    if (NetUpqResume(&a->Upq) == 1) {
        netUpSet(a);
    }
    NdisReleaseSpinLock(&a->UpLock);
    for (waited = 1;; waited++) {
        NdisAcquireSpinLock(&a->UpLock);
        if (a->Serialized && (a->UpMedia != 0 || a->UpPowerPending ||
                             (a->Upq.Stopped && NetUpqPending(&a->Upq)))) {
            /* A D3 completion may have stopped the timer after resume. */
            if (NetUpqResume(&a->Upq) == 1) {
                netUpSet(a);
            } else {
                netUpKick(a);
            }
            quiet = 0;
        } else {
            quiet = NetUpqQuiesce(&a->Upq);
        }
        NdisReleaseSpinLock(&a->UpLock);
        if (quiet) {
            break;
        }
        if (waited % NET_UP_HALT_MS == 0) {
            NetCmLog(a, label, waited);
        }
        NdisMSleep(1000);
    }
    NdisMCancelTimer(&a->UpTimer[0], &c0);
    NdisMCancelTimer(&a->UpTimer[1], &c1);
    if (c0 || c1) {
        NdisAcquireSpinLock(&a->UpLock);
        NetUpqCancelled(&a->Upq);
        NdisReleaseSpinLock(&a->UpLock);
    }
    netUpWait(a);
}

/* A D3 asked (OID_PNP_SET_POWER, with PowerD3 set): the frames queued
 * so far are of the old generation and never passed up, even if the
 * routine runs only after the D0. IRQL: <= DISPATCH_LEVEL, TxLock held
 * (UpLock under it). */
VOID NetUpSleep(PNET_ADAPTER a)
{
    if (a->Defer) {
        NdisAcquireSpinLock(&a->UpLock);
        a->UpGen++;
        NdisReleaseSpinLock(&a->UpLock);
    }
}

/* A deserialized D3 (the adapter's thread, after sends are quiet): the request
 * stays pending until the routine has made every queued completion (the
 * frames dropped) and both timers are cancelled, as OID_PNP_SET_POWER
 * asks before a sleep state; delivery stays stopped until NetUpWake.
 * IRQL: PASSIVE_LEVEL. Takes no lock itself (netUpQuiesce takes UpLock for
 * short steps); none held at entry (netWorker). */
VOID NetUpQuiet(PNET_ADAPTER a)
{
    if (a->Defer) {
        netUpQuiesce(a, "net.up.d3.wait");
    }
}

/* The D0 (the adapter's thread, before Open): delivery again, a timer set
 * for anything queued while asleep. IRQL: PASSIVE_LEVEL. Takes UpLock,
 * released before it returns; no lock held at entry (netWorker). */
VOID NetUpWake(PNET_ADAPTER a)
{
    if (!a->Defer) {
        return;
    }
    NdisAcquireSpinLock(&a->UpLock);
    if (NetUpqResume(&a->Upq) == 1) {
        netUpSet(a);
    } else if (a->Serialized && (a->UpMedia != 0 || a->UpPowerPending)) {
        netUpKick(a);
    }
    NdisReleaseSpinLock(&a->UpLock);
}

/*
 * MiniportHalt, after Close and the sends quiet, so nothing more is
 * queued: what is queued goes up from the routine as every upcall here
 * does (the frames dropped, Halting is set), however long that takes -
 * no send is completed from the halt itself - then the timers cancelled
 * and never set again (netUpQuiesce). IRQL: PASSIVE_LEVEL.
 * Takes no lock itself (netUpQuiesce takes UpLock for short steps); none
 * held at entry (netHalt).
 */
VOID NetUpStop(PNET_ADAPTER a)
{
    if (!a->Defer) {
        return;
    }
    netUpQuiesce(a, "net.up.halt.wait");
    NetCmLog(a, "net.up.runs", a->Upq.Runs);
    NetCmLog(a, "net.up.refused", a->Upq.Refused);
}
#endif

/* A send's completion: made now, or on 98 SE and ME queued for the
 * routine. IRQL: <= DISPATCH_LEVEL, no lock held. */
static VOID netSendDone(PNET_ADAPTER a, PNDIS_PACKET p, NDIS_STATUS status)
{
#if NET_DEFER
    if (a->Defer) {
        netUpDone(a, p, status);
        return;
    }
#endif
    netSendUp(a, p, status);
}

/* ------------------------------------------------------------------ */
/* Send                                                                */
/* ------------------------------------------------------------------ */

/* IRQL: <= DISPATCH_LEVEL; no lock held (it completes each packet through
 * netSendDone); the list is the caller's, detached. */
static VOID netCompleteList(PNET_ADAPTER a, PNDIS_PACKET list,
                            NDIS_STATUS status)
{
    PNDIS_PACKET next;

    while (list != NULL) {
        next = NET_NEXT(list);
        NET_NEXT(list) = NULL;
        netSendDone(a, list, status);
        list = next;
    }
}

/* Detaches the whole queue; TxLock held. IRQL: DISPATCH_LEVEL (TxLock held
 * by its callers); takes no lock. */
static PNDIS_PACKET netDetach(PNET_ADAPTER a)
{
    PNDIS_PACKET list = a->TxHead;

    a->TxHead = NULL;
    a->TxTail = NULL;
    return list;
}

static VOID netResetDone(PNET_ADAPTER a);

/*
 * The end of one context's completion work (TxActive raised under TxLock
 * when it took its packets): TxLock held on entry, released here. When
 * it is the last and a reset waits, the reset completes, once, while this
 * context still counts in TxActive, so a halt cannot free the adapter
 * under it; a reset NDIS issues meanwhile is completed the same way. The
 * release of TxLock is the context's last access to the adapter here.
 * Returns 1 when the adapter is halting, so the caller touches it no
 * more. IRQL: <= DISPATCH_LEVEL.
 */
static ULONG netTxEnd(PNET_ADAPTER a)
{
    ULONG halting;

    while (a->TxActive == 1 && a->ResetPending) {
        a->ResetPending = 0;
#if NET_DEFER
        if (a->Defer) {
            netUpReset(a);
            continue;
        }
#endif
        a->ResetGate = 0;
        NdisReleaseSpinLock(&a->TxLock);
        netResetDone(a);
        NdisAcquireSpinLock(&a->TxLock);
    }
    a->TxActive--;
    halting = a->Halting;
    NdisReleaseSpinLock(&a->TxLock);
    return halting;
}

/* Completes every queued send with status. IRQL: <= DISPATCH_LEVEL. Takes
 * TxLock around the detach and again for netTxEnd, which releases it; no
 * lock held at entry or on return (netSendsQuiet). */
VOID NetFlushSends(PNET_ADAPTER a, NDIS_STATUS status)
{
    PNDIS_PACKET list;

    NdisAcquireSpinLock(&a->TxLock);
    list = netDetach(a);
    a->TxActive++;
    NdisReleaseSpinLock(&a->TxLock);
    netCompleteList(a, list, status);
    NdisAcquireSpinLock(&a->TxLock);
    (VOID)netTxEnd(a);
}

/* The reset's completion, from the last context completing sends: at
 * DISPATCH_LEVEL with no spin lock held (record 35 section 7.5). The
 * queue that gathered behind the gate is served by that context's own
 * loop (NetServe) once it is done. IRQL: <= DISPATCH_LEVEL at entry, raised
 * here to DISPATCH_LEVEL for NdisMResetComplete; no lock held, none taken. */
static VOID netResetDone(PNET_ADAPTER a)
{
    KIRQL old;

    KeRaiseIrql(DISPATCH_LEVEL, &old);
    NdisMResetComplete(a->Handle, NDIS_STATUS_SUCCESS, FALSE);
    KeLowerIrql(old);
    NetCmLog(a, "net.reset.done", 0);
}

#define NET_SENT        0UL
#define NET_FULL        1UL
#define NET_FAILED      2UL
#define NET_NOMAP       3UL     /* a send buffer could not be mapped      */

/* Frames one packet into a reservation and posts it (section 7.2).
 * IRQL: <= DISPATCH_LEVEL; the queue's one sender. Takes no lock: TxLock is
 * released before it (NetServe), TxServing keeping the queue's one sender. */
static ULONG netSendOne(PNET_ADAPTER a, PNDIS_PACKET p, ULONG stns)
{
    PUCHAR bufs[NET_FRAMES_MAX];
    ULONG lens[NET_FRAMES_MAX];
    XHCI_CM_NET_TOKEN token;
    PNDIS_BUFFER b;
    PVOID va;
    UINT total;
    UINT blen;
    ULONG m;
    ULONG k;
    ULONG id;
    ULONG why;
    ULONG left;
    ULONG take;
    ULONG reserved;
    ULONG posted;
    PUCHAR dst;
    const UCHAR *src;
    UINT have;

    NdisQueryPacket(p, NULL, NULL, &b, &total);
    m = NetTxFrames((ULONG)total, a->MaxFrame, stns, &why);
    if (m == 0) {
        a->TxDrops[why]++;
        NET_TRACE_SAMPLE({
            netEarlyTrace("net.dp.tx.drop.size", (ULONG)total);
            netEarlyTrace("net.dp.tx.drop.size.why", why);
        });
        if (why == NET_TXDROP_PEER && !a->BigLogged) {
            a->BigLogged = 1;
            NetCmLog(a, "net.peer.nobig", (ULONG)total);
        }
        return NET_FAILED;
    }
    reserved = NetCmIfReserve(&a->Cm, m, bufs, &token);
    NET_TRACE_EVENT("net.dp.tx.cm.reserve", reserved);
    if (!reserved) {
        return NET_FULL;
    }
    id = NetTxPacketId(&a->Tx, stns);

    src = NULL;
    have = 0;
    for (k = 0; k < m; k++) {
        lens[k] = NetTxHeader(bufs[k], (ULONG)total, k, m, id);
        left = lens[k] - NET_HDR_LEN;
        dst = bufs[k] + NET_HDR_LEN;
        while (left != 0) {
            while (have == 0) {
                if (b == NULL) {
                    NetCmIfAbort(&a->Cm, &token);
                    a->TxErrors++;
                    return NET_FAILED;
                }
#if defined(NDIS51_MINIPORT)
                /* The caller's buffer, which may have no system mapping:
                 * on NT the plain macro maps it through
                 * MmGetSystemAddressForMdl, which bug checks when it
                 * cannot. The NDIS 5.0 image (98 SE to 7) has no Safe
                 * form and keeps the plain one. */
                NdisQueryBufferSafe(b, &va, &blen, NormalPagePriority);
                if (va == NULL) {
                    NetCmIfAbort(&a->Cm, &token);
                    a->TxErrors++;
                    return NET_NOMAP;
                }
#else
                NdisQueryBuffer(b, &va, &blen);
#endif
                src = (const UCHAR *)va;
                have = blen;
                NdisGetNextBuffer(b, &b);
            }
            take = left;
            if (take > (ULONG)have) {
                take = (ULONG)have;
            }
            NetCopy(dst, src, take);
            dst += take;
            src += take;
            have -= (UINT)take;
            left -= take;
        }
    }
    posted = NetCmIfCommit(&a->Cm, &token, m, lens);
    NET_TRACE_EVENT("net.dp.tx.cm.commit", posted);
    if (!posted) {
        a->TxErrors++;
        return NET_FAILED;
    }
    a->TxOk++;
    a->TxBytes += (ULONG)total;
    return NET_SENT;
}

/*
 * Serves the queue: one sender at a time (TxServing, held until its
 * packet is completed), the head packet framed and committed with TxLock
 * released and completed with no lock held. Every context that completes
 * sends counts itself in TxActive from the moment it takes them until
 * they are completed, so a reset completes, and a halt frees, only after
 * the last of them. A full ring leaves the packet at the head until
 * TxDone serves again; work that arrives while a sender serves sets
 * TxKick, which the sender reads under the lock before it stops.
 * IRQL: <= DISPATCH_LEVEL.
 */
VOID NetServe(PNET_ADAPTER a)
{
    PNDIS_PACKET p;
    PNDIS_PACKET list;
    ULONG stns;
    ULONG r;
    ULONG down;
    ULONG reset;
    NDIS_STATUS status;

    for (;;) {
        NdisAcquireSpinLock(&a->TxLock);
        if (a->TxServing || a->ResetGate) {
            a->TxKick = 1;
            NdisReleaseSpinLock(&a->TxLock);
            return;
        }
        p = a->TxHead;
        if (p == NULL) {
            NdisReleaseSpinLock(&a->TxLock);
            return;
        }
        NET_TRACE_EVENT("net.dp.tx.serve.link", a->LinkUp);
        if (!a->LinkUp || !a->CmOpen || a->PowerD3 || a->Halting) {
            NET_TRACE_SAMPLE({
                netEarlyTrace("net.dp.tx.drop.down", a->LinkUp);
                netEarlyTrace("net.dp.tx.drop.state",
                              a->CmOpen | (a->PowerD3 << 1) | (a->Halting << 2));
            });
            list = netDetach(a);
            a->TxDown++;
            a->TxActive++;
            NdisReleaseSpinLock(&a->TxLock);
            netCompleteList(a, list, NET_STATUS_DOWN);
            NdisAcquireSpinLock(&a->TxLock);
            if (netTxEnd(a)) {
                return;
            }
            continue;
        }
        a->TxHead = NET_NEXT(p);
        if (a->TxHead == NULL) {
            a->TxTail = NULL;
        }
        NET_NEXT(p) = NULL;
        a->TxServing = 1;
        a->TxActive++;
        a->TxKick = 0;
        stns = a->PeerStns;
        NdisReleaseSpinLock(&a->TxLock);

        r = netSendOne(a, p, stns);

        NdisAcquireSpinLock(&a->TxLock);
        /* A full ring keeps the packet only while it can still go: not
         * once the link is down, the service closed, a D3 begun or a
         * reset or halt under way, whose flushes may already have run. */
        down = (!a->LinkUp || !a->CmOpen || a->PowerD3 || a->Halting)
                   ? 1UL : 0UL;
        reset = a->ResetGate ? 1UL : (a->Halting ? 2UL : 0UL);
        if (r == NET_FULL && reset == 0 && !down) {
            NET_NEXT(p) = a->TxHead;
            a->TxHead = p;
            if (a->TxTail == NULL) {
                a->TxTail = p;
            }
            a->TxServing = 0;
            a->TxActive--;
            if (a->TxKick) {
                a->TxKick = 0;
                NdisReleaseSpinLock(&a->TxLock);
                continue;
            }
            a->TxFullWaits++;
            NET_TRACE_EVENT("net.dp.tx.wait.ring", a->TxFullWaits);
            NdisReleaseSpinLock(&a->TxLock);
            return;
        }
        NdisReleaseSpinLock(&a->TxLock);

        if (r == NET_SENT) {
            status = NDIS_STATUS_SUCCESS;
        } else if (r == NET_FULL) {
            /* reset: 1 a reset's gate, 2 a halt, 0 the link down. */
            status = (reset == 1) ? NDIS_STATUS_RESET_IN_PROGRESS
                     : (reset == 2) ? NDIS_STATUS_FAILURE : NET_STATUS_DOWN;
        } else if (r == NET_NOMAP) {
            status = NDIS_STATUS_RESOURCES;
        } else {
            status = NDIS_STATUS_FAILURE;
        }
        netSendDone(a, p, status);

        NdisAcquireSpinLock(&a->TxLock);
        a->TxServing = 0;
        if (netTxEnd(a)) {
            return;
        }
    }
}

#if NET_DP_TRACE
/* Read the lengths without asking NDIS to fill the packet's cached counts.
 * IRQL: <= DISPATCH_LEVEL, no lock held or taken. */
static UINT netTracePacketLength(PNDIS_PACKET packet)
{
    PNDIS_BUFFER buffer;
    UINT bytes;
    UINT offset;
    UINT total = 0;

    NdisQueryPacket(packet, NULL, NULL, &buffer, NULL);
    while (buffer != NULL) {
        NdisQueryBufferOffset(buffer, &offset, &bytes);
        total += bytes;
        NdisGetNextBuffer(buffer, &buffer);
    }
    return total;
}
#endif

/* MiniportSendPackets. IRQL: <= DISPATCH_LEVEL. Takes TxLock to queue the
 * packets and releases it before NetServe; no lock held at entry. */
VOID NetSendPackets(NDIS_HANDLE ctx, PPNDIS_PACKET packets, UINT count)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    UINT i;

    NET_TRACE_SAMPLE({
        UINT first = count != 0 ? netTracePacketLength(packets[0]) : 0;

        netEarlyTrace("net.dp.tx.entry.count", count);
        netEarlyTrace("net.dp.tx.entry.firstlen", first);
        netEarlyTrace("net.dp.tx.entry.link", a->LinkUp);
        netEarlyTrace("net.dp.tx.entry.filter", a->Filter);
    });
    NdisAcquireSpinLock(&a->TxLock);
    for (i = 0; i < count; i++) {
        PNDIS_PACKET p = packets[i];

        NDIS_SET_PACKET_STATUS(p, NDIS_STATUS_PENDING);
#if NET_DIAG
        netDgAccept(a, p);
#endif
        NET_NEXT(p) = NULL;
        if (a->TxTail == NULL) {
            a->TxHead = p;
        } else {
            NET_NEXT(a->TxTail) = p;
        }
        a->TxTail = p;
    }
    NdisReleaseSpinLock(&a->TxLock);
    NET_TRACE_EVENT("net.dp.tx.queued", count);
    NetServe(a);
}

/*
 * MiniportReset (record 35 section 7.5): nothing below is reset. The gate
 * closes (no sender starts), the queue is completed with
 * NDIS_STATUS_RESET_IN_PROGRESS, counted in TxActive like any completion,
 * and the reset completes when the last context completing sends is done:
 * here, returning success, when that is this drain, else by
 * NdisMResetComplete from that last context; on 98 SE and ME always by
 * the routine, after the completions queued before it. So no packet sent
 * before the reset is completed after it. IRQL: <= DISPATCH_LEVEL.
 * Takes TxLock in two short steps, released around the completions and
 * before the log, NetServe and the return; no lock held at entry.
 */
NDIS_STATUS NetReset(PBOOLEAN addressingReset, NDIS_HANDLE ctx)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    PNDIS_PACKET list;
    ULONG pending;

    *addressingReset = FALSE;
    NdisAcquireSpinLock(&a->TxLock);
    a->ResetGate = 1;
    list = netDetach(a);
    a->TxActive++;
    NdisReleaseSpinLock(&a->TxLock);
    netCompleteList(a, list, NDIS_STATUS_RESET_IN_PROGRESS);

    NdisAcquireSpinLock(&a->TxLock);
    a->TxActive--;
    pending = (a->TxActive != 0) ? 1UL : 0UL;
    if (pending) {
        a->ResetPending = 1;
#if NET_DEFER
    } else if (a->Defer) {
        netUpReset(a);
        pending = 2;
#endif
    } else {
        a->ResetGate = 0;
    }
    NdisReleaseSpinLock(&a->TxLock);
    NetCmLog(a, "net.reset", pending);
    if (pending) {
        return NDIS_STATUS_PENDING;
    }
    NetServe(a);
    return NDIS_STATUS_SUCCESS;
}

/* The connection manager's TxDone. IRQL: DISPATCH_LEVEL. Takes no lock
 * itself; NetServe takes TxLock, so its caller holds none. */
VOID NTAPI NetCbTxDone(PVOID ctx, ULONG count)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;

    UNREFERENCED_PARAMETER(count);
    NET_TRACE_EVENT("net.dp.tx.cm.done", count);
#if NET_DIAG
    a->DgInCb++;
#endif
    NetServe(a);
#if NET_DIAG
    a->DgInCb--;
#endif
}

/* ------------------------------------------------------------------ */
/* Receive                                                             */
/* ------------------------------------------------------------------ */

/* IRQL: PASSIVE_LEVEL (MiniportInitialize). Takes no lock (the adapter is
 * not yet shared); none held. */
NDIS_STATUS NetRxAlloc(PNET_ADAPTER a)
{
#if !defined(_M_AMD64)
    NDIS_PHYSICAL_ADDRESS high = NDIS_PHYSICAL_ADDRESS_CONST(-1, -1);
#endif
    NDIS_STATUS status;
    ULONG i;

    a->RxPackets = NET_RX_PACKETS_SMALL;
    if (a->MaxFrame > NET_RX_LARGE_FROM) {
        a->RxPackets = NET_RX_PACKETS_LARGE;
    }
#if defined(_M_AMD64)
    status = NdisAllocateMemoryWithTag((PVOID *)&a->RxAsm, NET_PACKET_MAX,
                                       NET_TAG);
#else
    status = NdisAllocateMemory((PVOID *)&a->RxAsm, NET_PACKET_MAX, 0,
                                high);
#endif
    if (status != NDIS_STATUS_SUCCESS) {
        a->RxAsm = NULL;
        return NDIS_STATUS_RESOURCES;
    }
    NetRxInit(&a->Rx, a->RxAsm, NET_PACKET_MAX);
    NdisAllocatePacketPool(&status, &a->PacketPool, a->RxPackets,
                           PROTOCOL_RESERVED_SIZE_IN_PACKET);
    if (status != NDIS_STATUS_SUCCESS) {
        a->PacketPool = NULL;
        return NDIS_STATUS_RESOURCES;
    }
    NdisAllocateBufferPool(&status, &a->BufferPool, a->RxPackets);
    if (status != NDIS_STATUS_SUCCESS) {
        a->BufferPool = NULL;
        return NDIS_STATUS_RESOURCES;
    }
    for (i = 0; i < a->RxPackets; i++) {
        PNDIS_PACKET p;
        PNDIS_BUFFER b;

#if defined(_M_AMD64)
        status = NdisAllocateMemoryWithTag((PVOID *)&a->RxStore[i],
                                           a->MaxFrame, NET_TAG);
#else
        status = NdisAllocateMemory((PVOID *)&a->RxStore[i], a->MaxFrame,
                                    0, high);
#endif
        if (status != NDIS_STATUS_SUCCESS) {
            a->RxStore[i] = NULL;
            return NDIS_STATUS_RESOURCES;
        }
        NdisAllocatePacket(&status, &p, a->PacketPool);
        if (status != NDIS_STATUS_SUCCESS) {
            return NDIS_STATUS_RESOURCES;
        }
        NdisAllocateBuffer(&status, &b, a->BufferPool, a->RxStore[i],
                           a->MaxFrame);
        if (status != NDIS_STATUS_SUCCESS) {
            NdisFreePacket(p);
            return NDIS_STATUS_RESOURCES;
        }
        NdisChainBufferAtFront(p, b);
        NDIS_SET_PACKET_HEADER_SIZE(p, NET_ETH_HDR);
        a->RxAll[i] = p;
        a->RxFree[a->RxFreeCount++] = p;
    }
    return NDIS_STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL; every packet returned. Takes no lock; none held by
 * its caller, netFreeAdapter. */
VOID NetRxFree(PNET_ADAPTER a)
{
    ULONG i;
    PNDIS_BUFFER b;

    for (i = 0; i < NET_RX_PACKETS_MAX; i++) {
        if (a->RxAll[i] != NULL) {
            NdisUnchainBufferAtFront(a->RxAll[i], &b);
            if (b != NULL) {
                NdisFreeBuffer(b);
            }
            NdisFreePacket(a->RxAll[i]);
            a->RxAll[i] = NULL;
        }
        if (a->RxStore[i] != NULL) {
            NdisFreeMemory(a->RxStore[i], a->MaxFrame, 0);
            a->RxStore[i] = NULL;
        }
    }
    a->RxFreeCount = 0;
    if (a->BufferPool != NULL) {
        NdisFreeBufferPool(a->BufferPool);
        a->BufferPool = NULL;
    }
    if (a->PacketPool != NULL) {
        NdisFreePacketPool(a->PacketPool);
        a->PacketPool = NULL;
    }
    if (a->RxAsm != NULL) {
        NdisFreeMemory(a->RxAsm, NET_PACKET_MAX, 0);
        a->RxAsm = NULL;
    }
}

/* A packet of the pool, counted in RxOut, its buffer in *b and *va;
 * NULL when none is free. *low: the pool runs low. IRQL: DISPATCH_LEVEL
 * (the receive callback, or on 98 SE and ME the routine). Takes RxLock for
 * the free list alone, released before the packet is queried; no lock held
 * at entry (netIndicate, netDeliver). */
static PNDIS_PACKET netRxTake(PNET_ADAPTER a, PNDIS_BUFFER *b, PVOID *va,
                              PULONG low)
{
    PNDIS_PACKET p;
#if !defined(_M_AMD64)
    UINT blen;
#endif

    NdisAcquireSpinLock(&a->RxLock);
    if (a->RxFreeCount == 0) {
        NdisReleaseSpinLock(&a->RxLock);
        a->RxNoBuffer++;
        NET_TRACE_COUNT(a->TraceRxDropOther);
        NET_TRACE_EVENT("net.dp.rx.drop.pool", a->RxNoBuffer);
        return NULL;
    }
    p = a->RxFree[--a->RxFreeCount];
    *low = (a->RxFreeCount < a->RxPackets / 4) ? 1UL : 0UL;
    a->RxOut++;
#if NET_DIAG
    netDgRxState(a, p, 0, 1, "net.dg.rxtake");
#endif
    NdisReleaseSpinLock(&a->RxLock);

    NdisQueryPacket(p, NULL, NULL, b, NULL);
#if defined(_M_AMD64)
    /* This MDL describes our own nonpaged receive storage. Its original
     * system address is already accessible in any thread context. */
    *va = MmGetMdlVirtualAddress(*b);
#else
    NdisQueryBuffer(*b, va, &blen);
#endif
    return p;
}

/* A taken packet filled with `len` bytes, indicated. IRQL: DISPATCH_LEVEL
 * (the receive callback, or on 98 SE and ME the routine). Takes no lock
 * itself; none held at entry or across the indication (netIndicate,
 * netDeliver). */
static VOID netRxGive(PNET_ADAPTER a, PNDIS_PACKET p, PNDIS_BUFFER b,
                      ULONG len, ULONG low)
{
    NdisAdjustBufferLength(b, len);
    NdisRecalculatePacketCounts(p);
    NDIS_SET_PACKET_HEADER_SIZE(p, NET_ETH_HDR);
    a->RxOk++;
    a->RxBytes += len;
    netIndicateUp(a, p, len, low);
}

/* One Ethernet frame, copied into a packet of the pool and passed up.
 * IRQL: DISPATCH_LEVEL (the receive callback, or the routine). Takes no
 * lock itself (netRxTake takes RxLock); none held at entry or across the
 * copy and the indication. */
static VOID netIndicate(PNET_ADAPTER a, const UCHAR *data, ULONG len)
{
    PNDIS_PACKET p;
    PNDIS_BUFFER b;
    PVOID va;
    ULONG low;

    p = netRxTake(a, &b, &va, &low);
    if (p == NULL) {
        return;
    }
    NetCopy((PUCHAR)va, data, len);
    netRxGive(a, p, b, len, low);
}

/* MiniportReturnPacket, and the indication's own return of a packet sent
 * up with NDIS_STATUS_RESOURCES. IRQL: <= DISPATCH_LEVEL. Takes RxLock for
 * the free list and RxOut, released before it returns; no lock held at
 * entry (NDIS, netDeliver, netIndicateUp). */
VOID NetReturnPacket(NDIS_HANDLE ctx, PNDIS_PACKET packet)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    PNDIS_BUFFER b;

    NdisQueryPacket(packet, NULL, NULL, &b, NULL);
    NdisAdjustBufferLength(b, a->MaxFrame);
    NdisRecalculatePacketCounts(packet);
    /* The halt waits for RxDrained and then takes RxLock once, so the
     * event is set with the lock held and nothing of the adapter is
     * touched after its release. */
    NdisAcquireSpinLock(&a->RxLock);
#if NET_DIAG
    netDgRxState(a, packet, 1, 0, "net.dg.rxret");
#endif
    a->RxFree[a->RxFreeCount++] = packet;
    a->RxOut--;
    if (a->RxOut == 0 && a->Halting) {
        (VOID)KeSetEvent(&a->RxDrained, IO_NO_INCREMENT, FALSE);
    }
    NdisReleaseSpinLock(&a->RxLock);
}

/* An assembled frame: passed up within the maximum, else split (section
 * 7.4) or dropped. IRQL: DISPATCH_LEVEL (the receive callback, or on 98
 * SE and ME the routine, which alone then uses the NET_SEG state). Takes no
 * lock itself; none held at entry (NetCbReceive, netUpcalls) or across the
 * indications. */
static VOID netDeliver(PNET_ADAPTER a, const UCHAR *pkt, ULONG len)
{
    ULONG why;
    ULONG n;
    PNDIS_PACKET p;
    PNDIS_BUFFER b;
    PVOID va;
    ULONG low;

    if (len <= a->MaxFrame) {
        netIndicate(a, pkt, len);
        return;
    }
    if (!NetSegBegin(&a->Seg, pkt, len, a->MaxFrame, &why)) {
        a->SegDrops[why]++;
        NET_TRACE_COUNT(a->TraceRxDropOther);
        NET_TRACE_SAMPLE({
            netEarlyTrace("net.dp.rx.drop.split", len);
            netEarlyTrace("net.dp.rx.drop.split.why", why);
        });
        return;
    }
    a->RxSplit++;
    for (;;) {
        p = netRxTake(a, &b, &va, &low);
        if (p == NULL) {
            return;
        }
        n = NetSegNext(&a->Seg, (PUCHAR)va);
        if (n == 0) {
            NetReturnPacket(a, p);
            return;
        }
        netRxGive(a, p, b, n, low);
    }
}

/* The connection manager's Receive: one USB4 frame, valid until this
 * returns. IRQL: DISPATCH_LEVEL, one at a time. Takes no lock itself
 * (netUpRx takes UpLock, netRxTake RxLock); none held at entry. */
VOID NTAPI NetCbReceive(PVOID ctx, const VOID *frame, ULONG length,
                        ULONG flags)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    const UCHAR *pkt;
    ULONG len;
    ULONG why;
    ULONG result;
    ULONG gen = a->LinkGen;

    NET_TRACE_COUNT(a->TraceRxCb);
    NET_TRACE_SAMPLE({
        netEarlyTrace("net.dp.rx.cb.len", length);
        netEarlyTrace("net.dp.rx.cb.link", a->LinkUp);
        netEarlyTrace("net.dp.rx.cb.filter", a->Filter);
        /* Every destination passes the miniport's filter stage. */
        netEarlyTrace("net.dp.rx.cb.allow", 1);
    });
    if (gen != a->RxSeenGen) {
        a->RxSeenGen = gen;
        NetRxReset(&a->Rx);
    }
    if (!a->LinkUp || a->Halting || a->PowerD3) {
        a->RxNotUp++;
        NET_TRACE_COUNT(a->TraceRxDropOther);
        NET_TRACE_EVENT("net.dp.rx.drop.state",
                        a->LinkUp | (a->PowerD3 << 1) | (a->Halting << 2));
        return;
    }
#if NET_DIAG
    a->DgInCb++;
#endif
    /* XHCI_CM_NET_RX_CRC_ERROR and _OVERFLOW are the core's bits. */
    result = NetRxFrame(&a->Rx, (const UCHAR *)frame, length,
                        flags & (NET_RXF_CRC_ERROR | NET_RXF_OVERFLOW),
                        &pkt, &len, &why);
    if (result == NET_RX_PACKET) {
        NET_TRACE_EVENT("net.dp.rx.assembled", len);
#if NET_DEFER
        if (a->Defer) {
            netUpRx(a, pkt, len);
        } else
#endif
        netDeliver(a, pkt, len);
#if NET_DP_TRACE
    } else if (result == NET_RX_DROPPED) {
        NET_TRACE_COUNT(a->TraceRxDropOther);
        NET_TRACE_SAMPLE({
            netEarlyTrace("net.dp.rx.drop.frame", length);
            netEarlyTrace("net.dp.rx.drop.frame.why", why);
        });
#endif
    }
#if NET_DIAG
    a->DgInCb--;
#endif
}

/* ------------------------------------------------------------------ */
/* Link                                                                */
/* ------------------------------------------------------------------ */

/* The connection manager's LinkChange (section 7.6). IRQL: PASSIVE_LEVEL,
 * on the connection manager's thread. Takes TxLock for the link fields,
 * released before the log, NetServe and the indication; no lock held at
 * entry. */
VOID NTAPI NetCbLinkChange(PVOID ctx, BOOLEAN up)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    NET_CM_INFO info;

    if (NetCmQuery(a, &info) && up && NetCmIfMacMoved(a->Mac, &info)) {
        NetCmLog(a, "net.mac.moved",
                 ((ULONG)info.Mac[4] << 8) | (ULONG)info.Mac[5]);
    }
    NdisAcquireSpinLock(&a->TxLock);
    if (a->Halting) {
        NdisReleaseSpinLock(&a->TxLock);
        return;
    }
    a->LinkGen++;
#if NET_DP_TRACE
    if (up) {
        NET_TRACE_COUNT(a->TraceLinkUp);
    } else {
        NET_TRACE_COUNT(a->TraceLinkDown);
    }
#endif
    NET_TRACE_SAMPLE({
        netEarlyTrace("net.dp.link.up", up ? 1UL : 0UL);
        netEarlyTrace("net.dp.link.gen", a->LinkGen);
    });
    a->PeerStns = info.PeerPrtcstns;
    a->RateMbps = NetCmIfRateMbps(&info);
#if NET_DEFER
    if (a->Serialized) {
        NetUpMedia(a, up);
    } else
#endif
    {
        a->LinkUp = up ? 1UL : 0UL;
    }
    a->BigLogged = 0;
    NdisReleaseSpinLock(&a->TxLock);
    NetCmLog(a, up ? "net.link.up" : "net.link.down", info.PeerPrtcstns);
    if (!up) {
#if NET_DIAG
        a->DgInCb++;
#endif
        NetServe(a);
#if NET_DIAG
        a->DgInCb--;
#endif
    }
#if NET_DEFER
    if (a->Serialized) {
        return;
    }
#endif
    NET_TRACE_EVENT("net.dp.media.callback", up ? NDIS_STATUS_MEDIA_CONNECT
                                               : NDIS_STATUS_MEDIA_DISCONNECT);
    NdisMIndicateStatus(a->Handle, up ? NDIS_STATUS_MEDIA_CONNECT
                                      : NDIS_STATUS_MEDIA_DISCONNECT,
                        NULL, 0);
    NdisMIndicateStatusComplete(a->Handle);
}
