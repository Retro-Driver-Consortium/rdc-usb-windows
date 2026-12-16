/*
 * n5_cm.c - xhcinet.sys's use of the connection manager's interface on
 * the network PDO (design record 35 sections 6.3 and 6.4): the table
 * asked once at the miniport's initialisation and held until the halt,
 * through the drivers' shared glue (..\net_cmif.c, which xhcinet6.sys
 * shares); Open, Close and Log here.
 *
 * IRQL: as each function says.
 */

#include "rdcunet.h"

/* IRQL: PASSIVE_LEVEL (MiniportInitialize). Takes no lock; none held by its
 * caller. */
NDIS_STATUS NetCmAcquire(PNET_ADAPTER a)
{
    ULONG route;
    NTSTATUS status = NetCmIfAcquire(a->Lower, &a->Cm, &route);

    if (status == STATUS_INSUFFICIENT_RESOURCES) {
        return NDIS_STATUS_RESOURCES;
    }
    if (!NT_SUCCESS(status)) {
        return NDIS_STATUS_ADAPTER_NOT_FOUND;
    }
    a->CmHeld = 1;
    /* Which way the table came (1 the query, 2 the 98 SE and ME
     * fallback's code): record 35 section 6.3's reading. */
    NetCmLog(a, "net.cm.route", route);
    return NDIS_STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL; after NetCmClose. Takes no lock; none held by its
 * caller, netFreeAdapter. */
VOID NetCmRelease(PNET_ADAPTER a)
{
    if (a->CmHeld) {
        a->CmHeld = 0;
        NetCmIfRelease(&a->Cm);
    }
}

/* IRQL: PASSIVE_LEVEL. The service's enable (section 6.3): callbacks
 * may run from the moment Open returns. Takes no lock; none held by its
 * callers (netOpenInitial, netRetryOpen, netPowerOpen). Deferred E_STATE
 * is logged only at exhaustion by the worker. */
LONG NetCmOpen(PNET_ADAPTER a, BOOLEAN deferState)
{
    XHCI_CM_NET_CALLBACKS cb;
    XHCI_CM_NET_CONFIG cfg;
    LONG status;

    if (!a->CmHeld || a->CmOpen) {
        return XHCI_CM_NET_OK;
    }
    cb.Size = sizeof(cb);
    cb.LinkChange = NetCbLinkChange;
    cb.Receive = NetCbReceive;
    cb.TxDone = NetCbTxDone;
    cb.Stats = NetCbStats;
    cfg.Size = sizeof(cfg);
    cfg.MaxFrame = a->MaxFrame;
    status = a->Cm.Open(a->Cm.Header.Context, &cb, a, &cfg);
    NET_TRACE_EVENT("net.cm.open.status", status);
    if (status == XHCI_CM_NET_OK) {
        a->CmOpen = 1;
        NetCmLog(a, "net.open", a->MaxFrame);
    } else if (!deferState || status != XHCI_CM_NET_E_STATE) {
        NetCmLog(a, "net.open.fail", (ULONG)status);
    }
    return status;
}

/* IRQL: PASSIVE_LEVEL. Close waits until no callback runs or can start
 * (section 6.3); the link is then down whatever it was. Takes no lock, and
 * none may be held: it waits for the callbacks, which take the adapter's
 * locks; its callers (netWorker, netHalt, netInitialize's failure) hold
 * none. */
VOID NetCmClose(PNET_ADAPTER a)
{
    if (!a->CmOpen) {
        return;
    }
    a->Cm.Close(a->Cm.Header.Context);
    a->CmOpen = 0;
    NET_TRACE_EVENT("net.dp.cm.close", a->TxOk);
    NetCmLog(a, "net.close", a->TxOk);
}

/* The send errors, OID_GEN_XMIT_ERROR's value: the failed sends and the
 * three refusals of a frame's size. IRQL: any. Takes no lock; reads the
 * counters as they stand, whatever lock the caller holds (NetCbStats and
 * netQuery hold none). */
ULONG NetTxErrorTotal(PNET_ADAPTER a)
{
    return a->TxErrors + a->TxDrops[NET_TXDROP_SHORT] +
           a->TxDrops[NET_TXDROP_LONG] + a->TxDrops[NET_TXDROP_PEER];
}

/* The receive errors, OID_GEN_RCV_ERROR's value: the core's drops and the
 * split's. IRQL: any. Takes no lock; reads the counters as they stand,
 * whatever lock the caller holds (NetCbStats and netQuery hold none). */
ULONG NetRxErrorTotal(PNET_ADAPTER a)
{
    ULONG v = 0;
    ULONG i;

    for (i = 0; i < NET_RXDROP_REASONS; i++) {
        v += a->Rx.Drops[i];
    }
    for (i = 0; i < NET_SEGDROP_REASONS; i++) {
        v += a->SegDrops[i];
    }
    return v;
}

/* The status query's counters (xhci_cmnet.h, design record 35 section
 * 17): the values the general statistics OIDs answer, read as they read
 * them, with no lock. IRQL: PASSIVE_LEVEL, on xhcicm.sys's thread; a
 * field the caller's Size does not cover is left alone. */
VOID NTAPI NetCbStats(PVOID ctx, PXHCI_CM_NET_STATS s)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;

    if (s == NULL || s->Size < sizeof(XHCI_CM_NET_STATS)) {
        return;
    }
    s->Driver = XHCI_CM_NET_STATS_NDIS5;
    s->Mtu = a->Mtu;
    s->Flags = XHCI_CM_NET_STATS_F_BYTES32 |
               (a->PowerD3 ? XHCI_CM_NET_STATS_F_ASLEEP : 0UL);
    s->TxPackets = a->TxOk;
    s->TxBytesLo = a->TxBytes;
    s->TxBytesHi = 0;
    s->RxPackets = a->RxOk;
    s->RxBytesLo = a->RxBytes;
    s->RxBytesHi = 0;
    s->TxErrors = NetTxErrorTotal(a);
    s->RxErrors = NetRxErrorTotal(a);
    s->RxNoBuffer = a->RxNoBuffer;
    s->TxDown = a->TxDown;
    s->RxNotUp = a->RxNotUp;
    s->RxSplit = a->RxSplit;
    s->TxFullWaits = a->TxFullWaits;
}

/* IRQL: <= DISPATCH_LEVEL. Takes no lock itself; no adapter lock held by
 * its callers (NetCbLinkChange, netQuery). */
ULONG NetCmQuery(PNET_ADAPTER a, PNET_CM_INFO i)
{
    if (a->CmHeld) {
        return NetCmIfQuery(&a->Cm, i);
    }
    NetZero(i, sizeof(*i));
    i->Size = sizeof(*i);
    return 0;
}

/* IRQL: <= DISPATCH_LEVEL. Takes no lock itself; its callers hold none
 * but netDgBad (the diagnostic build), which logs under TxLock or RxLock. */
VOID NetCmLog(PNET_ADAPTER a, const char *label, ULONG value)
{
    if (a->CmHeld) {
        a->Cm.Log(a->Cm.Header.Context, label, value);
    }
}
