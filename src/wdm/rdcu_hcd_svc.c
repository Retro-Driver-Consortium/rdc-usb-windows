/*
 * hcd_svc.c - the services the adapted controller files call (hcd_svc.h has
 * the contract of each, and what it replaces).
 *
 * IRQL: each function carries its own.
 *
 * Lock statements: a lock here is a spin lock or a lock of the contract. The
 * power gate (the controller thread's work pass) and the door gate (start and
 * stop) are events: a caller may hold one across a call that says no lock is
 * held, and a function says where it must run under one or outside it.
 */

#include "rdcu_hcd.h"
#include "hcd_svc.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"
#include "xhci_whyrec.h"
#include "rdcu_wsvc_pure.h"

/* --------------------------------------------------------------------- */
/* Waits                                                                  */
/* --------------------------------------------------------------------- */

/* A relative due time in 100 ns units, built without 64-bit arithmetic
 * (AGENTS.md): the magnitude fits 32 bits for any wait this driver makes.
 * IRQL: any.
 * Takes no lock of its own. */
VOID HcdRelativeMs(PLARGE_INTEGER due, ULONG milliseconds)
{
    ULONG ticks;

    if (milliseconds > 400000UL) {
        milliseconds = 400000UL;
    }
    ticks = milliseconds * 10000UL;
    due->LowPart = 0UL - ticks;
    due->HighPart = (ticks == 0) ? 0 : -1;
}

/* Wait once so the caller can recheck its clock, cancel or stop state.
 * NTKERN can return immediately with an unsatisfied event. IRQL:
 * PASSIVE_LEVEL, no spin lock held or taken. */
NTSTATUS HcdWaitYield(PKEVENT event, PLARGE_INTEGER due)
{
    LARGE_INTEGER retry;
    NTSTATUS status;

    status = KeWaitForSingleObject(event, Executive, KernelMode, FALSE, due);
    if (status != STATUS_SUCCESS && status != STATUS_TIMEOUT) {
        HcdRelativeMs(&retry, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &retry);
    }
    return status;
}

/*
 * A wait on a KEVENT that returns only once the event satisfied it.
 * Windows 98 can end KeWaitForSingleObject with an undocumented 0xFFFFFFFF
 * and the event unsignalled (win98-wdm.md, "Win98/98 SE status"); a caller
 * that went on from there would leave a stack event for a completion
 * routine to set in a dead frame, free an IRP still below it, tear down
 * with a dispatch still inside, or enter a gate another party holds. A
 * 1 ms delay follows each unsatisfied return, so a wait that keeps ending
 * at once yields the processor rather than spinning.
 *
 * `bound` 0 waits until the event is satisfied: for an event a completion
 * routine or a leaving dispatch is owed to set, any return before that is
 * worse than waiting on. A gate passes a bound, because win98-wdm.md knows
 * no remedy for the nested-block case and warns against an unbounded retry
 * there, which would wedge the gate's every later caller too; after `bound`
 * unsatisfied returns in a row the wait is abandoned and the caller goes on
 * unowned, as every gate did before its wait was checked, and records it.
 *
 * Returns the number of unsatisfied returns. IRQL: PASSIVE_LEVEL, no spin
 * lock held or taken.
 */
ULONG HcdWaitEvent(PKEVENT event, ULONG bound)
{
    LARGE_INTEGER due;
    ULONG missed;

    missed = 0;
    while (KeWaitForSingleObject(event, Executive, KernelMode, FALSE,
                                 NULL) != STATUS_SUCCESS) {
        missed++;
        if (bound != 0 && missed >= bound) {
            break;
        }
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    return missed;
}


/* IRQL: PASSIVE_LEVEL; no spin lock held or taken. Only a satisfied
 * wait consumes the signal. The nominal budget detects a stopped clock. */
ULONG HcdWaitEventBounded(PKEVENT event, ULONG ms, const char *trace)
{
    RDCU_WSVC_POLL poll;
    LARGE_INTEGER due;

    RdcuWsvcPollBegin(&poll, RdcuSvcClockMs(), ms, HCD_PNP_WAIT_SLICE_MS);
    HcdRelativeMs(&due, HCD_PNP_WAIT_SLICE_MS);
    for (;;) {
        if (HcdWaitYield(event, &due) == STATUS_SUCCESS) {
            return 1;
        }
        if (RdcuWsvcPollDue(&poll, RdcuSvcClockMs(), RdcuSvcStall)) {
            HcdRelativeMs(&due, 0);
            if (KeWaitForSingleObject(event, Executive, KernelMode, FALSE,
                                      &due) == STATUS_SUCCESS) {
                return 1;
            }
            (VOID)RdcuSvcLogLine(trace);
            return 0;
        }
    }
}


/* --------------------------------------------------------------------- */
/* PCI configuration space                                                */
/* --------------------------------------------------------------------- */

/* The configuration IRP's completion routine. IRQL: <= DISPATCH_LEVEL.
 * Takes no lock of its own. */
static NTSTATUS NTAPI hcdConfigDone(PDEVICE_OBJECT DeviceObject, PIRP Irp,
                                    PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Irp);

    (VOID)KeSetEvent((PKEVENT)Context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

#if defined(XHCI_FLAVOUR_QEMU)
/* The operation codes of a read and of a write for the trace below,
 * passed in the qemu flavour alone so that the release build's IRP is the
 * one it was. */
#define HCD_CFG_OP_PARAM    , ULONG readOp, ULONG writeOp
#define HCD_CFG_OP(r, w)    , (r), (w)

/*
 * The qemu flavour's trace of the routing registers in configuration space
 * (hcd_ctl.c HcdPswQemuAccess): one line for each of D0h, D4h, D8h and DCh
 * an access sent down covers, whatever its caller, so a route, a release
 * or a shutdown hand-back on a real controller, and every other reader of
 * those offsets, shows beside the model's lines. The value is the dword's
 * bytes as the buffer holds them once the IRP is done (a narrower access's
 * other bytes 0). An IRP whose status is a failure adds HCD_PSW_ACC_FAILED
 * to the operation, and a failed read prints 0, whatever the bus driver
 * left in the caller's buffer, which is not touched; a failed write prints
 * the value it tried to write. The trace only. IRQL: PASSIVE_LEVEL. Takes
 * no lock of its own.
 */
static VOID hcdConfigPswTrace(PHCD_CONTROLLER hc, BOOLEAN read, BOOLEAN ok,
                              const UCHAR *p, ULONG offset, ULONG length,
                              ULONG readOp, ULONG writeOp)
{
    ULONG reg;
    ULONG b;
    ULONG op;
    ULONG value;
    ULONG covered;

    if (offset >= XHCI_PSW_USB3PRM + 4UL ||
        offset + length <= XHCI_PSW_XUSB2PR) {
        return;
    }
    for (reg = XHCI_PSW_XUSB2PR; reg <= XHCI_PSW_USB3PRM; reg += 4UL) {
        value = 0;
        covered = 0;
        for (b = 0; b < 4UL; b++) {
            if (reg + b >= offset && reg + b < offset + length) {
                value |= (ULONG)p[reg + b - offset] << (b * 8UL);
                covered = 1;
            }
        }
        if (covered) {
            op = read ? readOp : writeOp;
            if (!ok) {
                op |= HCD_PSW_ACC_FAILED;
                if (read) {
                    value = 0;
                }
            }
            HcdPswQemuAccess(hc, op, reg, value);
        }
    }
}
#else
#define HCD_CFG_OP_PARAM
#define HCD_CFG_OP(r, w)
#endif

/*
 * IRP_MN_READ_CONFIG / IRP_MN_WRITE_CONFIG, built with IoAllocateIrp and
 * sent to the PCI PDO this FDO was added for - not to the object
 * IoAttachDeviceToDeviceStack returned.
 *
 * That is the route Windows 98 SE's own uhcd.sys 4.10.2222 and NUSB's
 * USBPORT.SYS 5.00.2195.5652 take (static inspection;
 * legal-provenance.md section 4): the config routine of each stores the
 * AddDevice PhysicalDeviceObject argument and sends minor 0x0F / 0x10 to it,
 * WhichSpace 0, IoStatus preset to STATUS_NOT_SUPPORTED, a completion routine
 * that signals an event and returns STATUS_MORE_PROCESSING_REQUIRED, and a
 * read zero-fills its buffer first. Neither queries GUID_BUS_INTERFACE_STANDARD
 * nor imports HalGetBusData. The status alone is judged, as usbport does; no
 * reading here says what Windows 98 leaves in IoStatus.Information.
 *
 * Measured (26-A.2, QEMU): the same IRP sent to the attached lower
 * object and judged on Information == length passed on Windows 2000 and was
 * refused on Windows 98 SE, whose bus-master gate then refused the start.
 *
 * IRQL: PASSIVE_LEVEL. Refused above it rather than blocking: the in-place
 * recovery runs at DISPATCH_LEVEL and keeps this service out of its sequence
 * (ext->InitBelowPassive).
 * Takes no lock of its own, and the caller holds no spin lock, since it waits for the IRP.
 */
static MPSTATUS hcdConfigIrp(PXHCI_EXTENSION ext, BOOLEAN read, PVOID buffer,
                             ULONG offset, ULONG length,
                             PULONG moved HCD_CFG_OP_PARAM)
{
    PHCD_CONTROLLER hc;
    PIO_STACK_LOCATION next;
    KEVENT done;
    PIRP irp;
    PUCHAR p;
    ULONG i;
    NTSTATUS status;

    if (ext == NULL || buffer == NULL || length == 0 ||
        KeGetCurrentIrql() != PASSIVE_LEVEL) {
        return MP_STATUS_FAILURE;
    }
    hc = HcdControllerFromExt(ext);

    if (read) {
        p = (PUCHAR)buffer;
        for (i = 0; i < length; i++) {
            p[i] = 0;
        }
    }

    irp = IoAllocateIrp(hc->Pdo->StackSize, FALSE);
    if (irp == NULL) {
        return MP_STATUS_NO_RESOURCES;
    }
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    irp->IoStatus.Information = 0;

    next = IoGetNextIrpStackLocation(irp);
    next->MajorFunction = IRP_MJ_PNP;
    next->MinorFunction = read ? IRP_MN_READ_CONFIG : IRP_MN_WRITE_CONFIG;
    next->Parameters.ReadWriteConfig.WhichSpace = PCI_WHICHSPACE_CONFIG;
    next->Parameters.ReadWriteConfig.Buffer = buffer;
    next->Parameters.ReadWriteConfig.Offset = offset;
    next->Parameters.ReadWriteConfig.Length = length;

    KeInitializeEvent(&done, NotificationEvent, FALSE);
    HCD_SET_COMPLETION_ALWAYS(irp, hcdConfigDone, &done);
    status = IoCallDriver(hc->Pdo, irp);
    if (status == STATUS_PENDING) {
        (VOID)HcdWaitEvent(&done, 0);
    }
    status = irp->IoStatus.Status;
    hc->ConfigLastInformation = (ULONG)irp->IoStatus.Information;
    *moved = NT_SUCCESS(status) ? (ULONG)irp->IoStatus.Information : 0UL;
    IoFreeIrp(irp);
#if defined(XHCI_FLAVOUR_QEMU)
    hcdConfigPswTrace(hc, read, (BOOLEAN)(NT_SUCCESS(status) ? TRUE : FALSE),
                      (const UCHAR *)buffer, offset, length, readOp,
                      writeOp);
#endif

    hc->ConfigLastStatus = (ULONG)status;
    return NT_SUCCESS(status) ? MP_STATUS_SUCCESS : MP_STATUS_FAILURE;
}

/* A read that failed leaves no byte the PCI driver may have written: the
 * contract's read is zeroed on a failure. IRQL: any.
 * Takes no lock of its own. */
static VOID hcdPciZero(void *buffer, RDCU_U32 length)
{
    PUCHAR p;
    ULONG i;

    p = (PUCHAR)buffer;
    for (i = 0; i < (ULONG)length; i++) {
        p[i] = 0;
    }
}

/* The count of a transfer the PCI driver completed: a count it reports
 * short of the length is a short transfer (RDCU_E_SHORT); a count of 0 is
 * the whole length, as the interim name took a success, since the PCI
 * driver of 98 SE, ME and NT 4.0 need not report one. IRQL: any.
 * Takes no lock of its own. */
static RDCU_STATUS hcdPciMoved(ULONG got, RDCU_U32 length, RDCU_U32 *moved)
{
    if (got != 0 && got < (ULONG)length) {
        *moved = (RDCU_U32)got;
        return RDCU_E_SHORT;
    }
    *moved = length;
    return RDCU_OK;
}

/* The contract's configuration space (rdcuhost.h, RdcuSvcPciRead and
 * RdcuSvcPciWrite; design record 0060, section 3): the controller's own,
 * by the configuration IRP the interim HcdSvcConfigSpace sent, which is the
 * adapter's now, over these; it takes a short count for a failure.
 * Context: work. IRQL: PASSIVE_LEVEL; takes no lock; waits for the IRP. */
RDCU_STATUS RdcuSvcPciRead(RDCU_HOST *host, RDCU_U32 offset, void *buffer,
                           RDCU_U32 length, RDCU_U32 *moved)
{
    ULONG got;

    got = 0;
    if (hcdConfigIrp(&((PHCD_CONTROLLER)host)->Core->Hc, TRUE, buffer,
                     (ULONG)offset, (ULONG)length,
                     &got HCD_CFG_OP(HCD_PSW_ACC_PCI_READ,
                                     HCD_PSW_ACC_PCI_WRITE)) !=
        MP_STATUS_SUCCESS) {
        hcdPciZero(buffer, length);
        *moved = 0;
        return RDCU_E_IO;
    }
    return hcdPciMoved(got, length, moved);
}

/*
 * The contract's configuration-space write (rdcuhost.h), the read's
 * counterpart; a failed write moves nothing. Context: work. IRQL:
 * PASSIVE_LEVEL. Takes no lock of its own; waits for the IRP.
 */
RDCU_STATUS RdcuSvcPciWrite(RDCU_HOST *host, RDCU_U32 offset,
                            const void *buffer, RDCU_U32 length,
                            RDCU_U32 *moved)
{
    ULONG got;

    got = 0;
    if (hcdConfigIrp(&((PHCD_CONTROLLER)host)->Core->Hc, FALSE,
                     (PVOID)buffer, (ULONG)offset, (ULONG)length,
                     &got HCD_CFG_OP(HCD_PSW_ACC_PCI_READ,
                                     HCD_PSW_ACC_PCI_WRITE)) !=
        MP_STATUS_SUCCESS) {
        *moved = 0;
        return RDCU_E_IO;
    }
    return hcdPciMoved(got, length, moved);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* IRQL: PASSIVE_LEVEL, as HcdSvcConfigSpace.
 * Takes no lock of its own; waits for the IRP. */
MPSTATUS HcdSvcConfigReadAs(PXHCI_EXTENSION ext, PVOID buffer, ULONG offset,
                            ULONG length, ULONG readOp)
{
    ULONG moved;

    return hcdConfigIrp(ext, TRUE, buffer, offset, length, &moved, readOp,
                        HCD_PSW_ACC_PCI_WRITE);
}
#endif

/* Mode 4's (hcd_msgnt.c, task 49.24): msi4nt takes a transfer as made only
 * when every byte was, so a short one is a failed one there, never a
 * success with a zero-filled tail. The Information count is read on NT
 * 5.x, where the PCI driver reports it. The IRP is always sent, also after
 * a surprise removal: an answer of all ones is the bus's, never this
 * driver's (msi4nt's absence proof rests on it). In the qemu flavour its
 * accesses of D0h to DCh print under the library's own operation codes,
 * since its capability walk and programming may reach a capability there
 * on a controller that has one. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; waits for the IRP. */
ULONG HcdSvcConfigBytes(PXHCI_EXTENSION ext, BOOLEAN read, PVOID buffer,
                        ULONG offset, ULONG length)
{
    ULONG moved;

    if (hcdConfigIrp(ext, read, buffer, offset, length,
                     &moved HCD_CFG_OP(HCD_PSW_ACC_MSG_READ,
                                       HCD_PSW_ACC_MSG_WRITE)) !=
        MP_STATUS_SUCCESS) {
        return 0;
    }
    return moved;
}

/* --------------------------------------------------------------------- */
/* The one-shot timer service                                             */
/* --------------------------------------------------------------------- */

/* The deferred routine of the core's timers (rdc-usb-core record 0034,
 * sections 4.1 and 4.4): the request consumed at the entry, the core's run
 * called with no spin lock held, and at the exit the timer armed again for a
 * request made meanwhile, or the delivery's count dropped and the drain's
 * event set, under TimerLock, its release the routine's last touch of the
 * controller. IRQL: DISPATCH_LEVEL. */
static VOID NTAPI hcdDeferDpc(PKDPC Dpc, PVOID Context, PVOID Arg1,
                              PVOID Arg2)
{
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG run;
    ULONG delay;
    ULONG idle;

    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(Arg1);
    UNREFERENCED_PARAMETER(Arg2);

    hc = (PHCD_CONTROLLER)Context;
    KeAcquireSpinLock(&hc->TimerLock, &oldIrql);
    run = XhciDeferEnter(&hc->Defer);
    KeReleaseSpinLock(&hc->TimerLock, oldIrql);
    if (run) {
        /* The contract's deferred entry, whose run ends with the logical
         * timers, through the deferred gate (design record 0060, step W3;
         * question 1408). */
        HcdCtlDeferredRun(hc, 0);
    }
    delay = 0;
    idle = 0;
    KeAcquireSpinLock(&hc->TimerLock, &oldIrql);
    if (XhciDeferLeave(&hc->Defer, RdcuSvcClockMs(), &delay, &idle) ==
        XHCI_DEFER_ARM) {
        HcdRelativeMs(&due, delay);
        (VOID)KeSetTimer(&hc->DeferTimer, due, &hc->DeferDpc);
    }
    if (idle) {
        (VOID)KeSetEvent(&hc->TimersIdle, IO_NO_INCREMENT, FALSE);
    }
    KeReleaseSpinLock(&hc->TimerLock, oldIrql);
}

/* Once, with the controller's other objects (AddDevice). The core's table
 * is opened and closed here, so that a first start that fails before its
 * own open (HcdTimersOpen) runs the stop's release on a table that knows
 * its host and arms nothing. IRQL: PASSIVE_LEVEL.
 * No spin lock held; the two spin locks are only initialised here, before
 * anything else uses the controller, and the core's table is opened and
 * closed with none taken by this function. */
VOID HcdTimersInit(PHCD_CONTROLLER hc)
{
    KeInitializeSpinLock(&hc->TimerLock);
    KeInitializeEvent(&hc->TimersIdle, NotificationEvent, TRUE);
    KeInitializeSpinLock(&hc->TimerTableLock);
    XhciDeferOpen(&hc->Defer);
    hc->TimersClosed = 0;
    KeInitializeTimer(&hc->DeferTimer);
    KeInitializeDpc(&hc->DeferDpc, hcdDeferDpc, hc);
    XhciTimersOpen(&hc->Core->Timers, hc, &hc->Core->Hc, 16);
    XhciTimersClose(&hc->Core->Timers);
}

/* The contract's deferred run at a stated time (rdcuhost.h; rdc-usb-core
 * record 0034, section 4.4): the earliest request kept, an earlier one
 * cancelling the timer and arming it again, or, when the cancel finds the
 * routine queued or running, left to that routine (it serves what is due,
 * and the core asks again at its run's end); never the core called here.
 * IRQL: <= DISPATCH_LEVEL; any lock of the contract held or none (TimerLock,
 * innermost, taken here). */
void RdcuSvcDeferAt(RDCU_HOST *host, RDCU_U32 ms)
{
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG action;
    ULONG delay;
    ULONG now;

    hc = (PHCD_CONTROLLER)host;
    delay = 0;
    KeAcquireSpinLock(&hc->TimerLock, &oldIrql);
    now = RdcuSvcClockMs();
    action = XhciDeferAsk(&hc->Defer, now, ms, &delay);
    if (action == XHCI_DEFER_EARLIER) {
        action = XhciDeferCancelled(&hc->Defer,
                                    KeCancelTimer(&hc->DeferTimer) ? 1UL : 0UL,
                                    now, &delay);
    } else if (action == XHCI_DEFER_ARM && hc->Defer.InFlight == 1) {
        KeClearEvent(&hc->TimersIdle);
    }
    if (action == XHCI_DEFER_ARM) {
        HcdRelativeMs(&due, delay);
        (VOID)KeSetTimer(&hc->DeferTimer, due, &hc->DeferDpc);
    }
    KeReleaseSpinLock(&hc->TimerLock, oldIrql);
}

/* The contract's millisecond clock (rdcuhost.h): the kernel's interrupt
 * time, monotonic, in 100 ns units, divided by 10,000 in 16-bit steps so no
 * 64-bit division is made; its low 32 bits, wrapping. IRQL: any.
 * Takes no lock of its own. */
RDCU_U32 RdcuSvcClockMs(void)
{
    ULARGE_INTEGER t;
    ULONG digit[4];
    ULONG rest;
    ULONG ms;
    ULONG cur;
    ULONG i;

    t.QuadPart = KeQueryInterruptTime();
    digit[0] = t.HighPart >> 16;
    digit[1] = t.HighPart & 0xFFFFUL;
    digit[2] = t.LowPart >> 16;
    digit[3] = t.LowPart & 0xFFFFUL;
    rest = 0;
    ms = 0;
    for (i = 0; i < 4; i++) {
        cur = (rest << 16) | digit[i];
        ms = (ms << 16) | (cur / 10000UL);
        rest = cur % 10000UL;
    }
    return ms;
}

/* The contract's timer lock (rdcuhost.h, RdcuSvcTimerLock and
 * RdcuSvcTimerUnlock, 0.13; design record 0060, section 3), which the
 * adapter's interim HcdTimerLock and HcdTimerUnlock now take for the core's
 * timer table: this host's spin lock, innermost, the IRQL found as the
 * token. Context: deferred or work, alone or inside the controller, poll
 * or staging lock. IRQL: <= DISPATCH_LEVEL on entry, DISPATCH_LEVEL while
 * held; no lock taken under it. */
RDCU_TOKEN RdcuSvcTimerLock(RDCU_HOST *host)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&((PHCD_CONTROLLER)host)->TimerTableLock, &oldIrql);
    return (RDCU_TOKEN)oldIrql;
}

/*
 * The contract's timer unlock (rdcuhost.h). IRQL: DISPATCH_LEVEL, the
 * table lock held by the caller; returns to the token's IRQL. Releases
 * the lock RdcuSvcTimerLock took, innermost, with that call's token.
 */
void RdcuSvcTimerUnlock(RDCU_HOST *host, RDCU_TOKEN token)
{
    KeReleaseSpinLock(&((PHCD_CONTROLLER)host)->TimerTableLock, (KIRQL)token);
}

/*
 * The stop's first step for the core's timers (rdc-usb-core record 0034,
 * step 3): the watchdog, the frame sampler and the tolerance clock shut,
 * the callback of any of them still running waited out, so that nothing of
 * theirs touches the controller after this returns; staging's two timers
 * and the delivery serve on until staging's drain has joined them
 * (HcdStageDrain), and HcdTimersEnd closes the rest. A wait on processor
 * work alone. IRQL: PASSIVE_LEVEL (stop, remove).
 * No spin lock held on entry; this function takes none.
 */
VOID HcdTimersDrain(PHCD_CONTROLLER hc)
{
    LARGE_INTEGER due;

    while (XhciTimersShut(&hc->Core->Timers, XHCI_TIMERS_CONTROLLER) != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}

/*
 * Close the service and wait out every armed callback: the core's table
 * closed, the delivery's timer cancelled when it has not fired, a routine
 * queued or running waited for. After this nothing the service armed can
 * run. After staging's drain. IRQL: PASSIVE_LEVEL (stop, remove).
 * No spin lock held on entry; TimerLock, a spin lock, is taken to close the
 * service and released before the waits, then taken and released once more,
 * empty, after the last callback.
 */
VOID HcdTimersEnd(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    ULONG idle;

    /* The core's table was closed first, by its close (rdc-usb-core
     * record 0039, section 3.3, XhciCtlClose): no arm is made and no run
     * serves anything from here (its record 0034, section 4.1). */
    KeAcquireSpinLock(&hc->TimerLock, &oldIrql);
    hc->TimersClosed = 1;
    if (XhciDeferClose(&hc->Defer, &idle) == XHCI_DEFER_CANCEL) {
        /* A failed cancel leaves the queued routine its count. */
        (VOID)XhciDeferCancelled(&hc->Defer,
                                 KeCancelTimer(&hc->DeferTimer) ? 1UL : 0UL,
                                 0, &idle);
        idle = (hc->Defer.InFlight == 0) ? 1UL : 0UL;
    }
    if (idle) {
        (VOID)KeSetEvent(&hc->TimersIdle, IO_NO_INCREMENT, FALSE);
    }
    KeReleaseSpinLock(&hc->TimerLock, oldIrql);

    /* Satisfied, not merely returned: the release that follows unmaps
     * what a callback still to run would touch (HcdWaitEvent). */
    (VOID)HcdWaitEvent(&hc->TimersIdle, 0);
    /* The last callback sets the event while it still holds TimerLock, which
     * lives in this object: taking the lock once more waits until it has let
     * go, so nothing of the controller's is touched after this returns (task
     * 26-A.2). */
    KeAcquireSpinLock(&hc->TimerLock, &oldIrql);
    KeReleaseSpinLock(&hc->TimerLock, oldIrql);
}

/* IRQL: PASSIVE_LEVEL (start, after a drain).
 * No spin lock held on entry; TimerLock, a spin lock, is taken for the reopening
 * and released before the core's table is opened. */
VOID HcdTimersOpen(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&hc->TimerLock, &oldIrql);
    hc->TimersClosed = 0;
    XhciDeferOpen(&hc->Defer);
    KeReleaseSpinLock(&hc->TimerLock, oldIrql);
    /* The core's table, opened before the start's first command, its
     * callbacks given the controller's extension; the host's tick, 16 ms,
     * for the lateness bins (rdc-usb-core record 0034, section 4.7). */
    XhciTimersOpen(&hc->Core->Timers, hc, &hc->Core->Hc, 16);
}

/* --------------------------------------------------------------------- */
/* Reset request and the fail-closed DMA verdict                          */
/* --------------------------------------------------------------------- */

/*
 * The place of a slot's device, hcdSvcWhyPlaceLocked, read from the slot's
 * device record, and its callers that record, stage or hand it
 * (HcdSvcRecordWhyLocked, HcdSvcWhyStageLocked, HcdSvcWhyPlaceLocked) are
 * rdc-usb-core's (xhci_reset.c, moved there by roadmap task 2.11, now that
 * the device record is the core's), as is the request's record,
 * hcdSvcRecordRecLocked, counted and kept in the ring when it begins a
 * recovery (xhci_whyrec.c).
 */

/*
 * The failure transition (the mask, the first failure latched, the reason
 * and place recorded) and the reset requests that make it,
 * HcdSvcRequestResetWhy and HcdSvcRequestResetPlaced, are rdc-usb-core's
 * (xhci_reset.c, moved there by roadmap task 2.11): the core makes the
 * transition and notifies the host, which only schedules the recovery
 * (record 0006, choice 7 as adopted for the work). Below, its notice to
 * this host (xhci_reset.h); the other call it makes here is the
 * enumeration layer's HcdDeviceVidPid.
 */

/*
 * report_failed: the core has made the failure transition; this host
 * schedules the recovery by waking the controller thread, whose pass runs
 * it (rdcu_hcd_ctl.c). The reason and place are in the core's record
 * already. The contract's RdcuSvcReportFailed (design record 0060, section
 * 3), which the adapter's interim HcdSvcReportFailed calls. Context: any.
 * IRQL: <= DISPATCH_LEVEL, controller lock released; never waits.
 */
void RdcuSvcReportFailed(RDCU_HOST *host, RDCU_U32 reason,
                         const RDCU_FAIL_PLACE *place)
{
    UNREFERENCED_PARAMETER(reason);
    UNREFERENCED_PARAMETER(place);
    HcdThreadWake((PHCD_CONTROLLER)host);
}

/*
 * The contract's events (rdcuhost.h; record 0006, the header's item 7) on
 * this host, kept in the RDCU_EVENT storage the core holds: the event's
 * state is Signalled, its kind the one RdcuSvcEventInit is given, both
 * changed and read under the controller's DeferLock (the innermost lock),
 * and the KEVENT, a notification event, only wakes a waiter, which then
 * reads the state (design record 0060, step W3). So a wait decides the
 * cancel word and takes the signal in one hold: cancelled over signalled,
 * and a wait that returns cancelled or timed out leaves the event as it
 * was (rdcuhost.h, RdcuSvcEventWait). As rdcuehci.sys keeps its own
 * (src/wdm/ehci/rdcu_ehci_os.c). The cancel word's flags are set by
 * exchanges outside that lock (RdcuSvcWaitCancel), so the decision is made
 * at the hold's read of them: a word set after that read orders after the
 * wait, whose answer stands, and the next wait reads it at once. Lock
 * order: DeferLock innermost, taken under the controller lock (the core
 * resets an event in the hold that reads the engine idle, G2) or alone,
 * never the reverse. Set, reset and wait run at or below DISPATCH_LEVEL on
 * this host: the core sets its events from its deferred and work paths,
 * and the interrupt entry sets none (rdcuhost.h's "any context" for them
 * is met there).
 */
typedef struct _HCD_EVENT {
    KEVENT Wake;
    RDCU_WSVC_U32 Signalled;        /* under DeferLock                      */
    ULONG Kind;                     /* RDCU_EVENT_*                         */
} HCD_EVENT, *PHCD_EVENT;

XHCI_C_ASSERT(hcd_event_fits_rdcu_event, sizeof(HCD_EVENT) <= sizeof(RDCU_EVENT));
typedef struct _HCD_EVENT_ALIGN {
    UCHAR Byte;
    HCD_EVENT Event;
} HCD_EVENT_ALIGN;
XHCI_C_ASSERT(hcd_event_aligned_as_pointer,
              FIELD_OFFSET(HCD_EVENT_ALIGN, Event) <= sizeof(PVOID));

/* The contract's atomic operations (rdcuhost.h, G1): the kernel's
 * interlocked operations, each a full barrier, on a 32-bit word of the
 * core's state. The add takes a delta of +1 or -1 alone (record 0025,
 * section 6): Windows 98's kernel exports only the increment, the
 * decrement and the exchange (the import list). IRQL: any.
 * Takes no lock of its own. */
RDCU_U32 RdcuSvcAtomicAdd(volatile RDCU_U32 *p, RDCU_I32 delta)
{
#if DBG
    if (delta != 1 && delta != -1) {
        /* The caller's error; RtlAssert is not among Windows 98's exports. */
        DbgPrint("rdcuxhci: RdcuSvcAtomicAdd delta %d is not one step\n",
                 (int)delta);
    }
#endif
    if (delta < 0) {
        return (RDCU_U32)InterlockedDecrement((PLONG)p);
    }
    return (RDCU_U32)InterlockedIncrement((PLONG)p);
}

/*
 * The contract's atomic exchange (rdcuhost.h, G1): the kernel's
 * interlocked exchange on a 32-bit word of the core's state. IRQL: any.
 * Takes no lock of its own; a full barrier, as the add.
 */
RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *p, RDCU_U32 value)
{
    return (RDCU_U32)InterlockedExchange((PLONG)p, (LONG)value);
}

/* The contract's stall (rdcuhost.h; rdc-usb-core record 0030): the kit's
 * busy-wait, which never gives up the processor. IRQL: any. The caller may
 * hold any lock of the contract (the controller, poll or staging lock) or
 * none; it takes no lock itself. */
void RdcuSvcStall(RDCU_U32 us)
{
    KeStallExecutionProcessor(us);
}

/* The contract's 32-bit register read (rdcuhost.h; record 0030), a
 * function over the kit's READ_REGISTER_ULONG (RDCU_REG_INLINE is not
 * defined here), so the core's register reads keep the kit's ordering, its
 * barrier on amd64 included, and the driver's imports stay as they were.
 * IRQL: any. The caller may hold any lock of the contract or none; it
 * takes no lock itself and never waits. */
RDCU_U32 RdcuSvcRegRead32(volatile void *base, RDCU_U32 offset)
{
    return READ_REGISTER_ULONG((PULONG)((volatile UCHAR *)base + offset));
}

/* The contract's 32-bit register write (rdcuhost.h; record 0030), a
 * function over the kit's WRITE_REGISTER_ULONG, as the read. IRQL: any.
 * The caller may hold any lock of the contract or none; it takes no lock
 * itself and never waits. */
void RdcuSvcRegWrite32(volatile void *base, RDCU_U32 offset, RDCU_U32 value)
{
    WRITE_REGISTER_ULONG((PULONG)((volatile UCHAR *)base + offset), value);
}

/* Made not signalled, its kind kept; before any other use of the event, so
 * no lock. IRQL: <= DISPATCH_LEVEL; takes no lock; never waits. */
void RdcuSvcEventInit(RDCU_HOST *host, RDCU_EVENT *ev, RDCU_U32 kind)
{
    PHCD_EVENT e;

    UNREFERENCED_PARAMETER(host);
    e = (PHCD_EVENT)(PVOID)ev;
    KeInitializeEvent(&e->Wake, NotificationEvent, FALSE);
    e->Signalled = 0;
    e->Kind = (kind == RDCU_EVENT_NOTIFICATION) ? RDCU_EVENT_NOTIFICATION
                                                : RDCU_EVENT_SYNCHRONIZATION;
}

/* Signalled, and its waiters woken. IRQL: <= DISPATCH_LEVEL, the
 * controller lock held or not; takes DeferLock; never waits. */
void RdcuSvcEventSet(RDCU_HOST *host, RDCU_EVENT *ev)
{
    PHCD_CONTROLLER hc;
    PHCD_EVENT e;
    KIRQL oldIrql;

    hc = (PHCD_CONTROLLER)host;
    e = (PHCD_EVENT)(PVOID)ev;
    KeAcquireSpinLock(&hc->DeferLock, &oldIrql);
    e->Signalled = 1;
    (VOID)KeSetEvent(&e->Wake, IO_NO_INCREMENT, FALSE);
    KeReleaseSpinLock(&hc->DeferLock, oldIrql);
}

/* Not signalled. IRQL: <= DISPATCH_LEVEL, the controller lock held or not
 * (G2); takes DeferLock; never waits. */
void RdcuSvcEventReset(RDCU_HOST *host, RDCU_EVENT *ev)
{
    PHCD_CONTROLLER hc;
    PHCD_EVENT e;
    KIRQL oldIrql;

    hc = (PHCD_CONTROLLER)host;
    e = (PHCD_EVENT)(PVOID)ev;
    KeAcquireSpinLock(&hc->DeferLock, &oldIrql);
    e->Signalled = 0;
    KeClearEvent(&e->Wake);
    KeReleaseSpinLock(&hc->DeferLock, oldIrql);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* IRQL: PASSIVE_LEVEL, no spin lock held or taken. The reader's 100 ms
 * rendezvous turn continues even if a controller wait was cancelled. */
VOID RdcuSvcXhciTestWaitTurn(RDCU_HOST *host)
{
    LARGE_INTEGER due;

    UNREFERENCED_PARAMETER(host);
    HcdRelativeMs(&due, 100);
    (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
}

/* IRQL: PASSIVE_LEVEL, no spin lock held or taken. Keep the original
 * nonalertable notification wait even when controller stop is pending. */
void RdcuSvcXhciTestWaitDelivery(RDCU_HOST *host, RDCU_EVENT *event,
                                const volatile RDCU_U32 *acked)
{
    PHCD_EVENT e;
    LARGE_INTEGER due;

    UNREFERENCED_PARAMETER(host);
    UNREFERENCED_PARAMETER(acked);
    e = (PHCD_EVENT)(PVOID)event;
    HcdRelativeMs(&due, RDCU_XHCI_TEST_DELIVERY_MS);
    (VOID)KeWaitForSingleObject(&e->Wake, Executive, KernelMode, FALSE,
                                &due);
}
#endif

/*
 * The contract's cancel word (rdcuhost.h, RdcuSvcWaitCancel and
 * RdcuSvcWaitCancelled; design record 0060, section 4): "stopping" and
 * "gone" two flags that are only ever set, each by one exchange, so the
 * word only advances, "gone" over "stopping", without a lock, at any IRQL;
 * cleared only at the release (HcdCancelClear). Its two events are set
 * under DeferLock, where the clear resets them, so a set and a clear never
 * cross: CancelEvent at either value, which ends a sleep at once and an
 * event wait at its next slice, and GoneEvent at "gone", which ends the
 * stop's and the release's own sleeps (StopWaits). Above DISPATCH_LEVEL
 * (the contract's interrupt context) the events are owed to the ISR's DPC
 * through its own admission (HcdCancelRaised, rdcu_hcd_ctl.c), whose count
 * the release drains before the word is cleared and before the
 * controller's extension can go; no caller sets the word there today.
 * IRQL: <= DISPATCH_LEVEL; takes DeferLock.
 */
VOID HcdCancelSignal(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&hc->DeferLock, &oldIrql);
    if (hc->CancelStop != 0 || hc->CancelGone != 0) {
        (VOID)KeSetEvent(&hc->CancelEvent, IO_NO_INCREMENT, FALSE);
    }
    if (hc->CancelGone != 0) {
        (VOID)KeSetEvent(&hc->GoneEvent, IO_NO_INCREMENT, FALSE);
    }
    KeReleaseSpinLock(&hc->DeferLock, oldIrql);
}

/* The word clear and its objects made, at the controller's objects
 * (HcdControllerInitObjects). IRQL: PASSIVE_LEVEL.
 * No spin lock held; none taken, as nothing else sees the objects yet. */
VOID HcdCancelInit(PHCD_CONTROLLER hc)
{
    hc->CancelStop = 0;
    hc->CancelGone = 0;
    hc->CancelOwed = 0;
    hc->StopWaits = 0;
    KeInitializeEvent(&hc->CancelEvent, NotificationEvent, FALSE);
    KeInitializeEvent(&hc->GoneEvent, NotificationEvent, FALSE);
}

/* The word cleared for the next start, at the release or at a stop with
 * nothing to release (hcdStopBody): its flags, an owed signal and its
 * events under DeferLock, and the stop's own waits back to either value.
 * No setter runs then: the core calls no service after its release (and
 * none before a start), the ISR's DPC that would signal an owed word has
 * been drained (hcdRelease, DpcsInFlight), and this driver's own setters,
 * the stop and the surprise removal, are serialised with it by the PnP
 * manager. IRQL: <= DISPATCH_LEVEL; takes DeferLock. */
VOID HcdCancelClear(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&hc->DeferLock, &oldIrql);
    (VOID)InterlockedExchange((PLONG)&hc->CancelStop, 0);
    (VOID)InterlockedExchange((PLONG)&hc->CancelGone, 0);
    (VOID)InterlockedExchange((PLONG)&hc->CancelOwed, 0);
    KeClearEvent(&hc->CancelEvent);
    KeClearEvent(&hc->GoneEvent);
    KeReleaseSpinLock(&hc->DeferLock, oldIrql);
    hc->StopWaits = 0;
}

/* Context: any. IRQL: any; takes DeferLock only at or below
 * DISPATCH_LEVEL, above it owes the events to the ISR's DPC
 * (HcdCancelRaised); never waits.
 * The caller may hold any lock of the contract or none; DeferLock, a spin
 * lock, is taken only inside HcdCancelSignal, innermost. */
void RdcuSvcWaitCancel(RDCU_HOST *host, RDCU_U32 reason)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    if (reason == RDCU_CANCEL_STOPPING) {
        (VOID)InterlockedExchange((PLONG)&hc->CancelStop, 1);
    } else if (reason == RDCU_CANCEL_GONE) {
        (VOID)InterlockedExchange((PLONG)&hc->CancelGone, 1);
    } else {
        return;
    }
    if (KeGetCurrentIrql() > DISPATCH_LEVEL) {
        HcdCancelRaised(hc);
        return;
    }
    HcdCancelSignal(hc);
}

/* Context: any. IRQL: any; takes no lock. */
RDCU_U32 RdcuSvcWaitCancelled(RDCU_HOST *host)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    if (hc->CancelGone != 0) {
        return RDCU_CANCEL_GONE;
    }
    return (hc->CancelStop != 0) ? RDCU_CANCEL_STOPPING : RDCU_CANCEL_NONE;
}

/* Whether the word ends a wait made now: inside the stop and the release
 * (StopWaits, set by hcdStopBody around the contract's stop and cleared
 * after its release), "gone" alone, their waits for the controller's halt
 * being the stop's own (rdcuhost.h, the stop's waits); elsewhere either.
 * IRQL: any; takes no lock. */
static ULONG hcdWaitEnds(PHCD_CONTROLLER hc)
{
    if (hc->CancelGone != 0) {
        return 1UL;
    }
    if (hc->StopWaits) {
        return 0UL;
    }
    return (hc->CancelStop != 0) ? 1UL : 0UL;
}

/* The longest slice of an event wait between two reads of the cancel
 * word: a wait whose event is set returns at once whatever the slice. */
#define HCD_WAIT_SLICE_MS 16UL

/* One event wait's state for the shared unit's course (RdcuWsvcWaitRun):
 * the controller whose cancel word ends it and the event waited on. */
typedef struct _HCD_WAIT_CTX {
    PHCD_CONTROLLER Hc;
    PHCD_EVENT Event;
} HCD_WAIT_CTX;

/* The wait's decision, in one hold of DeferLock, where the event's state
 * changes (the shared unit's RdcuWsvcWaitDecide): RDCU_WSVC_WAIT_CANCELLED
 * when the word ends the wait (the event untouched), else
 * RDCU_WSVC_WAIT_SIGNALLED when the event is (a synchronization event's
 * signal taken, its wake cleared with it), else RDCU_WSVC_WAIT_NONE. The
 * shared unit's own values, never the contract's answers: the contract's
 * RDCU_WAIT_SIGNALLED is 0, which an undecided answer of 0 would be taken
 * for (issue 0034). IRQL: PASSIVE_LEVEL; no spin lock held on entry; takes
 * the DeferLock spin lock for the decision and releases it before it
 * returns. */
static int hcdWaitDecide(PVOID ctx)
{
    HCD_WAIT_CTX *w;
    KIRQL oldIrql;
    int wakeClear;
    int d;

    w = (HCD_WAIT_CTX *)ctx;
    KeAcquireSpinLock(&w->Hc->DeferLock, &oldIrql);
    d = RdcuWsvcWaitDecide(hcdWaitEnds(w->Hc) ? 1 : 0,
                           (w->Event->Kind == RDCU_EVENT_SYNCHRONIZATION) ? 1
                                                                          : 0,
                           &w->Event->Signalled, &wakeClear);
    if (wakeClear) {
        KeClearEvent(&w->Event->Wake);
    }
    KeReleaseSpinLock(&w->Hc->DeferLock, oldIrql);
    return d;
}

/* The contract's clock for the course. IRQL: PASSIVE_LEVEL; no lock held;
 * takes none. */
static RDCU_WSVC_U32 hcdWaitClock(PVOID ctx)
{
    UNREFERENCED_PARAMETER(ctx);
    return (RDCU_WSVC_U32)RdcuSvcClockMs();
}

/* One slice: a wait of at most `ms`, followed by a short yield if the
 * event was unsatisfied. The course then checks the event and clock.
 * IRQL: PASSIVE_LEVEL; no spin lock held; takes none. */
static VOID hcdWaitSlice(PVOID ctx, RDCU_WSVC_U32 ms)
{
    HCD_WAIT_CTX *w;
    LARGE_INTEGER due;

    w = (HCD_WAIT_CTX *)ctx;
    HcdRelativeMs(&due, (ULONG)ms);
    HcdWaitYield(&w->Event->Wake, &due);
}

/* IRQL: PASSIVE_LEVEL; no spin lock held on entry. XhciLogNote takes
 * the controller lock when recording the cap. */
static VOID hcdWaitCapped(PVOID ctx)
{
    HCD_WAIT_CTX *w;

    w = (HCD_WAIT_CTX *)ctx;
    XhciLogNote(&w->Hc->Core->Hc, "svc.event.poll.cap", 0);
}

static const RDCU_WSVC_WAIT_OPS hcdWaitOps = {
    hcdWaitDecide, hcdWaitClock, hcdWaitSlice, RdcuSvcStall, hcdWaitCapped
};

/* Signalled, timed out, or cancelled (rdcuhost.h, "Waits that end early"),
 * decided in one hold before each slice and after the last (hcdWaitDecide).
 * Cancellation takes precedence over the event. The core checks detach
 * acknowledgement even after cancellation. A cancelled or timed out wait leaves the
 * event as it was; the slices wait on the event's
 * wake, at most HCD_WAIT_SLICE_MS each so that the word is read again, the
 * time left measured on the contract's clock (Windows 98 may answer a wait
 * unsatisfied before its time). The course is the shared unit's
 * (RdcuWsvcWaitRun), its answer mapped to the contract's here. IRQL:
 * PASSIVE_LEVEL, no spin lock held. */
RDCU_U32 RdcuSvcEventWait(RDCU_HOST *host, RDCU_EVENT *ev, RDCU_U32 ms)
{
    HCD_WAIT_CTX w;
    int d;

    w.Hc = (PHCD_CONTROLLER)host;
    w.Event = (PHCD_EVENT)(PVOID)ev;
    d = RdcuWsvcWaitRun(&hcdWaitOps, &w, (RDCU_WSVC_U32)ms,
                        (RDCU_WSVC_U32)HCD_WAIT_SLICE_MS);
    if (d == RDCU_WSVC_WAIT_SIGNALLED) {
        return RDCU_WAIT_SIGNALLED;
    }
    if (d == RDCU_WSVC_WAIT_CANCELLED) {
        return RDCU_WAIT_CANCELLED;
    }
    return RDCU_WAIT_TIMED_OUT;
}

/* The coarsest step RdcuSvcClockMs moves by: the interrupt time it reads
 * changes at each clock tick, at most 16 ms (rdcuhost.h, RDCU_START's
 * ClockResolutionMs). */
#define HCD_SLEEP_CLOCK_STEP_MS 16UL

/* The longest piece of a sleep measured from one reading of the clock:
 * with its margin it stays within HcdRelativeMs's cap, 400,000 ms, and far
 * below half the clock's range. */
#define HCD_SLEEP_PIECE_MS (400000UL - HCD_SLEEP_CLOCK_STEP_MS - 1UL)

/* At least `ms` (rdcuhost.h): a relative delay may
 * end up to a clock tick before its time, so each piece of at most
 * HCD_SLEEP_PIECE_MS is measured on the contract's clock, from a first read
 * that may lag the piece's real start by up to a step and a millisecond,
 * and the delay made again for what is left of it. The delay is a wait on
 * the controller's cancel event, or inside the stop and the release its
 * gone event, so that the cancel word ends it at once (design record 0060,
 * section 4): RDCU_WAIT_CANCELLED then, else
 * RDCU_WAIT_ELAPSED. On a verified stopped clock, measure the remainder
 * with guaranteed short stalls. The core's moved enumeration sleeps through it
 * (rdc-usb-core's xhci_enumctl.c, its record 0050, pair 2). IRQL:
 * PASSIVE_LEVEL, no spin lock held on entry. The cap trace can take
 * the controller lock. */
RDCU_U32 RdcuSvcSleep(RDCU_HOST *host, RDCU_U32 ms)
{
    PHCD_CONTROLLER hc;
    RDCU_WSVC_POLL poll;
    LARGE_INTEGER due;
    ULONG piece;
    ULONG start;
    ULONG now;
    ULONG need;
    ULONG gone;
    ULONG stalls;
    int waited;

    hc = (PHCD_CONTROLLER)host;
    while (ms != 0) {
        piece = (ms > HCD_SLEEP_PIECE_MS) ? HCD_SLEEP_PIECE_MS : ms;
        ms -= piece;
        need = piece + HCD_SLEEP_CLOCK_STEP_MS + 1UL;
        start = RdcuSvcClockMs();
        RdcuWsvcPollBegin(&poll, start, need, need);
        waited = 0;
        for (;;) {
            if (hcdWaitEnds(hc)) {
                return RDCU_WAIT_CANCELLED;
            }
            now = RdcuSvcClockMs();
            gone = now - start;
            if (gone >= need) {
                break;
            }
            if (waited && RdcuWsvcPollDue(&poll, now, RdcuSvcStall)) {
                XhciLogNote(&hc->Core->Hc, "svc.sleep.poll.cap", need);
                stalls = (need - gone) * 20UL;
                while (stalls != 0) {
                    if (hcdWaitEnds(hc)) {
                        return RDCU_WAIT_CANCELLED;
                    }
                    RdcuSvcStall(50UL);
                    stalls--;
                }
                if (hcdWaitEnds(hc)) {
                    return RDCU_WAIT_CANCELLED;
                }
                break;
            }
            waited = 1;
            HcdRelativeMs(&due, need - gone);
            HcdWaitYield(hc->StopWaits ? &hc->GoneEvent : &hc->CancelEvent,
                         &due);
        }
    }
    return RDCU_WAIT_ELAPSED;
}


/* IRQL: any.
 * Takes no lock of its own; reads the controller's ring words alone. */
ULONG HcdSvcEventRing(PXHCI_EXTENSION ext, volatile XHCI_TRB **va,
                      PULONG pa)
{
    PHCD_CONTROLLER hc;

    hc = HcdControllerFromExt(ext);
    if (hc->EvtRingVa != NULL) {
        *va = (volatile XHCI_TRB *)hc->EvtRingVa;
        *pa = hc->EvtRingPa;
        return XHCI_EVENT_RING_BIG_TRBS;
    }
    *va = (volatile XHCI_TRB *)XhciCommonAt(ext, ext->Layout.EventRingOffset);
    *pa = XhciCommonPA(ext, ext->Layout.EventRingOffset);
    return ext->Layout.EventRingTrbs;
}

/*
 * The core could not prove the controller stopped mastering (rdcuhost.h;
 * rdc-usb-core record 0034, step 5: its HcdSvcDmaNotStopped, which has
 * set its pin and closed staging's admission first). Every block of this
 * start is kept, with the adapter, for the rest of the run: HcdDmaClose
 * and the frees of rdcu_hcd_dma.c read this word, turning each charge kept
 * on the boot ledger instead of giving the block back. The core may tell
 * more than once. IRQL: any; never waits.
 * Takes no lock of its own; one word is set.
 */
void RdcuSvcDmaKeep(RDCU_HOST *host)
{
    ((PHCD_CONTROLLER)host)->DmaKept = 1;
}

/*
 * A transfer the core holds (rdcuhost.h; rdc-usb-core records 0038 and
 * 0039): xfer is the record's own transfer, the one its IRP's claim gave
 * it (rdc-usb-core's record 0047, slice 6), its Context the IRP, which the
 * core retains with its record for the run; this host counts the notice
 * and records it. The record, its IRP and its maps stay
 * where they are, never completed or given back. IRQL: DISPATCH_LEVEL
 * (the ISR's DPC) or PASSIVE_LEVEL (the release); no spin lock held.
 */
void RdcuSvcXferKept(RDCU_HOST *host, RDCU_XFER *xfer)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    hc->KeptTold++;
    XhciLogNote(&hc->Core->Hc, "kept.told", (ULONG)xfer->Status);
}

/*
 * A start's kept transfers known whole (rdcuhost.h): once for each start
 * that reached its release, from the release. IRQL: PASSIVE_LEVEL; no
 * lock held.
 */
void RdcuSvcKeptDone(RDCU_HOST *host)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    hc->KeptDones++;
    XhciLogNote(&hc->Core->Hc, "kept.done", hc->KeptTold);
}

/*
 * The fence of a removed controller (rdcuhost.h; rdc-usb-core record
 * 0018): this host has no route of its own for it - its stop never says
 * gone, a surprise removal stopping as an orderly stop does - so the core
 * keeps what a stop not proven keeps. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
RDCU_STATUS RdcuSvcBusMasterOff(RDCU_HOST *host)
{
    UNREFERENCED_PARAMETER(host);
    return RDCU_E_NOT_SUPPLIED;
}

/* --------------------------------------------------------------------- */
/* The controller lock                                                    */
/* --------------------------------------------------------------------- */

/* IRQL: any. The word is HcdControllerInitObjects', from AddDevice.
 * Takes no lock of its own; it gives back the address of the controller's spin lock. */
PKSPIN_LOCK HcdSvcControllerLock(PXHCI_EXTENSION ext)
{
    return &HcdControllerFromExt(ext)->ControllerLock;
}

/* The contract's controller lock (rdcuhost.h; rdc-usb-core record 0030,
 * section 8): the controller's spin lock, the host handle being the
 * controller; the IRQL the acquire found is the token its release returns
 * to. IRQL: <= DISPATCH_LEVEL on entry, DISPATCH_LEVEL while held. The
 * controller lock is not held on entry (never two at once); the caller may
 * hold the outer serial lock (HcdBotReopen does). */
RDCU_TOKEN RdcuSvcCtlLock(RDCU_HOST *host)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&((PHCD_CONTROLLER)host)->ControllerLock, &oldIrql);
    return (RDCU_TOKEN)oldIrql;
}

/* The release, with the acquire's token. IRQL: DISPATCH_LEVEL, the
 * controller lock held by the caller; returns to the token's IRQL. */
void RdcuSvcCtlUnlock(RDCU_HOST *host, RDCU_TOKEN token)
{
    KeReleaseSpinLock(&((PHCD_CONTROLLER)host)->ControllerLock, (KIRQL)token);
}
