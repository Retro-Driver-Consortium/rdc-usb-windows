/* Private state for the NT NDIS 3.0 edge (record 0267).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_NT_H
#define RDCU_NT_H

#ifndef RDCU_NT_EDGE_TEST
#include <ndis.h>
/* NT 3.50 exports these routines; the later miniport-block handler slots
 * the Windows 2000 macros use are unattested on NT 3.5x, so they are not used. */
#undef NdisMEthIndicateReceive
#undef NdisMEthIndicateReceiveComplete
#undef NdisMSendComplete
#undef NdisMSendResourcesAvailable
DECLSPEC_IMPORT VOID NTAPI EthFilterDprIndicateReceive(
    PETH_FILTER filter, NDIS_HANDLE receiveContext, PCHAR address,
    PVOID header, UINT headerBytes, PVOID lookahead, UINT lookaheadBytes,
    UINT packetBytes);
DECLSPEC_IMPORT VOID NTAPI EthFilterDprIndicateReceiveComplete(PETH_FILTER filter);
DECLSPEC_IMPORT VOID NTAPI NdisMSendComplete(NDIS_HANDLE handle, PNDIS_PACKET packet,
                                            NDIS_STATUS status);
DECLSPEC_IMPORT VOID NTAPI NdisMSendResourcesAvailable(NDIS_HANDLE handle);
/* Later headers map this spelling to an export absent on NT 3.50. */
#ifdef NdisMSetAttributes
#undef NdisMSetAttributes
DECLSPEC_IMPORT VOID NdisMSetAttributes(NDIS_HANDLE handle, NDIS_HANDLE context,
                                        BOOLEAN busMaster, NDIS_INTERFACE_TYPE bus);
#endif
#endif
#include "rdcu_nc.h"

#include "rdcu_nc_lookup.h"

/* EthDB at D8h is supported by rdc-winwdm's WKNDIS3 receive readings
 * on NT 3.51 and 4.0. The NT 3.50 reading covered pended OIDs.
 * The assertion checks the kit header's layout. */
#define RDCU_NT_BLOCK_ETHDB 0xD8

#ifndef RDCU_NT_EDGE_TEST
typedef char RdcuNtEthDbOffset[(FIELD_OFFSET(NDIS_MINIPORT_BLOCK, EthDB) ==
                                 RDCU_NT_BLOCK_ETHDB) ? 1 : -1];
#endif

#define RDCU_NT_RX_BAD_ETHDB     0x52440001UL
#define RDCU_NT_RX_NULL_BUFFER   0x52440002UL

#define RDCU_NT_POLL_MS 1000UL
#define RDCU_NT_HALT_MS 60000UL
#define RDCU_NT_WAIT_DEFAULT 10UL      /* seconds; also what 0 means at start */
#define RDCU_NT_WAIT_MAX 60UL          /* seconds; whatever the setting */

typedef struct _RDCU_NT {
    NDIS_SPIN_LOCK CoreLock;
    NDIS_HANDLE Adapter;
    RDCU_NC *Core;
    RDCU_LK *Lookup;
    NDIS_MINIPORT_TIMER PollTimer;
    NDIS_MINIPORT_TIMER DataTimer;
    KDPC KickDpc;
    ULONG ActiveTimers;                 /* CoreLock */
    BOOLEAN PollPending;                /* CoreLock */
    BOOLEAN DataPending;                /* CoreLock */
    BOOLEAN Started;                    /* CoreLock */
    BOOLEAN KickDeferred;               /* CoreLock */
    BOOLEAN KickQueued;                 /* CoreLock */
    BOOLEAN Closing;                   /* CoreLock */
    BOOLEAN Detaching;                  /* serialized poll */
    BOOLEAN MacMismatch;                /* serialized poll; stays down */
    RDCU_U8 Station[6];                 /* the address NDIS was given */
    const RDCU_U8 *ReceiveFrame;         /* serialized receive indication */
    RDCU_U32 ReceiveLength;
    RDCU_U32 BadEthDb;                  /* serialized indication */
    RDCU_U32 NullTransferBuffer;        /* serialized transfer */
    BOOLEAN ReceiveErrorLogged;         /* serialized receive path */
#if defined(XHCI_FLAVOUR_QEMU)
    BOOLEAN BlockDumped;                /* serialized indication */
#endif
    RDCU_U32 LinkUp;                    /* CoreLock */
} RDCU_NT;

/* <= DISPATCH_LEVEL. Caller holds no lock. */
void *RdcuNtAlloc(void *context, RDCU_U32 bytes);
void RdcuNtFree(void *context, void *memory, RDCU_U32 bytes);

/* Any IRQL. Takes no lock. */
RDCU_U32 RdcuNtNowMs(void *context);

/* DISPATCH_LEVEL. Caller holds CoreLock. Arms the serialized data timer. */
VOID RdcuNtArmData(RDCU_NT *adapter);

/* DISPATCH_LEVEL. No driver lock at entry. Takes CoreLock. */
VOID RdcuNtKickDpc(PKDPC dpc, PVOID context, PVOID arg1, PVOID arg2);

/* <= DISPATCH_LEVEL, no driver lock at entry. The core has detached. */
void RdcuNtLookupDetached(RDCU_LK *lk);

/* PASSIVE_LEVEL. Caller holds no lock. Like RdcuLkOpen, on a thread of the
 * lookup's own and without a deadline. */
RDCU_U32 RdcuNtLookupStart(RDCU_U32 ordinal, RDCU_LK **out);

/* PASSIVE_LEVEL after service rundown and after the adapter's last DPC was
 * queued. No locks held. TRUE when neither the lookup's thread nor a DPC of
 * the adapter runs in the image, so that NDIS can unload it; FALSE when that
 * is not certain and the image has to stay. */
BOOLEAN RdcuNtLookupJoin(RDCU_LK *lk);

/* PASSIVE_LEVEL. Caller holds no lock. */
void RdcuNtInitHost(RDCU_NT *adapter, RDCU_NC_HOST *host);

/* NDIS serialized at <= DISPATCH_LEVEL. Caller holds no driver lock. */
NDIS_STATUS RdcuNtSend(NDIS_HANDLE context, PNDIS_PACKET packet, UINT flags);
NDIS_STATUS RdcuNtTransfer(PNDIS_PACKET packet, PUINT transferred,
                           NDIS_HANDLE context, NDIS_HANDLE receiveContext,
                           UINT offset, UINT bytes);

#endif
