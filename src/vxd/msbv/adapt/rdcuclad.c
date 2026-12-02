/*
 * rdcuclad.c - the adapter of the class-driver contract's lower edge
 * (src/include/rdcuclle.h, draft 0.3) over rdc-usb-core's host contract
 * (rdcuhost.h, contract 0.14 or later): record 0008's rows rewritten onto
 * the contract's device layer (record 0008, section 18; roadmap task 1.3),
 * the contract form of the build switch in rdcuclac.h, the only form since
 * the interim seam's end (rdc-usb-core's record 0056, step 11). It knows
 * no device kind and holds no controller logic.
 *
 * DRAFT, as rdcuclle.h is. Each operation, over the contract:
 *   - RdcuClDevInfo over RdcuDevInfo, with the function's exact interface
 *     set (section 3.1); RdcuClDevQuery from the device layer's limits;
 *   - RdcuClDevControl: a client's control transfer on the default pipe
 *     (RdcuDevPipe0, RdcuXferSubmit with Setup), waited for with the
 *     timeout asked and ended by the work form of the cancel at its end;
 *     inside a function's restore entry, where the core refuses a client's
 *     transfer, the synchronous form, RdcuDevControl;
 *   - RdcuClPipeOpen over RdcuPipeOpen, every slot and its bounce buffer
 *     allocated there; RdcuClPipeClose over RdcuPipeClose;
 *   - RdcuClXferSubmit over RdcuXferSubmit: one active owner per pipe, as
 *     the seam form keeps it, its transfer split into the core's own
 *     (RDCU_DEV_INFO.MaxTransfer) and its trailing zero-length packet sent
 *     by the adapter; an isochronous transfer given whole;
 *   - the isochronous slice (record 0008, section 21; rdc-usb-core's
 *     record 0063): RDCUCL_XF_ISO_ASAP as RDCU_ISO_ASAP and a stated start
 *     frame as RDCU_ISO_AT_FRAME; the pipe's limits read at its open
 *     (RdcuPipeIsoInfo); each packet's result, a packet the core answers
 *     late (RDCU_E_FRAME) a lost interval, RDCUCL_E_IO; every packet of a
 *     transfer that did not run failed with it; StartFrame given back
 *     where the core keeps the frame axis; a start frame the core refuses
 *     at the submit accepted and completed RDCUCL_E_BAD_FRAME later, by
 *     RdcuClAcDeferred or by a drain of its pipe, never inside the submit;
 *     RdcuClBusFrame over RdcuCtlFrame of the controller the host gives
 *     (RdcuClAcSetCtl), else the frame of an open isochronous pipe of the
 *     function;
 *   - RdcuClXferCancel over RdcuXferCancelRequest, whose hardware part is
 *     the core's work entry; the transfers queued behind the owner up to
 *     the target, and the owner, ended with it (rdcuclle.h allows the
 *     transfers accepted on the route before the call);
 *   - RdcuClPipeCancel over RdcuXferCancel, the work form; RdcuClPipeReset
 *     over RdcuXferCancel and RdcuPipeReset;
 *   - RdcuClIfSelect over RdcuDevSelectAlt, which drains and closes the
 *     interface's pipes and reserves the new alternate's periodic
 *     endpoints before SET_INTERFACE;
 *   - RdcuClDevReset over RdcuDevReset, both kinds: the adapter gates the
 *     function's pipes, and the core's three upcalls, which the host gives
 *     to RdcuClAcResetBegin, Restore and End, run every function's reset
 *     entries; a cycle's absence and a port reset's device that did not
 *     come back are the host's absence (RdcuClAcAbsentBegin and End);
 *   - kept transfers: RdcuSvcXferKept, which the host gives to
 *     RdcuClAcXferKept, and a drain whose transfer the core still holds
 *     once its cancel has returned, each complete the class transfer once
 *     with RDCUCL_E_KEPT; the slot and its bounce buffer stay the core's;
 *   - streams: none (the shared layer's cores have none; rdcuhost.h,
 *     RdcuXferSubmit refuses a StreamId), RdcuClStreamsQuery answering 0.
 *
 * The hosts it is for (question 816): those of question 412, whose
 * deferred entry never runs while their work sequence runs nor on another
 * processor beside it, but between work entries and inside the contract's
 * waits (rdc-usb-dos runs its deferred run "never while the worker runs").
 * The adapter's drains, cancels and gates rest on it: a callback of the
 * core never runs part-way beside an operation of the adapter. And the
 * callback's argument is the owner's transfer, as the shared layer's cores
 * give it (rdcuhost.h: a copy only from xHCI98's engine, which this form
 * is not over); the control transfer alone reads only the guaranteed
 * Status and Actual of it.
 *
 * Locks. A pipe's state and its slots are guarded by its controller's
 * lock, RdcuSvcCtlLock, held for a few instructions, never across a call
 * of the core, a wait or a class completion (rdcuhost.h: the device layer
 * is called with the lock not held). The devices and their functions are
 * guarded by a flag taken by RdcuSvcAtomicXchg, the contract's one
 * service for state that is not one controller's, held the same way.
 *
 * Buffers: draft 0.3 still gives a transfer no device address (question
 * 190), so every transfer goes through a bounce buffer of its slot, from
 * RdcuSvcDmaAlloc, its data copied in before and out after; on a
 * controller that takes a page list (RDCU_DEV_INFO.SgMax not 0) the
 * buffer goes as one, so that a transfer the core cannot end is held and
 * its memory kept, never reused (rdcuhost.h, the transfer description;
 * the seam form's question 93).
 *
 * C89, no C library.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcuclac.h"

#define AD_DEV_MAGIC    0x76446441UL    /* "AdDv" */
#define AD_PIPE_MAGIC   0x70506441UL    /* "AdPp" */

/* An endpoint's transfer type (USB 2.0 Table 9-13, bmAttributes). */
#define AD_EP_CONTROL   0UL
#define AD_EP_ISO       1UL
#define AD_EP_BULK      2UL
#define AD_EP_INTERRUPT 3UL

/* A pipe's state. AD_DRAINING: a drain runs, or the device's reset has
   its gate closed; no transfer is taken. AD_DEAD: the core closed its
   pipe (a select of its interface, a reset of the device, the device's
   absence); the handle is no longer called, and only a close or the
   unbind ends the adapter's pipe. A pipe one of whose transfers the core
   holds (Held) takes no transfer again until it is closed. */
#define AD_OPEN         1UL
#define AD_DRAINING     2UL
#define AD_DEAD         3UL

/* A device's place in a reset (record 0008, section 3.8). */
#define AD_PH_NONE      0UL
#define AD_PH_BEGIN     1UL     /* the gate closed; the begin entries */
#define AD_PH_CORE      2UL     /* the core drains, resets and configures */
#define AD_PH_RESTORE   3UL     /* the restore entries, still gated */
#define AD_PH_END       4UL     /* the gate lifted; the end entries */

/* What an operation is to the reset's gate. */
#define AD_G_QUIESCE    1UL     /* RdcuClPipeCancel, RdcuClPipeClose: in a begin entry */
#define AD_G_RESTORE    2UL     /* RdcuClIfSelect, RdcuClPipeOpen, RdcuClDevControl: in a restore entry */
#define AD_G_OTHER      3UL

/* A device's absence. */
#define AD_ABS_NONE     0UL
#define AD_ABS_BEGUN    1UL     /* inside the absence upcall: the core's handles still valid */
#define AD_ABS_ENDED    2UL     /* the upcall returned: none is called */

/* A slot's word, read and written under its controller's lock. */
#define AD_FREE         0
#define AD_QUEUED       1       /* accepted, behind the pipe's owner */
#define AD_OWNER        2       /* the pipe's owner, or an isochronous transfer, the core's */
#define AD_KEPT         3       /* the core holds its transfer for the rest of the run */
#define AD_ORPHAN       4       /* its class transfer ended while the core may still call it back */
#define AD_REFUSED      5       /* isochronous, refused by the core for its start frame: accepted,
                                   on AdRefused until RdcuClAcDeferred or a drain completes it */

typedef struct AdUdev AD_UDEV;
typedef struct AdSlot AD_SLOT;
typedef struct AdCtl AD_CTL;

/* One class transfer in flight: the core's transfer, reused for each of
   its parts, and the class transfer it carries. */
struct AdSlot {
    RDCU_XFER           X;              /* Context: the slot */
    RDCUCL_XFER        *Xfer;
    RDCUCL_PIPE        *Pipe;
    AD_SLOT            *Next;           /* the free list, or the pipe's queue */
    AD_SLOT            *RNext;          /* AdRefused, under the flag */
    ULONG               RSeq;           /* its place in the order refused, under the flag */
    UCHAR              *Bounce;
    RDCU_DEVADDR        BounceDev;
    RDCU_DEVADDR       *Pages;          /* the bounce buffer's pages; NULL without a page list */
    RDCU_ISO_PACKET    *Iso;            /* isochronous: MaxPackets entries */
    ULONG               Done;           /* bytes moved by its ended parts */
    ULONG               Seg;            /* the length of its part in the core */
    ULONG               Gen;            /* its submission, for RdcuClXferCancel */
    UCHAR               Word;           /* AD_FREE ... AD_ORPHAN */
    UCHAR               Zlp;            /* a zero-length packet still to send */
    UCHAR               Cxl;            /* to be ended as cancelled */
    UCHAR               InCore;         /* a part given to the core, its callback not yet run */
};

struct RdcuClPipe {
    ULONG               Magic;
    RDCUCL_DEV         *Dev;
    RDCU_HOST          *Host;           /* its controller's, for the lock; kept with its memory */
    RDCUCL_PIPE        *Next;           /* the function's pipes, or the kept ones */
    RDCU_PIPE          *Core;
    const UCHAR        *Ep;
    ULONG               Interface;
    ULONG               Type;           /* AD_EP_* */
    ULONG               MaxPacket;
    ULONG               In;
    ULONG               State;          /* AD_OPEN, AD_DRAINING, AD_DEAD */
    ULONG               Held;           /* a transfer of it held by the core */
    ULONG               Outstanding;    /* accepted, completion not yet returned */
    ULONG               Gen;
    AD_SLOT            *Owner;
    AD_SLOT            *QHead;
    AD_SLOT            *QTail;
    AD_SLOT            *Free;
    AD_SLOT            *Slots;
    ULONG               SlotCount;
    ULONG               MaxLength;      /* each slot's bounce buffer */
    ULONG               MaxPackets;
    ULONG               Axis;           /* isochronous: the core gives the slice (its frame axis) */
    ULONG               SegMax;         /* the largest part given to the core */
    ULONG               PageCount;      /* pages in each slot's list; 0: none */
};

/* The control transfer of a device, kept between calls; abandoned (never
   freed) when the core keeps or may still call back its transfer. */
struct AdCtl {
    RDCU_XFER           X;
    RDCU_EVENT          Ev;
    RDCU_HOST          *Host;
    UCHAR              *Bounce;
    RDCU_DEVADDR        BounceDev;
    ULONG               Size;
    RDCU_STATUS         Status;         /* the callback argument's (rdcuhost.h guarantees it) */
    ULONG               Actual;
    volatile ULONG      Done;
    volatile ULONG      Kept;
};

/* One device the core presented, and the functions bound on it. */
struct AdUdev {
    AD_UDEV            *Next;
    RDCU_HOST          *Host;
    RDCU_DEV           *Dev;            /* NULL once its absence has ended */
    RDCUCL_DEV         *Funcs;          /* in the order bound */
    const UCHAR        *Config;
    ULONG               ConfigLength;
    ULONG               Speed;
    ULONG               Phase;          /* AD_PH_* */
    RDCUCL_DEV         *Asker;          /* the function whose RdcuClDevReset runs, or NULL */
    ULONG               Admitted;       /* the reset reached its Begin */
    ULONG               Finished;       /* the reset's pipes made invalid */
    ULONG               Absent;         /* AD_ABS_* */
    ULONG               Ep0Busy;
    ULONG               SgMax;
    ULONG               MaxTransfer;
    ULONG               MaxControl;
    AD_CTL             *Ctl;
};

struct RdcuClDev {
    ULONG               Magic;
    AD_UDEV            *U;
    RDCUCL_DEV         *Next;           /* the device's functions */
    RDCUCL_PIPE        *Pipes;          /* guarded by the controller's lock */
    ULONG               Mask[8];
    ULONG               First;
    ULONG               Count;
    ULONG               InEntry;        /* its reset entry runs */
    ULONG               Leaving;        /* RdcuClAcDetachBegin marked it, under the flag */
    ULONG               Joined;         /* takes part in the reset running, under the flag */
    const RDCUCL_AC_RESET_OPS *ResetOps;
    PVOID               ResetCtx;
};

static AD_UDEV *AdDevs;
static RDCUCL_PIPE *AdKeptPipes;
static volatile RDCU_U32 AdListBusy;
/* The isochronous transfers the core refused for their start frame, in
   the order refused, and the controllers the host gave (RdcuClAcSetCtl);
   both under the flag. */
static AD_SLOT *AdRefused;
static ULONG AdRefusedSeq;
static struct {
    RDCU_HOST  *Host;
    RDCU_CTL   *Ctl;
} AdCtls[RDCUCL_AC_CTLS_MAX];

static void AdDone(RDCU_XFER *c);
static void AdCtlDone(RDCU_XFER *c);

static void AdCopy(UCHAR *dst, const UCHAR *src, ULONG n)
{
    while (n-- != 0) {
        *dst++ = *src++;
    }
}

static void AdZero(void *p, ULONG n)
{
    UCHAR *b = (UCHAR *)p;

    while (n-- != 0) {
        *b++ = 0;
    }
}

/* The flag over the devices, their functions and the kept pipes. Taken in
   any context for a few instructions; nothing is called inside it. */
static void AdTake(void)
{
    while (RdcuSvcAtomicXchg(&AdListBusy, 1) != 0) {
    }
}

static void AdGive(void)
{
    (void)RdcuSvcAtomicXchg(&AdListBusy, 0);
}

static RDCU_TOKEN AdLock(RDCU_HOST *host)
{
    return RdcuSvcCtlLock(host);
}

static void AdUnlock(RDCU_HOST *host, RDCU_TOKEN t)
{
    RdcuSvcCtlUnlock(host, t);
}

static void AdLog(const char *text)
{
    (void)RdcuSvcLogLine(text);
}

/* ------------------------------------------------------------------ */
/* The status mapping (record 0008, section 5)                         */
/* ------------------------------------------------------------------ */

/* RDCU_E_STALL to RDCU_E_KEPT have the class contract's values (rdcuclle.h,
   rdcuhost.h): passed as they are. RDCU_E_FRAME (0.16), a start frame
   refused, is draft 0.3's RDCUCL_E_BAD_FRAME, whose value is the
   contract's RDCU_E_LOST (record 0008, section 21); anything else,
   RDCU_E_LOST among them, is a failure. A packet's RDCU_E_FRAME is not
   mapped here: it is a lost interval (AdDone). */
RDCUCL_STATUS RdcuClAcMapStatus(LONG s)
{
    if (s <= 0 && s >= RDCUCL_E_KEPT) {
        return (RDCUCL_STATUS)s;
    }
    if (s == RDCU_E_FRAME) {
        return RDCUCL_E_BAD_FRAME;
    }
    return RDCUCL_E_FAILED;
}

/* ------------------------------------------------------------------ */
/* Descriptors, the set, the devices                                   */
/* ------------------------------------------------------------------ */

static const UCHAR *AdNextDesc(const UCHAR *cur, const UCHAR *end)
{
    if (cur == NULL || cur >= end || cur[0] < 2) {
        return NULL;
    }
    cur += cur[0];
    if (cur + 2 > end || cur[0] < 2 || cur + cur[0] > end) {
        return NULL;
    }
    return cur;
}

static BOOLEAN AdInSet(const RDCUCL_DEV *dev, ULONG n)
{
    return (BOOLEAN)(n < 256 && (dev->Mask[n >> 5] & (1UL << (n & 31))) != 0);
}

static BOOLEAN AdDevValid(const RDCUCL_DEV *dev)
{
    return (BOOLEAN)(dev != NULL && dev->Magic == AD_DEV_MAGIC);
}

static BOOLEAN AdPipeValid(const RDCUCL_PIPE *pipe)
{
    return (BOOLEAN)(pipe != NULL && pipe->Magic == AD_PIPE_MAGIC);
}

/* The device the core gave as dev, whose absence has not ended. */
static AD_UDEV *AdFind(RDCU_DEV *dev)
{
    AD_UDEV *u;

    AdTake();
    for (u = AdDevs; u != NULL && u->Dev != dev; u = u->Next) {
    }
    AdGive();
    return dev != NULL ? u : NULL;
}

/* The reset's gate (record 0008, section 3.8): RDCUCL_OK when an operation
   of the kind given may act on the function now; RDCUCL_E_BUSY when the
   gate refuses it; RDCUCL_E_GONE once the device's absence has begun, for
   every operation but the close and the cancel. *phase gets the phase. */
static RDCUCL_STATUS AdGate(const RDCUCL_DEV *dev, ULONG kind, ULONG *phase)
{
    AD_UDEV *u = dev->U;
    ULONG ph, absent;
    BOOLEAN ok;

    AdTake();
    ph = u->Phase;
    absent = u->Absent;
    AdGive();
    ok = (BOOLEAN)(ph == AD_PH_NONE || ph == AD_PH_END);
    if (ph == AD_PH_BEGIN && kind == AD_G_QUIESCE && dev->InEntry) {
        ok = TRUE;
    }
    if (ph == AD_PH_RESTORE && kind == AD_G_RESTORE && dev->InEntry) {
        ok = TRUE;
    }
    if (phase != NULL) {
        *phase = ph;
    }
    if (absent != AD_ABS_NONE && kind != AD_G_QUIESCE) {
        return RDCUCL_E_GONE;
    }
    return ok ? RDCUCL_OK : RDCUCL_E_BUSY;
}

RDCUCL_STATUS RdcuClAcSetReset(RDCUCL_DEV *dev, const RDCUCL_AC_RESET_OPS *ops, PVOID ctx)
{
    RDCUCL_STATUS s = RDCUCL_OK;

    if (!AdDevValid(dev)) {
        return RDCUCL_E_PARAM;
    }
    if (ops != NULL && ops->Restore != NULL && ops->End == NULL) {
        /* a restore's pipes are closed by the function's end alone when
           the reset fails (record 0008, section 14) */
        return RDCUCL_E_PARAM;
    }
    AdTake();
    if (dev->U->Phase != AD_PH_NONE) {
        s = RDCUCL_E_BUSY;
    } else {
        dev->ResetOps = ops;
        dev->ResetCtx = ctx;
    }
    AdGive();
    return s;
}

/* No Detach beside a reset of its device (section 22). Marked at once:
   no reset of the device admitted through RdcuClDevReset until the
   unbind, and one the host makes itself, begun later, enters none of the
   function's entries. Busy while a reset runs whose entries of the
   function may still come, which a reset under way enters to its end;
   inside the device's absence none comes (a cycle has none, a port
   reset's absence follows its End). */
RDCUCL_STATUS RdcuClAcDetachBegin(RDCUCL_DEV *dev)
{
    RDCUCL_STATUS s = RDCUCL_OK;

    if (!AdDevValid(dev)) {
        return RDCUCL_E_PARAM;
    }
    AdTake();
    dev->Leaving = 1;
    if (dev->U->Phase != AD_PH_NONE && dev->U->Absent == AD_ABS_NONE) {
        s = RDCUCL_E_BUSY;
    }
    AdGive();
    return s;
}

RDCUCL_STATUS RdcuClAcBind(RDCU_HOST *host, RDCU_DEV *rdev, const UCHAR *iface,
                           const UCHAR *end, ULONG class_flags, RDCUCL_DEV **out)
{
    RDCU_DEV_INFO di;
    const UCHAR *cfg;
    const UCHAR *cend;
    const UCHAR *d;
    RDCUCL_DEV *dev;
    RDCUCL_DEV **pp;
    RDCUCL_DEV *o;
    AD_UDEV *u;
    AD_UDEV *nu;
    AD_UDEV **up;
    ULONG mask[8];
    ULONG i, n, lo, count;
    BOOLEAN found = FALSE;
    RDCUCL_STATUS s = RDCUCL_OK;
    RDCU_STATUS r;

    if (out == NULL) {
        return RDCUCL_E_PARAM;
    }
    *out = NULL;
    if (host == NULL || rdev == NULL || iface == NULL) {
        return RDCUCL_E_PARAM;
    }
    r = RdcuDevInfo(rdev, &di);
    if (r != RDCU_OK) {
        return RdcuClAcMapStatus(r);
    }
    cfg = di.Config;
    if (cfg == NULL) {
        return RDCUCL_E_PARAM;
    }
    cend = cfg + di.ConfigLength;
    if (end != NULL && end > cfg && end < cend) {
        cend = end;
    }
    for (d = cfg; d != NULL; d = AdNextDesc(d, cend)) {
        if (d == iface) {
            found = TRUE;
            break;
        }
    }
    if (!found || iface[0] < 9 || iface[1] != 4) {
        return RDCUCL_E_PARAM;
    }
    AdZero(mask, sizeof(mask));
    mask[iface[2] >> 5] |= 1UL << (iface[2] & 31);
    if (class_flags & RDCUCL_AC_CLAIMS_ALL) {
        /* the seam's MarkClass rule: the class equal, the number below 32 */
        for (d = AdNextDesc(cfg, cend); d != NULL; d = AdNextDesc(d, cend)) {
            if (d[1] == 4 && d[0] >= 9 && d[5] == iface[5] && d[2] < 32) {
                mask[0] |= 1UL << d[2];
            }
        }
    }
    lo = 256;
    count = 0;
    for (n = 0; n < 256; n++) {
        if (mask[n >> 5] & (1UL << (n & 31))) {
            if (lo == 256) {
                lo = n;
            }
            count++;
        }
    }
    dev = (RDCUCL_DEV *)RdcuSvcMemAlloc(sizeof(*dev));
    nu = (AD_UDEV *)RdcuSvcMemAlloc(sizeof(*nu));
    if (dev == NULL || nu == NULL) {
        RdcuSvcMemFree(dev);
        RdcuSvcMemFree(nu);
        return RDCUCL_E_NOMEM;
    }
    for (i = 0; i < 8; i++) {
        dev->Mask[i] = mask[i];
    }
    dev->First = lo;
    dev->Count = count;
    nu->Host = host;
    nu->Dev = rdev;
    nu->Config = di.Config;
    nu->ConfigLength = di.ConfigLength;
    nu->Speed = di.Speed;
    nu->SgMax = di.SgMax;
    nu->MaxTransfer = di.MaxTransfer;
    nu->MaxControl = di.MaxControl;
    AdTake();
    for (u = AdDevs; u != NULL && u->Dev != rdev; u = u->Next) {
    }
    if (u != NULL) {
        if (u->Absent != AD_ABS_NONE) {
            s = RDCUCL_E_GONE;
        } else if (u->Phase != AD_PH_NONE) {
            /* a reset of the device runs: its functions are fixed until it
               ends (record 0008, section 3.8) */
            s = RDCUCL_E_BUSY;
        } else {
            for (o = u->Funcs; o != NULL && s == RDCUCL_OK; o = o->Next) {
                for (i = 0; i < 8; i++) {
                    if (o->Mask[i] & mask[i]) {
                        s = RDCUCL_E_PARAM;
                    }
                }
            }
        }
    } else {
        u = nu;
        nu = NULL;
        for (up = &AdDevs; *up != NULL; up = &(*up)->Next) {
        }
        *up = u;
    }
    if (s == RDCUCL_OK) {
        dev->U = u;
        dev->Magic = AD_DEV_MAGIC;
        /* at the end, so that the functions are in the order bound, the
           order of a reset's restore and end entries */
        for (pp = &u->Funcs; *pp != NULL; pp = &(*pp)->Next) {
        }
        *pp = dev;
    }
    AdGive();
    RdcuSvcMemFree(nu);
    if (s != RDCUCL_OK) {
        RdcuSvcMemFree(dev);
        return s;
    }
    *out = dev;
    return RDCUCL_OK;
}

/* ------------------------------------------------------------------ */
/* Version, information, values                                        */
/* ------------------------------------------------------------------ */

ULONG RdcuClVersion(void)
{
    return RDCUCL_CONTRACT_VERSION;
}

RDCUCL_STATUS RdcuClDevInfo(RDCUCL_DEV *dev, RDCUCL_DEV_INFO *info)
{
    AD_UDEV *u;
    ULONG i;

    if (!AdDevValid(dev) || info == NULL) {
        return RDCUCL_E_PARAM;
    }
    u = dev->U;
    if (u->Absent == AD_ABS_ENDED) {
        return RDCUCL_E_GONE;
    }
    AdZero(info, sizeof(*info));
    /* RDCU_SPEED_* and RDCUCL_SPEED_* have the same values (rdcuhost.h,
       0.11); the descriptors are the core's, kept as read at bind:
       RDCU_DEV_INFO.Config changes at no other time */
    info->Speed = u->Speed;
    info->Config = u->Config;
    info->ConfigLength = u->ConfigLength;
    if (u->Dev != NULL) {
        RDCU_DEV_INFO di;
        if (RdcuDevInfo(u->Dev, &di) == RDCU_OK) {
            AdCopy(info->Device, di.Device, 18);
        }
    }
    info->FirstInterface = dev->First;
    info->InterfaceCount = dev->Count;
    for (i = 0; i < 8; i++) {
        info->InterfaceMask[i] = dev->Mask[i];
    }
    return RDCUCL_OK;
}

RDCUCL_STATUS RdcuClDevQuery(RDCUCL_DEV *dev, ULONG name, ULONG *value)
{
    if (!AdDevValid(dev) || value == NULL) {
        return RDCUCL_E_PARAM;
    }
    if (name == RDCUCL_Q_MAX_TRANSFER) {
        /* the adapter splits a transfer into the core's own */
        *value = RDCUCL_AC_MAX_TRANSFER;
        return RDCUCL_OK;
    }
    if (name == RDCUCL_Q_MAX_CONTROL) {
        *value = dev->U->MaxControl;
        return RDCUCL_OK;
    }
    /* RDCUCL_Q_RESUME_STATE: the xHCI core's alone (rdcuhost.h, P9) */
    return RDCUCL_E_NOT_SUPPLIED;
}

/* ------------------------------------------------------------------ */
/* The bus frame (record 0008, section 21)                             */
/* ------------------------------------------------------------------ */

RDCUCL_STATUS RdcuClAcSetCtl(RDCU_HOST *host, RDCU_CTL *ctl)
{
    ULONG i;
    ULONG room = RDCUCL_AC_CTLS_MAX;
    RDCUCL_STATUS s = RDCUCL_OK;

    if (host == NULL) {
        return RDCUCL_E_PARAM;
    }
    AdTake();
    for (i = 0; i < RDCUCL_AC_CTLS_MAX && AdCtls[i].Host != host; i++) {
        if (AdCtls[i].Host == NULL && room == RDCUCL_AC_CTLS_MAX) {
            room = i;
        }
    }
    if (i < RDCUCL_AC_CTLS_MAX) {
        AdCtls[i].Ctl = ctl;
        if (ctl == NULL) {
            AdCtls[i].Host = NULL;
        }
    } else if (ctl != NULL) {
        if (room < RDCUCL_AC_CTLS_MAX) {
            AdCtls[room].Host = host;
            AdCtls[room].Ctl = ctl;
        } else {
            s = RDCUCL_E_NOMEM;
        }
    }
    AdGive();
    return s;
}

/* The controller's frame axis (rdc-usb-core record 0063, section 4.1), in
   1 ms frames, the count StartFrame is given in: RdcuCtlFrame of the
   controller the host gave, else the frame RdcuPipeIsoInfo reads with an
   open isochronous pipe's limits, the same axis (question 947). Never
   waits: the core reads its counter under its lock. */
RDCUCL_STATUS RdcuClBusFrame(RDCUCL_DEV *dev, ULONG *frame)
{
    RDCU_CTL *ctl = NULL;
    RDCU_PIPE *core = NULL;
    RDCUCL_PIPE *p;
    RDCU_FRAME now;
    RDCU_ISO_INFO info;
    RDCU_STATUS r;
    RDCUCL_STATUS s;
    ULONG i;
    RDCU_TOKEN t;

    if (frame == NULL) {
        return RDCUCL_E_PARAM;
    }
    *frame = 0;
    if (!AdDevValid(dev)) {
        return RDCUCL_E_PARAM;
    }
    /* RDCUCL_E_BUSY in a reset's steps 1 and 2, nothing asked; RDCUCL_E_GONE
       once the device's absence has begun */
    s = AdGate(dev, AD_G_OTHER, NULL);
    if (s != RDCUCL_OK) {
        return s;
    }
    AdTake();
    for (i = 0; i < RDCUCL_AC_CTLS_MAX; i++) {
        if (AdCtls[i].Host == dev->U->Host) {
            ctl = AdCtls[i].Ctl;
        }
    }
    AdGive();
    if (ctl != NULL) {
        r = RdcuCtlFrame(ctl, &now);
        if (r == RDCU_OK) {
            *frame = now.Frame;
            return RDCUCL_OK;
        }
        if (r != RDCU_E_NOT_SUPPLIED) {
            return RdcuClAcMapStatus(r);
        }
    }
    t = AdLock(dev->U->Host);
    for (p = dev->Pipes; p != NULL; p = p->Next) {
        if (p->Type == AD_EP_ISO && p->Axis && p->State != AD_DEAD) {
            core = p->Core;
            break;
        }
    }
    AdUnlock(dev->U->Host, t);
    if (core == NULL) {
        /* no route for the frame: a core that keeps no axis yet, or none
           given and no isochronous pipe of the function open */
        return RDCUCL_E_NOT_SUPPLIED;
    }
    r = RdcuPipeIsoInfo(core, &info);
    if (r != RDCU_OK) {
        return RdcuClAcMapStatus(r);
    }
    *frame = info.Frame;
    return RDCUCL_OK;
}

/* ------------------------------------------------------------------ */
/* The control transfer (section 3.2)                                  */
/* ------------------------------------------------------------------ */

static void AdCtlDone(RDCU_XFER *c)
{
    AD_CTL *k = (AD_CTL *)c->Context;

    /* the argument may be a copy (rdcuhost.h): its Context, Status and
       Actual are the transfer's */
    k->Status = c->Status;
    k->Actual = (ULONG)c->Actual;
    RdcuSvcEventSet(k->Host, &k->Ev);
    /* the last touch of k: the waiter gives it back only once it reads
       Done, and waits again on the event, set, until then */
    k->Done = 1;
}

/* Inside a restore entry, where the core refuses a client's transfer
   until the reset's end (rdcuhost.h, RdcuSvcDevResetRestore): the
   synchronous form, which takes no OUT data stage and has the core's own
   deadline. */
static RDCUCL_STATUS AdCtlSync(AD_UDEV *u, const UCHAR *setup, PVOID buffer, ULONG wlength,
                               ULONG *bytes)
{
    RDCU_U32 got = 0;
    RDCU_U32 r;

    if ((setup[0] & 0x80) == 0 && wlength != 0) {
        return RDCUCL_E_NOT_SUPPLIED;
    }
    r = RdcuDevControl(u->Dev, setup, wlength, RDCU_CTL_POLICY_WITHDRAW, &got);
    switch (r) {
    case RDCU_CTL_DONE:
        if (got > wlength) {
            got = wlength;
        }
        if (got != 0) {
            got = RdcuDevControlData(u->Dev, buffer, got);
        }
        if (bytes != NULL) {
            *bytes = got;
        }
        return RDCUCL_OK;
    case RDCU_CTL_STALLED:
        return RDCUCL_E_STALL;
    case RDCU_CTL_FAILED:
        return RDCUCL_E_IO;
    default:
        return RDCUCL_E_FAILED;
    }
}

/* The device's control block with a bounce buffer of at least size bytes;
   NULL for no memory. Work context, Ep0Busy held. */
static AD_CTL *AdCtlGet(AD_UDEV *u, ULONG size)
{
    AD_CTL *k = u->Ctl;
    ULONG want = size < 8 ? 8 : size;

    if (k != NULL && k->Size >= want) {
        return k;
    }
    if (k != NULL) {
        RdcuSvcDmaFree(u->Host, k->Bounce, k->Size);
        RdcuSvcMemFree(k);
        u->Ctl = NULL;
    }
    k = (AD_CTL *)RdcuSvcMemAlloc(sizeof(*k));
    if (k == NULL) {
        return NULL;
    }
    k->Bounce = (UCHAR *)RdcuSvcDmaAlloc(u->Host, want, 8, 0x10000UL, &k->BounceDev);
    if (k->Bounce == NULL) {
        RdcuSvcMemFree(k);
        return NULL;
    }
    k->Size = want;
    k->Host = u->Host;
    u->Ctl = k;
    return k;
}

RDCUCL_STATUS RdcuClDevControl(RDCUCL_DEV *dev, const UCHAR *setup,
                               PVOID buffer, ULONG length, ULONG timeout_ms,
                               ULONG *bytes)
{
    AD_UDEV *u;
    AD_CTL *k;
    RDCU_PIPE *ep0;
    ULONG wlength, phase = 0, start, el;
    RDCU_U32 w;
    RDCU_STATUS r;
    RDCUCL_STATUS s;
    BOOLEAN timed = FALSE, word = FALSE, lost = FALSE;

    if (bytes != NULL) {
        *bytes = 0;
    }
    if (!AdDevValid(dev) || setup == NULL) {
        return RDCUCL_E_PARAM;
    }
    u = dev->U;
    wlength = (ULONG)setup[6] | ((ULONG)setup[7] << 8);
    if (wlength > length || wlength > u->MaxControl || timeout_ms == 0 ||
        (wlength != 0 && buffer == NULL)) {
        return RDCUCL_E_PARAM;
    }
    s = AdGate(dev, AD_G_RESTORE, &phase);
    if (s != RDCUCL_OK) {
        return s;
    }
    if (phase == AD_PH_RESTORE) {
        return AdCtlSync(u, setup, buffer, wlength, bytes);
    }
    AdTake();
    if (u->Ep0Busy) {
        s = RDCUCL_E_BUSY;
    } else {
        u->Ep0Busy = 1;
    }
    AdGive();
    if (s != RDCUCL_OK) {
        return s;
    }
    k = AdCtlGet(u, wlength);
    ep0 = RdcuDevPipe0(u->Dev);
    if (k == NULL || ep0 == RDCU_NULL) {
        s = k == NULL ? RDCUCL_E_NOMEM : RDCUCL_E_GONE;
        goto out;
    }
    AdZero(&k->X, sizeof(k->X));
    k->Done = 0;
    k->Kept = 0;
    RdcuSvcEventInit(u->Host, &k->Ev, RDCU_EVENT_NOTIFICATION);
    AdCopy(k->X.Setup, setup, 8);
    k->X.Pipe = ep0;
    k->X.Buffer = k->Bounce;
    k->X.DevAddr = k->BounceDev;
    k->X.Length = wlength;
    k->X.Direction = (setup[0] & 0x80) ? RDCU_DIR_IN : RDCU_DIR_OUT;
    k->X.Flags = RDCU_XFER_SHORT_OK;
    k->X.Complete = AdCtlDone;
    k->X.Context = k;
    if ((setup[0] & 0x80) == 0 && wlength != 0) {
        AdCopy(k->Bounce, (const UCHAR *)buffer, wlength);
    }
    r = RdcuXferSubmit(ep0, &k->X);
    if (r != RDCU_OK) {
        s = RdcuClAcMapStatus(r);
        goto out;
    }
    start = RdcuSvcClockMs();
    for (;;) {
        if (k->Done || k->Kept) {
            break;
        }
        el = RdcuSvcClockMs() - start;
        if (el >= timeout_ms) {
            timed = TRUE;
            break;
        }
        w = RdcuSvcEventWait(u->Host, &k->Ev, timeout_ms - el);
        if (w == RDCU_WAIT_CANCELLED) {
            word = TRUE;
            break;
        }
    }
    if (timed && !k->Done && !k->Kept) {
        /* the work form ends the client's transfers of the default pipe
           alone, never the core's own (rdcuhost.h, RdcuDevPipe0); this is
           the device's one, Ep0Busy held */
        if (RdcuXferCancel(ep0) == RDCU_E_CANCELLED) {
            word = TRUE;
        }
    }
    if (!k->Done) {
        /* held, or still the core's while its controller stops: the block
           is left to it for the rest of the run */
        lost = TRUE;
        s = word ? RDCUCL_E_CANCELLED : (k->Kept ? RDCUCL_E_KEPT : RDCUCL_E_TIMEOUT);
    } else if (timed) {
        s = RDCUCL_E_TIMEOUT;
    } else {
        s = RdcuClAcMapStatus(k->Status);
        if (s == RDCUCL_OK || s == RDCUCL_E_SHORT) {
            ULONG got = k->Actual;
            if (got > wlength) {
                got = wlength;
            }
            if ((setup[0] & 0x80) != 0 && got != 0) {
                AdCopy((UCHAR *)buffer, k->Bounce, got);
            }
            if (bytes != NULL) {
                *bytes = got;
            }
            s = RDCUCL_OK;
        }
    }
out:
    AdTake();
    if (lost) {
        u->Ctl = NULL;
    }
    u->Ep0Busy = 0;
    AdGive();
    return s;
}

/* ------------------------------------------------------------------ */
/* The pipe                                                            */
/* ------------------------------------------------------------------ */

/* The endpoint descriptor is one of the configuration's, of one of the
   function's interfaces, and not a control endpoint; which alternate it
   belongs to the core checks (rdcuhost.h, RdcuPipeOpen). */
static BOOLEAN AdEndpointOk(const RDCUCL_DEV *dev, const UCHAR *ep, ULONG *ifnum)
{
    const UCHAR *cfg = dev->U->Config;
    const UCHAR *end;
    const UCHAR *d;
    ULONG cur_if = 256;

    if (cfg == NULL || ep == NULL) {
        return FALSE;
    }
    end = cfg + dev->U->ConfigLength;
    if (ep < cfg || ep >= end) {
        return FALSE;
    }
    for (d = AdNextDesc(cfg, end); d != NULL && d <= ep; d = AdNextDesc(d, end)) {
        if (d[1] == 4 && d[0] >= 9) {
            cur_if = d[2];
        }
        if (d == ep) {
            if (d[1] != 5 || d[0] < 7 || (d[3] & 3) == AD_EP_CONTROL) {
                return FALSE;
            }
            if (cur_if >= 256 || !AdInSet(dev, cur_if)) {
                return FALSE;
            }
            *ifnum = cur_if;
            return TRUE;
        }
    }
    return FALSE;
}

/* What an open made, given back: no slot of it is the core's. */
static void AdFreePipe(RDCUCL_PIPE *p)
{
    ULONG i;

    for (i = 0; p->Slots != NULL && i < p->SlotCount; i++) {
        if (p->Slots[i].Bounce != NULL) {
            RdcuSvcDmaFree(p->Host, p->Slots[i].Bounce, p->MaxLength);
        }
    }
    RdcuSvcMemFree(p->Slots);
    RdcuSvcMemFree(p);
}

/* The smallest power of two of at least a page that size fits in, so that
   no bounce buffer crosses a 64 KB line (as the seam form's segments
   never did). */
static RDCU_SIZE AdBoundary(ULONG size)
{
    RDCU_SIZE b = RDCU_PAGE_SIZE;

    while (b < size) {
        b <<= 1;
    }
    return b;
}

RDCUCL_STATUS RdcuClPipeOpen(RDCUCL_DEV *dev, const UCHAR *endpoint,
                             const RDCUCL_PIPE_CAPS *caps, RDCUCL_PIPE **out)
{
    RDCUCL_PIPE *p;
    AD_UDEV *u;
    ULONG ifnum = 0, type, slots, max, i, j, npages = 0;
    ULONG phase = 0;
    UCHAR *block;
    RDCU_STATUS r;
    RDCUCL_STATUS s;
    RDCU_TOKEN t;

    if (out == NULL) {
        return RDCUCL_E_PARAM;
    }
    *out = NULL;
    if (!AdDevValid(dev) || caps == NULL) {
        return RDCUCL_E_PARAM;
    }
    u = dev->U;
    slots = caps->Transfers;
    max = caps->MaxLength;
    if (slots == 0 || slots > RDCUCL_AC_SLOTS_MAX || max == 0 || max > RDCUCL_AC_MAX_TRANSFER) {
        return RDCUCL_E_PARAM;
    }
    s = AdGate(dev, AD_G_RESTORE, &phase);
    if (s != RDCUCL_OK) {
        return s;
    }
    if (!AdEndpointOk(dev, endpoint, &ifnum)) {
        return RDCUCL_E_PARAM;
    }
    type = endpoint[3] & 3UL;
    if ((type == AD_EP_ISO) ? (caps->MaxPackets == 0 || caps->MaxPackets > RDCUCL_AC_PACKETS_MAX) :
                              caps->MaxPackets != 0) {
        return RDCUCL_E_PARAM;
    }
    /* an isochronous transfer is given to the core whole */
    if (type == AD_EP_ISO && u->MaxTransfer != 0 && max > u->MaxTransfer) {
        return RDCUCL_E_PARAM;
    }
    /* the interval asked is checked as the header bounds it; the contract
       opens an endpoint at its descriptor's alone, which rdcuclle.h allows
       a layer below with no route for one */
    if (caps->Interval != 0 &&
        (type != AD_EP_INTERRUPT ||
         caps->Interval > (u->Speed >= RDCUCL_SPEED_HIGH ? 16UL : 255UL))) {
        return RDCUCL_E_PARAM;
    }
    if (((ULONG)endpoint[4] | ((ULONG)endpoint[5] << 8)) % 0x800UL == 0) {
        return RDCUCL_E_PARAM;
    }
    if (u->SgMax != 0 && type != AD_EP_ISO) {
        npages = (max + RDCU_PAGE_SIZE - 1) / RDCU_PAGE_SIZE;
    }
    /* every slot here, in work context, so that no submit allocates
       (roadmap question 51): the slots, then each one's page list and
       packet list in the same block */
    p = (RDCUCL_PIPE *)RdcuSvcMemAlloc(sizeof(*p));
    if (p == NULL) {
        return RDCUCL_E_NOMEM;
    }
    p->Host = u->Host;
    p->MaxLength = max;
    p->SlotCount = slots;
    p->Slots = (AD_SLOT *)RdcuSvcMemAlloc(slots * (sizeof(AD_SLOT) + npages * sizeof(RDCU_DEVADDR) +
                                                    caps->MaxPackets * sizeof(RDCU_ISO_PACKET)));
    if (p->Slots == NULL) {
        AdFreePipe(p);
        return RDCUCL_E_NOMEM;
    }
    block = (UCHAR *)(p->Slots + slots);
    for (i = 0; i < slots; i++) {
        AD_SLOT *x = &p->Slots[i];
        x->Pipe = p;
        x->Bounce = (UCHAR *)RdcuSvcDmaAlloc(u->Host, max, RDCU_PAGE_SIZE, AdBoundary(max), &x->BounceDev);
        if (x->Bounce == NULL) {
            AdFreePipe(p);
            return RDCUCL_E_NOMEM;
        }
        if (npages != 0) {
            x->Pages = (RDCU_DEVADDR *)(PVOID)block;
            block += npages * sizeof(RDCU_DEVADDR);
            for (j = 0; j < npages; j++) {
                x->Pages[j] = x->BounceDev + j * RDCU_PAGE_SIZE;
            }
        }
        if (caps->MaxPackets != 0) {
            x->Iso = (RDCU_ISO_PACKET *)(PVOID)block;
            block += caps->MaxPackets * sizeof(RDCU_ISO_PACKET);
        }
        x->Next = (i + 1 < slots) ? &p->Slots[i + 1] : NULL;
    }
    p->Free = &p->Slots[0];
    p->Ep = endpoint;
    p->Interface = ifnum;
    p->Type = type;
    p->In = (endpoint[2] & 0x80) ? 1UL : 0UL;
    p->MaxPacket = ((ULONG)endpoint[4] | ((ULONG)endpoint[5] << 8)) & 0x7FFUL;
    p->MaxPackets = caps->MaxPackets;
    p->PageCount = npages;
    /* the largest part: the core's largest transfer, a page list's span
       where one is given, the bounce buffer */
    p->SegMax = max;
    if (u->MaxTransfer != 0 && p->SegMax > u->MaxTransfer) {
        p->SegMax = u->MaxTransfer;
    }
    if (npages != 0 && p->SegMax > u->SgMax) {
        p->SegMax = u->SgMax;
    }
    r = RdcuPipeOpen(u->Dev, endpoint, &p->Core);
    if (r != RDCU_OK) {
        AdFreePipe(p);
        return RdcuClAcMapStatus(r);
    }
    if (type == AD_EP_ISO) {
        /* the pipe's limits (rdc-usb-core record 0063, section 4.2): a core
           that gives them keeps the frame axis, places a stated start
           frame and writes StartFrame on it; one that does not yet answers
           RDCU_E_NOT_SUPPLIED, and a stated start frame is then its
           RDCU_E_NOT_SUPPLIED at the submit (question 951) */
        RDCU_ISO_INFO info;
        r = RdcuPipeIsoInfo(p->Core, &info);
        if (r == RDCU_OK) {
            p->Axis = 1;
            if (info.MaxPackets != 0 && caps->MaxPackets > info.MaxPackets) {
                /* more than the core takes in one transfer (rdcuclle.h,
                   RDCUCL_PIPE_CAPS: above what the layer below can give) */
                r = RDCU_E_PARAM;
            }
        } else if (r == RDCU_E_NOT_SUPPLIED) {
            r = RDCU_OK;
        }
        if (r != RDCU_OK) {
            (void)RdcuPipeClose(p->Core);
            AdFreePipe(p);
            return RdcuClAcMapStatus(r);
        }
    }
    p->Dev = dev;
    p->State = AD_OPEN;
    p->Magic = AD_PIPE_MAGIC;
    t = AdLock(u->Host);
    p->Next = dev->Pipes;
    dev->Pipes = p;
    AdUnlock(u->Host, t);
    *out = p;
    return RDCUCL_OK;
}

/* ------------------------------------------------------------------ */
/* Submit, parts and the owner (sections 3.5 and 4)                    */
/* ------------------------------------------------------------------ */

/* Gives the slot's next part to the core: from the bounce buffer's start,
   whole packets but the last, at most SegMax bytes; or the trailing
   zero-length packet; an isochronous transfer whole. No lock held. */
static RDCU_STATUS AdPart(RDCUCL_PIPE *p, AD_SLOT *s)
{
    RDCUCL_XFER *x = s->Xfer;
    RDCU_XFER *c = &s->X;
    ULONG left = x->Length - s->Done;
    ULONG seg = left;
    ULONG i;
    RDCU_STATUS r;
    RDCU_TOKEN t;

    if (p->Type != AD_EP_ISO) {
        if (left != 0) {
            if (seg > p->SegMax) {
                seg = p->SegMax;
            }
            if (seg < left) {
                seg -= seg % p->MaxPacket;
                if (seg == 0) {
                    return RDCU_E_PARAM;
                }
            }
        } else {
            s->Zlp = 0;
        }
    }
    if (!p->In && seg != 0) {
        AdCopy(s->Bounce, (const UCHAR *)x->Buffer + s->Done, seg);
    }
    AdZero(c, sizeof(*c));
    c->Pipe = p->Core;
    c->Buffer = s->Bounce;
    c->DevAddr = s->BounceDev;
    c->Length = seg;
    c->Direction = p->In ? RDCU_DIR_IN : RDCU_DIR_OUT;
    /* a short part is the adapter's to judge (AdDone) */
    c->Flags = RDCU_XFER_SHORT_OK;
    c->Complete = AdDone;
    c->Context = s;
    if (p->PageCount != 0 && seg != 0) {
        c->Pages = s->Pages;
        c->PageCount = (seg + RDCU_PAGE_SIZE - 1) / RDCU_PAGE_SIZE;
        c->PageOffset = 0;
    }
    if (p->Type == AD_EP_ISO) {
        for (i = 0; i < x->PacketCount; i++) {
            s->Iso[i].Offset = x->Packets[i].Offset;
            s->Iso[i].Length = x->Packets[i].Length;
            s->Iso[i].Actual = 0;
            s->Iso[i].Status = RDCU_OK;
        }
        c->Packets = s->Iso;
        c->PacketCount = x->PacketCount;
        c->StartPolicy = (x->Flags & RDCUCL_XF_ISO_ASAP) ? RDCU_ISO_ASAP : RDCU_ISO_AT_FRAME;
        c->StartFrame = x->StartFrame;
    }
    t = AdLock(p->Host);
    s->Seg = seg;
    s->InCore = 1;
    AdUnlock(p->Host, t);
    r = RdcuXferSubmit(p->Core, c);
    if (r != RDCU_OK) {
        t = AdLock(p->Host);
        s->InCore = 0;
        AdUnlock(p->Host, t);
    }
    return r;
}

/* Ends a slot's class transfer with status: the slot back in the pool
   before its completion runs (a transfer stops counting when its Complete
   starts), the count lowered after it returns. No lock held. */
/* An isochronous transfer that did not run: every packet failed with it,
   Actual 0 (rdcuclle.h, draft 0.3; question 950). Nothing for one that
   ran, or for another type. No lock held. */
static void AdIsoFailed(RDCUCL_PIPE *p, RDCUCL_XFER *x, RDCUCL_STATUS status)
{
    ULONG i;

    if (p->Type != AD_EP_ISO || status == RDCUCL_OK || x->Packets == NULL) {
        return;
    }
    for (i = 0; i < x->PacketCount; i++) {
        x->Packets[i].Status = status;
        x->Packets[i].Actual = 0;
    }
}

static void AdFinish(RDCUCL_PIPE *p, AD_SLOT *s, RDCUCL_STATUS status, ULONG actual)
{
    RDCUCL_XFER *x = s->Xfer;
    RDCU_TOKEN t;

    AdIsoFailed(p, x, status);
    x->Status = status;
    x->Actual = status == RDCUCL_OK || p->Type != AD_EP_ISO ? actual : 0;
    t = AdLock(p->Host);
    if (p->Owner == s) {
        p->Owner = NULL;
    }
    s->Word = AD_FREE;
    s->Xfer = NULL;
    s->Cxl = 0;
    s->Next = p->Free;
    p->Free = s;
    AdUnlock(p->Host, t);
    x->Complete(x);
    t = AdLock(p->Host);
    p->Outstanding--;
    AdUnlock(p->Host, t);
}

/* The oldest queued transfer made the owner and given to the core; one
   the pipe no longer runs, or marked by a cancel, ended as cancelled, and
   one the core refuses ended with its status, the next taken after each.
   No lock held. */
static void AdPromote(RDCUCL_PIPE *p)
{
    AD_SLOT *n;
    RDCU_STATUS r;
    RDCUCL_STATUS st;
    BOOLEAN ask;
    RDCU_TOKEN t;

    for (;;) {
        t = AdLock(p->Host);
        if (p->Owner != NULL || p->QHead == NULL) {
            AdUnlock(p->Host, t);
            return;
        }
        n = p->QHead;
        p->QHead = n->Next;
        if (p->QHead == NULL) {
            p->QTail = NULL;
        }
        n->Next = NULL;
        n->Word = AD_OWNER;
        p->Owner = n;
        if (p->State != AD_OPEN || p->Held || n->Cxl) {
            AdUnlock(p->Host, t);
            AdFinish(p, n, RDCUCL_E_CANCELLED, 0);
            continue;
        }
        AdUnlock(p->Host, t);
        r = AdPart(p, n);
        t = AdLock(p->Host);
        ask = (BOOLEAN)(r == RDCU_OK && n->Cxl && n->InCore);
        st = (p->State != AD_OPEN || n->Cxl) ? RDCUCL_E_CANCELLED : RdcuClAcMapStatus(r);
        AdUnlock(p->Host, t);
        if (r == RDCU_OK) {
            if (ask) {
                (void)RdcuXferCancelRequest(p->Core);
            }
            return;
        }
        AdFinish(p, n, st, 0);
    }
}

/* The core's callback of a part: deferred context, or a work context of
   the core's (a drain, the stop). */
static void AdDone(RDCU_XFER *c)
{
    AD_SLOT *s = (AD_SLOT *)c->Context;
    RDCUCL_PIPE *p = s->Pipe;
    RDCUCL_XFER *x;
    RDCU_STATUS st, r;
    RDCUCL_STATUS status;
    ULONG got, i;
    BOOLEAN more, go;
    RDCU_TOKEN t;

    t = AdLock(p->Host);
    s->InCore = 0;
    if (s->Word != AD_OWNER) {
        /* claimed kept, or orphaned: its class transfer has ended */
        AdUnlock(p->Host, t);
        return;
    }
    x = s->Xfer;
    AdUnlock(p->Host, t);
    st = c->Status;
    got = (ULONG)c->Actual;
    if (got > s->Seg) {
        got = s->Seg;
    }
    if (p->Type == AD_EP_ISO) {
        /* each packet's result is in the owner's packet list, the slot's
           (rdcuhost.h, the callback's argument); a transfer that did not
           run has every packet failed by AdFinish */
        status = RdcuClAcMapStatus(st);
        got = 0;
        for (i = 0; status == RDCUCL_OK && i < x->PacketCount; i++) {
            ULONG n = s->Iso[i].Actual;
            if (n > x->Packets[i].Length) {
                n = x->Packets[i].Length;
            }
            x->Packets[i].Actual = n;
            /* a packet late at the submit, not sent: a lost interval, as a
               late packet is over URBs (question 949) */
            x->Packets[i].Status = s->Iso[i].Status == RDCU_E_FRAME ? RDCUCL_E_IO :
                                   RdcuClAcMapStatus(s->Iso[i].Status);
            if (p->In && n != 0) {
                AdCopy((UCHAR *)x->Buffer + x->Packets[i].Offset, s->Bounce + x->Packets[i].Offset, n);
            }
            got += n;
        }
        if (p->Axis) {
            /* packet 0's frame as the core placed it, on the frame axis
               RdcuClBusFrame reads (rdc-usb-core record 0063, question
               1313); a core without the axis writes its own count's
               frame, which is left out (question 951) */
            x->StartFrame = c->StartFrame;
        }
        AdFinish(p, s, status, got);
        return;
    }
    if (p->In && got != 0) {
        AdCopy((UCHAR *)x->Buffer + s->Done, s->Bounce, got);
    }
    s->Done += got;
    status = RdcuClAcMapStatus(st);
    more = (BOOLEAN)(st == RDCU_OK && s->Seg != 0 && got == s->Seg &&
                     (s->Done < x->Length || s->Zlp));
    if (more) {
        t = AdLock(p->Host);
        go = (BOOLEAN)(p->State == AD_OPEN && !p->Held && !s->Cxl);
        AdUnlock(p->Host, t);
        status = RDCUCL_E_CANCELLED;
        if (go) {
            r = AdPart(p, s);
            if (r == RDCU_OK) {
                return;
            }
            t = AdLock(p->Host);
            go = (BOOLEAN)(p->State == AD_OPEN && !s->Cxl);
            AdUnlock(p->Host, t);
            status = go ? RdcuClAcMapStatus(r) : RDCUCL_E_CANCELLED;
        }
    } else if (st == RDCU_OK && p->In && got < s->Seg && (x->Flags & RDCUCL_XF_SHORT_OK) == 0) {
        status = RDCUCL_E_SHORT;
    }
    AdFinish(p, s, status, s->Done);
    AdPromote(p);
}

/* An isochronous transfer the core refused for its start frame, still the
   adapter's: put at the end of AdRefused, in the order refused. Its slot
   stays taken and the pipe's count up until it is completed. No lock
   held. */
static void AdRefuse(AD_SLOT *s)
{
    RDCUCL_PIPE *p = s->Pipe;
    AD_SLOT **pp;
    RDCU_TOKEN t;

    t = AdLock(p->Host);
    s->Word = AD_REFUSED;
    s->InCore = 0;
    AdUnlock(p->Host, t);
    AdTake();
    s->RNext = NULL;
    s->RSeq = ++AdRefusedSeq;
    for (pp = &AdRefused; *pp != NULL; pp = &(*pp)->RNext) {
    }
    *pp = s;
    AdGive();
}

/* The refused transfers of one pipe (p NULL: of every pipe) taken off
   AdRefused and completed, in the order refused: RDCUCL_E_BAD_FRAME, every
   packet failed with it, StartFrame as the class gave it (rdcuclle.h: a
   layer below that did not place it leaves it). No lock held. */
static void AdEndRefused(RDCUCL_PIPE *p)
{
    AD_SLOT **pp;
    AD_SLOT *s;

    for (;;) {
        AdTake();
        for (pp = &AdRefused; *pp != NULL && p != NULL && (*pp)->Pipe != p; pp = &(*pp)->RNext) {
        }
        s = *pp;
        if (s != NULL) {
            *pp = s->RNext;
            s->RNext = NULL;
        }
        AdGive();
        if (s == NULL) {
            return;
        }
        AdFinish(s->Pipe, s, RDCUCL_E_BAD_FRAME, 0);
    }
}

/* The refused transfers on the list when it is called, completed in the
   order refused, each taken off the list only as it is completed, so that
   a drain still finds the others; one refused again by a completion's own
   submit (a later number) waits for the next call, so that the call
   always ends. */
void RdcuClAcDeferred(void)
{
    AD_SLOT *s;
    ULONG upto;

    AdTake();
    upto = AdRefusedSeq;
    AdGive();
    for (;;) {
        AdTake();
        s = AdRefused;
        if (s != NULL && (LONG)(s->RSeq - upto) <= 0) {
            AdRefused = s->RNext;
            s->RNext = NULL;
        } else {
            s = NULL;
        }
        AdGive();
        if (s == NULL) {
            return;
        }
        AdFinish(s->Pipe, s, RDCUCL_E_BAD_FRAME, 0);
    }
}

RDCUCL_STATUS RdcuClXferSubmit(RDCUCL_XFER *x)
{
    RDCUCL_PIPE *p;
    AD_SLOT *s;
    ULONG i;
    RDCU_STATUS r;
    RDCUCL_STATUS st;
    BOOLEAN own, ask;
    RDCU_TOKEN t;

    if (x == NULL || !AdPipeValid(x->Pipe) || x->Complete == NULL) {
        return RDCUCL_E_PARAM;
    }
    p = x->Pipe;
    if (x->Length > p->MaxLength || (x->Length != 0 && x->Buffer == NULL) || x->StreamId != 0) {
        return RDCUCL_E_PARAM;
    }
    if (p->Type == AD_EP_ISO) {
        if (x->Packets == NULL || x->PacketCount == 0 || x->PacketCount > p->MaxPackets) {
            return RDCUCL_E_PARAM;
        }
        for (i = 0; i < x->PacketCount; i++) {
            if (x->Packets[i].Offset > x->Length || x->Packets[i].Length > x->Length - x->Packets[i].Offset) {
                return RDCUCL_E_PARAM;
            }
        }
    }
    t = AdLock(p->Host);
    if (p->State != AD_OPEN || p->Held ||
        (p->Dev->U->Phase != AD_PH_NONE && p->Dev->U->Phase != AD_PH_END)) {
        /* the drain rule: a pipe being drained, gated by a reset (from its
           admission until End, a pipe a restore opened among them), closed
           by the core, or with a transfer kept takes nothing */
        AdUnlock(p->Host, t);
        return RDCUCL_E_REFUSED;
    }
    s = p->Free;
    if (s == NULL) {
        AdUnlock(p->Host, t);
        return RDCUCL_E_BUSY;
    }
    p->Free = s->Next;
    s->Next = NULL;
    s->Xfer = x;
    s->Done = 0;
    s->Cxl = 0;
    s->Zlp = (UCHAR)((x->Flags & RDCUCL_XF_ZERO_PACKET) && !p->In && p->Type != AD_EP_ISO &&
                     x->Length != 0 && x->Length % p->MaxPacket == 0);
    s->Gen = ++p->Gen;
    x->Lower[0] = s;
    x->Lower[1] = (PVOID)(RDCU_UPTR)s->Gen;
    p->Outstanding++;
    own = (BOOLEAN)(p->Type == AD_EP_ISO || p->Owner == NULL);
    if (own) {
        s->Word = AD_OWNER;
        if (p->Type != AD_EP_ISO) {
            p->Owner = s;
        }
    } else {
        s->Word = AD_QUEUED;
        if (p->QTail != NULL) {
            p->QTail->Next = s;
        } else {
            p->QHead = s;
        }
        p->QTail = s;
    }
    AdUnlock(p->Host, t);
    if (!own) {
        return RDCUCL_OK;
    }
    r = AdPart(p, s);
    if (r == RDCU_E_FRAME && p->Type == AD_EP_ISO) {
        /* refused by the core for its start frame: accepted here, and
           completed RDCUCL_E_BAD_FRAME outside this call, as the layers
           below over URBs give it (question 948) */
        AdRefuse(s);
        return RDCUCL_OK;
    }
    if (r != RDCU_OK) {
        /* refused: the transfer the core's at once, no completion */
        st = RdcuClAcMapStatus(r);
        t = AdLock(p->Host);
        if (p->Owner == s) {
            p->Owner = NULL;
        }
        s->Word = AD_FREE;
        s->Xfer = NULL;
        s->Next = p->Free;
        p->Free = s;
        p->Outstanding--;
        AdUnlock(p->Host, t);
        /* one queued behind it meanwhile, on another processor */
        AdPromote(p);
        return st;
    }
    t = AdLock(p->Host);
    ask = (BOOLEAN)(s->Cxl && s->InCore);
    AdUnlock(p->Host, t);
    if (ask) {
        (void)RdcuXferCancelRequest(p->Core);
    }
    return RDCUCL_OK;
}

/* The request form (record 0012, section 4.4): the target marked, and the
   transfers queued before it and the owner with it, all accepted on the
   route before the call (rdcuclle.h); the core's request form ends the
   owner's part, whose callback finds the mark. Never waits; no completion
   runs here. */
void RdcuClXferCancel(RDCUCL_XFER *x)
{
    RDCUCL_PIPE *p;
    AD_SLOT *s = NULL;
    AD_SLOT *q;
    ULONG i;
    BOOLEAN ask = FALSE;
    RDCU_TOKEN t;

    if (x == NULL || !AdPipeValid(x->Pipe)) {
        return;
    }
    p = x->Pipe;
    for (i = 0; i < p->SlotCount; i++) {
        if ((PVOID)&p->Slots[i] == x->Lower[0]) {
            s = &p->Slots[i];
        }
    }
    if (s == NULL) {
        return;
    }
    t = AdLock(p->Host);
    if (s->Xfer != x || (PVOID)(RDCU_UPTR)s->Gen != x->Lower[1] || s->Cxl ||
        (s->Word != AD_QUEUED && s->Word != AD_OWNER)) {
        AdUnlock(p->Host, t);
        return;
    }
    if (s->Word == AD_QUEUED) {
        for (q = p->QHead; q != NULL; q = q->Next) {
            q->Cxl = 1;
            if (q == s) {
                break;
            }
        }
        if (p->Owner != NULL) {
            p->Owner->Cxl = 1;
            ask = (BOOLEAN)p->Owner->InCore;
        }
    } else {
        s->Cxl = 1;
        ask = (BOOLEAN)s->InCore;
    }
    if (p->State == AD_DEAD) {
        ask = FALSE;
    }
    AdUnlock(p->Host, t);
    if (ask) {
        (void)RdcuXferCancelRequest(p->Core);
    }
}

/* ------------------------------------------------------------------ */
/* The drains (sections 3.6, 3.7 and 4.1)                              */
/* ------------------------------------------------------------------ */

/* After the core's drain of the pipe: a transfer whose callback has not
   run is the core's still, held (kept) or, if the drain did not finish
   (orphan), perhaps still to come back; either way its class
   transfer is ended here once, RDCUCL_E_KEPT with Actual 0 (the drain
   rule) or RDCUCL_E_CANCELLED, and its slot never reused. The queue ended
   as cancelled. Returns how many were claimed kept. No lock held. */
static ULONG AdSettle(RDCUCL_PIPE *p, BOOLEAN orphan)
{
    AD_SLOT *s;
    RDCUCL_XFER *x;
    ULONG i, kept = 0;
    RDCU_TOKEN t;

    /* a transfer refused for its start frame ended before the drain: its
       own status, now, so that no completion follows the drain's return */
    AdEndRefused(p);
    for (i = 0; i < p->SlotCount; i++) {
        s = &p->Slots[i];
        t = AdLock(p->Host);
        if (s->Word != AD_OWNER || !s->InCore) {
            AdUnlock(p->Host, t);
            continue;
        }
        s->Word = (UCHAR)(orphan ? AD_ORPHAN : AD_KEPT);
        if (p->Owner == s) {
            p->Owner = NULL;
        }
        if (!orphan) {
            p->Held = 1;
        }
        x = s->Xfer;
        s->Xfer = NULL;
        AdUnlock(p->Host, t);
        x->Status = orphan ? RDCUCL_E_CANCELLED : RDCUCL_E_KEPT;
        x->Actual = orphan && p->Type != AD_EP_ISO ? s->Done : 0;
        AdIsoFailed(p, x, x->Status);
        x->Complete(x);
        t = AdLock(p->Host);
        p->Outstanding--;
        AdUnlock(p->Host, t);
        if (!orphan) {
            kept++;
        }
    }
    AdPromote(p);
    return kept;
}

/* Whether any slot of the pipe stays the core's for the rest of the run. */
static BOOLEAN AdAnyKept(RDCUCL_PIPE *p)
{
    ULONG i;
    BOOLEAN any = FALSE;
    RDCU_TOKEN t = AdLock(p->Host);

    for (i = 0; i < p->SlotCount; i++) {
        if (p->Slots[i].Word == AD_KEPT || p->Slots[i].Word == AD_ORPHAN) {
            any = TRUE;
        }
    }
    AdUnlock(p->Host, t);
    return any;
}

/* A pipe taken off its function's list, freed, or kept on the adapter's
   list when a slot of it is the core's. No lock held. */
static void AdRetire(RDCUCL_PIPE *p)
{
    RDCUCL_PIPE **pp;
    RDCUCL_DEV *dev = p->Dev;
    RDCU_TOKEN t;

    if (dev != NULL) {
        t = AdLock(p->Host);
        for (pp = &dev->Pipes; *pp != NULL && *pp != p; pp = &(*pp)->Next) {
        }
        if (*pp != NULL) {
            *pp = p->Next;
        }
        AdUnlock(p->Host, t);
    }
    p->Magic = 0;
    p->Dev = NULL;
    p->Next = NULL;
    if (AdAnyKept(p)) {
        AdTake();
        p->Next = AdKeptPipes;
        AdKeptPipes = p;
        AdGive();
        AdLog("rdcuclad: a pipe kept with a transfer the core holds");
        return;
    }
    AdFreePipe(p);
}

/* The close: the core's RdcuPipeClose (none when the core closed the pipe
   already), the claims, the pipe retired. RDCUCL_E_BUSY from the core's
   gate leaves the pipe as it was. */
static RDCUCL_STATUS AdClose(RDCUCL_PIPE *p)
{
    RDCU_STATUS r = RDCU_OK;
    ULONG before, kept;
    BOOLEAN dead;
    RDCU_TOKEN t;

    t = AdLock(p->Host);
    before = p->State;
    dead = (BOOLEAN)(before == AD_DEAD);
    if (!dead) {
        p->State = AD_DRAINING;
    }
    AdUnlock(p->Host, t);
    if (!dead) {
        r = RdcuPipeClose(p->Core);
        if (r == RDCU_E_BUSY || r == RDCU_E_PARAM) {
            t = AdLock(p->Host);
            p->State = before;
            AdUnlock(p->Host, t);
            return RdcuClAcMapStatus(r);
        }
    }
    kept = AdSettle(p, (BOOLEAN)(r == RDCU_E_CANCELLED));
    t = AdLock(p->Host);
    if (p->Held) {
        kept++;
    }
    AdUnlock(p->Host, t);
    AdRetire(p);
    if (r == RDCU_E_CANCELLED) {
        /* the cancel word: the controller stops, and the stop ends what
           the core still has */
        return RDCUCL_E_GONE;
    }
    return (kept != 0 || r == RDCU_E_KEPT) ? RDCUCL_E_KEPT : RDCUCL_OK;
}

RDCUCL_STATUS RdcuClPipeClose(RDCUCL_PIPE *p)
{
    RDCUCL_STATUS s;

    if (!AdPipeValid(p)) {
        return RDCUCL_E_PARAM;
    }
    s = AdGate(p->Dev, AD_G_QUIESCE, NULL);
    if (s != RDCUCL_OK) {
        return s;
    }
    return AdClose(p);
}

/* A drain that keeps the pipe: the work form of the core's cancel, the
   claims, the pipe open again unless a reset's gate holds it. Returns the
   core's answer. */
static RDCU_STATUS AdDrain(RDCUCL_PIPE *p)
{
    RDCU_STATUS r;
    RDCU_TOKEN t;
    ULONG before;
    BOOLEAN orphan;

    t = AdLock(p->Host);
    before = p->State;
    if (before == AD_OPEN) {
        p->State = AD_DRAINING;
    }
    AdUnlock(p->Host, t);
    r = RdcuXferCancel(p->Core);
    if (r == RDCU_E_BUSY) {
        t = AdLock(p->Host);
        p->State = before;
        AdUnlock(p->Host, t);
        return r;
    }
    /* Either result can leave a marked transfer in the core. */
    orphan = (BOOLEAN)(r == RDCU_E_CANCELLED || r == RDCU_E_IO);
    (void)AdSettle(p, orphan);
    t = AdLock(p->Host);
    if (orphan) {
        p->Held = 1;
    }
    if (p->State == AD_DRAINING && before == AD_OPEN) {
        p->State = AD_OPEN;
    }
    AdUnlock(p->Host, t);
    return r;
}

RDCUCL_STATUS RdcuClPipeCancel(RDCUCL_PIPE *p)
{
    RDCUCL_STATUS s;
    RDCU_STATUS r;

    if (!AdPipeValid(p)) {
        return RDCUCL_E_PARAM;
    }
    s = AdGate(p->Dev, AD_G_QUIESCE, NULL);
    if (s != RDCUCL_OK) {
        return s;
    }
    if (p->State == AD_DEAD) {
        return RDCUCL_E_PARAM;
    }
    r = AdDrain(p);
    if (r == RDCU_E_IO) {
        return RDCUCL_E_FAILED;
    }
    if (r == RDCU_E_CANCELLED) {
        return RDCUCL_E_GONE;
    }
    if (r == RDCU_E_BUSY) {
        return RDCUCL_E_BUSY;
    }
    return p->Held ? RDCUCL_E_KEPT : RDCUCL_OK;
}

RDCUCL_STATUS RdcuClPipeReset(RDCUCL_PIPE *p)
{
    RDCUCL_STATUS s;
    RDCU_STATUS r;
    RDCU_TOKEN t;

    if (!AdPipeValid(p)) {
        return RDCUCL_E_PARAM;
    }
    s = AdGate(p->Dev, AD_G_OTHER, NULL);
    if (s != RDCUCL_OK) {
        return s;
    }
    if (p->State == AD_DEAD) {
        return RDCUCL_E_PARAM;
    }
    r = AdDrain(p);
    if (r == RDCU_E_IO) {
        return RDCUCL_E_FAILED;
    }
    if (r == RDCU_E_CANCELLED) {
        return RDCUCL_E_GONE;
    }
    if (r == RDCU_E_BUSY) {
        return RDCUCL_E_BUSY;
    }
    if (p->Held) {
        /* nothing sent (rdcuclle.h) */
        return RDCUCL_E_KEPT;
    }
    /* no transfer is taken while the core resets the endpoint */
    t = AdLock(p->Host);
    p->State = AD_DRAINING;
    AdUnlock(p->Host, t);
    r = RdcuPipeReset(p->Core);
    t = AdLock(p->Host);
    if (p->State == AD_DRAINING) {
        p->State = AD_OPEN;
    }
    AdUnlock(p->Host, t);
    return RdcuClAcMapStatus(r);
}

/* ------------------------------------------------------------------ */
/* The interface select (section 3.3)                                  */
/* ------------------------------------------------------------------ */

/* The pipes of an interface (or every pipe, ifnum 256) of a function
   whose core pipe the core has closed: made dead and claimed. A dead
   pipe stays on its function's list, taking no transfer, until the core
   closes its handle or the function is unbound: a function a cycle or an
   absence detaches is told nothing of it before its Detach, which may
   still close what it had. */
static void AdKill(RDCUCL_DEV *dev, ULONG ifnum, BOOLEAN orphan)
{
    RDCUCL_PIPE *p;
    RDCU_TOKEN t;

    for (;;) {
        t = AdLock(dev->U->Host);
        for (p = dev->Pipes; p != NULL; p = p->Next) {
            if (p->State != AD_DEAD && (ifnum == 256 || p->Interface == ifnum)) {
                break;
            }
        }
        if (p != NULL) {
            p->State = AD_DEAD;
        }
        AdUnlock(dev->U->Host, t);
        if (p == NULL) {
            return;
        }
        (void)AdSettle(p, orphan);
    }
}

/* The function's pipes of an interface (ifnum 256: all) marked draining,
   or, back from it, open again. */
static void AdMark(RDCUCL_DEV *dev, ULONG ifnum, BOOLEAN drain)
{
    RDCUCL_PIPE *p;
    RDCU_TOKEN t = AdLock(dev->U->Host);

    for (p = dev->Pipes; p != NULL; p = p->Next) {
        if (ifnum != 256 && p->Interface != ifnum) {
            continue;
        }
        if (drain && p->State == AD_OPEN) {
            p->State = AD_DRAINING;
        } else if (!drain && p->State == AD_DRAINING) {
            p->State = AD_OPEN;
        }
    }
    AdUnlock(dev->U->Host, t);
}

/* Statuses with which the core refuses an operation before it closes a
   pipe (rdcuhost.h, the device layer; record 0056, step 7's rest). */
static BOOLEAN AdRefusedBefore(RDCU_STATUS r)
{
    return (BOOLEAN)(r == RDCU_E_BUSY || r == RDCU_E_GONE || r == RDCU_E_REFUSED ||
                     r == RDCU_E_PARAM || r == RDCU_E_NOT_SUPPLIED);
}

RDCUCL_STATUS RdcuClIfSelect(RDCUCL_DEV *dev, ULONG interface_number, ULONG alternate)
{
    RDCUCL_STATUS s;
    RDCU_STATUS r;

    if (!AdDevValid(dev)) {
        return RDCUCL_E_PARAM;
    }
    s = AdGate(dev, AD_G_RESTORE, NULL);
    if (s != RDCUCL_OK) {
        return s;
    }
    if (!AdInSet(dev, interface_number) || alternate > 255) {
        return RDCUCL_E_PARAM;
    }
    AdMark(dev, interface_number, TRUE);
    r = RdcuDevSelectAlt(dev->U->Dev, interface_number, alternate);
    if (AdRefusedBefore(r)) {
        AdMark(dev, interface_number, FALSE);
        return RdcuClAcMapStatus(r);
    }
    /* the core drained and closed the interface's pipes (a close the
       cancel word ended among them, left to the stop) */
    AdKill(dev, interface_number, (BOOLEAN)(r == RDCU_E_CANCELLED));
    return RdcuClAcMapStatus(r);
}

/* ------------------------------------------------------------------ */
/* The device reset (section 3.8)                                      */
/* ------------------------------------------------------------------ */

/* Every pipe of the device's functions made invalid, the core having
   closed them in the reset's drain, once per reset. */
static void AdFinishPipes(AD_UDEV *u, BOOLEAN orphan)
{
    RDCUCL_DEV *f;

    AdTake();
    if (u->Finished) {
        AdGive();
        return;
    }
    u->Finished = 1;
    f = u->Funcs;
    AdGive();
    for (; f != NULL; f = f->Next) {
        AdKill(f, 256, orphan);
    }
}

static void AdEachMark(AD_UDEV *u, BOOLEAN drain)
{
    RDCUCL_DEV *f;

    for (f = u->Funcs; f != NULL; f = f->Next) {
        AdMark(f, 256, drain);
    }
}

/* Whether a function of the device is leaving. Under the flag. */
static BOOLEAN AdLeaving(const AD_UDEV *u)
{
    const RDCUCL_DEV *f;

    for (f = u->Funcs; f != NULL; f = f->Next) {
        if (f->Leaving) {
            return TRUE;
        }
    }
    return FALSE;
}

/* The reset's party, fixed at its start: every function of the device but
   one leaving (section 22), whose Detach is due; one marked later still
   takes the reset's every entry. Under the flag. */
static void AdJoin(AD_UDEV *u)
{
    RDCUCL_DEV *f;

    for (f = u->Funcs; f != NULL; f = f->Next) {
        f->Joined = (ULONG)(f->Leaving == 0);
    }
}

RDCUCL_STATUS RdcuClDevReset(RDCUCL_DEV *dev, ULONG kind)
{
    AD_UDEV *u;
    RDCU_STATUS r;
    RDCUCL_STATUS s = RDCUCL_OK;
    BOOLEAN admitted, freed = FALSE;

    if (!AdDevValid(dev) || (kind != RDCUCL_RESET_PORT && kind != RDCUCL_RESET_CYCLE)) {
        return RDCUCL_E_PARAM;
    }
    u = dev->U;
    AdTake();
    if (u->Absent != AD_ABS_NONE) {
        s = RDCUCL_E_GONE;
    } else if (u->Phase != AD_PH_NONE || AdLeaving(u)) {
        /* one runs, a reset entry's own ask included; or a function of the
           device is leaving (section 22) */
        s = RDCUCL_E_BUSY;
    } else {
        u->Phase = AD_PH_BEGIN;
        u->Asker = dev;
        u->Admitted = 0;
        u->Finished = 0;
        AdJoin(u);
    }
    AdGive();
    if (s != RDCUCL_OK) {
        return s;
    }
    /* the gate: every pipe of every function draining before anything of
       the reset runs */
    AdEachMark(u, TRUE);
    r = RdcuDevReset(u->Dev, kind);
    /* admitted: a port reset whose Begin ran; a cycle that drained (its
       absence ran inside the call, or the cancel word ended it) */
    admitted = (BOOLEAN)(kind == RDCUCL_RESET_PORT ? u->Admitted != 0 :
                         (u->Absent != AD_ABS_NONE || r == RDCU_E_CANCELLED || !AdRefusedBefore(r)));
    if (!admitted) {
        AdEachMark(u, FALSE);
    } else {
        AdFinishPipes(u, (BOOLEAN)(r == RDCU_E_CANCELLED));
    }
    AdTake();
    u->Phase = AD_PH_NONE;
    u->Asker = NULL;
    if (u->Funcs == NULL) {
        /* the device's last function unbound inside its absence */
        AD_UDEV **up;
        for (up = &AdDevs; *up != NULL && *up != u; up = &(*up)->Next) {
        }
        if (*up != NULL) {
            *up = u->Next;
        }
        freed = TRUE;
    }
    AdGive();
    if (freed) {
        RdcuSvcMemFree(u);
    }
    return RdcuClAcMapStatus(r);
}

/* A function's entry, with its own operations let through the gate; only
   of a function that takes part in the reset (section 22). */
static void AdEntryBegin(RDCUCL_DEV *f)
{
    if (f->ResetOps != NULL && f->ResetOps->Begin != NULL && f->Joined) {
        f->InEntry = 1;
        f->ResetOps->Begin(f->ResetCtx);
        f->InEntry = 0;
    }
}

void RdcuClAcResetBegin(RDCU_DEV *rdev)
{
    AD_UDEV *u = AdFind(rdev);
    RDCUCL_DEV *f;
    RDCUCL_DEV *asker;
    BOOLEAN own = TRUE;

    if (u == NULL) {
        return;
    }
    AdTake();
    if (u->Phase == AD_PH_NONE) {
        /* a reset the host made itself, not through RdcuClDevReset */
        u->Phase = AD_PH_BEGIN;
        u->Asker = NULL;
        u->Finished = 0;
        own = FALSE;
        AdJoin(u);
    }
    u->Admitted = 1;
    asker = u->Asker;
    AdGive();
    if (!own) {
        AdEachMark(u, TRUE);
    }
    for (f = u->Funcs; f != NULL; f = f->Next) {
        if (f != asker) {
            AdEntryBegin(f);
        }
    }
    if (asker != NULL) {
        AdEntryBegin(asker);
    }
    AdTake();
    u->Phase = AD_PH_CORE;
    AdGive();
}

RDCU_STATUS RdcuClAcResetRestore(RDCU_DEV *rdev)
{
    AD_UDEV *u = AdFind(rdev);
    RDCUCL_DEV *f;
    RDCUCL_STATUS s;

    if (u == NULL) {
        return RDCU_OK;
    }
    AdFinishPipes(u, FALSE);
    AdTake();
    u->Phase = AD_PH_RESTORE;
    AdGive();
    for (f = u->Funcs; f != NULL; f = f->Next) {
        if (f->ResetOps != NULL && f->ResetOps->Restore != NULL && f->Joined) {
            f->InEntry = 1;
            s = f->ResetOps->Restore(f->ResetCtx);
            f->InEntry = 0;
            if (s != RDCUCL_OK) {
                return (RDCU_STATUS)s;
            }
        }
    }
    return RDCU_OK;
}

void RdcuClAcResetEnd(RDCU_DEV *rdev, RDCU_STATUS status)
{
    AD_UDEV *u = AdFind(rdev);
    RDCUCL_DEV *f;
    RDCUCL_STATUS s = RdcuClAcMapStatus(status);

    if (u == NULL) {
        return;
    }
    AdFinishPipes(u, (BOOLEAN)(status == RDCU_E_CANCELLED));
    AdTake();
    u->Phase = AD_PH_END;
    AdGive();
    for (f = u->Funcs; f != NULL; f = f->Next) {
        if (f->ResetOps != NULL && f->ResetOps->End != NULL && f->Joined) {
            f->InEntry = 1;
            f->ResetOps->End(f->ResetCtx, s);
            f->InEntry = 0;
        }
    }
    AdTake();
    if (u->Asker == NULL) {
        u->Phase = AD_PH_NONE;
    }
    AdGive();
}

/* ------------------------------------------------------------------ */
/* The absence, kept transfers, the unbind                             */
/* ------------------------------------------------------------------ */

void RdcuClAcAbsentBegin(RDCU_DEV *rdev)
{
    AD_UDEV *u = AdFind(rdev);
    BOOLEAN finish;

    if (u == NULL) {
        return;
    }
    AdTake();
    u->Absent = AD_ABS_BEGUN;
    /* a cycle's absence, or a port reset's whose device did not come back:
       the core has closed the device's pipes already */
    finish = (BOOLEAN)(u->Phase != AD_PH_NONE && !u->Finished);
    AdGive();
    if (finish) {
        AdFinishPipes(u, FALSE);
    }
}

void RdcuClAcAbsentEnd(RDCU_DEV *rdev)
{
    AD_UDEV *u = AdFind(rdev);
    RDCUCL_DEV *f;
    RDCUCL_PIPE *p;
    RDCU_TOKEN t;

    if (u == NULL) {
        return;
    }
    /* the pipes left open are the core's to close now; their callbacks
       still reach the slots, which stay until the unbind */
    for (f = u->Funcs; f != NULL; f = f->Next) {
        t = AdLock(u->Host);
        for (p = f->Pipes; p != NULL; p = p->Next) {
            p->State = AD_DEAD;
        }
        AdUnlock(u->Host, t);
    }
    AdTake();
    u->Absent = AD_ABS_ENDED;
    u->Dev = NULL;
    AdGive();
}

RDCU_BOOL RdcuClAcXferKept(RDCU_XFER *c)
{
    AD_SLOT *s;
    RDCUCL_PIPE *p;
    RDCUCL_XFER *x;
    RDCU_TOKEN t;

    if (c == NULL) {
        return RDCU_FALSE;
    }
    if (c->Complete == AdCtlDone) {
        AD_CTL *k = (AD_CTL *)c->Context;
        RdcuSvcEventSet(k->Host, &k->Ev);
        k->Kept = 1;
        return RDCU_TRUE;
    }
    if (c->Complete != AdDone) {
        return RDCU_FALSE;
    }
    s = (AD_SLOT *)c->Context;
    p = s->Pipe;
    t = AdLock(p->Host);
    if (s->Word != AD_OWNER || !s->InCore) {
        /* a drain claimed it first */
        AdUnlock(p->Host, t);
        return RDCU_TRUE;
    }
    s->Word = AD_KEPT;
    s->InCore = 0;
    if (p->Owner == s) {
        p->Owner = NULL;
    }
    p->Held = 1;
    x = s->Xfer;
    s->Xfer = NULL;
    AdUnlock(p->Host, t);
    x->Status = RDCUCL_E_KEPT;
    x->Actual = 0;
    AdIsoFailed(p, x, RDCUCL_E_KEPT);
    x->Complete(x);
    t = AdLock(p->Host);
    p->Outstanding--;
    AdUnlock(p->Host, t);
    /* the pipe runs nothing more: what waited on it ended as cancelled
       (roadmap question 195) */
    AdPromote(p);
    return RDCU_TRUE;
}

void RdcuClAcUnbind(RDCUCL_DEV *dev)
{
    AD_UDEV *u;
    RDCUCL_DEV **pp;
    RDCUCL_PIPE *p;
    BOOLEAN refuse, last = FALSE;
    RDCU_TOKEN t;

    if (!AdDevValid(dev)) {
        return;
    }
    u = dev->U;
    AdTake();
    refuse = (BOOLEAN)(u->Phase != AD_PH_NONE && u->Absent == AD_ABS_NONE);
    AdGive();
    if (refuse) {
        AdLog("rdcuclad: an unbind inside a reset of its device refused");
        return;
    }
    for (;;) {
        t = AdLock(u->Host);
        p = dev->Pipes;
        AdUnlock(u->Host, t);
        if (p == NULL) {
            break;
        }
        (void)AdClose(p);
    }
    AdTake();
    for (pp = &u->Funcs; *pp != NULL && *pp != dev; pp = &(*pp)->Next) {
    }
    if (*pp != NULL) {
        *pp = dev->Next;
    }
    dev->Magic = 0;
    if (u->Funcs == NULL && u->Phase == AD_PH_NONE) {
        AD_UDEV **up;
        for (up = &AdDevs; *up != NULL && *up != u; up = &(*up)->Next) {
        }
        if (*up != NULL) {
            *up = u->Next;
        }
        last = TRUE;
    }
    AdGive();
    if (last) {
        if (u->Ctl != NULL) {
            RdcuSvcDmaFree(u->Host, u->Ctl->Bounce, u->Ctl->Size);
            RdcuSvcMemFree(u->Ctl);
        }
        RdcuSvcMemFree(u);
    }
    RdcuSvcMemFree(dev);
}

/* ------------------------------------------------------------------ */
/* Streams (section 3.10): none on the contract's shared layer          */
/* ------------------------------------------------------------------ */

static BOOLEAN AdSetValid(RDCUCL_PIPE *const *pipes, ULONG count)
{
    ULONG i;

    if (pipes == NULL || count == 0 || count > RDCUCL_STREAMS_PIPES_MAX) {
        return FALSE;
    }
    for (i = 0; i < count; i++) {
        if (!AdPipeValid(pipes[i])) {
            return FALSE;
        }
    }
    return TRUE;
}

RDCUCL_STATUS RdcuClStreamsQuery(RDCUCL_PIPE *const *pipes, ULONG count,
                                 ULONG *streams, ULONG *flags)
{
    if (!AdSetValid(pipes, count) || streams == NULL || flags == NULL) {
        return RDCUCL_E_PARAM;
    }
    /* the device layer takes no StreamId (rdcuhost.h, RdcuXferSubmit;
       record 0056, question 1159) */
    *streams = 0;
    *flags = 0;
    return RDCUCL_OK;
}

RDCUCL_STATUS RdcuClStreamsOpen(RDCUCL_PIPE *const *pipes, ULONG count,
                                ULONG want, ULONG flags, RDCUCL_STREAMS *answer)
{
    (void)flags;
    if (answer != NULL) {
        AdZero(answer, sizeof(*answer));
    }
    if (!AdSetValid(pipes, count) || answer == NULL || want == 0) {
        return RDCUCL_E_PARAM;
    }
    return RDCUCL_E_NOT_SUPPLIED;
}

RDCUCL_STATUS RdcuClStreamsClose(RDCUCL_PIPE *const *pipes, ULONG count)
{
    (void)AdSetValid;
    /* no pipe of this form has streams open */
    (void)pipes;
    (void)count;
    return RDCUCL_E_PARAM;
}
