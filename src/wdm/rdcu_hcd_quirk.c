/*
 * hcd_quirk.c - Linux's xHCI controller quirks, the controller FDO's half
 * (roadmap-hcd task 38.10, design record 20 sections 4 and 6).
 *
 * The pure half - the values, the lists, the match, the packed word - is
 * xhci_quirk.c. This file reads the values at each start, establishes the
 * identity XhciMsiAvoid needs before the delivery is settled, and runs the
 * quirks that act from the FDO's own paths: the ASMedia flow-control write
 * after each reset and resume (Q9), the AMD bit before each suspend (Q16),
 * the shutdown's two (Q4, Q5) and the bounded log flush after them, and the
 * post-resume arming of the stuck-link check (Q12). The quirks that act in
 * the pure core read XhciQuirkOn where they act (xhci_init.c, xhci_ring.c,
 * xhci_xfer.c, xhci_link.c, xhci_stream.c, xhci_tol.c and their callers).
 *
 * Every quirk here is written from design record 20; Linux's code is cited
 * there by file and line for the behaviour and the constants, and none of
 * it is copied (section 6.6), so no legal-provenance.md row is owed.
 *
 * Every register write is made only on a controller whose window decodes
 * (HcInfoStatus good, not latched unreadable), in D0, and a skip or failure
 * is logged and recorded as the quirk's outcome (section 6.4).
 *
 * The entries that reach the extension's quirk state alone (every quirk at
 * its default at a start, a message refused under the quirk, the counter
 * block's copy, the link no-op count) are rdc-usb-core's, in
 * src/xhci/xhci_quirkctl.c (roadmap task 2.11).
 *
 * IRQL: each function carries its own.
 */

#include "rdcu_hcd.h"
#include "hcd_svc.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"

/* PCI configuration offsets. */
#define HCD_QK_PCI_ID               0x00UL
#define HCD_QK_PCI_REVISION         0x08UL



/* The shutdown's log flush: its bound and the step it waits in. */
#define HCD_QK_FLUSH_WAIT_MS        500UL
#define HCD_QK_FLUSH_STEP_MS        10UL

/* The value names, from xhci_quirk.h's one list, for the registry reads. */
#define HCD_QK_WIDE(s) L ## s,

static const PCWSTR hcdQuirkValues[] = {
    XHCI_QK_VALUE_NAMES(HCD_QK_WIDE)
};
XHCI_C_ASSERT(hcd_quirk_values_count,
              sizeof(hcdQuirkValues) / sizeof(hcdQuirkValues[0]) ==
                  XHCI_QK_COUNT);

/* One value, as found: XHCI_QK_FOUND_*. IRQL: PASSIVE_LEVEL; no spin lock
 * held on entry. It takes and tests neither gate; its callers hold none from
 * HcdQuirkAddDevice, the door gate from HcdQuirkMsiAvoid (the start body's
 * delivery settle) and the door and power gates from HcdQuirkStart. */
static ULONG hcdQuirkRead(PHCD_CONTROLLER hc, ULONG quirk, PULONG value)
{
    NTSTATUS status;

    *value = 0;
    status = HcdReadValueDword(hc, hcdQuirkValues[quirk], value);
    if (NT_SUCCESS(status)) {
        return XHCI_QK_FOUND_DWORD;
    }
    *value = 0;
    return (status == STATUS_OBJECT_TYPE_MISMATCH) ? XHCI_QK_FOUND_OTHER
                                                   : XHCI_QK_FOUND_NONE;
}

/* The controller's PCI identity through the PCI PDO's configuration
 * service; kept for the FDO's lifetime when read (section 4.1). Returns 1
 * when this read succeeded. IRQL: PASSIVE_LEVEL; no spin lock held on entry.
 * It takes and tests neither gate; its callers hold none from
 * HcdQuirkAddDevice and the door gate from HcdQuirkMsiAvoid. */
static ULONG hcdQuirkReadIdentity(PHCD_CONTROLLER hc)
{
    ULONG id;

    id = 0xFFFFFFFFUL;
    if (HcdSvcConfigSpace(&hc->Core->Hc, TRUE, &id, HCD_QK_PCI_ID, sizeof(id)) !=
            MP_STATUS_SUCCESS ||
        id == 0xFFFFFFFFUL || id == 0) {
        return 0;
    }
    hc->QuirkIdentity = id;
    hc->QuirkIdentityValid = 1;
    return 1;
}

/*
 * AddDevice, after the attach (hcd_entry.c), on NT 6 alone, where the
 * requirements filter runs before the start and reads no registry: the
 * identity and XhciMsiAvoid cached for it beside the mode (record 18
 * section 4.2; record 20 section 4.1). An identity that cannot be read
 * leaves the filter as it is. IRQL: PASSIVE_LEVEL (AddDevice's system
 * thread); no spin lock held on entry, and neither gate taken or held (the
 * AddDevice path, rdcu_hcd_entry.c, takes none).
 */
VOID HcdQuirkAddDevice(PHCD_CONTROLLER hc)
{
    ULONG value;

    hc->QuirkIdentity = 0;
    hc->QuirkIdentityValid = 0;
    hc->MsiAvoidCacheRaw = 0;
    hc->MsiAvoidCacheFound = XHCI_QK_FOUND_NONE;
    hc->MsiAvoidFilterStrips = 0;
    if (!HcdMsiSystem()) {
        return;
    }
    hc->MsiAvoidCacheFound = hcdQuirkRead(hc, XHCI_QK_MSI_AVOID, &value);
    hc->MsiAvoidCacheRaw = value;
    (VOID)hcdQuirkReadIdentity(hc);
}

/*
 * The requirements filter's question (hcd_msi86.c): whether, under mode 0,
 * the line configurations alone are asked for, as XhciInterruptMode 1 asks.
 * From the caches alone. Unlike the start, an identity never read leaves
 * the list as it is: the start's own decision still protects the
 * controller. IRQL: PASSIVE_LEVEL; no lock held on entry.
 */
ULONG HcdQuirkFilterAvoid(PHCD_CONTROLLER hc)
{
    ULONG norm;
    ULONG mode;

    mode = XhciQuirkMode(XHCI_QK_MSI_AVOID, hc->MsiAvoidCacheFound,
                         hc->MsiAvoidCacheRaw, &norm);
    if (mode == XHCI_QK_MODE_EVERY) {
        return 1;
    }
    if (mode != XHCI_QK_MODE_LISTED || !hc->QuirkIdentityValid) {
        return 0;
    }
    return XhciQuirkMatches(XHCI_QK_MSI_AVOID, hc->QuirkIdentity);
}

/*
 * XhciMsiAvoid at the start (record 20 section 4.1), from hcdSettleDelivery
 * before XhciPollDecideEx: the value read and cached for a later filter,
 * the identity read through the configuration service - the BAR is not
 * mapped yet, and XhciInitController's own read comes after the delivery is
 * connected - and the decision. A failed read keeps an identity already
 * established for this FDO; with none ever read, value 1 avoids the message
 * as on a listed controller (XhciQuirkMsiAvoidDecide). Under
 * XhciInterruptMode 3 the user's message stands and the quirk is recorded
 * as overridden. Returns whether mode 0 avoids a message. Logged later, at
 * HcdQuirkStart, once the log is open. IRQL: PASSIVE_LEVEL; no spin lock held
 * on entry. Its one caller, hcdSettleDelivery, runs in the start body: the
 * door gate is held (HcdStartController) and the power gate is not (the start
 * body takes it only around the core's start reset and the core's start).
 */
ULONG HcdQuirkMsiAvoid(PHCD_CONTROLLER hc, ULONG interruptMode)
{
    XHCI_QUIRK_ID_READ id;
    ULONG found;
    ULONG value;
    ULONG avoid;

    found = hcdQuirkRead(hc, XHCI_QK_MSI_AVOID, &value);
    id.Identity = hc->QuirkIdentity;
    id.Known = hc->QuirkIdentityValid;
    id.Fresh = 0;
    avoid = HcdQuirkMsiAvoidRun(hc->Core, found, value, interruptMode,
                               hc->MsiAvoidFilterStrips, &id);
    hc->QuirkIdentity = id.Identity;
    hc->QuirkIdentityValid = id.Known;
    if (HcdMsiSystem()) {
        hc->MsiAvoidCacheFound = found;
        hc->MsiAvoidCacheRaw = value;
    }
    return avoid;
}


/* Raw non-MSI values at start: the portable reader owns revision,
 * matching, notes, publication and the stream consumer. The cached early
 * identity is borrowed by value for its mismatch diagnostic.
 * IRQL: PASSIVE_LEVEL; door and power gates held by the start caller;
 * no spin lock held on entry or taken by these store reads. */
VOID HcdQuirkStart(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    PXHCI_QUIRK_STATE st;
    ULONG value;
    ULONG found;
    ULONG i;

    ext = &hc->Core->Hc;
    st = &ext->Quirk;
    for (i = 0; i < XHCI_QK_COUNT; i++) {
        if (i == XHCI_QK_MSI_AVOID) {
            continue;
        }
        found = hcdQuirkRead(hc, i, &value);
        XhciQuirkSetValue(st, i, found, value);
    }
    HcdQuirkStartRun(hc->Core);
}

/* The host's verdict on its own state for the quirks that touch the
 * registers before a suspend and at the shutdown (record 0025): a started
 * lifetime with its BAR mapped (a stopped FDO keeps IoSpaceLength,
 * HcInfoStatus and its recorded D0 with the BAR unmapped), in D0. IRQL:
 * PASSIVE_LEVEL; no spin lock held on entry. The power gate is held by its
 * callers, HcdQuirkSuspend and HcdQuirkShutdown; this function does not take
 * or test it. */
/* RdcUsbXhciAmdSuspendBitClear before XhciSuspendController, inside the D3
 * path's guarded suspend: rdc-usb-core's HcdQuirkSuspendRun with this
 * host's verdict (record 0025). The power gate held; IRQL: PASSIVE_LEVEL; no
 * spin lock held on entry. */
VOID HcdQuirkSuspend(PHCD_CONTROLLER hc)
{
    HcdQuirkSuspendRun(hc->Core);
}

/* The shutdown's D3, after the existing flush and switchover release and
 * before the D3 IRP goes down: the test build's stand-in for a listed
 * controller, then rdc-usb-core's HcdQuirkShutdownRun, the shutdown entry's
 * body (record 0025), with this host's verdict and the port switchover's,
 * the switchover model's moment marked around it. Returns 1 when either
 * quirk was attempted, so the caller flushes the log once the power gate
 * is left. The power gate held; IRQL: PASSIVE_LEVEL; no spin lock held on
 * entry. */
ULONG HcdQuirkShutdown(PHCD_CONTROLLER hc)
{
    ULONG attempted;

#if defined(XHCI_FLAVOUR_QEMU)
    /* The qemu flavour's stand-in for a listed controller (hcd_ctl.c,
     * XhciQemuPswModel) reaches this hand-back too, on its modelled
     * registers: 1E31 is one of the three parts. */
    if (hc->QemuPswModel) {
        if (XhciPswShutdownAllowed(&hc->PswLife)) {
            hc->QemuPswMoment = HCD_PSW_AT_SHUTDOWN;
            hc->QemuPswReg[2] = 0;
            HcdPswQemuAccess(hc, HCD_PSW_ACC_WRITE, XHCI_PSW_USB3_PSSEN, 0);
            hc->QemuPswReg[0] = 0;
            HcdPswQemuAccess(hc, HCD_PSW_ACC_WRITE, XHCI_PSW_XUSB2PR, 0);
            hc->QemuPswMoment = HCD_PSW_AT_NONE;
            XHCI_DBG_TEXT("hcd: qemu psw model, shutdown hand-back: D8h "
                          "and D0h written 0");
        } else {
            XHCI_DBG_TEXT("hcd: qemu psw model, shutdown hand-back held: "
                          "no access");
        }
    }
#endif
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_QUIRK);
    attempted = HcdQuirkShutdownRun(hc->Core,
                                    XhciPswShutdownAllowed(&hc->PswLife) ? 1UL
                                                                         : 0UL);
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_NONE);
    return attempted;
}

/*
 * The shutdown's records to the sink (record 20 section 6.4): the log ring
 * lives in memory and the next boot cannot read it, so after Q4 and Q5 the
 * D3 path takes a ticket, wakes the thread, and waits - bounded at 500 ms in
 * all - for the thread to publish that ticket as acknowledged after a flush
 * it began after capturing it (HcdQuirkFlushAck). Called with the power
 * gate left: the thread's pass takes the gate before it flushes. A thread
 * that has left its loop, or does not get there in the bound, is not waited
 * for further, and the attempt is counted unacknowledged. An
 * acknowledgement with the DebugView sink off is counted apart: nothing was
 * emitted. Before the D3 IRP goes down. IRQL: PASSIVE_LEVEL; no lock held on
 * entry.
 */
VOID HcdQuirkShutdownFlush(PHCD_CONTROLLER hc)
{
    PXHCI_QUIRK_STATE st;
    LARGE_INTEGER due;
    LONG ticket;
    ULONG waited;
    ULONG acked;
    KIRQL word;

    st = &hc->Core->Hc.Quirk;
    ticket = InterlockedIncrement(&hc->ShutFlushWanted);
    acked = 0;
    if (hc->Core->ThreadRunning && !hc->Core->ThreadStop) {
        KeClearEvent(&hc->ShutFlushDone);
        HcdThreadWake(hc);
        for (waited = 0; waited < HCD_QK_FLUSH_WAIT_MS;
             waited += HCD_QK_FLUSH_STEP_MS) {
            if (hc->ShutFlushAcked - ticket >= 0) {
                acked = 1;
                break;
            }
            if (hc->Core->ThreadStop || !hc->Core->ThreadRunning) {
                break;
            }
            HcdRelativeMs(&due, HCD_QK_FLUSH_STEP_MS);
            (VOID)KeWaitForSingleObject(&hc->ShutFlushDone, Executive,
                                        KernelMode, FALSE, &due);
            KeClearEvent(&hc->ShutFlushDone);
        }
        if (!acked && hc->ShutFlushAcked - ticket >= 0) {
            acked = 1;
        }
    }
    XhciControllerLockAcquire(&hc->Core->Hc, &word);
    if (!acked) {
        st->ShutFlushUnacked++;
    } else if (hc->ShutFlushSink) {
        st->ShutFlushes++;
    } else {
        /* Serviced, nothing emitted: the sink off, or nothing recorded. */
        st->ShutFlushSinkOff++;
    }
    XhciControllerLockRelease(&hc->Core->Hc, word);
    hcdQuirkPublish(hc->Core);
}

/* The thread, after the HcdLogFlush it began with `ticket` captured: the
 * ticket published as acknowledged, with whether that flush emitted any
 * record to the sink (`emitted`, HcdLogFlush's own count: 0 with the sink
 * off or the records not kept). A flush already under way
 * when the records were written captured an older ticket, so it never
 * acknowledges them. IRQL: PASSIVE_LEVEL (the controller thread); no lock
 * held on entry. */
VOID HcdQuirkFlushAck(PHCD_CONTROLLER hc, LONG ticket, ULONG emitted)
{
    if (!emitted || hc->ShutFlushAcked - ticket >= 0) {
        return;
    }
    hc->ShutFlushSink = emitted ? 1UL : 0UL;
    (VOID)InterlockedExchange(&hc->ShutFlushAcked, ticket);
    (VOID)KeSetEvent(&hc->ShutFlushDone, IO_NO_INCREMENT, FALSE);
}
