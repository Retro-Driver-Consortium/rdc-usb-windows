/*
 * cm_net.h - the Thunderbolt networking service's driver half in
 * rdcucm.sys (design record 35 sections 5 and 6; roadmap-usb4.md task
 * 45.59, step S5): the network PDO, its interface (src\rdcu_cmnet.h), the
 * data rings' memory, lock, poll timer and service DPC, and the operations
 * either connection manager's inter-domain links call (TBT_U4_NET,
 * tbt_u4cm.h; TBT_ICM_NET, tbt_icm.h, the same signatures). Included by
 * cm.h; the pure ring half is cm_netr.h.
 *
 * THE PDO (record 35 sections 6.1 and 6.2). A fourth kind of device object
 * (CM_KIND_NETPDO), the child of the NHI's FDO: created at the NHI's first
 * start whose RdcUsbCmNet is 1 under either connection manager and reported
 * in its BusRelations at every such start; kept across an orderly
 * stop; reported no more by a start with RdcUsbCmNet 0 or after a surprise
 * removal. An omitting answer retires the PDO. Native NT 5+ releases it
 * at its subsequent REMOVE. Other platforms, including an unreadable NT
 * version, reap it at a later BusRelations answer after REMOVE completes
 * (record 0148). At NHI removal a never-reported or already-removed PDO
 * can be deleted. A reported orphan's first REMOVE can delete it on
 * native NT after rundown. On 98 SE, ME, NT 4.0 under rdc-winwdm and
 * hosts with an unreadable NT version, it stays allocated (bounded leak).
 *
 * THE INTERFACE. IRP_MN_QUERY_INTERFACE for GUID_XHCI_CM_NET (version 1)
 * at the PDO, and the same table from IRP_MJ_INTERNAL_DEVICE_CONTROL
 * CM_NET_IOCTL_INTERFACE (Parameters.Others.Argument1 the caller's
 * XHCI_CM_NET_INTERFACE with Header.Size and Header.Version set), the
 * fallback record 35 section 6.3 keeps for 98 SE should NTKERN not carry
 * the query between two WDM drivers. Either answer holds one reference the
 * caller releases with InterfaceDereference.
 *
 * LOCKS. CM_NET.Lock (a spin lock) guards the client, the service's state,
 * both rings and the reservation; never held across a callback into the
 * network driver nor across a wait. OwnerLock guards the receive service's
 * owner word alone (record 35 section 5.4). CM_NETPDO.Lock guards the PDO's
 * way to its NHI.
 */

#ifndef RDCU_CM_NET_H
#define RDCU_CM_NET_H

#include "../rdcu_cmnet.h"
#include "cm_netr.h"

#define CM_KIND_NETPDO 0x504D4358UL  /* 'XCMP': the network PDO */

/* The 98 SE fallback's private code (record 35 section 6.3), the shared
 * header's; cm_net.c checks it against CTL_CODE. */
#define CM_NET_IOCTL_INTERFACE XHCI_CM_NET_IOCTL_INTERFACE

/* Bounds of the service's waits on the thread (record 35 sections 4.2,
 * 5.1 and 6.3). */
#define CM_NET_TX_DRAIN_MS      500UL   /* the transmit ring drained at down */
#define CM_NET_RES_WAIT_MS      1000UL  /* a reservation held: logged after */
#define CM_NET_ACK_MS           5000UL  /* Open and Close: the thread's pass */
#define CM_NET_CB_WAIT_MS       5000UL  /* Close: a callback running, logged */
#define CM_NET_MBOX_RETRY_MS 250UL
#define CM_NET_MBOX_REPORT_LIMIT 21UL /* initial request and 20 retries */
#define CM_NET_REF_WAIT_MS      2000UL  /* a removal: the interface's holds  */

struct _CM_NHI;

/* The network PDO's extension. */
typedef struct _CM_NETPDO {
    CM_COMMON Common;       /* Kind CM_KIND_NETPDO; Pdo and Lower NULL     */
    KSPIN_LOCK Lock;        /* guards Gate and the PDO start/remove state */
    CM_NETR_GATE Gate;      /* the way to the NHI (struct _CM_NHI *),      */
                            /* closed by whichever removal unlinks it      */
    LONG Refs;              /* interface holds, interlocked outside Lock  */
    BOOLEAN ReportAck;     /* PnP reached the native PDO (Lock)        */
    ULONG Started;
    BOOLEAN Stopped;        /* PnP revoked admission since START (Lock) */
    BOOLEAN SurpriseRemoved; /* surprise removal until REMOVE/START (Lock) */
    BOOLEAN InterfaceOpen;  /* successful Open awaiting its Close (Net.Lock) */
    ULONG RemoveReceived;
    ULONG RemoveComplete;   /* later-answer REMOVE completed (Lock)      */
    ULONG RemoveEpoch;      /* START invalidates the REMOVE mark (Lock)   */
    BOOLEAN FinalRemove;    /* parent's platform rule, fixed at creation */
    ULONG Reported;         /* given in a BusRelations answer (PdoLock)    */
    ULONG Retired;          /* left out of a later one (PdoLock)           */
    LONG DeleteClaim;       /* the first to raise it to 1 deletes          */
    ULONG Deleted;
    ULONG LinkIndex;
    LONG LinkLive;          /* interlocked ownership of the DOS link */
} CM_NETPDO, *PCM_NETPDO;

/* Counters, emitted at the NHI's stop as cm.net.* lines. */
typedef struct _CM_NET_COUNTERS {
    ULONG Opens;
    ULONG Closes;
    ULONG Services;         /* RingsUp that started both rings             */
    ULONG RingsFailed;
    ULONG LinkUps;
    ULONG LinkDowns;
    ULONG RxFrames;         /* handed to Receive                           */
    ULONG RxErrors;         /* of them with CRC Error or Buffer Overflow   */
    ULONG RxBadPdf;         /* completed with an EOF PDF not 2: dropped    */
    ULONG RxUnheld;         /* completed with no client or link: dropped   */
    ULONG TxFrames;         /* descriptors posted                          */
    ULONG TxReaped;
    ULONG TxRefused;        /* TxReserve answered 0                        */
    ULONG TxStale;          /* a commit with a stale token                 */
    ULONG TxDrainLeft;      /* descriptors not reaped at a down's 500 ms   */
    ULONG ResSlow;          /* a reservation still held after 1 s          */
    ULONG Passes;           /* receive service passes                      */
    ULONG Kicks;
    ULONG Coalesced;        /* a kick that found the DPC queued            */
    ULONG Contended;        /* a service entry that found an owner         */
    ULONG Timers;           /* poll timer expiries                         */
    ULONG StopUnverified;   /* Ring Valid not read back clear              */
    ULONG MemKept;          /* the rings' memory kept at a stop            */
    ULONG NoMem;
    ULONG IrqKicks;         /* kicks from the interrupt DPC (record 35 5.5) */
} CM_NET_COUNTERS;

typedef struct _CM_NET {
    /* The PDO's bookkeeping, under PdoLock (record 35 section 6.6): every
     * decision on Pdo, Report, Retired and a linked PDO's Reported and
     * Retired, and BusRelations' reference, made under it. Reported is
     * immutable after unlink. PdoLock precedes the
     * PDO's Lock when both are needed. No IRP sent, no device made or
     * deleted with it held. */
    BOOLEAN FinalRemove;    /* fixed before the NHI is attached           */
    KSPIN_LOCK PdoLock;
    ULONG PdoMaking;        /* reserves the current slot during name changes */
    PDEVICE_OBJECT Pdo;     /* the network PDO, NULL before the first      */
    ULONG Report;           /* this start wants the PDO reported          */
    PDEVICE_OBJECT Retired; /* left out of an answer, its removal not yet
                               come: never reported again, and no fresh
                               PDO made until it is gone                   */
    LONG PdoCalls;          /* a PDO's removal holding the NHI: taken
                               before it unlinks itself, dropped once its
                               gate is closed and idle; the NHI's removal
                               waits for 0                                 */
    KSPIN_LOCK Lock;
    ULONG Ordinal;          /* allocated for the lifetime of the NHI */
    struct _CM_NHI *OrdinalNext; /* active NHIs in ordinal order */
    struct _RDCU_MBOX_SLOT *Mailbox; /* NHI thread writes under PdoLock */
    struct _RDCU_MBOX_SLOT *MailboxWait; /* revoked; waiting for release or transfer */
    struct _RDCU_MBOX_SLOT *MailboxSlot; /* cached for this NHI */
    BOOLEAN MailboxLookedUp; /* completed lookup, including absence */
    BOOLEAN MailboxLookupPending; /* NHI thread retries thunk allocation */
    BOOLEAN MailboxAllocLogged; /* NHI thread only */
    BOOLEAN MailboxBusyLogged; /* NHI thread only */
    ULONG MailboxLookupTick; /* last failed allocation */
    ULONG MailboxReportTick; /* last enumeration request */
    ULONG MailboxReportAttempts; /* NHI thread, per publication */

    /* The client (under Lock). */
    ULONG Opened;
    BOOLEAN Opening;        /* Open owns its publication through the apply check */
    PCM_NETPDO SessionPdo;   /* owns the session through the last drain */
    ULONG SessionGeneration; /* advances when the session is revoked */
    ULONG CloseOwner;       /* owner before revocation */
    ULONG CloseUsers;       /* no new Open while any close is draining */
    XHCI_CM_NET_CALLBACKS Cb;
    PVOID ClientContext;
    ULONG MaxFrame;
    ULONG TxDonePending;    /* reserve's reaps, delivered by the DPC */
    LONG CbActive;          /* callbacks running                           */

    /* Which connection manager this start's operations were given to
     * (CmNetBindOps): 0 the software one (TbtU4SetNet), 1 the firmware
     * one (TbtIcmSetNet). */
    ULONG Fw;

    /* What the thread applies (TbtU4NetWanted or TbtIcmNetWanted), and its
     * acknowledgement. Applied is reset at each activation. */
    volatile ULONG Wanted;
    volatile ULONG WantedStns;
    ULONG Applied;          /* last completed engine request (Lock) */
    ULONG AppliedStns;
    BOOLEAN ApplyingOpen;   /* the worker sampled and is applying Open (Lock) */
    ULONG ApplyRequest;     /* requests and completed passes under Lock */
    ULONG ApplyDone;
    KEVENT Ack;

    /* The service (under Lock but where noted). */
    ULONG RingsOn;          /* both rings enabled by RingsUp               */
    ULONG Up;               /* Link up: sends accepted, frames delivered   */
    ULONG Closing;          /* the rundown: no re-arm, kick or service     */
    ULONG TimerOn;          /* the poll timer set and not yet expired      */
    ULONG Generation;       /* incremented at every end and Close          */
    ULONG Ring;
    ULONG E2E;
    ULONG Port;
    ULONG MacValid;
    UCHAR Mac[6];
    UCHAR PeerMac[6];
    ULONG PeerStns;
    ULONG LinkMbps;
    ULONG Lanes;
    CM_NETR Tx;
    CM_NETR Rx;
    CM_NETR_RES Res;
    ULONG PollMs;           /* RdcUsbCmNetPollMs as this start read it     */
    ULONG BadPdfLogged;
    /* Receive descriptors taken by the service (every one with DD, any
     * kind), the data cause's progress for the watchdog (record 35
     * section 5.5): written under Lock by the service's owner, read
     * without it as a monotonic ULONG. */
    volatile ULONG RxTaken;

    /* The rings' memory (cm_pool.c): at the first service after a start,
     * kept until the stop; MemMayRun while a ring may still write it. */
    ULONG MemOn;
    ULONG MemMayRun;
    ULONG MemKept;          /* tuples held with the adapter after stop */
    ULONG RxFrames;
    ULONG TxFrames;
    PVOID RxDescVa;
    PVOID TxDescVa;
    ULONG RxDescPa;
    ULONG TxDescPa;
    PVOID RxBufVa[CM_NETR_MAX_FRAMES];
    PVOID TxBufVa[CM_NETR_MAX_FRAMES];
    ULONG RxBufPa[CM_NETR_MAX_FRAMES];
    ULONG TxBufPa[CM_NETR_MAX_FRAMES];

    /* The poll timer, its DPC and the service DPC (record 35 section 5.4),
     * in the NHI's extension for its life. InFlight counts the timer's
     * share while it is set and the service's while it is queued or
     * running, plus one while the rings are on; Idle is set when it
     * reaches 0. */
    KDPC ServiceDpc;
    KDPC TimerDpc;
    KTIMER Timer;
    volatile LONG InFlight;
    KEVENT Idle;
    KSPIN_LOCK OwnerLock;
    ULONG Owner;
    ULONG Pending;
    ULONG Pinned;           /* the image pinned at the first timer arming  */

    CM_NET_COUNTERS Counters;
} CM_NET, *PCM_NET;

#endif /* CM_NET_H */
