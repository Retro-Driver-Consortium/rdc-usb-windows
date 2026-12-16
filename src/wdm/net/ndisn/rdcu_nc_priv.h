#ifndef RDCU_NC_PRIV_H
#define RDCU_NC_PRIV_H

#include "rdcu_nc.h"
#include "xhci_types.h"

/* Only the interface prefix is needed here. Its layout and callback
 * convention are those of INTERFACE in the WDK 7.1 wdm.h. */
typedef struct _INTERFACE {
    USHORT Size;
    USHORT Version;
    PVOID Context;
    VOID (NTAPI *InterfaceReference)(PVOID Context);
    VOID (NTAPI *InterfaceDereference)(PVOID Context);
} INTERFACE;

/* The regular host suites omit the table. This suite supplies its prefix. */
#ifdef XHCI_HOST_TEST
#undef XHCI_HOST_TEST
#include "rdcu_nc_lookup.h"
#define XHCI_HOST_TEST 1
#else
#include "rdcu_nc_lookup.h"
#endif
#include "net_frame.h"

#define NC_DEPTH 64U
#define NC_MCAST_MAX 32U

typedef struct _NC_RX_SLOT {
    RDCU_U32 Len;
    RDCU_U8 Data[NET_SMALL_MAX];
} NC_RX_SLOT;

enum { NcIdle, NcMac, NcOpening, NcOpen, NcFailed, NcStopping,
       NcClosing, NcClosed };

struct _RDCU_NC {
    RDCU_NC_HOST Host;
    RDCU_LK *Lookup;
    XHCI_CM_NET_INTERFACE Table;
    RDCU_NC_LINKINFO Link;
    RDCU_NC_STATS Stats;
    RDCU_U32 MacStart;
    RDCU_U32 PeerStns;
    unsigned State;
    unsigned StepBusy;
    unsigned CloseLogged;
    unsigned Running;
    unsigned TxBusy;
    unsigned LinkDirty;
    unsigned LinkEpoch;
    unsigned TxBlocked;
    unsigned Resources;
    unsigned RxHead, RxCount;
    unsigned TxHead, TxCount, TxReady;
    NET_TX TxFrame;
    NET_RX RxFrame;
    RDCU_NC_TOKEN Tx[NC_DEPTH];
    NC_RX_SLOT Rx[NC_DEPTH];
    RDCU_U32 Filter, Lookahead, MulticastBytes;
    RDCU_U8 Multicast[NC_MCAST_MAX * 6];
};

/* Used only in the pure core. */
#define NcLock(nc) ((nc)->Host.Lock((nc)->Host.EdgeContext))
#define NcUnlock(nc) ((nc)->Host.Unlock((nc)->Host.EdgeContext))
#define NcKick(nc) ((nc)->Host.Kick((nc)->Host.EdgeContext))

#endif
