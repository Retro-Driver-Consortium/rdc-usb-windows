/* rdcu_nc.h - the pure core of the native network miniports.
 *
 * Frozen with design record 0267 sections 3.1 to 3.3. A change goes through the
 * lane that owns the core.
 */
#ifndef RDCU_NC_H
#define RDCU_NC_H

typedef unsigned char  RDCU_U8;
typedef unsigned short RDCU_U16;
typedef unsigned long  RDCU_U32;

#define RDCU_NC_OK            0x00000000UL   /* NDIS_STATUS_SUCCESS */
#define RDCU_NC_PENDING       0x00000103UL   /* NDIS_STATUS_PENDING */
#define RDCU_NC_FAILURE       0xC0000001UL
#define RDCU_NC_NOT_SUPPORTED 0xC00000BBUL
#define RDCU_NC_INVALID_LEN   0xC0010014UL
#define RDCU_NC_INVALID_DATA  0xC0010015UL
#define RDCU_NC_BUF_TOO_SHORT 0xC0010016UL
#define RDCU_NC_RESOURCES     0xC000009AUL

#define RDCU_NC_SEND_ACCEPTED 0   /* queued to the USB4 ring */
#define RDCU_NC_SEND_FULL     1   /* no descriptor: the edge fails RESOURCES;
                                   * RdcuNcRun later calls SendResources */
#define RDCU_NC_SEND_DOWN     2   /* link down: edge completes OK, dropped (counted) */

typedef struct _RDCU_NC RDCU_NC;           /* opaque */
typedef void *RDCU_NC_TOKEN;               /* the edge's send handle (a packet) */

/* LOCK RULE. The core's lock is the host's Lock/Unlock. RdcuNcRun calls
 * Indicate, IndicateDone, SendDone, LinkStatus and SendResources with that
 * lock RELEASED, and RdcuNcSend, RdcuNcQuery and RdcuNcSet may be called from
 * inside any of them (a protocol sending from its receive handler on the full
 * MAC, and the MAC's own loopback). The core never calls a host callback
 * other than Lock, Unlock, NowMs and Kick while holding the lock, and an edge
 * must not hold the lock Lock takes while it calls the core. On NT 3.1 Lock
 * and Unlock are the MAC adapter's spin lock; the MAC does not hold it across
 * a call into the core. */
typedef struct _RDCU_NC_HOST {
    RDCU_U32 Size;                         /* sizeof(RDCU_NC_HOST) */
    void *EdgeContext;
    /* Memory, nonpaged, IRQL <= DISPATCH. */
    void *(*Alloc)(void *ctx, RDCU_U32 bytes);
    void  (*Free)(void *ctx, void *p, RDCU_U32 bytes);
    /* One lock around the core's queues; DISPATCH or above, never nested.
     * NT: NdisAcquireSpinLock. 95: the system's masking lock. */
    void  (*Lock)(void *ctx);
    void  (*Unlock)(void *ctx);
    /* Milliseconds from a free-running clock; any IRQL. */
    RDCU_U32 (*NowMs)(void *ctx);
    /* Ask for RdcuNcRun at the edge's next timer. May be called from any
     * thread or DPC; on 95 it only sets an interlocked flag. */
    void  (*Kick)(void *ctx);
    /* Copy n bytes of the send `token` from `offset` into dst. The core
     * copies once, straight into the reserved USB4 frames. DISPATCH. */
    void  (*CopyPacket)(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 offset,
                        RDCU_U8 *dst, RDCU_U32 n);
    /* Receive indication, only from RdcuNcRun, at DISPATCH, lock released.
     * The frame is valid until the call returns. The edge indicates the WHOLE
     * frame as the lookahead (14-byte header, lookahead and size = the rest);
     * TransferData copies from that frame during the indication, before
     * Indicate returns, synchronously. */
    void  (*Indicate)(void *ctx, const RDCU_U8 *frame, RDCU_U32 len);
    /* Once after each RdcuNcRun batch that indicated any frame. */
    void  (*IndicateDone)(void *ctx);
    /* A send completed; `ok` 1 or 0. Only from RdcuNcRun. */
    void  (*SendDone)(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 ok);
    /* Descriptors freed after a RDCU_NC_SEND_FULL: the edge may send again
     * (NT and 95: NdisMSendResourcesAvailable; the full MAC retries from its
     * own queue). Only from RdcuNcRun. */
    void  (*SendResources)(void *ctx);
    /* The link changed. Only from RdcuNcRun. */
    void  (*LinkStatus)(void *ctx, RDCU_U32 up);
    void  (*Log)(void *ctx, const char *what, RDCU_U32 value);
} RDCU_NC_HOST;

typedef struct _RDCU_NC_LINKINFO {
    RDCU_U32 Size;
    RDCU_U32 LinkUp;
    RDCU_U8  Mac[6];
    RDCU_U8  Pad[2];
    RDCU_U32 Mbps;                 /* 0 when unknown */
    RDCU_U32 MaxFrame;             /* Ethernet frame, 1514 */
} RDCU_NC_LINKINFO;

typedef struct _RDCU_NC_STATS {
    RDCU_U32 Size;
    RDCU_U32 TxOk, TxErr, RxOk, RxErr, RxNoBuf, TxDown, RxNotUp, TxFullWaits;
    RDCU_U32 TxBytesLo, TxBytesHi, RxBytesLo, RxBytesHi;
} RDCU_NC_STATS;

struct _RDCU_LK;                            /* rdcu_nc_lookup.h */

/* PASSIVE_LEVEL. Create does no lookup. OK or FAILURE (nothing allocated). */
RDCU_U32 RdcuNcCreate(const RDCU_NC_HOST *host, RDCU_NC **out);
/* PASSIVE_LEVEL, bounded. Frees the core; the edge has completed DetachStep
 * (or never attached). */
void     RdcuNcDestroy(RDCU_NC *nc);

/* Attach and detach are steps, <= DISPATCH_LEVEL, called from the edge's
 * timer until they stop returning RDCU_NC_PENDING. They never wait.
 * AttachStep: RdcuLkReady for the table; the table's QueryInfo polled for a
 * MAC that is not all zero (no wait, PENDING until it is, FAILURE after 5000
 * ms by NowMs); then RdcuLkServiceOpen and RdcuLkServiceDone (on NT the lookup's
 * work item does the PASSIVE Open; on 95 the mailbox does). Returns OK once the
 * service is open, PENDING to be called again on the next tick, or FAILURE (the
 * edge retries from the start after RdcuNcDetachStep). DetachStep: the
 * lookup's ServiceClose and ServiceDone; OK once closed, so that no callback
 * comes after. */
RDCU_U32 RdcuNcAttachStep(RDCU_NC *nc, struct _RDCU_LK *lk);
#if defined(XHCI_FLAVOUR_QEMU)
typedef struct _RDCU_NC_ATTACH_TRACE {
    RDCU_U32 StartMs, TableMs, MacMs;
    int SawTable, SawMac;
} RDCU_NC_ATTACH_TRACE;

/* Same attach step, with optional timestamps owned by Initialize. */
RDCU_U32 RdcuNcAttachStepTrace(RDCU_NC *nc, struct _RDCU_LK *lk,
                              RDCU_NC_ATTACH_TRACE *trace);
#endif
RDCU_U32 RdcuNcDetachStep(RDCU_NC *nc);
RDCU_U32 RdcuNcIsAttached(const RDCU_NC *nc);

/* <= DISPATCH_LEVEL. */
RDCU_U32 RdcuNcSend(RDCU_NC *nc, RDCU_NC_TOKEN token, RDCU_U32 len); /* RDCU_NC_SEND_* */
/* DISPATCH_LEVEL, the edge's timer routine. Drains receive and send
 * completions into the host callbacks; the only caller of Indicate,
 * IndicateDone, SendDone, SendResources and LinkStatus. */
void     RdcuNcRun(RDCU_NC *nc);

/* <= DISPATCH_LEVEL. `oid` is the NDIS OID; results are RDCU_NC_*. */
RDCU_U32 RdcuNcQuery(RDCU_NC *nc, RDCU_U32 oid, void *buf, RDCU_U32 buflen,
                     RDCU_U32 *written, RDCU_U32 *needed);
RDCU_U32 RdcuNcSet(RDCU_NC *nc, RDCU_U32 oid, const void *buf, RDCU_U32 buflen,
                   RDCU_U32 *read, RDCU_U32 *needed);
void     RdcuNcLinkInfo(RDCU_NC *nc, RDCU_NC_LINKINFO *out);
void     RdcuNcGetStats(RDCU_NC *nc, RDCU_NC_STATS *out);

#endif /* RDCU_NC_H */
