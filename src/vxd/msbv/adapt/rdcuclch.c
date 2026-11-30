/*
 * rdcuclch.c - the seam host's twin over rdc-usb-core's host contract
 * (rdcuclch.h): the services of src/include/rdcuclsv.h over the RdcuSvc
 * services of rdcuhost.h, and the binding of a class table to a device
 * the core presented through the adapter's contract form (rdcuclac.h,
 * rdcuclad.c). Record 0008, section 18; the seam form was rdcuclsh.c,
 * removed with the interim seam (rdc-usb-core's record 0056, step 11),
 * whose rules it keeps where the contract has the same service.
 *
 * The lock behind an instance's is its controller's lock, RdcuSvcCtlLock:
 * rdcuclsv.h's list of what a core calls with its lock held is within the
 * controller lock's (rdcuhost.h). Held names the instance whose lock is
 * held; by the rule of the hosts this is for (rdcuclch.h) it is read as
 * NULL only by code that does not hold it. The instances, across
 * controllers, are listed under a flag taken by RdcuSvcAtomicXchg.
 *
 * The contract only for the host's own work: no header of the interim
 * seam.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcuclch.h"

/* A wait looks at the instance this often, in milliseconds. */
#define CH_SLICE        20UL

struct RdcuClHost {
    RDCUCL_HOST            *Next;           /* in the order bound */
    const RDCUCL_CLASS     *Cls;
    RDCU_HOST              *RHost;
    RDCU_DEV               *RDev;           /* NULL once its absence has ended */
    RDCUCL_DEV             *Dev;
    RDCUCL_INST            *Inst;           /* NULL until Attach has returned */
    RDCU_EVENT              Ev;             /* set with each of the instance's events */
    ULONG                   Entered;        /* entries of the class running on it, and a reset asked */
    ULONG                   Ticket;         /* the absence its owed detach answers */
    BOOLEAN                 Detaching;      /* the detach has begun */
    BOOLEAN                 Owed;           /* its detach is the next service's */
    BOOLEAN                 InWork;
    BOOLEAN                 InDeferred;
    BOOLEAN                 Ticked;         /* looked at by the tick running */
    BOOLEAN                 WorkWanted;     /* woken, or just attached */
    BOOLEAN                 WorkTimed;      /* WorkDue holds */
    BOOLEAN                 TimerPending;   /* TimerDue holds */
    ULONG                   WorkDue;
    ULONG                   TimerDue;
};

static RDCUCL_HOST *Hosts;
static RDCUCL_HOST *Held;           /* whose lock is held */
static volatile RDCU_U32 ChBusy;    /* the flag over Hosts */
static ULONG ChTickets;
static RDCUCL_CH_CONFIG ChConfig;

static void ChTake(void)
{
    while (RdcuSvcAtomicXchg(&ChBusy, 1) != 0) {
    }
}

static void ChGive(void)
{
    (void)RdcuSvcAtomicXchg(&ChBusy, 0);
}

/* The flag for the tick, in deferred context: taken if free, else not
   waited for, the tick then skipped (a run may be late by the host's tick;
   rdcuclsv.h, RdcuClTimerAt). */
static BOOLEAN ChTryTake(void)
{
    return (BOOLEAN)(RdcuSvcAtomicXchg(&ChBusy, 1) == 0);
}

/* ------------------------------------------------------------------ */
/* Memory                                                             */
/* ------------------------------------------------------------------ */

PVOID RdcuClMemAlloc(ULONG size)
{
    return RdcuSvcMemAlloc(size);
}

void RdcuClMemFree(PVOID p)
{
    if (p != NULL) {
        RdcuSvcMemFree(p);
    }
}

/* Aligned as asked up to a page, within a power of two of at least a page
   that the size fits in, so that it crosses no line of its own size. */
PVOID RdcuClDmaAlloc(RDCUCL_HOST *host, ULONG size, ULONG align, ULONG *devaddr)
{
    RDCU_DEVADDR d = 0;
    RDCU_SIZE b = RDCU_PAGE_SIZE;
    PVOID p;

    *devaddr = 0;
    if (size == 0 || size > 0x80000000UL || align == 0 || (align & (align - 1)) != 0 ||
        align > RDCU_PAGE_SIZE) {
        return NULL;
    }
    while (b < size) {
        b <<= 1;
    }
    p = RdcuSvcDmaAlloc(host->RHost, size, align, b, &d);
    if (p != NULL) {
        *devaddr = d;
    }
    return p;
}

void RdcuClDmaFree(RDCUCL_HOST *host, PVOID p, ULONG size)
{
    if (p != NULL) {
        RdcuSvcDmaFree(host->RHost, p, size);
    }
}

/* ------------------------------------------------------------------ */
/* The lock, the clock                                                */
/* ------------------------------------------------------------------ */

RDCUCL_TOKEN RdcuClLock(RDCUCL_HOST *host)
{
    RDCU_TOKEN t = RdcuSvcCtlLock(host->RHost);

    Held = host;
    return (RDCUCL_TOKEN)t;
}

void RdcuClUnlock(RDCUCL_HOST *host, RDCUCL_TOKEN token)
{
    Held = NULL;
    RdcuSvcCtlUnlock(host->RHost, (RDCU_TOKEN)token);
}

ULONG RdcuClClockMs(void)
{
    return RdcuSvcClockMs();
}

void RdcuClStall(ULONG us)
{
    RdcuSvcStall(us);
}

/* The lock taken for a few instructions by a service that may be called
   with it held. */
static BOOLEAN ChLock(RDCUCL_HOST *host, RDCU_TOKEN *t)
{
    if (Held != NULL) {
        return FALSE;
    }
    *t = RdcuSvcCtlLock(host->RHost);
    return TRUE;
}

static void ChUnlock(RDCUCL_HOST *host, BOOLEAN taken, RDCU_TOKEN t)
{
    if (taken) {
        RdcuSvcCtlUnlock(host->RHost, t);
    }
}

/* ------------------------------------------------------------------ */
/* The detach's beginning (rdcuclen.h), and the waits                  */
/* ------------------------------------------------------------------ */

static void ChBegin(RDCUCL_HOST *host)
{
    RDCU_TOKEN t = RdcuSvcCtlLock(host->RHost);

    host->Detaching = TRUE;
    host->TimerPending = FALSE;
    RdcuSvcCtlUnlock(host->RHost, t);
}

/* An Attach that fails after it succeeded in the core: its Detach not
   entered beside a reset of the device (record 0008, section 22), which
   on the one work sequence has returned by then and on another thread is
   waited out. Work context, lock not held. */
static void ChAwaitNoReset(RDCUCL_HOST *host)
{
    ChBegin(host);
    while (RdcuClAcDetachBegin(host->Dev) == RDCUCL_E_BUSY) {
        (void)RdcuSvcSleep(host->RHost, 1);
    }
}

/* TRUE once the detach has begun, or the controller's cancel word is set:
   the controller stops, and its absences detach the instance. Work
   context, lock not held. */
static BOOLEAN ChCancelled(RDCUCL_HOST *host)
{
    return (BOOLEAN)(host->Detaching || RdcuSvcWaitCancelled(host->RHost) != RDCU_CANCEL_NONE);
}

static ULONG ChSlice(ULONG start, ULONG ms)
{
    ULONG left = ms - (RdcuSvcClockMs() - start);

    return left > CH_SLICE ? CH_SLICE : left;
}

/* The contract's waits run the controller's deferred entry on a host with
   no thread (rdcuhost.h, RdcuSvcSleep), so the core's completions reach
   the instance inside them; never the core's work entry. */
ULONG RdcuClSleep(RDCUCL_HOST *host, ULONG ms)
{
    ULONG start = RdcuSvcClockMs();

    for (;;) {
        if (ChCancelled(host)) {
            return RDCUCL_WAIT_CANCELLED;
        }
        if (RdcuSvcClockMs() - start >= ms) {
            return RDCUCL_WAIT_ELAPSED;
        }
        (void)RdcuSvcSleep(host->RHost, ChSlice(start, ms));
    }
}

/* The contract's event has one kind for its life and a host's storage, so
   an event of a core is a word here and the instance has the one event
   its waits wait on: an instance has one wait at a time. */
typedef struct ChEvent {
    ULONG           Kind;
    volatile ULONG  Set;
} CH_EVENT;

typedef char ChEventFits[sizeof(CH_EVENT) <= sizeof(RDCUCL_EVENT) ? 1 : -1];

void RdcuClEventInit(RDCUCL_HOST *host, RDCUCL_EVENT *ev, ULONG kind)
{
    CH_EVENT *e = (CH_EVENT *)(PVOID)ev;

    (void)host;
    e->Kind = kind;
    e->Set = 0;
}

void RdcuClEventSet(RDCUCL_HOST *host, RDCUCL_EVENT *ev)
{
    ((CH_EVENT *)(PVOID)ev)->Set = 1;
    RdcuSvcEventSet(host->RHost, &host->Ev);
}

void RdcuClEventReset(RDCUCL_HOST *host, RDCUCL_EVENT *ev)
{
    (void)host;
    ((CH_EVENT *)(PVOID)ev)->Set = 0;
}

ULONG RdcuClEventWait(RDCUCL_HOST *host, RDCUCL_EVENT *ev, ULONG ms)
{
    CH_EVENT *e = (CH_EVENT *)(PVOID)ev;
    ULONG start = RdcuSvcClockMs();
    ULONG set;
    RDCU_TOKEN t;

    for (;;) {
        /* the instance's event reset before the word is read, so a set
           after the reading ends the wait below */
        RdcuSvcEventReset(host->RHost, &host->Ev);
        if (ChCancelled(host)) {
            return RDCUCL_WAIT_CANCELLED;
        }
        t = RdcuSvcCtlLock(host->RHost);
        set = e->Set;
        if (set != 0 && e->Kind == RDCUCL_EVENT_SYNCHRONIZATION) {
            e->Set = 0;
        }
        RdcuSvcCtlUnlock(host->RHost, t);
        if (set != 0) {
            return RDCUCL_WAIT_SIGNALLED;
        }
        if (RdcuSvcClockMs() - start >= ms) {
            return RDCUCL_WAIT_TIMED_OUT;
        }
        (void)RdcuSvcEventWait(host->RHost, &host->Ev, ChSlice(start, ms));
    }
}

/* ------------------------------------------------------------------ */
/* The entries asked for                                              */
/* ------------------------------------------------------------------ */

/* The host's work sequence, which runs RdcuClChService, woken through the
   instance's controller (rdcuhost.h allows it with the lock held). */
void RdcuClWakeWork(RDCUCL_HOST *host)
{
    host->WorkWanted = TRUE;
    RdcuSvcWakeWork(host->RHost);
}

/* The earliest run asked kept; what remains of it compared, so a deadline
   already due stays. */
void RdcuClTimerAt(RDCUCL_HOST *host, ULONG ms)
{
    RDCU_TOKEN t = 0;
    BOOLEAN taken;
    ULONG now;

    if (ms > RDCUCL_TIMER_MAX) {
        return;
    }
    taken = ChLock(host, &t);
    now = RdcuSvcClockMs();
    if (!host->Detaching &&
        (!host->TimerPending || (LONG)(host->TimerDue - now) > (LONG)ms)) {
        host->TimerDue = now + ms;
        host->TimerPending = TRUE;
    }
    ChUnlock(host, taken, t);
}

/* ------------------------------------------------------------------ */
/* Settings, the log                                                   */
/* ------------------------------------------------------------------ */

void RdcuClChConfig(RDCUCL_CH_CONFIG get)
{
    ChConfig = get;
}

ULONG RdcuClChSetting(const char *name, ULONG dflt)
{
    return ChConfig != NULL ? ChConfig(name, dflt) : dflt;
}

RDCUCL_STATUS RdcuClConfigGet(RDCUCL_HOST *host, ULONG setting, ULONG *value)
{
    const RDCUCL_SETTING *s;
    ULONG v;

    if (setting >= host->Cls->SettingCount) {
        return RDCUCL_E_PARAM;
    }
    s = &host->Cls->Settings[setting];
    v = ChConfig != NULL ? ChConfig(s->Name, s->Default) : s->Default;
    if (v < s->Min || v > s->Max) {
        v = s->Default;
    }
    *value = v;
    return RDCUCL_OK;
}

/* The contract's log is a bounded enqueue in any context, with any lock
   held (rdcuhost.h, RdcuSvcLogLine): the line given as it is. */
BOOLEAN RdcuClLogLine(const char *text)
{
    return (BOOLEAN)(RdcuSvcLogLine(text) != RDCU_FALSE);
}

/* ------------------------------------------------------------------ */
/* The reset entries, for the adapter                                  */
/* ------------------------------------------------------------------ */

static void ChResetBegin(PVOID ctx)
{
    RDCUCL_HOST *host = (RDCUCL_HOST *)ctx;

    if (host->Cls->ResetBegin != NULL) {
        host->Entered++;
        host->Cls->ResetBegin(host->Inst);
        host->Entered--;
    }
}

static RDCUCL_STATUS ChResetRestore(PVOID ctx)
{
    RDCUCL_HOST *host = (RDCUCL_HOST *)ctx;
    RDCUCL_STATUS s = RDCUCL_OK;

    if (host->Cls->ResetRestore != NULL) {
        host->Entered++;
        s = host->Cls->ResetRestore(host->Inst);
        host->Entered--;
    }
    return s;
}

static void ChResetEnd(PVOID ctx, RDCUCL_STATUS result)
{
    RDCUCL_HOST *host = (RDCUCL_HOST *)ctx;

    if (host->Cls->ResetEnd != NULL) {
        host->Entered++;
        host->Cls->ResetEnd(host->Inst, result);
        host->Entered--;
    }
}

static const RDCUCL_AC_RESET_OPS ChResetOps = { ChResetBegin, ChResetRestore, ChResetEnd };

/* ------------------------------------------------------------------ */
/* Binding                                                            */
/* ------------------------------------------------------------------ */

static void ChLink(RDCUCL_HOST *host)
{
    RDCUCL_HOST **pp;

    ChTake();
    for (pp = &Hosts; *pp != NULL; pp = &(*pp)->Next) {
    }
    *pp = host;
    ChGive();
}

static void ChUnlink(RDCUCL_HOST *host)
{
    RDCUCL_HOST **pp;

    ChTake();
    for (pp = &Hosts; *pp != NULL && *pp != host; pp = &(*pp)->Next) {
    }
    if (*pp != NULL) {
        *pp = host->Next;
    }
    ChGive();
}

RDCUCL_STATUS RdcuClChAttach(const RDCUCL_CLASS *cls, ULONG class_flags, RDCU_HOST *rhost,
                             RDCU_DEV *rdev, const UCHAR *iface, const UCHAR *end,
                             RDCUCL_HOST **host)
{
    RDCUCL_HOST *h;
    RDCUCL_INST *inst = NULL;
    RDCUCL_STATUS s;

    if (host != NULL) {
        *host = NULL;
    }
    if (cls == NULL || cls->Version != RDCUCL_CONTRACT_VERSION || cls->Attach == NULL ||
        cls->Detach == NULL || cls->Work == NULL ||
        (cls->SettingCount != 0 && cls->Settings == NULL) ||
        (cls->ResetRestore != NULL && cls->ResetEnd == NULL) ||
        rhost == NULL || rdev == NULL || iface == NULL) {
        return RDCUCL_E_PARAM;
    }
    h = (RDCUCL_HOST *)RdcuSvcMemAlloc(sizeof(*h));
    if (h == NULL) {
        return RDCUCL_E_NOMEM;
    }
    h->Cls = cls;
    h->RHost = rhost;
    h->RDev = rdev;
    RdcuSvcEventInit(rhost, &h->Ev, RDCU_EVENT_NOTIFICATION);
    s = RdcuClAcBind(rhost, rdev, iface, end, class_flags, &h->Dev);
    if (s != RDCUCL_OK) {
        RdcuSvcMemFree(h);
        return s;
    }
    /* linked before Attach runs, so that an absence inside it (a cycle or
       a port reset the Attach asked) finds it and owes its detach; with no
       instance yet the service and the tick pass it over, so that no Work
       or Deferred is entered before Attach has returned */
    h->Entered++;
    ChLink(h);
    s = cls->Attach(h, h->Dev, iface[2], &inst);
    h->Entered--;
    if (s == RDCUCL_OK && h->Owed) {
        /* its device left inside Attach */
        ChAwaitNoReset(h);
        cls->Detach(inst);
        s = RDCUCL_E_GONE;
    } else if (s == RDCUCL_OK) {
        /* the reset entries only now: before it there is no instance to
           give them */
        s = RdcuClAcSetReset(h->Dev, &ChResetOps, h);
        if (s != RDCUCL_OK) {
            ChAwaitNoReset(h);
            cls->Detach(inst);
        }
    }
    if (s != RDCUCL_OK) {
        ChUnlink(h);
        RdcuClAcUnbind(h->Dev);
        RdcuSvcMemFree(h);
        return s;
    }
    h->WorkWanted = TRUE;
    h->Inst = inst;
    RdcuSvcWakeWork(rhost);
    if (host != NULL) {
        *host = h;
    }
    return RDCUCL_OK;
}

/* The detach of one instance: begun, a Deferred running waited for,
   Detach, the function unbound and the instance freed; FALSE, with only
   its beginning made and the detach owed, while a reset of its device
   runs (record 0002, section 11; record 0008, section 22): a core cannot
   keep the host's handle or its transfers' completions past its Detach,
   which the reset's drains and its remaining entries of the instance
   reach. The owed detach is the next service's. Work context, none of
   its entries running. */
static BOOLEAN ChDetachOne(RDCUCL_HOST *h)
{
    ChBegin(h);
    if (RdcuClAcDetachBegin(h->Dev) == RDCUCL_E_BUSY) {
        h->Owed = TRUE;
        RdcuSvcWakeWork(h->RHost);
        return FALSE;
    }
    while (h->InDeferred) {
        (void)RdcuSvcSleep(h->RHost, 1);
    }
    h->Cls->Detach(h->Inst);
    ChUnlink(h);
    RdcuClAcUnbind(h->Dev);
    RdcuSvcMemFree(h);
    return TRUE;
}

/* The next instance after from (from the first, NULL) of the class (any,
   NULL) on the device (any, NULL) that is still to be looked at. */
static RDCUCL_HOST *ChNext(const RDCUCL_CLASS *cls, RDCU_DEV *rdev, RDCUCL_HOST *from, BOOLEAN first)
{
    RDCUCL_HOST *h;

    ChTake();
    h = first ? Hosts : (from != NULL ? from->Next : NULL);
    while (h != NULL && ((cls != NULL && h->Cls != cls) || (rdev != NULL && h->RDev != rdev))) {
        h = h->Next;
    }
    ChGive();
    return h;
}

void RdcuClChDetach(const RDCUCL_CLASS *cls, RDCU_DEV *rdev)
{
    RDCUCL_HOST *h;
    RDCUCL_HOST *next;

    if (cls == NULL || rdev == NULL) {
        return;
    }
    for (h = ChNext(cls, rdev, NULL, TRUE); h != NULL; h = next) {
        next = ChNext(cls, rdev, h, FALSE);
        if (h->Entered != 0) {
            /* an entry of it is on the stack: the detach owed to the next
               service, its function marked now (its answer not needed),
               so that no reset of the device begins before it is made */
            ChBegin(h);
            (void)RdcuClAcDetachBegin(h->Dev);
            h->Owed = TRUE;
            continue;
        }
        (void)ChDetachOne(h);
    }
}

ULONG RdcuClChAbsent(RDCU_DEV *rdev)
{
    RDCUCL_HOST *h;
    RDCUCL_HOST *next;
    ULONG ticket = 0;

    if (rdev == NULL) {
        return 0;
    }
    RdcuClAcAbsentBegin(rdev);
    for (h = ChNext(NULL, rdev, NULL, TRUE); h != NULL; h = next) {
        next = ChNext(NULL, rdev, h, FALSE);
        if (h->Entered != 0 || !ChDetachOne(h)) {
            /* an entry of it is on the stack (a reset it asked): its waits
               end now, its detach after the entry returns. A reset of the
               device running owes nothing here: inside the absence none of
               its entries comes, and the adapter lets the detach through */
            ChBegin(h);
            if (ticket == 0) {
                ChTake();
                ticket = ++ChTickets;
                if (ticket == 0) {
                    ticket = ++ChTickets;
                }
                ChGive();
            }
            h->Owed = TRUE;
            h->Ticket = ticket;
        }
    }
    RdcuClAcAbsentEnd(rdev);
    /* the device is the core's no more: an owed instance keeps no pointer
       to it (rdcuhost.h, the presentation upcalls) */
    ChTake();
    for (h = Hosts; h != NULL; h = h->Next) {
        if (h->RDev == rdev) {
            h->RDev = NULL;
        }
    }
    ChGive();
    return ticket;
}

BOOLEAN RdcuClChAbsentDone(ULONG ticket)
{
    RDCUCL_HOST *h;
    BOOLEAN done = TRUE;

    if (ticket == 0) {
        return TRUE;
    }
    ChTake();
    for (h = Hosts; h != NULL; h = h->Next) {
        if (h->Owed && h->Ticket == ticket) {
            done = FALSE;
        }
    }
    ChGive();
    return done;
}

/* ------------------------------------------------------------------ */
/* Service and tick                                                    */
/* ------------------------------------------------------------------ */

static BOOLEAN ChWorkDue(const RDCUCL_HOST *h)
{
    return (BOOLEAN)(h->WorkTimed && (LONG)(RdcuSvcClockMs() - h->WorkDue) >= 0);
}

void RdcuClChService(const RDCUCL_CLASS *cls)
{
    RDCUCL_HOST *h;
    RDCUCL_HOST *next;
    ULONG when;
    ULONG r;

    for (h = ChNext(cls, NULL, NULL, TRUE); h != NULL; h = next) {
        next = ChNext(cls, NULL, h, FALSE);
        if (h->Owed && h->Entered == 0 && h->Inst != NULL) {
            (void)ChDetachOne(h);
        }
    }
    for (h = ChNext(cls, NULL, NULL, TRUE); h != NULL; h = next) {
        if (h->Inst == NULL || h->InWork || ChCancelled(h) || (!h->WorkWanted && !ChWorkDue(h))) {
            next = ChNext(cls, NULL, h, FALSE);
            continue;
        }
        /* the wake taken before the entry runs, so that one asked while it
           runs brings the next call forward */
        h->WorkWanted = FALSE;
        h->WorkTimed = FALSE;
        h->InWork = TRUE;
        h->Entered++;
        when = RdcuSvcClockMs();
        r = cls->Work(h->Inst, &when);
        h->Entered--;
        h->InWork = FALSE;
        if (r != RDCUCL_WORK_IDLE) {
            h->WorkDue = when;
            h->WorkTimed = TRUE;
        }
        /* the next found only now: the entry may have detached another
           instance (a cycle's absence detaches its peers) */
        next = ChNext(cls, NULL, h, FALSE);
        if (h->Owed) {
            /* its device left inside the entry (a reset or a cycle it
               asked): the detach owed now, the entry having returned, and
               still owed if a reset of the device runs on another thread */
            (void)ChDetachOne(h);
            continue;
        }
        if (h->WorkWanted || ChWorkDue(h)) {
            RdcuSvcWakeWork(h->RHost);
        }
    }
}

/* ChNext for the tick: *busy set, and NULL, when the flag is held. */
static RDCUCL_HOST *ChNextTick(const RDCUCL_CLASS *cls, RDCUCL_HOST *from, BOOLEAN first, BOOLEAN *busy)
{
    RDCUCL_HOST *h;

    if (!ChTryTake()) {
        *busy = TRUE;
        return NULL;
    }
    h = first ? Hosts : (from != NULL ? from->Next : NULL);
    while (h != NULL && h->Cls != cls) {
        h = h->Next;
    }
    ChGive();
    return h;
}

/* The next instance of the class whose Deferred is due and that this tick
   has not looked at, marked as running it; one still attaching (no
   instance yet) passed over. */
static RDCUCL_HOST *ChTakeDue(const RDCUCL_CLASS *cls, BOOLEAN *busy)
{
    RDCUCL_HOST *h;
    RDCU_TOKEN t;
    BOOLEAN due;

    for (h = ChNextTick(cls, NULL, TRUE, busy); h != NULL; h = ChNextTick(cls, h, FALSE, busy)) {
        t = RdcuSvcCtlLock(h->RHost);
        due = FALSE;
        if (!h->Ticked) {
            h->Ticked = TRUE;
            if (h->Inst != NULL && h->TimerPending && !h->Detaching && !h->InDeferred &&
                (LONG)(RdcuSvcClockMs() - h->TimerDue) >= 0) {
                h->TimerPending = FALSE;
                h->InDeferred = TRUE;
                due = TRUE;
            }
        }
        RdcuSvcCtlUnlock(h->RHost, t);
        if (due) {
            return h;
        }
    }
    return NULL;
}

void RdcuClChTick(const RDCUCL_CLASS *cls)
{
    RDCUCL_HOST *h;
    RDCU_TOKEN t;
    BOOLEAN busy = FALSE;

    /* the transfers the core refused for their start frame completed in
       deferred context, never inside their submit (record 0008, section
       21) */
    RdcuClAcDeferred();
    for (h = ChNextTick(cls, NULL, TRUE, &busy); h != NULL; h = ChNextTick(cls, h, FALSE, &busy)) {
        t = RdcuSvcCtlLock(h->RHost);
        h->Ticked = FALSE;
        if (h->Inst != NULL && !h->InWork && !h->Detaching && ChWorkDue(h)) {
            RdcuSvcWakeWork(h->RHost);
        }
        RdcuSvcCtlUnlock(h->RHost, t);
    }
    while (!busy && (h = ChTakeDue(cls, &busy)) != NULL) {
        if (cls->Deferred != NULL) {
            cls->Deferred(h->Inst);
        }
        h->InDeferred = FALSE;
    }
}

RDCUCL_STATUS RdcuClChReset(RDCUCL_HOST *host, ULONG kind)
{
    RDCUCL_STATUS s;

    host->Entered++;
    s = RdcuClDevReset(host->Dev, kind);
    host->Entered--;
    return s;
}

RDCU_DEV *RdcuClChDev(const RDCUCL_HOST *host)
{
    return host->RDev;
}

RDCUCL_INST *RdcuClChInst(const RDCUCL_HOST *host)
{
    return host->Inst;
}

RDCUCL_HOST *RdcuClChNext(const RDCUCL_CLASS *cls, RDCUCL_HOST *after)
{
    return ChNext(cls, NULL, after, (BOOLEAN)(after == NULL));
}
