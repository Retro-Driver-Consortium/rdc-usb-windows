/*
 * hcd_msg4.c - XhciInterruptMode 4's lifetime (design record 15 sections
 * 4.5.3 to 4.5.9 and 4.5.16; roadmap-usb4 task 49.24): the refusal table
 * and the image kept, the connection's outcome, the readiness flag's one
 * wrapper and the bar on re-enabling, the start's No Op by interrupt, the
 * release, the D3 and D0 steps, the lost connection, the
 * stranded-event watchdog's judge, and a refused start's record in the
 * driver key (section 4.5.20, task 50.4). The seam is hcd_msgnt.c (msi4nt, 2000
 * to XP x64); this file does not include its header. On 98 SE and ME mode
 * 4 runs as 0 (hcd_ctl.c, hcdSettleDelivery).
 *
 * Every function names its IRQL; the controller lock is
 * XhciControllerLockAcquire's, the image lock HcdMsg4Lock (a
 * synchronization event used as a mutex, PASSIVE_LEVEL only).
 */

#include "rdcu_hcd.h"
#include "rdcu_coex.h"
#include "xhci_hw.h"
#include "rdcu_verpk.h"
#include "rdcu_m4gate.h"

/* msi4nt's statuses this file names. */
#define HCD_MSG4_OK                 0UL
#define HCD_MSG4_BRAKED             13UL

/* The image's lock and refusal table (section 4.5.4). The table outlives
 * every device object: the image is kept when an entry is made. */
static KEVENT HcdMsg4Lock;
static XHCI_MSG4_REFUSALS HcdMsg4Table;

/* IRQL: PASSIVE_LEVEL, DriverEntry.
 * Takes no lock: nothing else of the driver runs yet.
 */
VOID HcdMsg4Init(VOID)
{
    KeInitializeEvent(&HcdMsg4Lock, SynchronizationEvent, TRUE);
    HcdMsg4Table.Count = 0;
    HcdMsg4Table.Latched = 0;
}

/* IRQL: PASSIVE_LEVEL.
 * Takes the image lock HcdMsg4Lock (an event used as a mutex, waited for)
 * and keeps it until hcdMsg4LockLeave; the caller holds no spin lock.
 */
static VOID hcdMsg4LockEnter(VOID)
{
    (VOID)HcdWaitEvent(&HcdMsg4Lock, 0);
}

/* IRQL: <= DISPATCH_LEVEL.
 * Lets go the image lock HcdMsg4Lock, which the caller holds; takes no other
 * lock.
 */
static VOID hcdMsg4LockLeave(VOID)
{
    (VOID)KeSetEvent(&HcdMsg4Lock, IO_NO_INCREMENT, FALSE);
}

/* The platform answer, not WDM 1.10 (design record 0025): Windows 95
 * under WINWDM.386 answers 1.0 and is VMM, NT 3.1 to 4.0 under
 * WDMHOST.SYS answer 1.10, or 1.0 when lowered, and are NT (design record
 * 0009, section 13). NT 6 by RdcuCoexNt6: NT 3.1 to 4.0 under the host's
 * 6.00 option stay NT 5 here, as they are without it (design record 0025,
 * section 5). IRQL: PASSIVE_LEVEL.
 * Takes no lock.
 */
ULONG HcdMsg4SystemClass(VOID)
{
    return RdcuM4SystemClass(
        RdcuPlatIsNt() ? 1UL : 0UL,
        RdcuCoexNt6(RdcuPlatIsNt() ? 1U : 0U,
                    IoIsWdmVersionAvailable(6, 0) ? 1U : 0U,
                    HcdPoolLegacyNt() ? 1U : 0U)
            ? 1UL
            : 0UL);
}

/* A connection, or on NT 5 a claim the query-stop's release left without
 * one. IRQL: any.
 * Takes no lock: two plain reads, so the caller may hold the controller lock
 * or none.
 */
ULONG HcdMsg4Live(PHCD_CONTROLLER hc)
{
    return (hc->Msg4Info != NULL || hc->Msg4ClaimHeld) ? 1UL : 0UL;
}

/* Enters this function in the table and keeps the image (section 4.5.4).
 * IRQL: PASSIVE_LEVEL.
 * Takes and lets go the image lock HcdMsg4Lock; the caller holds no spin
 * lock.
 */
VOID HcdMsg4EnterRefusal(PHCD_CONTROLLER hc)
{
    ULONG full;

    hcdMsg4LockEnter();
    full = XhciMsg4RefusalAdd(&HcdMsg4Table, hc->Msg4BdfKnown, hc->Msg4Bdf)
               ? 0UL
               : 1UL;
    hc->Core->Counters.Msg4Refused = XhciMsg4RefusalCount(&HcdMsg4Table);
    hcdMsg4LockLeave();
    HcdDmaKeepImage();
    XhciLogNote(&hc->Core->Hc, "msg4.quarantine",
                (full << 31) | (hc->Msg4BdfKnown << 30) | hc->Msg4Bdf);
}

/* IRQL: PASSIVE_LEVEL.
 * Takes and lets go the image lock HcdMsg4Lock (twice); the caller holds no
 * spin lock.
 */
ULONG HcdMsg4StartRefused(PHCD_CONTROLLER hc)
{
    ULONG empty;
    ULONG known;
    ULONG bdf;
    ULONG matches;
    ULONG refused;

    hcdMsg4LockEnter();
    empty = (HcdMsg4Table.Count == 0 && !HcdMsg4Table.Latched) ? 1UL : 0UL;
    hc->Core->Counters.Msg4Refused = XhciMsg4RefusalCount(&HcdMsg4Table);
    hcdMsg4LockLeave();
    if (empty) {
        return 0;
    }
    bdf = 0;
    matches = 0;
    known = HcdCtlMsg4Location(hc, &bdf, &matches);
    hcdMsg4LockEnter();
    /* A location that cannot be read now could be the refused one. */
    refused = known ? XhciMsg4Refused(&HcdMsg4Table, 1, bdf) : 1UL;
    hcdMsg4LockLeave();
    if (refused) {
        XhciLogNote(&hc->Core->Hc, "msg4.refused", (known << 30) | bdf);
    }
    return refused;
}

/* ------------------------------------------------------------------ */
/* The readiness flag and the bar (sections 4.5.4 and 4.5.5)            */
/* ------------------------------------------------------------------ */

/* The flag's one write, under the ISR's exclusion. 0 when a set could
 * not be made (a clear is always published). IRQL: PASSIVE_LEVEL.
 * Takes no lock itself: HcdMsgNtSync takes the interrupt object's spin lock;
 * the caller holds no controller lock.
 */
static ULONG hcdMsg4SetReady(PHCD_CONTROLLER hc, LONG ready)
{
    return HcdMsgNtSync(hc, ready);
}

/* 0 when the flag could not be set: the caller then enables nothing.
 * IRQL: PASSIVE_LEVEL.
 * Takes and lets go the controller lock around the bar and the interrupter's
 * flag, after the flag's sync took the interrupt object's lock; the caller
 * holds no controller lock.
 */
ULONG HcdMsg4Open(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    if (!HcdMsg4Live(hc) || hc->Msg4Lost != HCD_MSG4_LOST_NONE ||
        hc->Msg4Gone) {
        return 0;
    }
    if (!hcdMsg4SetReady(hc, 1)) {
        XhciLogNote(&hc->Core->Hc, "msg4.ready.failed", 1);
        return 0;
    }
    if (hc->Msg4Gone) {
        /* A removal came between the test above and the set: the sync
         * routine left the flag clear. */
        XhciLogNote(&hc->Core->Hc, "msg4.ready.failed", 2);
        return 0;
    }
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    if (hc->Core->Hc.IntrBarred) {
        /* A removal finished its close after the tests above: the bar it
         * published stands. */
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        XhciLogNote(&hc->Core->Hc, "msg4.ready.failed", 3);
        return 0;
    }
    hc->Msg4Barred = 0;
    hc->Core->Hc.Flags |= XHCI_EXT_FLAG_INTERRUPTS;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    return 1;
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock; the caller holds no spin lock, only the door gate (the
 * start, before the connection
 * exists).
 */
VOID HcdMsg4StartReset(PHCD_CONTROLLER hc)
{
    hc->Msg4Kernel = 0;
    hc->Msg4Data = 0;
    hc->Msg4StrayTripped = 0;
    hc->Msg4LookAt = 0;
    hc->Msg4InjectNow = 0;
    hc->Msg4IdImplemented = 0;
    hc->Msg4Ready = 0;
    hc->Msg4Barred = 0;
    hc->Msg4Lost = HCD_MSG4_LOST_NONE;
    hc->Msg4LostDone = 0;
    hc->Msg4QueryReleased = 0;
    hc->Msg4Halted = 0;
    hc->Msg4NoOpPassed = 0;
    hc->Msg4StrayRun = 0;
    hc->Msg4Removal = 0;
    hc->Msg4Gone = 0;
    hc->Core->Hc.IntrBarred = 0;
    HcdMsg4JudgeFresh(hc->Core);
}

/* IRQL: PASSIVE_LEVEL.
 * Takes and lets go the controller lock for the bar, then the interrupt
 * object's lock in the flag's sync; the caller holds no controller lock.
 */
VOID HcdMsg4Close(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Msg4Barred = 1;
    hc->Core->Hc.Flags &= ~XHCI_EXT_FLAG_INTERRUPTS;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    (VOID)hcdMsg4SetReady(hc, 0);
}

/* ------------------------------------------------------------------ */
/* The connection (sections 4.5.3 and 4.5.7)                           */
/* ------------------------------------------------------------------ */

/* A start refused: the delivery none, the reason and the status kept.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock itself; the caller holds no spin lock.
 */
static NTSTATUS hcdMsg4Refuse(PHCD_CONTROLLER hc, ULONG reason)
{
    hc->PollDelivery = XHCI_POLL_DELIVERY_NONE;
    hc->PollReason = reason;
    hc->Core->Counters.IntrDelivery = hc->PollDelivery;
    hc->Core->Counters.IntrReason = reason;
    hc->MsgConnectStatus = (NTSTATUS)hc->Msg4Status;
    HcdMsiCountersStart(hc);
    XhciLogNote(&hc->Core->Hc, "msg4.status", hc->Msg4Status);
    XhciLogNote(&hc->Core->Hc, "intr.delivery", hc->PollDelivery);
    XhciLogNote(&hc->Core->Hc, "intr.reason", hc->PollReason);
    return STATUS_DEVICE_CONFIGURATION_ERROR;
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock itself; the caller holds no spin lock.
 */
NTSTATUS HcdMsg4RefuseStart(PHCD_CONTROLLER hc, ULONG reason, ULONG status)
{
    hc->Msg4Status = status;
    return hcdMsg4Refuse(hc, reason);
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock itself (msi4nt's library is taken under HcdMsgNtLock inside
 * HcdMsgNtConnect); the caller holds no spin lock.
 */
NTSTATUS HcdMsg4Connect(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    NTSTATUS status;
    ULONG step;
    ULONG detail;
    ULONG reason;

    ext = &hc->Core->Hc;
#if defined(XHCI_FLAVOUR_QEMU)
    hc->QemuMsg4Fail = 0;
    (VOID)HcdCtlQemuReadDword(hc, L"RdcUsbQemuMsg4Fail", &hc->QemuMsg4Fail);
    XhciLogNote(ext, "qemu.inj.msg4", hc->QemuMsg4Fail);
#endif
    hc->Msg4Info = NULL;
    hc->Msg4SyncObject = NULL;
    hc->Msg4Ready = 0;
    hc->Msg4Barred = 1;
    hc->Msg4Lost = HCD_MSG4_LOST_NONE;
    hc->Msg4LostDone = 0;
    hc->Msg4QueryReleased = 0;
    hc->Msg4Halted = 0;
    hc->Msg4NoOpPassed = 0;
    hc->Msg4StrayRun = 0;
    hc->Msg4Status = 0;
    hc->Msg4BdfKnown = 0;
    hc->Msg4Bdf = 0;
    HcdMsg4JudgeFresh(hc->Core);

    /* The quiet step (section 4.5.3): the decode, the handoff and the
     * mask before anything is connected. */
    /* Design record 15 section 4.5.3 needs the mapped BAR now, before
     * the contract's start: xhci_adapt.c at core 84efca24, lines 1370
     * and 1432-1433, later writes these same Windows[0] values. The
     * adapter's Mapped and Started guards still own the lifetime. */
    (VOID)XhciMsg4Window(hc->BarVa, hc->BarLength,
                          &ext->ResourceBase, &ext->IoSpaceLength);
    detail = 0;
    step = XhciQuietController(ext, &detail);
    XhciLogNote(ext, "msg4.quiet", (step << 24) | (detail & 0x00FFFFFFUL));
    if (step != 0) {
        hc->Msg4Status = HCD_MSG4_ST_QUIET | (step & 0xFFUL);
        return hcdMsg4Refuse(hc, XHCI_POLL_R_MSG4_REFUSED);
    }

    switch (hc->Msg4System) {
    case XHCI_MSG4_SYS_NT5:
        XhciLogNote(ext, "msg4.system", XHCI_MSG4_SYS_NT5);
        reason = XHCI_POLL_R_MSG4_REFUSED;
        hc->Msg4Status = HcdMsgNtConnect(hc, 0, &reason);
        if (hc->Msg4Status != HCD_MSG4_OK) {
            if (hc->Msg4Info != NULL) {
                XhciLogNote(ext, "msg4.connect.live", hc->Msg4Status);
            }
            status = hcdMsg4Refuse(hc, reason);
            break;
        }
        hc->MsgRoutines = HCD_MSI_ROUTINES_MSI4NT;
        status = STATUS_SUCCESS;
        break;
    default:
        status = hcdMsg4Refuse(hc, XHCI_POLL_R_MSG4_NO_SYSTEM);
        break;
    }
    if (!NT_SUCCESS(status)) {
        return status;
    }
    /* The outcome: the capability read gives the delivery, reason 21
     * kept; the message's route is not the line's (task 36.3 leaves it
     * alone); the core's start waives the interrupt resource. */
    hc->MsgConnected = 1;
    hc->MsgConnectStatus = STATUS_SUCCESS;
    hc->MsgCapability = HcdCtlMsgCapability(hc);
    hc->PollDelivery = hc->MsgCapability;
    hc->IntDelivery = XHCI_PIRQ_DELIVERY_MESSAGE;
    ext->Msg4NoLine = 1;
    hc->Core->Counters.IntrDelivery = hc->PollDelivery;
    hc->Core->Counters.IntrReason = hc->PollReason;
    HcdMsiCountersStart(hc);
    XhciLogNote(ext, "msg4.status", hc->Msg4Status);
    XhciLogNote(ext, "intr.delivery", hc->PollDelivery);
    return STATUS_SUCCESS;
}

/* The settings hook follows the reset but precedes the core's signatures,
 * which XhciLogNote requires. Append to the ring under the same lock.
 * IRQL: PASSIVE_LEVEL. The caller holds the power gate and no spin lock.
 * Takes the controller lock and lets it go before returning.
 */
VOID HcdMsg4NoteStart(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    XHCI_LOCK_WORD oldIrql;

    ext = &hc->Core->Hc;
    XhciControllerLockAcquire(ext, &oldIrql);
    XhciLogAppend(&ext->Log, "msg4.strategy.read", hc->Msg4StrategyRead, 1);
    XhciLogAppend(&ext->Log, "msg4.kernel", hc->Msg4Kernel, 1);
    XhciLogAppend(&ext->Log, "msg4.status", hc->Msg4Status, 1);
    if (hc->Msg4Status == HCD_MSG4_OK && hc->Msg4Info != NULL) {
        XhciLogAppend(&ext->Log, "msg4.vector", hc->Core->Counters.Msg4Vector, 1);
        XhciLogAppend(&ext->Log, "msg4.data", hc->Msg4Data, 1);
        if (hc->Msg4Claim.Strategy == XHCI_MSG4_STRATEGY_BORROW) {
            XhciLogAppend(&ext->Log, "msg4.line",
                          (hc->IntShare << 24) | (hc->IntVector & 0xFFFFFFUL), 1);
            /* A borrow that connected passed the sharing veto. */
            XhciLogAppend(&ext->Log, "msg4.shared", 0, 1);
        }
    }
    XhciControllerLockRelease(ext, oldIrql);
}

/* ------------------------------------------------------------------ */
/* The No Op by interrupt (section 4.5.6)                              */
/* ------------------------------------------------------------------ */

#define HCD_MSG4_NOOP_MS            500UL
#define HCD_MSG4_NOOP_STEP_MS       10UL

/* IRQL: PASSIVE_LEVEL.
 * Waits holding no lock; takes and lets go the controller lock to restart
 * the judge; the caller holds no spin lock.
 */
NTSTATUS HcdMsg4NoOpSeen(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG waited;
    ULONG witness;
    ULONG claims;

    ext = &hc->Core->Hc;
    if (hc->Core->PollValues.Mode != XHCI_POLL_MODE_MSG4 || !HcdMsg4Live(hc)) {
        return STATUS_SUCCESS;
    }
    for (waited = 0;; waited += HCD_MSG4_NOOP_STEP_MS) {
        witness = *(volatile ULONG *)&ext->NoOpWitnessFired;
        claims = *(volatile ULONG *)&ext->InterruptsClaimed;
        if ((witness != 0 && claims != 0) || waited >= HCD_MSG4_NOOP_MS) {
            break;
        }
        HcdRelativeMs(&due, HCD_MSG4_NOOP_STEP_MS);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    XhciLogNote(ext, "msg4.noop",
                (waited & 0xFFFFUL) | ((witness != 0 ? 1UL : 0UL) << 16) |
                    ((claims > 0xFFUL ? 0xFFUL : claims) << 24));
    if (witness == 0 || claims == 0) {
        return hcdMsg4Refuse(hc, XHCI_POLL_R_MSG4_NO_INTERRUPT);
    }
    XhciControllerLockAcquire(ext, &oldIrql);
    hc->Msg4NoOpPassed = 1;
    HcdMsg4JudgeResetLocked(hc->Core);
    XhciControllerLockRelease(ext, oldIrql);
    return STATUS_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* The release (sections 4.5.4 and 4.5.7)                              */
/* ------------------------------------------------------------------ */

/* IRQL: PASSIVE_LEVEL.
 * Takes and lets go the power gate here, so the callers hold none, and the
 * controller lock inside HcdMsg4Close; holds no spin lock across the
 * release.
 */
VOID HcdMsg4Release(PHCD_CONTROLLER hc)
{
    ULONG silent;

    if (!HcdMsg4Live(hc)) {
        return;
    }
    /* Under the power gate (section 4.5.8). The callers hold no gate. */
    HcdPowerGateEnter(hc);
    if (!HcdMsg4Live(hc)) {
        HcdPowerGateLeave(hc);
        return;
    }
    HcdMsg4Close(hc);
    /* Proven silent: the mask's read-back, or the stop's halt. */
    silent = (hc->Core->Hc.InterruptDeliverySuppressed || hc->Msg4Halted) ? 1UL
                                                                    : 0UL;
    if (hc->Msg4Info != NULL || hc->Msg4ClaimHeld) {
        HcdMsgNtRelease(hc, silent);
    }
    hc->MsgConnected = 0;
    HcdPowerGateLeave(hc);
}

/* ------------------------------------------------------------------ */
/* Power (sections 4.5.4 and 4.5.7)                                    */
/* ------------------------------------------------------------------ */

/* IRQL: <= DISPATCH_LEVEL (see hcd.h).
 * Takes and lets go the controller lock for the bar, then the interrupt
 * object's lock in the flag's sync; the caller holds no spin lock
 * (hcdSuspendSettled holds the power gate).
 */
VOID HcdMsg4Suspend(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    if (!HcdMsg4Live(hc)) {
        return;
    }
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Msg4Barred = 1;
    hc->Core->Hc.Flags &= ~XHCI_EXT_FLAG_INTERRUPTS;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    (VOID)hcdMsg4SetReady(hc, 0);
}

/* IRQL: PASSIVE_LEVEL, the power gate held. */
ULONG HcdMsg4Resume(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    ULONG status;

    if (!HcdMsg4Live(hc) || hc->Msg4Lost != HCD_MSG4_LOST_NONE) {
        return 0;
    }
    status = 0xFFFFFFFFUL;
    if (hc->Msg4QueryReleased) {
        return 0;
    }
    if (hc->Msg4Info != NULL) {
        status = HcdMsgNtReArm(hc);
        if (status != HCD_MSG4_OK && status != HCD_MSG4_BRAKED) {
            status = HcdMsgNtReArm(hc);
        }
    }
    XhciLogNote(&hc->Core->Hc, "msg4.rearm", status);
    if (status == HCD_MSG4_BRAKED) {
        /* Nothing written: the brake's case (section 4.5.6). */
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        hc->Msg4Barred = 1;
        hc->Core->Hc.Flags &= ~XHCI_EXT_FLAG_INTERRUPTS;
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        return 2;
    }
    if (status != HCD_MSG4_OK) {
        /* The resume still runs (it clears SUSPENDED) and enables nothing;
         * the caller latches the loss after it. */
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        hc->Msg4Barred = 1;
        hc->Core->Hc.Flags &= ~XHCI_EXT_FLAG_INTERRUPTS;
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        return 1;
    }
    if (HcdMsg4Live(hc)) {
        HcdMsg4JudgeRestart(hc->Core);
    }
    if (!HcdMsg4Open(hc)) {
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        hc->Core->Hc.Flags &= ~XHCI_EXT_FLAG_INTERRUPTS;
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* A connection lost while running (section 4.5.4)                     */
/* ------------------------------------------------------------------ */

/* IRQL: <= DISPATCH_LEVEL, no lock held. */
VOID HcdMsg4LostLatch(PHCD_CONTROLLER hc, LONG cause)
{
    PXHCI_EXTENSION ext;
    KIRQL oldIrql;
    ULONG latched;

    ext = &hc->Core->Hc;
    latched = 0;
    XhciControllerLockAcquire(ext, &oldIrql);
    if (hc->Msg4Lost == HCD_MSG4_LOST_NONE &&
        hc->Core->PollValues.Mode == XHCI_POLL_MODE_MSG4) {
        hc->Msg4Lost = cause;
        hc->Core->Counters.Msg4Lost = (ULONG)cause;
        ext->ControllerFailed = 1;
        ext->RecoveryRequested = 0;
        hc->Msg4Barred = 1;
        ext->Flags &= ~XHCI_EXT_FLAG_INTERRUPTS;
        if ((ext->Flags & XHCI_EXT_FLAG_STARTED) != 0 &&
            (ext->Flags & XHCI_EXT_FLAG_SUSPENDED) == 0 &&
            hc->Common.DevicePower == PowerDeviceD0 && !hc->SuspendedInD0 &&
            hc->BarVa != NULL && ext->ResourceBase != 0) {
            XhciMaskInterrupts(ext);
        }
        XhciLogNoteLocked(ext, "msg4.lost", (ULONG)cause);
        latched = 1;
    }
    XhciControllerLockRelease(ext, oldIrql);
    if (latched) {
        HcdThreadWake(hc);
    }
}

/* IRQL: PASSIVE_LEVEL, the controller thread, from the core's pre-pass with
 * the power gate held by the thread (rdc-usb-core record 0039, question
 * 140). No spin lock on entry; takes the controller lock for the count. */
VOID HcdMsg4LostThread(PHCD_CONTROLLER hc)
{
    if (hc->Msg4Lost == HCD_MSG4_LOST_NONE || hc->Msg4LostDone) {
        return;
    }
    if (HcdMsg4Live(hc)) {
        (VOID)hcdMsg4SetReady(hc, 0);
    }
    hc->Msg4LostDone = 1;
    XhciLogNote(&hc->Core->Hc, "msg4.lost.counts",
                (HcdMsg4StrandedCount(hc->Core) << 16) |
                    (hc->Core->Hc.InterruptDeliverySuppressed ? 1UL : 0UL));
    /* 2000, XP and XP x64: Windows is told the device failed, and the
     * removal it sends runs the release (decision 12). */
    if (hc->Msg4System == XHCI_MSG4_SYS_NT5) {
        HcdMsgNtReportFailed(hc);
    }
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock: two plain reads.
 */
ULONG HcdMsg4Failed(PHCD_CONTROLLER hc)
{
    return (hc->Msg4Lost != HCD_MSG4_LOST_NONE &&
            hc->Msg4System == XHCI_MSG4_SYS_NT5)
               ? 1UL
               : 0UL;
}

/* Strategy 1's brake, tripped by the routine: latched here, the drain's
 * first act. IRQL: DISPATCH_LEVEL.
 * Takes no lock itself; HcdMsg4LostLatch takes and lets go the controller
 * lock, which the caller (the ISR's DPC) does not hold.
 */
VOID HcdMsg4DpcBrake(PHCD_CONTROLLER hc)
{
    if (hc->Msg4StrayTripped && hc->Msg4Lost == HCD_MSG4_LOST_NONE) {
        XhciLogNote(&hc->Core->Hc, "msg4.brake.line", hc->Msg4StrayRun);
        HcdMsg4LostLatch(hc, HCD_MSG4_LOST_BRAKED);
    }
}

/* The library's brake on a claim (section 4.5.6): looked for once a
 * second by the tolerance clock, and at once after a stranded event; only
 * while the backstop is admitted, the power gate held by the thread, from
 * the core's pre-pass (rdc-usb-core record 0039, question 140). IRQL:
 * PASSIVE_LEVEL, the controller thread. No spin lock held on entry.
 * Takes the controller lock only to consume the look request. */
VOID HcdMsg4Look(PHCD_CONTROLLER hc)
{
    ULONG now;
    ULONG braked;

    if (hc->Msg4Info == NULL ||
        hc->Msg4Claim.Strategy != XHCI_MSG4_STRATEGY_CLAIM ||
        hc->Msg4Lost != HCD_MSG4_LOST_NONE) {
        return;
    }
    now = HcdTolNow(hc);
    braked = 0;
    if (hc->Msg4Info != NULL && hc->ControllerStarted &&
        hc->Common.DevicePower == PowerDeviceD0 && !hc->SuspendedInD0 &&
        (hc->Core->Hc.Flags & XHCI_EXT_FLAG_SUSPENDED) == 0 &&
        HcdMsg4TakeLook(hc->Core, now - hc->Msg4LookAt >= 10)) {
        hc->Msg4LookAt = now;
        braked = HcdMsgNtLook(hc);
    }
    if (braked) {
        HcdMsg4LostLatch(hc, HCD_MSG4_LOST_BRAKED);
    }
}

/* ------------------------------------------------------------------ */
/* NT 5: the query-stop and its cancel (section 4.5.4)                  */
/* ------------------------------------------------------------------ */

/* STATUS_SUCCESS to send the query down (released, or nothing of mode 4
 * held), else the status to complete it with. IRQL: PASSIVE_LEVEL, the
 * PnP IRP's thread. Takes the power gate and lets it go before it returns,
 * the controller lock taken and let go inside it around the bar; the caller
 * holds no spin lock. */
NTSTATUS HcdMsg4QueryStop(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    KIRQL oldIrql;
    KIRQL raised;
    ULONG status;

    ext = &hc->Core->Hc;
    if (hc->Msg4System != XHCI_MSG4_SYS_NT5 || hc->Msg4Info == NULL ||
        !hc->ControllerStarted) {
        return STATUS_SUCCESS;
    }
    if (hc->Msg4Lost != HCD_MSG4_LOST_NONE) {
        XhciLogNote(ext, "msg4.querystop", 0xFFFFFFFDUL);
        return STATUS_UNSUCCESSFUL;
    }
    /* Task 50.30 step 3 (design record 17 section 4.15.3): the thread's
     * command wait ends before the gate is taken; lifted on a refusal,
     * kept on success until the stop raises its own or the cancel
     * reconnects. */
    HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_QSTOP);
    HcdPowerGateEnter(hc);
    XhciControllerLockAcquire(ext, &oldIrql);
    hc->Msg4Barred = 1;
    ext->Flags &= ~XHCI_EXT_FLAG_INTERRUPTS;
    XhciControllerLockRelease(ext, oldIrql);
    KeRaiseIrql(DISPATCH_LEVEL, &raised);
    XhciDisableInterrupts(ext);
    KeLowerIrql(raised);
    if (!ext->InterruptDeliverySuppressed) {
        /* Not proven: nothing disconnected, the message still arrives. */
        XhciControllerLockAcquire(ext, &oldIrql);
        hc->Msg4Barred = 0;
        ext->Flags |= XHCI_EXT_FLAG_INTERRUPTS;
        XhciControllerLockRelease(ext, oldIrql);
        KeRaiseIrql(DISPATCH_LEVEL, &raised);
        XhciEnableInterrupts(ext);
        KeLowerIrql(raised);
        HcdPowerGateLeave(hc);
        HcdEnumLeaveClear(hc->Core, HCD_LEAVE_QSTOP);
        XhciLogNote(ext, "msg4.querystop", 0xFFFFFFFFUL);
        return STATUS_UNSUCCESSFUL;
    }
    (VOID)HcdMsgNtSync(hc, 0);
    status = HcdMsgNtDisconnect(hc, 0, 0x4UL);
    XhciLogNote(ext, "msg4.querystop", status);
    if (status == HCD_MSG4_OK) {
        hc->Msg4QueryReleased = 1;
        HcdPowerGateLeave(hc);
        return STATUS_SUCCESS;
    }
    /* Never quarantined here: the connection stays, re-armed. */
    status = HcdMsgNtReArm(hc);
    if (status != HCD_MSG4_OK && status != HCD_MSG4_BRAKED) {
        status = HcdMsgNtReArm(hc);
    }
    if (status == HCD_MSG4_OK && HcdMsg4Open(hc)) {
        KeRaiseIrql(DISPATCH_LEVEL, &raised);
        XhciEnableInterrupts(ext);
        KeLowerIrql(raised);
    } else {
        HcdMsg4LostLatch(hc, status == HCD_MSG4_BRAKED ? HCD_MSG4_LOST_BRAKED
                                                       : HCD_MSG4_LOST_REARM);
    }
    HcdPowerGateLeave(hc);
    HcdEnumLeaveClear(hc->Core, HCD_LEAVE_QSTOP);
    return STATUS_UNSUCCESSFUL;
}

/* After a query that released the connection - the cancel, or a lower
 * driver that failed the query: connected again as at start on the claim
 * still held (strategy 1 with the veto again), then the flag, the bar
 * lifted and the interrupter on. The cancel's own No Op test is not made
 * here; the watchdog judges the reconnect (section 4.5.16). A refusal is
 * a connection lost. IRQL: PASSIVE_LEVEL, the PnP IRP's thread. Takes the
 * power gate around the reconnect and lets it go; the caller holds no spin
 * lock. */
VOID HcdMsg4CancelStop(PHCD_CONTROLLER hc)
{
    KIRQL raised;
    ULONG status;
    ULONG reason;

    if (!hc->Msg4QueryReleased) {
        HcdEnumLeaveClear(hc->Core, HCD_LEAVE_QSTOP);
        return;
    }
    HcdPowerGateEnter(hc);
    hc->Msg4QueryReleased = 0;
    status = HcdMsgNtConnect(hc, 1, &reason);
    XhciLogNote(&hc->Core->Hc, "msg4.cancelstop", status);
    if (status == HCD_MSG4_OK && HcdMsg4Open(hc)) {
        if (HcdMsg4Live(hc)) {
            HcdMsg4JudgeRestart(hc->Core);
        }
        if (hc->ControllerStarted) {
            KeRaiseIrql(DISPATCH_LEVEL, &raised);
            XhciEnableInterrupts(&hc->Core->Hc);
            KeLowerIrql(raised);
        }
        XhciLogNote(&hc->Core->Hc, "msg4.noop", 0xFFFFFFFEUL);
    } else {
        HcdMsg4LostLatch(hc, HCD_MSG4_LOST_RECONNECT);
    }
    HcdPowerGateLeave(hc);
    /* Task 50.30 step 3: reconnected (or lost), the gate left. */
    HcdEnumLeaveClear(hc->Core, HCD_LEAVE_QSTOP);
}

/* ------------------------------------------------------------------ */
/* The watchdog's judge (section 4.5.6)                                */
/* ------------------------------------------------------------------ */

/* IRQL: DISPATCH_LEVEL, the controller lock held. */
ULONG HcdMsg4WatchedLocked(PHCD_CONTROLLER hc)
{
    return (HcdMsg4Live(hc) && hc->Msg4Ready && hc->Msg4NoOpPassed &&
            !hc->Msg4QueryReleased && hc->Msg4Lost == HCD_MSG4_LOST_NONE)
               ? 1UL
               : 0UL;
}

/* Whether the backstop keeps draining whatever XhciTolerance says: a
 * watched lifetime, and a query-stop's released interval, in which the
 * controller has no interrupt and the backstop is its only service
 * (section 4.5.4, "The query-stop"); only a watched lifetime charges the
 * judge. IRQL: DISPATCH_LEVEL, the controller lock held. */
ULONG HcdMsg4ServedLocked(PHCD_CONTROLLER hc)
{
    if (HcdMsg4WatchedLocked(hc)) {
        return 1;
    }
    return (hc->Core->PollValues.Mode == XHCI_POLL_MODE_MSG4 &&
            hc->Msg4QueryReleased && hc->Msg4Lost == HCD_MSG4_LOST_NONE)
               ? 1UL
               : 0UL;
}

/* A removal Windows reported, surprise or direct (section 4.5.4): the
 * barrier published, then the flag cleared under the ISR's exclusion; at
 * a surprise removal no register is touched, at a remove the causes are
 * masked first where the controller is proven there (section 4.5.17). The
 * sync routine sets the flag only while the
 * barrier is clear, under the same exclusion, so an open racing this one
 * (a D0 worker that re-armed) either ran first, and the clear follows it,
 * or leaves the flag clear; no gate is needed. IRQL: PASSIVE_LEVEL, a PnP
 * IRP's thread.
 * Takes and lets go the controller lock for the mask and the bar, then again
 * inside HcdMsg4Close; the caller holds no spin lock and no gate.
 */
VOID HcdMsg4Gone(PHCD_CONTROLLER hc, ULONG surprise)
{
    KIRQL oldIrql;
    ULONG present;

    if (hc->Core->PollValues.Mode != XHCI_POLL_MODE_MSG4) {
        return;
    }
    /* Record 15 section 4.5.17, item 2: at a remove (not a surprise
     * removal) of a controller still started, the causes masked before
     * the flag is cleared, where a configuration read proves it there;
     * whether it runs is read under the lock, in the bar's hold, from the
     * suspend's own flag - set by XhciSuspendController before the function
     * leaves D0 and cleared by XhciResumeController once it is back, before
     * anything enables - not from the published power state, which a
     * resume publishes only after it has enabled. */
    present = (!surprise && HcdMsg4Live(hc) && !XhciMsg4ConfigGone(hc->Core))
                  ? 1UL
                  : 0UL;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    if (present && (hc->Core->Hc.Flags & XHCI_EXT_FLAG_STARTED) != 0 &&
        (hc->Core->Hc.Flags & XHCI_EXT_FLAG_SUSPENDED) == 0 &&
        hc->BarVa != NULL && hc->Core->Hc.ResourceBase != 0) {
        XhciMaskInterrupts(&hc->Core->Hc);
    }
    /* The bar in the same hold as the mask: an open that passed its tests
     * finds it there before it lifts Msg4Barred, and an enable (a D0
     * worker's, a stranded event's re-arm) either came before the mask or
     * meets the bar and unmasks nothing (XhciEnableInterrupts). */
    hc->Core->Hc.IntrBarred = 1;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    hc->Msg4Gone = 1;
    if (HcdMsg4Live(hc)) {
        HcdMsg4Close(hc);
    }
}

/* ------------------------------------------------------------------ */
/* A refused start's record (section 4.5.20, task 50.4)                */
/* ------------------------------------------------------------------ */

#define HCD_MSG4_REC_VALUE          L"RdcUsbMode4Refusal"

#if defined(XHCI_FLAVOUR_QEMU)
#define HCD_MSG4_REC_FLAVOUR        XHCI_SNAPSHOT_FLAVOUR_QEMU
#elif defined(XHCI_FLAVOUR_RELEASE)
#define HCD_MSG4_REC_FLAVOUR        XHCI_SNAPSHOT_FLAVOUR_RELEASE
#else
#define HCD_MSG4_REC_FLAVOUR        XHCI_SNAPSHOT_FLAVOUR_UNKNOWN
#endif

/* The record copies the counter block's two runs of words as they lie. */
XHCI_C_ASSERT(msg4_rec_poll,
              FIELD_OFFSET(XHCIHC_COUNTERS, IntrPin) -
                      FIELD_OFFSET(XHCIHC_COUNTERS, IntrModeRead) ==
                  (XHCI_M4REC_POLL_WORDS - 1) * sizeof(ULONG));
XHCI_C_ASSERT(msg4_rec_msg4,
              FIELD_OFFSET(XHCIHC_COUNTERS, Msg4HighFirstRefused) -
                      FIELD_OFFSET(XHCIHC_COUNTERS, Msg4Strategy) ==
                  (XHCI_M4REC_MSG4_WORDS - 1) * sizeof(ULONG));

typedef struct _HCD_MSG4_REC_READ {
    ULONG Present;
    ULONG Binary;
    ULONG Length;
    UCHAR Data[XHCI_M4REC_BYTES];
} HCD_MSG4_REC_READ, *PHCD_MSG4_REC_READ;

/* The value's type and up to a record's length of its data, whatever the
 * type (XhciMsg4RecordState judges it). IRQL: PASSIVE_LEVEL.
 * Takes no lock; the caller holds no spin lock (RtlQueryRegistryValues calls
 * it).
 */
static NTSTATUS NTAPI hcdMsg4RecTake(PWSTR ValueName, ULONG ValueType,
                                     PVOID ValueData, ULONG ValueLength,
                                     PVOID Context, PVOID EntryContext)
{
    PHCD_MSG4_REC_READ r;
    PUCHAR from;
    ULONG n;
    ULONG i;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(Context);

    r = (PHCD_MSG4_REC_READ)EntryContext;
    if (!XhciRegCallSeen(ValueType, ValueLength)) {
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    r->Present = 1;
    r->Binary = (ValueType == REG_BINARY) ? 1UL : 0UL;
    n = (ValueData != NULL) ? ValueLength : 0;
    if (n > sizeof(r->Data)) {
        n = sizeof(r->Data);
    }
    from = (PUCHAR)ValueData;
    for (i = 0; i < n; i++) {
        r->Data[i] = from[i];
    }
    r->Length = n;
    return STATUS_SUCCESS;
}

/*
 * The record says whether this controller's latest start that reached
 * HcdStartController was refused by mode 4: written for such a start, and
 * for any other start rewritten as cleared only when it holds a refusal
 * (or a value this driver cannot read), so a machine that never had one
 * sees no write. A key that will not open, or a write that fails, changes
 * nothing of the start. On 98 SE and ME a stored 4 runs as 0 and the
 * refusal table is never filled, so no start there is a mode-4 refusal and
 * nothing is read or written. IRQL: PASSIVE_LEVEL, the PnP start's thread.
 * Called after HcdStartController lets the door gate go; takes no lock of
 * its own (XhciLogNote takes the controller lock and lets it go) and the
 * caller holds no spin lock (registry calls).
 */
VOID HcdMsg4RecordStart(PHCD_CONTROLLER hc, NTSTATUS status)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    HCD_MSG4_REC_READ read;
    ULONG words[XHCI_M4REC_WORDS];
    XHCI_M4REC_IN in;
    LARGE_INTEGER now;
    UNICODE_STRING name;
    HANDLE key;
    NTSTATUS written;
    PUCHAR p;
    ULONG refused;
    ULONG state;
    ULONG system;
    ULONG bdf;
    ULONG matches;
    ULONG i;

    system = HcdMsg4SystemClass();
    if (system == XHCI_MSG4_SYS_9X) {
        return;
    }
    refused = XhciMsg4IsStartRefusal(NT_SUCCESS(status) ? 0UL : 1UL,
                                     hc->PollDelivery, hc->PollReason);
    if (!NT_SUCCESS(IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                            KEY_READ | KEY_WRITE, &key))) {
        return;
    }
    if (!refused) {
        p = (PUCHAR)table;
        for (i = 0; i < sizeof(table); i++) {
            p[i] = 0;
        }
        read.Present = 0;
        read.Binary = 0;
        read.Length = 0;
        table[0].QueryRoutine = hcdMsg4RecTake;
        table[0].Flags =
            RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
        table[0].Name = (PWSTR)HCD_MSG4_REC_VALUE;
        table[0].EntryContext = &read;
        (VOID)RtlQueryRegistryValues(RTL_REGISTRY_HANDLE, (PWSTR)key, table,
                                     NULL, NULL);
        state = XhciMsg4RecordState(read.Present, read.Binary, read.Data,
                                    read.Length);
        if (state == XHCI_M4REC_ABSENT || state == XHCI_M4REC_IS_CLEARED) {
            (VOID)ZwClose(key);
            return;
        }
    }
    KeQuerySystemTime(&now);
    in.State = refused ? XHCI_M4REC_REFUSED : XHCI_M4REC_CLEARED;
    in.TimeLo = now.LowPart;
    in.TimeHi = (ULONG)now.HighPart;
    in.Status = (ULONG)status;
    in.System = system;
    in.Flavour = HCD_MSG4_REC_FLAVOUR;
    in.DriverVersion = XHCI_VER_PACKED;
    in.Location = 0;
    if (refused) {
        bdf = 0;
        matches = 0;
        if (HcdCtlMsg4Location(hc, &bdf, &matches)) {
            in.Location = 0x80000000UL | (bdf & 0xFFFFUL);
        }
    }
    /* Read only for a refused start, when no thread of this controller
     * runs; a cleared record copies none. */
    in.Poll = &hc->Core->Counters.IntrModeRead;
    in.ConnectStatus = hc->Core->Counters.MsiConnectStatus;
    in.Msg4 = &hc->Core->Counters.Msg4Strategy;
    XhciMsg4RecordBuild(&in, words);
    RtlInitUnicodeString(&name, HCD_MSG4_REC_VALUE);
    written = ZwSetValueKey(key, &name, 0, REG_BINARY, (PVOID)words,
                            XHCI_M4REC_BYTES);
    (VOID)ZwClose(key);
    if (NT_SUCCESS(status)) {
        XhciLogNote(&hc->Core->Hc, "msg4.record.cleared",
                    NT_SUCCESS(written) ? 0UL : (ULONG)written);
    }
}
