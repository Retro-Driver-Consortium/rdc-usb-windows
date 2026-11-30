/*
 * rdcu_hcd_hubfdo.c - an external hub's FDO: rdcuxhci.sys's third PnP role.
 *
 * The bus serves every hub itself (xhci_hubctl.c, xhci_sshubctl.c); this
 * file is only the presentation. A hub's PDO (rdcu_hcd_pdo.c, an
 * HCD_DEVICE_PDO with Hub set, under the project-owned ids USB\RDCUXHCI_HUB
 * or USB\RDCUXHCI_HUB30) is bound by this driver's own INF, and AddDevice -
 * decided as for the root hub by the PDO's driver object - attaches this FDO
 * over it. Its BusRelations are the PDOs presented under that hub
 * (ParentSerial), its door the hub IOCTLs of the Power tab for the hub's own
 * ports (rdcu_hcd_door.c). Its remove tears down only itself: the bus, the
 * hub and the devices behind it keep running, and the PDOs stay listed (the
 * WDM rule) - but those PnP had and removed are let go of, PnP having
 * forgotten them with this devnode, and when PnP adds and starts an FDO
 * again their ports are cycled so the devices come back as new PDOs under
 * the same instance ids, inside the first answer's settle
 * (HcdDevicePdoLetGo, HcdDevicePdoRepresent).
 *
 * The controller is reached only through the hub PDO's Controller, inside
 * that PDO's Busy count - the guard a device PDO's own dispatch takes, and
 * which the parent's release (HcdDevicePdoReleaseAll) waits out before it
 * orphans the PDO. Busy is never held across a call down the stack: the
 * PDO's own STOP and REMOVE wait for it (rdcu_hcd_pdo.c, hcdPdoQuiesce).
 *
 * A composite device's FDO, the fourth role, is this code too, told apart
 * by its kind (HCD_KIND_COMPOSITE_FDO): attached over a composite-parent PDO
 * (USB\RDCUXHCI_COMPOSITE), its BusRelations are the device's function PDOs,
 * and it has no door - no name, no interface, no IOCTL (rdcu_hcd_entry.c
 * refuses them). Its remove lets go of the functions as a hub FDO's lets go
 * of its children, but its start re-presents them in place
 * (HcdDevicePdoRepresentAsk) rather than cycling the port, which would take
 * the parent itself away.
 *
 * IRQL: PASSIVE_LEVEL throughout (PnP, power on DO_POWER_PAGABLE objects,
 * and IRP_MJ_DEVICE_CONTROL from user mode), except where a function says
 * otherwise.
 */

#include "rdcu_hcd.h"
#include "xhci_dbg.h"

/* The hub PDO under this FDO. */
#define hcdHubPdoOf(fdo) ((PHCD_DEVICE_PDO)(fdo)->Pdo->DeviceExtension)

/* IRQL: <= DISPATCH_LEVEL (an interlocked count and a KeSetEvent that does
 * not wait), no lock; its callers, the hub FDO's IRP handlers, run at
 * PASSIVE_LEVEL. */
static ULONG hcdHubIoEnter(PHCD_HUB_FDO fdo)
{
    (VOID)InterlockedIncrement(&fdo->OutstandingIo);
    if (fdo->Common.PnpState == HCD_PNP_REMOVED) {
        if (InterlockedDecrement(&fdo->OutstandingIo) == 0) {
            (VOID)KeSetEvent(&fdo->RemoveEvent, IO_NO_INCREMENT, FALSE);
        }
        return 0;
    }
    return 1;
}

/* IRQL: <= DISPATCH_LEVEL (the D0 and system power completion routines call
 * it). No spin lock held by its callers; takes none. */
static VOID hcdHubIoLeave(PHCD_HUB_FDO fdo)
{
    if (InterlockedDecrement(&fdo->OutstandingIo) == 0) {
        (VOID)KeSetEvent(&fdo->RemoveEvent, IO_NO_INCREMENT, FALSE);
    }
}

/* The controller, through the hub PDO, with that PDO's Busy raised before
 * Controller is read, as rdcu_hcd_urb.c's dispatch does; NULL (and nothing
 * raised) once the parent's release has orphaned the PDO. IRQL: <=
 * DISPATCH_LEVEL. No spin lock held by its callers; takes none. */
static PHCD_CONTROLLER hcdHubControllerEnter(PHCD_HUB_FDO fdo)
{
    PHCD_DEVICE_PDO pdo;
    PHCD_CONTROLLER hc;

    pdo = hcdHubPdoOf(fdo);
    (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
    hc = pdo->Controller;
    if (hc == NULL) {
        (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
    }
    return hc;
}

/* IRQL: <= DISPATCH_LEVEL. No spin lock held by its callers; takes none. */
static VOID hcdHubControllerLeave(PHCD_HUB_FDO fdo, PHCD_CONTROLLER hc)
{
    if (hc != NULL) {
        (VOID)InterlockedDecrement((PLONG)&hcdHubPdoOf(fdo)->Busy);
    }
}

/* IRQL: <= DISPATCH_LEVEL (IoCallDriver), no lock; its callers, the hub
 * FDO's IRP handlers, run at PASSIVE_LEVEL. */
static NTSTATUS hcdHubPassDown(PHCD_HUB_FDO fdo, PIRP irp)
{
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(fdo->LowerDevice, irp);
}

/* IRQL: <= DISPATCH_LEVEL, as any completion routine; sets an event, takes
 * no lock. */
static NTSTATUS NTAPI hcdHubSignal(PDEVICE_OBJECT DeviceObject, PIRP Irp,
                                   PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Irp);

    (VOID)KeSetEvent((PKEVENT)Context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* Whether this FDO is a composite device's. */
#define hcdIsComposite(fdo) ((fdo)->Common.Kind == HCD_KIND_COMPOSITE_FDO)

/* AddDevice for a hub's PDO, or a composite device's. Anything else of this
 * driver's own that is not the root hub's is refused.
 * IRQL: PASSIVE_LEVEL, no lock (AddDevice, from the driver's AddDevice
 * routine in rdcu_hcd_entry.c). */
NTSTATUS HcdHubAddDevice(PDRIVER_OBJECT driver, PDEVICE_OBJECT pdo)
{
    PHCD_DEVICE_PDO pdoExt;
    PDEVICE_OBJECT fdo;
    PHCD_HUB_FDO ext;
    NTSTATUS status;

    pdoExt = (PHCD_DEVICE_PDO)pdo->DeviceExtension;
    if (pdoExt->Common.Kind != HCD_KIND_DEVICE_PDO ||
        !HcdPdoIsParent(pdoExt)) {
        return STATUS_NOT_SUPPORTED;
    }
    status = IoCreateDevice(driver, sizeof(HCD_HUB_FDO), NULL,
                            FILE_DEVICE_BUS_EXTENDER, 0, FALSE, &fdo);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    ext = (PHCD_HUB_FDO)fdo->DeviceExtension;
    ext->Common.Kind =
        pdoExt->Composite ? HCD_KIND_COMPOSITE_FDO : HCD_KIND_HUB_FDO;
    ext->Common.Self = fdo;
    ext->Common.PnpState = HCD_PNP_ADDED;
    ext->Common.DevicePower = PowerDeviceD0;
    ext->Common.SystemPower = PowerSystemWorking;
    ext->Pdo = pdo;
    ext->OutstandingIo = 1;
    KeInitializeEvent(&ext->RemoveEvent, NotificationEvent, FALSE);

    if (!HcdWorkAllocate(ext->PowerWork, fdo)) {
        IoDeleteDevice(fdo);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    ext->LowerDevice = IoAttachDeviceToDeviceStack(fdo, pdo);
    if (ext->LowerDevice == NULL) {
        HcdWorkFree(ext->PowerWork);
        IoDeleteDevice(fdo);
        return STATUS_NO_SUCH_DEVICE;
    }
    fdo->Flags |= DO_POWER_PAGABLE;
    fdo->Flags &= ~DO_DEVICE_INITIALIZING;
    XHCI_DBG_VALUE(pdoExt->Composite
                       ? "hcd: composite FDO attached, parent PDO serial"
                       : "hcd: hub FDO attached, hub PDO serial",
                   pdoExt->Serial);
    return STATUS_SUCCESS;
}

/* The door's names, at a start that succeeded below, and the settle the
 * first answer after it waits for (hcdHubSettle). A composite FDO has no
 * door, and re-presents its let-go functions in place.
 * IRQL: PASSIVE_LEVEL, no spin lock held; the hub PDO's Busy count is
 * raised and dropped inside (hcdHubControllerEnter and Leave). Its one
 * caller is the START handler of HcdHubFdoPnp. */
static VOID hcdHubStarted(PHCD_HUB_FDO fdo)
{
    PHCD_CONTROLLER hc;

    hc = hcdHubControllerEnter(fdo);
    if (!hcdIsComposite(fdo)) {
        HcdDoorHubStart(fdo, hc);
    }
    if (hc != NULL) {
        /* Before the settle is asked, so the pass that settles it has
         * re-enumerated what an earlier FDO's removal let go of. */
        if (hcdIsComposite(fdo)) {
            (VOID)HcdDevicePdoRepresentAsk(hc, hcdHubPdoOf(fdo)->Serial);
        } else {
            (VOID)HcdDevicePdoRepresent(hc, hcdHubPdoOf(fdo)->Serial);
        }
    }
    fdo->SettleTarget = (hc != NULL) ? HcdEnumSettleAsk(hc->Core) : 0;
    fdo->SettlePending = fdo->SettleTarget != 0;
    hcdHubControllerLeave(fdo, hc);
}

/*
 * The first BusRelations answer since a start waits for the devices behind
 * this hub that were connected when its ports were first looked at, since
 * Windows 2000's text-mode Setup starts only what a hub's first answer
 * carries - in practice already enumerated, the hub's bring-up having looked
 * at its ports before its PDO was made, so the wait is one look unless the
 * bus is busy elsewhere. Each look raises the PDO's Busy and drops it before
 * the sleep, so the parent's release, which waits Busy out, never waits on a
 * sleep; no lock is held. Bounded by the controller's deadline.
 * IRQL: PASSIVE_LEVEL.
 */
static VOID hcdHubSettle(PHCD_HUB_FDO fdo, ULONG target)
{
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    XHCI_DEADLINE deadline;
    ULONG armed;
    ULONG start;
    ULONG next;
    ULONG why;

    start = HcdEnumSettleClock();
    armed = 0;
    for (;;) {
        hc = hcdHubControllerEnter(fdo);
        why = HCD_SETTLE_TORNDOWN;
        next = 0;
        if (hc != NULL) {
            if (!armed) {
                /* No deadline is no wait. */
                armed = HcdEnumSettleArm(hc->Core, &deadline) ? 1UL : 2UL;
            }
            if (armed == 1) {
                next = HcdEnumSettleStep(hc->Core, target, &deadline, &why);
            } else {
                why = HCD_SETTLE_DEADLINE;
            }
        }
        if (next == 0) {
            if (hc != NULL) {
                HcdEnumSettleEnd(hc->Core, target, start, why);
            }
            hcdHubControllerLeave(fdo, hc);
            break;
        }
        hcdHubControllerLeave(fdo, hc);
        HcdRelativeMs(&due, next);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    if (armed == 1) {
        XhciDeadlineStop(&deadline);
    }
}

/* IRQL: PASSIVE_LEVEL (a PnP IRP, from hcdDispatchPnp; it waits), no spin
 * lock held on entry or across a wait; the hub PDO's Busy count is raised
 * only inside a call and never across a call down the stack. */
NTSTATUS HcdHubFdoPnp(PHCD_HUB_FDO fdo, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    PHCD_CONTROLLER hc;
    PDEVICE_RELATIONS old;
    PDEVICE_RELATIONS rel;
    POWER_STATE d0;
    KEVENT done;
    NTSTATUS status;

    stack = IoGetCurrentIrpStackLocation(irp);
    XHCI_DBG_VALUE("hcd: hub FDO PnP minor", stack->MinorFunction);

    if (stack->MinorFunction == IRP_MN_REMOVE_DEVICE) {
        if (hcdIsComposite(fdo)) {
            /* The unconfigure down its own stack before the REMOVE, as
             * ReactOS's usbccgp sends it, so a lower filter sees that
             * sequence, while the stack is started (a stopped or
             * surprise-removed parent PDO answers nothing); the record
             * forgotten either way, whatever a filter does with it. The
             * device stays configured: the bus owns its configuration. */
            if (fdo->Common.PnpState == HCD_PNP_STARTED) {
                HcdCompositeSelectDown(fdo->LowerDevice, hcdHubPdoOf(fdo), 1);
            } else {
                HcdCompositeForget(hcdHubPdoOf(fdo));
            }
        }
        (VOID)InterlockedExchange((PLONG)&fdo->DoorOpen, 0);
        fdo->Common.PnpState = HCD_PNP_REMOVED;
        hcdHubIoLeave(fdo);
        (VOID)HcdWaitEvent(&fdo->RemoveEvent, 0);
        HcdWorkFree(fdo->PowerWork);
        /* Only the door goes; the bus keeps the hub and the devices behind
         * it, whose PDOs PnP has removed already and which stay listed -
         * let go of, since PnP forgets them with this devnode: the next
         * FDO's start presents those devices again as new PDOs. */
        hc = hcdHubControllerEnter(fdo);
        if (hc != NULL) {
            (VOID)HcdDevicePdoLetGo(hc, hcdHubPdoOf(fdo)->Serial);
        }
        if (!hcdIsComposite(fdo)) {
            HcdDoorHubRemove(fdo, hc);
        }
        hcdHubControllerLeave(fdo, hc);
        irp->IoStatus.Status = STATUS_SUCCESS;
        status = hcdHubPassDown(fdo, irp);
        IoDetachDevice(fdo->LowerDevice);
        IoDeleteDevice(fdo->Common.Self);
        return status;
    }

    if (!hcdHubIoEnter(fdo)) {
        return HcdCompleteIrp(irp, STATUS_DELETE_PENDING, 0);
    }

    if (stack->MinorFunction == IRP_MN_START_DEVICE) {
        KeInitializeEvent(&done, NotificationEvent, FALSE);
        IoCopyCurrentIrpStackLocationToNext(irp);
        HCD_SET_COMPLETION_ALWAYS(irp, hcdHubSignal, &done);
        status = IoCallDriver(fdo->LowerDevice, irp);
        if (status == STATUS_PENDING) {
            (VOID)HcdWaitEvent(&done, 0);
        }
        status = irp->IoStatus.Status;
        if (NT_SUCCESS(status)) {
            fdo->Common.PnpState = HCD_PNP_STARTED;
            /* A started device is in D0, and says so (the PoSetPowerState
             * contract). */
            fdo->Common.DevicePower = PowerDeviceD0;
            d0.DeviceState = PowerDeviceD0;
            (VOID)PoSetPowerState(fdo->Common.Self, DevicePowerState, d0);
            if (hcdIsComposite(fdo)) {
                /* The composite select down its own stack, as Microsoft's
                 * composite parent sends one SELECT_CONFIGURATION for the
                 * whole device, so a lower filter on the composite devnode
                 * sees it and what it rewrites reaches every function;
                 * before the re-presentation is asked, so every function
                 * this start presents selects after it. Never fails the
                 * START. */
                HcdCompositeSelectDown(fdo->LowerDevice, hcdHubPdoOf(fdo),
                                       0);
            }
            hcdHubStarted(fdo);
            if (!hcdIsComposite(fdo)) {
                (VOID)InterlockedExchange((PLONG)&fdo->DoorOpen, 1);
            }
        }
        status = HcdCompleteIrp(irp, status, 0);
        hcdHubIoLeave(fdo);
        return status;
    }

    switch (stack->MinorFunction) {
    case IRP_MN_STOP_DEVICE:
        (VOID)InterlockedExchange((PLONG)&fdo->DoorOpen, 0);
        fdo->Common.PnpState = HCD_PNP_STOPPED;
        fdo->SettlePending = 0;
        if (!hcdIsComposite(fdo)) {
            HcdDoorHubStop(fdo);
        }
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    case IRP_MN_SURPRISE_REMOVAL:
        (VOID)InterlockedExchange((PLONG)&fdo->DoorOpen, 0);
        fdo->Common.PnpState = HCD_PNP_SURPRISE_REMOVED;
        fdo->SettlePending = 0;
        if (!hcdIsComposite(fdo)) {
            HcdDoorHubStop(fdo);
        }
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (stack->Parameters.QueryDeviceRelations.Type == BusRelations) {
            if (fdo->SettlePending) {
                fdo->SettlePending = 0;
                hcdHubSettle(fdo, fdo->SettleTarget);
            }
            old = (PDEVICE_RELATIONS)irp->IoStatus.Information;
            hc = hcdHubControllerEnter(fdo);
            rel = (hc != NULL)
                      ? HcdDevicePdoRelations(hc, old,
                                              hcdHubPdoOf(fdo)->Serial)
                      : NULL;
            hcdHubControllerLeave(fdo, hc);
            if (rel != NULL) {
                XHCI_DBG_VALUE(hcdIsComposite(fdo)
                                   ? "hcd: composite FDO relations, count"
                                   : "hcd: hub FDO relations, count",
                               rel->Count);
                if (old != NULL) {
                    HcdPoolFreeForeign(old);
                }
                irp->IoStatus.Information = (ULONG_PTR)rel;
                irp->IoStatus.Status = STATUS_SUCCESS;
            } else if (hc != NULL) {
                /* Passed down, the list from above would read every child
                 * of this hub as departed. */
                HcdRelationsGiveBack(old);
                status = HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES,
                                        0);
                hcdHubIoLeave(fdo);
                return status;
            }
        }
        break;
    default:
        break;
    }
    status = hcdHubPassDown(fdo, irp);
    hcdHubIoLeave(fdo);
    return status;
}

/*
 * Power. The FDO is its stack's power policy owner for system power only -
 * selective suspend asks nothing of it, and it never requests a state of its
 * own in S0:
 *
 *   - a system SET_POWER goes down first; on its way back up the FDO
 *     requests the device state its PDO's capabilities give for it - D3
 *     for every sleep state, D0 for S0 (XhciSuspParentWant) - and the
 *     system IRP completes only from that request's callback. The power
 *     manager sends a sleep's system IRPs to children before their parent
 *     and a wake's to the parent first, so the parent reaches D3 after its
 *     children's system IRPs and D0 before theirs;
 *   - a device SET_POWER is recorded and reported (PoSetPowerState): a
 *     lower state before it goes down, D0 once it has come back up;
 *   - the rest goes down untouched.
 *
 * The Windows 98 rules (Oney, Programming the Microsoft Windows Driver
 * Model, pp. 253-254): no request for the state the stack is already in on
 * 98 and ME, where PoRequestPowerIrp for it returns STATUS_PENDING and never
 * delivers the IRP (on NT that state is requested again, as WDM asks);
 * PoSetPowerState's return unused, since on 98 it returns the state it was
 * given; the system IRP completed at PASSIVE_LEVEL - through the work item
 * when the device IRP finished above it, which this driver's own PDO,
 * completing every power IRP of a hub or a composite inline, never does. The
 * system IRP and a D0 keep the FDO's I/O count until they complete, so a
 * remove waits for them.
 */

/* IRQL: PASSIVE_LEVEL. No spin lock held by its callers; takes none. */
static VOID hcdHubSystemComplete(PHCD_HUB_FDO fdo)
{
    PIRP irp;

    irp = fdo->PendingSystemIrp;
    fdo->PendingSystemIrp = NULL;
    PoStartNextPowerIrp(irp);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    hcdHubIoLeave(fdo);
}

/* IRQL: PASSIVE_LEVEL (a system worker thread). No spin lock held; takes
 * none. */
static HCD_WORK_ROUTINE(hcdHubPowerWork)
{
    HCD_WORK_UNUSED_DEVICE();
    hcdHubSystemComplete((PHCD_HUB_FDO)context);
}

/* The device IRP the system IRP asked for has finished: the system IRP may
 * now complete. IRQL: <= DISPATCH_LEVEL. No spin lock held by its callers;
 * takes none. */
static VOID NTAPI hcdHubSystemDeviceDone(PDEVICE_OBJECT DeviceObject,
                                         UCHAR MinorFunction,
                                         POWER_STATE PowerState,
                                         PVOID Context,
                                         PIO_STATUS_BLOCK IoStatus)
{
    PHCD_HUB_FDO fdo;

    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(MinorFunction);
    UNREFERENCED_PARAMETER(PowerState);
    UNREFERENCED_PARAMETER(IoStatus);

    fdo = (PHCD_HUB_FDO)Context;
    if (KeGetCurrentIrql() == PASSIVE_LEVEL) {
        hcdHubSystemComplete(fdo);
    } else {
        HcdWorkQueue(fdo->PowerWork, hcdHubPowerWork, fdo);
    }
}

/* IRQL: <= DISPATCH_LEVEL. No spin lock held by its callers; takes none. */
static NTSTATUS NTAPI hcdHubSystemDone(PDEVICE_OBJECT DeviceObject,
                                       PIRP Irp, PVOID Context)
{
    PHCD_HUB_FDO fdo;
    PIO_STACK_LOCATION stack;
    POWER_STATE state;
    ULONG want;
    ULONG ok;

    UNREFERENCED_PARAMETER(DeviceObject);

    fdo = (PHCD_HUB_FDO)Context;
    stack = IoGetCurrentIrpStackLocation(Irp);
    ok = NT_SUCCESS(Irp->IoStatus.Status) ? 1UL : 0UL;
    if (ok) {
        fdo->Common.SystemPower = stack->Parameters.Power.State.SystemState;
    }
    /* The kernel by the platform answer (rdcuplat.h), which is read at any
     * IRQL: this routine may run at DISPATCH_LEVEL, where the WDM version's
     * call, PASSIVE_LEVEL's, was asked before (design record 0025,
     * section 9.4). */
    want = XhciSuspParentWant(
        ok, fdo->Common.PnpState == HCD_PNP_STARTED ? 1UL : 0UL,
        fdo->Common.SystemPower == PowerSystemWorking ? 1UL : 0UL,
        (ULONG)fdo->Common.DevicePower,
        RdcuPlatIsNt() ? 1UL : 0UL);
    XHCI_DBG_VALUE("hcd: parent FDO system state, device state asked",
                   ((ULONG)fdo->Common.SystemPower << 8) | want);
    if (want != 0) {
        /* Set before the request: the callback may run inside it. */
        fdo->PendingSystemIrp = Irp;
        state.DeviceState = (DEVICE_POWER_STATE)want;
        if (NT_SUCCESS(PoRequestPowerIrp(fdo->Pdo, IRP_MN_SET_POWER, state,
                                         hcdHubSystemDeviceDone, fdo,
                                         NULL))) {
            return STATUS_MORE_PROCESSING_REQUIRED;
        }
        /* No device IRP and no callback follow: the system IRP completes
         * now, the stack's state unchanged - a logical one, no hardware
         * waits on it. */
        fdo->PendingSystemIrp = NULL;
    }
    PoStartNextPowerIrp(Irp);
    hcdHubIoLeave(fdo);
    return STATUS_SUCCESS;
}

/* IRQL: <= DISPATCH_LEVEL. No spin lock held by its callers; takes none. */
static NTSTATUS NTAPI hcdHubD0Done(PDEVICE_OBJECT DeviceObject, PIRP Irp,
                                   PVOID Context)
{
    PHCD_HUB_FDO fdo;
    POWER_STATE state;

    UNREFERENCED_PARAMETER(DeviceObject);

    fdo = (PHCD_HUB_FDO)Context;
    if (Irp->PendingReturned) {
        IoMarkIrpPending(Irp);
    }
    if (NT_SUCCESS(Irp->IoStatus.Status)) {
        fdo->Common.DevicePower = PowerDeviceD0;
        state.DeviceState = PowerDeviceD0;
        (VOID)PoSetPowerState(fdo->Common.Self, DevicePowerState, state);
    }
    PoStartNextPowerIrp(Irp);
    hcdHubIoLeave(fdo);
    return STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL (a power IRP to a DO_POWER_PAGABLE object, from
 * hcdDispatchPower), no lock held; its completion routines below run at <=
 * DISPATCH_LEVEL. */
NTSTATUS HcdHubFdoPower(PHCD_HUB_FDO fdo, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    NTSTATUS status;

    if (!hcdHubIoEnter(fdo)) {
        PoStartNextPowerIrp(irp);
        return HcdCompleteIrp(irp, STATUS_DELETE_PENDING, 0);
    }
    stack = IoGetCurrentIrpStackLocation(irp);
    if (stack->MinorFunction == IRP_MN_SET_POWER &&
        stack->Parameters.Power.Type == SystemPowerState) {
        /* The count is held until the system IRP completes. */
        IoMarkIrpPending(irp);
        IoCopyCurrentIrpStackLocationToNext(irp);
        HCD_SET_COMPLETION_ALWAYS(irp, hcdHubSystemDone, fdo);
        (VOID)PoCallDriver(fdo->LowerDevice, irp);
        return STATUS_PENDING;
    }
    if (stack->MinorFunction == IRP_MN_SET_POWER &&
        stack->Parameters.Power.State.DeviceState == PowerDeviceD0) {
        /* Reported once the stack below has it; the count is held until
         * then. */
        IoCopyCurrentIrpStackLocationToNext(irp);
        HCD_SET_COMPLETION_ALWAYS(irp, hcdHubD0Done, fdo);
        return PoCallDriver(fdo->LowerDevice, irp);
    }
    if (stack->MinorFunction == IRP_MN_SET_POWER) {
        fdo->Common.DevicePower = stack->Parameters.Power.State.DeviceState;
        (VOID)PoSetPowerState(fdo->Common.Self, DevicePowerState,
                              stack->Parameters.Power.State);
    }
    PoStartNextPowerIrp(irp);
    IoSkipCurrentIrpStackLocation(irp);
    status = PoCallDriver(fdo->LowerDevice, irp);
    hcdHubIoLeave(fdo);
    return status;
}

/* IRP_MJ_CLEANUP on a hub FDO: what the closing handle queued at the door
 * is cancelled, inside the FDO's I/O count and the PDO's Busy, as a request
 * is - whatever the door's state, since a closed door may still hold
 * requests it queued while open.
 * IRQL: PASSIVE_LEVEL (IRP_MJ_CLEANUP, from the dispatch in
 * rdcu_hcd_entry.c; HcdDoorCleanup is PASSIVE_LEVEL), no lock held. */
NTSTATUS HcdHubFdoCleanup(PHCD_HUB_FDO fdo, PIRP irp)
{
    PHCD_CONTROLLER hc;

    if (!hcdHubIoEnter(fdo)) {
        return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
    }
    hc = hcdHubControllerEnter(fdo);
    HcdDoorCleanup(hc, irp);
    hcdHubControllerLeave(fdo, hc);
    hcdHubIoLeave(fdo);
    return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
}

/* IRP_MJ_SYSTEM_CONTROL on a hub FDO: no WMI provider here either, so the
 * request goes down to the hub's device PDO, inside the FDO's I/O count, as
 * HcdRootHubFdoSystemControl does: completing it here is Driver Verifier's
 * stop C9 0x220.
 * IRQL: PASSIVE_LEVEL (a system-control IRP, from the dispatch in
 * rdcu_hcd_entry.c), no lock held. */
NTSTATUS HcdHubFdoSystemControl(PHCD_HUB_FDO fdo, PIRP irp)
{
    NTSTATUS status;

    if (!hcdHubIoEnter(fdo)) {
        return HcdCompleteIrp(irp, STATUS_DELETE_PENDING, 0);
    }
    status = hcdHubPassDown(fdo, irp);
    hcdHubIoLeave(fdo);
    return status;
}

/* IRP_MJ_DEVICE_CONTROL on a hub FDO: the hub IOCTLs of the Power tab for
 * this hub's own ports (rdcu_hcd_door.c), inside the FDO's I/O count and the
 * PDO's Busy.
 * IRQL: PASSIVE_LEVEL (HcdDoorHubIoctl is PASSIVE_LEVEL; from the dispatch
 * in rdcu_hcd_entry.c), no lock held. */
NTSTATUS HcdHubFdoDeviceControl(PHCD_HUB_FDO fdo, PIRP irp)
{
    PHCD_CONTROLLER hc;
    NTSTATUS status;

    if (!hcdHubIoEnter(fdo)) {
        return HcdCompleteIrp(irp, STATUS_DELETE_PENDING, 0);
    }
    /* Refused before the PDO's Busy is raised once a STOP or a removal has
     * begun: the PDO's quiesce waits for Busy, and handles already open
     * would otherwise hold it. A request admitted just before the close is
     * one bounded IOCTL. */
    if (fdo->DoorOpen == 0) {
        hcdHubIoLeave(fdo);
        return HcdCompleteIrp(irp, STATUS_DEVICE_NOT_CONNECTED, 0);
    }
    hc = hcdHubControllerEnter(fdo);
    status = HcdDoorHubIoctl(hc, hcdHubPdoOf(fdo), irp, &fdo->OutstandingIo,
                             &fdo->RemoveEvent);
    hcdHubControllerLeave(fdo, hc);
    hcdHubIoLeave(fdo);
    return status;
}
