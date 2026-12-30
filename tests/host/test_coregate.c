/* test_coregate.c: the core gate of rdcuehci.sys (design record 0291) on
   threads with priorities. The production bodies of CoreEnter, CoreLeave,
   CoreRelease and CoreTry (test_coregate.inc, taken from rdcu_ehci_pnp.c by
   the runner) run on fibers under a model of one processor: the ready
   thread of the highest priority runs, equal ones in turn; a DPC runs
   before any thread; a set event gives its waiter the increment as a boost,
   to 15 at most, until it next waits. Time moves only when a thread uses it
   or nothing is ready. Interleavings of two processors are test_ehci's
   walk (test_gate). The threads of the first scenario are those of WCH's
   CH341SER.SYS and their priorities, as read in memory dumps of NT 3.51
   and 4.0.
   SPDX-License-Identifier: GPL-2.0-or-later */
#include <string.h>
#include "test_harness.h"
#include "../ehci/rdcu_ehci_pure.h"

/* windows.h does not build with /Za. */
#define WINAPI __stdcall
__declspec(dllimport) void *WINAPI ConvertThreadToFiber(void *p);
__declspec(dllimport) void *WINAPI CreateFiber(unsigned long stack, void (WINAPI *fn)(void *), void *p);
__declspec(dllimport) void WINAPI SwitchToFiber(void *fiber);
__declspec(dllimport) void WINAPI DeleteFiber(void *fiber);

typedef unsigned char KIRQL;
typedef unsigned char BOOLEAN;
typedef struct {
    __int64 QuadPart;
} LARGE_INTEGER;
typedef long *PLONG;
#define TRUE 1
#define FALSE 0
#define InterlockedIncrement(p) (++*(p))
#define Executive 0
#define KernelMode 0
#define LOG_ERR 1
#define STATUS_SUCCESS 0L
#define SynchronizationEvent 1
typedef struct {
    int Set;
} KEVENT;
typedef int KSPIN_LOCK;

#define T_MAX 6
typedef struct {
    void *Fiber;
    void (*Fn)(void);
    int Prio;
    int Boost;
    enum { FREE, READY, EVENT, SLEEP, ENDED } State;
    KEVENT *On;
    unsigned long Until;
    int Frozen;                 /* the system does not let it run */
    unsigned long Seq;          /* turn among equals */
    unsigned long Switches;     /* times it was given the processor */
    unsigned long Waits;        /* event waits that blocked */
    unsigned long Holds;
    unsigned long Refused;
    unsigned long LastIn;
    unsigned long WorstWait;    /* ms from the call to the gate */
    unsigned long WorstHolds;   /* holds that began meanwhile */
} MT;

static MT Th[T_MAX];
static MT *Cur;
static void *Home;
static unsigned long Now, End, Seq, Holds, Dpcs, DpcsIn, Inside, Sets;
static unsigned long PollsMarked, PassMs = 1, HogRuns, HoldMs = 20;
static int TimerDue;
static int Irql, DpcQueued, EarlyWaits, DpcEveryRelease, Gone;
static KSPIN_LOCK CoreGate;
static RDCU_EHCI_CGATE CoreState;
static BOOLEAN CoreHoldLogged;
static MT *CoreOwner;

static BOOLEAN CoreTry(void);
static void CoreRelease(void);
static BOOLEAN CoreTick(void);

/* DpcPoll with the poll left out. */
static void RunDpc(void)
{
    if (Irql != 0) {
        return;
    }
    Irql = 2;
    if (TimerDue) {
        TimerDue = 0;
        (void)CoreTick();
    }
    if (!DpcQueued) {
        Irql = 0;
        return;
    }
    DpcQueued = 0;
    Dpcs++;
    if (CoreTry()) {
        CHECK(Inside == 0, "a DPC is alone in the gate");
        DpcsIn++;
        CoreRelease();
    }
    Irql = 0;
}

/* A millisecond passes; the driver's timer is due every ten. */
static void Tick(void)
{
    if (++Now % 10 == 0) {
        TimerDue = 1;
    }
}

static MT *Best(void)
{
    MT *best = NULL;
    int i;

    for (i = 0; i < T_MAX; i++) {
        MT *t = &Th[i];

        if (t->State == SLEEP && (long)(Now - t->Until) >= 0) {
            t->State = READY;
            t->Boost = 0;
            t->Seq = ++Seq;
        }
        if (t->State == READY && !t->Frozen &&
            (best == NULL || t->Prio + t->Boost > best->Prio + best->Boost ||
             (t->Prio + t->Boost == best->Prio + best->Boost && t->Seq < best->Seq))) {
            best = t;
        }
    }
    return best;
}

/* The scheduler: on the home fiber when a thread gives the processor up. */
static void RunAll(void)
{
    while (Now < End) {
        MT *t;

        while (DpcQueued || TimerDue) {
            RunDpc();
        }
        t = Best();
        if (t == NULL) {
            Tick();
            continue;
        }
        Cur = t;
        t->Switches++;
        SwitchToFiber(t->Fiber);
        Cur = NULL;
    }
}

static void Yield(void)
{
    SwitchToFiber(Home);
}

/* A higher thread is ready: it runs, this one stays ready at its place. */
static void Preempt(void)
{
    MT *t;

    if (Irql != 0 || Cur == NULL) {
        return;
    }
    while (DpcQueued || TimerDue) {
        RunDpc();
    }
    t = Best();
    if (Now >= End || (t != Cur && t != NULL && t->Prio + t->Boost > Cur->Prio + Cur->Boost)) {
        Yield();
    }
}

static void KeAcquireSpinLock(KSPIN_LOCK *lock, KIRQL *irql)
{
    CHECK(*lock == 0, "the gate's lock is free on one processor");
    *lock = 1;
    *irql = (KIRQL)Irql;
    Irql = 2;
}

static void KeReleaseSpinLock(KSPIN_LOCK *lock, KIRQL irql)
{
    *lock = 0;
    Irql = irql;
    Preempt();
}

static void KeInitializeEvent(KEVENT *event, int type, int state)
{
    (void)type;
    event->Set = state;
}

static void KeSetEvent(KEVENT *event, int increment, int wait)
{
    int i;

    (void)wait;
    Sets++;
    for (i = 0; i < T_MAX; i++) {
        if (Th[i].State == EVENT && Th[i].On == event) {
            Th[i].State = READY;
            Th[i].Boost = Th[i].Prio >= 16 ? 0 :
                          Th[i].Prio + increment > 15 ? 15 - Th[i].Prio : increment;
            Th[i].Seq = ++Seq;
            Preempt();
            return;
        }
    }
    event->Set = 1;
}

static long KeWaitForSingleObject(KEVENT *event, int reason, int mode, int alertable, void *timeout)
{
    (void)reason; (void)mode; (void)alertable; (void)timeout;
    CHECK(Irql == 0, "waits at PASSIVE_LEVEL");
    if (event->Set) {
        event->Set = 0;
        return STATUS_SUCCESS;
    }
    if (EarlyWaits) {
        return -1L;
    }
    Cur->State = EVENT;
    Cur->On = event;
    Cur->Waits++;
    Cur->Boost = 0;
    Yield();
    return STATUS_SUCCESS;
}

static void Sleep_(unsigned long ms)
{
    Cur->State = SLEEP;
    Cur->Until = Now + ms;
    Cur->Boost = 0;
    Yield();
}

static void KeDelayExecutionThread(int mode, int alertable, LARGE_INTEGER *due)
{
    (void)mode; (void)alertable;
    Sleep_((unsigned long)(-due->QuadPart / 10000));
}

static MT *KeGetCurrentThread(void)
{
    return Cur;
}

static BOOLEAN PollQueue(void)
{
    DpcQueued = 1;
    Preempt();
    return TRUE;
}

static void UsbLog(int level, const char *format, unsigned int count)
{
    (void)level; (void)format; (void)count;
}

#include "test_coregate.inc"

static void Burn(unsigned long ms)
{
    while (ms-- != 0) {
        Tick();
        Preempt();
    }
}

/* One use of the gate: SleepMs asleep inside it, BurnMs of processor. */
static BOOLEAN Use(unsigned int kind, unsigned long SleepMs, unsigned long BurnMs)
{
    unsigned long from = Now;
    unsigned long holds = Holds;

    if (!CoreEnter(kind)) {
        Cur->Refused++;
        return FALSE;
    }
    Inside++;
    CHECK(Inside == 1 && CoreOwner == Cur && CoreState.Held, "one thread in the gate");
    if (Now - from > Cur->WorstWait) {
        Cur->WorstWait = Now - from;
    }
    if (Holds - holds > Cur->WorstHolds) {
        Cur->WorstHolds = Holds - holds;
    }
    Holds++;
    Cur->Holds++;
    Cur->LastIn = Now;
    if (SleepMs != 0) {
        Sleep_(SleepMs);
    }
    Burn(BurnMs);
    if (DpcEveryRelease) {
        DpcQueued = 1;          /* an interrupt while it is held: a mark */
        Preempt();
    }
    Inside--;
    CoreLeave();
    return TRUE;
}

static void WINAPI Start(void *p)
{
    MT *t = (MT *)p;

    t->Fn();
    t->State = ENDED;
    for (;;) {
        Yield();
    }
}

static void Reset(void)
{
    memset(Th, 0, sizeof(Th));
    memset(&CoreState, 0, sizeof(CoreState));
    Now = 1000;
    Seq = Holds = Dpcs = DpcsIn = Inside = Sets = 0;
    Irql = DpcQueued = EarlyWaits = DpcEveryRelease = Gone = 0;
    CoreGate = 0;
    CoreHoldLogged = FALSE;
    CoreOwner = NULL;
    TimerDue = 0;
}

static MT *Add(int slot, int prio, void (*fn)(void))
{
    MT *t = &Th[slot];

    t->Fn = fn;
    t->Prio = prio;
    t->State = READY;
    t->Seq = ++Seq;
    t->Fiber = CreateFiber(0, Start, t);
    return t;
}

static void Run(unsigned long ms)
{
    int i;

    End = Now + ms;
    RunAll();
    for (i = 0; i < T_MAX; i++) {
        if (Th[i].Fiber != NULL) {
            DeleteFiber(Th[i].Fiber);
            Th[i].Fiber = NULL;
        }
    }
}

/* CH341SER's read thread: port status, pipe reset, again, with no wait of
   its own, until the port status says that the device is gone. */
static void ReadThread(void)
{
    while (!Gone) {
        (void)Use(CoreRequest, HoldMs, 0);
    }
}

static void StatusThread(void)
{
    while (!Gone) {
        (void)Use(CoreRequest, HoldMs / 2, 0);
        Sleep_(20);
    }
}

static unsigned long GoneAfter;     /* the worker's passes until it has seen the removal */

static void Worker(void)
{
    for (;;) {
        Sleep_(10);
        if (Use(CorePass, 0, PassMs) && Cur->Holds == GoneAfter) {
            Gone = 1;
        }
    }
}

/* A program that computes: long runs, each begun while the worker waits
   for sound's hold, so that the worker is woken behind it. (A worker held
   up inside the gate would keep sound out with any gate.) */
static void Hog(void)
{
    for (;;) {
        while (CoreState.First == NULL || CoreOwner != &Th[0]) {
            Sleep_(1);
        }
        HogRuns++;
        Burn(1000);
    }
}

static void Sound(void)
{
    for (;;) {
        (void)Use(CoreRequest, 3, 0);
        Sleep_(7);
    }
}

/* Windows ME can hold a thread still. Here the worker, first in the queue
   and woken: three seconds, in which others and the polls must go on. */
static void Freezer(void)
{
    unsigned long in, out;

    while (CoreState.First == NULL || Th[2].State != EVENT ||
           &((CORE_WAITER *)CoreState.First)->Wake != Th[2].On) {
        Sleep_(1);
    }
    Th[2].Frozen = 1;
    in = DpcsIn;
    out = Th[0].Holds;
    Sleep_(3000);
    CHECK(DpcsIn - in >= 100, "polls are made while the worker is held");
    CHECK(Th[0].Holds - out >= 40, "requests are served while the worker is held");
    Th[2].Frozen = 0;
    Cur->LastIn = Now;
}

static void Rundown(void)
{
    Sleep_(500);
    (void)Use(CoreRundown, 5, 0);
}

static void Show(const char *what)
{
    static const char *const state[] = { "-", "ready", "waits", "sleeps", "ended" };
    int i;

    printf("%s: %lu ms, %lu holds, %lu wakes, %lu DPCs (%lu in)\n", what, Now - 1000, Holds, Sets, Dpcs, DpcsIn);
    for (i = 0; i < T_MAX; i++) {
        if (Th[i].State != FREE) {
            printf("  priority %2d: %5lu holds, %lu refused, longest wait %lu ms or %lu holds, %lu switches, %lu waits, %s\n",
                   Th[i].Prio, Th[i].Holds, Th[i].Refused, Th[i].WorstWait, Th[i].WorstHolds, Th[i].Switches,
                   Th[i].Waits, state[Th[i].State]);
        }
    }
}

int main(void)
{
    MT *a, *b, *w, *s;
    int early, dpc;

    Home = ConvertThreadToFiber(NULL);
    CHECK(Home != NULL, "the scheduler has a fiber");

    /* The unplug: the worker must see the removal, then all end. */
    for (early = 0; early < 2; early++) {
        for (dpc = 0; dpc < 2; dpc++) {
            Reset();
            EarlyWaits = early;
            DpcEveryRelease = dpc;
            GoneAfter = 10;
            HoldMs = early ? 60 : 20;   /* then beyond the worker's 100 early waits */
            a = Add(0, 18, ReadThread);
            b = Add(1, 16, StatusThread);
            w = Add(2, 8, Worker);
            Run(5000);
            Show(early ? "unplug, waits end early" : "unplug");
            CHECK(w->Holds >= 10 && Gone, "the worker sees the removal");
            CHECK(w->WorstWait <= 6 * HoldMs, "each of its passes within three holds of each thread");
            CHECK(a->State == ENDED && b->State == ENDED, "and the driver's threads end");
            CHECK_EQ(w->Refused, 0, "a queue that moves does not exhaust the worker's limit");
        }
    }

    /* The same for good, with a request to stop the device: in order. */
    Reset();
    GoneAfter = 0;
    HoldMs = 20;
    a = Add(0, 18, ReadThread);
    b = Add(1, 16, StatusThread);
    w = Add(2, 8, Worker);
    s = Add(3, 9, Rundown);
    Run(20000);
    Show("endless loop");
    CHECK(w->Holds >= 100 && w->WorstWait <= 300 && Now - w->LastIn <= 300, "the worker never starves");
    CHECK(s->Holds == 1 && s->WorstWait <= 300 && s->State == ENDED, "a stop gets in");
    CHECK(a->Holds > w->Holds && b->Holds >= 100, "the others go on");
    CHECK(a->WorstHolds <= 4, "the busy thread waits for no more than its turn");

    /* The worker held still by the system. */
    Reset();
    DpcEveryRelease = 1;
    GoneAfter = 0;
    a = Add(0, 18, ReadThread);
    b = Add(1, 16, StatusThread);
    w = Add(2, 8, Worker);
    s = Add(3, 20, Freezer);
    Run(10000);
    Show("worker held");
    CHECK(s->State == ENDED, "the worker was held and let go");
    CHECK(a->WorstWait <= 100 && b->WorstWait <= 150, "the others wait a few ticks, not for the worker");
    CHECK(w->LastIn > s->LastIn && w->Holds >= 50, "the worker is back in its turn");

    /* Normal use: a sound driver's thread and a worker with work to do. */
    Reset();
    PassMs = 3;
    s = Add(0, 16, Sound);
    w = Add(1, 8, Worker);
    Run(20000);
    Show("sound");
    CHECK(s->WorstHolds <= 1 && s->WorstWait <= 3, "sound waits for the hold in progress and no more");
    CHECK(s->Holds >= 1500, "sound keeps its pace");
    CHECK(w->Holds >= 900, "the worker keeps its pace");

    /* The same with a program that never gives the processor up. The gate
       kept for the worker must not stop sound behind that program. */
    Reset();
    s = Add(0, 16, Sound);
    w = Add(1, 8, Worker);
    b = Add(2, 13, Hog);
    Run(20000);
    Show("sound and a busy program");
    CHECK(s->WorstHolds <= 1 && s->WorstWait <= 6, "sound does not wait for the busy program");
    CHECK(s->Holds >= 1500, "sound keeps its pace");
    CHECK(HogRuns >= 10, "the busy program ran while the worker waited");
    PassMs = 1;

    /* No contention: no wake, no wait, one switch for each sleep. */
    Reset();
    w = Add(0, 8, Worker);
    Run(20000);
    Show("worker alone");
    CHECK(Sets == 0 && w->Waits == 0, "a gate nobody waits for costs no wake");
    CHECK(w->Switches <= w->Holds + 1, "and no thread switch");

    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
