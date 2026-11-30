/*
 * rdcu_hcd_poll.c - polled event delivery, this host's part. The poller
 * itself, its owner machine on the core's poll timer, the line's
 * retirement and containment, the peek, the promotion, the doorbell's need
 * and the move to polled delivery, is rdc-usb-core's (its record 0034,
 * step 4: src/xhci/xhci_poller.c). This file keeps what the host gives it:
 * the poll lock (RdcuSvcPollLock, the controller's PollLock), the
 * interrupt's exclusion (RdcuSvcIrqSync, KeSynchronizeExecution on the
 * controller's interrupt object), the delivery notice
 * (RdcuSvcDeliveryPolled, this host's own words of the delivery), and the
 * interim seam's calls of the poller: whether an interrupt is connected,
 * the started word. The core owns the finer timer's phase observer.
 *
 * Lock order: the controller lock, then PollLock; never the reverse.
 * KeSynchronizeExecution is taken with the controller lock held or with
 * no lock, never with PollLock held.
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

/* Once, beside the controller's other objects: the poll lock. The core
 * create alone initializes the poll owner (core record 0076).
 * IRQL: PASSIVE_LEVEL. Takes no lock and none is held:
 * HcdControllerInitObjects calls it at AddDevice, before any other path
 * can reach the controller. */
VOID HcdPollInitObjects(PHCD_CONTROLLER hc)
{
    KeInitializeSpinLock(&hc->PollLock);
}

/* The contract's poll lock (rdcuhost.h): the controller's PollLock, the
 * token the IRQL it was taken from. IRQL: <= DISPATCH_LEVEL; returns at
 * DISPATCH_LEVEL. */
RDCU_TOKEN RdcuSvcPollLock(RDCU_HOST *host)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&((PHCD_CONTROLLER)host)->PollLock, &oldIrql);
    return (RDCU_TOKEN)oldIrql;
}

/* The release, with the acquire's token. IRQL: DISPATCH_LEVEL, PollLock
 * held. */
void RdcuSvcPollUnlock(RDCU_HOST *host, RDCU_TOKEN token)
{
    KeReleaseSpinLock(&((PHCD_CONTROLLER)host)->PollLock, (KIRQL)token);
}

typedef struct _HCD_IRQ_SYNC {
    RDCU_IRQ_FN Fn;
    void *Context;
    RDCU_U32 Result;
} HCD_IRQ_SYNC, *PHCD_IRQ_SYNC;

/* Under the interrupt object's lock. IRQL: DIRQL. */
static BOOLEAN NTAPI hcdIrqSyncRoutine(PVOID Context)
{
    PHCD_IRQ_SYNC s;

    s = (PHCD_IRQ_SYNC)Context;
    s->Result = s->Fn(s->Context);
    return TRUE;
}

/* The contract's interrupt exclusion (rdcuhost.h): fn under the
 * interrupt object's lock, or called directly where none is connected.
 * IRQL: <= DISPATCH_LEVEL; PollLock not held. */
RDCU_U32 RdcuSvcIrqSync(RDCU_HOST *host, RDCU_IRQ_FN fn, void *context)
{
    PHCD_CONTROLLER hc;
    HCD_IRQ_SYNC s;

    hc = (PHCD_CONTROLLER)host;
    if (hc->Interrupt == NULL) {
        return fn(context);
    }
    s.Fn = fn;
    s.Context = context;
    s.Result = 0;
    (VOID)KeSynchronizeExecution(hc->Interrupt, hcdIrqSyncRoutine, &s);
    return s.Result;
}

/* The contract's delivery notice (rdcuhost.h): the core moved a dead line
 * to polled delivery, so this host's own words of the delivery, its
 * reason and the routing quirk's delivery say so. The interrupt stays
 * connected until the release disconnects it. IRQL: <= DISPATCH_LEVEL,
 * the controller lock held (the core's move). */
void RdcuSvcDeliveryPolled(RDCU_HOST *host)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    hc->PollDelivery = XHCI_POLL_DELIVERY_POLL;
    hc->PollReason = XHCI_POLL_R_AUTO_LINE_DEAD;
    hc->IntDelivery = XHCI_PIRQ_DELIVERY_POLL;
}
