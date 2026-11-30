/*
 * rdcu_hcd_tmr.c - a finer system timer while polling, the kernel half. The
 * request policy is xhci_tickctl.c's; the apply pairing uses XhciPollTmrStep,
 * XhciPollTmrCause); this file owns the timer thread that makes the calls,
 * its creation after a successful start and its join at the stop, the
 * routine's lookup per image, and the producers' entries the poller and the
 * power paths call.
 *
 * Under a poll delivery the active period of 1 ms runs at the clock tick
 * (about 10 or 15.6 ms), so polled storage completes about once a tick.
 * While the poller is ACTIVE the thread asks ExSetTimerResolution for
 * RdcUsbPollActiveMs x 10000 (100 ns units) and gives it back when it is
 * not, at most one request per controller, every TRUE paired with its
 * FALSE.
 *
 * **Microsoft warns that ExSetTimerResolution can deadlock against a power
 * IRP** ("Calling ExSetTimerResolution while processing a power IRP": a
 * driver must not call it from the path that processes a power IRP, since
 * the call can wait on the power manager). So only this thread calls it,
 * and nothing on a power path waits for this thread: a power transition
 * sets a bar, a generation and the event and goes on at once; the thread
 * holds no gate, spin lock, IRP or count anyone waits on while it calls;
 * and its one waiter, the stop's join, comes after every child power IRP
 * is settled and every completion worker has left, holding the door gate,
 * which no power path takes. If a stop can itself wait behind a system
 * power transition the call waits for, the join then waits for that
 * transition, which waits for nothing the join has taken: a delay, not a
 * cycle.
 *
 * Windows 98 SE and ME: no thread and no look (the 32-bit image may import
 * neither ExSetTimerResolution nor MmGetSystemRoutineAddress), so the poll
 * keeps the clock tick; RdcUsbPollFineTimer is read and does nothing
 * there. The 32-bit image takes the routine from rdcuhlpr.sys's timer
 * service (rdcu_hcd_msi86.c, HcdHlprTimerRoutine), the 64-bit image from
 * MmGetSystemRoutineAddress.
 *
 * Lock order: the controller lock, then PollLock (rdcu_hcd_poll.c's). The
 * producers' *Locked entries run with the controller lock held, at
 * DISPATCH_LEVEL; KeSetEvent with Wait FALSE is callable there.
 *
 * IRQL: each function carries its own.
 */

#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"

/* Once, beside the controller's other objects (HcdControllerInitObjects).
 * IRQL: PASSIVE_LEVEL (AddDevice). Takes no lock: the controller is not yet
 * reachable by any other path, so the caller holds none either. */
VOID HcdTmrInitObjects(PHCD_CONTROLLER hc)
{
    PUCHAR p;
    ULONG i;

    p = (PUCHAR)&hc->Tmr;
    for (i = 0; i < sizeof(hc->Tmr); i++) {
        p[i] = 0;
    }
    KeInitializeEvent(&hc->Tmr.Event, SynchronizationEvent, FALSE);
}

/*
 * Each start, before anything that produces can run (before the poller is
 * opened): no thread, nothing held, the routine unknown, the look's latch
 * clear, a new start serial. The previous start's thread, if any, was
 * joined by its stop. The counters were zeroed with the block
 * (HcdCountersStart). The core resets the observer.
 * IRQL: PASSIVE_LEVEL. Takes the controller lock and lets it go
 * before the event is initialised;
 * its caller, the start body under the door gate, holds no spin lock.
 */
VOID HcdTmrStartReset(PHCD_CONTROLLER hc)
{
    PHCD_TMR t;
    KIRQL oldIrql;

    t = &hc->Tmr;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    t->Live = 0;
    t->WorkerStop = 0;
    t->State = XHCI_POLL_TMR_RELEASED;
    t->HeldGen = 0;
    t->Routine = NULL;
    t->Lookable = 0;
    t->Looked = 0;
    t->Created = 0;
    t->ThreadObject = NULL;
    t->ThreadHandle = NULL;
    t->Calls = 0;
    t->StartSerial++;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    /* No thread waits on it now; re-initialised rather than reset, since
     * KeResetEvent is not on the image's list of allowed imports. */
    KeInitializeEvent(&t->Event, SynchronizationEvent, FALSE);
}

/* TickWant only publishes and wakes; the single worker applies later.
 * IRQL: any. The core producers hold the controller lock, no PollLock.
 * Requests above DISPATCH_LEVEL are ignored, as the service permits. */
void RdcuSvcTickWant(RDCU_HOST *host, RDCU_U32 us)
{
    PHCD_CONTROLLER hc;
    if (KeGetCurrentIrql() > DISPATCH_LEVEL) {
        return;
    }
    hc = (PHCD_CONTROLLER)host;
    hc->Tmr.WantUs = us;
    if (hc->Tmr.Live) {
        (VOID)KeSetEvent(&hc->Tmr.Event, IO_NO_INCREMENT, FALSE);
    }
}

/* ---- the thread ----------------------------------------------------- */

/* The helper's state after a look, into the counter block. IRQL:
 * DISPATCH_LEVEL, controller lock held. */
static VOID hcdTmrHlprCountersLocked(PHCD_CONTROLLER hc)
{
    PXHCIHC_COUNTERS c;

    c = &hc->Core->Counters;
    c->Msi86State = hc->HlprBind.State;
    c->Msi86Looks = hc->HlprBind.Looks;
    c->Msi86Status = (ULONG)hc->HlprStatus;
    c->Msi86Refusal = hc->HlprRefusal;
    c->Msi86HelperVersion = hc->HlprHelperVersion;
    c->HlprMsiVerdict = hc->HlprMsiVerdict;
    c->HlprTimerVerdict = hc->HlprTimerVerdict;
}

/*
 * The thread: reads the inputs in one controller-lock hold, looks for the
 * routine the first time it would hold without one (32-bit Windows 2000
 * and XP, once per start), steps, calls with no lock held, records, and
 * loops; waits on its event only when a step asks for nothing. Its first
 * pass reconciles without waiting. On TmrStop "wanted" is 0: it gives a
 * held request back and leaves. IRQL: PASSIVE_LEVEL.
 */
static VOID NTAPI hcdTmrThread(PVOID Context)
{
    PHCD_CONTROLLER hc;
    PHCD_TMR t;
    PXHCI_EXTENSION ext;
    RDCU_XHCI_TICK_STATE tick;
    KIRQL oldIrql;
    LARGE_INTEGER now;
    HCD_SET_TIMER_RESOLUTION routine;
    ULONG want;
    ULONG gen;
    ULONG stop;
    ULONG bar;
    ULONG act;
    ULONG ret;
    ULONG seq;
    ULONG ticket;
    ULONG beginEvent;
    ULONG ms;
    BOOLEAN set;
#if defined(XHCI_FLAVOUR_QEMU)
    LARGE_INTEGER due;
#endif

    hc = (PHCD_CONTROLLER)Context;
    t = &hc->Tmr;
    ext = &hc->Core->Hc;
    for (;;) {
        (VOID)RdcuXhciTickRead(hc->Ctl, &tick);
        XhciControllerLockAcquire(ext, &oldIrql);
        gen = tick.Generation;
        stop = tick.Stop || t->WorkerStop;
        bar = tick.Bar;
        want = (tick.WantUs && !stop &&
                (t->Routine != NULL || (t->Lookable && !t->Looked))) ? 1UL : 0UL;
        XhciControllerLockRelease(ext, oldIrql);

        if (want && t->Routine == NULL) {
            /* The thread's own look, at most once per start, the first
             * time it would hold: on 32-bit Windows 2000 and XP the filter
             * and the start look for nothing, so this is the only look,
             * and a controller that never polls never opens the helper. */
            routine = (HCD_SET_TIMER_RESOLUTION)HcdHlprTimerRoutine(hc, 1);
            XhciControllerLockAcquire(ext, &oldIrql);
            t->Looked = 1;
            t->Routine = routine;
            hc->Core->Counters.TmrSource = (routine != NULL)
                                         ? XHCI_POLL_TMR_SRC_HELPER
                                         : XHCI_POLL_TMR_SRC_NOT_FOUND;
            hcdTmrHlprCountersLocked(hc);
            XhciLogNoteLocked(ext, "poll.timer.look", hc->Core->Counters.TmrSource);
            XhciControllerLockRelease(ext, oldIrql);
            continue;
        }

        act = XhciPollTmrStep(&t->State, &t->HeldGen, want, gen);
        if (act == XHCI_POLL_TMR_NONE) {
            if (stop) {
                break;
            }
            (VOID)KeWaitForSingleObject(&t->Event, Executive, KernelMode,
                                        FALSE, NULL);
            continue;
        }

        /* Reporting may fail, but actual release and cleanup must proceed.
         * No lock spans the delay/application; BEGIN precedes both. */
        beginEvent = (act == XHCI_POLL_TMR_HOLD)
                         ? RDCU_XHCI_TICK_BEGIN_HOLD
                         : RDCU_XHCI_TICK_BEGIN_RELEASE;
        ticket = RdcuXhciTickReport(hc->Ctl, 0, beginEvent, 0);
        XhciControllerLockAcquire(ext, &oldIrql);
        t->Calls++;
        seq = t->Calls;
#if defined(XHCI_FLAVOUR_QEMU)
        XhciLogNoteLocked(ext, "poll.timer.call",
                          ((t->StartSerial & 0xFFFFUL) << 16) |
                              (seq & 0xFFFFUL));
#endif
        XhciControllerLockRelease(ext, oldIrql);
#if defined(XHCI_FLAVOUR_QEMU)
        /* The test build's delay (RdcUsbQemuTmrDelayMs), before the call:
         * it lets a test keep the call in progress across a stop with a
         * child's power IRP pending, or a removal around a sleep
         * transition, to show that a power path never waits on it. */
        if (t->DelayMs != 0) {
            HcdRelativeMs(&due, t->DelayMs);
            (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
        }
#endif
        set = FALSE;
        if (act == XHCI_POLL_TMR_HOLD) {
            set = TRUE;
        }
        ret = t->Routine(t->Desired, set);
        (VOID)RdcuXhciTickReport(hc->Ctl, ticket, beginEvent + 1, ret);
        KeQuerySystemTime(&now);

        (VOID)RdcuXhciTickRead(hc->Ctl, &tick);
        XhciControllerLockAcquire(ext, &oldIrql);
#if defined(XHCI_FLAVOUR_QEMU)
        XhciLogNoteLocked(ext, "poll.timer.return",
                          ((t->StartSerial & 0xFFFFUL) << 16) |
                              (seq & 0xFFFFUL));
#else
        UNREFERENCED_PARAMETER(seq);
#endif
        if (act == XHCI_POLL_TMR_HOLD) {
            hc->Core->Counters.TmrHeld = 1;
            hc->Core->Counters.TmrHolds++;
            hc->Core->Counters.TmrActualHeld = ret;
            t->HeldSince = now;
            /* A boundary between the inputs' read and this call: the
             * request was held a moment across it, and the event the
             * boundary set brings its release on the next step. */
            if (tick.Generation != t->HeldGen) {
                hc->Core->Counters.TmrHoldsRaced++;
            }
            XhciLogNoteLocked(ext, "poll.timer.hold", ret);
        } else {
            hc->Core->Counters.TmrHeld = 0;
            hc->Core->Counters.TmrReleases++;
            hc->Core->Counters.TmrActualReleased = ret;
            if (act == XHCI_POLL_TMR_RELEASE_FORCED) {
                hc->Core->Counters.TmrReleasesForced++;
            }
            hc->Core->Counters.TmrReleaseCause = XhciPollTmrCause(
                stop, bar, (act == XHCI_POLL_TMR_RELEASE_FORCED) ? 1UL : 0UL);
            ms = XhciPollTmrElapsedMs((ULONG)t->HeldSince.HighPart,
                                      t->HeldSince.LowPart,
                                      (ULONG)now.HighPart, now.LowPart);
            hc->Core->Counters.TmrHeldMs =
                XhciPollTmrAddMs(hc->Core->Counters.TmrHeldMs, ms);
            XhciLogNoteLocked(ext, "poll.timer.release",
                              (hc->Core->Counters.TmrReleaseCause << 24) |
                                  (ret & 0x00FFFFFFUL));
        }
        XhciControllerLockRelease(ext, oldIrql);
    }
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

/*
 * The thread, created by the start after it has succeeded
 * (rdcu_hcd_pnp.c, after D0 is published and the poller granted), in the
 * PnP manager's start thread. Only on NT, only with the switch on, and
 * only when the poller was opened (a poll delivery, or the watch role under
 * a line in mode 0, which a dead line may move to polling). The routine is
 * taken first where no look is needed: on 64-bit
 * MmGetSystemRoutineAddress; on 32-bit Vista and 7 the timer service of
 * the binding the filter and the start already made, copied here inside
 * the PnP manager's serialisation, so no later filter's look races this
 * read. On 32-bit Windows 2000 and XP the thread looks itself. A routine
 * already known to be absent makes no thread. A creation that fails is
 * counted and the start still succeeds: the controller polls at the tick.
 * On an object reference that fails the handle is kept and the reference
 * retried at the join (hcdSuspDoneCreate's rule). IRQL: PASSIVE_LEVEL. The
 * caller holds no lock; this takes and lets go PollLock and the controller
 * lock (spin locks) in turn, never together, and none across the thread's
 * creation.
 */
VOID HcdTmrCreate(PHCD_CONTROLLER hc)
{
    PHCD_TMR t;
    KIRQL oldIrql;
    RDCU_XHCI_TICK_STATE tick;
    HANDLE handle;
    NTSTATUS status;

    t = &hc->Tmr;
    /* An NT kernel (the platform answer, rdcuplat.h); the routine itself
     * is then looked for below (design record 0025, section 9.4). */
    (VOID)RdcuXhciTickRead(hc->Ctl, &tick);
    if (!RdcuPlatIsNt() || !tick.Enabled) {
        return;
    }
    if (!tick.Eligible) {
        return;
    }
#if defined(_WIN64)
    t->Routine = (HCD_SET_TIMER_RESOLUTION)HcdHlprTimerRoutine(hc, 0);
    hc->Core->Counters.TmrSource = (t->Routine != NULL)
                                 ? XHCI_POLL_TMR_SRC_SYSTEM
                                 : XHCI_POLL_TMR_SRC_NOT_FOUND;
#else
    if (IoIsWdmVersionAvailable(6, 0)) {
        t->Routine = (HCD_SET_TIMER_RESOLUTION)HcdHlprTimerRoutine(hc, 0);
        hc->Core->Counters.TmrSource = (t->Routine != NULL)
                                     ? XHCI_POLL_TMR_SRC_HELPER
                                     : XHCI_POLL_TMR_SRC_NOT_FOUND;
    } else {
        t->Lookable = 1;
    }
#endif
    if (t->Routine == NULL && !t->Lookable) {
        XhciLogNote(&hc->Core->Hc, "poll.timer.source", hc->Core->Counters.TmrSource);
        return;
    }

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    t->Live = 1;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    status = PsCreateSystemThread(&handle, THREAD_ALL_ACCESS, NULL, NULL,
                                  NULL, hcdTmrThread, hc);
    if (!NT_SUCCESS(status)) {
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        t->Live = 0;
        hc->Core->Counters.TmrThread = XHCI_POLL_TMR_THREAD_FAILED;
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        XhciLogNote(&hc->Core->Hc, "poll.timer.thread.failed", (ULONG)status);
        return;
    }
    /* A NULL object type: PsThreadType is a data import (hcdThreadStart). */
    if (NT_SUCCESS(ObReferenceObjectByHandle(handle, THREAD_ALL_ACCESS, NULL,
                                             KernelMode, &t->ThreadObject,
                                             NULL))) {
        (VOID)ZwClose(handle);
    } else {
        t->ThreadObject = NULL;
        t->ThreadHandle = handle;
    }
    t->Created = 1;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Core->Counters.TmrThread = XHCI_POLL_TMR_THREAD_RUNNING;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    XhciLogNote(&hc->Core->Hc, "poll.timer.source", hc->Core->Counters.TmrSource);
}

/*
 * The stop's first step, before the controller thread is joined: TmrStop
 * and the bar, a boundary, the event - so the thread gives a held request
 * back at once and takes none. Waits for nothing. IRQL: PASSIVE_LEVEL.
 * TickStop takes the controller lock briefly, then this takes it to wake
 * the worker; the caller holds no spin lock.
 */
VOID HcdTmrStopEarly(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    RdcuXhciTickStop(hc->Ctl);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Tmr.WorkerStop = 1;
    (VOID)KeSetEvent(&hc->Tmr.Event, IO_NO_INCREMENT, FALSE);
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/*
 * The join: late in the stop, after the devices are dropped (every child
 * D-IRP settled at its unlink), the idle callback hand-off stopped and the
 * completion workers drained, so no power IRP waits behind it; before the
 * release and outside the power gate. By its object, or the kept handle's
 * reference retried until had - never an event, which would leave the
 * thread's last instructions in this image unjoined. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock (it holds the door gate, which no power
 * path takes); this waits with none held, then takes and lets go the
 * controller lock once.
 */
VOID HcdTmrJoin(PHCD_CONTROLLER hc)
{
    PHCD_TMR t;
    LARGE_INTEGER due;
    KIRQL oldIrql;

    t = &hc->Tmr;
    if (!t->Created) {
        return;
    }
    while (t->ThreadHandle != NULL) {
        if (NT_SUCCESS(ObReferenceObjectByHandle(t->ThreadHandle,
                                                 THREAD_ALL_ACCESS, NULL,
                                                 KernelMode, &t->ThreadObject,
                                                 NULL))) {
            (VOID)ZwClose(t->ThreadHandle);
            t->ThreadHandle = NULL;
            break;
        }
        HcdRelativeMs(&due, 10);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    (VOID)KeWaitForSingleObject(t->ThreadObject, Executive, KernelMode,
                                FALSE, NULL);
    ObDereferenceObject(t->ThreadObject);
    t->ThreadObject = NULL;
    t->Created = 0;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    t->Live = 0;
    hc->Core->Counters.TmrThread = XHCI_POLL_TMR_THREAD_JOINED;
    XhciLogNoteLocked(&hc->Core->Hc, "poll.timer.join", hc->Core->Counters.TmrHolds);
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}
