/*
 * rdcu_hcd_pnp.c - PnP for the controller FDO of rdcuxhci.sys.
 *
 * Windows 98 never sends IRP_MN_SURPRISE_REMOVAL (Oney, Programming the
 * Microsoft Windows Driver Model, p. 191): a device that leaves arrives as an
 * IRP_MN_REMOVE_DEVICE with no stop or surprise removal before it, so the
 * remove handler is written to be the first PnP IRP the object sees after a
 * start, and runs the same teardown the surprise removal does.
 *
 * IRQL: every function here runs at PASSIVE_LEVEL except hcdSignalOnComplete,
 * a completion routine (<= DISPATCH_LEVEL). The controller's start and stop
 * are rdcu_hcd_ctl.c's.
 *
 * Lock statements: a lock here is a spin lock or a lock of the contract. The
 * power gate (the controller thread's work pass) and the door gate (start and
 * stop) are events: a caller may hold one across a call that says no lock is
 * held, and a function says where it must run under one or outside it.
 */

#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"
#include "rdcu_coexk.h"
#include "rdcu_sfr.h"

/* A completion routine, run in the lower driver's completion context. IRQL:
 * <= DISPATCH_LEVEL; takes no lock of its own and holds no spin lock; it only sets
 * the forwarding caller's event. */
static NTSTATUS NTAPI hcdSignalOnComplete(PDEVICE_OBJECT DeviceObject,
                                          PIRP Irp, PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Irp);

    (VOID)KeSetEvent((PKEVENT)Context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* IoForwardIrpSynchronously is XP-era and blocks the load on Windows 2000
 * (a denied import; scripts\imports); this is its replacement.
 * Forwards the IRP and waits for its completion. IRQL: PASSIVE_LEVEL (it
 * waits); the caller holds no spin lock, and none is taken here. */
NTSTATUS HcdForwardAndWait(PHCD_CONTROLLER hc, PIRP irp)
{
    KEVENT done;
    NTSTATUS status;

    KeInitializeEvent(&done, NotificationEvent, FALSE);
    IoCopyCurrentIrpStackLocationToNext(irp);
    HCD_SET_COMPLETION_ALWAYS(irp, hcdSignalOnComplete, &done);
    status = IoCallDriver(hc->LowerDevice, irp);
    if (status == STATUS_PENDING) {
        (VOID)HcdWaitEvent(&done, 0);
        status = irp->IoStatus.Status;
    }
    return status;
}

/* IRQL: PASSIVE_LEVEL; no spin lock held or taken. Pending START has
 * a stopped-clock cap. The completion fence keeps the PnP manager's
 * IRP and the stack event alive until the lower stack returns ownership. */
NTSTATUS HcdForwardStart(PDEVICE_OBJECT lower, PIRP irp)
{
    KEVENT done;
    NTSTATUS status;

    KeInitializeEvent(&done, NotificationEvent, FALSE);
    IoCopyCurrentIrpStackLocationToNext(irp);
    HCD_SET_COMPLETION_ALWAYS(irp, hcdSignalOnComplete, &done);
    status = IoCallDriver(lower, irp);
    if (status == STATUS_PENDING &&
        !HcdWaitEventBounded(&done, 60000UL, "pnp.start.poll.cap")) {
        XHCI_DBG_TEXT("hcd: forwarded start timed out");
        (VOID)HcdWaitEvent(&done, 0);
        irp->IoStatus.Information = 0;
        return STATUS_IO_TIMEOUT;
    }
    return irp->IoStatus.Status;
}

/*
 * A start that failed (design record 0261): the start-failure record
 * written with the step the start recorded, and on Windows 98 SE and ME,
 * where Plug and Play keeps the device object after a failed start (it
 * stops it; on NT it removes it), the door's names made, if no earlier
 * start made them, with the door limited to the log, so the USB Tree can
 * read why. Then the IRP completed with the start's status. IRQL:
 * PASSIVE_LEVEL (the PnP manager's start thread). Holds no lock on entry
 * and takes none itself: the callees take their own locks and let them
 * go.
 */
static NTSTATUS hcdStartFailed(PHCD_CONTROLLER hc, PIRP irp, NTSTATUS status,
                               ULONG_PTR information)
{
    HcdCtlSfrRecord(hc, status);
    if (RdcuPlatIsVmm()) {
        hc->StartFailed = 1;
        HcdDoorControllerFailed(hc);
    }
    return HcdCompleteIrp(irp, status, information);
}

/* IRQL: PASSIVE_LEVEL (the PnP manager's start thread). Holds no lock on
 * entry and takes none itself: the power gate (not a spin lock) is entered
 * and left around the poller's grant, and the callees take their own locks
 * inside their paths. */
static NTSTATUS hcdStart(PHCD_CONTROLLER hc, PIRP irp)
{
    NTSTATUS status;

    /*
     * A START to a controller already started - which the START contract
     * allows, with resources that may have changed - is not served: the
     * start that follows would zero the live extension and make a second
     * thread, and a restart in place would need a rundown of every child
     * caller the stop does not give. The running lifetime is stopped as a
     * surprise removal stops it (its devices depart; the root hub stays),
     * before the lower driver applies a new grant under it, and the START
     * fails, unforwarded: on NT, PnP then removes the controller, on
     * Windows 98 and ME it stops it. No PnP manager has been seen to send
     * one. A start on an FDO whose map pump a fail-closed stop quarantined
     * (RdcUsbDmaStaging 0 alone; rdcu_hcd_dma.c, HcdDmaMapDrain) is
     * refused the same way, before anything of the lifetime is touched;
     * with staging no channel request is ever outstanding.
     */
    if (hc->ControllerStarted || hc->MapQuarantined) {
        XhciLogNote(&hc->Core->Hc, "pnp.start.refused",
                    (hc->ControllerStarted ? 1UL : 0UL) |
                        (hc->MapQuarantined ? 2UL : 0UL));
        if (hc->ControllerStarted) {
            /* The live lifetime ends here, so the leave flag first: the
             * retry of a failed controller commits no recovery once it is
             * published. */
            HcdRetryLeave(&hc->Core->Hc, XHCI_RETRY_PNP_START_LIVE,
                          XHCI_RETRY_PHASE_ENTRY, XHCI_RETRY_OUT_OK);
            HcdDoorControllerStop(hc);
            HcdStopController(hc);
            hc->Common.PnpState = HCD_PNP_STOPPED;
        }
        hc->SfrStep = RDCU_SFR_STEP_REFUSED;
        hc->SfrDetail = 0xFFFFFFFFUL;
        hc->SfrDetail2 = 0;
        return hcdStartFailed(hc, irp, STATUS_DEVICE_CONFIGURATION_ERROR, 0);
    }

    /*
     * Beside WINUSB's NT driver (design record 0061, section 7; questions
     * 1437 and 1457 to 1460): on NT 3.1 to 4.0, where nothing lists the
     * controllers another stack runs, a controller is not taken while that
     * driver is loaded, asked again at every start. The start fails
     * unforwarded, as the refusal above, before anything of the lifetime
     * is touched; the note gives the verdict (the kind, and the name that
     * decided it) and the open's status when it failed.
     */
    {
        NTSTATUS coexStatus;
        ULONG coex;

        coex = RdcuCoexLook(RdcuPlatIsNt() ? 1UL : 0UL, &coexStatus);
        if (!RdcuCoexTakes(coex)) {
            XhciLogNote(&hc->Core->Hc, "pnp.start.winusb", coex);
            if (RDCU_COEX_KIND(coex) == RDCU_COEX_KIND_UNSURE) {
                XhciLogNote(&hc->Core->Hc, "pnp.start.winusb.status",
                            (ULONG)coexStatus);
            }
            XHCI_DBG_TEXT(RdcuCoexWhy(coex));
            hc->SfrStep = RDCU_SFR_STEP_REFUSED;
            hc->SfrDetail = coex;
            hc->SfrDetail2 = (ULONG)coexStatus;
            return hcdStartFailed(hc, irp, STATUS_DEVICE_CONFIGURATION_ERROR,
                                  0);
        }
    }

    /* The interrupt routing record describes this attempt from here on,
     * whoever refuses it, so a door handle still open shows no earlier
     * start's run. */
    HcdPirqStartAttempt(hc);
    status = HcdForwardStart(hc->LowerDevice, irp);
    if (!NT_SUCCESS(status)) {
        hc->SfrStep = RDCU_SFR_STEP_LOWER;
        hc->SfrDetail = 0;
        hc->SfrDetail2 = 0;
        return hcdStartFailed(hc, irp, status, irp->IoStatus.Information);
    }

    status = HcdStartController(hc, irp);
    if (!NT_SUCCESS(status)) {
        return hcdStartFailed(hc, irp, status, 0);
    }
    /* A start that succeeded clears a failure record left there, and the
     * door serves in full again (design record 0261, section 3): the flag
     * set by a failed start stays through a retry, so no request admitted
     * as the log alone runs against a start that fails again. */
    HcdCtlSfrRecord(hc, status);
    hc->StartFailed = 0;
    if (NT_SUCCESS(status)) {
        hc->Common.PnpState = HCD_PNP_STARTED;
        hc->Common.DevicePower = PowerDeviceD0;
        /* The poller's service, after D0 is published, since the poller's
         * admission reads it, and inside the power gate, so no suspend or
         * resume publishes its own state between the grant's checks and its
         * kick: the watcher or the server opened by the start is armed
         * here. */
#if defined(XHCI_FLAVOUR_QEMU)
        /* The new controller thread can already own the gate. */
        HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_POWER);
#endif
        HcdPowerGateEnter(hc);
        HcdPollGrant(hc->Core);
        HcdPowerGateLeave(hc);
#if defined(XHCI_FLAVOUR_QEMU)
        HcdEnumLeaveClear(hc->Core, HCD_LEAVE_POWER);
#endif
        /* The finer timer's thread, after the start succeeded and the
         * poller is granted, here in the PnP manager's start thread rather
         * than by the controller thread, so its creation does not stand in
         * that thread's pass; on 32-bit Vista and 7 the helper's timer
         * routine is copied from the binding the filter and the start made,
         * in this serialisation, so no later filter's look races the
         * timer's read. */
        HcdTmrCreate(hc);
        /* The door's names (rdcu_hcd_door.c), best effort: a missing name
         * costs a property page, not the controller. */
        HcdDoorControllerStart(hc);
        /* The root hub, the controller's one child. A failure leaves the
         * controller started and the bus empty; it is traced, and the next
         * start tries again. */
        if (!NT_SUCCESS(HcdRootHubCreatePdo(hc))) {
            XHCI_DBG_TEXT("hcd: root hub PDO not created");
        }
    }
    return HcdCompleteIrp(irp, status, 0);
}

/* Windows 98's surprise removal is this IRP with nothing before it, so the
 * controller is stopped here if nothing stopped it yet - the same teardown
 * IRP_MN_SURPRISE_REMOVAL runs on NT.
 * IRQL: PASSIVE_LEVEL. Holds no lock on entry and takes none itself: it
 * waits out the outstanding-I/O count, which a held lock would block, and
 * the callees take their own locks inside their paths. */
static NTSTATUS hcdRemove(PHCD_CONTROLLER hc, PIRP irp)
{
    NTSTATUS status;

#if defined(XHCI_FLAVOUR_QEMU)
    /* The test build's query-stop exercise (injected fault 2D) ended, by
     * its hand-off with no reconnection, before anything of the removal, so
     * the removal meets a state the exercise left consistent; a terminal
     * request, never lowered (the extension goes after it). */
    HcdInjRealEnter(hc, IRP_MN_REMOVE_DEVICE, 1);
#endif
    /*
     * Admission closes first, then what holds the outstanding-I/O count is
     * waited out, and only then is the controller stopped and its resources
     * released. What holds it: every IRP while it is inside this driver's
     * dispatch, and the D0 and system SET_POWER IRPs - which suspend or
     * resume the controller - until they complete. An IRP this driver only
     * forwards releases the count when the lower driver's dispatch returns,
     * and touches nothing of the controller's after it is forwarded. The
     * bias AddDevice set is dropped here.
     */
    hc->Common.PnpState = HCD_PNP_REMOVED;
    /* A removal with no surprise removal first (98 SE and ME report a
     * departed controller with this IRP alone) ends the thread's command
     * wait, which can wait on for the engine's verdict well past the
     * command's own timeout, before the outstanding I/O is waited out
     * below. Never cleared. */
    HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_REMOVE);
    /* Task 49.24 (record 15 sections 4.5.4 and 4.5.17): mode 4's flag
     * closed before the outstanding I/O is waited out, the causes masked
     * first where the controller is proven still there: 98 SE and ME
     * report a departed controller here alone, and another client of the
     * vector still enters the routine. */
    HcdMsg4Gone(hc, 0);
    HcdIoLeave(hc);
    (VOID)HcdWaitEvent(&hc->RemoveEvent, 0);
    /* The shutdown's thread on VMM, which let its count go before its
     * last instructions (design record 0060, section 18.2): joined before
     * anything of the extension goes. */
    HcdPowerShutJoin(hc);
    /* All power IRPs have passed their last driver access. */
    HcdWorkFree(hc->PowerWorkD0);
    HcdWorkFree(hc->PowerWork);

    if (hc->ControllerStarted) {
        /* Task 49.24: a removal Windows reported, where mode 4's release
         * may take msi4nt's absence proof (record 15 section 4.5.4). */
        hc->Msg4Removal = 1;
        HcdStopController(hc);
        hc->Msg4Removal = 0;
    }
    /* The isolation interface that the connection manager's filter
     * (rdcucm.sys), below this FDO, answers: released whatever the start
     * reached (idempotent), before the removal reaches that filter. */
    HcdCtlIsoRelease(hc);
    /* Before the IRP goes down: the interface belongs to the PCI PDO. */
    HcdDoorControllerRemove(hc);
    /* After the stop's release disconnected any message: the x86 helper's
     * reference held for this FDO dropped, once. Not at the stop: a
     * rebalance stops the FDO and then sends it a new requirements filter
     * and a new start, and the binding kept across the stop keeps those two
     * in agreement. */
    HcdMsiRemove(hc);

    irp->IoStatus.Status = STATUS_SUCCESS;
    status = HcdPassDown(hc, irp);

    /* Off the serial ids' list before any of its PDOs can go
     * (rdcu_hcd_pdo.c). */
    HcdSerialControllerRemove(hc);
    /* Design record 0058, section 4: uncounted, the thread's finding of
     * routines through it waited out, a new thread or the shutdown device
     * deleted. */
    HcdUstorControllerRemove(hc);
    HcdRootHubDeletePdo(hc);
    IoDetachDevice(hc->LowerDevice);
    if (hc->MapQuarantined) {
        /* The HAL still holds a channel request on this object's wait
         * block, and its late call reads this extension (rdcu_hcd_dma.c,
         * HcdDmaMapDrain): kept for the life of the system, detached, as
         * the pinned common buffer and adapter are. */
        return status;
    }
    /* The core's state goes with the extension, after its last reader: the
     * contract's destroy (design record 0060, section 4). */
    RdcuCtlDestroy(hc->Ctl);
    hc->Ctl = NULL;
    hc->Core = NULL;
    IoDeleteDevice(hc->Common.Self);
    return status;
}

/* IRQL: PASSIVE_LEVEL (PnP IRPs are sent there). No spin lock is held on entry
 * and none is taken here: the leave flag's publication, under the
 * controller lock, is HcdRetryLeave's own, and the other callees take their
 * locks inside their paths. */
NTSTATUS HcdControllerPnp(PHCD_CONTROLLER hc, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    NTSTATUS status;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG bracketed;
#endif

    stack = IoGetCurrentIrpStackLocation(irp);
    XHCI_DBG_VALUE("hcd: controller PnP minor", stack->MinorFunction);
    /* The controller's stop, query-remove, remove, cancel and surprise
     * removal are noted in the log ring every flavour carries, so a stored
     * log shows them, the minor as the value, before the IRP is handled. */
    if ((stack->MinorFunction != IRP_MN_START_DEVICE &&
         stack->MinorFunction <= IRP_MN_CANCEL_STOP_DEVICE) ||
        stack->MinorFunction == IRP_MN_SURPRISE_REMOVAL) {
        XhciLogNote(&hc->Core->Hc, "pnp.hc", stack->MinorFunction);
    }

    if (stack->MinorFunction == IRP_MN_REMOVE_DEVICE) {
        /* Every path that ends or may end the lifetime publishes the leave
         * flag first, under the controller lock, before its own work and its
         * PnP state, so the retry of a failed controller, whose commit reads
         * it under that lock, either precedes it or refuses; 98 SE and ME's
         * removal with no surprise removal before it included. */
        HcdRetryLeave(&hc->Core->Hc, XHCI_RETRY_PNP_REMOVE, XHCI_RETRY_PHASE_ENTRY,
                      XHCI_RETRY_OUT_OK);
        return hcdRemove(hc, irp);
    }

    if (!HcdIoEnter(hc)) {
        return HcdCompleteIrp(irp, STATUS_DELETE_PENDING, 0);
    }

#if defined(XHCI_FLAVOUR_QEMU)
    /* Every minor that could overlap a driver call of the test build's
     * query-stop exercise (injected fault 2D) or end what it uses meets an
     * exercise left consistent - a stop, a surprise removal and a START of
     * a started controller (which stops it) terminal - and leaves the
     * bracket where its handling ends, below. */
    bracketed = 0;
    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
    case IRP_MN_STOP_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
        bracketed = 1;
        HcdInjRealEnter(
            hc, stack->MinorFunction,
            (stack->MinorFunction == IRP_MN_STOP_DEVICE ||
             stack->MinorFunction == IRP_MN_SURPRISE_REMOVAL ||
             (stack->MinorFunction == IRP_MN_START_DEVICE &&
              hc->ControllerStarted))
                ? 1UL
                : 0UL);
        break;
    default:
        break;
    }
#endif

    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
        status = hcdStart(hc, irp);
        break;

    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
        /* Under interrupt mode 4 on NT 5 the message is released at the
         * query-stop, which a release that cannot prove it off refuses; a
         * released query is sent down and waited for, so a lower driver's
         * refusal reconnects at once. The leave flag before
         * HcdMsg4QueryStop, which waits for the power gate; cleared where
         * the query is refused, locally after the connection is restored or
         * latched, or below. */
        HcdRetryLeave(&hc->Core->Hc,
                      (stack->MinorFunction == IRP_MN_QUERY_STOP_DEVICE)
                          ? XHCI_RETRY_PNP_QUERY_STOP
                          : XHCI_RETRY_PNP_QUERY_REMOVE,
                      XHCI_RETRY_PHASE_ENTRY, XHCI_RETRY_OUT_OK);
        if (stack->MinorFunction == IRP_MN_QUERY_STOP_DEVICE) {
            status = HcdMsg4QueryStop(hc);
            if (!NT_SUCCESS(status)) {
                HcdRetryLeave(&hc->Core->Hc, XHCI_RETRY_PNP_QUERY_STOP,
                              XHCI_RETRY_PHASE_OUTCOME,
                              XHCI_RETRY_OUT_REFUSED_LOCAL);
                status = HcdCompleteIrp(irp, status, 0);
                break;
            }
            if (hc->Msg4QueryReleased) {
                hc->Common.PnpStateBeforeQuery = hc->Common.PnpState;
                hc->Common.PnpState = HCD_PNP_STOP_PENDING;
                irp->IoStatus.Status = STATUS_SUCCESS;
                status = HcdForwardAndWait(hc, irp);
                if (!NT_SUCCESS(status)) {
                    HcdMsg4CancelStop(hc);
                    hc->Common.PnpState = hc->Common.PnpStateBeforeQuery;
                    HcdRetryLeave(&hc->Core->Hc, XHCI_RETRY_PNP_QUERY_STOP,
                                  XHCI_RETRY_PHASE_OUTCOME,
                                  XHCI_RETRY_OUT_REFUSED_BELOW);
                }
                status = HcdCompleteIrp(irp, status, irp->IoStatus.Information);
                break;
            }
        }
        hc->Common.PnpStateBeforeQuery = hc->Common.PnpState;
        hc->Common.PnpState = (stack->MinorFunction == IRP_MN_QUERY_STOP_DEVICE)
                                  ? HCD_PNP_STOP_PENDING
                                  : HCD_PNP_REMOVE_PENDING;
        irp->IoStatus.Status = STATUS_SUCCESS;
        status = HcdPassDown(hc, irp);
        break;

    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
        if (stack->MinorFunction == IRP_MN_CANCEL_STOP_DEVICE) {
            HcdMsg4CancelStop(hc);
        }
        if (hc->Common.PnpState == HCD_PNP_STOP_PENDING ||
            hc->Common.PnpState == HCD_PNP_REMOVE_PENDING) {
            hc->Common.PnpState = hc->Common.PnpStateBeforeQuery;
        }
        HcdRetryLeave(&hc->Core->Hc,
                      (stack->MinorFunction == IRP_MN_CANCEL_STOP_DEVICE)
                          ? XHCI_RETRY_PNP_CANCEL_STOP
                          : XHCI_RETRY_PNP_CANCEL_REMOVE,
                      XHCI_RETRY_PHASE_OUTCOME, XHCI_RETRY_OUT_OK);
        irp->IoStatus.Status = STATUS_SUCCESS;
        status = HcdPassDown(hc, irp);
        break;

    case IRP_MN_STOP_DEVICE:
        HcdRetryLeave(&hc->Core->Hc, XHCI_RETRY_PNP_STOP, XHCI_RETRY_PHASE_ENTRY,
                      XHCI_RETRY_OUT_OK);
        HcdDoorControllerStop(hc);
        /* An orderly stop keeps the children PnP stopped first (the
         * contract's RdcuSvcDevDormantAll, rdcu_hcd_pdo.c's
         * HcdPdoDormantAll); a removal, a surprise
         * removal, a reset's invalidation or a failed start drops them as
         * departed. */
        hc->Core->StopPreserve = 1;
        HcdStopController(hc);
        hc->Core->StopPreserve = 0;
        hc->Common.PnpState = HCD_PNP_STOPPED;
        irp->IoStatus.Status = STATUS_SUCCESS;
        status = HcdPassDown(hc, irp);
        break;

    case IRP_MN_SURPRISE_REMOVAL:
        HcdRetryLeave(&hc->Core->Hc, XHCI_RETRY_PNP_SURPRISE, XHCI_RETRY_PHASE_ENTRY,
                      XHCI_RETRY_OUT_OK);
        HcdDoorControllerStop(hc);
        /* Task 49.24 (record 15 section 4.5.4, "Surprise removal"): mode
         * 4's readiness flag cleared first, under the interrupt object's
         * lock and with no register touched, since another member of a
         * shared claim still enters the routine; the barrier keeps a D0
         * worker from opening it again. */
        HcdMsg4Gone(hc, 1);
        hc->Msg4Removal = 1;
        /* The contract's cancel word (design record 0060, section 4): the
         * controller is gone, so every wait ends at once, the stop's own
         * among them, and its stop is told so (question 1527). */
        RdcuSvcWaitCancel((RDCU_HOST *)hc, RDCU_CANCEL_GONE);
        HcdStopController(hc);
        hc->Msg4Removal = 0;
        hc->Common.PnpState = HCD_PNP_SURPRISE_REMOVED;
        irp->IoStatus.Status = STATUS_SUCCESS;
        status = HcdPassDown(hc, irp);
        break;

    case IRP_MN_QUERY_CAPABILITIES:
        /* The controller is not surprise-removable; the bus's answer is
         * otherwise kept. */
        status = HcdForwardAndWait(hc, irp);
        if (NT_SUCCESS(status)) {
            stack->Parameters.DeviceCapabilities.Capabilities
                ->SurpriseRemovalOK = FALSE;
        }
        status = HcdCompleteIrp(irp, status, irp->IoStatus.Information);
        break;

    case IRP_MN_FILTER_RESOURCE_REQUIREMENTS:
        /* On Vista and 7 the message choices are kept from a start that
         * could not connect them, or that RdcUsbInterruptMode 1 forces onto
         * the line; on every other system the IRP passes down unchanged. */
        status = HcdMsiFilter(hc, irp);
        break;

    case IRP_MN_QUERY_PNP_DEVICE_STATE:
        /* Task 49.24 (record 15 section 4.5.4, step 5): a controller that
         * lost mode 4's message on 2000, XP and XP x64 answers failed, and
         * the removal Windows then sends releases it. */
        if (HcdMsg4Failed(hc)) {
            status = HcdForwardAndWait(hc, irp);
            if (status == STATUS_NOT_SUPPORTED) {
                irp->IoStatus.Information = 0;
            }
            irp->IoStatus.Information |= PNP_DEVICE_FAILED;
            XhciLogNote(&hc->Core->Hc, "msg4.pnpstate",
                        (ULONG)irp->IoStatus.Information);
            status = HcdCompleteIrp(irp, STATUS_SUCCESS,
                                    irp->IoStatus.Information);
        } else {
            status = HcdPassDown(hc, irp);
        }
        break;

    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (stack->Parameters.QueryDeviceRelations.Type == BusRelations) {
            status = HcdControllerBusRelations(hc, irp);
        } else {
            status = HcdPassDown(hc, irp);
        }
        break;

    default:
        status = HcdPassDown(hc, irp);
        break;
    }

#if defined(XHCI_FLAVOUR_QEMU)
    if (bracketed) {
        HcdInjRealLeave(hc);
    }
#endif
    HcdIoLeave(hc);
    return status;
}
