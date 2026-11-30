/*
 * rdcu_hcd_inj.c - fault injection, the driver half (xhci_inj.h has the pure
 * half, the trigger's encoding and the reserved codes).
 *
 * QEMU flavour only: src\wdm\sources defines XHCI_FLAVOUR_QEMU for that build
 * alone, and the release image carries none of this file, its value name or
 * its hooks (the flavour marker rdcu_hcd_entry.c emits names the flavour; the
 * "qemu.inj" strings are absent from the shipping image). It adds no import:
 * the registry read is rdcu_hcd_ctl.c's, the rest is the spin lock,
 * interlocked and register calls every flavour already makes.
 *
 * The faults built here are the ones whose driver behaviour is in the tree:
 *
 *   LOST_IRQ      the ISR acknowledges as ever and does not queue the drain,
 *                 for `arg` interrupts (255: until CLEAR); the backstop
 *                 is what delivers the event that waits in the ring
 *   PED           a real write of PED 1 to a USB 2.0 root port, PEC answered
 *                 set in its PORTSC reads until the driver acknowledges it
 *                 and PED answered clear - QEMU ignores the write - until
 *                 the driver resets the port or the device leaves, and a
 *                 Port Status Change Event for the port handed to the
 *                 drain's own handler
 *   OC            the port's PORTSC reads answer PP clear and OCA and OCC set;
 *   OC_RELEASE    OCA answered clear from then on, and the driver's PP write
 *                 ends the emulation
 *   HCH           a real write clearing Run/Stop
 *   DEAD          the health poll's USBSTS read (every RdcUsbTolerance
 *                 value, the handling at 0 included) and the containment
 *                 step's (at 1) answer all-ones for `arg` passes (0: until
 *                 CLEAR), the Bus Master Enable proof real
 *   DEAD_NOPROOF  the same, the proof's read-back answering set
 *   CLEAR         every answer and the lost-interrupt window off, and no
 *                 further endpoint fault: one in flight runs to its end
 *
 * The endpoint faults, `arg` injections each (0 one, 255 until CLEAR), on an
 * interrupt-IN TD the controller is NAKing - the target is a QEMU HID tablet
 * or mouse with no input - of a published device at root port bits 15:8 (0
 * any):
 *
 *   TRANSACTION   a real Stop Endpoint, its Stopped event swallowed, the
 *                 dequeue confirmed to be the TD's first TRB (put back with
 *                 a real Set TR Dequeue when QEMU fetched it ahead with
 *                 nothing moved; abandoned and counted otherwise), then a
 *                 Transaction Error for the TD; context reads answer Halted
 *                 and doorbells are dropped until the driver's Reset
 *                 Endpoint, answered Success without being sent - the real
 *                 endpoint is Stopped already - and the driver's doorbell
 *                 restarts the TD for real
 *   RESET_EP_FAIL the same, the Reset Endpoint answered Context State Error:
 *                 hcdCfgFault's real path, which for a device still present
 *                 requests the controller recovery, charged to the recovery
 *                 window - persistent, its terminal, the controller latched
 *                 failed
 *   RACE_RING     the same, the Reset Endpoint held while the layer rings
 *                 the endpoint, as a submission would, resuming it - only
 *                 the soft retry's own reset of the TD it still holds; any
 *                 other reset is answered plainly, nothing rung
 *   RACE_SECOND   the same, then another real stop, the dequeue confirmed
 *                 again, Halted answered again and a second Transaction
 *                 Error delivered, all before the held Reset completes
 *   REFUSED_CODE  Bandwidth Overrun for the TD, no stop
 *   EP_NOT_ENABLED code 12, pointer and length 0
 *   HALT_HALTED   a real stop as above, then a Stall with pointer 0; reads
 *                 answer Halted
 *   HALT_ERROR    a Stall naming a TRB off the ring; reads answer Error
 *   HALT_STALE    a Stall with pointer 0 and no answer: the endpoint reads
 *                 Stopped, and once the driver has read it the layer rings
 *                 it
 *   EP0_THREAD    at the thread's next EP0 doorbell for a published device,
 *                 the doorbell withheld - the transfer waits as on a device
 *                 that never answers - and a refused code delivered for it
 *   EP0_PREPDO    the same for a device whose PDO does not exist yet
 *
 * ENUM_DESC (20h): the next `arg` 8-byte device-descriptor reads of an
 * enumeration at a root port answered with bMaxPacketSize0 0 (the core test controller),
 * so the port fails its enumeration for good.
 *
 * The bulk faults (BULK_TIMEOUT, _STOP, _ERROR, _SHORT): the
 * doorbells of one bulk endpoint (`arg` its address, 0 the first bulk IN)
 * of a published device withheld, so the next TD sits unstarted - QEMU
 * finishes a bulk TD inside the doorbell write - and then nothing (the
 * driver's own stop ends it), a real stop the driver sees, TRANSACTION's
 * path on it, or a stop, a Set TR Dequeue past it and a Short Packet on
 * its last TRB (the core test controller).
 *
 * A port the guest names in bits 15:8 must be a managed USB 2.0 root port
 * with a device enabled on it for PED and OC, and the root port a device is
 * under for the endpoint faults; 0 takes the first such. A command that
 * cannot be carried out is refused with a note, and its sequence is spent.
 *
 * IRQL: each function says; the thread's functions run at PASSIVE_LEVEL
 * with no spin lock held (the power gate, an event, is held across the
 * thread's work pass). InjLock is a leaf, taken at <= DISPATCH_LEVEL.
 */

#include "rdcu_hcd.h"
#include "hcd_svc.h"
#include "rdcucore.h"
#include "xhci_hw.h"
#include "xhci_xfer.h"
#include "xhci_dbg.h"

#if defined(XHCI_FLAVOUR_QEMU)

#define HCD_VALUE_QEMU_INJECT L"RdcUsbQemuInject"
/* Milliseconds after a start for which the ISR's drains and the backstop's are
 * held back, so the No Op self-test's completion stands undrained and the
 * command engine busy into the first enumeration, on a line that works - as a
 * lost interrupt left it on a Dell Latitude E7250, whose first Enable Slot at
 * boot was then refused. Read at each start, held to HCD_QEMU_START_HOLD_MAX:
 * a nominal margin inside the No Op's own watchdog (XHCI_COMMAND_TIMEOUT_MS,
 * 5000), not a guarantee - the watchdog runs from the No Op's submit, the hold
 * from a later point of the start, and it ends at a thread pass - which the
 * test that sets it confirms; absent or 0 holds nothing. */
#define HCD_VALUE_QEMU_START_HOLD L"RdcUsbQemuStartHold"

/* The trigger reader's period, from one read's start to the next, about a
 * second, and its period while a rendezvous holds, the hold's own 100 ms
 * turn. */
#define HCD_INJ_POLL_MS      1000UL
#define HCD_INJ_POLL_FAST_MS 100UL

/* Fault 2D's exercise, the query-stop under a debt, at the end of this
 * file. */
static VOID hcdInjQsStart(PHCD_CONTROLLER hc);
static ULONG hcdInjQsArm(PHCD_CONTROLLER hc, ULONG value);

/*
 * Every start begins with nothing injected, and the value a script left in
 * the key is latched, not fired. IRQL: PASSIVE_LEVEL (hcdStartBody, before
 * the interrupt is connected and the thread runs).
 * No spin lock is held on entry.
 */
VOID HcdInjStart(PHCD_CONTROLLER hc)
{
    RDCU_XHCI_TEST_START start;

    hcdInjQsStart(hc);
    start.Size = sizeof(start);
    start.InjectValue = 0;
    start.InjectFound = NT_SUCCESS(HcdCtlQemuReadDword(
                            hc, HCD_VALUE_QEMU_INJECT, &start.InjectValue))
                            ? 1UL : 0UL;
    start.StartHoldMs = 0;
    if (!NT_SUCCESS(HcdCtlQemuReadDword(hc, HCD_VALUE_QEMU_START_HOLD,
                                        &start.StartHoldMs))) {
        start.StartHoldMs = 0;
    }
    (VOID)RdcuXhciTestStart(hc->Ctl, &start);
    hc->InjWorkDeferred = 0;
    /* Reader lifetime is initialized before the controller starts it. */
    hc->InjPollFast = 0;
    hc->InjPollStop = 0;
    hc->InjPollRunning = 0;
    hc->InjPollObject = NULL;
    KeInitializeEvent(&hc->InjPollKick, SynchronizationEvent, FALSE);
    KeInitializeEvent(&hc->InjPollExited, NotificationEvent, FALSE);
}

/* Fault 33 as the key holds it at the controller's start (the start's
 * value of every other fault is latched and never fires): the controller's
 * driver key, then on 2000 to 10 the machine-wide key. IRQL: PASSIVE_LEVEL
 * (called from hcdStreamDeqApplies at the start); no spin lock held. That
 * caller is HcdCtlStartValues, a step of the core's start, which the start
 * body runs inside the door gate and the power gate: both held, neither
 * taken nor tested here. */
VOID HcdInjStreamStart(PHCD_CONTROLLER hc)
{
    ULONG value;
    ULONG found;

    value = 0;
    found = NT_SUCCESS(HcdCtlQemuReadDword(hc, HCD_VALUE_QEMU_INJECT, &value))
                ? 1UL
                : 0UL;
    if ((!found || XHCI_INJ_GET_FAULT(value) != XHCI_INJ_STREAM_UNTRUSTED) &&
        RdcuPlatIsNt()) {
        value = 0;
        found = NT_SUCCESS(HcdCtlQemuReadMachineDword(HCD_VALUE_QEMU_INJECT,
                                                      &value))
                    ? 1UL
                    : 0UL;
    }
    RdcuXhciTestStreamStart(hc->Ctl, found, value);
}

/*
 * Fault 2C's argument, read as HcdInjStreamStart reads fault 21 - the
 * controller's key, then the machine-wide key - and called only by a start
 * that reaches the port switchover's step (rdcu_hcd_ctl.c), so no other
 * controller or start reads it. 0 when the value is absent or another fault.
 * IRQL: PASSIVE_LEVEL.
 * No spin lock is held on entry.
 */
ULONG HcdInjPswStep(PHCD_CONTROLLER hc)
{
    ULONG value;
    ULONG found;

    value = 0;
    found = NT_SUCCESS(HcdCtlQemuReadDword(hc, HCD_VALUE_QEMU_INJECT, &value))
                ? 1UL
                : 0UL;
    if ((!found || XHCI_INJ_GET_FAULT(value) != XHCI_INJ_PSW_STEP) &&
        RdcuPlatIsNt()) {
        value = 0;
        found = NT_SUCCESS(HcdCtlQemuReadMachineDword(HCD_VALUE_QEMU_INJECT,
                                                      &value))
                    ? 1UL
                    : 0UL;
    }
    return RdcuXhciTestPswStep(hc->Ctl, found, value);
}

/* ----------------------------------------------------------------------- */
/* The trigger reader                                                        */
/* ----------------------------------------------------------------------- */

/* The low part of the system time, in 100 ns units; a difference of two
 * is good for some seven minutes, far more than any period here. IRQL:
 * any; takes no lock. Its caller holds no spin lock. */
static ULONG hcdInjReaderNow(VOID)
{
    LARGE_INTEGER now;

    KeQuerySystemTime(&now);
    return now.LowPart;
}

/* The reader's end: the event set last and the thread gone; on 98 SE and ME,
 * where the stop joins the event alone (a wait on a thread object faults
 * there), set from outside the image, so that an unload the event lets go on
 * never meets the thread still returning into the image. Wherever the start
 * took no reference of the thread's object, an answer not NT, unsure as
 * well, as the controller thread's (design record 0025, sections 9.3 and
 * 9.4). Never returns. IRQL: PASSIVE_LEVEL, the reader. No spin lock is
 * held on entry. */
static VOID hcdInjReaderExit(PHCD_CONTROLLER hc)
{
#if defined(_M_IX86)
    if (!RdcuPlatIsNt()) {
        HcdThreadEnd9x(HCD_END9X_READER, &hc->InjPollExited, NULL);
    }
#endif
    (VOID)KeSetEvent(&hc->InjPollExited, IO_NO_INCREMENT, FALSE);
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

/*
 * The trigger reader: RdcUsbQemuInject read about once a second (every 100 ms
 * while a rendezvous holds) off the controller thread, since on 98 SE a read
 * that did not return held the controller thread with a cancel waiting on it.
 * Each period runs from one read's start to the next, whatever the controller
 * thread is doing. A value read that differs from the one queued last is
 * queued (the oldest dropped and counted when the queue is full) and the
 * controller thread woken; the thread takes every queued reading in order at
 * its next pass. The keys: on 2000 to 10 the machine-wide key alone (no
 * IoOpenDeviceRegistryKey from a thread of the driver: it waits behind the PnP
 * manager, and once waited for ever with a stick's I/O in flight), on 98 SE
 * and ME both. IRQL: PASSIVE_LEVEL (a system thread), no lock held across the
 * read.
 */
static VOID NTAPI hcdInjReader(PVOID context)
{
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    NTSTATUS status;
    ULONG started;
    ULONG elapsed;
    ULONG period;
    ULONG value;
    ULONG found;

    hc = (PHCD_CONTROLLER)context;
    started = hcdInjReaderNow();
    for (;;) {
        period = (hc->InjPollFast != 0) ? HCD_INJ_POLL_FAST_MS
                                        : HCD_INJ_POLL_MS;
        elapsed = (hcdInjReaderNow() - started) / 10000UL;
        HcdRelativeMs(&due, (elapsed < period) ? period - elapsed : 0UL);
        /* The kick (a rendezvous's entry, the stop) ends the wait early;
         * the time-out is the deadline. */
        status = KeWaitForSingleObject(&hc->InjPollKick, Executive,
                                       KernelMode, FALSE, &due);
        if (hc->InjPollStop) {
            break;
        }
        if (status != STATUS_SUCCESS && status != STATUS_TIMEOUT) {
            /* Windows 98 can end the wait at once, unsatisfied
             * (HcdWaitEvent): 1 ms yielded, the same deadline again. */
            HcdRelativeMs(&due, 1);
            (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
            continue;
        }
        started = hcdInjReaderNow();
        value = 0;
        if (RdcuPlatIsNt()) {
            found = NT_SUCCESS(HcdCtlQemuReadMachineDword(
                        HCD_VALUE_QEMU_INJECT, &value))
                        ? 1UL
                        : 0UL;
        } else {
            found = NT_SUCCESS(HcdCtlQemuReadDword(hc, HCD_VALUE_QEMU_INJECT,
                                                   &value))
                        ? 1UL
                        : 0UL;
        }
        if (found) {
            RdcuXhciTestFeed(hc->Ctl, value);
        }
    }
    hcdInjReaderExit(hc);
}

/* rdcu_hcd.h. The reader made, from hcdThreadStart once the controller thread
 * runs (HcdInjStart has set its state); on 2000 to 10 its object had, the
 * reference retried until had, so that the stop always joins it on its object
 * and never on an event it sets while still in the image. A creation that
 * fails is noted and the lifetime goes on with no trigger read. IRQL:
 * PASSIVE_LEVEL, the start. No spin lock is held on entry. */
VOID HcdInjReaderStart(PHCD_CONTROLLER hc)
{
    HANDLE handle;
    NTSTATUS status;
    ULONG failed;

    status = PsCreateSystemThread(&handle, THREAD_ALL_ACCESS, NULL, NULL,
                                  NULL, hcdInjReader, hc);
    if (!NT_SUCCESS(status)) {
        XHCI_DBG_VALUE("qemu inject: no trigger reader, status",
                       (ULONG)status);
        XhciLogNote(&hc->Core->Hc, "qemu.inj.reader.none", (ULONG)status);
        return;
    }
    if (RdcuPlatIsNt()) {
        failed = HcdThreadReference(hc, handle, &hc->InjPollObject,
                                    "qemu.inj.reader.ref.fail",
                                    L"RdcUsbQemuThreadRefReader");
        if (failed != 0) {
            XhciLogNote(&hc->Core->Hc, "qemu.inj.reader.ref.retry", failed);
        }
    } else {
        (VOID)ZwClose(handle);
    }
    hc->InjPollRunning = 1;
}

/* rdcu_hcd.h. The reader told to leave and joined, from hcdThreadStop after
 * the controller thread's join: on 2000 to 10 by its object, on 98 SE and ME
 * by the event it sets from outside the image. A read in progress is waited
 * for. IRQL: PASSIVE_LEVEL, the stop. No spin lock is held on entry. */
VOID HcdInjReaderStop(PHCD_CONTROLLER hc)
{
    if (!hc->InjPollRunning) {
        return;
    }
    (VOID)InterlockedExchange((PLONG)&hc->InjPollStop, 1);
    (VOID)KeSetEvent(&hc->InjPollKick, IO_NO_INCREMENT, FALSE);
    if (hc->InjPollObject != NULL) {
        (VOID)KeWaitForSingleObject(hc->InjPollObject, Executive, KernelMode,
                                    FALSE, NULL);
        ObDereferenceObject(hc->InjPollObject);
        hc->InjPollObject = NULL;
    } else {
        (VOID)HcdWaitEvent(&hc->InjPollExited, 0);
    }
    XHCI_DBG_TEXT("qemu inject: trigger reader has exited");
    hc->InjPollRunning = 0;
}

/* ----------------------------------------------------------------------- */
/* A device or a command that stops answering                               */
/* (xhci_inj.h XHCI_INJ_HANG)                                               */
/* ----------------------------------------------------------------------- */

/* ----------------------------------------------------------------------- */
/* Fault 2D, the query-stop under a debt, a driver-path exercise            */
/* (xhci_inj.h XHCI_INJ_QSTOP)                                              */
/* ----------------------------------------------------------------------- */

/* The routes whose bit standing keeps the query from being committed. */
#define HCD_INJ_QS_ROUTES                                                    \
    (HCD_LEAVE_STOP | HCD_LEAVE_REMOVE | HCD_LEAVE_POWER | HCD_LEAVE_DIRECT | \
     HCD_LEAVE_SHUT)

/* How an exercise ended (qemu.inj.qstop.end, bits 15:8). */
#define HCD_INJ_QS_END_CANCEL   1UL  /* the thread's cancel, or none owed */
#define HCD_INJ_QS_END_HANDOFF  2UL  /* a terminal request's hand-off     */
#define HCD_INJ_QS_END_NODEBT   3UL  /* bit 7 and no debt formed          */
#define HCD_INJ_QS_END_ABORTED  4UL  /* the thread, before any call       */
#define HCD_INJ_QS_END_BRACKET  5UL  /* a bracket, before any call        */

/* A start, before the thread runs: IDLE, not closed, the route's bit of
 * any earlier lifetime gone; Busy as it is. IRQL: PASSIVE_LEVEL.
 * No spin lock is held on entry. */
static VOID hcdInjQsStart(PHCD_CONTROLLER hc)
{
    KIRQL lockIrql;
    KIRQL oldIrql;

    XhciControllerLockAcquire(&hc->Core->Hc, &lockIrql);
    KeAcquireSpinLock(&hc->InjLock, &oldIrql);
    XhciInjQsStart(&hc->InjQs);
    hc->Core->CmdWaitLeave &= ~HCD_LEAVE_QTEST;
    KeReleaseSpinLock(&hc->InjLock, oldIrql);
    (VOID)KeSetEvent(&hc->InjQsIdle, IO_NO_INCREMENT, FALSE);
    XhciControllerLockRelease(&hc->Core->Hc, lockIrql);
}

/* Fault 2D fired: armed, or refused with its reason (noted). Returns 1 when
 * armed. IRQL: PASSIVE_LEVEL (the thread's injection poll).
 * No spin lock is held on entry. */
static ULONG hcdInjQsArm(PHCD_CONTROLLER hc, ULONG value)
{
    PXHCI_EXTENSION ext;
    KIRQL lockIrql;
    KIRQL oldIrql;
    ULONG reason;

    ext = &hc->Core->Hc;
    XhciControllerLockAcquire(ext, &lockIrql);
    KeAcquireSpinLock(&hc->InjLock, &oldIrql);
    reason = XhciInjQsArmRefusal(
        &hc->InjQs,
        (hc->ControllerStarted && (ext->Flags & XHCI_EXT_FLAG_STARTED) != 0)
            ? 1UL
            : 0UL,
        (hc->Msg4System == XHCI_MSG4_SYS_NT5 && hc->Msg4Info != NULL) ? 1UL
                                                                       : 0UL,
        hc->Core->IsolationApplies ? 1UL : 0UL);
    if (reason == XHCI_INJ_QS_R_OK) {
        XhciInjQsArm(&hc->InjQs, XHCI_INJ_GET_ARG(value));
    }
    KeReleaseSpinLock(&hc->InjLock, oldIrql);
    if (reason == XHCI_INJ_QS_R_OK) {
        KeClearEvent(&hc->InjQsIdle);
    }
    XhciControllerLockRelease(ext, lockIrql);
    if (reason != XHCI_INJ_QS_R_OK) {
        XHCI_DBG_VALUE("qemu inject: query-stop exercise refused, reason",
                       reason);
        XhciLogNote(ext, "qemu.inj.qstop.refused", reason);
        return 0;
    }
    XhciLogNote(ext, "qemu.inj.qstop.armed", XHCI_INJ_GET_ARG(value));
    return 1;
}

/* IRQL: <= DISPATCH_LEVEL. Takes only InjLock, which is free on entry.
 * The controller, poll or staging lock may already be held. */
RDCU_TOKEN RdcuSvcXhciTestLock(RDCU_HOST *host)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;

    hc = (PHCD_CONTROLLER)host;
    KeAcquireSpinLock(&hc->InjLock, &oldIrql);
    return (RDCU_TOKEN)oldIrql;
}

/* IRQL: DISPATCH_LEVEL. Releases the test leaf lock held by its caller. */
void RdcuSvcXhciTestUnlock(RDCU_HOST *host, RDCU_TOKEN token)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    KeReleaseSpinLock(&hc->InjLock, (KIRQL)token);
}

/* IRQL: PASSIVE_LEVEL, no spin lock held or taken. Only entering fast
 * mode kicks the reader, as a release formerly left the current wait. */
void RdcuSvcXhciTestReadRate(RDCU_HOST *host, RDCU_BOOL fast)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    (VOID)InterlockedExchange((PLONG)&hc->InjPollFast, fast ? 1 : 0);
    if (fast) {
        (VOID)KeSetEvent(&hc->InjPollKick, IO_NO_INCREMENT, FALSE);
    }
}

/* IRQL: <= DISPATCH_LEVEL. The caller protects the binding's lifetime.
 * No lock taken. The controller or test leaf lock may be held. */
RDCU_BOOL RdcuSvcXhciTestClientPresent(RDCU_HOST *host, RDCU_DEV *dev)
{
    PHCD_USB_DEVICE d;

    d = RdcuXhciDev(dev);
    return d != NULL && RDCU_DEV_CTL(dev) == ((PHCD_CONTROLLER)host)->Ctl &&
           HcdDevicePdoOf(d) != NULL;
}

/* IRQL: PASSIVE_LEVEL, no lock held on entry. The arming helper takes the
 * controller lock and then InjLock. */
RDCU_BOOL RdcuSvcXhciTestHostValue(RDCU_HOST *host, RDCU_U32 value)
{
    if (XHCI_INJ_GET_FAULT(value) != XHCI_INJ_QUERY_STOP) {
        return RDCU_FALSE;
    }
    return hcdInjQsArm((PHCD_CONTROLLER)host, value) != 0;
}

/* IRQL: DISPATCH_LEVEL, controller lock held and InjLock free on entry.
 * Takes InjLock to publish the QSTOP claim and route under both locks. */
void RdcuSvcXhciTestCommandHeld(RDCU_HOST *host, RDCU_U32 slot,
                              RDCU_U32 commandPA, RDCU_U32 tick)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG triggered;
    ULONG window;

    hc = (PHCD_CONTROLLER)host;
    window = 0;
    KeAcquireSpinLock(&hc->InjLock, &oldIrql);
    triggered = XhciInjQsTrigger(&hc->InjQs, slot, commandPA, tick);
    if (triggered && (hc->InjQs.Arg & XHCI_INJ_QS_WINDOW) != 0 &&
        hc->Core->IsolationApplies) {
        hc->Core->CmdWaitLeave |= HCD_LEAVE_QTEST;
        window = 1;
    }
    KeReleaseSpinLock(&hc->InjLock, oldIrql);
    if (triggered) {
        KeClearEvent(&hc->InjQsIdle);
        if (window) {
            RdcuSvcEventSet(host, &hc->Core->CmdDoneEvent);
        }
        XHCI_DBG_VALUE("qemu inject: query-stop exercise taken, slot/window",
                       (slot << 8) | window);
        XhciLogNoteLocked(&hc->Core->Hc, "qemu.inj.qstop.trigger",
                          (slot << 16) | (hc->Core->Hc.CommandType << 8) |
                              hc->InjQs.Arg);
    }
}

/* An exercise ended: noted with how, and on the debugcon line at once, in
 * the hold of the controller lock that makes it IDLE, so no bracket can
 * read IDLE and write a note before this one. IRQL: DISPATCH_LEVEL, the
 * controller lock held, InjLock not held. */
static VOID hcdInjQsEndNoteLocked(PHCD_CONTROLLER hc, ULONG how,
                                  ULONG released)
{
    XHCI_DBG_VALUE("qemu inject: query-stop exercise ended, how/released",
                   (how << 8) | released);
    XhciLogNoteLocked(&hc->Core->Hc, "qemu.inj.qstop.end", (how << 8) | released);
}

/*
 * rdcu_hcd.h. The thread's step: at most one driver call a turn, each
 * committed in one hold of the controller lock and the injection lock inside
 * it (XhciInjQsStep), made with both let go, and recorded in one hold again.
 * The query and the cancel are the driver's own (HcdMsg4QueryStop,
 * HcdMsg4CancelStop), called with no IRP: no PnP state is touched, nothing is
 * forwarded or completed. An end with no call - bit 7 and no debt, a terminal
 * request's hand-off - is decided, its route's bit cleared, its notes written
 * and InjQsIdle set in one hold of the controller lock, and the cancel's end
 * likewise in the hold that records it: a bracket reads the state under that
 * lock, so whether it waited or found IDLE, its notes follow the exercise's
 * last. IRQL: PASSIVE_LEVEL, the controller thread, no lock and no gate held.
 */
VOID HcdInjExercise(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    NTSTATUS status;
    KIRQL lockIrql;
    KIRQL oldIrql;
    ULONG action;
    ULONG ready;
    ULONG debt;
    ULONG released;
    ULONG leftNote;

    if (hc->InjQs.State != XHCI_INJ_QS_TRIGGERED &&
        hc->InjQs.State != XHCI_INJ_QS_QUERIED) {
        return;
    }
    ext = &hc->Core->Hc;
    XhciControllerLockAcquire(ext, &lockIrql);
    ready = (hc->ControllerStarted &&
             (ext->Flags & XHCI_EXT_FLAG_STARTED) != 0 &&
             hc->Common.DevicePower == PowerDeviceD0 && !hc->SuspendedInD0 &&
             (ext->Flags & XHCI_EXT_FLAG_SUSPENDED) == 0 &&
             (hc->Core->CmdWaitLeave & HCD_INJ_QS_ROUTES) == 0)
                ? 1UL
                : 0UL;
    leftNote = ((hc->Core->Left.Owed & 0xFFUL) << 24) |
               ((hc->Core->Left.Slot & 0xFFUL) << 16);
    KeAcquireSpinLock(&hc->InjLock, &oldIrql);
    debt = XhciInjQsDebtFits(&hc->InjQs,
                             hc->Core->Left.Owed != XHCI_LEFT_CLEAR ? 1UL : 0UL,
                             hc->Core->Left.Slot, hc->Core->Left.PA);
    /* Before the step, which a hand-off clears it in. */
    released = hc->InjQs.Released;
    action = XhciInjQsStep(&hc->InjQs, HcdTolNow(hc), ready, debt);
    leftNote |= (hc->InjQs.HeldSlot & 0xFFUL) << 8;
    if (action == XHCI_INJ_QS_NODEBT || action == XHCI_INJ_QS_HANDOFF ||
        action == XHCI_INJ_QS_ENDED) {
        hc->Core->CmdWaitLeave &= ~HCD_LEAVE_QTEST;
    }
    KeReleaseSpinLock(&hc->InjLock, oldIrql);
    switch (action) {
    case XHCI_INJ_QS_NODEBT:
        /* The withheld command's watchdog won, or the debt names another
         * command: an unsuccessful arrangement, never a query under a
         * debt. */
        XhciLogNoteLocked(ext, "qemu.inj.qstop.nodebt", leftNote);
        hcdInjQsEndNoteLocked(hc, HCD_INJ_QS_END_NODEBT, 0);
        (VOID)KeSetEvent(&hc->InjQsIdle, IO_NO_INCREMENT, FALSE);
        break;
    case XHCI_INJ_QS_HANDOFF:
        /* A stop or a removal takes the released query over as a real
         * query that succeeded leaves it: no reconnection. */
        hcdInjQsEndNoteLocked(hc, HCD_INJ_QS_END_HANDOFF, released);
        (VOID)KeSetEvent(&hc->InjQsIdle, IO_NO_INCREMENT, FALSE);
        break;
    case XHCI_INJ_QS_ENDED:
        hcdInjQsEndNoteLocked(hc, HCD_INJ_QS_END_ABORTED, 0);
        (VOID)KeSetEvent(&hc->InjQsIdle, IO_NO_INCREMENT, FALSE);
        break;
    default:
        break;
    }
    XhciControllerLockRelease(ext, lockIrql);

    switch (action) {
    case XHCI_INJ_QS_QUERY:
        status = HcdMsg4QueryStop(hc);
        released = (NT_SUCCESS(status) && hc->Msg4QueryReleased) ? 1UL : 0UL;
        XHCI_DBG_VALUE("qemu inject: query-stop made, status",
                       (ULONG)status);
        XhciLogNote(ext, "qemu.inj.qstop", (ULONG)status);
        XhciControllerLockAcquire(ext, &lockIrql);
        KeAcquireSpinLock(&hc->InjLock, &oldIrql);
        XhciInjQsQueried(&hc->InjQs, released, HcdTolNow(hc));
        KeReleaseSpinLock(&hc->InjLock, oldIrql);
        XhciControllerLockRelease(ext, lockIrql);
        return;
    case XHCI_INJ_QS_CANCEL:
        /* A refused query has reconnected and cleared its own bit
         * already: no cancel is owed, and none is made. */
        if (released) {
            HcdMsg4CancelStop(hc);
            XHCI_DBG_VALUE("qemu inject: query-stop cancelled, lost",
                           hc->Msg4Lost);
            XhciLogNote(ext, "qemu.inj.qcancel", hc->Msg4Lost);
        }
        XhciControllerLockAcquire(ext, &lockIrql);
        KeAcquireSpinLock(&hc->InjLock, &oldIrql);
        XhciInjQsEnded(&hc->InjQs);
        hc->Core->CmdWaitLeave &= ~HCD_LEAVE_QTEST;
        KeReleaseSpinLock(&hc->InjLock, oldIrql);
        hcdInjQsEndNoteLocked(hc, HCD_INJ_QS_END_CANCEL, released);
        (VOID)KeSetEvent(&hc->InjQsIdle, IO_NO_INCREMENT, FALSE);
        XhciControllerLockRelease(ext, lockIrql);
        return;
    default:
        return;
    }
}

/*
 * rdcu_hcd.h. A real request's bracket, at its dispatch's entry: Busy raised,
 * Abort set, and for a terminal request Closed and Terminal, in one hold of
 * both locks. An exercise armed or triggered is ended here, with no call; one
 * in a call or queried is waited for - the thread woken, which finishes the
 * call it committed and at its next turn ends the exercise, by the cancel for
 * a request that is not terminal and by the hand-off for one that is. Nothing
 * the thread needs is held while waiting. Every bracket notes
 * qemu.inj.qstop.real (the kind, the state it found, its answer) once its wait
 * is over, and one that waited qemu.inj.qstop.waited (ms). IRQL:
 * PASSIVE_LEVEL, no lock, no door gate and no power gate held.
 */
VOID HcdInjRealEnter(PHCD_CONTROLLER hc, ULONG kind, ULONG terminal)
{
    PXHCI_EXTENSION ext;
    LARGE_INTEGER before;
    LARGE_INTEGER after;
    KIRQL lockIrql;
    KIRQL oldIrql;
    ULONG found;
    ULONG answer;
    ULONG waited;

    ext = &hc->Core->Hc;
    XhciControllerLockAcquire(ext, &lockIrql);
    KeAcquireSpinLock(&hc->InjLock, &oldIrql);
    found = hc->InjQs.State;
    answer = XhciInjQsBracket(&hc->InjQs, terminal ? 1UL : 0UL);
    if (answer == XHCI_INJ_QS_BR_ENDED) {
        hc->Core->CmdWaitLeave &= ~HCD_LEAVE_QTEST;
    }
    KeReleaseSpinLock(&hc->InjLock, oldIrql);
    if (answer == XHCI_INJ_QS_BR_ENDED) {
        hcdInjQsEndNoteLocked(hc, HCD_INJ_QS_END_BRACKET, 0);
        (VOID)KeSetEvent(&hc->InjQsIdle, IO_NO_INCREMENT, FALSE);
    }
    XhciControllerLockRelease(ext, lockIrql);
    if (answer == XHCI_INJ_QS_BR_WAIT) {
        KeQuerySystemTime(&before);
        HcdThreadWake(hc);
        (VOID)HcdWaitEvent(&hc->InjQsIdle, 0);
        KeQuerySystemTime(&after);
        waited = (after.LowPart - before.LowPart) / 10000UL;
        XhciLogNote(ext, "qemu.inj.qstop.waited", waited);
    }
    if (answer != XHCI_INJ_QS_BR_NOTHING) {
        XHCI_DBG_VALUE("qemu inject: query-stop bracket, kind/found/answer",
                       ((kind & 0xFFUL) << 16) | ((found & 0xFFUL) << 8) |
                           answer);
    }
    XhciLogNote(ext, "qemu.inj.qstop.real",
                ((kind & 0xFFUL) << 16) | ((found & 0xFFUL) << 8) | answer);
}

/* rdcu_hcd.h. Where the driver's own handling of a bracketed request ends.
 * IRQL: <= DISPATCH_LEVEL, no lock held. */
VOID HcdInjRealLeave(PHCD_CONTROLLER hc)
{
    KIRQL lockIrql;
    KIRQL oldIrql;

    XhciControllerLockAcquire(&hc->Core->Hc, &lockIrql);
    KeAcquireSpinLock(&hc->InjLock, &oldIrql);
    XhciInjQsLeave(&hc->InjQs);
    KeReleaseSpinLock(&hc->InjLock, oldIrql);
    XhciControllerLockRelease(&hc->Core->Hc, lockIrql);
}

#else /* release: injection is not in the image */

typedef int hcdInjNotInImage;

#endif
