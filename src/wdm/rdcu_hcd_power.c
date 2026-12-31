/*
 * hcd_power.c - power for the controller FDO of xhci98.sys (roadmap-hcd.md
 * task 26-A.2; win98-wdm.md, "Power Management").
 *
 * The FDO is the device's power policy owner, and follows the WDM sequence
 * for one:
 *
 *   - A system SET_POWER goes down first; its completion routine requests the
 *     matching device state - S0 to D0, any sleep state to D3 - with
 *     PoRequestPowerIrp, and the system IRP is completed only from that
 *     request's callback, once the device transition is done.
 *   - A device SET_POWER to a lower state suspends the controller
 *     (the contract's RdcuCtlSuspend) and then goes down.
 *   - A device SET_POWER to D0 goes down first; the controller resumes
 *     (the contract's RdcuCtlResume) after the bus has powered it, from the
 *     completion routine when that runs at PASSIVE_LEVEL and from a work item
 *     otherwise. A resume that fails declares the controller failed and asks
 *     for the in-place recovery (rdc-usb-core's adapter, through its
 *     XhciCtlResumeFailed). A D0 the bus below
 *     fails resumes nothing and latches the bus refusing instead
 *     (hcdD0Refused, task 45.63), on the same route.
 *
 * Design record 0060, step W3: the controller's own halves of the suspend
 * and the resume are rdc-usb-core's adapter's (RdcuCtlSuspend and
 * RdcuCtlResume, its xhci_adapt.c), each called inside the power gate, so
 * that no work entry runs beside either; this file keeps the steps around
 * them that are this driver's (the finer timer's bar, the sleep kept for
 * the Bulk-Only keep, the shutdown's latch, mode 4's suspend and re-arm,
 * the halt's proof, the selectively suspended PDOs' settling, the port
 * switchover's and the interrupt route's repairs, the retry's latched
 * resume) and its shutdown, which is not the contract's (question 1584).
 *
 * No dispatch routine waits for its own IRP (task 26-A.2). The D0 and system
 * SET_POWER IRPs, which this driver pends, keep the outstanding-I/O count
 * until it completes them, so a remove waits for them; a power IRP it only
 * passes down releases the count when PoCallDriver returns.
 *
 * The Windows 98 rules of win98-wdm.md, each kept here:
 *   - PoStartNextPowerIrp before a power IRP is completed or passed down;
 *   - PoCallDriver, never IoCallDriver, for a power IRP;
 *   - power IRPs completed at PASSIVE_LEVEL only - the work item is the
 *     route when a completion arrives above it;
 *   - PoSetPowerState's return is never used (Windows 98 returns its
 *     argument);
 *   - no PoRequestPowerIrp for the state the device is already in (on
 *     Windows 98 it returns STATUS_PENDING and never delivers the IRP).
 *
 * Neither primary's test guest sleeps (Windows 2000's runs acpi=off). What has
 * run is a shutdown on both (runs/run-26.md): the system IRP, the D3 it
 * requested, the suspend. The D0 resume first ran on QEMU guests in task
 * 36.28's part 1: XP and Vista hibernate, Windows ME
 * standby and hibernate, each through XhciResumeController's
 * reinitialization (QEMU's xHCI has no Force Save Context). Not yet
 * distinguished: the work-item route against the inline one; never run:
 * the direct transition.
 *
 * IRQL: dispatch at PASSIVE_LEVEL (the FDO is DO_POWER_PAGABLE); the
 * completion routines and the request callback at <= DISPATCH_LEVEL; the
 * work item at PASSIVE_LEVEL.
 */

#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"
#include "rdcuplat.h"
#include "rdcu_s5hb.h"

#define HCD_POWER_WORK_D0     1UL
#define HCD_POWER_WORK_SYSTEM 2UL
#define HCD_POWER_WORK_DIRECT 3UL
#define HCD_POWER_WORK_SHUT   4UL

/*
 * A controller at a 35-T.6 terminal (design record 17 section 4.6) is not
 * resumed: a resume reinitializes and would clear the failure latch, and
 * each terminal holds until a stop and start, where the record revalidates.
 * Contained (Unreadable): the dropped or kept devices and a pinned buffer
 * stay. The recovery window exhausted (Window.Refused, cleared only by
 * XhciTolStart): a fourth recovery was not begun, and a resume would be
 * one. At XhciTolerance 0 only the first is set, and only by an
 * invalidation no proof of a stopped controller followed (hcd_enum.c,
 * HcdEnumService), whose pinned buffer it keeps. The run of recoveries
 * failed in a row, at either value, is the same terminal: its devices were
 * released without a Disable Slot (hcd_ctl.c, hcdTerminalRelease, once per
 * lifetime), and a resume that cleared the latch while the run stays spent
 * would leave a later fault with neither a recovery nor a release (the
 * pure XhciTolResumeRefused). The power gate held. The adapter's resume
 * reads the same terminal, with mode 4's loss this driver's
 * (HcdCtlMsg4Lost; rdc-usb-core's design record 0068), logs it and
 * resumes nothing; this driver reads it first for its own steps around
 * the resume (hcdResumeOnContract). IRQL: PASSIVE_LEVEL.
 */
static ULONG hcdResumeContained(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    ULONG terminal;

    ext = &hc->Core->Hc;
    terminal = XhciTolTerminalEx(ext->ControllerFailed, ext->Tol.Unreadable,
                                 ext->Tol.Window.Refused,
                                 ext->RecoveryFailuresConsecutive,
                                 XHCI_RECOVERY_MAX_ATTEMPTS,
                                 (hc->Msg4Lost != 0) ? 1UL : 0UL);
    return XhciTolResumeRefused(terminal) ? 1UL : 0UL;
}

/* XhciTolShutLatch and RdcuS5HandBackWhy take SYSTEM_POWER_STATE's value
 * as a ULONG. */
XHCI_C_ASSERT(hcd_shut_state, PowerSystemShutdown == 6 &&
                                  XHCI_TOL_SYSTEM_SHUTDOWN == 6UL &&
                                  RDCU_S5HB_SYSTEM_SHUTDOWN == 6UL);

static ULONG hcdShutReserve(PHCD_CONTROLLER hc);
static VOID hcdShutUnreserve(PHCD_CONTROLLER hc);

/*
 * Whether this shutdown gives the controller back to its firmware (design
 * record 0060, section 18.1; question 1750): RdcuS5HandBackWhy on the
 * platform answer, the system state the suspend serves, a started
 * lifetime with its BAR mapped, the function's recorded state (still D0
 * when the caller asks, before a D3 sets it), the cancel word's gone, the
 * tolerance's unreadable window, the core's pinned memory and, last, the
 * completion pool, barred from growing when it answers idle. Before the
 * pool is asked, the parked shutdown's thread is reserved
 * (hcdShutReserve), so that a pool is never barred for a hand-back no
 * thread can make: with none (not made, or told to leave) nothing is
 * barred and nothing given back (shut.thread.none); a pool that answers
 * busy gives the reservation back. The answer is noted (shut.handback,
 * the reason in the low byte) at the shutdown alone. Returns 1 when it is
 * to be given back, the thread then reserved for hcdShutThreadStart. The
 * power gate held, so neither a start nor a stop moves the facts; IRQL:
 * PASSIVE_LEVEL. Takes ShutLock (in hcdShutReserve and hcdShutUnreserve)
 * and SuspDoneLock (in HcdSuspDoneShutBar), each let go inside, and the
 * controller lock inside XhciLogNote.
 */
static ULONG hcdShutWhy(PHCD_CONTROLLER hc)
{
    ULONG why;
    ULONG vmm;
    ULONG started;
    ULONG d0;
    ULONG gone;
    ULONG contained;
    ULONG kept;

    if (hc->Common.SystemPower != PowerSystemShutdown) {
        return 0;
    }
    vmm = RdcuPlatIsVmm() ? 1UL : 0UL;
    started = (hc->ControllerStarted && hc->BarVa != NULL) ? 1UL : 0UL;
    d0 = (hc->Common.DevicePower == PowerDeviceD0) ? 1UL : 0UL;
    gone = (hc->CancelGone != 0) ? 1UL : 0UL;
    contained = hc->Core->Hc.Tol.Unreadable ? 1UL : 0UL;
    kept = hc->Core->CommonBufferPinned ? 1UL : 0UL;
    why = RdcuS5HandBackWhy(vmm, (ULONG)hc->Common.SystemPower, started, d0,
                            gone, contained, kept, 0);
    /* The thread reserved, then the completion pool last, since its answer
     * bars it from growing (HcdSuspDoneShutBar): asked only when everything
     * else allows and a thread will make the stop. */
    if (why == RDCU_S5HB_YES) {
        if (!hcdShutReserve(hc)) {
            XhciLogNote(&hc->Core->Hc, "shut.thread.none", 0);
            XhciLogNote(&hc->Core->Hc, "shut.handback", why);
            return 0;
        }
        why = RdcuS5HandBackWhy(vmm, (ULONG)hc->Common.SystemPower, started,
                                d0, gone, contained, kept,
                                HcdSuspDoneShutBar(hc) ? 0UL : 1UL);
        if (why != RDCU_S5HB_YES) {
            hcdShutUnreserve(hc);
        }
    }
    XhciLogNote(&hc->Core->Hc, "shut.handback", why);
    return (why == RDCU_S5HB_YES) ? 1UL : 0UL;
}

/* What the shutdown's thread finishes once the controller is given back. */
#define HCD_SHUT_D3     1UL     /* the D3 IRP: its state set, then down */
#define HCD_SHUT_DIRECT 2UL     /* the system IRP of a direct transition */

/* The shutdown's thread's state (ShutState, under ShutLock): each move is
 * made in one hold, so a reservation, a hand-off, a request to leave and
 * the thread's own look at its work never interleave. */
#define HCD_SHUT_STATE_NONE     0UL     /* no thread                       */
#define HCD_SHUT_STATE_PARKED   1UL     /* waiting, free                   */
#define HCD_SHUT_STATE_RESERVED 2UL     /* the rule said yes; IRP to come  */
#define HCD_SHUT_STATE_GIVEN    3UL     /* ShutIrp is the thread's         */
#define HCD_SHUT_STATE_LEAVE    4UL     /* told to leave, nothing to do    */

/* The parked thread reserved for this shutdown: PARKED to RESERVED.
 * Returns 1 when it was. IRQL: PASSIVE_LEVEL (hcdShutWhy, the power gate
 * held). Takes and lets go ShutLock; the caller holds no spin lock. */
static ULONG hcdShutReserve(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    ULONG ok;

    if (!hc->ShutThreadMade) {
        return 0;
    }
    KeAcquireSpinLock(&hc->ShutLock, &oldIrql);
    ok = (hc->ShutState == HCD_SHUT_STATE_PARKED) ? 1UL : 0UL;
    if (ok) {
        hc->ShutState = HCD_SHUT_STATE_RESERVED;
    }
    KeReleaseSpinLock(&hc->ShutLock, oldIrql);
    return ok;
}

/* A reservation given back, the pool having answered busy: RESERVED to
 * PARKED, or, when a join came meanwhile (ShutJoinAsked), to LEAVE and
 * woken in the same hold, so that the join's wait ends. IRQL:
 * PASSIVE_LEVEL (hcdShutWhy). Takes and lets go ShutLock; the caller holds
 * no spin lock. */
static VOID hcdShutUnreserve(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&hc->ShutLock, &oldIrql);
    if (hc->ShutState == HCD_SHUT_STATE_RESERVED) {
        if (hc->ShutJoinAsked) {
            hc->ShutState = HCD_SHUT_STATE_LEAVE;
            (VOID)KeSetEvent(&hc->ShutWake, IO_NO_INCREMENT, FALSE);
        } else {
            hc->ShutState = HCD_SHUT_STATE_PARKED;
        }
    }
    KeReleaseSpinLock(&hc->ShutLock, oldIrql);
}

/*
 * The shutdown's IRP finished as its route would have finished it, called
 * by HcdCtlShutHandBack right after the stop and the hand-back (design
 * record 0060, section 18.5): the D3's state set and the IRP sent down, or
 * the direct transition's system IRP completed; the outstanding I/O count
 * is the thread's to let go, after. IRQL: PASSIVE_LEVEL (the shutdown's
 * thread). Takes no lock; the caller holds the door gate and no spin lock.
 */
static VOID hcdShutFinish(PHCD_CONTROLLER hc)
{
    PIO_STACK_LOCATION stack;
    PIRP irp;

    irp = hc->ShutIrp;
    hc->ShutIrp = NULL;
    if (hc->ShutKind == HCD_SHUT_D3) {
        stack = IoGetCurrentIrpStackLocation(irp);
        (VOID)PoSetPowerState(hc->Common.Self, DevicePowerState,
                              stack->Parameters.Power.State);
        irp->IoStatus.Status = STATUS_SUCCESS;
        PoStartNextPowerIrp(irp);
        /* Marked pending in the dispatch: the location is copied, not
         * shared, so the lower driver cannot clear this driver's
         * SL_PENDING_RETURNED. */
        IoCopyCurrentIrpStackLocationToNext(irp);
        (VOID)PoCallDriver(hc->LowerDevice, irp);
    } else {
        PoStartNextPowerIrp(irp);
        IoCompleteRequest(irp, IO_NO_INCREMENT);
    }
}

/*
 * The shutdown's thread (design record 0060, section 18.2): made at the
 * start where the platform is VMM (HcdPowerShutPark) and parked on
 * ShutWake, since a PsCreateSystemThread made during the S5 transition was
 * seen not to return on 98 SE (rdcu_hcd_susp.c, the completion workers'
 * comment). Woken told to leave (LEAVE), it leaves; given an IRP
 * (GIVEN), it makes the stop, the release and the hand-back
 * (HcdCtlShutHandBack) on itself,
 * not in the D3 dispatch or the power work item, so that no system work
 * item waits behind it: on Windows 95 rdc-winwdm runs every work item and
 * every PoRequestPowerIrp on one thread, and the stop joins completion
 * workers whose clients may ask a power IRP and wait for it. The IRP is
 * finished inside it, right after the hand-back (hcdShutFinish); the
 * outstanding I/O count is let go after the stop's flush; then it leaves.
 * Its end is the chained one of 98 SE and ME (HcdThreadEnd9x), the exit
 * event its last contact with the image, which the stop and the removal
 * join (HcdPowerShutJoin). IRQL: PASSIVE_LEVEL (a system thread). Holds
 * no lock when it starts; takes and lets go ShutLock to read its state;
 * HcdCtlShutHandBack takes the door gate and the power gate.
 */
static VOID NTAPI hcdShutThread(PVOID Context)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG work;

    hc = (PHCD_CONTROLLER)Context;
    /* Satisfied, not merely returned (HcdWaitEvent): Windows 98's wait
     * may return unsatisfied. Woken only from GIVEN or LEAVE. */
    (VOID)HcdWaitEvent(&hc->ShutWake, 0);
    KeAcquireSpinLock(&hc->ShutLock, &oldIrql);
    work = (hc->ShutState == HCD_SHUT_STATE_GIVEN) ? 1UL : 0UL;
    KeReleaseSpinLock(&hc->ShutLock, oldIrql);
    if (work) {
        HcdCtlShutHandBack(hc, hcdShutFinish);
#if defined(XHCI_FLAVOUR_QEMU)
        /* Record 17 section 4.15.16 E: the bracket of the IRP this thread
         * finished, as its route would have left it. */
        HcdInjRealLeave(hc);
#endif
        HcdIoLeave(hc);
    }
#if defined(_M_IX86)
    if (!RdcuPlatIsNt()) {
        HcdThreadEnd9x(HCD_END9X_SHUT, &hc->ShutThreadExited, NULL);
    }
#endif
    (VOID)KeSetEvent(&hc->ShutThreadExited, IO_NO_INCREMENT, FALSE);
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

/*
 * The shutdown's thread provisioned (design record 0060, section 18.2):
 * at the end of a start that succeeded, where the platform is VMM, parked
 * until the shutdown or the next stop. A thread not made is noted
 * (shut.thread.failed) and the shutdown then gives nothing back. No
 * reference of the thread's object is taken: the join waits for the exit
 * event, as the rule of 98 SE and ME has it (record 15 section 4.5.22).
 * IRQL: PASSIVE_LEVEL (it creates a system thread). Takes no lock; the
 * caller (hcdStartBody) holds the door gate and no spin lock.
 */
VOID HcdPowerShutPark(PHCD_CONTROLLER hc)
{
    HANDLE handle;
    NTSTATUS status;

    hc->ShutSystemSeen = 0;
    if (!RdcuPlatIsVmm() || hc->ShutThreadMade) {
        return;
    }
    KeInitializeEvent(&hc->ShutWake, NotificationEvent, FALSE);
    KeInitializeEvent(&hc->ShutThreadExited, NotificationEvent, FALSE);
    KeInitializeSpinLock(&hc->ShutLock);
    hc->ShutIrp = NULL;
    hc->ShutJoinAsked = 0;
    hc->ShutState = HCD_SHUT_STATE_PARKED;
    status = PsCreateSystemThread(&handle, THREAD_ALL_ACCESS, NULL, NULL, NULL,
                                  hcdShutThread, hc);
    if (!NT_SUCCESS(status)) {
        XhciLogNote(&hc->Core->Hc, "shut.thread.failed", (ULONG)status);
        return;
    }
    (VOID)ZwClose(handle);
    hc->ShutThreadMade = 1;
}

/* The thread hcdShutWhy reserved given `irp` to finish by `kind`, and
 * woken: RESERVED to GIVEN. Returns 1 when it was reserved, and the IRP is
 * then the thread's; 0 otherwise (not reached: the caller asks only after
 * the reservation), the caller then going on as today. A join while the
 * thread is reserved does not tell it to leave, so the reservation always
 * ends here. IRQL: PASSIVE_LEVEL. Takes and lets go ShutLock; the caller
 * holds no spin lock and not the power gate. */
static ULONG hcdShutThreadStart(PHCD_CONTROLLER hc, PIRP irp, ULONG kind)
{
    KIRQL oldIrql;
    ULONG ok;

    KeAcquireSpinLock(&hc->ShutLock, &oldIrql);
    ok = (hc->ShutState == HCD_SHUT_STATE_RESERVED) ? 1UL : 0UL;
    if (ok) {
        hc->ShutIrp = irp;
        hc->ShutKind = kind;
        hc->ShutState = HCD_SHUT_STATE_GIVEN;
    }
    KeReleaseSpinLock(&hc->ShutLock, oldIrql);
    if (!ok) {
        XhciLogNote(&hc->Core->Hc, "shut.thread.none", 1);
        return 0;
    }
    (VOID)KeSetEvent(&hc->ShutWake, IO_NO_INCREMENT, FALSE);
    return 1;
}

/* The join of the shutdown's thread, when one was made (the stop, before
 * its door gate, and the removal): one still parked told to leave (PARKED
 * to LEAVE) and woken in the same hold; one given is left to finish its
 * IRP; one reserved is marked asked (ShutJoinAsked), so that it either is
 * given its IRP or, the reservation given back, leaves
 * (hcdShutUnreserve); then its exit event waited for, set as its last
 * contact with the image. Never called on that thread. IRQL: PASSIVE_LEVEL. Takes
 * and lets go ShutLock; the caller holds no spin lock and no gate the
 * thread takes (the door gate, the power gate). */
VOID HcdPowerShutJoin(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    if (!hc->ShutThreadMade) {
        return;
    }
    KeAcquireSpinLock(&hc->ShutLock, &oldIrql);
    if (hc->ShutState == HCD_SHUT_STATE_PARKED) {
        hc->ShutState = HCD_SHUT_STATE_LEAVE;
        (VOID)KeSetEvent(&hc->ShutWake, IO_NO_INCREMENT, FALSE);
    } else {
        hc->ShutJoinAsked = 1;
    }
    KeReleaseSpinLock(&hc->ShutLock, oldIrql);
    (VOID)HcdWaitEvent(&hc->ShutThreadExited, 0);
    hc->ShutThreadMade = 0;
    hc->ShutState = HCD_SHUT_STATE_NONE;
}

/*
 * The controller suspended (design record 0060, step W3): first, under the
 * controller lock, the sleep this suspend serves and, at the shutdown's
 * sleep state, the shutdown latch, before the halt (37.3, record 13
 * section 5.8); then the contract's suspend (RdcuCtlSuspend, rdc-usb-core's
 * adapter: the poller revoked and an owed retirement contained, selective
 * suspend's epoch moved and PowerDown set under the controller lock, from
 * when admission completes every Dx at once until the work entry serves
 * the controller powered again; the resume's phase PENDING; the retry's
 * clean run broken; the AMD suspend bit's quirk with its readiness, then
 * XhciSuspendController, the controller read unpowered from then); then
 * mode 4's suspend, the halt's proof and a Dx pended before it settled
 * (design record 14 section 4.4). The caller bars the finer timer before
 * it. The power gate held; IRQL: PASSIVE_LEVEL.
 */
static VOID hcdSuspendSettled(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    RDCU_STATUS status;

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    /* Task 49.34 (design record 20 section 4.3.4, M9): the sleep this
     * suspend serves, which the Bulk-Only keep's switch is read for. */
    hc->SuspendSleep = (ULONG)hc->Common.SystemPower;
    if (XhciTolShutLatch((ULONG)hc->Common.SystemPower)) {
        hc->Core->ShutLatched = 1;
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    RdcuXhciBotSleepClass(hc->Ctl,
        hc->SuspendSleep == (ULONG)PowerSystemHibernate ? 1UL :
        (hc->SuspendSleep >= (ULONG)PowerSystemSleeping1 &&
         hc->SuspendSleep <= (ULONG)PowerSystemSleeping3) ? 2UL : 0UL);
    status = RdcuCtlSuspend(hc->Ctl);
    if (status != RDCU_OK) {
        /* Not started or already suspended (RDCU_E_BUSY), or told gone:
         * the adapter touched nothing. */
        XhciLogNote(&hc->Core->Hc, "power.suspend.refused", (ULONG)status);
    }
    /* Task 49.24 (record 15 section 4.5.4, "Power"): the causes masked by
     * the suspend, then mode 4's readiness flag cleared and the bar set. */
    HcdMsg4Suspend(hc);
    /* Task 45.63 (record 13 section 5.8.1): the halt's proof, read while
     * the function is still in D0 - the callers' precondition - on a
     * started controller with its registers mapped, as hcdShutFlush reads
     * it. Nothing sets Run/Stop again before a resume, which clears it. */
    hc->SuspendHaltProven = 0;
    if (hc->BarVa != NULL && hc->Core->Hc.HcInfoStatus == XHCI_HC_OK &&
        !hc->Core->Hc.Tol.Unreadable) {
        hc->SuspendHaltProven =
            XhciTolHaltProven(XhciReadOp(&hc->Core->Hc, XHCI_OP_USBSTS));
    }
    HcdSuspSettleStale(hc);
}

/* IRQL: PASSIVE_LEVEL. The caller holds the power gate, no spin lock. */
static VOID hcdD0Refused(PHCD_CONTROLLER hc, NTSTATUS status, ULONG resumeAttempt);

/*
 * The resume on the contract (design record 0060, step W3), the power gate
 * held, the port switchover's route and the interrupt route repaired
 * after the bridge check. The contract's resume (RdcuCtlResume, rdc-usb-
 * core's adapter) clears the shutdown latch, advances the tolerance's start
 * generation, breaks the retry's clean run (task 50.31), and, unless the
 * controller stands at a terminal a resume would clear (hcdResumeContained,
 * which the adapter reads alike), resumes it: the phase PENDING, the
 * invalidation marked, XhciResumeController, a failed resume FAILED and
 * the in-place recovery's (task 45.23, design record 20 section 4.3), one
 * that succeeded the run of failed recoveries settled (design record 17
 * section 4.6), a left command's debt after a Restore State (task 50.30),
 * the resume keep made ready, task 38.10's post-resume quirks; then, in
 * either case, the controller read powered, the poller granted and the
 * work entry woken. Around it, this driver's own steps, when not
 * contained: the suspend's halt proof ended (task 45.63) and mode 4's
 * re-arm before it (design record 15 section 4.5.4, "Power": on success
 * the readiness flag and the interrupter's flag, so that the resume
 * enables it; on a re-arm that failed twice the resume still runs, with
 * nothing enabled, and the connection is lost after it, since a
 * reinitialization clears the failure latch), and a failed resume counted
 * after it; when contained, the retry's latched resume after it (task
 * 50.31, design record 38 section 9: with tries enabled and every row
 * true, a latched controller taken to D0 without reinitializing).
 * IRQL: PASSIVE_LEVEL; the power gate held and no spin lock held.
 * On the power work item's thread when mode 4 is live (hcdD0Done
 * defers then).
 */
static NTSTATUS hcdResumeOnContract(PHCD_CONTROLLER hc)
{
    ULONG contained;
    ULONG failed;
    ULONG bridge;
    NTSTATUS status;

    /* Only a resume that the core can attempt may open a bridge. */
    contained = hcdResumeContained(hc);
    status = HcdBmeCheck(hc, &bridge, contained ? HcdBmeRefuse : HcdBmeRepair);
    HcdBmeNotes(hc);
    if (!NT_SUCCESS(status)) {
        hc->SuspendedInD0 = 1;
        hc->ResumeFailures++;
        hcdD0Refused(hc, status, 1);
        return status;
    }
    hc->SuspendedInD0 = 0;
    HcdPswRoute(hc);
    HcdPirqResume(hc);
    contained = hcdResumeContained(hc);
    failed = 0;
    if (!contained) {
        hc->SuspendHaltProven = 0;
        failed = HcdMsg4Resume(hc);
    }
    HcdQuirkPowerAccess(hc->Core, 1);
    (VOID)RdcuCtlResume(hc->Ctl);
    if (contained) {
        (VOID)HcdRetryResumeLatched(hc);
        return STATUS_SUCCESS;
    }
    /* A resume that was attempted and failed ends FAILED (a D0 the bus
     * failed before it left FAILED too, but the attempt set PENDING
     * first). */
    if (hc->Core->ResumePhase == RDCU_RESUME_FAILED) {
        hc->ResumeFailures++;
    }
    if (failed) {
        HcdMsg4LostLatch(hc, (failed == 2) ? HCD_MSG4_LOST_BRAKED
                                           : HCD_MSG4_LOST_REARM);
    }
    return STATUS_SUCCESS;
}

/*
 * The shutdown, the controller suspended by its D3 or before it (37.3,
 * record 13 section 5.8): the latch set - already, when this D3 halted
 * the controller (hcdSuspendSettled) - then what waits for a D0 that will
 * not come completed DEVICE_NOT_RESPONDING: the queued commands always,
 * the transfers only on the halt's positive proof, the buffer not pinned
 * and the controller not contained (XhciTolShutFlush). The proof is
 * USBSTS read here, HCH set on a window that decodes (XhciTolHaltProven),
 * and only while the function is still in D0 - the caller sets the new
 * device state after this - so a controller the bus already has in D3
 * keeps its transfers. The quiesce's flags are not the proof: it clears
 * them on a configuration space that reads all-ones too (task 37.3).
 * Idempotent. No thread is created and none waited on (36.35); completions
 * are made here or by each PDO's refusal timer. The power gate held, so the
 * thread is not in a pass; IRQL: PASSIVE_LEVEL.
 */
static VOID hcdShutFlush(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    ULONG halted;
    ULONG mask;
    ULONG cmds;

    halted = 0;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Core->ShutLatched = 1;
    /* A started lifetime with its BAR mapped: a stopped FDO keeps
     * HcInfoStatus and its recorded D0 but its registers are unmapped
     * (hcd_ctl.c; reviewed and revised after 4de0f999). */
    if (hc->ControllerStarted && hc->BarVa != NULL &&
        hc->Common.DevicePower == PowerDeviceD0 &&
        hc->Core->Hc.HcInfoStatus == XHCI_HC_OK && !hc->Core->Hc.Tol.Unreadable) {
        halted = XhciTolHaltProven(XhciReadOp(&hc->Core->Hc, XHCI_OP_USBSTS));
    }
    mask = XhciTolShutFlush(1, halted,
                            hc->Core->CommonBufferPinned != 0 ? 1UL : 0UL,
                            hc->Core->Hc.Tol.Unreadable != 0 ? 1UL : 0UL);
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    cmds = 0;
    if (mask & XHCI_TOL_SHUT_CMDS) {
        cmds = HcdCfgShutFlush(hc);
    }
    if (mask & XHCI_TOL_SHUT_XFERS) {
        HcdIoShutFlush(hc->Core);
    }
    if (cmds > 0x00FFFFFFUL) {
        cmds = 0x00FFFFFFUL;
    }
    XhciLogNote(&hc->Core->Hc, "power.shut", (cmds << 8) | mask);
}

/* A D0: the shutdown latch cleared before the resume, so the bus serves
 * again (record 13 section 5.8). The power gate held; IRQL:
 * PASSIVE_LEVEL. */
static VOID hcdShutClear(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Core->ShutLatched = 0;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/* How long a D0 waits for the thread's pass to keep or drop the devices
 * of a resume's re-initialization (task 45.23): every restore is a few
 * commands and descriptor reads a device, so this bound is only met when
 * the thread cannot run - the D0 then completes, and what comes after is
 * the pass's whenever it runs. */
#define HCD_RKEEP_D0_WAIT_MS    15000UL

/* Task 45.23 (design record 20 section 4.3.2): the D0 of a resume that
 * re-initialized waits, outside the power gate the thread's pass takes,
 * until that pass has kept or dropped the devices, so the function
 * drivers above, which PnP powers only after this D0, never submit to a
 * device left between the two. Polled at 10 ms - no event wait, whose
 * unsatisfied return on Windows 98 would need the same loop - and bounded
 * (HCD_RKEEP_D0_WAIT_MS). IRQL: PASSIVE_LEVEL. The caller holds no spin lock
 * and no gate: hcdD0Finish and hcdDirectTransition call it after leaving the
 * power gate. Takes no lock itself; its log note takes the controller lock
 * (a spin lock) inside XhciLogNote and lets it go. */
static VOID hcdResumeKeepWait(PHCD_CONTROLLER hc)
{
    LARGE_INTEGER due;
    ULONG waited;

    for (waited = 0; hc->Core->ResumeKeepPending != 0 &&
                     waited < HCD_RKEEP_D0_WAIT_MS;
         waited += 10) {
        HcdRelativeMs(&due, 10);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    if (waited != 0) {
        XhciLogNote(&hc->Core->Hc, "resume.keep.d0wait",
                    (waited & 0x00FFFFFFUL) |
                        (hc->Core->ResumeKeepPending != 0 ? 0x80000000UL : 0UL));
    }
}

/*
 * Task 45.63 (design record 13 section 5.8.1): the bus below failed this
 * D0 - Windows 10's PCI driver answers STATUS_NO_SUCH_DEVICE when the
 * function is gone after a sleep (a dock unplugged while asleep; QEMU's
 * wake reset reads the same) - so the function stays out of D0, nothing
 * here touches it, and no D0 serves what the bus holds. Until PnP removes
 * it, or a later D0 clears the latch, every request held or sent is ended
 * as at the shutdown (section 5.8): the latch set, the resume's state
 * FAILED for the UAS driver's wake check (design record 20 section 4.3.3),
 * the commands completed, the transfers on the suspend's proof of the
 * halt (hcdSuspendSettled), the window itself being unreadable now, and
 * a selectively suspended PDO's pended D0 settled (HcdSuspSettleLatched). A
 * function driver whose D0 waits on a request to its PDO (Windows 10's
 * HID stack) then sees it fail, its D0 ends, and PnP's removal of the
 * controller can run. The power gate held; IRQL: PASSIVE_LEVEL.
 */
static VOID hcdD0Refused(PHCD_CONTROLLER hc, NTSTATUS status, ULONG resumeAttempt)
{
    KIRQL oldIrql;
    ULONG mask;
    ULONG cmds;

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->D0Refusals++;
    hc->Core->ShutLatched = 1;
    if (hc->Core->ResumePhase == RDCU_RESUME_PENDING ||
        (resumeAttempt && hc->Core->ResumePhase != RDCU_RESUME_FAILED)) {
        hc->Core->ResumePhase = RDCU_RESUME_FAILED;
        hc->Core->MarkGen++;
    }
    mask = 0;
    if (hc->ControllerStarted) {
        mask = XhciTolShutFlush(1, hc->SuspendHaltProven,
                                hc->Core->CommonBufferPinned != 0 ? 1UL : 0UL,
                                hc->Core->Hc.Tol.Unreadable != 0 ? 1UL : 0UL);
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    cmds = 0;
    if (mask & XHCI_TOL_SHUT_CMDS) {
        cmds = HcdCfgShutFlush(hc);
    }
    if (mask & XHCI_TOL_SHUT_XFERS) {
        HcdIoShutFlush(hc->Core);
    }
    /* A selectively suspended PDO's D0 pended before the latch: no
     * powered pass comes for it (record 14 section 4.4). */
    HcdSuspSettleLatched(hc);
    if (cmds > 0x00FFFFFFUL) {
        cmds = 0x00FFFFFFUL;
    }
    XhciLogNote(&hc->Core->Hc, "power.d0.refused", (ULONG)status);
    XhciLogNote(&hc->Core->Hc, "power.d0.flush", (cmds << 8) | mask);
}

/* The resume half of a D0, then the IRP's completion. A D0 refused by
 * the bus or the bridge check leaves the published device power alone.
 * IRQL: PASSIVE_LEVEL. The caller holds no lock; it takes and lets go the power
 * gate (an event, not a spin lock) around the state change and the resume,
 * and has left it before hcdResumeKeepWait and the IRP's completion. */
static VOID hcdD0Finish(PHCD_CONTROLLER hc, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    ULONG resumed;
    NTSTATUS status;

    stack = IoGetCurrentIrpStackLocation(irp);
    if (!NT_SUCCESS(irp->IoStatus.Status)) {
        /* Only a suspended controller: one still running in D0 (a D0 asked
         * for a function already there) goes on serving. */
#if defined(XHCI_FLAVOUR_QEMU)
        HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_POWER);
#endif
        HcdPowerGateEnter(hc);
        if (hc->Common.DevicePower != PowerDeviceD0 || hc->SuspendedInD0) {
            hcdD0Refused(hc, irp->IoStatus.Status, 0);
        }
        HcdPowerGateLeave(hc);
#if defined(XHCI_FLAVOUR_QEMU)
        HcdEnumLeaveClear(hc->Core, HCD_LEAVE_POWER);
#endif
        PoStartNextPowerIrp(irp);
        IoCompleteRequest(irp, IO_NO_INCREMENT);
#if defined(XHCI_FLAVOUR_QEMU)
        HcdInjRealLeave(hc);
#endif
        HcdIoLeave(hc);
        return;
    }
#if defined(XHCI_FLAVOUR_QEMU)
    HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_POWER);
#endif
    HcdPowerGateEnter(hc);
    hcdShutClear(hc);
    resumed = 0;
    if (hc->ControllerStarted &&
        (hc->Common.DevicePower != PowerDeviceD0 || hc->SuspendedInD0)) {
        /* The contract grants the poller only after its resume. */
        status = hcdResumeOnContract(hc);
        if (!NT_SUCCESS(status)) {
            irp->IoStatus.Status = status;
        }
        resumed = 1;
    }
    if (NT_SUCCESS(irp->IoStatus.Status)) {
        hc->Common.DevicePower = PowerDeviceD0;
        /* The poller's service where no resume granted it, once D0 is
         * published and inside the gate (design record 15 section 5.3). */
        if (hc->ControllerStarted && !resumed) {
            HcdPollGrant(hc->Core);
        }
    }
    HcdPowerGateLeave(hc);
#if defined(XHCI_FLAVOUR_QEMU)
    HcdEnumLeaveClear(hc->Core, HCD_LEAVE_POWER);
#endif
    if (NT_SUCCESS(irp->IoStatus.Status)) {
        hcdResumeKeepWait(hc);
        (VOID)PoSetPowerState(hc->Common.Self, DevicePowerState,
                              stack->Parameters.Power.State);
    }
    PoStartNextPowerIrp(irp);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
#if defined(XHCI_FLAVOUR_QEMU)
    /* Record 17 section 4.15.16 E: the D0's bracket, where its finish
     * completes it. */
    HcdInjRealLeave(hc);
#endif
    HcdIoLeave(hc);
}

/*
 * The device transition a system IRP wanted, when the device IRP that should
 * have carried it could not be requested (PoRequestPowerIrp failed, so no
 * IRP and no callback follow; task 26-A.2). Without that IRP the bus does
 * not change the function's power, so only what is safe on the bus's present
 * state is done:
 *
 *   - toward sleep, with the function still in D0: the controller is
 *     suspended - its DMA stopped before the system sleeps - and
 *     SuspendedInD0 records that the controller is suspended while the bus
 *     still holds it in D0; the device state recorded stays D0;
 *   - toward S0, when an earlier fallback left it suspended in D0: it is
 *     resumed, the bus never having powered it down;
 *   - toward S0 with the function really in a lower state: nothing touches
 *     the hardware, which the bus has not powered, and the wake is counted.
 *
 * IRQL: PASSIVE_LEVEL.
 */
static ULONG hcdDirectTransitionGated(PHCD_CONTROLLER hc, PULONG handBack,
                                      PNTSTATUS resumeStatus);

/* IRQL: PASSIVE_LEVEL (hcdPowerWork, the one caller). The caller holds no
 * lock; this takes and lets go the power gate (an event, not a spin lock)
 * around hcdDirectTransitionGated, and waits in hcdResumeKeepWait with it
 * left. Returns 1 when the shutdown's hand-back on VMM (design record
 * 0060, section 18) was given to its thread, which then completes the
 * system IRP `irp`; 0 when the caller completes it. */

static ULONG hcdDirectTransition(PHCD_CONTROLLER hc, PIRP irp)
{
    ULONG flush;
    ULONG leaving;
    ULONG handBack;
    NTSTATUS resumeStatus;

    /* Task 50.30 step 3 (design record 17 section 4.15.3): toward sleep or
     * shutdown, the thread's command wait ends before the gate. */
    leaving = hc->PowerDirectWant != PowerDeviceD0;
#if defined(XHCI_FLAVOUR_QEMU)
    /* Record 17 section 4.15.16 E: before the route's bit; nested in the
     * system IRP's own, so it waits only for an exercise, never for that
     * IRP. */
    if (leaving) {
        HcdInjRealEnter(hc, HCD_INJ_REAL_DIRECT, 0);
    }
#endif
#if defined(XHCI_FLAVOUR_QEMU)
    HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_DIRECT);
#else
    if (leaving) {
        HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_DIRECT);
    }
#endif
    HcdPowerGateEnter(hc);
    handBack = 0;
    resumeStatus = STATUS_SUCCESS;
    flush = hcdDirectTransitionGated(hc, &handBack, &resumeStatus);
    HcdPowerGateLeave(hc);
#if defined(XHCI_FLAVOUR_QEMU)
    HcdEnumLeaveClear(hc->Core, HCD_LEAVE_DIRECT);
#else
    if (leaving) {
        HcdEnumLeaveClear(hc->Core, HCD_LEAVE_DIRECT);
    }
#endif
    /* A successful resume waits for its keep as a D0 does (task 45.23).
     * The system set-power IRP must keep its own completion status. */
    if (NT_SUCCESS(resumeStatus) && NT_SUCCESS(irp->IoStatus.Status)) {
        hcdResumeKeepWait(hc);
    }
    /* Task 38.10: the shutdown's records flushed, the gate left (design
     * record 20 section 6.4). */
    if (flush) {
        HcdQuirkShutdownFlush(hc);
    }
#if defined(XHCI_FLAVOUR_QEMU)
    if (leaving) {
        HcdInjRealLeave(hc);
    }
#endif
    /* Design record 0060, section 18.2: on VMM the shutdown's stop, the
     * release and the hand-back on the shutdown's thread, which completes
     * the system IRP after them. */
    if (handBack) {
        return hcdShutThreadStart(hc, irp, HCD_SHUT_DIRECT);
    }
    return 0;
}

/* The body of hcdDirectTransition, the power gate held. Returns 1 when a
 * shutdown quirk acted and its records want flushing; *handBack set to 1
 * when the shutdown is to give the controller back (hcdShutWhy, read with
 * the function still in D0, no device IRP having come). At a shutdown for
 * which no device D3 is asked for (RdcuS5NoDevice), a controller whose halt
 * the suspend did not prove has Bus Master Enable cleared here, as that D3
 * did; a D3 asked for from the work item never came on ME, and the shutdown
 * stood (issue 0129). *resumeStatus receives the outcome if the controller
 * resumes. IRQL: PASSIVE_LEVEL (the gate's holder waited on it). Takes no
 * lock itself: the caller holds the power gate, and no spin lock. */
static ULONG hcdDirectTransitionGated(PHCD_CONTROLLER hc, PULONG handBack,
                                      PNTSTATUS resumeStatus)
{
    ULONG flush;

    flush = 0;
    if (!hc->ControllerStarted) {
        /* No lifetime to suspend or resume - a stop has ended it, or no
         * start made one - and so no hardware of it to touch, as the
         * device IRPs' own paths decide (hcd_ctl.c, hcdStopBody). */
        return 0;
    }
    if (hc->PowerDirectWant != PowerDeviceD0) {
        if (hc->Common.DevicePower == PowerDeviceD0 && !hc->SuspendedInD0) {
            /* Record 15 section 4.2: revoke, then contain an owed
             * retirement, before the controller is suspended (the
             * contract's suspend makes both first). The finer timer barred
             * first, its release left to its thread (section 7.2.6):
             * nothing here waits for the call. */
            RdcuXhciTickBar(hc->Ctl);
            hcdSuspendSettled(hc);
            hc->SuspendedInD0 = 1;
        }
        if (hc->SuspendedInD0 && !hc->SuspendHaltProven &&
            RdcuS5NoDevice(RdcuPlatIsVmm() ? 1UL : 0UL,
                           (ULONG)hc->Common.SystemPower)) {
            HcdMsg4ClearBusMaster(hc->Core);
        }
        if (hc->Common.SystemPower == PowerSystemShutdown) {
            hcdShutFlush(hc);
            HcdPswRelease(hc);
            /* Task 38.10: Q4 and Q5 (design record 20 sections 4.4,
             * 4.5). */
            flush = HcdQuirkShutdown(hc);
            *handBack = hcdShutWhy(hc);
        }
        return flush;
    }
    if (hc->SuspendedInD0) {
        hcdShutClear(hc);
        *resumeStatus = hcdResumeOnContract(hc);
        return 0;
    }
    hc->WakesWithoutPower++;
    return 0;
}

/* IRQL: PASSIVE_LEVEL (a system worker thread). Holds no lock when the item
 * starts; it takes no spin lock itself, and the power gate it takes in the
 * SHUT kind and through hcdDirectTransition it lets go before it completes
 * the IRP. */
static HCD_WORK_ROUTINE(hcdPowerWork)
{
    PHCD_CONTROLLER hc;
    PIRP irp;
    ULONG kind;

    HCD_WORK_UNUSED_DEVICE();
    hc = (PHCD_CONTROLLER)context;
#if defined(XHCI_FLAVOUR_QEMU)
    (VOID)InterlockedDecrement(&hc->QemuPowerDeferred);
#endif
    irp = hc->PowerWorkIrp;
    kind = hc->PowerWorkKind;
    hc->PowerWorkIrp = NULL;
    hc->PowerWorkKind = 0;

    if (kind == HCD_POWER_WORK_DIRECT && hcdDirectTransition(hc, irp)) {
        /* The shutdown's thread completes it (design record 0060, section
         * 18.2). */
        return;
    }
    if (kind == HCD_POWER_WORK_SHUT) {
#if defined(XHCI_FLAVOUR_QEMU)
        HcdInjRealEnter(hc, HCD_INJ_REAL_SHUT, 0);
#endif
        /* Task 50.30 step 3: as a device IRP's, below. */
        HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_SHUT);
        HcdPowerGateEnter(hc);
        hcdShutFlush(hc);
        /* Out of D0 already: noted, nothing given back (design record
         * 0060, section 18.1). */
        (VOID)hcdShutWhy(hc);
        HcdPowerGateLeave(hc);
        HcdEnumLeaveClear(hc->Core, HCD_LEAVE_SHUT);
#if defined(XHCI_FLAVOUR_QEMU)
        HcdInjRealLeave(hc);
#endif
    }
    PoStartNextPowerIrp(irp);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
#if defined(XHCI_FLAVOUR_QEMU)
    /* Record 17 section 4.15.16 E: every kind here completes the system
     * IRP, whose bracket ends with it. */
    HcdInjRealLeave(hc);
#endif
    HcdIoLeave(hc);
}

/* IRQL: PASSIVE_LEVEL (a system worker thread). Holds no lock when the item
 * starts and takes none itself; hcdD0Finish takes the power gate. */
static HCD_WORK_ROUTINE(hcdPowerWorkD0)
{
    PHCD_CONTROLLER hc;
    PIRP irp;

    HCD_WORK_UNUSED_DEVICE();
    hc = (PHCD_CONTROLLER)context;
#if defined(XHCI_FLAVOUR_QEMU)
    (VOID)InterlockedDecrement(&hc->QemuPowerDeferred);
#endif
    irp = hc->PowerWorkD0Irp;
    hc->PowerWorkD0Irp = NULL;
    hcdD0Finish(hc, irp);
}

/* The power manager serializes each kind per device but lets a system IRP
 * and a device IRP be in flight together, so the device IRP's D0 has its
 * own item and slot: a D0 deferred from hcdD0Done at DISPATCH_LEVEL must
 * not overwrite a system IRP's deferral still queued, nor the reverse. The
 * system IRP's paths (SYSTEM, DIRECT, SHUT) share the other, one system
 * IRP being in flight at a time. IRQL: <= DISPATCH_LEVEL. Takes no lock, and
 * the callers hold none that it needs. The slot is written with no lock,
 * one IRP of each kind being in flight. */
static VOID hcdPowerDefer(PHCD_CONTROLLER hc, PIRP irp, ULONG kind)
{
#if defined(XHCI_FLAVOUR_QEMU)
    {
        /* Task 45.27 (record 15 section 8.1): counted before the item is
         * queued and uncounted when its work routine begins, so 2 here is
         * this deferral made while the other kind's routine had not yet
         * begun. The qemu flavour alone. */
        LONG pending;

        pending = InterlockedIncrement(&hc->QemuPowerDeferred);
        if (pending >= 2) {
            XHCI_DBG_VALUE("hcd: power defer overlap",
                           (kind << 16) | ((ULONG)pending & 0xFFUL));
        }
    }
#endif
    if (kind == HCD_POWER_WORK_D0) {
        hc->PowerWorkD0Irp = irp;
        HcdWorkQueue(hc->PowerWorkD0, hcdPowerWorkD0, hc);
        return;
    }
    hc->PowerWorkIrp = irp;
    hc->PowerWorkKind = kind;
    HcdWorkQueue(hc->PowerWork, hcdPowerWork, hc);
}

/* IRQL: <= DISPATCH_LEVEL (a completion routine). Takes no lock and holds
 * none of this driver's; hcdD0Finish, called here only at PASSIVE_LEVEL,
 * takes the power gate. */
static NTSTATUS NTAPI hcdD0Done(PDEVICE_OBJECT DeviceObject, PIRP Irp,
                                PVOID Context)
{
    PHCD_CONTROLLER hc;

    UNREFERENCED_PARAMETER(DeviceObject);

    hc = (PHCD_CONTROLLER)Context;
    /* A failed D0 takes the same route as one that succeeded (task 45.63):
     * hcdD0Finish ends what the bus holds before the IRP completes. Under
     * mode 4 with a connection live, always the work item: the library
     * binds and reverts the calling thread's affinity, which a borrowed
     * completion thread must not see (record 15 section 4.5.4). */
    if (KeGetCurrentIrql() == PASSIVE_LEVEL && !HcdMsg4Live(hc)) {
        hcdD0Finish(hc, Irp);
    } else {
        hcdPowerDefer(hc, Irp, HCD_POWER_WORK_D0);
    }
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* The device IRP the system IRP asked for has finished: the system IRP may
 * now complete. IRQL: <= DISPATCH_LEVEL. Takes no lock; holds none of this
 * driver's when the callback runs. */
static VOID NTAPI hcdSystemDeviceDone(PDEVICE_OBJECT DeviceObject,
                                      UCHAR MinorFunction,
                                      POWER_STATE PowerState, PVOID Context,
                                      PIO_STATUS_BLOCK IoStatus)
{
    PHCD_CONTROLLER hc;
    PIRP systemIrp;

    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(MinorFunction);
    UNREFERENCED_PARAMETER(PowerState);
    UNREFERENCED_PARAMETER(IoStatus);

    hc = (PHCD_CONTROLLER)Context;
    systemIrp = hc->PendingSystemIrp;
    hc->PendingSystemIrp = NULL;
    if (KeGetCurrentIrql() == PASSIVE_LEVEL) {
        PoStartNextPowerIrp(systemIrp);
        IoCompleteRequest(systemIrp, IO_NO_INCREMENT);
#if defined(XHCI_FLAVOUR_QEMU)
        HcdInjRealLeave(hc);
#endif
        HcdIoLeave(hc);
    } else {
        hcdPowerDefer(hc, systemIrp, HCD_POWER_WORK_SYSTEM);
    }
}

/*
 * The device IRP a system IRP wants, asked for; when it cannot be (no IRP
 * and no callback follow) the work item makes the transition itself and
 * then completes the system IRP. Returns 1: the system IRP is owned by
 * what follows either way. IRQL: <= DISPATCH_LEVEL. Takes no lock; the
 * caller (hcdSystemDone, a completion routine) holds none.
 */
static ULONG hcdSystemRequest(PHCD_CONTROLLER hc, PIRP Irp,
                              DEVICE_POWER_STATE want)
{
    POWER_STATE state;
    NTSTATUS status;

    hc->PendingSystemIrp = Irp;
    state.DeviceState = want;
    status = PoRequestPowerIrp(hc->Pdo, IRP_MN_SET_POWER, state,
                               hcdSystemDeviceDone, hc, NULL);
    if (!NT_SUCCESS(status)) {
        hc->PendingSystemIrp = NULL;
        hc->PowerRequestFailures++;
        hc->PowerDirectWant = want;
        hcdPowerDefer(hc, Irp, HCD_POWER_WORK_DIRECT);
    }
    return 1;
}

/* IRQL: <= DISPATCH_LEVEL (a completion routine). Takes no lock and holds
 * none of this driver's. */
static NTSTATUS NTAPI hcdSystemDone(PDEVICE_OBJECT DeviceObject, PIRP Irp,
                                    PVOID Context)
{
    PHCD_CONTROLLER hc;
    PIO_STACK_LOCATION stack;
    DEVICE_POWER_STATE want;

    UNREFERENCED_PARAMETER(DeviceObject);

    hc = (PHCD_CONTROLLER)Context;
    stack = IoGetCurrentIrpStackLocation(Irp);
    if (NT_SUCCESS(Irp->IoStatus.Status)) {
        hc->Common.SystemPower = stack->Parameters.Power.State.SystemState;
    }
    want = (hc->Common.SystemPower == PowerSystemWorking) ? PowerDeviceD0
                                                           : PowerDeviceD3;
    if (NT_SUCCESS(Irp->IoStatus.Status) && hc->ControllerStarted &&
        want == PowerDeviceD0 && hc->Common.DevicePower == PowerDeviceD0 &&
        hc->SuspendedInD0) {
        /* An earlier fallback suspended it in D0: no device IRP is owed,
         * only the resume. */
        hc->PowerDirectWant = PowerDeviceD0;
        hcdPowerDefer(hc, Irp, HCD_POWER_WORK_DIRECT);
        return STATUS_MORE_PROCESSING_REQUIRED;
    }
    if (NT_SUCCESS(Irp->IoStatus.Status) && hc->ControllerStarted &&
        want == hc->Common.DevicePower && want != PowerDeviceD0 &&
        XhciTolShutLatch((ULONG)hc->Common.SystemPower)) {
        /* 37.3: the shutdown finds the function already out of D0, so no
         * device IRP is asked for and none would latch: the work item
         * latches and flushes at PASSIVE_LEVEL under the power gate, then
         * completes the system IRP. */
        hcdPowerDefer(hc, Irp, HCD_POWER_WORK_SHUT);
        return STATUS_MORE_PROCESSING_REQUIRED;
    }
    if (!NT_SUCCESS(Irp->IoStatus.Status) || !hc->ControllerStarted ||
        want == hc->Common.DevicePower) {
        PoStartNextPowerIrp(Irp);
#if defined(XHCI_FLAVOUR_QEMU)
        HcdInjRealLeave(hc);
#endif
        HcdIoLeave(hc);
        return STATUS_SUCCESS;
    }

    if (RdcuS5NoDevice(RdcuPlatIsVmm() ? 1UL : 0UL,
                       (ULONG)hc->Common.SystemPower)) {
        /* The shutdown of Windows 95, 98 and ME: no device IRP asked for,
         * the work item makes the transition and the function stays in
         * D0; where its halt is not proved its bus mastering is ended
         * there (hcdDirectTransitionGated). */
        hc->PowerDirectWant = want;
        hcdPowerDefer(hc, Irp, HCD_POWER_WORK_DIRECT);
        return STATUS_MORE_PROCESSING_REQUIRED;
    }
    (VOID)hcdSystemRequest(hc, Irp, want);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* The power dispatch (hcdDispatchPower, for the controller's FDO). IRQL:
 * PASSIVE_LEVEL (the FDO is DO_POWER_PAGABLE). The caller holds no lock and
 * this takes no spin lock; for a device IRP to D1 to D3 it takes and lets go
 * the power gate (an event) around the state change, and a D0 or a system
 * IRP is forwarded with the count held, to be completed by its completion
 * routine. */
NTSTATUS HcdControllerPower(PHCD_CONTROLLER hc, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    NTSTATUS status;
    ULONG flush;
    ULONG handBack;
    ULONG pended;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG bracketed;
#endif

    stack = IoGetCurrentIrpStackLocation(irp);
    XHCI_DBG_VALUE("hcd: power minor, type, state",
                   ((ULONG)stack->MinorFunction << 16) |
                       ((ULONG)stack->Parameters.Power.Type << 8) |
                       (ULONG)stack->Parameters.Power.State.DeviceState);

    if (!HcdIoEnter(hc)) {
        PoStartNextPowerIrp(irp);
        return HcdCompleteIrp(irp, STATUS_DELETE_PENDING, 0);
    }
    pended = 0;

#if defined(XHCI_FLAVOUR_QEMU)
    /* Record 17 section 4.15.16 E: every IRP_MN_SET_POWER meets fault 2D's
     * exercise ended, for the whole of the driver's handling of it: the
     * bracket is left where a D0's finish completes it, at each end of a
     * system IRP, and for a device IRP to D1 to D3 once it is forwarded. */
    bracketed = 0;
    if (stack->MinorFunction == IRP_MN_SET_POWER) {
        bracketed = 1;
        HcdInjRealEnter(
            hc,
            (stack->Parameters.Power.Type == DevicePowerState)
                ? (HCD_INJ_REAL_DEVICE |
                   ((ULONG)stack->Parameters.Power.State.DeviceState & 0xFUL))
                : (HCD_INJ_REAL_SYSTEM |
                   ((ULONG)stack->Parameters.Power.State.SystemState & 0xFUL)),
            0);
    }
#endif

    if (stack->MinorFunction == IRP_MN_SET_POWER &&
        stack->Parameters.Power.Type == DevicePowerState &&
        stack->Parameters.Power.State.DeviceState == PowerDeviceD0) {
        /* The count is held until hcdD0Finish completes the IRP. */
        IoMarkIrpPending(irp);
        IoCopyCurrentIrpStackLocationToNext(irp);
        HCD_SET_COMPLETION_ALWAYS(irp, hcdD0Done, hc);
        (VOID)PoCallDriver(hc->LowerDevice, irp);
        return STATUS_PENDING;
    }

    if (stack->MinorFunction == IRP_MN_SET_POWER &&
        stack->Parameters.Power.Type == SystemPowerState) {
        /* Design record 0060, section 18.5: when the shutdown's system
         * IRP reached this driver, the hand-back's deadline counted from
         * it. */
        if (stack->Parameters.Power.State.SystemState ==
                PowerSystemShutdown &&
            !hc->ShutSystemSeen) {
            hc->ShutSystemMs = RdcuSvcClockMs();
            hc->ShutSystemSeen = 1;
        }
        /* The count is held until the system IRP completes. */
        IoMarkIrpPending(irp);
        IoCopyCurrentIrpStackLocationToNext(irp);
        HCD_SET_COMPLETION_ALWAYS(irp, hcdSystemDone, hc);
        (VOID)PoCallDriver(hc->LowerDevice, irp);
        return STATUS_PENDING;
    }

    if (stack->MinorFunction == IRP_MN_SET_POWER) {
        flush = 0;
        handBack = 0;
        /* Task 50.30 step 3 (design record 17 section 4.15.3): a device
         * IRP to D1 to D3 ends the thread's command wait before the gate,
         * which the enumeration holds; lifted when the IRP leaves it. */
        HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_POWER);
        HcdPowerGateEnter(hc);
        if (hc->ControllerStarted &&
            hc->Common.DevicePower == PowerDeviceD0 && !hc->SuspendedInD0) {
            /* Record 15 section 4.2: revoke, then contain an owed
             * retirement, before the controller is suspended (the
             * contract's suspend makes both first). The finer timer barred
             * first, its release left to its thread (section 7.2.6): this
             * IRP's completion waits for no call. */
            RdcuXhciTickBar(hc->Ctl);
            hcdSuspendSettled(hc);
        }
        /* Task 34.3: the shutdown's D3 hands the connectors back to EHCI,
         * as Linux's xhci_shutdown does on these chipsets; a sleep keeps
         * them, and its D0 routes them again. Before it, 37.3's flush of
         * what would wait for a D0 that will not come. */
        if (hc->Common.SystemPower == PowerSystemShutdown) {
            hcdShutFlush(hc);
            HcdPswRelease(hc);
            /* Task 38.10: Q4 and Q5 (design record 20 sections 4.4 and
             * 4.5), while the function is still in D0. */
            flush = HcdQuirkShutdown(hc);
            /* Design record 0060, section 18.1: read before the device
             * state is set below. */
            handBack = hcdShutWhy(hc);
        }
        /* Suspended either way now, and the D0 that follows resumes it. */
        hc->SuspendedInD0 = 0;
        HcdQuirkPowerAccess(hc->Core, 0);
        hc->Common.DevicePower = stack->Parameters.Power.State.DeviceState;
        HcdPowerGateLeave(hc);
        HcdEnumLeaveClear(hc->Core, HCD_LEAVE_POWER);
        /* Task 38.10: their records to the sink, bounded, with the gate
         * left so the thread's pass can run (record 20 section 6.4); before
         * the D3 IRP goes down. */
        if (flush) {
            HcdQuirkShutdownFlush(hc);
        }
        /* Design record 0060, section 18.2: on VMM the shutdown's stop,
         * the release and the hand-back on the shutdown's thread, the
         * function still in D0, which sends the D3 down after them; the
         * IRP marked pending before the thread can touch it. A thread not
         * made: the D3 goes on as today, nothing given back. */
        if (handBack) {
            IoMarkIrpPending(irp);
            pended = 1;
            if (hcdShutThreadStart(hc, irp, HCD_SHUT_D3)) {
                return STATUS_PENDING;
            }
        }
        (VOID)PoSetPowerState(hc->Common.Self, DevicePowerState,
                              stack->Parameters.Power.State);
        irp->IoStatus.Status = STATUS_SUCCESS;
    } else if (stack->MinorFunction == IRP_MN_QUERY_POWER) {
        irp->IoStatus.Status = STATUS_SUCCESS;
    }

    PoStartNextPowerIrp(irp);
    if (pended) {
        /* Marked pending for a shutdown's thread that was not had: the
         * location copied, as for any IRP already marked pending. */
        IoCopyCurrentIrpStackLocationToNext(irp);
    } else {
        IoSkipCurrentIrpStackLocation(irp);
    }
    status = PoCallDriver(hc->LowerDevice, irp);
#if defined(XHCI_FLAVOUR_QEMU)
    /* A device IRP to D1 to D3: nothing of the driver's runs for it after
     * its forwarding, and the controller now reads suspended. */
    if (bracketed) {
        HcdInjRealLeave(hc);
    }
#endif
    HcdIoLeave(hc);
    /* Marked pending for a shutdown's thread that could not be made. */
    return pended ? STATUS_PENDING : status;
}
