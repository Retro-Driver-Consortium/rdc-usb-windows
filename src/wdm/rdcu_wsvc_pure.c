/*
 * rdcu_wsvc_pure.c - the shared host unit rdcuxhci.sys and rdcuehci.sys
 * both build, and rdcuxhci.sys's transfer model's pure parts, written new
 * for design record 0060 (its sections 6 and 8; see rdcu_wsvc_pure.h).
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#include "rdcu_wsvc_pure.h"

/* ------------------------------------------------------------------ */
/* The sleep's arithmetic (section 8)                                  */
/* ------------------------------------------------------------------ */

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
void RdcuWsvcSleepBegin(RDCU_WSVC_SLEEP *S, RDCU_WSVC_U32 ms)
{
    S->Left = ms;
    S->Need = 0;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcSleepNext(RDCU_WSVC_SLEEP *S)
{
    RDCU_WSVC_U32 piece;

    if (S->Left == 0) {
        return 0;
    }
    piece = (S->Left > RDCU_WSVC_SLEEP_PIECE_MS) ? RDCU_WSVC_SLEEP_PIECE_MS
                                                 : S->Left;
    S->Left -= piece;
    S->Need = piece + RDCU_WSVC_SLEEP_CLOCK_STEP_MS + 1UL;
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcSleepOver(const RDCU_WSVC_SLEEP *S, RDCU_WSVC_U32 elapsed)
{
    return (elapsed >= S->Need) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* The start's settings table (section 8)                              */
/* ------------------------------------------------------------------ */

/* The defaults, by RDCU_WSVC_SET_* index, as rdcuhost.h names them. */
static const RDCU_WSVC_U32 SettingDefaults[RDCU_WSVC_SET_COUNT] = {
    5000UL,             /* the xHCI command timeout, 5,000 ms */
    0UL,                /* the OHCI core's OUT packet budget */
    2UL,                /* the log's information level */
    0UL,                /* a hub's multiple TTs not selected */
    1UL,                /* a SuperSpeed hub served by the shared class */
    1UL,                /* the first configuration, always */
    0xFFFFFFFFUL,       /* no AMD SMBus revision answered */
    255UL               /* the last PCI bus the SMBus walk reaches */
};

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_U32 RdcuWsvcSettingsMake(const RDCU_WSVC_U32 *Values,
                                   const RDCU_WSVC_U8 *State,
                                   RDCU_WSVC_SETTING *Out)
{
    RDCU_WSVC_U32 i;

    for (i = 0; i < RDCU_WSVC_SET_COUNT; i++) {
        Out[i].Id = i;
        Out[i].State = (RDCU_WSVC_U32)State[i];
        if (State[i] == RDCU_WSVC_SET_FOUND) {
            Out[i].Value = Values[i];
        } else {
            Out[i].Value = SettingDefaults[i];
        }
    }
    return RDCU_WSVC_SET_COUNT;
}

/* ------------------------------------------------------------------ */
/* The presentation's strings (section 8)                              */
/* ------------------------------------------------------------------ */

/* One UTF-16LE code unit at Desc[At], little-endian.
 * IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
static RDCU_WSVC_U32 StringUnit(const RDCU_WSVC_U8 *Desc, RDCU_WSVC_U32 At)
{
    return (RDCU_WSVC_U32)Desc[At] | ((RDCU_WSVC_U32)Desc[At + 1] << 8);
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_U32 RdcuEhciLangPick(const RDCU_WSVC_U8 *Desc, RDCU_WSVC_U32 Len)
{
    RDCU_WSVC_U32 count;
    RDCU_WSVC_U32 i;
    RDCU_WSVC_U32 first;

    if (Desc == 0 || Len < 2 || Desc[1] != 3 || Desc[0] < 2 ||
        Desc[0] > Len) {
        return 0;
    }
    count = (RDCU_WSVC_U32)(Desc[0] - 2) / 2;
    first = 0;
    for (i = 0; i < count; i++) {
        RDCU_WSVC_U32 id = StringUnit(Desc, 2 + i * 2);

        if (i == 0) {
            first = id;
        }
        if (id == RDCU_WSVC_LANG_ENGLISH_US) {
            return id;
        }
    }
    return first;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_I32 RdcuEhciStringAscii(const RDCU_WSVC_U8 *Desc, RDCU_WSVC_U32 Len,
                                  char *Out, RDCU_WSVC_U32 OutCapacity)
{
    RDCU_WSVC_U32 count;
    RDCU_WSVC_U32 i;
    RDCU_WSVC_U32 used;

    if (Desc == 0 || Len < 2 || Desc[1] != 3 || Desc[0] < 2 ||
        Desc[0] > Len) {
        return -1;
    }
    count = (RDCU_WSVC_U32)(Desc[0] - 2) / 2;
    used = 0;
    for (i = 0; i < count; i++) {
        RDCU_WSVC_U32 unit = StringUnit(Desc, 2 + i * 2);
        RDCU_WSVC_U8 c = (RDCU_WSVC_U8)(unit & 0xFFUL);

        if (c == 0) {
            break;
        }
        if (Out != 0 && used < OutCapacity) {
            Out[used] = (char)c;
        }
        used++;
    }
    if (Out != 0 && OutCapacity != 0) {
        RDCU_WSVC_U32 at = (used < OutCapacity) ? used : OutCapacity - 1;

        Out[at] = 0;
    }
    return (RDCU_WSVC_I32)used;
}

/* ------------------------------------------------------------------ */
/* The contract status to USBD status mapping (section 8)              */
/* ------------------------------------------------------------------ */

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_I32 RdcuWsvcStatusUsbd(RDCU_WSVC_I32 status)
{
    switch (status) {
    case RDCU_WSVC_OK:
        return RDCU_WSVC_USBD_SUCCESS;
    case RDCU_WSVC_E_STALL:
        return RDCU_WSVC_USBD_STALL_PID;
    case RDCU_WSVC_E_BABBLE:
        return RDCU_WSVC_USBD_BABBLE_DETECTED;
    case RDCU_WSVC_E_TIMEOUT:
        return RDCU_WSVC_USBD_DEV_NOT_RESPONDING;
    case RDCU_WSVC_E_GONE:
        return RDCU_WSVC_USBD_DEVICE_GONE;
    case RDCU_WSVC_E_CANCELLED:
        return RDCU_WSVC_USBD_CANCELED;
    case RDCU_WSVC_E_NOMEM:
        return RDCU_WSVC_USBD_INSUFFICIENT_RESOURCES;
    case RDCU_WSVC_E_PARAM:
        return RDCU_WSVC_USBD_INVALID_PARAMETER;
    default:
        return RDCU_WSVC_USBD_XACT_ERROR;
    }
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_I32 RdcuWsvcUsbdStatus(RDCU_WSVC_I32 usbd)
{
    switch (usbd) {
    case RDCU_WSVC_USBD_SUCCESS:
        return RDCU_WSVC_OK;
    case RDCU_WSVC_USBD_CANCELED:
        return RDCU_WSVC_E_CANCELLED;
    case RDCU_WSVC_USBD_DEVICE_GONE:
        return RDCU_WSVC_E_GONE;
    default:
        return RDCU_WSVC_E_IO;
    }
}

/* ------------------------------------------------------------------ */
/* The transfer model's pure parts (section 6)                         */
/* ------------------------------------------------------------------ */

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
void RdcuWsvcXferFill(const RDCU_WSVC_URB *Urb, RDCU_WSVC_XFER *Xfer)
{
    RDCU_WSVC_U32 i;

    for (i = 0; i < 8; i++) {
        Xfer->Setup[i] = Urb->Setup[i];
    }
    Xfer->Length = Urb->Length;
    Xfer->Direction = Urb->Direction;
    Xfer->Flags = Urb->Flags;
    Xfer->StreamId = Urb->StreamId;
    if (Urb->PacketCount != 0) {
        Xfer->PacketCount = Urb->PacketCount;
        Xfer->StartPolicy = Urb->StartPolicy;
        Xfer->StartFrame = Urb->StartFrame;
    } else {
        Xfer->PacketCount = 0;
        Xfer->StartPolicy = RDCU_WSVC_ISO_ASAP;
        Xfer->StartFrame = 0;
    }
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
void RdcuWsvcXferBack(const RDCU_WSVC_XFER *Xfer, RDCU_WSVC_URB *Urb)
{
    Urb->TransferBufferLength = Xfer->Actual;
    Urb->Status = RdcuWsvcStatusUsbd(Xfer->Status);
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
void RdcuWsvcSplitBegin(RDCU_WSVC_SPLIT *S, RDCU_WSVC_U32 length,
                        RDCU_WSVC_U32 pageOffset)
{
    S->Left = length;
    S->Done = 0;
    S->PageOffset = pageOffset & (RDCU_WSVC_PAGE_SIZE - 1UL);
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcSplitNext(RDCU_WSVC_SPLIT *S, RDCU_WSVC_U32 limit,
                      RDCU_WSVC_U32 maxPacket, RDCU_WSVC_U32 *Piece,
                      int *Last)
{
    RDCU_WSVC_U32 room;
    RDCU_WSVC_U32 piece;
    int last;

    if (S->Left == 0) {
        return 0;
    }
    /* The page list's limit counts the piece's first byte's PageOffset:
       its pages cover the offset and the bytes after it. */
    room = (limit > S->PageOffset) ? limit - S->PageOffset : 0;
    piece = (S->Left > room) ? room : S->Left;
    last = (piece == S->Left) ? 1 : 0;
    if (!last) {
        /* Every piece but the last ends on a whole packet. Without a packet
           size, or with a room too small to hold one while bytes are left
           over, no piece would reduce the bytes left: the caller is told
           with -1 rather than handed an empty or unaligned piece to loop
           on. */
        if (maxPacket == 0) {
            return RDCU_WSVC_SPLIT_REFUSED;
        }
        if (piece < maxPacket) {
            return RDCU_WSVC_SPLIT_REFUSED;
        }
        piece -= piece % maxPacket;
    }
    *Piece = piece;
    *Last = last;
    S->Left -= piece;
    S->PageOffset = (S->PageOffset + piece) & (RDCU_WSVC_PAGE_SIZE - 1UL);
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcSplitAfter(RDCU_WSVC_SPLIT *S, int last,
                       RDCU_WSVC_U32 direction, RDCU_WSVC_U32 piece,
                       RDCU_WSVC_U32 actual, RDCU_WSVC_I32 status,
                       int cancelled, RDCU_WSVC_I32 *EndStatus)
{
    if (actual > piece) {
        actual = piece;
    }
    S->Done += actual;
    if (status != RDCU_WSVC_OK) {
        /* A piece in error ends the URB with its own status, over a cancel
           latched meanwhile. */
        *EndStatus = status;
        return RDCU_WSVC_SPLIT_END;
    }
    if (cancelled && (!last || actual < piece)) {
        /* The latch found with bytes left, a last piece that ended short
           included: no further piece is submitted and the URB is
           cancelled. */
        *EndStatus = RDCU_WSVC_E_CANCELLED;
        return RDCU_WSVC_SPLIT_END;
    }
    if (direction == RDCU_WSVC_DIR_IN && actual < piece) {
        /* A short IN ends it with its own status: one URB's data is not
           followed by another piece's. */
        *EndStatus = status;
        return RDCU_WSVC_SPLIT_END;
    }
    if (last) {
        /* Its last piece, moving all it asked for, ends it with its own
           status: no bytes are left and no piece would follow. */
        *EndStatus = status;
        return RDCU_WSVC_SPLIT_END;
    }
    return RDCU_WSVC_SPLIT_MORE;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcSplitZero(int zeroPacket, int last, RDCU_WSVC_U32 direction,
                      RDCU_WSVC_U32 length, RDCU_WSVC_U32 maxPacket)
{
    if (!zeroPacket || !last) {
        return 0;
    }
    if (direction != RDCU_WSVC_DIR_OUT) {
        return 0;
    }
    if (length == 0 || maxPacket == 0 || (length % maxPacket) != 0) {
        return 0;
    }
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
void RdcuWsvcXferLifeInit(RDCU_WSVC_XFER_LIFE *L, RDCU_WSVC_U32 seq)
{
    L->Refs = 1;
    L->Seq = seq;
    L->Ended = 0;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the reference count (rdcuxhci.sys holds the controller's
 * XferLock). */
int RdcuWsvcXferLifeCancel(RDCU_WSVC_XFER_LIFE *L, RDCU_WSVC_U32 seq)
{
    if (L->Ended || seq != L->Seq) {
        return 0;
    }
    L->Refs++;
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the reference count (rdcuxhci.sys holds the controller's
 * XferLock). */
int RdcuWsvcXferLifeEnd(RDCU_WSVC_XFER_LIFE *L)
{
    L->Ended = 1;
    return RdcuWsvcXferLifeDrop(L);
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the reference count (rdcuxhci.sys holds the controller's
 * XferLock). */
int RdcuWsvcXferLifeDrop(RDCU_WSVC_XFER_LIFE *L)
{
    if (L->Refs == 0) {
        return 0;
    }
    L->Refs--;
    return (L->Refs == 0) ? 1 : 0;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the three records it marks (the header says: the controller
 * lock held). */
int RdcuWsvcCancelOne(RDCU_WSVC_CTL_CANCEL *ctl, RDCU_WSVC_PIPE_CANCEL *pipe,
                      RDCU_WSVC_XFER_MARK *xfer, int onPipe)
{
    if (!onPipe) {
        return 0;
    }
    xfer->CancelRequested = 1;
    pipe->CancelPending = 1;
    ctl->CancelWork = 1;
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcBounceDispose(int hasBounce, int toldKept)
{
    return (hasBounce && toldKept) ? RDCU_WSVC_BOUNCE_KEEP : RDCU_WSVC_BOUNCE_FREE;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_U32 RdcuWsvcIsoStatuses(RDCU_WSVC_I32 *UrbStatus,
                                  RDCU_WSVC_U32 *UrbLength,
                                  const RDCU_WSVC_U32 *Actual,
                                  const RDCU_WSVC_I32 *ExactUsbd,
                                  RDCU_WSVC_U32 PacketCount)
{
    RDCU_WSVC_U32 i;
    RDCU_WSVC_U32 errors = 0;

    for (i = 0; i < PacketCount; i++) {
        UrbStatus[i] = ExactUsbd[i];
        UrbLength[i] = Actual[i];
        if (ExactUsbd[i] != RDCU_WSVC_USBD_SUCCESS) {
            errors++;
        }
    }
    return errors;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the PDO record. */
void RdcuWsvcPdoPresent(RDCU_WSVC_PDO *pdo, RDCU_WSVC_U32 generation)
{
    pdo->Generation = generation;
    pdo->Dormant = 0;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the PDO record. */
void RdcuWsvcPdoDormant(RDCU_WSVC_PDO *pdo)
{
    pdo->Dormant = 1;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the PDO record. */
int RdcuWsvcPdoRevive(RDCU_WSVC_PDO *pdo, RDCU_WSVC_U32 generation)
{
    if (!pdo->Dormant) {
        return 0;
    }
    return (pdo->Generation == generation) ? 1 : 0;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the gate's two words. */
void RdcuWsvcGateInit(RDCU_WSVC_GATE *G)
{
    G->Running = 0;
    G->Owed = 0;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the gate's two words. */
int RdcuWsvcGateEnter(RDCU_WSVC_GATE *G)
{
    if (G->Running) {
        G->Owed = 1;
        return 0;
    }
    G->Running = 1;
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the gate's two words. */
int RdcuWsvcGateLeave(RDCU_WSVC_GATE *G)
{
    if (G->Owed) {
        G->Owed = 0;
        return 1;
    }
    G->Running = 0;
    return 0;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the signalled count it passes (rdcuxhci.sys: under DeferLock,
 * in hcdWaitDecide, rdcu_hcd_svc.c). */
int RdcuWsvcWaitDecide(int ended, int sync, RDCU_WSVC_U32 *signalled,
                       int *wakeClear)
{
    *wakeClear = 0;
    if (ended) {
        return RDCU_WSVC_WAIT_CANCELLED;
    }
    if (*signalled == 0) {
        return RDCU_WSVC_WAIT_NONE;
    }
    if (sync) {
        *signalled = 0;
        *wakeClear = 1;
    }
    return RDCU_WSVC_WAIT_SIGNALLED;
}

/* IRQL: any; no lock required. The caller serializes the budget.
 * The extra looks cover coarse clock ticks, early wakes and retries
 * that do not sleep. */
void RdcuWsvcPollBegin(RDCU_WSVC_POLL *Poll, RDCU_WSVC_U32 Sample,
                       RDCU_WSVC_U32 LimitMs, RDCU_WSVC_U32 StepMs)
{
    RDCU_WSVC_U32 polls;

    polls = StepMs ? LimitMs / StepMs + (LimitMs % StepMs != 0)
                   : (LimitMs != 0);
    Poll->Limit = (polls > (0xFFFFFFFFUL - 64UL) / 4UL) ?
                  0xFFFFFFFFUL : polls * 4UL + 64UL;
    Poll->Left = Poll->Limit;
    Poll->Sample = Sample;
    Poll->Stalls = 0;
}

/* IRQL: any; no lock required. The caller serializes the budget. */
int RdcuWsvcPollSpent(RDCU_WSVC_POLL *Poll, RDCU_WSVC_U32 Sample)
{
    if (Poll->Left == 0) {
        return 1;
    }
    if (Sample != Poll->Sample) {
        Poll->Sample = Sample;
        Poll->Left = Poll->Limit;
    }
    return --Poll->Left == 0;
}

/* IRQL: the stall service's; no lock required. The caller serializes
 * the budget and checks for completion between verification stalls. */
int RdcuWsvcPollDue(RDCU_WSVC_POLL *Poll, RDCU_WSVC_U32 Sample,
                   void (*Stall)(RDCU_WSVC_U32 Us))
{
    if (Sample != Poll->Sample) {
        Poll->Left = Poll->Limit;
        Poll->Stalls = 0;
    }
    if (!RdcuWsvcPollSpent(Poll, Sample)) {
        return 0;
    }
    if (Poll->Stalls == 320UL) {
        return 1;
    }
    Stall(50UL);
    Poll->Stalls++;
    return 0;
}

/* IRQL: the host's (rdcuxhci.sys: PASSIVE_LEVEL, in RdcuSvcEventWait); takes
 * no lock itself, its Decide takes the event's. The elapsed time is the
 * clock's difference, unsigned, so a clock that wraps is measured right. */
int RdcuWsvcWaitRun(const RDCU_WSVC_WAIT_OPS *Ops, void *Ctx,
                    RDCU_WSVC_U32 Ms, RDCU_WSVC_U32 SliceMs)
{
    RDCU_WSVC_POLL poll;
    RDCU_WSVC_U32 start;
    RDCU_WSVC_U32 now;
    RDCU_WSVC_U32 gone;
    RDCU_WSVC_U32 slice;
    int d;

    start = Ops->ClockMs(Ctx);
    RdcuWsvcPollBegin(&poll, start, Ms, SliceMs);
    slice = 0;
    for (;;) {
        d = Ops->Decide(Ctx);
        if (d == RDCU_WSVC_WAIT_CANCELLED || d == RDCU_WSVC_WAIT_SIGNALLED) {
            return d;
        }
        now = Ops->ClockMs(Ctx);
        gone = now - start;
        if (gone >= Ms) {
            return RDCU_WSVC_WAIT_TIMED_OUT;
        }
        if (slice != 0 && RdcuWsvcPollDue(&poll, now, Ops->Stall)) {
            if (Ops->Capped != 0) {
                Ops->Capped(Ctx);
            }
            return RDCU_WSVC_WAIT_TIMED_OUT;
        }
        slice = Ms - gone;
        if (SliceMs != 0 && slice > SliceMs) {
            slice = SliceMs;
        }
        Ops->Slice(Ctx, slice);
    }
}

/* ------------------------------------------------------------------ */
/* Step W4's pure parts (record 0060, sections 6.2 and 6.3)            */
/* ------------------------------------------------------------------ */

#define RDCU_WSVC_PAGE_MASK (RDCU_WSVC_PAGE_SIZE - 1UL)

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
void RdcuWsvcPagesBegin(RDCU_WSVC_PAGE_LIST *L, RDCU_WSVC_U32 *Pages,
                        RDCU_WSVC_U32 Room)
{
    L->Pages = Pages;
    L->Room = Room;
    L->Count = 0;
    L->First = 0;
    L->Fit = 1;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcPagesAdd(RDCU_WSVC_PAGE_LIST *L, RDCU_WSVC_U32 pa,
                     RDCU_WSVC_U32 run, RDCU_WSVC_U32 done,
                     RDCU_WSVC_U32 piece)
{
    RDCU_WSVC_U32 span;
    RDCU_WSVC_U32 p;

    if (run == 0 || done > piece || run > piece - done ||
        pa + run - 1UL < pa) {
        return 0;
    }
    if (!L->Fit) {
        return 1;
    }
    if (done == 0) {
        L->First = pa & RDCU_WSVC_PAGE_MASK;
    } else if ((pa & RDCU_WSVC_PAGE_MASK) != 0) {
        L->Fit = 0;
        return 1;
    }
    if (done + run < piece && ((pa + run) & RDCU_WSVC_PAGE_MASK) != 0) {
        L->Fit = 0;
        return 1;
    }
    span = ((pa & RDCU_WSVC_PAGE_MASK) + run + RDCU_WSVC_PAGE_MASK) /
           RDCU_WSVC_PAGE_SIZE;
    if (span > L->Room - L->Count) {
        L->Fit = 0;
        return 1;
    }
    for (p = 0; p < span; p++) {
        L->Pages[L->Count++] = (pa & ~RDCU_WSVC_PAGE_MASK) +
                               p * RDCU_WSVC_PAGE_SIZE;
    }
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_U32 RdcuWsvcPieceRoom(RDCU_WSVC_U32 mapRegisters, int haveInfo,
                                RDCU_WSVC_U32 sgMax,
                                RDCU_WSVC_U32 maxTransfer)
{
    RDCU_WSVC_U32 pages;

    pages = mapRegisters;
    if (haveInfo) {
        if (sgMax / RDCU_WSVC_PAGE_SIZE < pages) {
            pages = sgMax / RDCU_WSVC_PAGE_SIZE;
        }
        if (maxTransfer / RDCU_WSVC_PAGE_SIZE < pages) {
            pages = maxTransfer / RDCU_WSVC_PAGE_SIZE;
        }
    }
    if (pages > 0xFFFFFFFFUL / RDCU_WSVC_PAGE_SIZE) {
        pages = 0xFFFFFFFFUL / RDCU_WSVC_PAGE_SIZE;
    }
    return pages * RDCU_WSVC_PAGE_SIZE;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_I32 RdcuWsvcUrbUsbd(RDCU_WSVC_I32 core1, RDCU_WSVC_I32 status)
{
    if (core1 == RDCU_WSVC_USBD_SUCCESS && status != RDCU_WSVC_OK) {
        return RdcuWsvcStatusUsbd(status);
    }
    return core1;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the gate's words (rdcuxhci.sys holds the controller's
 * XferLock). */
int RdcuWsvcCallEnter(RDCU_WSVC_CALL_GATE *G)
{
    if (G->Closing) {
        return 0;
    }
    G->Calls++;
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the gate's words (rdcuxhci.sys holds the controller's
 * XferLock). */
void RdcuWsvcCallLeave(RDCU_WSVC_CALL_GATE *G)
{
    if (G->Calls != 0) {
        G->Calls--;
    }
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the gate's words (rdcuxhci.sys holds the controller's
 * XferLock). */
RDCU_WSVC_U32 RdcuWsvcCallClose(RDCU_WSVC_CALL_GATE *G)
{
    G->Closing = 1;
    return G->Calls;
}

/* IRQL: any; takes no lock and calls no kernel service; the caller
 * serialises the gate's words (rdcuxhci.sys holds the controller's
 * XferLock). */
void RdcuWsvcCallOpen(RDCU_WSVC_CALL_GATE *G)
{
    G->Closing = 0;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
int RdcuWsvcIsoSpan(RDCU_WSVC_U32 pieceStart, RDCU_WSVC_U32 piece,
                    RDCU_WSVC_U32 offset, RDCU_WSVC_U32 actual,
                    RDCU_WSVC_U32 *at)
{
    RDCU_WSVC_U32 off;

    if (actual == 0) {
        return 0;
    }
    /* A packet before the piece wraps past it, refused with one past it. */
    off = offset - pieceStart;
    if (off > piece || actual > piece - off) {
        return 0;
    }
    *at = off;
    return 1;
}

/* IRQL: any; takes no lock and calls no kernel service (pure arithmetic on
 * the records passed). */
RDCU_WSVC_U32 RdcuWsvcDbgSinks(int port, int vmm)
{
    if (!port) {
        return RDCU_WSVC_DBG_DEBUGGER;
    }
    if (vmm) {
        return RDCU_WSVC_DBG_PORT;
    }
    return RDCU_WSVC_DBG_PORT | RDCU_WSVC_DBG_DEBUGGER;
}
