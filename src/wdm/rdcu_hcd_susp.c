/*
 * hcd_susp.c - selective suspend's Windows clients and workers (roadmap-hcd.md task
 * 36.30; design record 14 sections 3, 3.9 and 3.10), and stage B's for
 * SuperSpeed devices (36.38; section 8): the functions' stop, Function
 * Suspend with wake per function, the strict disarm, U3 at a SuperSpeed hub
 * port, the Function Wake notification's latch and its consumers, and the
 * configuration transaction's capability reads.
 *
 * The Windows side owns clients, request slots, cancellation and the
 * completion and idle callback workers. Core work passes read facts and
 * claim slots under the controller lock before publishing the receipt.
 */

#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"

#define HCD_SUSP_MAX_FUNCS RDCU_XHCI_SUSP_MAX_FUNCS

/* The pure core's D-states are DEVICE_POWER_STATE's values (3.9). */
XHCI_C_ASSERT(susp_d0, XHCI_SUSP_D0 == (ULONG)PowerDeviceD0);
XHCI_C_ASSERT(susp_d1, XHCI_SUSP_D1 == (ULONG)PowerDeviceD1);
XHCI_C_ASSERT(susp_d2, XHCI_SUSP_D2 == (ULONG)PowerDeviceD2);
XHCI_C_ASSERT(susp_d3, XHCI_SUSP_D3 == (ULONG)PowerDeviceD3);

/* ------------------------------------------------------------------ */
/* Small services                                                      */
/* ------------------------------------------------------------------ */

/* IRQL: any. Takes no lock; the caller may hold any lock. */
static PHCD_DEVICE_PDO hcdSuspPdo(PDEVICE_OBJECT object)
{
    return (object != NULL) ? (PHCD_DEVICE_PDO)object->DeviceExtension
                            : NULL;
}

/* A PDO's ownership mask (8.3). A composite parent owns no interface: it
 * is no function (task 36.43), and its Function of 0 would otherwise read
 * as an unsplit device's, owning every interface. IRQL: <= DISPATCH_LEVEL
 * (inside controller lock holds too), any lock. */
static ULONG hcdSuspOwn(PHCD_DEVICE_PDO pdo)
{
    if (pdo->Composite) {
        return 0;
    }
    return XhciFuncOwnership(pdo->Function, pdo->InterfaceMask);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* Leg T3's claiming paths (record 15 section 7.2.12). */
#define HCD_SUSP_QEMU_CLAIM_EXECUTOR    1UL
#define HCD_SUSP_QEMU_CLAIM_PDO_CLOSE   2UL
#define HCD_SUSP_QEMU_CLAIM_STALE       3UL
#define HCD_SUSP_QEMU_CLAIM_UNLINK      4UL

/* The claim recorded in the IRP itself as it is claimed - the path in the
 * low byte, the D-state asked in the next - so a later claim of another
 * IRP of the same PDO cannot rewrite what this one's completion reports
 * (38.3). DriverContext[3] of a power IRP the PDO
 * owns is this driver's; the completion workers use [0] to [2]. */
#define HCD_SUSP_QEMU_MARK(irp, pdo, path)                                  \
    ((irp)->Tail.Overlay.DriverContext[3] =                                 \
         (PVOID)(ULONG_PTR)((((pdo)->PwrWanted & 0xFFUL) << 8) | (path)))
#endif

/* A D-IRP the thread claimed, completed SUCCESS (4.2): PoStartNextPowerIrp
 * first, the D0's power state recorded. Every D-IRP completion of the
 * executor's passes comes through here, inline or by a worker; the qemu
 * flavour notes it after IoCompleteRequest returns and before PowerPending
 * drops, from what was saved before the completion (record 15 section
 * 7.2.12, leg T3).
 * IRQL: PASSIVE_LEVEL (a completion worker, or HcdSuspPdoClose's caller). No
 * lock is held on entry and none is taken: the completion runs the client's
 * code. */
static VOID hcdSuspCompletePower(PHCD_DEVICE_PDO pdo, PIRP irp, ULONG d0)
{
    POWER_STATE state;
#if defined(XHCI_FLAVOUR_QEMU)
    PHCD_CONTROLLER hc;
    ULONG note;

    hc = pdo->Controller;
    note = ((pdo->Serial & 0xFFFFUL) << 16) |
           ((ULONG)(ULONG_PTR)irp->Tail.Overlay.DriverContext[3] & 0xFFFFUL);
#endif

    if (d0) {
        pdo->Common.DevicePower = PowerDeviceD0;
        state.DeviceState = PowerDeviceD0;
        (VOID)PoSetPowerState(pdo->Common.Self, DevicePowerState, state);
    }
    PoStartNextPowerIrp(irp);
    irp->IoStatus.Status = STATUS_SUCCESS;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
#if defined(XHCI_FLAVOUR_QEMU)
    if (hc != NULL) {
        XhciLogNote(&hc->Core->Hc, "qemu.susp.done", note);
    }
#endif
    (VOID)InterlockedDecrement((PLONG)&pdo->PowerPending);
}

/* A WAIT_WAKE the thread claimed, completed with `status`.
 * IRQL: PASSIVE_LEVEL (a completion worker, the cancel routine's work item,
 * or the PDO's own dispatch). No lock is held on entry and none is taken:
 * the completion runs the client's code. */
static VOID hcdSuspCompleteWake(PHCD_DEVICE_PDO pdo, PIRP irp,
                                NTSTATUS status)
{
#if defined(_M_AMD64)
    /* The owner that claimed the IRP also owns its dequeued or unused
     * work item. Give it back before completion releases the IRP. */
    HcdWorkFree(irp->Tail.Overlay.DriverContext[3]);
#endif
    PoStartNextPowerIrp(irp);
    irp->IoStatus.Status = status;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    (VOID)InterlockedDecrement((PLONG)&pdo->PowerPending);
}

/*
 * The PDO's power reports, ordered (36.31): a
 * D-IRP's admission with its report, a START's report and the thread's
 * report of a START-driven D0 each run while this flag is owned, so an
 * older D0 report cannot land after a newer Dx's. A test-and-set by
 * InterlockedExchange, polled at 1 ms, rather than a wait on an event,
 * which Windows 98 can end without satisfying (win98-wdm.md).
 * Nothing done while owned blocks but the spin locks. IRQL: PASSIVE_LEVEL.
 */
static VOID hcdSuspReportEnter(PHCD_DEVICE_PDO pdo)
{
    LARGE_INTEGER due;

    while (InterlockedExchange((PLONG)&pdo->PwrReport, 1) != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}

/* IRQL: any (an interlocked store). Takes no lock: it gives up the report
 * flag hcdSuspReportEnter took. */
static VOID hcdSuspReportLeave(PHCD_DEVICE_PDO pdo)
{
    (VOID)InterlockedExchange((PLONG)&pdo->PwrReport, 0);
}

/* The thread wrote PwrState D0 for a START with no D0 IRP (3.9, 3.11):
 * the power manager is told now that the device is powered, unless a newer
 * D-IRP has moved the slot since. Thread only, PASSIVE_LEVEL.
 * IRQL: PASSIVE_LEVEL, the enum thread. Takes and lets go the controller
 * lock for one read; the caller holds no spin lock, since hcdSuspReportEnter waits. */
static VOID hcdSuspReportD0(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    POWER_STATE state;
    KIRQL oldIrql;
    ULONG still;

    hc = pdo->Controller;
    if (hc == NULL) {
        return;
    }
    hcdSuspReportEnter(pdo);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    still = (pdo->PwrState == XHCI_SUSP_D0 &&
             pdo->PwrWanted == XHCI_SUSP_D0 && !pdo->PwrClosed) ? 1UL : 0UL;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    if (still) {
        pdo->Common.DevicePower = PowerDeviceD0;
        state.DeviceState = PowerDeviceD0;
        (VOID)PoSetPowerState(pdo->Common.Self, DevicePowerState, state);
    }
    hcdSuspReportLeave(pdo);
}

/* What one claim took, completed after the hold. */
#define HCD_SUSP_TAKE_DX        1UL
#define HCD_SUSP_TAKE_D0        2UL
#define HCD_SUSP_TAKE_WAKE_OK   3UL
#define HCD_SUSP_TAKE_WAKE_NS   4UL     /* STATUS_NOT_SUPPORTED */
#define HCD_SUSP_TAKE_REPORT    5UL     /* no IRP: a START's D0 reported */

/* IRQL: any <= DISPATCH_LEVEL. Takes no lock and the caller may hold any
 * lock: it fills the caller's own list. */
static VOID hcdSuspTake(PHCD_SUSP_TAKEN t, PHCD_DEVICE_PDO pdo, PIRP irp,
                        ULONG kind)
{
    if (t->Count < 3 * HCD_SUSP_MAX_FUNCS) {
        t->Pdo[t->Count] = pdo;
        t->Irp[t->Count] = irp;
        t->Kind[t->Count] = kind;
        t->Count++;
    }
}

/*
 * The enum thread never completes a power or idle IRP itself (36.35's
 * 98 SE reading: after a remote wake the thread completed the WAIT_WAKE
 * inside its pass, the client's callback asked D0 at once, and the thread
 * never came back to finish the resume - the port left in Resume, the
 * door blocked on the power gate the pass holds). A completion runs the
 * client's code, which may ask for another power IRP and, on Windows 98,
 * wait for it; that IRP needs this very thread. So an IRP the thread (or
 * the power path, holding the gate) claims is completed at PASSIVE_LEVEL
 * by a completion worker, outside every gate and lock: a system thread of
 * the controller's, parked between completions (record 14 section 3.12).
 *
 * Neither the hand-off nor the enum thread creates a thread: the per-IRP
 * thread this replaced was created by the enum thread, and on Windows 98
 * SE its PsCreateSystemThread never returned during the S5 transition
 * (switch 1, a client in D0 asking D3 at shutdown) - "Windows is shutting
 * down" for ever. The start provisions HCD_SUSP_DONE_SPARE workers and a
 * grower while the switch is on, or turns the switch off for that start
 * (HcdSuspDoneStart). A hand-off queues the IRP through its own storage
 * and wakes a parked worker; a worker completes pending IRPs until none
 * is left, then parks. A callback that waits for another IRP holds only
 * its own worker, and the IRP it waits for is completed by another (the
 * first fix, reviewed and revised: a single worker, then the
 * system work queues, could each be held by the callback waiting on
 * them). When an IRP has waited HCD_SUSP_DONE_STALL_MS with no worker
 * parked, the grower - a thread of its own, holding nothing - makes one
 * more; a creation that does not return then blocks the grower alone.
 * There is no ceiling (a ceiling deadlocks a chain one deeper than it):
 * growth needs a pending IRP and no parked worker, so each worker made
 * was wanted by an IRP no worker could take; the pool keeps what it grew
 * until the stop, as resources allow. Workers and the grower leave
 * only at the stop (HcdSuspDoneDrain), which joins each - on NT by the
 * thread object, on 9x by the flag the thread sets last, as the enum and
 * callback threads are joined there. The IRP keeps its PowerPending or
 * IdlePending count until its completion has returned, which the PDO's
 * REMOVE and rundown wait for. NT is given the same pool: its thread
 * creation is not known to block in a transition, but one path serves
 * both.
 */
#define HCD_SUSP_DONE_POWER     1UL     /* a D-IRP; the value its D0 flag */
#define HCD_SUSP_DONE_WAKE      2UL
#define HCD_SUSP_DONE_IDLE      3UL

#define HCD_SUSP_DONE_SPARE     2UL     /* provisioned by the start       */
#define HCD_SUSP_DONE_STALL_MS  500UL
#define HCD_SUSP_DONE_WATCH_MS  100UL   /* the grower's look while stalled */

/* A worker's or the grower's context. */
typedef struct _HCD_SUSP_DONE {
    LIST_ENTRY Link;            /* SuspDoneList (workers), SuspDoneLock  */
    PHCD_CONTROLLER Hc;
    KEVENT Kick;                /* set by whoever unparks or wakes it   */
    ULONG Parked;               /* a worker, under SuspDoneLock         */
    PVOID ThreadObject;         /* NT: referenced; 9x: NULL             */
    HANDLE Handle;              /* NT, while the reference is still owed */
    volatile LONG Exited;       /* set just before PsTerminateSystemThread */
} HCD_SUSP_DONE, *PHCD_SUSP_DONE;

/* The low word of the system time, in 100 ns units. IRQL: any.
 * Takes no lock. */
static ULONG hcdSuspDoneNow(VOID)
{
    LARGE_INTEGER now;

    KeQuerySystemTime(&now);
    return now.LowPart;
}

/* One claimed IRP completed: its kind, value and PDO from the hand-off
 * (DriverContext), read before the completion gives the IRP away.
 * IRQL: PASSIVE_LEVEL, a worker.
 * Takes no lock, and none is held: the completion runs the client's code. */
static VOID hcdSuspDoneComplete(PIRP irp)
{
    PHCD_DEVICE_PDO pdo;
    ULONG_PTR value;
    ULONG kind;

    kind = (ULONG)(ULONG_PTR)irp->Tail.Overlay.DriverContext[0];
    value = (ULONG_PTR)irp->Tail.Overlay.DriverContext[1];
    pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
    irp->Tail.Overlay.DriverContext[0] = NULL;
    irp->Tail.Overlay.DriverContext[1] = NULL;
    irp->Tail.Overlay.DriverContext[2] = NULL;
    switch (kind) {
    case HCD_SUSP_DONE_POWER:
        hcdSuspCompletePower(pdo, irp, (ULONG)value);
        break;
    case HCD_SUSP_DONE_WAKE:
        hcdSuspCompleteWake(pdo, irp, (NTSTATUS)value);
        break;
    default:
        (VOID)HcdCompleteIrp(irp, (NTSTATUS)value, 0);
        (VOID)InterlockedDecrement((PLONG)&pdo->IdlePending);
        break;
    }
}

/* A parked worker unparked and its event set, if there is one. Returns
 * whether there was. SuspDoneLock held.
 * IRQL: DISPATCH_LEVEL (SuspDoneLock's). */
static ULONG hcdSuspDoneKickLocked(PHCD_CONTROLLER hc)
{
    PHCD_SUSP_DONE w;
    PLIST_ENTRY entry;

    if (hc->SuspDoneIdle == 0) {
        return 0;
    }
    for (entry = hc->SuspDoneList.Flink; entry != &hc->SuspDoneList;
         entry = entry->Flink) {
        w = CONTAINING_RECORD(entry, HCD_SUSP_DONE, Link);
        if (w->Parked) {
            w->Parked = 0;
            hc->SuspDoneIdle--;
            (VOID)KeSetEvent(&w->Kick, IO_NO_INCREMENT, FALSE);
            return 1;
        }
    }
    return 0;
}

/* The flag set last and the thread gone; on 98 SE and ME, where the join
 * knows the thread by the flag alone, set from outside the image (record
 * 15 section 4.5.22); wherever the creation took no reference of the
 * thread's object, an answer not NT, unsure as well (design record 0025,
 * sections 9.3 and 9.4). IRQL: PASSIVE_LEVEL.
 * Takes no lock; none is held. */
static VOID hcdSuspDoneExit(PHCD_SUSP_DONE w)
{
#if defined(_M_IX86)
    if (!RdcuPlatIsNt()) {
        HcdThreadEnd9x(HCD_END9X_WORKER, NULL, (PLONG)&w->Exited);
    }
#endif
    (VOID)InterlockedExchange((PLONG)&w->Exited, 1);
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

/*
 * A worker: every pending IRP completed, one after another, then parked
 * until unparked; once the stop has asked and none is pending, gone. A
 * wake not from an unpark (Parked still set) unparks itself, so the count
 * stays true whatever ended the wait. IRQL: PASSIVE_LEVEL (a system
 * thread).
 * Takes and lets go SuspDoneLock; none is held across a completion or the
 * wait.
 */
static VOID NTAPI hcdSuspDoneThread(PVOID context)
{
    PHCD_SUSP_DONE w;
    PHCD_CONTROLLER hc;
    PLIST_ENTRY entry;
    KIRQL oldIrql;

    w = (PHCD_SUSP_DONE)context;
    hc = w->Hc;
    for (;;) {
        KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
        if (w->Parked) {
            w->Parked = 0;
            hc->SuspDoneIdle--;
        }
        if (!IsListEmpty(&hc->SuspDonePending)) {
            entry = RemoveHeadList(&hc->SuspDonePending);
            KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
            hcdSuspDoneComplete(
                CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry));
            continue;
        }
        if (hc->SuspDoneStop) {
            KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
            break;
        }
        w->Parked = 1;
        hc->SuspDoneIdle++;
        KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
        (VOID)KeWaitForSingleObject(&w->Kick, Executive, KernelMode, FALSE,
                                    NULL);
    }
    hcdSuspDoneExit(w);
}

/* A context zeroed, for a worker or the grower. IRQL: PASSIVE_LEVEL.
 * Takes no lock; the caller holds no spin lock. */
static PHCD_SUSP_DONE hcdSuspDoneAlloc(PHCD_CONTROLLER hc)
{
    PHCD_SUSP_DONE w;
    PUCHAR p;
    ULONG i;

    w = (PHCD_SUSP_DONE)HcdPoolAlloc(sizeof(HCD_SUSP_DONE));
    if (w == NULL) {
        return NULL;
    }
    p = (PUCHAR)w;
    for (i = 0; i < sizeof(HCD_SUSP_DONE); i++) {
        p[i] = 0;
    }
    w->Hc = hc;
    KeInitializeEvent(&w->Kick, SynchronizationEvent, FALSE);
    return w;
}

/* `w`'s thread created; on NT its object referenced, or the handle kept
 * and the reference retried at the join. IRQL: PASSIVE_LEVEL, a system
 * thread.
 * Takes no lock; the caller holds no spin lock. */
static NTSTATUS hcdSuspDoneCreate(PHCD_SUSP_DONE w, PKSTART_ROUTINE routine)
{
    HANDLE handle;
    NTSTATUS status;

    status = PsCreateSystemThread(&handle, THREAD_ALL_ACCESS, NULL, NULL,
                                  NULL, routine, w);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    if (RdcuPlatIsNt()) {
        if (NT_SUCCESS(ObReferenceObjectByHandle(handle, THREAD_ALL_ACCESS,
                                                 NULL, KernelMode,
                                                 &w->ThreadObject, NULL))) {
            (VOID)ZwClose(handle);
        } else {
            w->ThreadObject = NULL;
            w->Handle = handle;
        }
    } else {
        (VOID)ZwClose(handle);
    }
    return STATUS_SUCCESS;
}

/*
 * One worker made and put on the list - on the list, counted and not
 * parked, before its thread exists, so the thread finds itself there; a
 * thread not had takes it off again. Returns whether it was made. IRQL:
 * PASSIVE_LEVEL, the start, the grower or the stop - never the enum
 * thread and never a hand-off. None is made once the shutdown's hand-back
 * has barred growth (design record 0060, section 18.2): the bar is read in
 * the hold that counts the creation, so HcdSuspDoneShutBar either sees it
 * under way or this sees the bar.
 * Takes and lets go SuspDoneLock; the caller holds no spin lock.
 */
static ULONG hcdSuspDoneNew(PHCD_CONTROLLER hc)
{
    PHCD_SUSP_DONE w;
    KIRQL oldIrql;
    NTSTATUS status;

    w = hcdSuspDoneAlloc(hc);
    if (w == NULL) {
        return 0;
    }
    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
    if (hc->SuspGrowBarred) {
        KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
        HcdPoolFree(w);
        return 0;
    }
    InsertTailList(&hc->SuspDoneList, &w->Link);
    hc->SuspDoneCount++;
    hc->SuspDoneCreating++;
    KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
    status = hcdSuspDoneCreate(w, hcdSuspDoneThread);
    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
    hc->SuspDoneCreating--;
    KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
    if (!NT_SUCCESS(status)) {
        KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
        RemoveEntryList(&w->Link);
        hc->SuspDoneCount--;
        KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
        HcdPoolFree(w);
        XHCI_DBG_VALUE("hcd: completion worker not had, status",
                       (ULONG)status);
        return 0;
    }
    return 1;
}

/*
 * Whether the shutdown's hand-back may stop the controller (design record
 * 0060, section 18.2; question 1751): a stop drains this pool, and a drain
 * that needs a worker made, or joins a grower still making one, may wait
 * for a PsCreateSystemThread that does not return during the S5
 * transition on Windows 98 SE (the comment above). So, in one hold of the
 * pool's lock: a pool never started, or one with no claimed IRP waiting
 * and no creation under way, answers 1 and is barred from growing from
 * then (hcdSuspDoneNew), so that its drain makes no thread and its grower,
 * idle, leaves at its word; one with an IRP waiting or a creation under
 * way answers 0 and is left as it is. The bar lasts until the next start.
 * IRQL: PASSIVE_LEVEL (hcd_power.c, hcdShutWhy, inside the power gate).
 * Takes and lets go SuspDoneLock; the caller holds no spin lock.
 */
ULONG HcdSuspDoneShutBar(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    ULONG idle;

    if (hc->SuspDoneList.Flink == NULL) {
        return 1;               /* never initialized: no start ran */
    }
    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
    idle = (IsListEmpty(&hc->SuspDonePending) && hc->SuspDoneCreating == 0)
               ? 1UL
               : 0UL;
    if (idle) {
        hc->SuspGrowBarred = 1;
    }
    KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
    return idle;
}

/*
 * One thread joined and its context freed: NT by its thread object; 9x by
 * its flag, which the thread sets by a call chained into
 * PsTerminateSystemThread (HcdThreadEnd9x), so that it proves the thread
 * has left the image as well as the context's last use. Until record 15
 * section 4.5.22 the flag was set with an ordinary call and a 10 ms grace
 * followed it here, no proof. IRQL: PASSIVE_LEVEL, the stop.
 * Takes no lock; the caller holds no spin lock (it waits).
 */
static VOID hcdSuspDoneJoin(PHCD_SUSP_DONE w)
{
    LARGE_INTEGER due;

    /* NT, the reference still owed: retried until had - never the 9x flag
     * on NT. */
    while (w->Handle != NULL) {
        if (NT_SUCCESS(ObReferenceObjectByHandle(w->Handle, THREAD_ALL_ACCESS,
                                                 NULL, KernelMode,
                                                 &w->ThreadObject, NULL))) {
            (VOID)ZwClose(w->Handle);
            w->Handle = NULL;
            break;
        }
        HcdRelativeMs(&due, 10);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    if (w->ThreadObject != NULL) {
        (VOID)KeWaitForSingleObject(w->ThreadObject, Executive, KernelMode,
                                    FALSE, NULL);
        ObDereferenceObject(w->ThreadObject);
    } else {
        while (w->Exited == 0) {
            HcdRelativeMs(&due, 1);
            (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
        }
    }
    HcdPoolFree(w);
}

/*
 * The growth rule: one worker more when an IRP is pending with no worker
 * parked and that has lasted HCD_SUSP_DONE_STALL_MS - every worker held,
 * as by a callback waiting for another of this pool's IRPs - or at once
 * with no worker at all. Returns whether a stall is being watched (the
 * grower looks again soon). The system time's low word: a clock jump can
 * make a growth early, which costs a parked thread. IRQL: PASSIVE_LEVEL,
 * the grower or the stop. Takes SuspDoneLock and lets it go around each
 * read; the caller holds no spin lock (hcdSuspDoneNew makes a thread).
 */
static ULONG hcdSuspDoneGrowStep(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    ULONG now;
    ULONG count;

    now = hcdSuspDoneNow();
    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
    if (IsListEmpty(&hc->SuspDonePending) || hc->SuspDoneIdle != 0) {
        hc->SuspDoneStalled = 0;
        KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
        return 0;
    }
    if (hc->SuspDoneCount != 0) {
        if (!hc->SuspDoneStalled) {
            hc->SuspDoneStalled = 1;
            hc->SuspDoneStallSince = now;
            KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
            return 1;
        }
        if (now - hc->SuspDoneStallSince <
            HCD_SUSP_DONE_STALL_MS * 10000UL) {
            KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
            return 1;
        }
    }
    hc->SuspDoneStalled = 0;
    KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
    if (hcdSuspDoneNew(hc)) {
        KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
        count = hc->SuspDoneCount;
        KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
        XhciSuspNote(hc->Core, "susp.done.grow", count);
    }
    return 1;
}

/*
 * The grower: the growth rule applied when woken (a hand-off found no
 * worker parked) and every HCD_SUSP_DONE_WATCH_MS while a stall is
 * watched; gone at the stop's word. It holds no lock, gate or IRP, so a
 * creation that does not return blocks nothing but itself. IRQL:
 * PASSIVE_LEVEL (a system thread).
 */
static VOID NTAPI hcdSuspGrowThread(PVOID context)
{
    PHCD_SUSP_DONE g;
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    ULONG watch;

    g = (PHCD_SUSP_DONE)context;
    hc = g->Hc;
    for (;;) {
        if (hc->SuspGrowStop) {
            break;
        }
        watch = hcdSuspDoneGrowStep(hc);
        if (watch) {
            HcdRelativeMs(&due, HCD_SUSP_DONE_WATCH_MS);
            (VOID)KeWaitForSingleObject(&g->Kick, Executive, KernelMode,
                                        FALSE, &due);
        } else {
            (VOID)KeWaitForSingleObject(&g->Kick, Executive, KernelMode,
                                        FALSE, NULL);
        }
    }
    hcdSuspDoneExit(g);
}

/*
 * A claimed IRP handed over for completion: queued on the controller's
 * pending list through its own storage (Tail.Overlay.ListEntry; the kind,
 * value and PDO in DriverContext), so the hand-off itself needs nothing
 * and cannot fail, and a parked worker unparked. With none parked the
 * grower is woken to watch for the stall: a busy worker takes the IRP when
 * its completion returns. IRQL: <= DISPATCH_LEVEL.
 * Takes and lets go SuspDoneLock; the callers hold no spin lock.
 */
static VOID hcdSuspDefer(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo, PIRP irp,
                         ULONG kind, ULONG_PTR value)
{
    KIRQL oldIrql;

    irp->Tail.Overlay.DriverContext[0] = (PVOID)(ULONG_PTR)kind;
    irp->Tail.Overlay.DriverContext[1] = (PVOID)value;
    irp->Tail.Overlay.DriverContext[2] = pdo;
    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
    InsertTailList(&hc->SuspDonePending, &irp->Tail.Overlay.ListEntry);
    if (!hcdSuspDoneKickLocked(hc) && hc->SuspGrower != NULL) {
        (VOID)KeSetEvent(&hc->SuspGrower->Kick, IO_NO_INCREMENT, FALSE);
    }
    KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
}

/* The thread's claims, deferred (a START's report, no IRP, made here).
 * IRQL: PASSIVE_LEVEL, the enum thread or the power path (a START's report
 * waits). Takes no lock itself; the caller holds no spin lock (hcdSuspDefer takes
 * SuspDoneLock, hcdSuspReportD0 the controller lock). */
static VOID hcdSuspFinishT(PHCD_CONTROLLER hc, PHCD_SUSP_TAKEN t)
{
    ULONG i;

    for (i = 0; i < t->Count; i++) {
        switch (t->Kind[i]) {
        case HCD_SUSP_TAKE_DX:
        case HCD_SUSP_TAKE_D0:
            hcdSuspDefer(hc, t->Pdo[i], t->Irp[i], HCD_SUSP_DONE_POWER,
                         (t->Kind[i] == HCD_SUSP_TAKE_D0) ? 1 : 0);
            break;
        case HCD_SUSP_TAKE_WAKE_OK:
            hcdSuspDefer(hc, t->Pdo[i], t->Irp[i], HCD_SUSP_DONE_WAKE,
                         (ULONG_PTR)STATUS_SUCCESS);
            break;
        case HCD_SUSP_TAKE_REPORT:
            hcdSuspReportD0(t->Pdo[i]);
            break;
        default:
            hcdSuspDefer(hc, t->Pdo[i], t->Irp[i], HCD_SUSP_DONE_WAKE,
                         (ULONG_PTR)STATUS_NOT_SUPPORTED);
            break;
        }
    }
    t->Count = 0;
}

/*
 * The WAIT_WAKEs of the device's PDOs claimed by 4.2's handshake: with
 * `watermark` (a wake event) those stamped before it whose function is D1
 * or D2, each given WokeHold (3.9), to complete SUCCESS; without (a STALL's
 * refusal), all of them, to complete NOT_SUPPORTED. A cancel routine
 * already running keeps its IRP. Returns how many were claimed.
 * Controller lock held.
 * IRQL: DISPATCH_LEVEL (the controller lock's).
 */
static ULONG hcdSuspClaimWakes(PHCD_USB_DEVICE dev, ULONG useMark,
                               ULONG watermark, PHCD_SUSP_TAKEN t)
{
    PHCD_DEVICE_PDO pdo;
    PIRP irp;
    ULONG claimed;

    claimed = 0;
    for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL; pdo = pdo->Sibling) {
        irp = pdo->WaitWakeIrp;
        if (irp == NULL) {
            continue;
        }
        if (useMark &&
            !XhciSuspWakeClaims(pdo->WakeStamp, watermark, pdo->PwrState)) {
            continue;
        }
        if (!XhciSuspClaim(1, IoSetCancelRoutine(irp, NULL) != NULL)) {
            continue;
        }
        pdo->WaitWakeIrp = NULL;
        if (useMark) {
            pdo->WokeHold = 1;
        }
        hcdSuspTake(t, pdo, irp,
                    useMark ? HCD_SUSP_TAKE_WAKE_OK : HCD_SUSP_TAKE_WAKE_NS);
        claimed++;
    }
    return claimed;
}

/* ------------------------------------------------------------------ */
/* The idle notification's settlements (36.32; sections 6.4, 6.5)      */
/* ------------------------------------------------------------------ */

#ifndef STATUS_POWER_STATE_INVALID
#define STATUS_POWER_STATE_INVALID ((NTSTATUS)0xC00002D3L)
#endif

/* What one hold settled of the idle notification, completed after it: an
 * IRP with its status, or (Irp NULL) a callback-queue entry's IdlePending
 * reference let go. One device's chain at most: an IRP and an entry per
 * PDO, and the claim's or the return's own. */


/* IRQL: any <= DISPATCH_LEVEL. Takes no lock and the caller may hold any
 * lock: it fills the caller's own list (the idle cancel path's at
 * DISPATCH_LEVEL too). */
static VOID hcdSuspITake(PHCD_SUSP_ITAKEN t, PHCD_DEVICE_PDO pdo, PIRP irp,
                         NTSTATUS status)
{
    if (t->Count < HCD_SUSP_ITAKE_MAX) {
        t->Pdo[t->Count] = pdo;
        t->Irp[t->Count] = irp;
        t->Status[t->Count] = status;
        t->Count++;
    }
}

/* Each taken idle IRP completed and its IdlePending reference dropped,
 * then each entry's: the reference is the PDO's last touch here (4.2's
 * lifetime counts). Not under any lock: a completion can re-enter the
 * bus. IRQL: <= DISPATCH_LEVEL (an idle IRP is no power IRP). */
static VOID hcdSuspIFinish(PHCD_SUSP_ITAKEN t)
{
    ULONG i;

    for (i = 0; i < t->Count; i++) {
        if (t->Irp[i] != NULL) {
            (VOID)HcdCompleteIrp(t->Irp[i], t->Status[i], 0);
        }
        (VOID)InterlockedDecrement((PLONG)&t->Pdo[i]->IdlePending);
    }
    t->Count = 0;
}

/* The thread's idle settlements, deferred as hcdSuspFinishT's; an entry's
 * reference is let go here (its IRP keeps its own until completed).
 * IRQL: <= DISPATCH_LEVEL (hcdSuspDefer's; its callers run at
 * PASSIVE_LEVEL). Takes no lock itself; the caller holds no spin lock (hcdSuspDefer
 * takes SuspDoneLock). */
static VOID hcdSuspIFinishT(PHCD_CONTROLLER hc, PHCD_SUSP_ITAKEN t)
{
    ULONG i;

    for (i = 0; i < t->Count; i++) {
        if (t->Irp[i] != NULL) {
            hcdSuspDefer(hc, t->Pdo[i], t->Irp[i], HCD_SUSP_DONE_IDLE,
                         (ULONG_PTR)t->Status[i]);
        } else {
            (VOID)InterlockedDecrement((PLONG)&t->Pdo[i]->IdlePending);
        }
    }
    t->Count = 0;
}

/* IRQL: any. Takes no lock and the caller may hold any lock (a pure
 * mapping). */
static NTSTATUS hcdSuspIdleStatus(ULONG st)
{
    switch (st) {
    case XHCI_SUSP_ST_SUCCESS:
        return STATUS_SUCCESS;
    case XHCI_SUSP_ST_POWER_INVALID:
        return STATUS_POWER_STATE_INVALID;
    default:
        break;
    }
    return STATUS_CANCELLED;
}

/*
 * One settlement trigger (6.5, XHCI_SUSP_SET_*) reaching the PDO's idle
 * IRP: claimed by 4.2's handshake and taken with its status, or - its
 * callback running - owed to the callback's return, the strongest trigger
 * kept (the table's order). A cancel routine already running keeps the
 * IRP. Controller lock held. IRQL: DISPATCH_LEVEL (the lock's; the idle
 * cancel path reaches it too); PASSIVE_LEVEL with no lock in the one call
 * from hcdSuspSlotCloseLocked's released-controller branch.
 */
static VOID hcdSuspIdleTriggerLocked(PHCD_DEVICE_PDO pdo, ULONG trigger,
                                     PHCD_SUSP_ITAKEN t)
{
    PIRP irp;
    ULONG st;

    irp = pdo->IdleSlot;
    if (irp == NULL) {
        return;
    }
    st = XhciSuspIdleSettle(trigger, pdo->IdleState, pdo->PwrState);
    if (st == XHCI_SUSP_ST_NONE) {
        return;
    }
    if (st == XHCI_SUSP_ST_PENDING) {
        if (pdo->IdleOwed == 0 || trigger < pdo->IdleOwed) {
            pdo->IdleOwed = trigger;
        }
        return;
    }
    if (!XhciSuspClaim(1, IoSetCancelRoutine(irp, NULL) != NULL)) {
        return;
    }
    pdo->IdleSlot = NULL;
    pdo->IdleState = XHCI_SUSP_IDLE_NONE;
    hcdSuspITake(t, pdo, irp, hcdSuspIdleStatus(st));
}

/*
 * The episode ends (6.5): no further callback of its batch runs - every
 * PDO's IdleBatchCur moves to 0, so a queued entry is skipped at its claim
 * - and, the link ACTIVE, the sixth trigger settles every RETURNED sibling
 * in D1 or D2. While a callback of the device runs, that settlement is its
 * return's (hcdSuspCbReturned), "after every RUNNING callback of the batch
 * has returned". The device's chain stable: the thread, or PdoListLock.
 * Controller lock held. IRQL: DISPATCH_LEVEL (the lock's; the idle
 * cancel path reaches it too).
 */
static VOID hcdSuspIdleEndLocked(PHCD_USB_DEVICE dev, PHCD_SUSP_ITAKEN t)
{
    PHCD_DEVICE_PDO pdo;
    ULONG running;

    running = 0;
    for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL; pdo = pdo->Sibling) {
        pdo->IdleBatchCur = 0;
        if (pdo->IdleState == XHCI_SUSP_IDLE_RUNNING) {
            running = 1;
        }
    }
    if (running || dev->Susp.State != XHCI_SUSP_ACTIVE) {
        return;
    }
    for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL; pdo = pdo->Sibling) {
        hcdSuspIdleTriggerLocked(pdo, XHCI_SUSP_SET_EPISODE, t);
    }
}

/* A PDO's PwrState written D0 from a Dx (6.5's fifth trigger, "having been
 * Dx, reaches D0 at ACTIVE"): its idle IRP settled SUCCESS, and its own D0
 * ends the episode. The chain stable; controller lock held.
 * IRQL: DISPATCH_LEVEL (the controller lock's). */
static VOID hcdSuspIdleOwnD0Locked(PHCD_USB_DEVICE dev, PHCD_DEVICE_PDO pdo,
                                   PHCD_SUSP_ITAKEN t)
{
    hcdSuspIdleTriggerLocked(pdo, XHCI_SUSP_SET_D0, t);
    if (dev != NULL && XhciSuspEpisodeEnds(XHCI_SUSP_EPI_OWN_D0)) {
        hcdSuspIdleEndLocked(dev, t);
    }
}

/*
 * A PDO's own queued entry taken off the callback queue (teardown's (d),
 * the unlink), its reference to be let go after the hold; the batch left.
 * Controller lock held.
 * IRQL: DISPATCH_LEVEL (the controller lock's); PASSIVE_LEVEL with no lock
 * in the one call from hcdSuspSlotCloseLocked's released-controller branch.
 */
static ULONG hcdSuspIdleDetachLocked(PHCD_DEVICE_PDO pdo)
{
    pdo->IdleBatchCur = 0;
    if (!pdo->IdleQueued) {
        return 0;
    }
    RemoveEntryList(&pdo->IdleEntry);
    pdo->IdleQueued = 0;
    pdo->IdleEntryOwned = 0;
    return 1;
}

/*
 * A batch (6.2): every started function PDO of the device holds an idle
 * IRP in HELD with PwrState D0, the link ACTIVE, every PDO in S0, the
 * controller up and its callback thread running. Each such PDO is queued
 * QUEUED with the new batch number, the epoch and an IdlePending reference
 * for its entry. Returns whether one was formed (the caller wakes the
 * callback thread). Thread only, controller lock held.
 * IRQL: DISPATCH_LEVEL (the controller lock's).
 */
static ULONG hcdSuspIdleBatchLocked(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    PXHCI_SUSP_IDLE_FUNC f;
    PHCD_DEVICE_PDO pdo;
    ULONG s0;
    ULONG n;

    if (hc->SuspCb == NULL || hc->Core->PowerDown) {
        return 0;
    }
    f = hc->Core->SuspIdle;
    s0 = 1;
    n = 0;
    for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL && n < HCD_SUSP_MAX_FUNCS;
         pdo = pdo->Sibling) {
        if (pdo->Composite) {
            continue;
        }
        f[n].Started = pdo->PwrStarted;
        f[n].Closed = pdo->PwrClosed;
        f[n].IdleState = pdo->IdleState;
        f[n].PwrState = pdo->PwrState;
        if (pdo->Common.SystemPower != PowerSystemWorking) {
            s0 = 0;
        }
        n++;
    }
    if (!XhciSuspIdleBatchReady(f, n, dev->Susp.State, s0)) {
        return 0;
    }
    dev->IdleBatch++;
    if (dev->IdleBatch == 0) {
        dev->IdleBatch = 1;
    }
    for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL; pdo = pdo->Sibling) {
        if (pdo->Composite || !pdo->PwrStarted || pdo->PwrClosed) {
            continue;
        }
        pdo->IdleState = XHCI_SUSP_IDLE_QUEUED;
        pdo->IdleBatchCur = dev->IdleBatch;
        pdo->IdleEntryBatch = dev->IdleBatch;
        pdo->IdleEntryEpoch = hc->Core->PowerEpoch;
        pdo->IdleQueued = 1;
        pdo->IdleEntryOwned = 1;
        (VOID)InterlockedIncrement((PLONG)&pdo->IdlePending);
        InsertTailList(&hc->IdleQueue, &pdo->IdleEntry);
    }
    hc->Core->Counters.IdleBatches++;
    return 1;
}

/*
 * The callback thread's context (4.4): its own nonpaged allocation, apart
 * from the controller extension, so a thread that teardown abandoned in a
 * callback never reaches the controller again. Phase changes only by a
 * compare-and-move under the context's own spin lock (no compare-exchange
 * import is admitted; a spin lock gives the same single winner). Hc is
 * read only in a phase the thread won (CLAIMING, RETURNING). The running
 * callback's PDO, IRP, batch and the callback itself are the thread's. An
 * abandoned context goes on a driver-wide list that the unload waits out.
 */
typedef VOID (NTAPI *HCD_SUSP_IDLE_CALLBACK)(PVOID context);

typedef struct _HCD_SUSP_CB {
    KSPIN_LOCK Lock;
    ULONG Phase;                /* XHCI_SUSP_PH_*, under Lock            */
    PHCD_CONTROLLER Hc;
    KEVENT Wake;                /* synchronization: work, or EXITING     */
    KEVENT Exited;              /* notification: the thread leaves       */
    volatile LONG ExitFlag;     /* set just before PsTerminateSystemThread:
                                 * what a 9x join polls, since a wait there
                                 * may return unsatisfied (win98-wdm.md)  */
    PVOID ThreadObject;         /* NT: referenced; 9x: NULL (Exited)     */
    PHCD_DEVICE_PDO Pdo;
    PIRP Irp;
    ULONG Batch;
    HCD_SUSP_IDLE_CALLBACK Callback;
    PVOID Context;
    struct _HCD_SUSP_CB *Next;  /* the abandoned list                    */
} HCD_SUSP_CB, *PHCD_SUSP_CB;

/* The callback thread woken: a batch queued. IRQL: <= DISPATCH_LEVEL.
 * Takes no lock. */
static VOID hcdSuspCbKick(PHCD_CONTROLLER hc)
{
    if (hc->SuspCb != NULL) {
        (VOID)KeSetEvent(&hc->SuspCb->Wake, IO_NO_INCREMENT, FALSE);
    }
}

/* ------------------------------------------------------------------ */
/* The gate and the restart (3.2)                                      */
/* ------------------------------------------------------------------ */

/* IRQL: DISPATCH_LEVEL, controller lock held; takes no lock. */
RDCU_BOOL RdcuSvcXhciSuspRead(RDCU_HOST *host, RDCU_DEV *handle,
                             RDCU_XHCI_SUSP_FACTS *out)
{
    PHCD_USB_DEVICE dev;
    PHCD_DEVICE_PDO pdo;
    RDCU_XHCI_SUSP_FUNCTION *f;

    (void)host;
    out->Count = 0;
    out->Present = 0;
    if (out->Size != sizeof(*out) || out->Version != RDCU_XHCI_SUSP_VERSION) {
        return RDCU_FALSE;
    }
    dev = RdcuXhciDev(handle);
    pdo = hcdSuspPdo(HcdDevicePdoOf(dev));
    if (pdo == NULL) {
        return RDCU_FALSE;
    }
    out->Group = pdo->Group;
    out->Generation = pdo->Generation;
    out->ClientHub = pdo->Hub;
    switch (pdo->SpeedClass) {
    case XHCI_SPEED_SUPER: out->SpeedClass = RDCU_SPEED_SUPER; break;
    case XHCI_SPEED_HIGH:  out->SpeedClass = RDCU_SPEED_HIGH; break;
    case XHCI_SPEED_FULL:  out->SpeedClass = RDCU_SPEED_FULL; break;
    case XHCI_SPEED_LOW:   out->SpeedClass = RDCU_SPEED_LOW; break;
    default:              return RDCU_FALSE;
    }
    for (; pdo != NULL; pdo = pdo->Sibling) {
        if (pdo->Composite) {
            continue;
        }
        if (out->Count == RDCU_XHCI_SUSP_MAX_FUNCS) {
            out->Count = 0;
            return RDCU_FALSE;
        }
        f = &out->Functions[out->Count++];
        f->Size = sizeof(*f);
        f->Version = RDCU_XHCI_SUSP_VERSION;
        f->Id = pdo->Serial;
        f->Sequence = pdo->PwrSeq;
        f->State = pdo->PwrState - XHCI_SUSP_D0;
        f->Wanted = pdo->PwrWanted - XHCI_SUSP_D0;
        f->SleepPending = pdo->PwrIrp != NULL && pdo->PwrWanted != XHCI_SUSP_D0;
        f->ActivePending = pdo->PwrIrp != NULL && pdo->PwrWanted == XHCI_SUSP_D0;
        f->SleepEpoch = pdo->PwrDxEpoch;
        f->WakeRequested = pdo->WaitWakeIrp != NULL;
        f->Closed = pdo->PwrClosed;
        f->WokeHold = pdo->WokeHold;
        f->InterfaceMask = hcdSuspOwn(pdo);
        f->ArmedMask = pdo->FwArmed;
        f->ArmNow = pdo->ArmNow;
    }
    out->Present = out->Count != 0;
    return out->Present;
}

/* IRQL: DISPATCH_LEVEL, controller lock held. Takes no other lock.
 * Report-only entries stay on the serialized presentation sequence. */
static VOID hcdSuspApply(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                          PHCD_DEVICE_PDO pdo,
                          const RDCU_XHCI_SUSP_FUNCTION_ACTION *f,
                          HCD_SUSP_BATCH *batch)
{
    pdo->WokeHold = f->WokeHold;
    pdo->ArmNow = f->ArmNow;
    if (f->ToActive) {
        if (pdo->PwrState != XHCI_SUSP_D0) {
            hcdSuspIdleOwnD0Locked(dev, pdo, &batch->Idle);
        }
        pdo->PwrState = XHCI_SUSP_D0;
        if (!f->CompleteActive) {
            hcdSuspTake(&batch->Taken, pdo, NULL, HCD_SUSP_TAKE_REPORT);
        }
    }
#if defined(XHCI_FLAVOUR_QEMU)
    if (hc->Core->QemuSuspHoldDx && f->CompleteSleep &&
        !f->CompleteActive && pdo->PwrIrp != NULL) {
        if (!pdo->QemuHoldNoted) {
            pdo->QemuHoldNoted = 1;
            XhciLogNoteLocked(&hc->Core->Hc, "qemu.susp.hold",
                              ((pdo->Serial & 0xFFFFUL) << 16) |
                                  (pdo->PwrWanted & 0xFFUL));
        }
        return;
    }
#else
    (void)hc;
#endif
    if ((f->CompleteSleep || f->CompleteActive) && pdo->PwrIrp != NULL) {
#if defined(XHCI_FLAVOUR_QEMU)
        HCD_SUSP_QEMU_MARK(pdo->PwrIrp, pdo, HCD_SUSP_QEMU_CLAIM_EXECUTOR);
#endif
        hcdSuspTake(&batch->Taken, pdo, pdo->PwrIrp,
                    f->CompleteActive ? HCD_SUSP_TAKE_D0 : HCD_SUSP_TAKE_DX);
        pdo->PwrIrp = NULL;
    }
}

/* IRQL: DISPATCH_LEVEL, controller lock held. Takes no other lock. */
static ULONG hcdSuspCapabilityChanged(PHCD_USB_DEVICE dev, ULONG capable,
                                      PHCD_SUSP_TAKEN taken)
{
    PHCD_DEVICE_PDO pdo;
    PIRP irp;
    ULONG claimed;

    claimed = 0;
    for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL; pdo = pdo->Sibling) {
        irp = pdo->WaitWakeIrp;
        if (irp == NULL || (capable & hcdSuspOwn(pdo)) != 0) {
            continue;
        }
        if (!XhciSuspClaim(1, IoSetCancelRoutine(irp, NULL) != NULL)) {
            continue;
        }
        pdo->WaitWakeIrp = NULL;
        hcdSuspTake(taken, pdo, irp, HCD_SUSP_TAKE_WAKE_NS);
        claimed++;
    }
    return claimed;
}

/* IRQL: DISPATCH_LEVEL, controller lock held. Takes no other lock.
 * The chain is stable for the serialized work pass. Match its clients
 * before touching slots, including when a prior EP0 request had to wait. */
static VOID hcdSuspCommitFunctions(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                                   const RDCU_XHCI_SUSP_ACTION *action,
                                   RDCU_XHCI_SUSP_RECEIPT *receipt,
                                   HCD_SUSP_BATCH *batch)
{
    const RDCU_XHCI_SUSP_FUNCTION_ACTION *f;
    PHCD_DEVICE_PDO pdo;
    ULONG i;

    for (i = 0; i < action->Count; i++) {
        f = &action->Functions[i];
        for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL;
             pdo = pdo->Sibling) {
            if (!pdo->Composite && pdo->Serial == f->Id) {
                break;
            }
        }
        if (f->Size != sizeof(*f) || f->Version != RDCU_XHCI_SUSP_VERSION ||
            pdo == NULL) {
            receipt->Retry = 1;
            continue;
        }
        if (action->Kind == RDCU_XHCI_SUSP_ACK_ARMED) {
            pdo->FwArmed = (pdo->FwArmed | f->ArmedSet) & ~f->ArmedClear;
        } else if (pdo->PwrSeq == f->Sequence) {
            hcdSuspApply(hc, dev, pdo, f, batch);
        } else {
            receipt->Retry = 1;
        }
    }
}

/* IRQL: DISPATCH_LEVEL, controller lock held; takes no other lock.
 * The powered work pass owns the one reserved completion batch until
 * publication. The stop drains its hold before releasing worker storage. */
void RdcuSvcXhciSuspCommit(RDCU_HOST *host, RDCU_DEV *handle,
                          const RDCU_XHCI_SUSP_ACTION *in,
                          RDCU_XHCI_SUSP_RECEIPT *out)
{
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    HCD_SUSP_BATCH *batch;

    out->ClaimedWake = 0;
    if (in->Size != sizeof(*in) || in->Version != RDCU_XHCI_SUSP_VERSION ||
        in->Count > RDCU_XHCI_SUSP_MAX_FUNCS ||
        out->Size != sizeof(*out) || out->Version != RDCU_XHCI_SUSP_VERSION) {
        return;
    }
    hc = (PHCD_CONTROLLER)host;
    dev = RdcuXhciDev(handle);
    batch = &hc->SuspBatch;
    if (out->Batch == NULL) {
        batch->Taken.Count = 0;
        batch->Idle.Count = 0;
    }
    switch (in->Kind) {
    case RDCU_XHCI_SUSP_APPLY_DECISION:
    case RDCU_XHCI_SUSP_ACK_ARMED:
        hcdSuspCommitFunctions(hc, dev, in, out, batch);
        break;
    case RDCU_XHCI_SUSP_CLAIM_WAKE_MARKED:
        out->ClaimedWake = hcdSuspClaimWakes(dev, 1, in->WakeWatermark,
                                            &batch->Taken);
        break;
    case RDCU_XHCI_SUSP_CLAIM_WAKE_UNSUPPORTED:
        out->ClaimedWake = hcdSuspClaimWakes(dev, 0, 0, &batch->Taken);
        break;
    case RDCU_XHCI_SUSP_END_IDLE_EPISODE:
        hcdSuspIdleEndLocked(dev, &batch->Idle);
        break;
    case RDCU_XHCI_SUSP_TRY_IDLE_BATCH:
        out->BatchReady = hcdSuspIdleBatchLocked(hc, dev);
        break;
    case RDCU_XHCI_SUSP_CAPABILITY_CHANGED:
        out->ClaimedWake = hcdSuspCapabilityChanged(dev, in->CapabilityMask,
                                                    &batch->Taken);
        break;
    default:
        break;
    }
    if (out->Batch == NULL &&
        (batch->Taken.Count || batch->Idle.Count || out->BatchReady)) {
        (VOID)InterlockedIncrement((PLONG)&hc->SuspDoneHolds);
        out->Batch = batch;
    }
}

/* IRQL: PASSIVE_LEVEL, no spin lock on entry. Worker hand-off takes
 * SuspDoneLock, and a START-only report takes the controller lock. */
void RdcuSvcXhciSuspPublish(RDCU_HOST *host, RDCU_DEV *handle,
                           RDCU_XHCI_SUSP_RECEIPT *receipt)
{
    PHCD_CONTROLLER hc;
    HCD_SUSP_BATCH *batch;

    (void)handle;
    batch = (HCD_SUSP_BATCH *)receipt->Batch;
    if (batch == NULL) {
        return;
    }
    hc = (PHCD_CONTROLLER)host;
    receipt->Batch = NULL;
    hcdSuspFinishT(hc, &batch->Taken);
    hcdSuspIFinishT(hc, &batch->Idle);
    if (receipt->BatchReady) {
        receipt->BatchReady = 0;
        hcdSuspCbKick(hc);
    }
    (VOID)InterlockedDecrement((PLONG)&hc->SuspDoneHolds);
}

/* IRQL: PASSIVE_LEVEL, no spin lock held or taken. The powered work pass
 * uses the same relative sample delay independently of cancellation. */
void HcdSuspDelay(RDCU_HOST *host, RDCU_U32 ms)
{
    LARGE_INTEGER due;

    (void)host;
    HcdRelativeMs(&due, ms);
    (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
}

/* ------------------------------------------------------------------ */
/* For the rest of the bus                                             */
/* ------------------------------------------------------------------ */

/* Whether the door forwards a descriptor request to the device (36.45;
 * design record 13 section 8.11): its link ACTIVE. Thread only.
 * IRQL: <= DISPATCH_LEVEL (a read; its caller is the thread). Takes no lock. */
ULONG HcdSuspDoorServes(PHCD_USB_DEVICE dev)
{
    return XhciSuspDoorServes(dev->Susp.State);
}

/* ------------------------------------------------------------------ */
/* Dispatch's half (36.31; design record 14 sections 4 and 5, 3.11)    */
/* ------------------------------------------------------------------ */

/* The configuration's bmAttributes bit 5, remote wakeup (5.1): the
 * function's filtered configuration descriptor carries the device's
 * header.
 * IRQL: any. Takes no lock: it reads the PDO's saved configuration. */
static ULONG hcdSuspRemoteWake(PHCD_DEVICE_PDO pdo)
{
    return (pdo->Config != NULL && pdo->ConfigLength >= 9 &&
            (pdo->Config[7] & 0x20) != 0) ? 1UL : 0UL;
}

/* Whether a PDO is stage A's, its controller's switch on (5.1). A hub PDO
 * and a composite parent never are: the parent keeps today's capabilities,
 * its WAIT_WAKE is refused and its D-IRPs are recorded and completed at
 * once (task 36.43). IRQL: <= DISPATCH_LEVEL (HcdSuspIdleSubmit's). Takes
 * no lock and the caller may hold any lock. */
static ULONG hcdSuspPdoEligible(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    if (hc == NULL || !hc->Core->SuspOn || pdo->Hub || pdo->Composite) {
        return 0;
    }
    return XhciSuspEligible(1, pdo->SpeedClass, 0);
}

/* Whether a PDO whose controller is released was stage A's: the switch
 * as it was at its creation or last START (4.2's released controller).
 * IRQL: any. Takes no lock: reads of the PDO. */
static ULONG hcdSuspPdoWasEligible(PHCD_DEVICE_PDO pdo)
{
    if (pdo->Composite) {
        return 0;
    }
    return XhciSuspEligible(pdo->PwrSwitch, pdo->SpeedClass, pdo->Hub);
}

/* Windows 98 SE and ME: whether wake is disabled there (5.5). Not read
 * yet: 36.35's test client reads the WAIT_WAKE completion defect on both;
 * until then wake is offered.
 * IRQL: any. Takes no lock: it reads nothing. */
static ULONG hcdSuspWakeOff9x(VOID)
{
    return 0;
}

/* Another function PDO of the device has PwrState D0 (4.3); a composite
 * parent, D0 for ever, is not one. PdoListLock and the controller lock
 * held.
 * IRQL: DISPATCH_LEVEL (the spin locks'). */
static ULONG hcdSuspSiblingD0(PHCD_USB_DEVICE dev, PHCD_DEVICE_PDO self)
{
    PHCD_DEVICE_PDO pdo;

    for (pdo = hcdSuspPdo(HcdDevicePdoOf(dev)); pdo != NULL; pdo = pdo->Sibling) {
        if (pdo != self && !pdo->Composite && pdo->PwrState == XHCI_SUSP_D0) {
            return 1;
        }
    }
    return 0;
}

/* A WAIT_WAKE completed at PASSIVE_LEVEL, as every power IRP is on
 * Windows 98 (win98-wdm.md), from the system work queue its cancel routine
 * hands it to. DriverContext holds the x86 queue entry or the pointer to
 * the amd64 item. PowerPending protects the PDO through completion.
 * IRQL: PASSIVE_LEVEL (a system work item). Takes no lock; none is held. */
static HCD_WORK_ROUTINE(hcdSuspWakeCancelWork)
{
    PIRP irp;
    PHCD_DEVICE_PDO pdo;

    HCD_WORK_UNUSED_DEVICE();
    irp = (PIRP)context;
    pdo = (PHCD_DEVICE_PDO)IoGetCurrentIrpStackLocation(irp)
              ->DeviceObject->DeviceExtension;
    hcdSuspCompleteWake(pdo, irp, STATUS_CANCELLED);
}

#if !defined(_M_AMD64)
XHCI_C_ASSERT(susp_wake_item,
              sizeof(HCD_WORK_ITEM) <=
                  sizeof(((PIRP)0)->Tail.Overlay.DriverContext));
#endif

/*
 * The WAIT_WAKE's cancel routine (4.2): it always completes the IRP. It
 * releases the cancel spin lock first, reaches the controller under the
 * PDO's Busy count, clears the slot if it still names the IRP, and hands
 * the completion to PASSIVE_LEVEL. IRQL: DISPATCH_LEVEL.
 */
static VOID NTAPI hcdSuspWakeCancel(PDEVICE_OBJECT DeviceObject, PIRP irp)
{
    PHCD_DEVICE_PDO pdo;
    PHCD_CONTROLLER hc;
#if defined(_M_AMD64)
    HCD_WORK_ITEM item;
#else
    HCD_WORK_ITEM *item;
#endif
    KIRQL oldIrql;

    pdo = (PHCD_DEVICE_PDO)DeviceObject->DeviceExtension;
    IoReleaseCancelSpinLock(irp->CancelIrql);
    (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
    hc = pdo->Controller;
    if (hc != NULL) {
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        if (pdo->WaitWakeIrp == irp) {
            pdo->WaitWakeIrp = NULL;
            pdo->PwrSeq++;
        }
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        HcdThreadWake(hc);
    } else if (pdo->WaitWakeIrp == irp) {
        pdo->WaitWakeIrp = NULL;
    }
    (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
#if defined(_M_AMD64)
    item = (PIO_WORKITEM)irp->Tail.Overlay.DriverContext[3];
    HcdWorkQueue(item, hcdSuspWakeCancelWork, irp);
#else
    item = (HCD_WORK_ITEM *)&irp->Tail.Overlay.DriverContext[0];
    HcdWorkQueue(*item, hcdSuspWakeCancelWork, irp);
#endif
}

/*
 * IRP_MN_SET_POWER for a device state at a device PDO (4.2 to 4.4):
 * admitted by XhciSuspAdmit. Returns 0 when the switch is off or the PDO
 * is not stage A's - the caller then does today's - else 1 with *status.
 * The caller holds the PDO's Busy count across the call, the completion
 * included, so a REMOVE cannot pass while this dispatch still runs
 * (36.31). IRQL: PASSIVE_LEVEL. Takes PdoListLock, then the controller
 * lock, and lets both go before any completion; the caller holds no spin
 * lock.
 */
ULONG HcdSuspPdoSetPower(PHCD_DEVICE_PDO pdo, PIRP irp, NTSTATUS *status)
{
    PIO_STACK_LOCATION stack;
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    XHCI_SUSP_ADMIT_IN in;
    HCD_SUSP_ITAKEN itaken;
    KIRQL listIrql;
    KIRQL oldIrql;
    ULONG answer;
    ULONG prev;
    ULONG ns;

    itaken.Count = 0;
    stack = IoGetCurrentIrpStackLocation(irp);
    if (stack->Parameters.Power.State.DeviceState < PowerDeviceD0 ||
        stack->Parameters.Power.State.DeviceState > PowerDeviceD3) {
        return 0;
    }
    hc = pdo->Controller;
    if (!hcdSuspPdoEligible(hc, pdo)) {
        return 0;
    }
    in.Eligible = 1;
    in.Requested = (ULONG)stack->Parameters.Power.State.DeviceState;
    hcdSuspReportEnter(pdo);
    if (in.Requested != XHCI_SUSP_D0) {
        /* A Dx is effective at once (4.1), whatever the admission: its
         * record made before the IRP can be claimed, so no completion
         * overtakes it (36.31). */
        pdo->Common.DevicePower = stack->Parameters.Power.State.DeviceState;
        (VOID)PoSetPowerState(pdo->Common.Self, DevicePowerState,
                              stack->Parameters.Power.State);
    }
    KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    dev = pdo->Device;
    /* Task 45.63: past the latch (record 13 sections 5.8 and 5.8.1) no
     * powered pass comes to serve a pended D0. */
    in.Closed = (pdo->PwrClosed || dev == NULL || hc->Core->ShutLatched) ? 1UL
                                                                   : 0UL;
    in.PowerDown = hc->Core->PowerDown;
    in.Link = (dev != NULL) ? dev->Susp.State : XHCI_SUSP_GONE;
    in.SiblingD0 = (dev != NULL) ? hcdSuspSiblingD0(dev, pdo) : 0;
    prev = pdo->PwrState;
    answer = XhciSuspAdmit(&in, pdo->PwrState, &ns);
    pdo->PwrWanted = in.Requested;
    pdo->PwrState = ns;
    pdo->PwrSeq++;
    if (ns == XHCI_SUSP_D0) {
        /* 3.9: a D0 written here ends the PDO's hold after a wake. */
        pdo->WokeHold = 0;
    }
    /* The idle notification's triggers (6.5): its PDO accepting D3
     * settles its idle IRP POWER_STATE_INVALID at acceptance; a D0
     * written here from a Dx, on an ACTIVE link, settles it SUCCESS and
     * ends the episode. Completed after the report flag is let go, since
     * a completion routine may send a D-IRP here at once. */
    if (in.Requested == XHCI_SUSP_D3) {
        hcdSuspIdleTriggerLocked(pdo, XHCI_SUSP_SET_D3, &itaken);
    } else if (ns == XHCI_SUSP_D0 && prev != XHCI_SUSP_D0) {
        hcdSuspIdleOwnD0Locked(dev, pdo, &itaken);
    }
    if (answer == XHCI_SUSP_ADMIT_PEND) {
        hc->Core->Counters.SuspDxPended++;
        pdo->PwrIrp = irp;
        pdo->PwrDxEpoch = hc->Core->PowerEpoch;
        (VOID)InterlockedIncrement((PLONG)&pdo->PowerPending);
        IoMarkIrpPending(irp);
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    KeReleaseSpinLock(&hc->PdoListLock, listIrql);
    if (answer == XHCI_SUSP_ADMIT_PEND) {
        hcdSuspReportLeave(pdo);
        hcdSuspIFinish(&itaken);
        HcdThreadWake(hc);
        *status = STATUS_PENDING;
        return 1;
    }
    if (in.Requested == XHCI_SUSP_D0) {
        pdo->Common.DevicePower = PowerDeviceD0;
        (VOID)PoSetPowerState(pdo->Common.Self, DevicePowerState,
                              stack->Parameters.Power.State);
    }
    hcdSuspReportLeave(pdo);
    hcdSuspIFinish(&itaken);
    PoStartNextPowerIrp(irp);
    *status = HcdCompleteIrp(irp, STATUS_SUCCESS, irp->IoStatus.Information);
    return 1;
}

/*
 * IRP_MN_WAIT_WAKE at a device PDO (5.3): refused, or pended with a cancel
 * routine and stamped with hc->WakeSeq in the hold that fills the slot.
 * Returns 0 when the switch was off at the PDO's creation or the PDO is
 * not stage A's (today's STATUS_NOT_SUPPORTED), else 1 with *status; a
 * released controller refuses NO_SUCH_DEVICE (4.2). The caller holds the
 * PDO's Busy count across the call. IRQL: PASSIVE_LEVEL. Under a live
 * controller, takes PdoListLock, then the controller lock, and lets both
 * go before any completion; the caller holds no spin lock.
 */
ULONG HcdSuspPdoWaitWake(PHCD_DEVICE_PDO pdo, PIRP irp, NTSTATUS *status)
{
    PIO_STACK_LOCATION stack;
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    XHCI_SUSP_WW_IN in;
    KIRQL listIrql;
    KIRQL oldIrql;
    ULONG answer;
    ULONG back;
    NTSTATUS refusal;

    stack = IoGetCurrentIrpStackLocation(irp);
    hc = pdo->Controller;
    back = 0;
    in.Released = (hc == NULL) ? 1UL : 0UL;
    if (in.Released ? !hcdSuspPdoWasEligible(pdo)
                    : !hcdSuspPdoEligible(hc, pdo)) {
        return 0;
    }
    in.Eligible = 1;
    in.RemoteWake = hcdSuspRemoteWake(pdo);
    in.WakeOff9x = hcdSuspWakeOff9x();
    in.SystemState = (ULONG)stack->Parameters.WaitWake.PowerState;
    in.Closed = 1;
    in.PwrState = XHCI_SUSP_D3;
    in.Held = 0;
    if (in.Released) {
        answer = XhciSuspWaitWakeAdmit(&in);
    } else {
        /* PdoListLock too, so pdo->Device and its record cannot be
         * unlinked while a SuperSpeed PDO's wake functions are read
         * (4.1's order). */
        KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        if (pdo->SpeedClass == XHCI_SPEED_SUPER) {
            /* 8.3: a wake function in place of the configuration's D5 - 0
             * for a device unconfigured, mid-configuration (the masks are
             * cleared at its entry) or with no capable function. */
            dev = pdo->Device;
            in.RemoteWake = (dev != NULL &&
                             (dev->FwCapable & hcdSuspOwn(pdo)) != 0)
                                ? 1UL
                                : 0UL;
        }
        in.Closed = pdo->PwrClosed;
        in.PwrState = pdo->PwrState;
        in.Held = (pdo->WaitWakeIrp != NULL) ? 1UL : 0UL;
        answer = XhciSuspWaitWakeAdmit(&in);
        if (answer == XHCI_SUSP_ST_PENDING) {
#if defined(_M_AMD64)
            /* Reserve the completion before publishing the cancel routine.
             * Slots 0..2 belong to hcdSuspDefer. Only D-IRPs use slot 3
             * for a QEMU completion mark. */
            if (!HcdWorkAllocate(irp->Tail.Overlay.DriverContext[3],
                                 pdo->Common.Self)) {
                XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
                KeReleaseSpinLock(&hc->PdoListLock, listIrql);
                PoStartNextPowerIrp(irp);
                *status = HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
                return 1;
            }
#endif
            pdo->WaitWakeIrp = irp;
            pdo->WakeStamp = hc->Core->WakeSeq++;
            pdo->PwrSeq++;
            (VOID)InterlockedIncrement((PLONG)&pdo->PowerPending);
            IoMarkIrpPending(irp);
            (VOID)IoSetCancelRoutine(irp, hcdSuspWakeCancel);
            if (XhciSuspPublish(irp->Cancel,
                                irp->Cancel &&
                                    IoSetCancelRoutine(irp, NULL) != NULL) ==
                XHCI_SUSP_PUB_TAKE_BACK) {
                pdo->WaitWakeIrp = NULL;
                back = 1;
            }
        }
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        KeReleaseSpinLock(&hc->PdoListLock, listIrql);
    }
    if (answer == XHCI_SUSP_ST_PENDING) {
        HcdThreadWake(hc);
        if (back) {
            hcdSuspCompleteWake(pdo, irp, STATUS_CANCELLED);
        }
        *status = STATUS_PENDING;
        return 1;
    }
    switch (answer) {
    case XHCI_SUSP_ST_INVALID_STATE:
        refusal = STATUS_INVALID_DEVICE_STATE;
        break;
    case XHCI_SUSP_ST_BUSY:
        refusal = STATUS_DEVICE_BUSY;
        break;
    case XHCI_SUSP_ST_NO_DEVICE:
        refusal = STATUS_NO_SUCH_DEVICE;
        break;
    default:
        refusal = STATUS_NOT_SUPPORTED;
        break;
    }
    PoStartNextPowerIrp(irp);
    *status = HcdCompleteIrp(irp, refusal, 0);
    return 1;
}

/* QUERY_CAPABILITIES' power half (5.2), over today's values: changed only
 * for a stage A PDO. IRQL: PASSIVE_LEVEL.
 * Takes no lock (the PDO's Busy count only). */
VOID HcdSuspPdoCaps(PHCD_DEVICE_PDO pdo, PDEVICE_CAPABILITIES caps)
{
    XHCI_SUSP_CAPS c;
    PHCD_CONTROLLER hc;

    (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
    hc = pdo->Controller;
    XhciSuspCaps(hcdSuspPdoEligible(hc, pdo), hcdSuspRemoteWake(pdo),
                 hcdSuspWakeOff9x(), &c);
    (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
    if (!c.Changed) {
        return;
    }
    caps->DeviceD1 = c.DeviceD1 ? TRUE : FALSE;
    caps->DeviceD2 = c.DeviceD2 ? TRUE : FALSE;
    caps->WakeFromD0 = FALSE;
    caps->WakeFromD1 = c.WakeFromD1 ? TRUE : FALSE;
    caps->WakeFromD2 = c.WakeFromD2 ? TRUE : FALSE;
    caps->WakeFromD3 = c.WakeFromD3 ? TRUE : FALSE;
    caps->DeviceWake = c.DeviceWake ? (DEVICE_POWER_STATE)c.DeviceWake
                                    : PowerDeviceUnspecified;
    caps->SystemWake = c.SystemWakeS0 ? PowerSystemWorking
                                      : PowerSystemUnspecified;
}

/* The slot's claims, completed after the hold: the D-IRP SUCCESS (a D0's
 * power state recorded), the WAIT_WAKE with `wakeStatus`, the idle IRP
 * CANCELLED and a detached entry's reference let go.
 * IRQL: PASSIVE_LEVEL (the completions run the client's code). Takes no
 * lock; the caller holds no spin lock, it runs after the hold. */
static VOID hcdSuspSlotFinish(PHCD_SUSP_SETTLE s, NTSTATUS wakeStatus)
{
    if (s->Pwr != NULL) {
        hcdSuspCompletePower(s->Pdo, s->Pwr, s->PwrD0);
    }
    if (s->Wake != NULL) {
        hcdSuspCompleteWake(s->Pdo, s->Wake, wakeStatus);
    }
    if (s->Idle != NULL) {
        (VOID)HcdCompleteIrp(s->Idle, STATUS_CANCELLED, 0);
        (VOID)InterlockedDecrement((PLONG)&s->Pdo->IdlePending);
    }
    if (s->IdleEntry) {
        (VOID)InterlockedDecrement((PLONG)&s->Pdo->IdlePending);
    }
}

/* The slot's IRPs claimed and admission closed (4.4 (a), (c), (d)), in the
 * caller's hold: the D-IRP has no cancel routine; the WAIT_WAKE and the
 * idle IRP are the claimer's only if their routine is cleared here; an
 * idle IRP whose callback runs is owed CANCELLED to its return (6.5's
 * second trigger), and the PDO's own queued entry is detached.
 * Controller lock held, except in HcdSuspPdoClose's released-controller
 * branch (see the IRQL line below).
 * IRQL: DISPATCH_LEVEL under the controller lock; PASSIVE_LEVEL in
 * HcdSuspPdoClose's released-controller branch. The caller holds the
 * controller lock, except in that branch, where there is none and no other
 * party reaches the slot; takes none. */
static VOID hcdSuspSlotCloseLocked(PHCD_DEVICE_PDO pdo, PHCD_SUSP_SETTLE s)
{
    HCD_SUSP_ITAKEN it;
    PIRP irp;

    s->Pdo = pdo;
    pdo->PwrClosed = 1;
    pdo->PwrStarted = 0;
    pdo->PwrSeq++;
    pdo->WokeHold = 0;
    s->Pwr = pdo->PwrIrp;
    s->PwrD0 = (pdo->PwrWanted == XHCI_SUSP_D0) ? 1UL : 0UL;
    pdo->PwrIrp = NULL;
    s->Wake = NULL;
    irp = pdo->WaitWakeIrp;
    if (irp != NULL &&
        XhciSuspClaim(1, IoSetCancelRoutine(irp, NULL) != NULL)) {
        pdo->WaitWakeIrp = NULL;
        s->Wake = irp;
    }
    s->IdleEntry = hcdSuspIdleDetachLocked(pdo);
    it.Count = 0;
    hcdSuspIdleTriggerLocked(pdo, XHCI_SUSP_SET_GONE, &it);
    s->Idle = (it.Count != 0) ? it.Irp[0] : NULL;
}

/*
 * A PDO's teardown (4.4 (a) and (c)): STOP, SURPRISE_REMOVAL, REMOVE. A
 * later D-IRP then completes at once and a WAIT_WAKE is refused; the
 * pended D-IRP completes SUCCESS, the WAIT_WAKE CANCELLED at a stop and
 * NO_SUCH_DEVICE at a removal. IRQL: PASSIVE_LEVEL.
 * Takes and lets go the controller lock (none when the controller is
 * released); the caller holds no spin lock.
 */
VOID HcdSuspPdoClose(PHCD_DEVICE_PDO pdo, ULONG removal)
{
    PHCD_CONTROLLER hc;
    HCD_SUSP_SETTLE s;
    KIRQL oldIrql;

    (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
    hc = pdo->Controller;
    if (hc != NULL) {
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        hcdSuspSlotCloseLocked(pdo, &s);
#if defined(XHCI_FLAVOUR_QEMU)
        if (s.Pwr != NULL) {
            HCD_SUSP_QEMU_MARK(s.Pwr, pdo, HCD_SUSP_QEMU_CLAIM_PDO_CLOSE);
        }
#endif
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        HcdThreadWake(hc);
    } else {
        /* The controller is released: no other party reaches the slot
         * but a cancel routine, which the claim excludes; the callback
         * queue went with the controller's stop (HcdSuspCbStop). */
        hcdSuspSlotCloseLocked(pdo, &s);
    }
    (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
    hcdSuspSlotFinish(&s, removal ? STATUS_NO_SUCH_DEVICE : STATUS_CANCELLED);
}

/* At REMOVE: every D-IRP and WAIT_WAKE completion has returned - a cancel
 * routine's work item included - before the client may unload (4.2's
 * PowerPending). IRQL: PASSIVE_LEVEL.
 * Takes no lock; the caller holds no spin lock (it waits). */
VOID HcdSuspPdoRundown(PHCD_DEVICE_PDO pdo)
{
    LARGE_INTEGER due;

    while (pdo->PowerPending != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}

/*
 * A successful START reopens admission (4.4, 3.9): PwrClosed 0 and D0
 * asked; PwrState D0 at once on a powered ACTIVE link, else left to the
 * thread, which resumes for it. Returns 0, reopening nothing, for a PDO
 * unlinked meanwhile: the START is then refused. The caller holds no
 * lock. IRQL: PASSIVE_LEVEL.
 */
ULONG HcdSuspPdoReopen(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    PHCD_USB_DEVICE dev;
    POWER_STATE state;
    LARGE_INTEGER due;
    KIRQL listIrql;
    KIRQL oldIrql;
    ULONG report;

    /* 4.4: once an earlier teardown's power rundown has finished - a
     * WAIT_WAKE its stop left to a cancel routine completes first
     * (36.31). Only after a teardown, whose closed admission adds nothing:
     * a START with admission open (the first, or one with no STOP before
     * it) may have a live WAIT_WAKE, which nothing would end. */
    while (pdo->PwrClosed && pdo->PowerPending != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    /* The idle rundown too (4.4, 36.32): a quarantined PDO is never
     * started again. */
    if (pdo->IdleQuarantined ||
        (pdo->PwrClosed && !HcdSuspIdleRundown(pdo, 1))) {
        /* Sticky: never started again, whatever its count reads now
         * (36.32). */
        return 0;
    }
    hcdSuspReportEnter(pdo);
    KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    dev = pdo->Device;
    if (!pdo->Listed || dev == NULL) {
        /* Unlinked since the caller's check: its slot was settled and
         * closed there, and stays closed; the START is refused. */
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        KeReleaseSpinLock(&hc->PdoListLock, listIrql);
        hcdSuspReportLeave(pdo);
        return 0;
    }
    report = 0;
    pdo->PwrSwitch = hc->Core->SuspOn;
    pdo->PwrClosed = 0;
    pdo->PwrStarted = 1;
    if (pdo->IdleSlot == NULL) {
        /* 4.4: IdleState NONE and no batch; after a teardown the rundown
         * has emptied the slot, so nothing of an earlier device carries
         * over. A START with no teardown before it keeps a held IRP. */
        pdo->IdleState = XHCI_SUSP_IDLE_NONE;
        pdo->IdleBatchCur = 0;
        pdo->IdleOwed = 0;
    }
    pdo->PwrWanted = XHCI_SUSP_D0;
    pdo->PwrSeq++;
    pdo->WokeHold = 0;
    if (dev->Susp.State == XHCI_SUSP_ACTIVE && !hc->Core->PowerDown) {
        pdo->PwrState = XHCI_SUSP_D0;
        report = hcdSuspPdoEligible(hc, pdo);
    }
    /* A hub's or a composite parent's PDO is a logical power object
     * whatever its link: started is D0, reported here, with the switch at
     * 0 too (design record 13 section 10.12). */
    if (HcdPdoIsParent(pdo)) {
        report = 1;
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    KeReleaseSpinLock(&hc->PdoListLock, listIrql);
    if (report) {
        /* The bus reports a started stage A PDO's power itself: a START
         * owes no D0 IRP (36.31). Only once the
         * device is powered - on a suspended link the thread reports it
         * when its resume reaches ACTIVE (hcdSuspReportD0) - and, inside
         * the PDO's report mutex, never after a newer Dx's report. A hub's
         * or a composite parent's PDO (HcdPdoIsParent, set
         * above) is reported whatever the switch; any other PDO only when
         * eligible, so with the switch at 0 it keeps today's START, which
         * reports nothing. SuperSpeed is eligible since stage B (8.2) and
         * reported like any other. */
        state.DeviceState = PowerDeviceD0;
        pdo->Common.DevicePower = PowerDeviceD0;
        (VOID)PoSetPowerState(pdo->Common.Self, DevicePowerState, state);
    }
    hcdSuspReportLeave(pdo);
    HcdThreadWake(hc);
    return 1;
}

/*
 * The device's PDO chain unlinked (hcd_pdo.c, HcdPdoAbsent; 4.4 "GONE
 * settles at the unlink"): each PDO's slot claimed and closed in the
 * caller's PdoListLock hold. Up to `max` claims go into the arrays; the
 * caller completes them after the hold with HcdSuspUnlinkFinish.
 * IRQL: DISPATCH_LEVEL, PdoListLock held.
 */
ULONG HcdSuspUnlinkLocked(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo,
                          PHCD_SUSP_SETTLE out)
{
    KIRQL oldIrql;

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hcdSuspSlotCloseLocked(pdo, out);
#if defined(XHCI_FLAVOUR_QEMU)
    if (out->Pwr != NULL) {
        HCD_SUSP_QEMU_MARK(out->Pwr, pdo, HCD_SUSP_QEMU_CLAIM_UNLINK);
    }
#endif
    /* 8.5: the hardware's wake enable did not survive the device. */
    pdo->FwArmed = 0;
    pdo->ArmNow = 0;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    return (out->Pwr != NULL || out->Wake != NULL || out->Idle != NULL ||
            out->IdleEntry)
               ? 1UL
               : 0UL;
}

/* The unlink's claims, deferred: the thread (or the stop's device drop)
 * completes nothing itself. IRQL: PASSIVE_LEVEL.
 * Takes no lock itself (hcdSuspDefer takes SuspDoneLock); the callers hold
 * no spin lock, their PdoListLock hold being over. */
VOID HcdSuspUnlinkFinish(PHCD_CONTROLLER hc, PHCD_SUSP_SETTLE s)
{
    if (s->Pwr != NULL) {
        hcdSuspDefer(hc, s->Pdo, s->Pwr, HCD_SUSP_DONE_POWER, s->PwrD0);
    }
    if (s->Wake != NULL) {
        hcdSuspDefer(hc, s->Pdo, s->Wake, HCD_SUSP_DONE_WAKE,
                     (ULONG_PTR)STATUS_NO_SUCH_DEVICE);
    }
    if (s->Idle != NULL) {
        hcdSuspDefer(hc, s->Pdo, s->Idle, HCD_SUSP_DONE_IDLE,
                     (ULONG_PTR)STATUS_CANCELLED);
    }
    if (s->IdleEntry) {
        (VOID)InterlockedDecrement((PLONG)&s->Pdo->IdlePending);
    }
}

/*
 * The pool provisioned (the PnP start, before DNCTRL is chosen): the lists
 * and counts initialized and, while the switch is on, the grower and
 * HCD_SUSP_DONE_SPARE workers made - here, so that no completion and no
 * enum pass ever waits on a thread's creation (record 14 section 3.12).
 * One not had returns 0; the caller's Configure publishes the switch off.
 * Every thread already made is joined: with the switch off nothing is
 * claimed, so nothing needs a worker. IRQL: PASSIVE_LEVEL, the start.
 * Takes no lock: it initializes SuspDoneLock, and the caller holds no spin lock.
 */
ULONG HcdSuspDoneStart(PHCD_CONTROLLER hc)
{
    PHCD_SUSP_DONE g;
    ULONG made;

    KeInitializeSpinLock(&hc->SuspDoneLock);
    InitializeListHead(&hc->SuspDoneList);
    InitializeListHead(&hc->SuspDonePending);
    hc->SuspDoneCount = 0;
    hc->SuspDoneIdle = 0;
    hc->SuspDoneStop = 0;
    hc->SuspDoneStalled = 0;
    hc->SuspDoneStallSince = 0;
    hc->SuspGrower = NULL;
    hc->SuspGrowStop = 0;
    hc->SuspGrowBarred = 0;
    hc->SuspDoneCreating = 0;
    hc->SuspDoneHolds = 0;
    hc->SuspDoneClosed = 0;
    if (hc->SuspFound != RDCU_XHCI_SUSP_DWORD || hc->SuspValue != 1) {
        return 0;
    }
    made = 0;
    g = hcdSuspDoneAlloc(hc);
    if (g != NULL) {
        if (NT_SUCCESS(hcdSuspDoneCreate(g, hcdSuspGrowThread))) {
            hc->SuspGrower = g;
        } else {
            HcdPoolFree(g);
        }
    }
    if (hc->SuspGrower != NULL) {
        while (made < HCD_SUSP_DONE_SPARE && hcdSuspDoneNew(hc)) {
            made++;
        }
    }
    XhciLogNote(&hc->Core->Hc, "susp.done.pool", made);
    if (made < HCD_SUSP_DONE_SPARE) {
        HcdSuspDoneDrain(hc);
        XhciLogNote(&hc->Core->Hc, "susp.switch", 0);
        return 0;
    }
    return 1;
}

/*
 * Every completion worker and the grower gone (the stop, before the
 * controller's storage can go and before the last device can let the
 * image unload; a refused start after HcdSuspDoneStart). First the
 * producers' rundown: the enum thread has been joined and the devices
 * dropped, each slot's SlotDevice cleared at its unlink, so the only hand-
 * off still to come is from HcdSuspSettleStale, the power path's, which
 * claims and hands off inside one SuspDoneHolds count. SuspDoneClosed set,
 * then the count waited to 0: a settle that counted itself before the
 * close is waited for; one after it sees the close and claims nothing
 * (and would find no device). Each side reads after its own locked
 * operation, a full barrier on x86 and amd64, so one always sees the
 * other (the power gate's event wait, which may return unsatisfied on 9x,
 * is not relied on).
 * Then the grower stopped and joined, every worker told to leave once none
 * is pending and the parked ones unparked; while IRPs still wait, the pool
 * grown by the same rule from here (the PnP manager's system thread, no
 * transition); then each worker joined. IRQL: PASSIVE_LEVEL. Takes
 * SuspDoneLock and lets it go around each step; the caller holds no spin
 * lock (it waits).
 */
VOID HcdSuspDoneDrain(PHCD_CONTROLLER hc)
{
    PHCD_SUSP_DONE w;
    PLIST_ENTRY entry;
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG pending;

    if (hc->SuspDoneList.Flink == NULL) {
        return;                 /* never initialized: no start ran */
    }
    (VOID)InterlockedExchange((PLONG)&hc->SuspDoneClosed, 1);
    while (hc->SuspDoneHolds != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
    w = hc->SuspGrower;
    hc->SuspGrower = NULL;
    hc->SuspGrowStop = 1;
    if (w != NULL) {
        (VOID)KeSetEvent(&w->Kick, IO_NO_INCREMENT, FALSE);
    }
    KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
    if (w != NULL) {
        hcdSuspDoneJoin(w);
    }
    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
    hc->SuspDoneStop = 1;
    while (hcdSuspDoneKickLocked(hc)) {
    }
    KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
    for (;;) {
        KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
        pending = IsListEmpty(&hc->SuspDonePending) ? 0UL : 1UL;
        KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
        if (!pending) {
            break;
        }
        (VOID)hcdSuspDoneGrowStep(hc);
        HcdRelativeMs(&due, 10);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    for (;;) {
        KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);
        if (IsListEmpty(&hc->SuspDoneList)) {
            KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
            break;
        }
        entry = RemoveHeadList(&hc->SuspDoneList);
        hc->SuspDoneCount--;
        KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
        w = CONTAINING_RECORD(entry, HCD_SUSP_DONE, Link);
        hcdSuspDoneJoin(w);
    }
}

/* ------------------------------------------------------------------ */
/* The controller's transitions (4.4)                                  */
/* ------------------------------------------------------------------ */

/*
 * The pended Dx of an older epoch completed SUCCESS (4.4): by the power
 * path once the controller is quiesced, at PASSIVE_LEVEL, since the enum
 * service does not run unpowered. One device at a time, its chain read
 * under PdoListLock and the controller lock. The claims and their hand-
 * offs inside one SuspDoneHolds count, closed by the stop's drain
 * (HcdSuspDoneDrain). IRQL: PASSIVE_LEVEL, the power gate held (the
 * thread is not in a pass).
 */
VOID HcdSuspSettleStale(PHCD_CONTROLLER hc)
{
    PHCD_USB_DEVICE dev;
    PHCD_DEVICE_PDO pdo;
    HCD_SUSP_TAKEN taken;
    KIRQL listIrql;
    KIRQL oldIrql;
    ULONG slot;

    if (hc->SuspDoneList.Flink == NULL) {
        return;                 /* never initialized: no start ran */
    }
    (VOID)InterlockedIncrement((PLONG)&hc->SuspDoneHolds);
    if (hc->SuspDoneClosed != 0) {
        (VOID)InterlockedDecrement((PLONG)&hc->SuspDoneHolds);
        return;
    }
    for (slot = 1; slot <= XHCI_MAX_SLOTS; slot++) {
        taken.Count = 0;
        KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        dev = hc->Core->SlotDevice[slot];
        for (pdo = (dev != NULL) ? hcdSuspPdo(HcdDevicePdoOf(dev)) : NULL; pdo != NULL;
             pdo = pdo->Sibling) {
            if (pdo->PwrIrp != NULL && pdo->PwrWanted != XHCI_SUSP_D0 &&
                XhciSuspDxStale(pdo->PwrDxEpoch, hc->Core->PowerEpoch)) {
                hc->Core->Counters.SuspDxStale++;
#if defined(XHCI_FLAVOUR_QEMU)
                HCD_SUSP_QEMU_MARK(pdo->PwrIrp, pdo,
                                   HCD_SUSP_QEMU_CLAIM_STALE);
#endif
                hcdSuspTake(&taken, pdo, pdo->PwrIrp, HCD_SUSP_TAKE_DX);
                pdo->PwrIrp = NULL;
            }
        }
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        KeReleaseSpinLock(&hc->PdoListLock, listIrql);
        /* Under the power gate: completed by the workers, as the thread's. */
        hcdSuspFinishT(hc, &taken);
    }
    (VOID)InterlockedDecrement((PLONG)&hc->SuspDoneHolds);
}

/*
 * Task 45.63 (record 13 section 5.8.1): the latch set by a D0 the bus
 * failed - the controller stays out of D0, so no powered pass serves a
 * D0 already pended (4.4) - settles every pended D0 SUCCESS, as the
 * PDO's teardown does, by the same workers; admission completes later
 * ones at once (HcdSuspPdoSetPower). PwrState is left for the thread,
 * as a closed slot's. A pended Dx was settled at the suspend
 * (HcdSuspSettleStale). IRQL: PASSIVE_LEVEL, the power gate held.
 */
VOID HcdSuspSettleLatched(PHCD_CONTROLLER hc)
{
    PHCD_USB_DEVICE dev;
    PHCD_DEVICE_PDO pdo;
    HCD_SUSP_TAKEN taken;
    KIRQL listIrql;
    KIRQL oldIrql;
    ULONG slot;

    if (hc->SuspDoneList.Flink == NULL) {
        return;                 /* never initialized: no start ran */
    }
    (VOID)InterlockedIncrement((PLONG)&hc->SuspDoneHolds);
    if (hc->SuspDoneClosed != 0) {
        (VOID)InterlockedDecrement((PLONG)&hc->SuspDoneHolds);
        return;
    }
    for (slot = 1; slot <= XHCI_MAX_SLOTS; slot++) {
        taken.Count = 0;
        KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        dev = hc->Core->SlotDevice[slot];
        for (pdo = (dev != NULL) ? hcdSuspPdo(HcdDevicePdoOf(dev)) : NULL; pdo != NULL;
             pdo = pdo->Sibling) {
            if (pdo->PwrIrp != NULL && pdo->PwrWanted == XHCI_SUSP_D0 &&
                hc->Core->ShutLatched) {
                hcdSuspTake(&taken, pdo, pdo->PwrIrp, HCD_SUSP_TAKE_D0);
                pdo->PwrIrp = NULL;
            }
        }
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        KeReleaseSpinLock(&hc->PdoListLock, listIrql);
        hcdSuspFinishT(hc, &taken);
    }
    (VOID)InterlockedDecrement((PLONG)&hc->SuspDoneHolds);
}

/* ------------------------------------------------------------------ */
/* The idle notification (36.32; design record 14 sections 4.4, 6, 3.12) */
/* ------------------------------------------------------------------ */

/*
 * The idle IRP's cancel routine (4.2): it always completes the IRP. It
 * releases the cancel spin lock first, reaches the controller under the
 * PDO's Busy count, clears the slot if it still names the IRP - a cancel
 * of a QUEUED or RETURNED IRP ends the episode (6.4) - and completes it
 * CANCELLED, then what the episode's end settled. IRQL: DISPATCH_LEVEL.
 */
static VOID NTAPI hcdSuspIdleCancel(PDEVICE_OBJECT DeviceObject, PIRP irp)
{
    PHCD_DEVICE_PDO pdo;
    PHCD_CONTROLLER hc;
    HCD_SUSP_ITAKEN taken;
    KIRQL listIrql;
    KIRQL oldIrql;
    ULONG prev;

    pdo = (PHCD_DEVICE_PDO)DeviceObject->DeviceExtension;
    IoReleaseCancelSpinLock(irp->CancelIrql);
    taken.Count = 0;
    (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
    hc = pdo->Controller;
    if (hc != NULL) {
        KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        if (pdo->IdleSlot == irp) {
            prev = pdo->IdleState;
            pdo->IdleSlot = NULL;
            pdo->IdleState = XHCI_SUSP_IDLE_NONE;
            hc->Core->Counters.IdleCancels++;
            if ((prev == XHCI_SUSP_IDLE_QUEUED ||
                 prev == XHCI_SUSP_IDLE_RETURNED) &&
                pdo->Device != NULL &&
                XhciSuspEpisodeEnds(XHCI_SUSP_EPI_CANCEL)) {
                hcdSuspIdleEndLocked(pdo->Device, &taken);
            }
        }
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        KeReleaseSpinLock(&hc->PdoListLock, listIrql);
    } else if (pdo->IdleSlot == irp) {
        pdo->IdleSlot = NULL;
        pdo->IdleState = XHCI_SUSP_IDLE_NONE;
    }
    (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
    (VOID)HcdCompleteIrp(irp, STATUS_CANCELLED, 0);
    (VOID)InterlockedDecrement((PLONG)&pdo->IdlePending);
    hcdSuspIFinish(&taken);
}

/*
 * IOCTL_INTERNAL_USB_SUBMIT_IDLE_NOTIFICATION at a stage A PDO (6.1 to
 * 6.4): refused, or held in HELD with its cancel routine, the callback
 * and its context copied. Returns 0 when the PDO is not eligible - a
 * hub, a composite parent, an unknown speed class, or the switch at 0:
 * today's hold (hcd_urb.c), its callback never called. SuperSpeed is
 * eligible since stage B (design record 14 section 8.2). The caller holds the PDO's Busy count and has
 * checked the controller and the callback. IRQL: <= DISPATCH_LEVEL.
 * Takes the controller lock and lets it go before any completion; the
 * caller (hcdIdleSubmit) holds no spin lock.
 */
ULONG HcdSuspIdleSubmit(PHCD_DEVICE_PDO pdo, PHCD_CONTROLLER hc, PIRP irp,
                        PVOID callback, PVOID context, NTSTATUS *status)
{
    KIRQL oldIrql;
    ULONG answer;
    ULONG back;

    if (!hcdSuspPdoEligible(hc, pdo)) {
        return 0;
    }
    back = 0;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    answer = XhciSuspIdleSubmit(0, 1, pdo->PwrClosed,
                                (pdo->IdleSlot != NULL ||
                                 pdo->IdleEntryOwned ||
                                 pdo->IdleIrp != NULL) ? 1UL : 0UL);
    if (answer == XHCI_SUSP_ST_PENDING) {
        pdo->IdleSlot = irp;
        pdo->IdleState = XHCI_SUSP_IDLE_HELD;
        pdo->IdleCb = callback;
        pdo->IdleCbContext = context;
        pdo->IdleOwed = 0;
        (VOID)InterlockedIncrement((PLONG)&pdo->IdlePending);
        IoMarkIrpPending(irp);
        (VOID)IoSetCancelRoutine(irp, hcdSuspIdleCancel);
        if (XhciSuspPublish(irp->Cancel,
                            irp->Cancel &&
                                IoSetCancelRoutine(irp, NULL) != NULL) ==
            XHCI_SUSP_PUB_TAKE_BACK) {
            pdo->IdleSlot = NULL;
            pdo->IdleState = XHCI_SUSP_IDLE_NONE;
            back = 1;
        }
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    if (answer == XHCI_SUSP_ST_PENDING) {
        XHCI_DBG_VALUE("hcd: idle notification held for stage A, port",
                       pdo->Port);
        HcdThreadWake(hc);
        if (back) {
            (VOID)HcdCompleteIrp(irp, STATUS_CANCELLED, 0);
            (VOID)InterlockedDecrement((PLONG)&pdo->IdlePending);
        }
        *status = STATUS_PENDING;
        return 1;
    }
    *status = HcdCompleteIrp(irp,
                             (answer == XHCI_SUSP_ST_BUSY)
                                 ? STATUS_DEVICE_BUSY
                                 : STATUS_NO_SUCH_DEVICE,
                             0);
    return 1;
}

/* A system power IRP at the PDO: its state published under the controller
 * lock, the lock batch formation and the claim read it under, and - a state
 * other than S0 (6.5's third trigger) - in the same hold its idle IRP settled
 * CANCELLED and the device's episode ended, so no fresh idle IRP is batched or
 * called on the old S0 (36.32). Returns 0, publishing nothing, when the
 * controller is released (the caller then writes the state). The caller holds
 * the PDO's Busy count. IRQL: PASSIVE_LEVEL. */
ULONG HcdSuspIdleSystem(PHCD_DEVICE_PDO pdo, SYSTEM_POWER_STATE state)
{
    PHCD_CONTROLLER hc;
    HCD_SUSP_ITAKEN taken;
    KIRQL listIrql;
    KIRQL oldIrql;

    hc = pdo->Controller;
    if (hc == NULL) {
        return 0;
    }
    taken.Count = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    pdo->Common.SystemPower = state;
    if (state != PowerSystemWorking) {
        hcdSuspIdleTriggerLocked(pdo, XHCI_SUSP_SET_SYSTEM, &taken);
        if (pdo->Device != NULL &&
            XhciSuspEpisodeEnds(XHCI_SUSP_EPI_SYSTEM)) {
            hcdSuspIdleEndLocked(pdo->Device, &taken);
        }
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    KeReleaseSpinLock(&hc->PdoListLock, listIrql);
    hcdSuspIFinish(&taken);
    return 1;
}

/*
 * Teardown's (e): every idle IRP and entry of the PDO's has let go of it
 * (IdlePending 0), after (a) to (d) have settled what is the bus's to
 * settle. What is left but a running callback is a completion already
 * under way - today's idle IRP's included - and is waited out as before. A
 * PnP caller (`mayWaitCallback`) waits for a running callback too, which
 * with the DMA-halt proof has nothing left in the bus to wait on - an
 * abandoned one, its controller released, included; a deletion does not
 * (it follows a REMOVE whose rundown finished, or is of a PDO PnP never
 * saw, which had no client to submit one). A running callback without the
 * proof (CommonBufferPinned now, or at the stop that abandoned it), or one
 * a deletion will not wait for: quarantine - 0 is returned, the PDO marked
 * and counted, and the caller keeps the object (4.4). The client cannot
 * be unloading under it then: a client lets go of its idle IRP before it
 * passes its REMOVE down, and that IRP completes only at the callback's
 * return (36.32). IRQL: PASSIVE_LEVEL.
 * Takes no lock (the PDO's Busy count only); the caller holds no spin lock (it
 * waits).
 */
ULONG HcdSuspIdleRundown(PHCD_DEVICE_PDO pdo, ULONG mayWaitCallback)
{
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    ULONG keep;

    while (pdo->IdlePending != 0) {
        (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
        hc = pdo->Controller;
        keep = (pdo->IdleRunning &&
                ((hc != NULL && hc->Core->CommonBufferPinned) || pdo->IdlePinned ||
                 !mayWaitCallback))
                   ? 1UL
                   : 0UL;
        if (keep && !pdo->IdleQuarantined) {
            pdo->IdleQuarantined = 1;
            if (hc != NULL) {
                (VOID)InterlockedIncrement(
                    (PLONG)&hc->Core->Counters.IdleQuarantined);
                XhciSuspNote(hc->Core, "idle.quarantine", pdo->Port);
            }
            XHCI_DBG_VALUE("hcd: idle rundown unfinished, PDO kept, port",
                           pdo->Port);
        }
        (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
        if (keep) {
            return 0;
        }
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    return 1;
}

/* The phase moved `from` -> `to` by `actor`, if it still reads `from`
 * and 4.4 allows the move. Returns whether it moved. IRQL: <=
 * DISPATCH_LEVEL.
 * Takes and lets go the context's own spin lock (cb->Lock); the caller holds
 * no spin lock. */
static ULONG hcdSuspCbMove(PHCD_SUSP_CB cb, ULONG actor, ULONG from,
                           ULONG to)
{
    KIRQL oldIrql;
    ULONG moved;

    KeAcquireSpinLock(&cb->Lock, &oldIrql);
    moved = (cb->Phase == from && XhciSuspPhaseAllowed(actor, from, to))
                ? 1UL
                : 0UL;
    if (moved) {
        cb->Phase = to;
    }
    KeReleaseSpinLock(&cb->Lock, oldIrql);
    return moved;
}

/* Teardown's IN_CALLBACK -> ABANDONED, with the stop's DMA-halt verdict
 * recorded on the callback's PDO in the same hold of the context's lock:
 * the thread's IN_CALLBACK -> RETURNING takes that lock, so the PDO's two
 * references hold it while it is written (36.32). IRQL: PASSIVE_LEVEL. */
static ULONG hcdSuspCbAbandon(PHCD_SUSP_CB cb, ULONG pinned)
{
    KIRQL oldIrql;
    ULONG moved;

    KeAcquireSpinLock(&cb->Lock, &oldIrql);
    moved = (cb->Phase == XHCI_SUSP_PH_IN_CALLBACK &&
             XhciSuspPhaseAllowed(XHCI_SUSP_ACTOR_TEARDOWN,
                                  XHCI_SUSP_PH_IN_CALLBACK,
                                  XHCI_SUSP_PH_ABANDONED))
                ? 1UL
                : 0UL;
    if (moved) {
        if (pinned) {
            cb->Pdo->IdlePinned = 1;
        }
        cb->Phase = XHCI_SUSP_PH_ABANDONED;
    }
    KeReleaseSpinLock(&cb->Lock, oldIrql);
    return moved;
}

/* IRQL: <= DISPATCH_LEVEL. Takes and lets go cb->Lock; the caller holds
 * no spin lock. */
static ULONG hcdSuspCbPhase(PHCD_SUSP_CB cb)
{
    KIRQL oldIrql;
    ULONG phase;

    KeAcquireSpinLock(&cb->Lock, &oldIrql);
    phase = cb->Phase;
    KeReleaseSpinLock(&cb->Lock, oldIrql);
    return phase;
}

/*
 * CLAIMING (6.3): the queue's head entry taken and claimed by the three-way
 * claim. Returns 0 for an empty queue, else the claim's answer: RUN with
 * the callback copied into the context; SKIP with the IRP taken CANCELLED
 * and the episode ended; LET_GO. The entry's reference is taken to drop
 * unless the callback runs. Takes PdoListLock, then the controller lock,
 * for the device's chain, and lets both go; the caller holds no spin lock.
 * IRQL: PASSIVE_LEVEL, the callback thread.
 */
static ULONG hcdSuspCbClaim(PHCD_CONTROLLER hc, PHCD_SUSP_CB cb,
                            PHCD_SUSP_ITAKEN t)
{
    XHCI_SUSP_CLAIM_IN in;
    PHCD_DEVICE_PDO pdo;
    PLIST_ENTRY entry;
    KIRQL listIrql;
    KIRQL oldIrql;
    PIRP irp;
    ULONG answer;

    KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    if (IsListEmpty(&hc->IdleQueue)) {
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        KeReleaseSpinLock(&hc->PdoListLock, listIrql);
        return 0;
    }
    entry = RemoveHeadList(&hc->IdleQueue);
    pdo = CONTAINING_RECORD(entry, HCD_DEVICE_PDO, IdleEntry);
    pdo->IdleQueued = 0;
    irp = pdo->IdleSlot;
    in.IdleState = pdo->IdleState;
    in.EntryBatch = pdo->IdleEntryBatch;
    in.BatchCur = pdo->IdleBatchCur;
    in.Started = pdo->PwrStarted;
    in.Closed = pdo->PwrClosed;
    in.PwrState = pdo->PwrState;
    in.SystemS0 = (pdo->Common.SystemPower == PowerSystemWorking) ? 1UL : 0UL;
    in.EntryEpoch = pdo->IdleEntryEpoch;
    in.Epoch = hc->Core->PowerEpoch;
    in.SlotFull = (irp != NULL) ? 1UL : 0UL;
    in.Owned = (irp != NULL && IoSetCancelRoutine(irp, NULL) != NULL)
                   ? 1UL
                   : 0UL;
    answer = XhciSuspIdleClaim(&in);
    if (answer == XHCI_SUSP_CLAIM_RUN) {
        pdo->IdleState = XHCI_SUSP_IDLE_RUNNING;
        pdo->IdleRunning = 1;
        pdo->IdleOwed = 0;
        cb->Pdo = pdo;
        cb->Irp = irp;
        cb->Batch = pdo->IdleEntryBatch;
        cb->Callback = (HCD_SUSP_IDLE_CALLBACK)pdo->IdleCb;
        cb->Context = pdo->IdleCbContext;
        hc->Core->Counters.IdleCalls++;
        hc->Core->SuspNoteCallPort = pdo->Port;
    } else {
        pdo->IdleEntryOwned = 0;
        if (answer == XHCI_SUSP_CLAIM_SKIP) {
            pdo->IdleSlot = NULL;
            pdo->IdleState = XHCI_SUSP_IDLE_NONE;
            hc->Core->Counters.IdleSkips++;
            hcdSuspITake(t, pdo, irp, STATUS_CANCELLED);
            if (pdo->Device != NULL &&
                XhciSuspEpisodeEnds(XHCI_SUSP_EPI_SKIP)) {
                hcdSuspIdleEndLocked(pdo->Device, t);
            }
        }
        hcdSuspITake(t, pdo, NULL, STATUS_SUCCESS);
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    KeReleaseSpinLock(&hc->PdoListLock, listIrql);
    return answer;
}

/*
 * RETURNING (6.4, 6.5): the callback has returned. The IRP the thread owns
 * is settled by what reached it meanwhile - its cancel first, then the
 * strongest owed trigger - or else becomes RETURNED and is re-published
 * by 4.2's handshake, irp->Cancel tested. An episode that ended while it
 * ran settles its RETURNED siblings in D1 or D2 now (the link ACTIVE),
 * and a cancel found now ends it. The entry's reference is taken to drop.
 * IRQL: PASSIVE_LEVEL, the callback thread.
 * Takes PdoListLock, then the controller lock, and lets both go; the caller
 * holds no spin lock.
 */
static VOID hcdSuspCbReturned(PHCD_CONTROLLER hc, PHCD_SUSP_CB cb,
                              PHCD_SUSP_ITAKEN t)
{
    PHCD_DEVICE_PDO pdo;
    PHCD_DEVICE_PDO sib;
    PHCD_USB_DEVICE dev;
    KIRQL listIrql;
    KIRQL oldIrql;
    PIRP irp;
    ULONG trigger;
    ULONG st;
    ULONG ended;

    pdo = cb->Pdo;
    irp = cb->Irp;
    ended = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Core->Counters.IdleReturns++;
    pdo->IdleRunning = 0;
    pdo->IdleEntryOwned = 0;
    trigger = irp->Cancel ? XHCI_SUSP_SET_CANCEL : pdo->IdleOwed;
    pdo->IdleOwed = 0;
    st = (trigger != 0)
             ? XhciSuspIdleSettle(trigger, XHCI_SUSP_IDLE_RETURNED,
                                  pdo->PwrState)
             : XHCI_SUSP_ST_NONE;
    if (st != XHCI_SUSP_ST_NONE) {
        pdo->IdleSlot = NULL;
        pdo->IdleState = XHCI_SUSP_IDLE_NONE;
        hcdSuspITake(t, pdo, irp, hcdSuspIdleStatus(st));
        ended = (trigger == XHCI_SUSP_SET_CANCEL) ? 1UL : 0UL;
    } else {
        pdo->IdleState = XHCI_SUSP_IDLE_RETURNED;
        (VOID)IoSetCancelRoutine(irp, hcdSuspIdleCancel);
        if (XhciSuspPublish(irp->Cancel,
                            irp->Cancel &&
                                IoSetCancelRoutine(irp, NULL) != NULL) ==
            XHCI_SUSP_PUB_TAKE_BACK) {
            pdo->IdleSlot = NULL;
            pdo->IdleState = XHCI_SUSP_IDLE_NONE;
            hcdSuspITake(t, pdo, irp, STATUS_CANCELLED);
            ended = 1;
        }
    }
    dev = pdo->Device;
    if (dev != NULL) {
        if (ended && XhciSuspEpisodeEnds(XHCI_SUSP_EPI_CANCEL)) {
            hcdSuspIdleEndLocked(dev, t);
        } else if (pdo->IdleBatchCur != cb->Batch &&
                   dev->Susp.State == XHCI_SUSP_ACTIVE) {
            /* Ended while the callback ran: its siblings' settlement was
             * left to this return (hcdSuspIdleEndLocked). */
            for (sib = hcdSuspPdo(HcdDevicePdoOf(dev)); sib != NULL;
                 sib = sib->Sibling) {
                hcdSuspIdleTriggerLocked(sib, XHCI_SUSP_SET_EPISODE, t);
            }
        }
    }
    hcdSuspITake(t, pdo, NULL, STATUS_SUCCESS);
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    KeReleaseSpinLock(&hc->PdoListLock, listIrql);
}

/*
 * The callback thread (6.1, 4.4): one per controller while the switch is
 * on, calling one callback at a time at PASSIVE_LEVEL with no bus lock or
 * gate held. It dequeues and claims only in CLAIMING, which it wins from
 * IDLE before it looks at the queue; failing that (EXITING), it leaves.
 * Abandoned by a teardown in a callback (its IN_CALLBACK -> RETURNING
 * fails), it touches nothing of the controller: it completes the IRP it
 * owns CANCELLED, lets go of the PDO's two references and leaves; the
 * unload waits for it and frees its context (HcdSuspDriverUnload).
 * IRQL: PASSIVE_LEVEL (a system thread).
 */
static VOID NTAPI hcdSuspCbThread(PVOID context)
{
    PHCD_SUSP_CB cb;
    PHCD_CONTROLLER hc;
    HCD_SUSP_ITAKEN taken;
    PHCD_DEVICE_PDO pdo;
    ULONG answer;
    ULONG more;

    cb = (PHCD_SUSP_CB)context;
    more = 0;
    taken.Count = 0;
    for (;;) {
        if (!more) {
            (VOID)KeWaitForSingleObject(&cb->Wake, Executive, KernelMode,
                                        FALSE, NULL);
        }
        more = 0;
        if (!hcdSuspCbMove(cb, XHCI_SUSP_ACTOR_THREAD, XHCI_SUSP_PH_IDLE,
                           XHCI_SUSP_PH_CLAIMING)) {
            break;
        }
        hc = cb->Hc;
        answer = hcdSuspCbClaim(hc, cb, &taken);
        if (answer != XHCI_SUSP_CLAIM_RUN) {
            (VOID)hcdSuspCbMove(cb, XHCI_SUSP_ACTOR_THREAD,
                                XHCI_SUSP_PH_CLAIMING, XHCI_SUSP_PH_IDLE);
            hcdSuspIFinish(&taken);
            more = (answer != 0) ? 1UL : 0UL;
            continue;
        }
        XhciSuspNote(hc->Core, "idle.call", hc->Core->SuspNoteCallPort);
        (VOID)hcdSuspCbMove(cb, XHCI_SUSP_ACTOR_THREAD,
                            XHCI_SUSP_PH_CLAIMING, XHCI_SUSP_PH_IN_CALLBACK);
        cb->Callback(cb->Context);
        if (!hcdSuspCbMove(cb, XHCI_SUSP_ACTOR_THREAD,
                           XHCI_SUSP_PH_IN_CALLBACK,
                           XHCI_SUSP_PH_RETURNING)) {
            /* ABANDONED (4.4): nothing of the controller is touched. The
             * callback has returned, so the rundown waits for the
             * completion below rather than quarantine past it (36.32). */
            pdo = cb->Pdo;
            pdo->IdleRunning = 0;
            (VOID)HcdCompleteIrp(cb->Irp, STATUS_CANCELLED, 0);
            (VOID)InterlockedDecrement((PLONG)&pdo->IdlePending);
            (VOID)InterlockedDecrement((PLONG)&pdo->IdlePending);
            break;
        }
        hcdSuspCbReturned(hc, cb, &taken);
        (VOID)hcdSuspCbMove(cb, XHCI_SUSP_ACTOR_THREAD,
                            XHCI_SUSP_PH_RETURNING, XHCI_SUSP_PH_IDLE);
        hcdSuspIFinish(&taken);
        more = 1;
    }
    (VOID)KeSetEvent(&cb->Exited, IO_NO_INCREMENT, FALSE);
#if defined(_M_IX86)
    /* 98 SE and ME: the flag the joins poll, set from outside the image
     * (record 15 section 4.5.22); nothing here reads the controller, which
     * an abandoned context may have outlived. Wherever the creation took
     * no reference of the thread's object, an answer not NT, unsure as
     * well (design record 0025, sections 9.3 and 9.4). */
    if (!RdcuPlatIsNt()) {
        HcdThreadEnd9x(HCD_END9X_CALLBACK, NULL, (PLONG)&cb->ExitFlag);
    }
#endif
    (VOID)InterlockedExchange((PLONG)&cb->ExitFlag, 1);
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

/* The thread's exit waited for (36.32): on NT its object; on 9x, where a
 * thread-object wait faults and an event wait may return 0xFFFFFFFF
 * unsatisfied (win98-wdm.md), the flag the thread sets last, polled at 1 ms,
 * set by a call chained into PsTerminateSystemThread (HcdThreadEnd9x,
 * record 15 section 4.5.22). IRQL: PASSIVE_LEVEL.
 * Takes no lock; the caller holds no spin lock (it waits). */
static VOID hcdSuspCbExitWait(PHCD_SUSP_CB cb)
{
    LARGE_INTEGER due;

    if (cb->ThreadObject != NULL) {
        while (KeWaitForSingleObject(cb->ThreadObject, Executive, KernelMode,
                                     FALSE, NULL) != STATUS_SUCCESS) {
            HcdRelativeMs(&due, 1);
            (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
        }
        ObDereferenceObject(cb->ThreadObject);
        cb->ThreadObject = NULL;
        return;
    }
    while (cb->ExitFlag == 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}

/* Contexts whose thread a teardown abandoned in a callback, each with its
 * thread object on NT: the unload waits each thread out before the image
 * goes, then frees the context (4.4's driver-global list). */
static KSPIN_LOCK hcdSuspAbandonLock;
static PHCD_SUSP_CB hcdSuspAbandoned;

/* IRQL: PASSIVE_LEVEL (DriverEntry).
 * Takes no lock: it initializes hcdSuspAbandonLock. */
VOID HcdSuspDriverInit(VOID)
{
    KeInitializeSpinLock(&hcdSuspAbandonLock);
    hcdSuspAbandoned = NULL;
}

/* IRQL: PASSIVE_LEVEL (the driver's unload, every device object gone).
 * Takes and lets go hcdSuspAbandonLock for each context; none is held at
 * entry. */
VOID HcdSuspDriverUnload(VOID)
{
    PHCD_SUSP_CB cb;
    KIRQL oldIrql;

    for (;;) {
        KeAcquireSpinLock(&hcdSuspAbandonLock, &oldIrql);
        cb = hcdSuspAbandoned;
        if (cb != NULL) {
            hcdSuspAbandoned = cb->Next;
        }
        KeReleaseSpinLock(&hcdSuspAbandonLock, oldIrql);
        if (cb == NULL) {
            return;
        }
        hcdSuspCbExitWait(cb);
        HcdPoolFree(cb);
    }
}

/* The thread joined as the controller thread is (hcd_ctl.c: its object
 * on NT, the event on 9x), then the context freed. IRQL: PASSIVE_LEVEL.
 * Takes no lock; the caller holds no spin lock (it waits). */
static VOID hcdSuspCbJoin(PHCD_SUSP_CB cb)
{
    (VOID)KeSetEvent(&cb->Wake, IO_NO_INCREMENT, FALSE);
    hcdSuspCbExitWait(cb);
    HcdPoolFree(cb);
}

/*
 * Teardown's step (1) (4.4): every unclaimed entry taken off the queue,
 * its IRP settled by the three-way claim (claimed: CANCELLED; cancel-owned
 * or empty: left) and its reference let go, so no PDO waits on an entry
 * behind a callback that does not return. IRQL: PASSIVE_LEVEL.
 * Takes and lets go the controller lock once per round; the caller holds
 * no spin lock (the completions run outside it).
 */
static VOID hcdSuspCbDetach(PHCD_CONTROLLER hc)
{
    HCD_SUSP_ITAKEN taken;
    PHCD_DEVICE_PDO pdo;
    PLIST_ENTRY entry;
    KIRQL oldIrql;
    PIRP irp;
    ULONG more;

    do {
        taken.Count = 0;
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        while (!IsListEmpty(&hc->IdleQueue) &&
               taken.Count + 2 <= HCD_SUSP_ITAKE_MAX) {
            entry = RemoveHeadList(&hc->IdleQueue);
            pdo = CONTAINING_RECORD(entry, HCD_DEVICE_PDO, IdleEntry);
            pdo->IdleQueued = 0;
            pdo->IdleEntryOwned = 0;
            pdo->IdleBatchCur = 0;
            irp = pdo->IdleSlot;
            if (irp != NULL && pdo->IdleState == XHCI_SUSP_IDLE_QUEUED &&
                XhciSuspClaim(1, IoSetCancelRoutine(irp, NULL) != NULL)) {
                pdo->IdleSlot = NULL;
                pdo->IdleState = XHCI_SUSP_IDLE_NONE;
                hcdSuspITake(&taken, pdo, irp, STATUS_CANCELLED);
            }
            hcdSuspITake(&taken, pdo, NULL, STATUS_SUCCESS);
        }
        more = IsListEmpty(&hc->IdleQueue) ? 0UL : 1UL;
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        hcdSuspIFinish(&taken);
    } while (more);
}

/*
 * The callback thread started (6.1): only while the switch is on, so the
 * switch at 0 creates nothing. Referenced on NT as the controller thread
 * is (hcd_ctl.c). Without it no batch is formed (hcdSuspIdleBatchLocked)
 * and a stage A idle IRP stays HELD until its own settlement. IRQL:
 * PASSIVE_LEVEL, the start. Takes no spin lock itself (a note it logs
 * takes the controller lock and lets it go); its caller, the start body
 * under the door gate, holds no spin lock.
 */
NTSTATUS HcdSuspCbStart(PHCD_CONTROLLER hc)
{
    PHCD_SUSP_CB cb;
    HANDLE handle;
    NTSTATUS status;
    PUCHAR p;
    ULONG i;
    ULONG failed;

    InitializeListHead(&hc->IdleQueue);
    hc->SuspCb = NULL;
    hc->Core->SuspNotes = 0;
    if (!hc->Core->SuspOn) {
        return STATUS_SUCCESS;
    }
    cb = (PHCD_SUSP_CB)HcdPoolAlloc(sizeof(HCD_SUSP_CB));
    if (cb == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    p = (PUCHAR)cb;
    for (i = 0; i < sizeof(HCD_SUSP_CB); i++) {
        p[i] = 0;
    }
    KeInitializeSpinLock(&cb->Lock);
    KeInitializeEvent(&cb->Wake, SynchronizationEvent, FALSE);
    KeInitializeEvent(&cb->Exited, NotificationEvent, FALSE);
    cb->Phase = XHCI_SUSP_PH_IDLE;
    cb->Hc = hc;
    status = PsCreateSystemThread(&handle, THREAD_ALL_ACCESS, NULL, NULL, NULL,
                                  hcdSuspCbThread, cb);
    if (!NT_SUCCESS(status)) {
        HcdPoolFree(cb);
        return status;
    }
    if (RdcuPlatIsNt()) {
        /* Task 50.27: the reference retried until had, as the controller
         * thread's (hcd_ctl.c, HcdThreadReference), so the stop and the
         * unload's abandoned list always join on the object. */
        failed = HcdThreadReference(hc, handle, &cb->ThreadObject,
                                    "susp.cb.ref.fail",
                                    L"RdcUsbQemuThreadRefCb");
        if (failed != 0) {
            XhciLogNote(&hc->Core->Hc, "susp.cb.ref.retry", failed);
        }
    } else {
        (VOID)ZwClose(handle);
    }
    hc->SuspCb = cb;
    return STATUS_SUCCESS;
}

/*
 * The callback thread stopped by teardown's handoff (4.4), once the enum
 * thread has exited and the devices have gone (their slots settled at the
 * unlink): (1) the unclaimed entries detached; (2) IDLE -> EXITING won:
 * the thread joined and its context freed; (3) IN_CALLBACK -> ABANDONED
 * won: the context and its thread go to the abandoned list and the
 * controller lets go of them; (4) CLAIMING or RETURNING, which never
 * block: waited out, then from (1) again; (5) after (2) or (3), (1) once
 * more. IRQL: PASSIVE_LEVEL, the stop.
 * Takes and lets go hcdSuspAbandonLock and, through hcdSuspCbDetach, the
 * controller lock; the caller holds no spin lock.
 */
VOID HcdSuspCbStop(PHCD_CONTROLLER hc)
{
    PHCD_SUSP_CB cb;
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG phase;

    cb = hc->SuspCb;
    if (cb == NULL) {
        return;
    }
    for (;;) {
        hcdSuspCbDetach(hc);
        phase = hcdSuspCbPhase(cb);
        switch (XhciSuspHandoff(phase)) {
        case XHCI_SUSP_HAND_EXIT:
            if (!hcdSuspCbMove(cb, XHCI_SUSP_ACTOR_TEARDOWN, phase,
                               XHCI_SUSP_PH_EXITING)) {
                continue;
            }
            hcdSuspCbDetach(hc);
            hc->SuspCb = NULL;
            hcdSuspCbJoin(cb);
            return;
        case XHCI_SUSP_HAND_ABANDON:
            if (!hcdSuspCbAbandon(cb, hc->Core->CommonBufferPinned)) {
                continue;
            }
            hcdSuspCbDetach(hc);
            hc->SuspCb = NULL;
            hc->Core->Counters.IdleAbandoned++;
            XhciSuspNote(hc->Core, "idle.abandon", hc->Core->Counters.IdleAbandoned);
            KeAcquireSpinLock(&hcdSuspAbandonLock, &oldIrql);
            cb->Next = hcdSuspAbandoned;
            hcdSuspAbandoned = cb;
            KeReleaseSpinLock(&hcdSuspAbandonLock, oldIrql);
            return;
        case XHCI_SUSP_HAND_WAIT:
            HcdRelativeMs(&due, 1);
            (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
            continue;
        default:
            /* Not reached: only this teardown moves the phase to EXITING
             * or ABANDONED. */
            hc->SuspCb = NULL;
            return;
        }
    }
}

#if defined(XHCI_FLAVOUR_QEMU)
/*
 * Leg T3's first reading (record 15 section 7.2.12), the stop's very first
 * step, before the finer timer's bar: each PDO whose slot still holds a
 * pended Dx - its serial, the D-state and PowerPending. IRQL:
 * PASSIVE_LEVEL; takes PdoListLock, then the controller lock.
 */
VOID HcdSuspQemuStopNote(PHCD_CONTROLLER hc)
{
    PHCD_USB_DEVICE dev;
    PHCD_DEVICE_PDO pdo;
    KIRQL listIrql;
    KIRQL oldIrql;
    ULONG slot;

    KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    for (slot = 1; slot <= XHCI_MAX_SLOTS; slot++) {
        dev = hc->Core->SlotDevice[slot];
        for (pdo = (dev != NULL) ? hcdSuspPdo(HcdDevicePdoOf(dev)) : NULL; pdo != NULL;
             pdo = pdo->Sibling) {
            if (pdo->PwrIrp != NULL && pdo->PwrWanted != XHCI_SUSP_D0) {
                XhciLogNoteLocked(&hc->Core->Hc, "qemu.stop.dx",
                                  ((pdo->Serial & 0xFFFFUL) << 16) |
                                      ((pdo->PwrWanted & 0xFFUL) << 8) |
                                      ((ULONG)pdo->PowerPending & 0xFFUL));
            }
        }
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    KeReleaseSpinLock(&hc->PdoListLock, listIrql);
}
#endif
