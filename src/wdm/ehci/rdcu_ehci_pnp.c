/*
 * rdcu_ehci_pnp.c - rdcuehci.sys (design record 0015; roadmap Phase 24,
 * tasks 24.4 and 24.5; design record 0052 for UHCI and OHCI, roadmap task
 * 21.1): DriverEntry and the unload, the controller FDO's start, stop and
 * removal on rdc-usb-core's UHCI, OHCI and EHCI cores, the root hub's PDO
 * and the FDO this driver attaches over it again, the FDO it attaches over
 * each hub's and composite's PDO, the dispatch of the device layer's PDOs
 * to rdcu_ehci_tree.c, the worker thread, and power passed down. The core
 * enumerates the devices on the root ports and behind hubs; the device
 * layer (usbdi.c, rdcu_ehci_tree.c; design record 0016) presents them to
 * Windows' class drivers.
 *
 * Which controllers the core drives. The core is given the controllers
 * whose FDOs have started, each by itself: EHCI alone where the INF binds
 * EHCI alone (98 SE to XP), UHCI, OHCI and EHCI where the older systems'
 * INF binds all three (design record 0052, sections 3 and 4). Each
 * controller is made, started, stopped, released and destroyed with its
 * own FDO by rdc-usb-core's host contract (rdcuhost.h: RdcuCtlCreate,
 * RdcuCtlStart, RdcuCtlStop, RdcuCtlClose, RdcuCtlRelease, RdcuCtlDestroy;
 * its record 0056, step 9; design record 0015, section 5.4.12; roadmap
 * question 297), so the start or stop of one controller does not touch the
 * devices behind another (question 189's limit, gone). The worker thread
 * runs each running controller's deferred entry every 10 ms and on a kick,
 * and its work entry every 100 ms and on a wake (question 1352).
 *
 * The start is the core's: the BIOS handoff (EhciHandoff, EHCI 1.0 section
 * 5.1), the reset and the start, CONFIGFLAG set (sections 2.3.8 and 4.2.1),
 * a full- or low-speed device on a root port handed to its companion
 * (ReleasePort, section 4.2.2). The stop is the core's too: the halt, and
 * CONFIGFLAG cleared, which routes the ports back to the companions.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#include "rdcu_ehci_usbdi.h"
#include "rdcuplatp.h"
#include "rdcu_coexk.h"
#include "usblogx.h"
#include "rdcu_sfr.h"
#include "rdcumap.h"

#if RDCU_CONTRACT_MAJOR != 0 || RDCU_CONTRACT_MINOR < 41
#error rdcuehci needs rdc-usb-core host contract 0.41 or later (interrupt mask proof); update src/wdm/ehci/core.commit
#endif

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT Driver, PUNICODE_STRING RegistryPath);

/* Exported by ntoskrnl.exe on 2000 and XP and registered by ntkern.vxd on
   98 first edition, Second Edition and ME (wdm9x.csv); the Windows 2000
   DDK's ntddk.h does not declare it. */
NTSYSAPI NTSTATUS NTAPI ZwWaitForSingleObject(HANDLE Handle, BOOLEAN Alertable, PLARGE_INTEGER Timeout);

/* The root hub's ids and its name are its controller's type's (RdcuEhciRootHubId,
   RdcuEhciRootHubText; design record 0052, section 5.6). The maintainers
   approved the listed names (roadmap questions 30 and 174). */

/* The core's mutex: one PnP start or stop, one worker pass, one of the
   device layer's jobs or one DPC's poll at a time (design record 0016,
   section 7). Since design record 0023, section 3.2 (question 660), it is a
   gate, still named CoreMutex in the comments that say who holds it: its
   state (RDCU_EHCI_CGATE) under the spin lock CoreGate, and a
   synchronization event for each waiting thread, on its stack, of which
   each release sets the first one's (design record 0291). A thread waits
   for the gate (CoreEnter); a DPC only tries it (CoreTry), and a try that
   finds it held leaves a mark, so that the release queues PollDpc to make
   the poll the DPC could not. Every caller of RdcuEhciPollAll holds it.
   CoreOwner is the thread holding it, NULL while a DPC does, so a thread
   that holds it runs the device layer's work at once (WdmRunInWorker)
   instead of waiting on itself. CoreGate is innermost: nothing is called
   under it but KeSetEvent. A waiter takes CoreGate again before its record
   goes, so an event set under it is still there. */
static KSPIN_LOCK CoreGate;
static RDCU_EHCI_CGATE CoreState;
static BOOLEAN CoreHoldLogged; /* under CoreGate */
typedef struct _CORE_WAITER {
    RDCU_EHCI_CWAITER W;    /* first: the queue's pointer is the record's */
    KEVENT Wake;
} CORE_WAITER;
static PKTHREAD volatile CoreOwner;
/* The poll DPC queued by a release that found a DPC's mark (record 0023,
   section 5): one for the image. PollClosed is set at the unload, after
   which nothing queues it but the unload itself, and the run that sees it
   set signals PollEnded instead of polling (section 5.1). */
static KDPC PollDpc;
static volatile LONG PollClosed;
static KEVENT PollEnded;
/* Held by the unload alone, across its close of the poll DPC and its last
   queueing, so that no run of the DPC comes between the two (PollStop). */
static KSPIN_LOCK PollLock;
/* When the worker last ended a pass, on OsTimeMs's clock: one aligned
   ULONG written by the worker and read by the timer's DPC with no lock
   (record 0023, section 6). */
static volatile ULONG WorkerPassMs;
/* The polls made in a DPC, by source, and the tries that found the gate
   held: read by the qemu flavour's watch alone (record 0023, section 7). */
static volatile LONG PollsByTimer;
static volatile LONG PollsByRelease;
static volatile LONG PollsMarked;
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
static volatile LONG IsrClaims;
static volatile LONG IsrDeclines;
static volatile LONG IsrQueues;
static volatile LONG PollIrqPending;
static volatile LONG PollsByInterrupt;
#endif
static volatile LONG Stopping;
/* DriverEntry sets the flag before either caller can run. Only the worker
   samples and publishes VMM init state and clears the flag. */
static volatile LONG QuietDeferral;
static volatile ULONG VmmInitState;
static BOOLEAN OnNt;                    /* the NT kernel, by the platform answer; DriverEntry asks once */
/* The worker thread's handle, kept open for the unload to wait on: the
   wait is on the handle itself (on 98 SE and ME on WorkerExited), so there is no reference to take that
   could fail and leave a running worker unjoined. */
static HANDLE WorkerHandle;
static KEVENT WorkerExited;             /* 98 SE and ME: the worker's end */
static LONG RootHubSerial;
static LONG FdoSerial;                  /* the controller FDOs' names (record 0020, section 3.1) */
/* The started controller FDOs, by row. Under CoreMutex. */
static PRDCU_EHCI_EXT Fdos[RDCU_EHCI_HC_MAX];

/* IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void TakeOverStarts(void);
/* IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void CoreRemove(PRDCU_EHCI_EXT Fdo, BOOLEAN Gone, int Point);
/* IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void IntDisconnect(PRDCU_EHCI_EXT Ext);
static RDCU_STATUS IntMaskLine(PRDCU_EHCI_EXT Ext);
static ULONG HeaderCheck(PRDCU_EHCI_EXT Ext, BOOLEAN RestoreBusMaster);
/* IRQL: PASSIVE_LEVEL; CoreMutex held. */
static BOOLEAN IntConnect(PRDCU_EHCI_EXT Ext);
/* IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void IntBaseline(PRDCU_EHCI_EXT Ext);
static void IntObserve(PRDCU_EHCI_EXT Ext, ULONG Now);
static BOOLEAN IntWatchAll(void);

/* A quiet line is meaningful only when its connected handler can run.
   IRQL: <= DISPATCH_LEVEL; CoreMutex held. */
static BOOLEAN IntLineActive(PRDCU_EHCI_EXT Ext)
{
    return (BOOLEAN)RdcuEhciIrqLineActive(Ext->Interrupt != NULL, Ext->IntPolled != 0,
                                        Ext->Suspended || Ext->IntPowerBusy || Ext->IntDxDropped ||
                                        Ext->DState != RDCU_EHCI_D0 || Ext->IntArmed == 0,
                                        Ext->Host->Cancel != RDCU_CANCEL_NONE);
}
/* The image's text ring, given to rdc-usb-core once at DriverEntry
   (RdcuLogSetup; design record 0064, section 4.3): 16 KB, record 0037's
   size, nonpaged as the image's data is, the core's from then on. */
#define RDCU_EHCI_LOG_RING_BYTES 16384UL
static RDCU_U32 LogRing[RDCU_EHCI_LOG_RING_BYTES / sizeof(RDCU_U32)];

/* rdcu_ehci.h: work and PCI completions still using the driver's image. */
LONG RdcuEhciJobs;
/* rdcu_ehci_usbdi.h: the status of a cancelled URB, set at DriverEntry. */
USBD_STATUS RdcuEhciCanceled = (USBD_STATUS)0xC0010000L;

/* ------------------------------------------------------------------ */
/* Helpers                                                              */
/* ------------------------------------------------------------------ */

/* The poll DPC queued, unless the unload has closed it. A DPC queued
   already answers FALSE and polls after this all the same. IRQL: any.
   Isr holds the interrupt object's lock; CoreRelease calls after
   releasing the gate and CoreGate. PollQueue takes no lock. */
static BOOLEAN PollQueue(void)
{
    return PollClosed == 0 && KeInsertQueueDpc(&PollDpc, NULL, NULL);
}

/* The priority a woken waiter gains until it has run (KeSetEvent). A gate
   kept for it is of no use to anyone while a busy program keeps it from
   running; as much as a sound driver gives. */
#define CORE_WAKE_BOOST 8

/* The first waiter's wake, where R asks for it. IRQL: DISPATCH_LEVEL;
   CoreGate held. */
static void CoreWakeFirst(int R)
{
    if (R & RDCU_EHCI_CGATE_WAKE) {
        (void)KeSetEvent(&((CORE_WAITER *)CoreState.First)->Wake, CORE_WAKE_BOOST, FALSE);
    }
}

/* The timer's look at the first waiter. Answers whether a thread waits, so
   that the timer keeps its pace for it. IRQL: DISPATCH_LEVEL; no lock
   held. */
static BOOLEAN CoreTick(void)
{
    KIRQL irql;
    BOOLEAN waits;
    int r;

    KeAcquireSpinLock(&CoreGate, &irql);
    r = RdcuEhciCoreGateTick(&CoreState);
    CoreWakeFirst(r);
    waits = (BOOLEAN)(CoreState.First != NULL);
    KeReleaseSpinLock(&CoreGate, irql);
    if (r & RDCU_EHCI_CGATE_QUEUE) {
        (void)PollQueue();
    }
    return waits;
}

/* The release of the gate by a thread or a DPC: the first waiter woken
   with the gate free, so one that queued and has not yet waited finds its
   event set, and the poll DPC queued when a DPC's try was missed. IRQL:
   <= DISPATCH_LEVEL; the gate held, released. */
static void CoreRelease(void)
{
    KIRQL irql;
    int r;

    KeAcquireSpinLock(&CoreGate, &irql);
    r = RdcuEhciCoreGateLeave(&CoreState);
    CoreWakeFirst(r);
    KeReleaseSpinLock(&CoreGate, irql);
    if (r & RDCU_EHCI_CGATE_QUEUE) {
        (void)PollQueue();
    }
}

enum { CorePass, CoreRequest, CoreRundown };

/* IRQL: PASSIVE_LEVEL; CoreMutex not held. The result is TRUE with
   ownership, or FALSE without it. CoreRundown preserves the existing
   wait for paths that cannot release their objects before taking it. A
   thread that must wait keeps its place in the queue across waits that end
   early, and leaves the queue before it answers FALSE. */
static BOOLEAN CoreEnter(unsigned int Caller)
{
    unsigned int limit = Caller == CoreRequest ? 600000U : 100U;
    KIRQL irql;
    LARGE_INTEGER due;
    unsigned int unsatisfied = 0;
    CORE_WAITER me;
    unsigned int turns = 0;
    int r;

    me.W.Queued = 0;
    KeInitializeEvent(&me.Wake, SynchronizationEvent, FALSE);
    for (;;) {
        BOOLEAN log = FALSE;
        BOOLEAN stop = FALSE;
        int owed = 0;

        KeAcquireSpinLock(&CoreGate, &irql);
        r = RdcuEhciCoreGateEnter(&CoreState, &me.W);
        if (r == RDCU_EHCI_CGATE_TAKEN) {
            CoreHoldLogged = FALSE;
        } else if (CoreState.Turns != turns) {
            /* the limit is for one hold: the queue moves */
            turns = CoreState.Turns;
            unsatisfied = 0;
        } else if (unsatisfied == limit) {
            /* tried once more after the last delay, under this lock */
            log = CoreState.Held && !CoreHoldLogged;
            if (log) {
                CoreHoldLogged = TRUE;
            }
            /* A lifetime transition still needs ownership. */
            stop = Caller != CoreRundown;
            if (stop) {
                owed = RdcuEhciCoreGateGiveUp(&CoreState, &me.W);
                CoreWakeFirst(owed);
            }
        }
        KeReleaseSpinLock(&CoreGate, irql);
        if (r == RDCU_EHCI_CGATE_TAKEN) {
            break;
        }
        if (log) {
            UsbLog(LOG_ERR, "core gate: %u unsatisfied waits\n", unsatisfied);
        }
        if (stop) {
            if (owed & RDCU_EHCI_CGATE_QUEUE) {
                (void)PollQueue();
            }
            return FALSE;
        }
        if (unsatisfied < limit &&
            KeWaitForSingleObject(&me.Wake, Executive, KernelMode, FALSE,
                                  NULL) == STATUS_SUCCESS) {
            unsatisfied = 0;
            continue;
        }
        /* NTKERN can return immediately while the owner is still in. */
        due.QuadPart = -10000L;
        (void)KeDelayExecutionThread(KernelMode, FALSE, &due);
        if (unsatisfied < limit) {
            unsatisfied++;
        }
    }
    CoreOwner = KeGetCurrentThread();
    return TRUE;
}

/* IRQL: PASSIVE_LEVEL; CoreMutex held, released. */
static void CoreLeave(void)
{
    CoreOwner = NULL;
    CoreRelease();
}

/* A DPC's try of the gate: TRUE when it is now held by the DPC (CoreOwner
   left NULL), FALSE when another holds it or it is kept for the first
   waiter, the mark left for that one's release. IRQL: DISPATCH_LEVEL; no
   lock held. */
static BOOLEAN CoreTry(void)
{
    KIRQL irql;
    int r;

    KeAcquireSpinLock(&CoreGate, &irql);
    r = RdcuEhciCoreGateTry(&CoreState);
    if (r == RDCU_EHCI_CGATE_TAKEN) {
        CoreHoldLogged = FALSE;
    }
    KeReleaseSpinLock(&CoreGate, irql);
    if (r != RDCU_EHCI_CGATE_TAKEN) {
        (void)InterlockedIncrement((PLONG)&PollsMarked);
        return FALSE;
    }
    return TRUE;
}

/* IRQL: PASSIVE_LEVEL, CoreMutex not held. FALSE leaves it unowned. */
BOOLEAN RdcuEhciCoreEnter(void)
{
    return CoreEnter(CoreRequest);
}

/* IRQL: PASSIVE_LEVEL, CoreMutex not held. Returns with it held. */
void RdcuEhciCoreEnterRundown(void)
{
    (void)CoreEnter(CoreRundown);
}

/* IRQL: PASSIVE_LEVEL; the mutex held, released. */
void RdcuEhciCoreLeave(void)
{
    CoreLeave();
}

/* Run a USB job at once if this thread owns the gate already.
   IRQL: PASSIVE_LEVEL; only CoreMutex may be held. */
BOOLEAN WdmRunInWorker(void (*Fn)(void *), void *Arg)
{
    if (CoreOwner == KeGetCurrentThread()) {
        Fn(Arg);
        return TRUE;
    }
    if (!CoreEnter(CoreRequest)) {
        return FALSE;
    }
    Fn(Arg);
    CoreLeave();
    return TRUE;
}

/* A USB function's lifetime transition requires ownership.
   IRQL: PASSIVE_LEVEL; only CoreMutex may be held. */
void WdmRunInWorkerRundown(void (*Fn)(void *), void *Arg)
{
    if (CoreOwner == KeGetCurrentThread()) {
        Fn(Arg);
        return;
    }
    RdcuEhciCoreEnterRundown();
    Fn(Arg);
    CoreLeave();
}

/* rdcu_ehci.h: the started controller FDO that holds the controller whose
   host state is Host, found by the state itself and not by its register
   window (design record 0052, section 5.8); NULL when none. IRQL:
   PASSIVE_LEVEL; CoreMutex held. */
PRDCU_EHCI_EXT RdcuEhciFdoOf(struct RdcuHost *Host)
{
    ULONG i;

    if (Host == NULL) {
        return NULL;
    }
    for (i = 0; i < RDCU_EHCI_HC_MAX; i++) {
        if (Fdos[i] != NULL && Fdos[i]->Host == Host) {
            return Fdos[i];
        }
    }
    return NULL;
}

/* IRQL: <= DISPATCH_LEVEL; no lock held. */
static NTSTATUS Complete(PIRP Irp, NTSTATUS Status, ULONG_PTR Information)
{
    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

/* IRQL: <= DISPATCH_LEVEL; no lock held. */
static NTSTATUS PassDown(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    IoSkipCurrentIrpStackLocation(Irp);
    return IoCallDriver(Ext->Lower, Irp);
}

/* The completion routine of ForwardAndWait. IRQL: <= DISPATCH_LEVEL; no
   lock held. */
static NTSTATUS NTAPI ForwardDone(PDEVICE_OBJECT Dev, PIRP Irp, PVOID Context)
{
    (void)Dev;
    (void)Irp;
    KeSetEvent((PKEVENT)Context, 0, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* Sends the IRP down and waits for it to come back; the caller completes
   it. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS ForwardAndWait(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    KEVENT done;
    NTSTATUS st;

    KeInitializeEvent(&done, NotificationEvent, FALSE);
    IoCopyCurrentIrpStackLocationToNext(Irp);
    IoSetCompletionRoutine(Irp, ForwardDone, &done, TRUE, TRUE, TRUE);
    st = IoCallDriver(Ext->Lower, Irp);
    if (st == STATUS_PENDING) {
        (void)KeWaitForSingleObject(&done, Executive, KernelMode, FALSE, NULL);
        st = Irp->IoStatus.Status;
    }
    return st;
}

/* A copy of a string in pool, double-NUL terminated, so that one copy
   serves a single id and a REG_MULTI_SZ of one; the PnP manager frees it.
   NULL when out of memory. IRQL: <= DISPATCH_LEVEL; no lock held. */
static PWCHAR CopyId(const WCHAR *S)
{
    PWCHAR out;
    ULONG n = 0;
    ULONG i;

    while (S[n] != 0) {
        n++;
    }
    out = (PWCHAR)ExAllocatePoolWithTag(NonPagedPool, (n + 2) * sizeof(WCHAR), RDCU_EHCI_TAG);
    if (out == NULL) {
        return NULL;
    }
    for (i = 0; i < n; i++) {
        out[i] = S[i];
    }
    out[n] = 0;
    out[n + 1] = 0;
    return out;
}

/* CopyId for an ASCII id or name (rdcu_ehci_pure.c's, which needs no
   kernel), each byte widened. IRQL: <= DISPATCH_LEVEL; no lock held. */
static PWCHAR CopyIdA(const char *S)
{
    PWCHAR out;
    ULONG n = 0;
    ULONG i;

    while (S[n] != 0) {
        n++;
    }
    out = (PWCHAR)ExAllocatePoolWithTag(NonPagedPool, (n + 2) * sizeof(WCHAR), RDCU_EHCI_TAG);
    if (out == NULL) {
        return NULL;
    }
    for (i = 0; i < n; i++) {
        out[i] = (WCHAR)(UCHAR)S[i];
    }
    out[n] = 0;
    out[n + 1] = 0;
    return out;
}

/* Appends the decimal digits of V to Buf at *At. IRQL: any; no lock required. */
static void AppendDecimal(PWCHAR Buf, ULONG *At, ULONG V)
{
    WCHAR digits[12];
    ULONG d = 0;

    do {
        digits[d++] = (WCHAR)(L'0' + (V % 10UL));
        V /= 10UL;
    } while (V != 0 && d < 11);
    while (d > 0) {
        Buf[(*At)++] = digits[--d];
    }
    Buf[*At] = 0;
}

/* ------------------------------------------------------------------ */
/* The core                                                             */
/* ------------------------------------------------------------------ */

/* The cores this image links (rdcuhost.h, RdcuCoreList): EHCI for 98 SE to
   XP, UHCI and OHCI for NT 3.1 to 4.0 and Windows 95 on rdc-winwdm (design
   record 0052); the front (rdcufront.c) chooses one by the controller's
   class at RdcuCtlCreate. */
const RDCU_CORE *const RdcuCoreList[] = { &RdcuCoreEhci, &RdcuCoreOhci, &RdcuCoreUhci, RDCU_NULL };

/* The types of rdcu_ehci_pure.h's plans are the contract's statuses where
   they cross unmapped (rdcuhost.h: -1 to -9 keep the interim seam's
   values) and the seam's where RdcuEhciSeamStatus maps them. */
OS_ASSERT(EhciStatusIo, RDCU_EHCI_R_IO == RDCU_E_IO);
OS_ASSERT(EhciStatusGone, RDCU_EHCI_R_NODEV == RDCU_E_GONE);
OS_ASSERT(EhciStatusBusy, RDCU_EHCI_R_BUSY == RDCU_E_BUSY);
OS_ASSERT(EhciSpeedLow, RDCU_EHCI_SEAM_LOW == USB_SPEED_LOW);
OS_ASSERT(EhciSpeedFull, RDCU_EHCI_SEAM_FULL == USB_SPEED_FULL);
OS_ASSERT(EhciSpeedHigh, RDCU_EHCI_SEAM_HIGH == USB_SPEED_HIGH);

/* The thread inside a deferred run, NULL when none: one at a time, the
   runs being made under CoreMutex. */
static PKTHREAD volatile DeferredThread;

/* rdcu_ehci.h. IRQL: any. */
BOOLEAN RdcuEhciInDeferred(void)
{
    return (BOOLEAN)(DeferredThread != NULL && DeferredThread == KeGetCurrentThread());
}

/* rdcu_ehci.h: every running controller's deferred entry, but one whose
   run is in progress (a callback's wait, which never comes from this
   image's callbacks, would otherwise run it beside itself: rdcuhost.h,
   RdcuSvcSleep). The worker's pass, and each slice of the core's waits,
   run it, as the seam's UsbPollAll polled every controller (question
   1352), and so does a DPC that holds the gate (design record 0023,
   sections 5 and 6), where DeferredThread is the thread the DPC
   interrupted: RdcuEhciInDeferred's one caller, usbdi.c's Job, queues
   its work at DISPATCH_LEVEL whatever it answers. Fdos[] and each
   host's state are read under the gate, which their writers hold. IRQL:
   <= DISPATCH_LEVEL; CoreMutex held. */
void RdcuEhciPollAll(void)
{
    ULONG i;
    BOOLEAN passive = (BOOLEAN)(KeGetCurrentIrql() == PASSIVE_LEVEL);

    for (i = 0; i < RDCU_EHCI_HC_MAX; i++) {
        PRDCU_EHCI_EXT ext = Fdos[i];
        struct RdcuHost *h = (ext != NULL) ? ext->Host : NULL;

        if (h == NULL || h->State != RDCU_EHCI_HS_RUNNING) {
            continue;
        }
        /* The work entry can hold the gate across many such polls. */
        if (passive && !ext->IntRestoreOwed && IntLineActive(ext)) {
            IntObserve(ext, RdcuSvcClockMs());
        }
        if (InterlockedExchange((PLONG)&h->InDeferred, 1) != 0) {
            continue;
        }
        DeferredThread = KeGetCurrentThread();
        RdcuCtlDeferred(h->Ctl);
        DeferredThread = NULL;
        (void)InterlockedExchange((PLONG)&h->InDeferred, 0);
    }
}

/* The work entry of every running controller that owes a pass: one woken
   (RdcuSvcWakeWork) or whose period since its last call has passed, as the
   seam's UsbWorkerIteration ran on a wake or every 100 ms. RdcuCtlWork
   answers RDCU_WORK_IDLE alone for these cores (rdc-usb-core
   src/common/rdcuctl.c), so no pass is left parked between calls. IRQL:
   PASSIVE_LEVEL; CoreMutex held. */
static void WorkAll(void)
{
    ULONG i;

    for (i = 0; i < RDCU_EHCI_HC_MAX; i++) {
        PRDCU_EHCI_EXT ext = Fdos[i];
        struct RdcuHost *h = (ext != NULL) ? ext->Host : NULL;
        RDCU_U32 notBefore = 0;
        ULONG now;

        if (h == NULL || h->State != RDCU_EHCI_HS_RUNNING) {
            continue;
        }
        now = RdcuSvcClockMs();
        if (InterlockedExchange((PLONG)&h->WorkOwed, 0) == 0 && now - h->WorkAt < h->WorkPeriodMs) {
            continue;
        }
        h->WorkAt = now;
        (void)RdcuCtlWork(h->Ctl, &notBefore);
    }
}

/* The receiver's parent chain may already be gone. Each started
   controller still owns its active read until stop or removal takes it.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
void RdcuEhciDoorEndReceiverReads(PRDCU_EHCI_EXT Recv)
{
    ULONG i;

    for (i = 0; i < RDCU_EHCI_HC_MAX; i++) {
        if (Fdos[i] != NULL) {
            RdcuEhciDoorEndHubRead(Fdos[i], Recv, STATUS_DEVICE_NOT_CONNECTED, TRUE);
        }
    }
}

/* ------------------------------------------------------------------ */
/* The polls made in a DPC (design record 0023, sections 5 and 6)       */
/* ------------------------------------------------------------------ */

/* One poll in a DPC through the gate: every running controller's deferred
   entry, and nothing else of the core or the device layer. Its callbacks
   run here at DISPATCH_LEVEL: a transfer's completion, usbdi.c's end of
   its request, the class driver's completion routine and the next
   request's start, as record 0023, section 8.1 lists them. What needs the
   worker (cancels on the wire, the cancelled list, buffers, ports and
   hubs) waits for it as before (section 8.6). IRQL:
   DISPATCH_LEVEL; no lock held. */
static void DpcPoll(BOOLEAN Timer)
{
    if (!CoreTry()) {
        return;
    }
    if (Timer) {
        (void)InterlockedIncrement((PLONG)&PollsByTimer);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    } else if (InterlockedExchange((PLONG)&PollIrqPending, 0) != 0) {
        /* Count a coalesced interrupt request only once, after taking
           the gate so a missed try cannot lose the attribution. */
        (void)InterlockedIncrement((PLONG)&PollsByInterrupt);
#endif
    } else {
        (void)InterlockedIncrement((PLONG)&PollsByRelease);
    }
    RdcuEhciPollAll();
    CoreRelease();
}

/* The poll DPC, queued by an interrupt or a release that found a mark.
   At the unload the
   run that sees PollClosed signals PollEnded and polls nothing; it is the
   last (section 5.1). IRQL: DISPATCH_LEVEL; no lock held. */
static VOID NTAPI PollDpcRoutine(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    (void)Dpc;
    (void)Context;
    (void)Arg1;
    (void)Arg2;
    if (PollClosed != 0) {
        (void)KeSetEvent(&PollEnded, 0, FALSE);
        return;
    }
    DpcPoll(FALSE);
    if (InterlockedExchange((PLONG)&RdcuEhciWorkerWakeOwed, 0) != 0) {
        (void)KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
    }
}

/* The timer's poll (section 6; question 662): every 10 ms (one second
   during quiet deferral), when the worker has ended no pass for more than
   100 ms, one poll through the gate. Its
   timer is one-shot and armed again by each run, so at the unload the run
   that sees PollTimerClosing, which does not arm it, is the last. */
#define POLL_PERIOD_MS  10
#define POLL_STALL_MS   100

static KTIMER PollTimer;
static KDPC PollTimerDpc;
static BOOLEAN PollTimerArmed;
static volatile LONG PollTimerClosing;
static KEVENT PollTimerEnded;

/* IRQL: <= DISPATCH_LEVEL; no lock held. */
static void PollTimerArm(BOOLEAN Waits)
{
    LARGE_INTEGER due;

    due.QuadPart = -(LONGLONG)(RdcuEhciQuietPace(QuietDeferral != 0 && !Waits, POLL_PERIOD_MS) * 10000UL);
    (void)KeSetTimer(&PollTimer, due, &PollTimerDpc);
}

/* IRQL: DISPATCH_LEVEL; no lock held. */
static VOID NTAPI PollTimerRoutine(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    ULONG passAt;
    BOOLEAN waits;

    (void)Dpc;
    (void)Context;
    (void)Arg1;
    (void)Arg2;
    if (PollTimerClosing != 0) {
        (void)KeSetEvent(&PollTimerEnded, 0, FALSE);
        return;
    }
    waits = CoreTick();
    /* the worker's stamp read before the clock, so that on more than one
       processor a stamp written after the clock was read cannot be newer
       than it and wrap the age */
    passAt = WorkerPassMs;
    if (RdcuEhciTimerPolls(OsTimeMs(), passAt, POLL_STALL_MS)) {
        DpcPoll(TRUE);
    }
    PollTimerArm(waits);
}

/* Armed at DriverEntry, once the worker exists. On 2000 and XP the image
   is kept loaded for the run from here, its unload routine cleared: no
   call that all of them export, and that 98 registers, proves that a DPC
   has returned from the image on another processor (KeFlushQueuedDpcs is
   not exported by 2000 or XP's first release), so no unload can race one
   (section 5.1; question 665). IRQL: PASSIVE_LEVEL; no lock held. */
static void PollStart(void)
{
    if (OnNt) {
        RdcuEhciDriver->DriverUnload = NULL;
    }
    WorkerPassMs = OsTimeMs();
    KeInitializeEvent(&PollEnded, NotificationEvent, FALSE);
    KeInitializeSpinLock(&PollLock);
    KeInitializeDpc(&PollDpc, PollDpcRoutine, NULL);
    KeInitializeEvent(&PollTimerEnded, NotificationEvent, FALSE);
    KeInitializeTimer(&PollTimer);
    KeInitializeDpc(&PollTimerDpc, PollTimerRoutine, NULL);
    PollTimerArmed = TRUE;
    PollTimerArm(FALSE);
}

#if defined(RDCU_EHCI_FLAVOUR_QEMU)
/* IRQL: <= DISPATCH_LEVEL; no lock held. */
static void PollLogCounts(void)
{
    UsbLog(LOG_ERR, "interrupts: %u claims, %u declines, %u DPC queues; "
           "DPC polls: %u by interrupt, %u by timer, %u by release, %u gate misses\n",
           (ULONG)IsrClaims, (ULONG)IsrDeclines, (ULONG)IsrQueues, (ULONG)PollsByInterrupt,
           (ULONG)PollsByTimer, (ULONG)PollsByRelease, (ULONG)PollsMarked);
}
#endif

/* At the unload, which comes on 98 SE and ME alone (PollStart), after the
   worker has ended and every controller is gone: the timer told to end and
   its last run waited for, then the poll DPC closed, queued once more by
   the unload itself (or queued already) and its last run waited for. The
   close and the queueing are made at DISPATCH_LEVEL under PollLock: a run
   queued earlier and run between them would see the close and set the
   event, and the unload's own queueing would then leave a run for after
   the return. These systems run one processor, and each last run sets its
   event at DISPATCH_LEVEL, where no thread runs until the DPC has returned
   to the system; so once both waits have ended, no DPC of the image is
   queued or running. Each wait has no timeout. IRQL: PASSIVE_LEVEL; no
   lock held (PollLock taken and let go). */
static void PollStop(void)
{
    KIRQL irql;

    if (!PollTimerArmed) {
        return;
    }
    PollTimerArmed = FALSE;
    (void)InterlockedExchange((PLONG)&PollTimerClosing, 1);
    (void)KeWaitForSingleObject(&PollTimerEnded, Executive, KernelMode, FALSE, NULL);
    KeAcquireSpinLock(&PollLock, &irql);
    (void)InterlockedExchange((PLONG)&PollClosed, 1);
    (void)KeInsertQueueDpc(&PollDpc, NULL, NULL);
    KeReleaseSpinLock(&PollLock, irql);
    (void)KeWaitForSingleObject(&PollEnded, Executive, KernelMode, FALSE, NULL);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    PollLogCounts();
#endif
}

/* The FDO's controller by its type's name, for the log. IRQL: any;
   no lock required. */
static const char *TypeName(ULONG Type)
{
    return Type == RDCU_EHCI_HC_UHCI ? "uhci" : Type == RDCU_EHCI_HC_OHCI ? "ohci" : "ehci";
}

/* What a step of a controller's stop answered: USB_ERR_DMAKEPT, or any
   other failure of a release, keeps the core's memory until Windows
   restarts (rdc-usb-core record 0015; record 0041, section 3.5). IRQL:
   PASSIVE_LEVEL; CoreMutex held. */
static void CoreKeepIf(PRDCU_EHCI_EXT Fdo, const char *What, int R)
{
    if (R == USB_OK) {
        return;
    }
    UsbLog(LOG_ERR, "%s at %02x:%02x.%u: %s answered %d; the core's memory is kept until Windows restarts\n",
           TypeName(Fdo->HcType), Fdo->PciBus, Fdo->PciDev, Fdo->PciFn, What, R);
    RdcuEhciDmaKeepForever();
}

/* No handler may touch the controller past the contract's step 4.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void HcClose(PRDCU_EHCI_EXT Fdo)
{
    IntDisconnect(Fdo);
    RdcuCtlClose(Fdo->Host->Ctl);
}

/* Retry an unproven source mask before mandatory disconnect while the
   handler, if present, can still synchronize. A polled start also needs
   mask proof. PCI failures have their own service log.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock held. */
static void IntFinalMask(PRDCU_EHCI_EXT Fdo)
{
    RDCU_STATUS status;

    status = RdcuCtlDelivery(Fdo->Host->Ctl, RDCU_IRQ_NONE);
    if (status != RDCU_OK && status != RDCU_E_GONE) {
        status = RdcuCtlDelivery(Fdo->Host->Ctl, RDCU_IRQ_NONE);
    }
    if (status != RDCU_OK && status != RDCU_E_GONE) {
        UsbLog(LOG_ERR, "%s at %02x:%02x.%u: could not mask the controller's interrupt before disconnecting it (status %d)\n",
               TypeName(Fdo->HcType), Fdo->PciBus, Fdo->PciDev, Fdo->PciFn, status);
    }
}

/* Mask before stopping a present controller while the handler can
   still synchronize with the core. The stop reports halt proof alone.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock held. */
static RDCU_BOOL HcStopCore(PRDCU_EHCI_EXT Fdo, BOOLEAN Gone)
{
    RDCU_BOOL halted;

    if (!Gone) {
        (void)IntMaskLine(Fdo);
    }
    halted = RdcuCtlStop(Fdo->Host->Ctl, Gone ? RDCU_TRUE : RDCU_FALSE);
    if (!Gone) {
        IntFinalMask(Fdo);
    }
    return halted;
}

/* The host's lifecycle in the contract's stop order (rdcuhost.h,
   RdcuCtlStop, RdcuCtlClose, RdcuCtlRelease; rdc-usb-core record 0056,
   section 5.5), each answering as the interim seam's entry it replaces
   answered (rdcu_ehci_pure.h, RdcuEhciSeamStatus), so that the power
   path's plans read them as before: USB_OK, or USB_ERR_DMAKEPT for a halt
   not proven.

   The stop's steps 1 to 3: the cancel word set to stopping, or gone, the
   work entry called until it answers RDCU_WORK_IDLE (it answers that at
   its first call: WorkAll), RdcuCtlStop, then the disconnect and close.
   Failed start and resume unwind through HcClose in their own paths. IRQL: PASSIVE_LEVEL; CoreMutex held. */
static int HcStop(PRDCU_EHCI_EXT Fdo, BOOLEAN Gone)
{
    struct RdcuHost *h = Fdo->Host;
    RDCU_U32 notBefore = 0;
    RDCU_BOOL proven = RDCU_TRUE;

    if (h == NULL || h->State == RDCU_EHCI_HS_RELEASED) {
        return USB_OK;
    }
    if (h->State == RDCU_EHCI_HS_RUNNING) {
        RdcuEhciDoorEndHubRead(Fdo, NULL,
                               Gone ? STATUS_DEVICE_NOT_CONNECTED : STATUS_DEVICE_NOT_READY, FALSE);
        RdcuSvcWaitCancel(h, Gone ? RDCU_CANCEL_GONE : RDCU_CANCEL_STOPPING);
        while (RdcuCtlWork(h->Ctl, &notBefore) != RDCU_WORK_IDLE) {
        }
        proven = HcStopCore(Fdo, Gone);
        HcClose(Fdo);
        h->State = RDCU_EHCI_HS_STOPPED;
    } else if (h->State == RDCU_EHCI_HS_CREATED) {
        HcClose(Fdo);
        h->State = RDCU_EHCI_HS_STOPPED;
    }
    return (proven && !h->DmaKept) ? USB_OK : USB_ERR_DMAKEPT;
}

/* The release (the stop's step 6): RdcuCtlRelease once the steps before it
   are made; the cancel word then cleared, as the contract has it. A
   running controller is refused USB_ERR_BUSY with nothing done, as the
   seam's release refused one. IRQL: PASSIVE_LEVEL; CoreMutex held. */
static int HcRelease(PRDCU_EHCI_EXT Fdo)
{
    struct RdcuHost *h = Fdo->Host;

    if (h == NULL) {
        return USB_OK;
    }
    if (h->State == RDCU_EHCI_HS_RUNNING) {
        return USB_ERR_BUSY;
    }
    /* Return the door counts even if an earlier stop missed this read. */
    RdcuEhciDoorEndHubRead(Fdo, NULL, STATUS_DEVICE_NOT_CONNECTED, FALSE);
    if (h->State != RDCU_EHCI_HS_RELEASED) {
        RdcuCtlRelease(h->Ctl);
        RdcuEhciDoorRelease(h);
        h->State = RDCU_EHCI_HS_RELEASED;
    }
    (void)InterlockedExchange((PLONG)&h->Cancel, RDCU_CANCEL_NONE);
    return h->DmaKept ? USB_ERR_DMAKEPT : USB_OK;
}

/* The start: RDCU_START from the FDO's window and the settings as last
   read, the delivery mode from the connection result, and the Command
   register as CoreAdd first read
   it, before any start (Fdo->FirstCmd, so the hand-back puts back the
   firmware's); the cancel word cleared first. A failed start does the
   host's handshake before any return to the firmware (RdcuCtlBiosReturn
   requires release). IRQL: PASSIVE_LEVEL; CoreMutex held. */
static int HcStart(PRDCU_EHCI_EXT Fdo)
{
    struct RdcuHost *h = Fdo->Host;
    RDCU_START start;
    RDCU_STARTED started;
    RDCU_STATUS r;
    ULONG step;

    if (h == NULL) {
        return USB_ERR_BUSY;
    }
    if (h->State == RDCU_EHCI_HS_RUNNING) {
        return USB_ERR_BUSY;
    }
    if (h->State == RDCU_EHCI_HS_STOPPED) {
        (void)HcRelease(Fdo);
    }
    UsbMemSet(&start, 0, sizeof(start));
    start.Version = RDCU_CONTRACT_VERSION;
    start.Size = sizeof(start);
    start.Id.Vendor = Fdo->PciId & 0xFFFFUL;
    start.Id.Device = Fdo->PciId >> 16;
    start.Id.Class = Fdo->PciClass;
    start.Id.Revision = Fdo->PciRev;
    if (Fdo->WinKind == RDCU_WINDOW_IO) {
        start.Windows[0].Kind = RDCU_WINDOW_IO;
        start.Windows[0].Port = Fdo->MmioTranslated.LowPart;
        start.Windows[0].Length = Fdo->MmioLen;
    } else {
        start.Windows[0].Kind = RDCU_WINDOW_MEMORY;
        start.Windows[0].Base = h->Window;
        start.Windows[0].Length = h->WindowLen;
    }
    RdcuEhciOsStartSettings(h);
    start.Settings = h->Settings;
    start.SettingCount = RDCU_SET_COUNT;
    start.SettingsVersion = RDCU_EHCI_SET_VERSION;
    step = RdcuEhciClockResolutionMs();
    if (step > 16) {
        UsbLog(LOG_ERR, "the tick is %u ms, above the 16 ms the core is stated for\n", step);
        step = 16;
    }
    start.ClockResolutionMs = step;
    start.TickMs = 10;
    start.FineRate = 0;
    /* The allocator zeroes whole blocks. Only the xHCI core reads the DMA
       zeroing grant, and this image starts UHCI, OHCI and EHCI. Without
       qualified segments, contract start polls can stall before sleeping. */
    start.Caps = RDCU_CAP_WORK_THREAD | RDCU_CAP_INTX_OWNED;
    start.PciCommand = Fdo->FirstCmd;
    start.PciCommandValid = Fdo->FirstCmdValid ? RDCU_TRUE : RDCU_FALSE;
    (void)InterlockedExchange((PLONG)&h->Cancel, RDCU_CANCEL_NONE);
    /* Start switches delivery on itself, after BEFORE_ENABLE. An explicit
       line request can poll only if there was no usable line grant. */
    Fdo->IntDxDropped = FALSE;
    start.IrqMode = RdcuEhciIrqStartMode(IntConnect(Fdo));
    if (Fdo->IntLineRequired && !NT_SUCCESS(Fdo->IntConnectFailure)) {
        return USB_ERR_IO;
    }
    for (;;) {
        UsbMemSet(&started, 0, sizeof(started));
        r = RdcuCtlStart(h->Ctl, &start, &started);
        if (r == RDCU_OK) {
            break;
        }
        /* RdcuSvcCtlStep routed no connectors to hand back. The gate
           excludes deferred runs, and a queued poll skips this controller
           after release. Discard any work request before releasing it. */
        HcClose(Fdo);
        (void)InterlockedExchange((PLONG)&h->WorkOwed, 0);
        RdcuCtlRelease(h->Ctl);
        h->State = RDCU_EHCI_HS_RELEASED;
        /* Polling can replace a failed interrupt line, but a retry would
           clear the cancellation of this controller's start. */
        if (Fdo->IntLineRequired || start.IrqMode != RDCU_IRQ_LINE ||
            r == RDCU_E_GONE || r == RDCU_E_CANCELLED || h->DmaKept ||
            h->Cancel == RDCU_CANCEL_GONE) {
            return RdcuEhciSeamStatus(r, h->DmaKept);
        }
        /* A power restart must keep polling after a failed line start. */
        UsbLog(LOG_ERR, "%02x:%02x.%u: start failed with the interrupt line (status %d); retrying polled\n",
               Fdo->PciBus, Fdo->PciDev, Fdo->PciFn, r);
        Fdo->IntLineRefused = TRUE;
        (void)InterlockedExchange((PLONG)&h->Cancel, RDCU_CANCEL_NONE);
        start.IrqMode = RDCU_IRQ_NONE;
    }
    if (start.IrqMode == RDCU_IRQ_LINE) {
        IntBaseline(Fdo);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        UsbLog(LOG_ERR, "%02x:%02x.%u: interrupt live\n", Fdo->PciBus, Fdo->PciDev, Fdo->PciFn);
#endif
    }
    h->State = RDCU_EHCI_HS_RUNNING;
    h->WorkPeriodMs = (started.WorkPeriodMs != 0) ? started.WorkPeriodMs : 100;
    h->WorkAt = RdcuSvcClockMs();
    (void)InterlockedExchange((PLONG)&h->WorkOwed, 1);
    return USB_OK;
}

/* BUSY and NOT_SUPPLIED leave the controller running so the power plan
   drops the line. GONE and FAILED can leave a stop owed. Cancel and
   drain work first and stop here so the plan can release the controller.
   A repeated stop has nothing more to halt, retire or detach.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static int HcSuspend(PRDCU_EHCI_EXT Fdo)
{
    struct RdcuHost *h = Fdo->Host;
    RDCU_STATUS r;

    if (h == NULL || h->State != RDCU_EHCI_HS_RUNNING) {
        return USB_ERR_BUSY;
    }
    RdcuEhciDoorEndHubRead(Fdo, NULL, STATUS_DEVICE_NOT_READY, FALSE);
    Fdo->IntPowerBusy = TRUE;
    r = RdcuCtlSuspend(h->Ctl);
    Fdo->IntPowerBusy = FALSE;
    if (r == RDCU_E_NOT_SUPPLIED) {
        return RDCU_EHCI_R_NOT_SUPPLIED;
    }
    if (r == RDCU_OK) {
        /* A silent span cannot count time when the core is asleep. */
        Fdo->IntStale.Looks = 0;
    } else if (r == RDCU_E_GONE || r == RDCU_E_FAILED) {
        RDCU_U32 notBefore = 0;

        RdcuSvcWaitCancel(h, r == RDCU_E_GONE ? RDCU_CANCEL_GONE : RDCU_CANCEL_STOPPING);
        while (RdcuCtlWork(h->Ctl, &notBefore) != RDCU_WORK_IDLE) {
        }
        (void)HcStopCore(Fdo, (BOOLEAN)(r == RDCU_E_GONE));
        HcClose(Fdo);
        h->State = RDCU_EHCI_HS_STOPPED;
    }
    return RdcuEhciSeamStatus(r, h->DmaKept);
}

/* LOST, GONE and FAILED leave the core stopped. A bad header on a
   function treated as present needs a mask report if the core answers
   GONE, since GONE skips the final mask check.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static int HcResume(PRDCU_EHCI_EXT Fdo, BOOLEAN BadHeader)
{
    struct RdcuHost *h = Fdo->Host;
    RDCU_STATUS r;

    if (h == NULL || h->State != RDCU_EHCI_HS_RUNNING) {
        return USB_ERR_BUSY;
    }
    /* WakeHandle checked PCI. Let the core decide which causes to claim
       as its register window reopens inside resume. */
    if (Fdo->IntDxDropped && Fdo->Interrupt != NULL) {
        (void)InterlockedExchange((PLONG)&Fdo->IntArmed, 1);
    }
    Fdo->IntPowerBusy = TRUE;
    r = RdcuCtlResume(h->Ctl);
    Fdo->IntPowerBusy = FALSE;
    if (r == RDCU_OK && Fdo->HcType == RDCU_EHCI_HC_EHCI && Fdo->Interrupt != NULL) {
        IntBaseline(Fdo);
    }
    if (r == RDCU_E_LOST || r == RDCU_E_GONE || r == RDCU_E_FAILED) {
        if (r != RDCU_E_GONE) {
            IntFinalMask(Fdo);
        } else if (BadHeader) {
            UsbLog(LOG_ERR, "%s at %02x:%02x.%u: resume: %s and the interrupt mask is not proven\n",
                   TypeName(Fdo->HcType), Fdo->PciBus, Fdo->PciDev, Fdo->PciFn,
                   Fdo->PciKnown ? "the PCI function still answers" : "the PCI location is unknown");
        }
        HcClose(Fdo);
        h->State = RDCU_EHCI_HS_STOPPED;
    }
    return RdcuEhciSeamStatus(r, h->DmaKept);
}

/* The controller given back to its firmware (rdc-usb-core record 0043,
   RdcuCtlBiosReturn, after the release; design record 0015, section 5.3.1)
   where Point allows it (RdcuEhciHandBackHc, questions 590 and 591; an
   EHCI by its companions, a UHCI or an OHCI by the point alone, design
   record 0052, section 5.8; question 1212), after its stop and before its
   removal. The outcome is logged; the path goes on whatever it answers
   (question 592). The reset stalls for at most 250 ms and each PCI PDO
   write has a 100 ms pending wait budget (record 0112). IRQL:
   PASSIVE_LEVEL; CoreMutex held; the interrupt disconnected. */
static void HandBack(PRDCU_EHCI_EXT Fdo, int Point, BOOLEAN Gone, const char *What)
{
    RDCU_U32 outcome = 0;
    RDCU_STATUS r;

    if (Fdo->Host == NULL) {
        return;
    }
    if (!RdcuEhciHandBackHc(Point, Gone, Fdo->HcType, Fdo->HcsParams)) {
        UsbLog(LOG_INFO, "%02x:%02x.%u: no hand-back to the firmware %s (%s, HCSPARAMS %08x)\n", Fdo->PciBus,
               Fdo->PciDev, Fdo->PciFn, What, Gone ? "stopped as gone" : "companions present", Fdo->HcsParams);
        return;
    }
    (void)HcStop(Fdo, FALSE);
    (void)HcRelease(Fdo);
    r = RdcuCtlBiosReturn(Fdo->Host->Ctl, &outcome);
    UsbLog(LOG_INFO, "%02x:%02x.%u: hand-back to the firmware %s answered %d (outcome %u)\n", Fdo->PciBus,
           Fdo->PciDev, Fdo->PciFn, What, (int)r, outcome);
}

/* The root hub's port count the door answers (rdcu_ehci_door.c), read by
   the host from the controller's own register at the start, since the
   contract states none (question 1354): an EHCI's N_PORTS (HCSPARAMS bits
   3:0; EHCI 1.0, section 2.2.3), an OHCI's NDP (HcRhDescriptorA bits 7:0,
   at 48h; OHCI 1.0a, section 7.4.1), a UHCI's two (UHCI 1.1, section 2.1).
   HCSPARAMS is the one Fdo->HcsParams keeps for the hand-back's rule.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static ULONG RootPorts(PRDCU_EHCI_EXT Fdo)
{
    struct RdcuHost *h = Fdo->Host;
    ULONG v;

    if (Fdo->HcType == RDCU_EHCI_HC_UHCI) {
        return 2;
    }
    if (h->Window == NULL) {
        return 0;
    }
    if (Fdo->HcType == RDCU_EHCI_HC_EHCI) {
        v = Fdo->HcsParams & 0x0FUL;
    } else {
        v = RdcuSvcRegRead32(h->Window, 0x48) & 0xFFUL;
    }
    return (v == 0x0FUL && Fdo->HcsParams == 0xFFFFFFFFUL) ? 0 : v;
}

/* The FDO's picked register window, raw, for the start-failure record.
   IRQL: any; the caller holds what guards the FDO's fields. */
static const RDCU_EHCI_RES *ExtWindow(PRDCU_EHCI_EXT Fdo, RDCU_EHCI_RES *R)
{
    R->Kind = (RDCU_EHCI_U8)Fdo->WinKind;
    R->Low = Fdo->MmioRaw;
    R->High = 0;
    R->Length = Fdo->MmioLen;
    return R;
}

/* IRQL: PASSIVE_LEVEL; CoreMutex held. */
static RDCU_EHCI_U32 WindowRead(void *Window, RDCU_EHCI_U32 Offset)
{
    return RdcuSvcRegRead32(Window, Offset);
}

/* The assigned PCI BAR can match a range decoded as RAM (record 0052,
   section 5.8). Check it before the core can write to it.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static int WindowProbe(ULONG Type, ULONG PciId, PVOID Window, ULONG Length, ULONG *Report)
{
    return RdcuEhciProbeWindow(Type, PciId, Window, Length, WindowRead, Report);
}

/* The controller of a started FDO made and started, in the order of record
   0041, section 8: its row already joined, so that its port window is
   reachable. The function is found by its window's address and kind, and
   the FDO takes its type (design record 0052, section 5.8); a type
   RdcUsbDisableControllers names is left alone, as the seam's discovery
   left it (rdc-usb-core record 0056, section 6.2). The host's state is
   made, the memory window mapped, the core's state made for the
   controller's identity (RdcuCtlCreate: the AMD-8111's EHCI refused there,
   as the seam's discovery refused it), and the start made. On failure,
   keep the record and destroy any state before the caller can withdraw
   the owned row. The firmware hand-back still precedes the destroy
   (section 5.3.1). HCSPARAMS is read once here, after the window is
   mapped, for an EHCI's hand-back rule and its port count alone: at that
   offset an OHCI has its HcControl. IRQL: PASSIVE_LEVEL; CoreMutex held. */
static BOOLEAN CoreAdd(PRDCU_EHCI_EXT Fdo)
{
    RDCU_EHCI_RES win;
    UCHAR hdr[0x40];
    struct RdcuHost *h;
    RDCU_PCI_ID id;
    UCHAR bus, dev, fn;
    ULONG type;
    RDCU_STATUS rs;
    ULONG probe;
    ULONG failStep = RDCU_SFR_STEP_CAPS;
    BOOLEAN gone;
    int r;

    Fdo->Host = NULL;
    Fdo->IntLineRefused = FALSE;
    Fdo->HcsParams = 0xFFFFFFFFUL;
    Fdo->PciKnown = FALSE;
    Fdo->HcType = RdcuEhciWindowType(Fdo->WinKind);
    if (!RdcuEhciLocate(Fdo->MmioRaw, Fdo->WinKind, &bus, &dev, &fn, &type)) {
        UsbLog(LOG_ERR, "no UHCI, OHCI or EHCI function has its registers at %08x (%s)\n", Fdo->MmioRaw,
               Fdo->WinKind == RDCU_WINDOW_IO ? "ports" : "memory");
        RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_OTHER, (ULONG)STATUS_NO_SUCH_DEVICE, RDCU_SFR_AT_PCI, ExtWindow(Fdo, &win));
        return FALSE;
    }
    Fdo->HcType = type;
    Fdo->IrqPreference = RdcuEhciOsIrqPreference(type);
    Fdo->IntLineRequired = RdcuEhciOsSetting("RdcUsbInterruptMode", 0) == 1;
    Fdo->PciKnown = TRUE;
    Fdo->PciBus = bus;
    Fdo->PciDev = dev;
    Fdo->PciFn = fn;
    if (RdcuEhciCfgHeader(bus, dev, fn, hdr, sizeof(hdr)) < sizeof(hdr)) {
        UsbLog(LOG_ERR, "%02x:%02x.%u: its configuration header not read\n", bus, dev, fn);
        RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_OTHER, (ULONG)STATUS_NO_SUCH_DEVICE, RDCU_SFR_AT_PCI, ExtWindow(Fdo, &win));
        return FALSE;
    }
    if (RdcuEhciTypeDisabled(type, RdcuEhciOsSetting("RdcUsbDisableControllers", 0))) {
        UsbLog(LOG_INFO, "%02x:%02x.%u: a %s left alone (RdcUsbDisableControllers)\n", bus, dev, fn, TypeName(type));
        /* A failure from an earlier start would trigger collection at login. */
        RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_NONE, (ULONG)STATUS_SUCCESS, 0, NULL);
        return TRUE;
    }
    Fdo->PciId = (ULONG)hdr[0] | ((ULONG)hdr[1] << 8) | ((ULONG)hdr[2] << 16) | ((ULONG)hdr[3] << 24);
    Fdo->PciRev = hdr[8];
    Fdo->PciClass = ((ULONG)hdr[0x0B] << 16) | ((ULONG)hdr[0x0A] << 8) | hdr[0x09];
    if (!Fdo->FirstCmdValid) {
        /* the Command register as the host first read it, before any
           write of its own, the same at every start (rdcuhost.h,
           RDCU_START.PciCommand) */
        Fdo->FirstCmd = (ULONG)hdr[4] | ((ULONG)hdr[5] << 8);
        Fdo->FirstCmdValid = TRUE;
    }
    h = (struct RdcuHost *)ExAllocatePoolWithTag(NonPagedPool, sizeof(*h), RDCU_EHCI_TAG);
    if (h == NULL) {
        UsbLog(LOG_ERR, "%02x:%02x.%u: no memory for its state\n", bus, dev, fn);
        RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_OTHER, (ULONG)STATUS_INSUFFICIENT_RESOURCES, RDCU_SFR_AT_STATE,
                              ExtWindow(Fdo, &win));
        return FALSE;
    }
    RtlZeroMemory(h, sizeof(*h));
    KeInitializeSpinLock(&h->Lock);
    h->Fdo = Fdo;
    h->Number = Fdo->Slot - 1;
    h->Bus = bus;
    h->Dev = dev;
    h->Fn = fn;
    h->State = RDCU_EHCI_HS_CREATED;
    if (Fdo->WinKind == RDCU_WINDOW_MEMORY) {
        NTSTATUS mapped = RdcuMapWindow(Fdo->MmioTranslated, Fdo->MmioLen, &h->Window);

        h->WindowLen = Fdo->MmioLen;
        if (!NT_SUCCESS(mapped)) {
            UsbLog(LOG_ERR, "%02x:%02x.%u: its registers at %08x (translated %08x%08x) not mapped\n", bus, dev, fn,
                   Fdo->MmioRaw, (ULONG)Fdo->MmioTranslated.HighPart, Fdo->MmioTranslated.LowPart);
            ExFreePool(h);
            (void)ExtWindow(Fdo, &win);
            if (mapped == STATUS_DEVICE_CONFIGURATION_ERROR) {
                win.Low = Fdo->MmioTranslated.LowPart;
                win.High = (ULONG)Fdo->MmioTranslated.HighPart;
            }
            RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_MAP, (ULONG)mapped,
                                  mapped == STATUS_DEVICE_CONFIGURATION_ERROR ? RDCU_SFR_AT_BAR_HIGH : 0, &win);
            return FALSE;
        }
        if (!WindowProbe(type, Fdo->PciId, h->Window, h->WindowLen, &probe)) {
            const char *probeType = type == RDCU_EHCI_HC_OHCI ? "OHCI" : "EHCI";

            UsbLog(LOG_ERR, "%02x:%02x.%u: its registers at %08x do not answer as %s registers (%08x); "
                   "not written, not started: the range may be another device's or system memory\n", bus, dev, fn, Fdo->MmioRaw,
                   probeType, probe);
            MmUnmapIoSpace(h->Window, h->WindowLen);
            ExFreePool(h);
            RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_WINDOW, (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR, probe,
                                  ExtWindow(Fdo, &win));
            return FALSE;
        }
    }
    id.Vendor = Fdo->PciId & 0xFFFFUL;
    id.Device = Fdo->PciId >> 16;
    id.Class = Fdo->PciClass;
    id.Revision = Fdo->PciRev;
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    if (RdcuEhciOsQemuCoreFail() != 0) {
        failStep = RDCU_SFR_STEP_CONTROLLER;
        rs = RDCU_E_FAILED;
    } else
#endif
    {
        rs = RdcuCtlCreate(h, &id, &h->Ctl);
    }
    if (rs != RDCU_OK) {
        UsbLog(LOG_ERR, "%02x:%02x.%u (%04x:%04x): not taken by the core (%d)\n", bus, dev, fn, id.Vendor, id.Device,
               (int)rs);
        if (h->Window != NULL) {
            MmUnmapIoSpace(h->Window, h->WindowLen);
        }
        ExFreePool(h);
        RdcuEhciOsStartRecord(Fdo, failStep, (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR, (ULONG)rs,
                              ExtWindow(Fdo, &win));
        return FALSE;
    }
    Fdo->Host = h;
    if (type == RDCU_EHCI_HC_EHCI && h->Window != NULL) {
        Fdo->HcsParams = RdcuSvcRegRead32(h->Window, 4);
    }
    h->Ports = RootPorts(Fdo);
    r = HcStart(Fdo);
    if (r == USB_OK) {
        UsbLog(LOG_INFO, "%02x:%02x.%u (%04x:%04x): started, %u ports\n", bus, dev, fn, id.Vendor, id.Device,
               h->Ports);
        RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_NONE, (ULONG)STATUS_SUCCESS, 0, NULL);
        return TRUE;
    }
    /* Release clears the cancel word. Firmware return could then reset
       a still-responsive controller whose start reported it gone. */
    gone = (BOOLEAN)(r == USB_ERR_NODEV);
    if (Fdo->IntLineRequired && !NT_SUCCESS(Fdo->IntConnectFailure)) {
        RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_CONNECT, (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR,
                              (ULONG)Fdo->IntConnectFailure, ExtWindow(Fdo, &win));
    } else {
        UsbLog(LOG_ERR, "the controller at %08x was not started by the core (%d)\n", Fdo->MmioRaw, r);
        HandBack(Fdo, RDCU_EHCI_HB_START_FAILED, gone, "after a failed start");
        RdcuEhciOsStartRecord(Fdo, RDCU_SFR_STEP_CONTROLLER, (ULONG)STATUS_DEVICE_CONFIGURATION_ERROR, (ULONG)r,
                              ExtWindow(Fdo, &win));
    }
    CoreRemove(Fdo, gone, RDCU_EHCI_HB_START_FAILED);
    return FALSE;
}

/* Stop, release and destroy the stopping FDO's controller, in the
   order of record 0041, section 8: the stop (with Gone for a controller no
   longer on the bus, which the core then does not touch and keeps), the
   interrupt disconnected and waited out before close (HcStop), the
   release, the destroy, and only then the register
   window unmapped. A controller whose memory is kept keeps its host state
   and its window mapped for the run, since the core's state, kept with it,
   names them. Its row stays reachable until all of this is done, so that
   the fence reaches the real function (question 189's condition). Point is
   the path (RDCU_EHCI_HB_REMOVE, RDCU_EHCI_HB_STOP or
   RDCU_EHCI_HB_SURPRISE): at the remove of a present controller with no
   companions it is given back to its firmware between the release and the
   destroy (section 5.3.1). IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void CoreRemove(PRDCU_EHCI_EXT Fdo, BOOLEAN Gone, int Point)
{
    struct RdcuHost *h = Fdo->Host;

    if (h == NULL) {
        return;
    }
    /* the core's ordinary stop reaches the registers, so a function not
       in D0 is stopped as gone (rdc-usb-core record 0042, section 4;
       question 415) */
    if (!Gone && RdcuEhciStopGone(Gone, Fdo->DState)) {
        UsbLog(LOG_INFO, "controller stop from D%u: as gone, no register reached\n", Fdo->DState - 1);
        Gone = TRUE;
    }
    CoreKeepIf(Fdo, "its stop", HcStop(Fdo, Gone));
    CoreKeepIf(Fdo, "its release", HcRelease(Fdo));
    if (Point == RDCU_EHCI_HB_REMOVE) {
        HandBack(Fdo, Point, Gone, "at the remove");
    }
    Fdo->Host = NULL;
    RdcuCtlDestroy(h->Ctl);
    RdcuEhciOsWindowClose(h, FALSE);
    if (h->DmaKept) {
        /* kept for the run, with the core's state that names it */
        return;
    }
    if (h->Window != NULL) {
        MmUnmapIoSpace(h->Window, h->WindowLen);
    }
    ExFreePool(h);
}

/* ------------------------------------------------------------------ */
/* The worker thread                                                    */
/* ------------------------------------------------------------------ */

#if defined(RDCU_EHCI_FLAVOUR_QEMU)
/* The qemu flavour's watch of the worker (roadmap question 580, its first
   step; docs/testing/issue-0016-0020-dpc-watch.md): a timer's DPC, which
   arms its timer again at each run, reads how long ago the worker last woke from its wait and last ended a
   pass, and logs when either is more than 5 s, at most every 5 s. Its own
   count of runs and the gap between its runs are logged with it, so that
   successive lines show the DPC itself still runs: a tick count that
   advances does not. It changes nothing the worker or the device layer
   does. The stamps are OsTimeMs's; each is one aligned ULONG written by
   the worker alone and read by the DPC, so no lock is taken. */
#define WATCH_PERIOD_MS 1000
#define WATCH_STALL_MS  5000

static KTIMER WatchTimer;
static KDPC WatchDpc;
static BOOLEAN WatchArmed;
static KEVENT WatchEnded;               /* set by the run that saw WatchClosing */
static volatile LONG WatchClosing;
static volatile ULONG WatchWakeMs;      /* the worker's wait last returned */
static volatile ULONG WatchPasses;      /* the worker's passes */
static ULONG WatchRuns;                 /* the DPC's runs */
static ULONG WatchLastRunMs;
static ULONG WatchLastLogMs;

/* IRQL: <= DISPATCH_LEVEL; no lock held. */
static void WatchArm(void)
{
    LARGE_INTEGER due;

    due.QuadPart = -(LONGLONG)WATCH_PERIOD_MS * 10000;
    (void)KeSetTimer(&WatchTimer, due, &WatchDpc);
}

/* The timer's DPC. IRQL: DISPATCH_LEVEL; no lock held (OsTimeMs and
   UsbLog take only their own spin locks). */
static VOID NTAPI WatchDpcRoutine(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    ULONG now;
    ULONG gap;
    ULONG wake;
    ULONG pass;
    ULONG wakeAt;
    ULONG passAt;

    (void)Dpc;
    (void)Context;
    (void)Arg1;
    (void)Arg2;
    if (WatchClosing != 0) {
        /* the last run: the timer is not armed again (WatchStop) */
        (void)KeSetEvent(&WatchEnded, 0, FALSE);
        return;
    }
    /* The worker's stamps are read before the clock, so that on more than
       one processor a stamp written after the clock was read cannot be
       newer than it and wrap an age. */
    wakeAt = WatchWakeMs;
    passAt = WorkerPassMs;
    now = OsTimeMs();
    WatchRuns++;
    gap = (WatchRuns == 1) ? 0 : now - WatchLastRunMs;
    WatchLastRunMs = now;
    wake = now - wakeAt;
    pass = now - passAt;
    if (WatchRuns == 1) {
        UsbLog(LOG_ERR, "watch: the timer's DPC runs, every %u ms\n", (ULONG)WATCH_PERIOD_MS);
    }
    if (WatchRuns % 10 == 0) {
        PollLogCounts();
    }
    if (gap > 2 * WATCH_PERIOD_MS) {
        UsbLog(LOG_ERR, "watch: dpc run %u came %u ms after the one before\n", WatchRuns, gap);
    }
    if ((wake > WATCH_STALL_MS || pass > WATCH_STALL_MS) && now - WatchLastLogMs >= WATCH_STALL_MS) {
        WatchLastLogMs = now;
        UsbLog(LOG_ERR, "watch: dpc run %u at %u ms: the worker's last wake %u ms ago, its last pass %u ms ago (pass %u)\n",
               WatchRuns, now, wake, pass, WatchPasses);
        {
            KIRQL irql;
            int held;

            /* the gate's state read under its lock: a NULL owner is also a
               gate a DPC holds */
            KeAcquireSpinLock(&CoreGate, &irql);
            held = CoreState.Held;
            KeReleaseSpinLock(&CoreGate, irql);
            PollLogCounts();
            UsbLog(LOG_ERR, "watch: the gate %s now, owner thread %p\n", held ? "held" : "free",
                   (PVOID)CoreOwner);
        }
    }
    WatchArm();
}

/* Armed at DriverEntry after the timer's poll (PollStart), which has
   kept the image loaded on 2000 and XP and stamped the worker's last pass.
   IRQL: PASSIVE_LEVEL; no lock held. */
static void WatchStart(void)
{
    WatchWakeMs = OsTimeMs();
    KeInitializeEvent(&WatchEnded, NotificationEvent, FALSE);
    KeInitializeTimer(&WatchTimer);
    KeInitializeDpc(&WatchDpc, WatchDpcRoutine, NULL);
    WatchArmed = TRUE;
    WatchArm();
}

/* At the unload, which comes on 98 SE and ME alone (WatchStart): the DPC
   told to end, and the run that saw it waited for. That run does not arm
   the timer, and no other is armed or queued, since each run arms the next:
   it is the last. These systems run one processor, and the last run sets
   the event at DISPATCH_LEVEL, where no thread runs until the DPC has
   returned to the system; so once the wait here has ended, no DPC of the
   image is queued or running. It waits without a timeout for that last
   run. IRQL: PASSIVE_LEVEL; no lock held. */
static void WatchStop(void)
{
    if (!WatchArmed) {
        return;
    }
    WatchArmed = FALSE;
    (void)InterlockedExchange((PLONG)&WatchClosing, 1);
    (void)KeWaitForSingleObject(&WatchEnded, Executive, KernelMode, FALSE, NULL);
    UsbLog(LOG_INFO, "watch: ended after %u dpc runs\n", WatchRuns);
}
#endif

/* The worker's end on 98 SE and ME, where a wait on the thread, by its
   handle or its object, faults Windows (issue 0023: the fault came in the
   wait the unload made after it had told the worker to end; that the
   thread had ended by then was not read; src/wdm/rdcu_hcd_ctl.c,
   HcdThreadEnd9x, whose method this is), so the unload waits on an event
   instead. The event has to be the thread's last
   contact with the image: the thread builds the frames of its two last
   calls on its own stack and jumps to the first, and KeSetEvent returns
   straight into PsTerminateSystemThread (which does not return). Both
   entries are read from the import table before the jump, the image's last
   instruction. IRQL: PASSIVE_LEVEL, the worker; no lock held. */
static VOID WorkerEnd9x(VOID)
{
    PKEVENT ev = &WorkerExited;
    ULONG aSignal = (ULONG)KeSetEvent;
    ULONG aEnd = (ULONG)PsTerminateSystemThread;

    __asm {
        push 0                  /* the end: STATUS_SUCCESS */
        push 0                  /* the end: its return slot */
        push 0                  /* KeSetEvent: Wait, FALSE */
        push 0                  /* KeSetEvent: Increment */
        push ev                 /* KeSetEvent: Event */
        push aEnd               /* KeSetEvent returns into the end */
        mov eax, aSignal
        jmp eax
    }
}

#define WORKER_PERIOD_MS 10

/* Worker kicks may wake the event while PnP is still deferring starts.
   Keep waiting for the rest of the interval unless unload has begun.
   IRQL: PASSIVE_LEVEL; no lock held. */
static void QuietWorkerWait(ULONG PeriodMs)
{
    ULONG start = OsTimeMs();
    ULONG elapsed = 0;

    do {
        LARGE_INTEGER due;
        NTSTATUS wait;

        due.QuadPart = -(LONGLONG)((PeriodMs - elapsed) * 10000UL);
        wait = KeWaitForSingleObject(&RdcuEhciWorkerEvent, Executive, KernelMode, FALSE, &due);
        if (Stopping || wait == STATUS_TIMEOUT) {
            return;
        }
        /* NTKERN can return an unsatisfied wait immediately. */
        if (wait != STATUS_SUCCESS) {
            (void)KeDelayExecutionThread(KernelMode, FALSE, &due);
            return;
        }
        elapsed = OsTimeMs() - start;
    } while (elapsed < PeriodMs);
}

/* After quiet deferral, every running controller's deferred entry every 10 ms
   and on a kick, and its work entry, its
   ports and hubs, every 100 ms or when it is woken (RdcuEhciPollAll,
   WorkAll; question 1352); then the device layer's: usbdi.c's service
   (cancelled requests, buffers, requests waiting, the functions to give
   Windows) and the tree's pass (record 0016, section 7). It ends when the
   unload sets Stopping and wakes it. IRQL: PASSIVE_LEVEL; takes CoreMutex
   for each pass. */
static VOID NTAPI WorkerThread(PVOID Context)
{
    LARGE_INTEGER t;
    BOOLEAN live = FALSE;

    (void)Context;
    for (;;) {
        NTSTATUS wait = STATUS_SUCCESS;

        if (QuietDeferral != 0) {
            ULONG period;

            VmmInitState = RdcuEhciOsInitState();
            period = RdcuEhciQuietPace(RdcuEhciTakeOverWait(1, VmmInitState, 0), WORKER_PERIOD_MS);
            if (period != WORKER_PERIOD_MS) {
                QuietWorkerWait(period);
                if (Stopping) {
                    break;
                }
                continue;
            }
            (void)InterlockedExchange((PLONG)&QuietDeferral, 0);
        }
        t.QuadPart = -(LONGLONG)WORKER_PERIOD_MS * 10000;
        if (!live) {
            wait = KeWaitForSingleObject(&RdcuEhciWorkerEvent, Executive, KernelMode, FALSE, &t);
        }
        /* A pass can signal its own event. With an eligible handler leave
           the gate free for DPCs for a slice even if another pass is owed.
           NTKERN can also return an unsatisfied wait immediately. */
        if (live || (wait != STATUS_SUCCESS && wait != STATUS_TIMEOUT)) {
            (void)KeDelayExecutionThread(KernelMode, FALSE, &t);
        }
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        WatchWakeMs = OsTimeMs();
#endif
        if (Stopping) {
            break;
        }
        if (!CoreEnter(CorePass)) {
            continue;
        }
        TakeOverStarts();
        RdcuEhciPollAll();
        (void)IntWatchAll();
        WorkAll();
        (void)UsbdiService();
        RdcuEhciTreeService();
        {
            ULONG i;

            /* the user-mode door's timeouts and queued hub requests, per
               started controller (design record 0020, sections 6.3 and
               6.4) */
            for (i = 0; i < RDCU_EHCI_HC_MAX; i++) {
                if (Fdos[i] != NULL) {
                    RdcuEhciDoorService(Fdos[i]);
                }
            }
        }
        live = IntWatchAll();
        CoreLeave();
        WorkerPassMs = OsTimeMs();
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        WatchPasses++;
#endif
    }
    if (!OnNt) {
        WorkerEnd9x();
    }
    PsTerminateSystemThread(STATUS_SUCCESS);
}

/* ------------------------------------------------------------------ */
/* The root hub's PDO                                                   */
/* ------------------------------------------------------------------ */

/* Made once per controller at its first start: "\Device\RDCUEHRH" and a
   serial, since PDOs are named on NT and FILE_AUTOGENERATED_DEVICE_NAME is
   no Windows 98 promise (as rdcuxhci.sys names its own, src/wdm/rdcu_hcd_rh.c).
   IRQL: PASSIVE_LEVEL; no lock held or CoreMutex held. */
static void RootHubCreate(PRDCU_EHCI_EXT Fdo)
{
    static const WCHAR prefix[] = L"\\Device\\RDCUEHRH";
    WCHAR buf[40];
    UNICODE_STRING name;
    PDEVICE_OBJECT pdo;
    PRDCU_EHCI_EXT ext;
    ULONG n = 0;
    ULONG serial;
    NTSTATUS st;

    if (Fdo->RootHub != NULL) {
        return;
    }
    serial = (ULONG)InterlockedIncrement(&RootHubSerial);
    while (prefix[n] != 0) {
        buf[n] = prefix[n];
        n++;
    }
    AppendDecimal(buf, &n, serial);
    RtlInitUnicodeString(&name, buf);
    st = IoCreateDevice(RdcuEhciDriver, sizeof(RDCU_EHCI_EXT), &name, FILE_DEVICE_BUS_EXTENDER, 0, FALSE, &pdo);
    if (!NT_SUCCESS(st)) {
        UsbLog(LOG_ERR, "the root hub's device could not be made (%x)\n", st);
        return;
    }
    ext = (PRDCU_EHCI_EXT)pdo->DeviceExtension;
    ext->Kind = RDCU_EHCI_KIND_RH_PDO;
    ext->Self = pdo;
    ext->Controller = Fdo;
    ext->Number = serial;
    /* its ids and name by its controller's type, kept for its life, the
       controller's start having found it (design record 0052, section
       5.6) */
    ext->HcType = Fdo->HcType;
    pdo->Flags |= DO_POWER_PAGABLE;
    pdo->Flags &= ~DO_DEVICE_INITIALIZING;
    Fdo->RootHub = pdo;
}

/* The controller's remove: its root hub's PDO deleted when PnP has removed
   it or never saw it, and on 2000 and XP when it never started and was not
   surprise-removed, a devnode Windows 2000 sent no remove of its own (issue
   0029; design record 0015, section 5.3.2; RdcuEhciRootHubDropDeletes);
   else orphaned, to delete itself at its own remove. IRQL: PASSIVE_LEVEL;
   no lock held. */
static void RootHubDrop(PRDCU_EHCI_EXT Fdo)
{
    PDEVICE_OBJECT pdo = Fdo->RootHub;
    PRDCU_EHCI_EXT ext;

    if (pdo == NULL) {
        return;
    }
    Fdo->RootHub = NULL;
    ext = (PRDCU_EHCI_EXT)pdo->DeviceExtension;
    /* under the core's mutex, where the door's walk from a hub's FDO to
       its controller reads it (design record 0020, section 6.3) */
    RdcuEhciCoreEnterRundown();
    ext->Controller = NULL;
    CoreLeave();
    if (RdcuEhciRootHubDropDeletes(ext->Reported, ext->RemoveReceived, ext->EverStarted,
                                   ext->SurpriseReceived, OnNt)) {
        /* A root hub that never got an FDO has had no remove that drops its
           children (RootHubFdoPnp): the worker's next pass would hand this
           deleted PDO to IoInvalidateDeviceRelations (issue 0135) */
        RdcuEhciTreeDropChildren(pdo);
        ext->Deleted = TRUE;
        IoDeleteDevice(pdo);
    }
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS RootHubCapabilities(PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PDEVICE_CAPABILITIES caps = stack->Parameters.DeviceCapabilities.Capabilities;
    ULONG i;

    /* A caller that sets neither Version nor Size still passes a whole
       structure (Windows 98 SE's hidclass.sys, as rdcu_hcd_rh.c records);
       only one that states a size too short is refused. */
    if (!(caps->Version == 0 && caps->Size == 0) &&
        (caps->Version < 1 || caps->Size < FIELD_OFFSET(DEVICE_CAPABILITIES, D1Latency))) {
        return Complete(Irp, STATUS_UNSUCCESSFUL, 0);
    }
    caps->DeviceD1 = FALSE;
    caps->DeviceD2 = FALSE;
    caps->LockSupported = FALSE;
    caps->EjectSupported = FALSE;
    caps->Removable = FALSE;
    caps->DockDevice = FALSE;
    caps->UniqueID = FALSE;
    caps->SilentInstall = FALSE;
    caps->RawDeviceOK = FALSE;
    caps->SurpriseRemovalOK = FALSE;
    caps->Address = 0;
    caps->UINumber = 0;
    caps->DeviceState[PowerSystemWorking] = PowerDeviceD0;
    for (i = PowerSystemSleeping1; i < PowerSystemMaximum; i++) {
        caps->DeviceState[i] = PowerDeviceD3;
    }
    caps->SystemWake = PowerSystemUnspecified;
    caps->DeviceWake = PowerDeviceUnspecified;
    return Complete(Irp, STATUS_SUCCESS, 0);
}

/* The root hub's PDO: its id has no compatible id, so only this driver's
   INF binds it, never the system's hub driver (record 0015, section 4).
   IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS RootHubPdoPnp(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PWCHAR text;

    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
        Ext->RemoveReceived = FALSE;
        Ext->SurpriseReceived = FALSE;
        Ext->EverStarted = TRUE;
        return Complete(Irp, STATUS_SUCCESS, 0);

    case IRP_MN_SURPRISE_REMOVAL:
        /* its remove may come after its controller's (issue 0029) */
        Ext->SurpriseReceived = TRUE;
        return Complete(Irp, STATUS_SUCCESS, 0);

    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
    case IRP_MN_STOP_DEVICE:
        return Complete(Irp, STATUS_SUCCESS, 0);

    case IRP_MN_REMOVE_DEVICE:
        if (Ext->Deleted) {
            /* deleted already at its controller's remove (issue 0029): the
               request answered, the PDO deleted no second time and its
               extension not touched after */
            return Complete(Irp, STATUS_SUCCESS, 0);
        }
        Ext->RemoveReceived = TRUE;
        if (Ext->Controller == NULL) {
            /* orphaned by its controller's remove: deleted now, its device
               object taken before the request is completed */
            PDEVICE_OBJECT self = Ext->Self;

            Ext->Deleted = TRUE;
            Complete(Irp, STATUS_SUCCESS, 0);
            IoDeleteDevice(self);
            return STATUS_SUCCESS;
        }
        return Complete(Irp, STATUS_SUCCESS, 0);

    case IRP_MN_QUERY_ID:
        switch (stack->Parameters.QueryId.IdType) {
        case BusQueryDeviceID:
        case BusQueryHardwareIDs:
            text = CopyIdA(RdcuEhciRootHubId(Ext->HcType));
            break;
        case BusQueryInstanceID:
            text = CopyId(L"0");
            break;
        default:
            return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
        }
        if (text == NULL) {
            return Complete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
        }
        return Complete(Irp, STATUS_SUCCESS, (ULONG_PTR)text);

    case IRP_MN_QUERY_DEVICE_TEXT:
        if (stack->Parameters.QueryDeviceText.DeviceTextType == DeviceTextDescription) {
            text = CopyIdA(RdcuEhciRootHubText(Ext->HcType));
            if (text == NULL) {
                return Complete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
            }
            return Complete(Irp, STATUS_SUCCESS, (ULONG_PTR)text);
        }
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);

    case IRP_MN_QUERY_CAPABILITIES:
        return RootHubCapabilities(Irp);

    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (stack->Parameters.QueryDeviceRelations.Type == TargetDeviceRelation) {
            PDEVICE_RELATIONS rel = (PDEVICE_RELATIONS)ExAllocatePoolWithTag(NonPagedPool, sizeof(DEVICE_RELATIONS), RDCU_EHCI_TAG);

            if (rel == NULL) {
                return Complete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
            }
            rel->Count = 1;
            rel->Objects[0] = Ext->Self;
            ObReferenceObject(Ext->Self);
            return Complete(Irp, STATUS_SUCCESS, (ULONG_PTR)rel);
        }
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);

    default:
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
}

/* IRQL: PASSIVE_LEVEL (DO_POWER_PAGABLE); no lock held. */
static NTSTATUS RootHubPdoPower(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS st = Irp->IoStatus.Status;

    if (stack->MinorFunction == IRP_MN_SET_POWER) {
        if (stack->Parameters.Power.Type == DevicePowerState) {
            (void)PoSetPowerState(Ext->Self, DevicePowerState, stack->Parameters.Power.State);
        }
        st = STATUS_SUCCESS;
    } else if (stack->MinorFunction == IRP_MN_QUERY_POWER) {
        st = STATUS_SUCCESS;
    } else if (stack->MinorFunction == IRP_MN_WAIT_WAKE) {
        st = STATUS_NOT_SUPPORTED;
    }
    PoStartNextPowerIrp(Irp);
    return Complete(Irp, st, Irp->IoStatus.Information);
}

/* ------------------------------------------------------------------ */
/* The controller FDO's power (design record 0015, section 5.4)          */
/* ------------------------------------------------------------------ */

/* rdcu_ehci_pure.h's power values are the kit's and the core's. */
OS_ASSERT(EhciPowerS0, RDCU_EHCI_S_WORKING == PowerSystemWorking);
OS_ASSERT(EhciPowerS1, RDCU_EHCI_S_SLEEP1 == PowerSystemSleeping1);
OS_ASSERT(EhciPowerS3, RDCU_EHCI_S_SLEEP3 == PowerSystemSleeping3);
OS_ASSERT(EhciPowerS4, RDCU_EHCI_S_HIBERNATE == PowerSystemHibernate);
OS_ASSERT(EhciPowerS5, RDCU_EHCI_S_SHUTDOWN == PowerSystemShutdown);
OS_ASSERT(EhciPowerSMax, RDCU_EHCI_S_MAX == PowerSystemMaximum);
OS_ASSERT(EhciPowerD0, RDCU_EHCI_D0 == PowerDeviceD0);
OS_ASSERT(EhciPowerD1, RDCU_EHCI_D1 == PowerDeviceD1);
OS_ASSERT(EhciPowerD2, RDCU_EHCI_D2 == PowerDeviceD2);
OS_ASSERT(EhciPowerD3, RDCU_EHCI_D3 == PowerDeviceD3);
OS_ASSERT(EhciPowerMnSet, RDCU_EHCI_MN_SET == IRP_MN_SET_POWER);
OS_ASSERT(EhciPowerMnQuery, RDCU_EHCI_MN_QUERY == IRP_MN_QUERY_POWER);
OS_ASSERT(EhciPowerMnWake, RDCU_EHCI_MN_WAIT_WAKE == IRP_MN_WAIT_WAKE);
OS_ASSERT(EhciPowerMnSeq, RDCU_EHCI_MN_SEQUENCE == IRP_MN_POWER_SEQUENCE);
OS_ASSERT(EhciPowerTSys, RDCU_EHCI_T_SYSTEM == SystemPowerState);
OS_ASSERT(EhciPowerTDev, RDCU_EHCI_T_DEVICE == DevicePowerState);
OS_ASSERT(EhciPowerOk, RDCU_EHCI_R_OK == USB_OK);
OS_ASSERT(EhciPowerIo, RDCU_EHCI_R_IO == USB_ERR_IO);
OS_ASSERT(EhciPowerNodev, RDCU_EHCI_R_NODEV == USB_ERR_NODEV);
OS_ASSERT(EhciPowerBusy, RDCU_EHCI_R_BUSY == USB_ERR_BUSY);
OS_ASSERT(EhciPowerKept, RDCU_EHCI_R_DMAKEPT == USB_ERR_DMAKEPT);
OS_ASSERT(EhciPowerLost, RDCU_EHCI_R_LOST == USB_ERR_LOST);

/* What each work item does next (SysStage, DevStage). */
#define SYS_PASS        1   /* the held system request passed down */
#define SYS_SLEEP_STOP  2   /* S1 to S4 with no device request: stopped */
#define SYS_SHUT        3   /* S5 with no device request: the core's stop,
                               then the system request passed down */
#define SYS_WAKE_DONE   4   /* S0 after D0: the system request completed */
#define SYS_WAKE_NOD0   5   /* S0 with no D0: the controller handled, then
                               the system request completed */
#define SYS_QUERY_DONE  6   /* a system query after its device query */
#define DEV_SUSPEND     1
#define DEV_RESUME      2
#define DEV_SHUT        3   /* the S5 stop at the device request (questions
                               413 and 416) */

static VOID NTAPI SysWork(PVOID Context);
static VOID NTAPI DevWork(PVOID Context);

/* One of the FDO's two work items queued, counted in the queued jobs the
   unload waits on (record 0016, section 4.2): each is queued at most once
   at a time, since Windows sends a device at most one system and one
   device request at a time, and its routine has taken it off the queue
   before it can queue it again. IRQL: <= DISPATCH_LEVEL; no lock held. */
static void PowerQueue(PRDCU_EHCI_EXT Ext, BOOLEAN System)
{
    PWORK_QUEUE_ITEM wi = System ? &Ext->SysItem : &Ext->DevItem;

    InterlockedIncrement(&RdcuEhciJobs);
    ExInitializeWorkItem(wi, System ? SysWork : DevWork, Ext);
    ExQueueWorkItem(wi, DelayedWorkQueue);
}

/* The FDO's power rundown (question 417; rdcu_ehci_pure.h,
   RdcuEhciRundownDrop): IO_REMOVE_LOCK is registered by no Windows 98
   first edition (gap-analysis/wdm9x.csv), so a count of the power requests
   in progress, biased by 1 at AddDevice, with an event set at 0. Held from
   the dispatch to each request's last step, so that no work item, callback
   or completion routine of the FDO runs on a deleted extension. IRQL: <=
   DISPATCH_LEVEL; no lock held. */
static void PowerHold(PRDCU_EHCI_EXT Ext)
{
    InterlockedIncrement(&Ext->PowerRefs);
}

/* The extension is not touched after this call. IRQL: <= DISPATCH_LEVEL;
   no lock held. */
static void PowerDone(PRDCU_EHCI_EXT Ext)
{
    if (RdcuEhciRundownDrop(InterlockedDecrement(&Ext->PowerRefs))) {
        KeSetEvent(&Ext->PowerIdle, 0, FALSE);
    }
}

/* At IRP_MN_REMOVE_DEVICE, before the FDO is detached and deleted: the
   bias dropped and every power request's last step waited for. IRQL:
   PASSIVE_LEVEL; no lock held. */
static void PowerDrain(PRDCU_EHCI_EXT Ext)
{
    PowerDone(Ext);
    (void)KeWaitForSingleObject(&Ext->PowerIdle, Executive, KernelMode, FALSE, NULL);
}

/* PoStartNextPowerIrp at the one place the path names (section 5.4.2's
   second table; rdcu_ehci_pure.c, RdcuEhciStartNextHere). IRQL: <=
   DISPATCH_LEVEL; no lock held. */
static void StartNextAt(PIRP Irp, LONG Path, int Place)
{
    if (RdcuEhciStartNextHere((int)Path, Place)) {
        PoStartNextPowerIrp(Irp);
    }
}

/* IRQL: DIRQL; the interrupt object's lock is held by the kernel,
   no lock of this driver held. */
static BOOLEAN NTAPI Isr(PKINTERRUPT Interrupt, PVOID Context)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;

    (void)Interrupt;
    if (InterlockedCompareExchange((PLONG)&ext->IntArmed, 0, 0) == 0 ||
        !RdcuCtlInterrupt(ext->IntCtl)) {
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        (void)InterlockedIncrement((PLONG)&IsrDeclines);
#endif
        return FALSE;
    }
    (void)InterlockedIncrement((PLONG)&ext->IntClaims);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    (void)InterlockedIncrement((PLONG)&IsrClaims);
    (void)InterlockedExchange((PLONG)&PollIrqPending, 1);
    if (PollQueue()) {
        (void)InterlockedIncrement((PLONG)&IsrQueues);
    }
#else
    (void)PollQueue();
#endif
    return TRUE;
}

/* IRQL: DIRQL; the interrupt object's lock is held by the kernel,
   no lock of this driver required. */
static BOOLEAN NTAPI IntSyncGate(PVOID Context)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;

    if (ext != NULL) {
        (void)InterlockedExchange((PLONG)&ext->IntArmed, 0);
    }
    return TRUE;
}

/* Wait out a handler that already entered before lowering power. Close
   the gate under the same exclusion when the register window can go away.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void IntSync(PRDCU_EHCI_EXT Ext, BOOLEAN CloseGate)
{
    if (Ext->Interrupt != NULL) {
        (void)KeSynchronizeExecution(Ext->Interrupt, IntSyncGate, CloseGate ? Ext : NULL);
    }
}

/* Keep the interrupt object connected through the synchronized mask.
   With no object there is no mask result. IRQL: PASSIVE_LEVEL;
   CoreMutex held, no contract lock held. */
static RDCU_STATUS IntMaskLine(PRDCU_EHCI_EXT Ext)
{
    if (Ext->Interrupt == NULL) {
        return RDCU_E_NOT_SUPPLIED;
    }
    return RdcuCtlDelivery(Ext->IntCtl, RDCU_IRQ_NONE);
}

/* A late handler may still read IntCtl until the disconnect returns.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void IntDisconnect(PRDCU_EHCI_EXT Ext)
{
    (void)InterlockedExchange((PLONG)&Ext->IntArmed, 0);
    if (Ext->Interrupt != NULL) {
        IoDisconnectInterrupt(Ext->Interrupt);
        Ext->Interrupt = NULL;
    }
    Ext->IntCtl = NULL;
    Ext->IntDxDropped = FALSE;
    Ext->IntRestoreOwed = FALSE;
    Ext->IntContainmentDeferred = FALSE;
    (void)InterlockedExchange((PLONG)&Ext->IntPolled, 0);
}

/* The kernel can call the handler as soon as it connects. Publish the
   handle with the gate closed until the core reaches BEFORE_ENABLE.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static BOOLEAN IntConnect(PRDCU_EHCI_EXT Ext)
{
    NTSTATUS status;

    Ext->IntConnectFailure = STATUS_SUCCESS;
    if (Ext->IntLineRefused) {
        return FALSE;
    }
    if (Ext->Interrupt != NULL) {
        UsbLog(LOG_ERR, "%02x:%02x.%u: interrupt already connected\n",
               Ext->PciBus, Ext->PciDev, Ext->PciFn);
        return TRUE;
    }
    Ext->IntSnapshotFailed = FALSE;
    if (RdcuEhciIrqMode(Ext->IrqPreference, Ext->IntGranted, Ext->IntMessage) == RDCU_IRQ_NONE) {
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        const char *reason = Ext->IrqPreference == RDCU_IRQ_NONE ? "RdcUsbInterruptMode" :
                             Ext->IntMessage ? "message grant" : "no translated line";
        UsbLog(LOG_ERR, "%02x:%02x.%u: polled: %s\n", Ext->PciBus, Ext->PciDev, Ext->PciFn, reason);
#endif
        return FALSE;
    }
    (void)InterlockedExchange((PLONG)&Ext->IntArmed, 0);
    (void)InterlockedExchange((PLONG)&Ext->IntClaims, 0);
    Ext->IntCtl = Ext->Host->Ctl;
    status = IoConnectInterrupt(&Ext->Interrupt, Isr, Ext, NULL, Ext->IntVector,
                                Ext->IntIrql, Ext->IntIrql, Ext->IntMode, Ext->IntShared,
                                Ext->IntAffinity, FALSE);
    if (NT_SUCCESS(status)) {
        return TRUE;
    }
    /* A failed connection supplies no interrupt object to disconnect. */
    Ext->Interrupt = NULL;
    Ext->IntCtl = NULL;
    Ext->IntConnectFailure = status;
    UsbLog(LOG_ERR, "%02x:%02x.%u: connect failed (%08x)%s\n",
           Ext->PciBus, Ext->PciDev, Ext->PciFn, (ULONG)status,
           Ext->IntLineRequired ? "" : "; polling");
    return FALSE;
}

/* The kernel stack is resident while the core takes its controller lock.
   Keep just the snapshot prefix through the last completion counter.
   IRQL: PASSIVE_LEVEL; CoreMutex held, controller lock not held. */
static int IntCompletions(RDCU_CTL *Ctl, RDCU_EHCI_U32 *Done)
{
    RDCU_U32 snap[RDCU_SNAPH_WORDS + RDCU_SNAPB_WORDS + RDCU_SNAPS_WORDS +
                  RDCU_CTLC_XFERS_FAILED + 1];
    RDCU_SIZE bytes;
    RDCU_U32 at;
    RDCU_U32 core;

    if (RdcuCtlSnapshot(Ctl, snap, sizeof(snap), &bytes) != RDCU_OK ||
        bytes < RDCU_SNAP_HEADER_BYTES || snap[RDCU_SNAPH_MAGIC] != RDCU_SNAP_MAGIC ||
        snap[RDCU_SNAPH_VERSION] != RDCU_SNAP_VERSION ||
        snap[RDCU_SNAPH_BODY_VERSION] != RDCU_SNAP_BODY_USB ||
        snap[RDCU_SNAPH_COUNTER_WORDS] <= RDCU_CTLC_XFERS_FAILED) {
        return 0;
    }
    core = snap[RDCU_SNAPH_CORE];
    if (core != RDCU_LOG_CORE_UHCI && core != RDCU_LOG_CORE_OHCI && core != RDCU_LOG_CORE_EHCI) {
        return 0;
    }
    at = snap[RDCU_SNAPH_COUNTERS_AT];
    if (at < RDCU_SNAP_HEADER_BYTES || (at & 3UL) != 0 || at > bytes ||
        bytes - at < 4UL * (RDCU_CTLC_XFERS_FAILED + 1)) {
        return 0;
    }
    at /= 4;
    *Done = snap[at + RDCU_CTLC_XFERS_OK] + snap[at + RDCU_CTLC_XFERS_SHORT] +
            snap[at + RDCU_CTLC_XFERS_STALLED] + snap[at + RDCU_CTLC_XFERS_FAILED];
    return 1;
}

/* Start a new span at line start or resume, before a deferred entry
   can fold a whole burst of completions into the first periodic look.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void IntBaseline(PRDCU_EHCI_EXT Ext)
{
    ULONG now = RdcuSvcClockMs();

    Ext->IntLookMs = now;
    Ext->IntSampleClaims = (ULONG)Ext->IntClaims;
    Ext->IntSampleMs = now - RDCU_EHCI_IRQ_LOOK_MS;
    Ext->IntStale.Looks = 0;
    Ext->IntSilent = FALSE;
    IntObserve(Ext, now);
}

/* A passive poll can sample diagnostics inside a core wait. Runtime
   fallback is decided by the core watchdog in RdcuCtlWork.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock. */
static void IntObserve(PRDCU_EHCI_EXT Ext, ULONG Now)
{
    ULONG prev = Ext->IntSampleClaims;
    ULONG claims;
    RDCU_EHCI_U32 done = 0;
    int haveDone = 0;
    BOOLEAN silent;

    if (Now - Ext->IntSampleMs < RDCU_EHCI_IRQ_LOOK_MS) {
        return;
    }
    claims = (ULONG)Ext->IntClaims;
    if (claims == prev) {
        haveDone = IntCompletions(Ext->IntCtl, &done);
        /* The ISR can claim a cause while the worker copies the counters. */
        claims = (ULONG)Ext->IntClaims;
        if (!haveDone && !Ext->IntSnapshotFailed) {
            Ext->IntSnapshotFailed = TRUE;
            UsbLog(LOG_ERR, "%s at %02x:%02x.%u: interrupt watchdog could not read completion counters\n",
                   TypeName(Ext->HcType), Ext->PciBus, Ext->PciDev, Ext->PciFn);
        }
    }
    silent = (BOOLEAN)RdcuEhciIrqStale(&Ext->IntStale, prev, claims, haveDone, done, Now);
    if (silent && !Ext->IntSilent) {
        UsbLog(LOG_ERR, "%s at %02x:%02x.%u: no interrupts arrive although transfers complete; polling keeps serving the controller\n",
               TypeName(Ext->HcType), Ext->PciBus, Ext->PciDev, Ext->PciFn);
    }
    Ext->IntSilent = silent;
    Ext->IntSampleClaims = claims;
    Ext->IntSampleMs = Now;
}

/* Keep the line eligible until delivery is settled or the core is gone.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock. */
static RDCU_STATUS IntRestoreLine(PRDCU_EHCI_EXT Ext)
{
    RDCU_STATUS status = RdcuCtlDelivery(Ext->IntCtl, RDCU_IRQ_LINE);

    if (status != RDCU_OK && status != RDCU_E_GONE &&
        (!Ext->IntRestoreOwed || (status != RDCU_E_FAILED && status != RDCU_E_BUSY))) {
        UsbLog(LOG_ERR, "%s at %02x:%02x.%u: interrupt restore answered %d\n",
               TypeName(Ext->HcType), Ext->PciBus, Ext->PciDev, Ext->PciFn, status);
    }
    Ext->IntRestoreOwed = (BOOLEAN)(status != RDCU_OK && status != RDCU_E_GONE);
    if (status == RDCU_OK) {
        (void)InterlockedExchange((PLONG)&Ext->IntPolled, 0);
    }
    return status;
}

/* PCI Local Bus 2.3, section 6.2.2, Command bits 2 and 10. */
#define EHCI_PCI_BUS_MASTER 0x0004UL
#define EHCI_PCI_INT_DISABLE 0x0400UL

#define EHCI_HEADER_GOOD    1UL
#define EHCI_HEADER_GONE    2UL
#define EHCI_HEADER_PRESENT 3UL
#define EHCI_HEADER_CLOSED  4UL

typedef struct {
    ULONG Id;
    ULONG Bar;
    ULONG Command;
} EHCI_POWER_HEADER;

/* Keep the identity to distinguish a present function from an absent
   one, and keep Command for closing the window even when the BAR is
   unreadable. IRQL: PASSIVE_LEVEL; CoreMutex held. */
static BOOLEAN PowerHeader(const UCHAR *Bytes, ULONG Got, ULONG BarAt, EHCI_POWER_HEADER *Header)
{
    Header->Command = 0xFFFFUL;
    if (Got < 4) {
        return FALSE;
    }
    Header->Id = (ULONG)Bytes[0] | ((ULONG)Bytes[1] << 8) |
                 ((ULONG)Bytes[2] << 16) | ((ULONG)Bytes[3] << 24);
    if (Got >= 6) {
        Header->Command = (ULONG)Bytes[4] | ((ULONG)Bytes[5] << 8);
    }
    if (Got < BarAt + 4) {
        return FALSE;
    }
    Header->Bar = (ULONG)Bytes[BarAt] | ((ULONG)Bytes[BarAt + 1] << 8) |
                  ((ULONG)Bytes[BarAt + 2] << 16) | ((ULONG)Bytes[BarAt + 3] << 24);
    return (BOOLEAN)((Header->Id & 0xFFFFUL) != 0xFFFFUL &&
                     Header->Command != 0xFFFFUL && Header->Bar != 0xFFFFFFFFUL);
}

/* Retry an unusable header without writing. Only the last identity
   can justify a write. IRQL: PASSIVE_LEVEL; CoreMutex held. */
static ULONG ReadPowerHeader(PRDCU_EHCI_EXT Ext, EHCI_POWER_HEADER *Header)
{
    UCHAR bytes[0x24];
    ULONG at = RdcuEhciHeaderBar(Ext->WinKind);
    ULONG result = EHCI_HEADER_GONE;
    int pass;

    for (pass = 0; pass < 2; pass++) {
        ULONG got = RdcuEhciCfgHeader(Ext->PciBus, Ext->PciDev, Ext->PciFn, bytes, at + 4);
        BOOLEAN usable = PowerHeader(bytes, got, at, Header);

        result = EHCI_HEADER_GONE;
        if (got >= 4 && (Header->Id & 0xFFFFUL) != 0xFFFFUL && Header->Id == Ext->PciId) {
            if (usable) {
                return EHCI_HEADER_GOOD;
            }
            result = EHCI_HEADER_PRESENT;
        }
    }
    return result;
}

/* A refused suspend can leave the core running. Keep the interrupt
   object through Dx, with the ISR gate closed while decode can be off.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock. */
static void IntDropForDx(PRDCU_EHCI_EXT Ext)
{
    RDCU_STATUS status;

    if (Ext->Interrupt == NULL) {
        return;
    }
    Ext->IntDxDropped = TRUE;
    status = IntMaskLine(Ext);
    if (status != RDCU_OK) {
        status = IntMaskLine(Ext);
    }
    if (status != RDCU_OK) {
        UsbLog(LOG_ERR, "%s at %02x:%02x.%u: could not mask the controller's interrupt before low power (status %d); its interrupt line may fire with no handler\n",
               TypeName(Ext->HcType), Ext->PciBus, Ext->PciDev, Ext->PciFn, status);
    }
    IntSync(Ext, TRUE);
}

/* Reapply the retained handler's policy after PCI validation and any
   core resume. A watchdog-polled handler is rearmed for containment.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock. */
static void IntRearmAfterDx(PRDCU_EHCI_EXT Ext)
{
    RDCU_STATUS status;

    Ext->IntDxDropped = FALSE;
    if (Ext->Interrupt == NULL && !IntConnect(Ext)) {
        return;
    }
    (void)InterlockedExchange((PLONG)&Ext->IntArmed, 1);
    if (Ext->IntPolled != 0) {
        Ext->IntRestoreOwed = FALSE;
        return;
    }
    status = IntRestoreLine(Ext);
    if (status == RDCU_E_GONE) {
        IntDisconnect(Ext);
    } else if (status == RDCU_OK) {
        IntBaseline(Ext);
    } else {
        Ext->IntLookMs = RdcuSvcClockMs();
    }
}

/* A dropped line needs a usable PCI header before it can be restored.
   HeaderCheck closes an unproven window before the stop.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock. */
static ULONG IntReturnFromDx(PRDCU_EHCI_EXT Ext)
{
    ULONG header;

    if (!Ext->IntDxDropped) {
        return EHCI_HEADER_GOOD;
    }
    if (Ext->Host == NULL || Ext->Host->State != RDCU_EHCI_HS_RUNNING) {
        Ext->IntDxDropped = FALSE;
        return EHCI_HEADER_GOOD;
    }
    header = HeaderCheck(Ext, TRUE);
    if (header == EHCI_HEADER_GOOD) {
        IntRearmAfterDx(Ext);
    } else {
        Ext->IntDxDropped = FALSE;
    }
    return header;
}

/* PASSIVE_LEVEL, CoreMutex held, no contract lock. */
static void IntWatch(PRDCU_EHCI_EXT Ext, ULONG Now)
{
    RDCU_STATUS status;

    if (!Ext->IntRestoreOwed) {
        IntObserve(Ext, Now);
        return;
    }
    if (Now - Ext->IntLookMs < RDCU_EHCI_IRQ_LOOK_MS) {
        return;
    }
    status = IntRestoreLine(Ext);
    if (status == RDCU_E_GONE) {
        IntDisconnect(Ext);
    } else if (status == RDCU_OK) {
        IntBaseline(Ext);
    } else {
        Ext->IntLookMs = Now;
    }
}

/* Check each line before work and again before letting a DPC run.
   The answer sets the worker's wait for the next pass.
   IRQL: PASSIVE_LEVEL; CoreMutex held, no contract lock. */
static BOOLEAN IntWatchAll(void)
{
    ULONG i;
    BOOLEAN live = FALSE;

    for (i = 0; i < RDCU_EHCI_HC_MAX; i++) {
        PRDCU_EHCI_EXT ext = Fdos[i];

        if (ext == NULL || ext->Host == NULL || ext->Host->State != RDCU_EHCI_HS_RUNNING ||
            ext->DState != RDCU_EHCI_D0) {
            continue;
        }
        if (RdcuEhciIrqDisconnectOwed(ext->Interrupt != NULL, ext->IntPolled != 0)) {
            /* Polling can begin before UHCI's fatal sources are contained. */
            ext->IntRestoreOwed = FALSE;
            if (ext->IntArmed && !ext->Suspended && !ext->IntPowerBusy &&
                ext->Host->Cancel == RDCU_CANCEL_NONE) {
                if (!ext->IntContainmentDeferred ||
                    RdcuSvcClockMs() - ext->IntContainmentMs >= RDCU_EHCI_IRQ_LOOK_MS) {
                    RDCU_STATUS status = IntMaskLine(ext);

                    if (status == RDCU_OK || status == RDCU_E_GONE) {
                        IntSync(ext, TRUE);
                        IntDisconnect(ext);
                        continue;
                    }
                    ext->IntContainmentMs = RdcuSvcClockMs();
                    ext->IntContainmentDeferred = TRUE;
                }
                /* NONE can signal the event even when containment fails. */
                live = TRUE;
            }
            continue;
        }
        if (ext->IntRestoreOwed) {
            if (!ext->Suspended && !ext->IntPowerBusy && ext->Host->Cancel == RDCU_CANCEL_NONE) {
                IntWatch(ext, RdcuSvcClockMs());
            }
            live |= IntLineActive(ext);
            continue;
        }
        if (IntLineActive(ext)) {
            IntWatch(ext, RdcuSvcClockMs());
            live |= IntLineActive(ext);
        }
    }
    return live;
}

/* The power state the function's PCI power management capability reads
   (PMCSR bits 1:0, 0 to 3 for D0 to D3), or 0xFF when it has none or it
   cannot be read: logged so that a reading says which state the function
   entered (section 5.4.10). IRQL: <= DISPATCH_LEVEL; no lock held. */
static ULONG PmState(PRDCU_EHCI_EXT Ext)
{
    UCHAR hdr[256];
    ULONG got;

    if (!Ext->PciKnown || Ext->PmCap == 0) {
        return 0xFF;
    }
    got = RdcuEhciCfgHeader(Ext->PciBus, Ext->PciDev, Ext->PciFn, hdr, Ext->PmCap + 8);
    if (got < Ext->PmCap + 6 || (hdr[0] == 0xFF && hdr[1] == 0xFF)) {
        return 0xFF;
    }
    return hdr[Ext->PmCap + 4] & 3UL;
}

/* At the start: where the function is, its window's base address register
   (at 10h, or at 20h for a UHCI's ports; design record 0052, section 5.8)
   and command register as the start leaves them (question 293), its power
   management capability. IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void PowerAtStart(PRDCU_EHCI_EXT Ext)
{
    UCHAR hdr[256];
    ULONG got;
    EHCI_POWER_HEADER header;

    Ext->DState = RDCU_EHCI_D0;
    Ext->Suspended = FALSE;
    Ext->SleepStopped = FALSE;
    Ext->ShutStopped = FALSE;
    Ext->PowerFailed = FALSE;
    Ext->SuspendFlags = 0;
    Ext->PmCap = 0;
    Ext->StartHeaderValid = FALSE;
    if (!Ext->PciKnown) {
        return;
    }
    got = RdcuEhciCfgHeader(Ext->PciBus, Ext->PciDev, Ext->PciFn, hdr, sizeof(hdr));
    if (got < 0x40 || !PowerHeader(hdr, got, RdcuEhciHeaderBar(Ext->WinKind), &header) ||
        header.Id != Ext->PciId) {
        return;
    }
    Ext->StartCmd = header.Command;
    Ext->StartBar0 = header.Bar;
    Ext->StartHeaderValid = TRUE;
    Ext->PmCap = RdcuEhciPmCap(hdr, got);
    UsbLog(LOG_INFO, "power: BAR at %02x %08x, command %04x, power management capability at %02x, power state %u\n",
           RdcuEhciHeaderBar(Ext->WinKind), Ext->StartBar0, Ext->StartCmd, Ext->PmCap, PmState(Ext));
}

/* The FDO reported failed (section 5.4.6): answered PNP_DEVICE_FAILED from
   now on, IoInvalidateDeviceState made by the caller after the request
   completes; not after a surprise removal. TRUE when the caller is to
   invalidate. IRQL: PASSIVE_LEVEL; CoreMutex held. */
static BOOLEAN Report(PRDCU_EHCI_EXT Ext)
{
    if (Ext->Removed) {
        return FALSE;
    }
    Ext->PowerFailed = TRUE;
    UsbLog(LOG_ERR, "power: the controller at %08x is reported failed\n", Ext->MmioRaw);
    return TRUE;
}

/* Record 0081: no host instance or root hub was published while waiting.
   The atomic claim orders a concurrent power cancellation; once claimed,
   the ordinary power work waits for this gate. Cancellation is reported
   once and stays marked until another PnP start. The claim keeps any old
   root hub out of bus relations until the outcome is known. IRQL: PASSIVE_LEVEL;
   CoreMutex held. */
static void TakeOverStarts(void)
{
    ULONG i;

    for (i = 0; i < RDCU_EHCI_HC_MAX; i++) {
        PRDCU_EHCI_EXT ext = Fdos[i];
        ULONG state;

        if (ext == NULL || !ext->Started) {
            continue;
        }
        if (InterlockedCompareExchange(&ext->TakeOverPending, 3, 2) == 2) {
            if (Report(ext)) {
                IoInvalidateDeviceState(ext->Pdo);
            }
            continue;
        }
        if (ext->TakeOverPending != 1) {
            continue;
        }
        state = VmmInitState;
        if (RdcuEhciTakeOverWait(1, state, RDCU_EHCI_TAKE_OVER_HOLD(ext))) {
            continue;
        }
        if (InterlockedCompareExchange(&ext->TakeOverPending, 5, 1) != 1) {
            continue;
        }
        UsbLog(LOG_INFO, "controller take-over proceeds: registers at %08x, VMM state %08x\n",
               ext->MmioRaw, state);
        RdcuEhciOsReadConfig(ext->Pdo);
        RdcuEhciOsReadOwn();
        if (!CoreAdd(ext)) {
            (void)InterlockedExchange(&ext->TakeOverPending, 3);
            if (Report(ext)) {
                IoInvalidateDeviceState(ext->Pdo);
            }
            continue;
        }
        PowerAtStart(ext);
        RootHubCreate(ext);
        (void)InterlockedExchange(&ext->TakeOverPending, 0);
        if (ext->RootHub != NULL) {
            IoInvalidateDeviceRelations(ext->Pdo, BusRelations);
        }
    }
}

/* A plan's steps but STEP_LOWER, which the caller makes (rdcu_ehci_pure.c,
   RdcuEhciSuspendPlan, RdcuEhciResumePlan, RdcuEhciGonePlan; section
   5.4.6's rows). IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void RunSteps(PRDCU_EHCI_EXT Ext, const UCHAR *Steps, int N, ULONG Flags, const char *What, int Status)
{
    int i;
    int r;

    for (i = 0; i < N; i++) {
        switch (Steps[i]) {
        case RDCU_EHCI_STEP_SYNC:
            /* UHCI and OHCI resume with the core's line still masked. */
            Ext->IntDxDropped = (BOOLEAN)(Ext->Interrupt != NULL &&
                                         (Ext->HcType == RDCU_EHCI_HC_UHCI ||
                                          Ext->HcType == RDCU_EHCI_HC_OHCI));
            IntSync(Ext, Ext->IntDxDropped);
            break;
        case RDCU_EHCI_STEP_DROP_LINE:
            IntDropForDx(Ext);
            break;
        case RDCU_EHCI_STEP_LOG:
            UsbLog(LOG_ERR, "power: %s answered %d, not expected\n", What, Status);
            break;
        case RDCU_EHCI_STEP_STOP_GONE:
            (void)HcStop(Ext, TRUE);
            break;
        case RDCU_EHCI_STEP_RELEASE:
            if (Ext->Host != NULL) {
                r = HcRelease(Ext);
                CoreKeepIf(Ext, "its release", r);
            }
            break;
        default:
            break;
        }
    }
    if ((Flags & RDCU_EHCI_F_KEEP) != 0) {
        RdcuEhciDmaKeepForever();
    }
}

/* Check the saved window (section 5.4.4.1). Retained UHCI/OHCI resume
   and a return to LINE also need bus mastering as at start. Close
   an unproven window before entering the core. Write only
   the Command low byte because the core owns Interrupt Disable.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static ULONG HeaderCheck(PRDCU_EHCI_EXT Ext, BOOLEAN RestoreBusMaster)
{
    EHCI_POWER_HEADER header;
    ULONG at = RdcuEhciHeaderBar(Ext->WinKind);
    ULONG enable = Ext->WinKind == RDCU_WINDOW_IO ? RDCU_EHCI_CMD_IOSE : RDCU_EHCI_CMD_MSE;
    ULONG off = RDCU_EHCI_CMD_IOSE | RDCU_EHCI_CMD_MSE | EHCI_PCI_BUS_MASTER;
    ULONG bar, cmd, result;

    if (!RestoreBusMaster && (!Ext->PciKnown || !Ext->StartHeaderValid)) {
        goto good;
    }
    header.Bar = 0xFFFFFFFFUL;
    header.Command = 0xFFFFUL;
    if (Ext->PciKnown) {
        result = ReadPowerHeader(Ext, &header);
        if (result == EHCI_HEADER_GONE) {
            goto gone;
        }
    } else {
        result = EHCI_HEADER_PRESENT;
    }
    if (!Ext->StartHeaderValid || !Ext->PciKnown) {
        UsbLog(LOG_ERR, "%s at %02x:%02x.%u: resume: the PCI header saved at start is missing or invalid; controller stopped as present\n",
               TypeName(Ext->HcType), Ext->PciBus, Ext->PciDev, Ext->PciFn);
        goto window_off;
    }
    if (result == EHCI_HEADER_PRESENT) {
        goto unproven;
    }
    (void)RdcuEhciHeaderCheckKind(Ext->WinKind, Ext->StartBar0, Ext->StartCmd,
                                header.Bar, header.Command, &bar, &cmd);
    if (RestoreBusMaster) {
        cmd = (cmd & ~EHCI_PCI_BUS_MASTER) | (Ext->StartCmd & EHCI_PCI_BUS_MASTER);
    }
    if (header.Bar != bar || header.Command != cmd) {
        RdcuEhciCfgWrite(Ext, at, bar, 4);
        RdcuEhciCfgWrite(Ext, 0x04, cmd, 1);
        UsbLog(LOG_INFO, "resume: configuration header restore attempted (BAR at %02x %08x, command %04x)\n", at, bar, cmd);
        result = ReadPowerHeader(Ext, &header);
        if (result == EHCI_HEADER_GONE) {
            goto gone;
        }
        if (result == EHCI_HEADER_GOOD && header.Bar == bar) {
            if (((header.Command ^ cmd) & ~EHCI_PCI_INT_DISABLE) == 0) {
                goto good;
            }
            if ((header.Command & cmd & enable) != 0) {
                UsbLog(LOG_ERR, "resume: configuration header still not as at the start (BAR at %02x %08x, command %04x); controller stopped as present\n",
                       at, header.Bar, header.Command);
                return EHCI_HEADER_PRESENT;
            }
        }
        goto unproven;
    }
good:
    RdcuEhciOsWindowClose(Ext->Host, FALSE);
    return EHCI_HEADER_GOOD;

unproven:
    UsbLog(LOG_ERR, "resume: configuration header still not as at the start (BAR at %02x %08x, command %04x); controller stopped as present\n",
           at, header.Bar, header.Command);
window_off:
    RdcuEhciOsWindowClose(Ext->Host, TRUE);
    if (Ext->PciKnown) {
        cmd = header.Command != 0xFFFFUL ? header.Command :
              Ext->StartHeaderValid ? Ext->StartCmd : 0;
        RdcuEhciCfgWrite(Ext, 0x04, cmd & (0xFFUL & ~off), 1);
        result = ReadPowerHeader(Ext, &header);
        if (result == EHCI_HEADER_GONE) {
            goto gone;
        }
        if (header.Command == 0xFFFFUL) {
            UsbLog(LOG_ERR, "%s at %02x:%02x.%u: resume: PCI Command read-back unavailable after disabling the window\n",
                   TypeName(Ext->HcType), Ext->PciBus, Ext->PciDev, Ext->PciFn);
        } else if ((header.Command & off) != 0) {
            UsbLog(LOG_ERR, "%s at %02x:%02x.%u: resume: PCI I/O, memory or bus mastering still enabled after the Command write (command %02x)\n",
                   TypeName(Ext->HcType), Ext->PciBus, Ext->PciDev, Ext->PciFn, header.Command & 0xFFUL);
        }
    }
    return EHCI_HEADER_CLOSED;

gone:
    UsbLog(LOG_ERR, "resume: configuration header still not as at the start (BAR at %02x %08x, command %04x); controller stopped as gone\n",
           at, header.Bar, header.Command);
    return EHCI_HEADER_GONE;
}

/* The restart (section 5.4.4, step 6; rdcu_ehci_pure.c, RdcuEhciRestartStep)
   from Stage: after USB_ERR_LOST from the release, for a controller
   stopped for the sleep from the start. Its flags. IRQL: PASSIVE_LEVEL;
   CoreMutex held. */
static ULONG Restart(PRDCU_EHCI_EXT Ext, int Stage)
{
    struct RdcuHost *hc = Ext->Host;
    ULONG flags = 0;
    int st = Stage;

    if (hc == NULL) {
        return RDCU_EHCI_F_REPORT;
    }
    while (st != RDCU_EHCI_RS_DONE) {
        int res = RDCU_EHCI_R_OK;

        switch (st) {
        case RDCU_EHCI_RS_RELEASE:
            res = HcRelease(Ext);
            if (res != USB_OK) {
                UsbLog(LOG_ERR, "resume: the release answered %d; no start\n", res);
            }
            break;
        case RDCU_EHCI_RS_START:
            res = HcStart(Ext);
            if (res != USB_OK) {
                UsbLog(LOG_ERR, "resume: the start answered %d\n", res);
                if (hc->DmaKept) {
                    flags |= RDCU_EHCI_F_KEEP;
                }
            } else {
                UsbLog(LOG_INFO, "resume: %02x:%02x.%u started again, %u ports\n", hc->Bus, hc->Dev, hc->Fn, hc->Ports);
            }
            break;
        default:
            break;
        }
        st = RdcuEhciRestartStep(st, res, &flags);
    }
    if ((flags & RDCU_EHCI_F_KEEP) != 0) {
        RdcuEhciDmaKeepForever();
        UsbLog(LOG_ERR, "resume: the core's memory is kept until Windows restarts\n");
    }
    return flags;
}

/* Keep a connected handler eligible until the stop has masked its
   sources. The halt proof determines whether release can give back DMA.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static ULONG StopPresent(PRDCU_EHCI_EXT Ext)
{
    UCHAR steps[RDCU_EHCI_STEPS_MAX];
    ULONG flags;
    int n;
    int r;

    if (Ext->Interrupt != NULL) {
        (void)InterlockedExchange((PLONG)&Ext->IntArmed, 1);
    }
    Ext->IntDxDropped = FALSE;
    r = HcStop(Ext, FALSE);
    n = RdcuEhciResumePlan(r == USB_OK ? RDCU_EHCI_R_IO : r, steps, RDCU_EHCI_STEPS_MAX, &flags);
    RunSteps(Ext, steps, n, flags, "the stop", r);
    return flags;
}

/* What the wake does to the controller (section 5.4.4; rdcu_ehci_pure.c,
   RdcuEhciWakeGate): TRUE when the FDO is to be reported failed. IRQL:
   PASSIVE_LEVEL; CoreMutex held. */
static BOOLEAN WakeHandle(PRDCU_EHCI_EXT Ext, int Gate)
{
    UCHAR steps[RDCU_EHCI_STEPS_MAX];
    ULONG flags = 0;
    ULONG header;
    BOOLEAN badHeader;
    int n;
    int r;

    switch (Gate) {
    case RDCU_EHCI_WAKE_RESUME:
        if (Ext->Host == NULL || Ext->Host->State != RDCU_EHCI_HS_RUNNING) {
            break;
        }
        header = HeaderCheck(Ext, (BOOLEAN)(Ext->HcType == RDCU_EHCI_HC_UHCI ||
                                            Ext->HcType == RDCU_EHCI_HC_OHCI));
        if (header == EHCI_HEADER_GONE) {
            n = RdcuEhciGonePlan(steps, RDCU_EHCI_STEPS_MAX, &flags);
            RunSteps(Ext, steps, n, flags, "the header", 0);
            break;
        }
        if (header == EHCI_HEADER_CLOSED && Ext->HcType == RDCU_EHCI_HC_EHCI) {
            /* Resume can hand off firmware ownership before reading the window. */
            flags = StopPresent(Ext);
            break;
        }
        badHeader = (BOOLEAN)(header == EHCI_HEADER_PRESENT || header == EHCI_HEADER_CLOSED);
        r = HcResume(Ext, badHeader);
        UsbLog(LOG_INFO, "resume: the core answered %d\n", r);
        if ((badHeader || r != USB_OK) &&
            Ext->Host->State == RDCU_EHCI_HS_RUNNING) {
            if (r != USB_OK) {
                UsbLog(LOG_ERR, "power: %s answered %d, not expected\n", "the resume", r);
            }
            flags = StopPresent(Ext);
            break;
        }
        if (r == USB_OK && Ext->IntDxDropped) {
            IntRearmAfterDx(Ext);
        }
        Ext->IntDxDropped = FALSE;
        if (badHeader && r == RDCU_EHCI_R_LOST) {
            r = RDCU_EHCI_R_IO;
        }
        n = RdcuEhciResumePlan(r, steps, RDCU_EHCI_STEPS_MAX, &flags);
        RunSteps(Ext, steps, n, flags, "the resume", r);
        if ((flags & RDCU_EHCI_F_RESTART) != 0) {
            flags |= Restart(Ext, RDCU_EHCI_RS_RELEASE);
        }
        break;
    case RDCU_EHCI_WAKE_START:
        Ext->SleepStopped = FALSE;
        if (Ext->Host == NULL || Ext->Host->State != RDCU_EHCI_HS_RELEASED) {
            break;
        }
        if (HeaderCheck(Ext, FALSE) != EHCI_HEADER_GOOD) {
            flags = RDCU_EHCI_F_REPORT;
            break;
        }
        flags = Restart(Ext, RDCU_EHCI_RS_START);
        break;
    case RDCU_EHCI_WAKE_GONE:
        if (Ext->Host == NULL || Ext->Host->State != RDCU_EHCI_HS_RUNNING) {
            break;
        }
        n = RdcuEhciGonePlan(steps, RDCU_EHCI_STEPS_MAX, &flags);
        RunSteps(Ext, steps, n, flags, "the wake", 0);
        break;
    case RDCU_EHCI_WAKE_STOP:
        if (Ext->Host != NULL && Ext->Host->State == RDCU_EHCI_HS_RUNNING) {
            flags = StopPresent(Ext);
        }
        break;
    case RDCU_EHCI_WAKE_REPORT:
        Ext->SleepStopped = FALSE;
        flags = RDCU_EHCI_F_REPORT;
        break;
    default:
        break;
    }
    Ext->Suspended = FALSE;
    Ext->SuspendFlags = 0;
    return (BOOLEAN)((flags & RDCU_EHCI_F_REPORT) != 0 && !Ext->PowerFailed && Report(Ext));
}

/* The core's stop for a shutdown or restart (section 5.4.5, question 291),
   not the suspend, so that CONFIGFLAG 0 gives every port to the
   companions; then the interrupt disconnected and, where it has no
   companions, the controller given back to its firmware, which releases
   it (section 5.3.1). Made
   from D0 alone: a function in D1 to D3 is stopped as gone, which reaches
   no register and leaves CONFIGFLAG as it is, its memory kept (questions
   415 and 416). Made once: a device request that comes on its own while
   the system request makes the stop finds it made, or the reverse. IRQL:
   PASSIVE_LEVEL; CoreMutex held. */
static void ShutStop(PRDCU_EHCI_EXT Ext)
{
    BOOLEAN gone = (BOOLEAN)RdcuEhciStopGone(FALSE, Ext->DState);

    if (Ext->ShutStopped) {
        return;
    }
    if (Ext->Host != NULL) {
        CoreKeepIf(Ext, "its stop", HcStop(Ext, gone));
        if (gone) {
            CoreKeepIf(Ext, "its release", HcRelease(Ext));
            RdcuEhciDmaKeepForever();
        } else {
            /* Given back to its firmware where it has no companions
               (section 5.3.1). HcStop has disconnected the line. */
            HandBack(Ext, RDCU_EHCI_HB_S5, FALSE, "at S5");
        }
    }
    Ext->ShutStopped = TRUE;
    Ext->Suspended = FALSE;
    UsbLog(LOG_INFO, "power: S5: the controller at %08x stopped%s\n", Ext->MmioRaw,
           gone ? " as gone, from a low state: no register reached" : "");
}

/* A device request to D1, D2 or D3, in the device work item (section
   5.4.3): apply the suspend plan before lowering the state. If suspend
   is refused, leave the controller running and keep the interrupt
   object. Close the host gate after NONE and any retry, regardless
   of the final answer. A successful UHCI or OHCI suspend has already
   masked delivery and only needs the host gate closed.
   Under a held S5 make the shutdown stop instead, from
   D0 or as gone from a low state (questions 413 and 416). The request's
   last step: the rundown released. IRQL: PASSIVE_LEVEL; no lock held. */
static void PowerSuspend(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    UCHAR steps[RDCU_EHCI_STEPS_MAX];
    POWER_STATE ps;
    ULONG flags;
    int n;
    int r;

    /* Keep the IRP in this work item until the lifecycle owner leaves.
       Gate owners do not wait for power IRPs; release before forwarding. */
    RdcuEhciCoreEnterRundown();
    if (Ext->DevStage == DEV_SHUT) {
        ShutStop(Ext);
    } else {
        r = HcSuspend(Ext);
        n = RdcuEhciSuspendPlan(r, steps, RDCU_EHCI_STEPS_MAX, &flags);
        RunSteps(Ext, steps, n, flags, "the suspend", r);
        Ext->Suspended = (BOOLEAN)(r == USB_OK);
        Ext->SuspendFlags = flags;
        UsbLog(LOG_INFO, "power: D%u: the core's suspend answered %d\n", Ext->DevTarget - 1, r);
    }
    Ext->DState = Ext->DevTarget;
    CoreLeave();
    ps.DeviceState = (DEVICE_POWER_STATE)Ext->DevTarget;
    (void)PoSetPowerState(Ext->Self, DevicePowerState, ps);
    StartNextAt(Irp, RDCU_EHCI_PATH_SUSPEND, RDCU_EHCI_AT_DEV_ITEM);
    IoSkipCurrentIrpStackLocation(Irp);
    (void)PoCallDriver(Ext->Lower, Irp);
    PowerDone(Ext);
}

/* A device request to D0, back from the lower drivers, in the device work
   item (section 5.4.4, steps 2 to 7): the gate on their answer, the
   resume, or the return of a dropped line, then the state recorded and
   the request completed here, at
   PASSIVE_LEVEL; a failure reported after; the rundown released last.
   IRQL: PASSIVE_LEVEL; no lock held. */
static void PowerResume(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    NTSTATUS lower = Irp->IoStatus.Status;
    BOOLEAN ok = (BOOLEAN)NT_SUCCESS(lower);
    BOOLEAN report;
    POWER_STATE ps;
    ULONG header;
    int gate;

    UsbLog(LOG_INFO, "power: D0 answered %08x below, power state %u\n", lower, PmState(Ext));
    RdcuEhciCoreEnterRundown();
    gate = RdcuEhciWakeGate(ok, Ext->Suspended, Ext->SleepStopped, Ext->SuspendFlags);
    report = WakeHandle(Ext, gate);
    if (ok) {
        header = IntReturnFromDx(Ext);
        if (header == EHCI_HEADER_GONE) {
            report |= WakeHandle(Ext, RDCU_EHCI_WAKE_GONE);
        } else if (header == EHCI_HEADER_PRESENT || header == EHCI_HEADER_CLOSED) {
            report |= WakeHandle(Ext, RDCU_EHCI_WAKE_STOP);
        }
        Ext->DState = RDCU_EHCI_D0;
    }
    CoreLeave();
    if (ok) {
        ps.DeviceState = PowerDeviceD0;
        (void)PoSetPowerState(Ext->Self, DevicePowerState, ps);
    }
    UsbLog(LOG_INFO, "power: D0 completed at IRQL %u\n", (ULONG)KeGetCurrentIrql());
    Irp->IoStatus.Status = lower;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
    if (report) {
        IoInvalidateDeviceState(Ext->Pdo);
    }
    PowerDone(Ext);
}

/* The device work item. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID NTAPI DevWork(PVOID Context)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;
    PIRP irp = ext->DevIrp;

    ext->DevIrp = NULL;
    if (ext->DevStage == DEV_RESUME) {
        PowerResume(ext, irp);
    } else {
        PowerSuspend(ext, irp);
    }
    /* ext is not touched after the rundown's release */
    InterlockedDecrement(&RdcuEhciJobs);
}

/* The callback of the device request the FDO made for a held system
   request: S1 to S5, the system request passed down next; S0, completed
   next (section 5.4.2); a system query, passed down or completed with the
   device query's answer (question 414). Each in the system work item, so
   that a completion is made at PASSIVE_LEVEL. IRQL: <= DISPATCH_LEVEL; no
   lock held. */
static VOID NTAPI SysDCallback(PDEVICE_OBJECT Dev, UCHAR Minor, POWER_STATE State, PVOID Context, PIO_STATUS_BLOCK Status)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;
    NTSTATUS st = (Status != NULL) ? Status->Status : STATUS_SUCCESS;

    (void)Dev;
    (void)State;
    UsbLog(LOG_INFO, "power: the device %s for S%u returned (%08x)\n",
           Minor == IRP_MN_QUERY_POWER ? "query" : "request", ext->SysState - 1, st);
    StartNextAt(ext->SysIrp, ext->SysPath, RDCU_EHCI_AT_DCALLBACK);
    if (ext->SysPath == RDCU_EHCI_PATH_SQ) {
        ext->SysStatus = st;
        ext->SysStage = SYS_QUERY_DONE;
    } else {
        ext->SysStage = (ext->SysPath == RDCU_EHCI_PATH_S0) ? SYS_WAKE_DONE : SYS_PASS;
    }
    PowerQueue(ext, TRUE);
}

/* The system request's completion routine at S0 (section 5.4.2): D0
   requested where the lower drivers succeeded and the controller was not
   stopped for the sleep; otherwise, or where the request cannot be made,
   the controller handled in the system work item with no D0. IRQL: <=
   DISPATCH_LEVEL; no lock held. */
static NTSTATUS NTAPI SysWakeDone(PDEVICE_OBJECT Dev, PIRP Irp, PVOID Context)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;
    POWER_STATE ps;
    NTSTATUS st;

    (void)Dev;
    ext->SysStatus = Irp->IoStatus.Status;
    if (NT_SUCCESS(ext->SysStatus) && !ext->SleepStopped) {
        ps.DeviceState = PowerDeviceD0;
        st = PoRequestPowerIrp(ext->Pdo, IRP_MN_SET_POWER, ps, SysDCallback, ext, NULL);
        if (NT_SUCCESS(st)) {
            return STATUS_MORE_PROCESSING_REQUIRED;
        }
        UsbLog(LOG_ERR, "power: no D0 request at S0 (%08x)\n", st);
    }
    ext->SysPath = RDCU_EHCI_PATH_S0_NOD0;
    StartNextAt(Irp, ext->SysPath, RDCU_EHCI_AT_SCOMPLETION);
    ext->SysStage = SYS_WAKE_NOD0;
    PowerQueue(ext, TRUE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* The device request's completion routine at D0 (section 5.4.4, step 1):
   the next power request started, the resume in the device work item.
   IRQL: <= DISPATCH_LEVEL; no lock held. */
static NTSTATUS NTAPI DevResumeDone(PDEVICE_OBJECT Dev, PIRP Irp, PVOID Context)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;

    (void)Dev;
    StartNextAt(Irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
    ext->DevStage = DEV_RESUME;
    PowerQueue(ext, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* The held system request passed down. IRQL: PASSIVE_LEVEL; no lock held. */
static void SysPassDown(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    IoSkipCurrentIrpStackLocation(Irp);
    (void)PoCallDriver(Ext->Lower, Irp);
}

/* A stop of the controller for a sleep with no device request (question
   298), from D0 alone (question 415). IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void SleepStop(PRDCU_EHCI_EXT Ext)
{
    BOOLEAN gone = (BOOLEAN)RdcuEhciStopGone(FALSE, Ext->DState);

    if (Ext->Host != NULL) {
        CoreKeepIf(Ext, "its stop", HcStop(Ext, gone));
        CoreKeepIf(Ext, "its release", HcRelease(Ext));
        if (gone) {
            RdcuEhciDmaKeepForever();
        }
    }
    Ext->Suspended = FALSE;
}

/* The system work item (section 5.4.2); each stage the held request's last
   step, the rundown released after it. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID NTAPI SysWork(PVOID Context)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;
    PIRP irp = ext->SysIrp;
    BOOLEAN report = FALSE;
    int r;

    switch (ext->SysStage) {
    case SYS_PASS:
        ext->SysIrp = NULL;
        SysPassDown(ext, irp);
        break;

    case SYS_QUERY_DONE:
        /* question 414: the system query goes on where the device query
           succeeded, and is answered with its failure otherwise */
        ext->SysIrp = NULL;
        if (NT_SUCCESS(ext->SysStatus)) {
            SysPassDown(ext, irp);
        } else {
            irp->IoStatus.Status = ext->SysStatus;
            IoCompleteRequest(irp, IO_NO_INCREMENT);
        }
        break;

    /* Question 298 (a): without a device request, stop and release the
       controller for the sleep. */
    case SYS_SLEEP_STOP:
        RdcuEhciCoreEnterRundown();
        SleepStop(ext);
        ext->SleepStopped = TRUE;
        CoreLeave();
        ext->SysIrp = NULL;
        SysPassDown(ext, irp);
        break;

    case SYS_SHUT:
        /* S5 with no device request (refused, question 413, or not asked
           for, RdcuEhciShutNoDevice): the core's stop all
           the same, then the system request goes on */
        RdcuEhciCoreEnterRundown();
        ShutStop(ext);
        CoreLeave();
        ext->SysIrp = NULL;
        SysPassDown(ext, irp);
        break;

    case SYS_WAKE_NOD0:
        RdcuEhciCoreEnterRundown();
        /* The bus driver still holds the function in D0 on this path. */
        r = RdcuEhciWakeGate(ext->SleepStopped && NT_SUCCESS(ext->SysStatus), ext->Suspended,
                             ext->SleepStopped, ext->SuspendFlags);
        report = WakeHandle(ext, r);
        CoreLeave();
        /* fall through: the system request completed */
    case SYS_WAKE_DONE:
    default:
        ext->SysIrp = NULL;
        UsbLog(LOG_INFO, "power: S0 completed (%08x) at IRQL %u\n", ext->SysStatus, (ULONG)KeGetCurrentIrql());
        irp->IoStatus.Status = ext->SysStatus;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
        if (report) {
            IoInvalidateDeviceState(ext->Pdo);
        }
        break;
    }
    PowerDone(ext);
    /* ext is not touched after the rundown's release */
    InterlockedDecrement(&RdcuEhciJobs);
}

/* The controller FDO's power requests (section 5.4.2, question 290):
   nothing waits here; a request whose handling waits is pended and made
   in a work item. Each request holds the FDO's rundown from here to its
   last step (question 417). IRQL: PASSIVE_LEVEL (DO_POWER_PAGABLE), up to
   DISPATCH_LEVEL for a D0 request made from a completion routine; no lock
   held. */
static NTSTATUS FdoPower(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    ULONG minor = stack->MinorFunction;
    ULONG type = (ULONG)stack->Parameters.Power.Type;
    ULONG state = (type == SystemPowerState) ? (ULONG)stack->Parameters.Power.State.SystemState
                                             : (ULONG)stack->Parameters.Power.State.DeviceState;
    BOOLEAN heldS5 = (BOOLEAN)(Ext->SysIrp != NULL && Ext->SysState == RDCU_EHCI_S_SHUTDOWN &&
                               (Ext->SysPath == RDCU_EHCI_PATH_SX ||
                                (Ext->SysPath == RDCU_EHCI_PATH_S5_NOREQ &&
                                 RdcuEhciShutNoDevice(RdcuPlatIsVmm(), Ext->SysState))));
    POWER_STATE ps;
    NTSTATUS st;
    int action = RdcuEhciPowerActionHeld(Ext->Started && !Ext->ShutStopped, Ext->DState, heldS5,
                                         minor, type, state);

    /* No gate can be taken in this dispatch. A pending take-over is
       cancelled before the lower stack can power its resources down. */
    if (minor == IRP_MN_SET_POWER &&
        ((type == SystemPowerState && state != RDCU_EHCI_S_WORKING) ||
         (type == DevicePowerState && state != RDCU_EHCI_D0))) {
        /* Preparing precedes waiting: test it first so an arm between
           these two operations is still cancelled by the second. */
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        LONG preparing = InterlockedCompareExchange(&Ext->TakeOverPending, 2, 4);
        LONG waiting = InterlockedCompareExchange(&Ext->TakeOverPending, 2, 1);

        if (preparing == 4 || waiting == 1) {
            UsbLog(LOG_INFO, "controller take-over cancelled: power change\n");
        }
#else
        (void)InterlockedCompareExchange(&Ext->TakeOverPending, 2, 4);
        (void)InterlockedCompareExchange(&Ext->TakeOverPending, 2, 1);
#endif
        KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
    }
    PowerHold(Ext);
    if (minor == IRP_MN_SET_POWER || action == RDCU_EHCI_PA_QUERY) {
        UsbLog(LOG_INFO, "power: %s%s%u at IRQL %u, held D%u: action %d\n", minor == IRP_MN_QUERY_POWER ? "query " : "",
               type == SystemPowerState ? "S" : "D", state - 1, (ULONG)KeGetCurrentIrql(), Ext->DState - 1, action);
    }
    switch (action) {
    case RDCU_EHCI_PA_QUERY:
        /* question 414: as the power policy owner, the device query for
           the state that system state maps to, made here as the set
           requests are (question 413) */
        IoMarkIrpPending(Irp);
        Ext->SysIrp = Irp;
        Ext->SysState = state;
        Ext->SysPath = RDCU_EHCI_PATH_SQ;
        ps.DeviceState = (DEVICE_POWER_STATE)RdcuEhciSleepDState(state, Ext->DevState);
        st = PoRequestPowerIrp(Ext->Pdo, IRP_MN_QUERY_POWER, ps, SysDCallback, Ext, NULL);
        if (!NT_SUCCESS(st)) {
            /* question 298's rule: the system query goes on */
            UsbLog(LOG_ERR, "power: no device query for S%u (%08x)\n", state - 1, st);
            Ext->SysPath = RDCU_EHCI_PATH_SQ_NOREQ;
            Ext->SysIrp = NULL;
            StartNextAt(Irp, RDCU_EHCI_PATH_SQ_NOREQ, RDCU_EHCI_AT_DISPATCH_FAIL);
            IoSkipCurrentIrpStackLocation(Irp);
            (void)PoCallDriver(Ext->Lower, Irp);
            PowerDone(Ext);
        }
        return STATUS_PENDING;

    case RDCU_EHCI_PA_SLEEP:
    case RDCU_EHCI_PA_SHUTDOWN:
        /* the device request made here, in the dispatch, at S5 as at S1 to
           S4: on ME a request made from a work item while the system
           request is held was never sent at S5 (question 413); the stop of
           S5 is made at that device request (PowerSuspend) */
        IoMarkIrpPending(Irp);
        Ext->SysIrp = Irp;
        Ext->SysState = state;
        if (RdcuEhciShutNoDevice(RdcuPlatIsVmm(), state)) {
            /* Windows 95, 98 and ME: no device request, the stop made in
               the system work item with the function left in D0. */
            Ext->SysPath = RDCU_EHCI_PATH_S5_NOREQ;
            Ext->SysStage = SYS_SHUT;
            StartNextAt(Irp, Ext->SysPath, RDCU_EHCI_AT_DISPATCH_FAIL);
            PowerQueue(Ext, TRUE);
            return STATUS_PENDING;
        }
        Ext->SysPath = RDCU_EHCI_PATH_SX;
        ps.DeviceState = (DEVICE_POWER_STATE)RdcuEhciSleepDState(state, Ext->DevState);
        st = PoRequestPowerIrp(Ext->Pdo, IRP_MN_SET_POWER, ps, SysDCallback, Ext, NULL);
        if (!NT_SUCCESS(st)) {
            /* question 298 (a): continued here, where the call returned */
            if (action == RDCU_EHCI_PA_SLEEP) {
                UsbLog(LOG_ERR, "power: no device request for S%u (%08x); controller stopped for the sleep\n", state - 1, st);
                Ext->SysPath = RDCU_EHCI_PATH_S14_NOREQ;
                Ext->SysStage = SYS_SLEEP_STOP;
            } else {
                UsbLog(LOG_ERR, "power: no device request for S5 (%08x)\n", st);
                Ext->SysPath = RDCU_EHCI_PATH_S5_NOREQ;
                Ext->SysStage = SYS_SHUT;
            }
            StartNextAt(Irp, Ext->SysPath, RDCU_EHCI_AT_DISPATCH_FAIL);
            PowerQueue(Ext, TRUE);
        }
        return STATUS_PENDING;

    case RDCU_EHCI_PA_WAKE:
        IoMarkIrpPending(Irp);
        Ext->SysIrp = Irp;
        Ext->SysState = state;
        Ext->SysPath = RDCU_EHCI_PATH_S0;
        IoCopyCurrentIrpStackLocationToNext(Irp);
        IoSetCompletionRoutine(Irp, SysWakeDone, Ext, TRUE, TRUE, TRUE);
        (void)PoCallDriver(Ext->Lower, Irp);
        return STATUS_PENDING;

    case RDCU_EHCI_PA_SUSPEND:
    case RDCU_EHCI_PA_SHUTSTOP:
    case RDCU_EHCI_PA_SHUTGONE:
        IoMarkIrpPending(Irp);
        Ext->DevIrp = Irp;
        Ext->DevTarget = state;
        Ext->DevPath = RDCU_EHCI_PATH_SUSPEND;
        Ext->DevStage = (action == RDCU_EHCI_PA_SUSPEND) ? DEV_SUSPEND : DEV_SHUT;
        PowerQueue(Ext, FALSE);
        return STATUS_PENDING;

    case RDCU_EHCI_PA_RESUME:
        /* the state the function slept in, read before its bus driver
           raises it (section 5.4.10) */
        UsbLog(LOG_INFO, "power: D0 from D%u, power state %u\n", Ext->DState - 1, PmState(Ext));
        IoMarkIrpPending(Irp);
        Ext->DevIrp = Irp;
        Ext->DevTarget = state;
        Ext->DevPath = RDCU_EHCI_PATH_RESUME;
        IoCopyCurrentIrpStackLocationToNext(Irp);
        IoSetCompletionRoutine(Irp, DevResumeDone, Ext, TRUE, TRUE, TRUE);
        (void)PoCallDriver(Ext->Lower, Irp);
        return STATUS_PENDING;

    case RDCU_EHCI_PA_RECORD:
        (void)PoSetPowerState(Ext->Self, DevicePowerState, stack->Parameters.Power.State);
        Ext->DState = state;
        /* fall through: passed down */
    default:
        StartNextAt(Irp, RDCU_EHCI_PATH_PASS, RDCU_EHCI_AT_DISPATCH);
        IoSkipCurrentIrpStackLocation(Irp);
        st = PoCallDriver(Ext->Lower, Irp);
        PowerDone(Ext);
        return st;
    }
}

/* ------------------------------------------------------------------ */
/* The root hub's, a hub's and a composite's FDO (section 5.4.9)        */
/* ------------------------------------------------------------------ */

/* The callback of the device request or query a node FDO made for a held
   system request or query: the system request passed down where it is a
   set or the query succeeded, a failed query completed with its answer
   (question 414); then the rundown released. Context is the system
   request. IRQL: <= DISPATCH_LEVEL; no lock held. */
static VOID NTAPI NodeSysDone(PDEVICE_OBJECT Dev, UCHAR Minor, POWER_STATE State, PVOID Context, PIO_STATUS_BLOCK Status)
{
    PIRP sirp = (PIRP)Context;
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)IoGetCurrentIrpStackLocation(sirp)->DeviceObject->DeviceExtension;
    NTSTATUS st = (Status != NULL) ? Status->Status : STATUS_SUCCESS;

    (void)Dev;
    (void)State;
    PoStartNextPowerIrp(sirp);
    if (Minor == IRP_MN_QUERY_POWER && !NT_SUCCESS(st)) {
        sirp->IoStatus.Status = st;
        IoCompleteRequest(sirp, IO_NO_INCREMENT);
    } else {
        IoSkipCurrentIrpStackLocation(sirp);
        (void)PoCallDriver(ext->Lower, sirp);
    }
    PowerDone(ext);
}

/* The callback of the D0 request for a system request to S0: that request
   completed, then the rundown released. IRQL: <= DISPATCH_LEVEL; no lock
   held. */
static VOID NTAPI NodeD0Done(PDEVICE_OBJECT Dev, UCHAR Minor, POWER_STATE State, PVOID Context, PIO_STATUS_BLOCK Status)
{
    PIRP sirp = (PIRP)Context;
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)IoGetCurrentIrpStackLocation(sirp)->DeviceObject->DeviceExtension;

    (void)Dev;
    (void)Minor;
    (void)State;
    (void)Status;
    PoStartNextPowerIrp(sirp);
    IoCompleteRequest(sirp, IO_NO_INCREMENT);
    PowerDone(ext);
}

/* S0 back from below: D0 requested, the system request completed from its
   callback; where the lower drivers failed or the request cannot be made,
   completed now with their status. IRQL: <= DISPATCH_LEVEL; no lock held. */
static NTSTATUS NTAPI NodeWakeDone(PDEVICE_OBJECT Dev, PIRP Irp, PVOID Context)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Context;
    POWER_STATE ps;

    (void)Dev;
    if (NT_SUCCESS(Irp->IoStatus.Status)) {
        ps.DeviceState = PowerDeviceD0;
        if (NT_SUCCESS(PoRequestPowerIrp(ext->Pdo, IRP_MN_SET_POWER, ps, NodeD0Done, Irp, NULL))) {
            return STATUS_MORE_PROCESSING_REQUIRED;
        }
    }
    PoStartNextPowerIrp(Irp);
    PowerDone(ext);
    return STATUS_SUCCESS;
}

/* The root hub's FDO and the FDO over a hub's or a composite's PDO, each
   its devnode's power policy owner (question 295 (a)): D3 requested at S1
   to S4 and D0 at S0, nothing at S5; a system query for S1 to S4 answered
   by a device query for D3 (question 414); a device request recorded and
   passed to the PDO, which records it. A request that cannot be made lets
   the system request go on (question 298's rule). Each request holds the
   rundown to its last step (question 417). IRQL: PASSIVE_LEVEL
   (DO_POWER_PAGABLE); no lock held. */
static NTSTATUS NodeFdoPower(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    UCHAR minor = stack->MinorFunction;
    POWER_STATE ps;
    NTSTATUS st;

    PowerHold(Ext);
    if (stack->Parameters.Power.Type == SystemPowerState) {
        /* an FDO not started passes every system request and query on
           unchanged, as the controller FDO does (question 414) */
        int act = RdcuEhciNodeSysAction(Ext->Started, minor, (ULONG)stack->Parameters.Power.State.SystemState);

        if (act == RDCU_EHCI_NODE_D3) {
            IoMarkIrpPending(Irp);
            ps.DeviceState = PowerDeviceD3;
            if (!NT_SUCCESS(PoRequestPowerIrp(Ext->Pdo, minor, ps, NodeSysDone, Irp, NULL))) {
                PoStartNextPowerIrp(Irp);
                IoSkipCurrentIrpStackLocation(Irp);
                (void)PoCallDriver(Ext->Lower, Irp);
                PowerDone(Ext);
            }
            return STATUS_PENDING;
        }
        if (act == RDCU_EHCI_NODE_WAKE) {
            IoMarkIrpPending(Irp);
            IoCopyCurrentIrpStackLocationToNext(Irp);
            IoSetCompletionRoutine(Irp, NodeWakeDone, Ext, TRUE, TRUE, TRUE);
            (void)PoCallDriver(Ext->Lower, Irp);
            return STATUS_PENDING;
        }
    }
    if (minor == IRP_MN_SET_POWER && stack->Parameters.Power.Type == DevicePowerState) {
        (void)PoSetPowerState(Ext->Self, DevicePowerState, stack->Parameters.Power.State);
    }
    PoStartNextPowerIrp(Irp);
    IoSkipCurrentIrpStackLocation(Irp);
    st = PoCallDriver(Ext->Lower, Irp);
    PowerDone(Ext);
    return st;
}

/* ------------------------------------------------------------------ */
/* The controller FDO                                                   */
/* ------------------------------------------------------------------ */

/* The descriptors of a start the window is chosen from: the first of the
   list, as many as a controller's function has and more (a window and an
   interrupt; a 64-bit window's two halves are one descriptor). */
#define EHCI_START_RES_MAX  16

/* One partial resource descriptor as the choice of the window reads it
   (RdcuEhciPickWindow; design record 0052, section 5.3). IRQL: any; no
   lock held. */
static void StartRes(const CM_PARTIAL_RESOURCE_DESCRIPTOR *D, RDCU_EHCI_RES *R)
{
    R->Kind = RDCU_WINDOW_NONE;
    R->Low = 0;
    R->High = 0;
    R->Length = 0;
    if (D->Type == CmResourceTypeMemory) {
        R->Kind = RDCU_WINDOW_MEMORY;
        R->Low = D->u.Memory.Start.LowPart;
        R->High = (ULONG)D->u.Memory.Start.HighPart;
        R->Length = D->u.Memory.Length;
    } else if (D->Type == CmResourceTypePort) {
        R->Kind = RDCU_WINDOW_IO;
        R->Low = D->u.Port.Start.LowPart;
        R->High = (ULONG)D->u.Port.Start.HighPart;
        R->Length = D->u.Port.Length;
    }
}

/* The PCI window picker only uses the first full resource descriptor.
   The failure record can still report an interrupt elsewhere in the list.
   IRQL: any; no lock held. */
static const CM_PARTIAL_RESOURCE_DESCRIPTOR *StartInterrupt(const CM_RESOURCE_LIST *List)
{
    const CM_FULL_RESOURCE_DESCRIPTOR *full;
    const CM_PARTIAL_RESOURCE_DESCRIPTOR *d;
    ULONG i, j;

    if (List == NULL) {
        return NULL;
    }
    full = List->List;
    for (i = 0; i < List->Count; i++) {
        d = full->PartialResourceList.PartialDescriptors;
        for (j = 0; j < full->PartialResourceList.Count; j++) {
            if (d->Type == CmResourceTypeInterrupt) {
                return d;
            }
            if (d->Type == CmResourceTypeDeviceSpecific) {
                /* The payload follows the last partial descriptor. */
                d = (const CM_PARTIAL_RESOURCE_DESCRIPTOR *)
                    ((const UCHAR *)(d + 1) + d->u.DeviceSpecificData.DataSize);
            } else {
                d++;
            }
        }
        full = (const CM_FULL_RESOURCE_DESCRIPTOR *)d;
    }
    return NULL;
}

#ifndef CM_RESOURCE_INTERRUPT_MESSAGE
#define CM_RESOURCE_INTERRUPT_MESSAGE 2
#endif

/* The grant is kept on the FDO because CoreAdd can run after the start
   IRP is gone. IRQL: any; caller owns the start, no lock held. */
static void StartInterruptGrant(PRDCU_EHCI_EXT Ext, const CM_RESOURCE_LIST *Raw, const CM_RESOURCE_LIST *Translated)
{
    const CM_PARTIAL_RESOURCE_DESCRIPTOR *raw = StartInterrupt(Raw);
    const CM_PARTIAL_RESOURCE_DESCRIPTOR *tr = StartInterrupt(Translated);

    typedef char IntLatchedMatchesKit[(RDCU_EHCI_INT_LATCHED == CM_RESOURCE_INTERRUPT_LATCHED) ? 1 : -1];
    typedef char IntSharedMatchesKit[(RDCU_EHCI_INT_SHARE_SHARED == CmResourceShareShared) ? 1 : -1];
    int latched, shared;

    Ext->IntGranted = tr != NULL;
    Ext->IntMessage = (raw != NULL && (raw->Flags & CM_RESOURCE_INTERRUPT_MESSAGE) != 0) ||
                      (tr != NULL && (tr->Flags & CM_RESOURCE_INTERRUPT_MESSAGE) != 0);
    Ext->IntVector = 0;
    Ext->IntIrql = 0;
    Ext->IntAffinity = 0;
    Ext->IntMode = LevelSensitive;
    Ext->IntShared = FALSE;
    if (tr != NULL && !Ext->IntMessage) {
        RdcuEhciIrqParameters(tr->Flags, tr->ShareDisposition, &latched, &shared);
        Ext->IntVector = tr->u.Interrupt.Vector;
        Ext->IntIrql = (KIRQL)tr->u.Interrupt.Level;
        Ext->IntAffinity = tr->u.Interrupt.Affinity;
        Ext->IntMode = latched ? Latched : LevelSensitive;
        Ext->IntShared = (BOOLEAN)shared;
    }

    Ext->SfrIntFlags = 0;
    Ext->SfrIntLevel = raw != NULL ? raw->u.Interrupt.Level : 0;
    Ext->SfrIntVector = tr != NULL ? tr->u.Interrupt.Vector : 0;
    if (raw != NULL || tr != NULL) {
        Ext->SfrIntFlags = RDCU_SFR_F_INTERRUPT;
        if (Ext->IntMessage) {
            Ext->SfrIntFlags |= RDCU_SFR_F_MESSAGE;
            /* As in hcdParseResources, the raw message count is in
               Level[31:16] in the older kits' descriptor layout. */
            Ext->SfrIntLevel = (Ext->SfrIntLevel >> 16) & 0xFFFFUL;
        }
    }
}

/* Complete a failed start (design record 0261). STEP_NONE keeps the
   record CoreAdd already wrote. Other steps record Win, if supplied.
   On Windows 98 SE and ME, where Plug
   and Play keeps the FDO after a failed start, the door's names and the
   door opened, as a stop leaves them, so the USB Tree can read the log
   (the driver's one text ring); then the IRP completed. IRQL:
   PASSIVE_LEVEL; no lock held. */
static NTSTATUS FdoStartFailed(PRDCU_EHCI_EXT Ext, PIRP Irp, NTSTATUS Status, ULONG_PTR Information, ULONG Step,
                               ULONG Detail, const RDCU_EHCI_RES *Win)
{
    if (Step != RDCU_SFR_STEP_NONE) {
        RdcuEhciOsStartRecord(Ext, Step, (ULONG)Status, Detail, Win);
    }
    if (RdcuPlatIsVmm()) {
        RdcuEhciDoorCtrlFailed(Ext);
    }
    return Complete(Irp, Status, Information);
}

/* Withdraw the row only after core cleanup has finished using it.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
static void StartLeaveSlot(PRDCU_EHCI_EXT Ext)
{
    (void)InterlockedExchange(&Ext->TakeOverPending, 0);
    Ext->IntDxDropped = FALSE;
    Ext->IntLineRefused = FALSE;
    RdcuEhciOwnedLeaveSlot(Ext->Slot);
    RdcuEhciOwnedSweepAll();
    Fdos[Ext->Slot - 1] = NULL;
    Ext->Slot = 0;
    Ext->Started = FALSE;
}

/* The start, the stack below started first: the controller's register
   window, its first memory resource or, where it has none, its first port
   resource (a UHCI's; design record 0052, section 5.3; RdcuEhciPickWindow),
   joins the set whose ports the core may reach with its kind, the settings
   are read again, the controller is made and started (CoreAdd), and
   the root hub's PDO is made and reported. A window refused is logged and
   the start answered STATUS_DEVICE_CONFIGURATION_ERROR, as a missing
   memory window was before.
   IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS FdoStart(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PCM_RESOURCE_LIST raw = stack->Parameters.StartDevice.AllocatedResources;
    PCM_RESOURCE_LIST tr = stack->Parameters.StartDevice.AllocatedResourcesTranslated;
    RDCU_EHCI_RES rres[EHCI_START_RES_MAX];
    RDCU_EHCI_RES tres[EHCI_START_RES_MAX];
    ULONG n = 0;
    ULONG i;
    ULONG kind;
    ULONG pick;
    ULONG coex;
    ULONG initState;
    BOOLEAN wait;
    NTSTATUS st;

    /* Beside WINUSB's NT driver (design record 0061, section 7; questions
       1437 and 1457 to 1460): on NT 3.1 to 4.0 a controller is not taken
       while that driver is loaded, asked again at every start; the start
       fails unforwarded, before anything is touched, and the log says
       why. */
    StartInterruptGrant(Ext, raw, tr);
    coex = RdcuCoexLook(OnNt ? 1UL : 0UL, &st);
    if (!RdcuCoexTakes(coex)) {
        UsbLog(LOG_ERR, "controller start refused: %s (verdict %x, status %x)\n", RdcuCoexWhy(coex), coex, st);
        return FdoStartFailed(Ext, Irp, STATUS_DEVICE_CONFIGURATION_ERROR, 0, RDCU_SFR_STEP_REFUSED, coex, NULL);
    }
    st = ForwardAndWait(Ext, Irp);
    if (!NT_SUCCESS(st)) {
        return FdoStartFailed(Ext, Irp, st, Irp->IoStatus.Information, RDCU_SFR_STEP_LOWER, 0, NULL);
    }
    if (raw != NULL && tr != NULL && raw->Count >= 1 && tr->Count >= 1) {
        PCM_PARTIAL_RESOURCE_LIST rl = &raw->List[0].PartialResourceList;
        PCM_PARTIAL_RESOURCE_LIST tl = &tr->List[0].PartialResourceList;

        n = (rl->Count < tl->Count) ? rl->Count : tl->Count;
        if (n > EHCI_START_RES_MAX) {
            n = EHCI_START_RES_MAX;
        }
        for (i = 0; i < n; i++) {
            StartRes(&rl->PartialDescriptors[i], &rres[i]);
            StartRes(&tl->PartialDescriptors[i], &tres[i]);
        }
    }
    pick = RdcuEhciPickWindow(rres, tres, n, RdcuPlatIsVmm(), &i, &kind);
    if (pick != RDCU_EHCI_PICK_OK) {
        const RDCU_EHCI_RES *win = NULL;

        if (pick != RDCU_EHCI_PICK_NONE && i < n) {
            win = &rres[i];
            /* If the raw address was usable, report the translated address
               that caused the refusal. The Tree displays both halves together. */
            if (pick == RDCU_EHCI_PICK_HIGH && rres[i].High == 0 && rres[i].Low != 0) {
                win = &tres[i];
            }
        }
        UsbLog(LOG_ERR, "the controller's start gave no usable register window (%u: %s)\n", pick,
               pick == RDCU_EHCI_PICK_NONE ? "neither memory nor ports" :
               pick == RDCU_EHCI_PICK_HIGH ? "memory at 0 or above 4 GB" :
               pick == RDCU_EHCI_PICK_PORT_XLATE ? "ports not translated to themselves" : "ports outside 1 to FFFFh");
        return FdoStartFailed(Ext, Irp, STATUS_DEVICE_CONFIGURATION_ERROR, 0,
                              n == 0 ? RDCU_SFR_STEP_RES_NONE : RDCU_SFR_STEP_RES_NO_MEMORY, pick,
                              win);
    }
    Ext->WinKind = kind;
    Ext->MmioRaw = rres[i].Low;
    Ext->MmioLen = rres[i].Length;
    Ext->MmioTranslated.LowPart = tres[i].Low;
    Ext->MmioTranslated.HighPart = (LONG)tres[i].High;

#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    /* The test build's forced failed start, before the controller joins the
       owned set so the failure unwinds as the busy refusal below does: the
       record and Code 10 (on 98 SE and ME the door stays open so the log
       can be read). */
    if (RdcuEhciOsQemuStartFailLate() != 0) {
        UsbLog(LOG_INFO, "controller start refused: RdcUsbQemuStartFailLate\n");
        return FdoStartFailed(Ext, Irp, STATUS_UNSUCCESSFUL, 0, RDCU_SFR_STEP_OTHER, RDCU_SFR_AT_TEST,
                              ExtWindow(Ext, &rres[0]));
    }
#endif
    if (!CoreEnter(CoreRequest)) {
        return FdoStartFailed(Ext, Irp, STATUS_IO_TIMEOUT, 0, RDCU_SFR_STEP_OTHER, RDCU_SFR_AT_BUSY,
                              ExtWindow(Ext, &rres[0]));
    }
    Ext->Slot = RdcuEhciOwnedJoin(Ext->MmioRaw, Ext->MmioLen, Ext->MmioTranslated, Ext->WinKind);
    if (Ext->Slot == 0) {
        CoreLeave();
        UsbLog(LOG_ERR, "more controllers than this driver serves (%u)\n", (ULONG)RDCU_EHCI_HC_MAX);
        return FdoStartFailed(Ext, Irp, STATUS_INSUFFICIENT_RESOURCES, 0, RDCU_SFR_STEP_OTHER, RDCU_SFR_AT_SLOTS,
                              ExtWindow(Ext, &rres[0]));
    }
    /* On VMM, power dispatch must see preparation before the started
       FDO is published and throughout the configuration and state reads. */
    if (RdcuPlatIsVmm()) {
        (void)InterlockedExchange(&Ext->TakeOverPending, 4);
    }
    Ext->DState = RDCU_EHCI_D0;
    Ext->Started = TRUE;
    Fdos[Ext->Slot - 1] = Ext;
    RdcuEhciOsReadConfig(Ext->Pdo);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    Ext->TakeOverHold = RdcuEhciQemuTakeOverHold;
#endif
    RdcuEhciOsReadOwn();
    UsbLog(LOG_INFO, "controller start: registers at %08x, %u bytes of %s\n", Ext->MmioRaw, Ext->MmioLen,
           Ext->WinKind == RDCU_WINDOW_IO ? "ports" : "memory");
    initState = VmmInitState;
    wait = (BOOLEAN)RdcuEhciTakeOverWait(RdcuPlatIsVmm(), initState, RDCU_EHCI_TAKE_OVER_HOLD(Ext));
    if (wait) {
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        if (Ext->TakeOverHold != 0) {
            UsbLog(LOG_INFO, "controller take-over held: RdcUsbQemuTakeOverHold\n");
        }
#endif
        Ext->PciKnown = FALSE;
        UsbLog(LOG_INFO, "controller take-over deferred: registers at %08x, VMM state %08x\n",
               Ext->MmioRaw, initState);
    } else if (!RdcuPlatIsVmm() || InterlockedCompareExchange(&Ext->TakeOverPending, 0, 4) == 4) {
        if (!CoreAdd(Ext)) {
            StartLeaveSlot(Ext);
            CoreLeave();
            RdcuEhciDoorCtrlStop(Ext);
            return FdoStartFailed(Ext, Irp, STATUS_DEVICE_CONFIGURATION_ERROR, 0,
                                  RDCU_SFR_STEP_NONE, 0, NULL);
        }
    } else {
        /* Cancellation won: leave it for the worker and publish no hub. */
        wait = TRUE;
        Ext->PciKnown = FALSE;
    }
    PowerAtStart(Ext);
    CoreLeave();

    /* its names, interface and SymbolicName; the door opened (design
       record 0020, sections 3.1 and 7.1) */
    RdcuEhciDoorCtrlStart(Ext);
    if (wait) {
        /* Publish the open door to the worker with the interlocked arm.
           The power path may have already cancelled the preparation. */
        (void)InterlockedCompareExchange(&Ext->TakeOverPending, 1, 4);
        KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
    } else {
        RootHubCreate(Ext);
        if (Ext->RootHub != NULL) {
            IoInvalidateDeviceRelations(Ext->Pdo, BusRelations);
        }
    }
    return Complete(Irp, STATUS_SUCCESS, 0);
}

/* The stop, a surprise removal or the remove of a started controller: the
   pending take-over cancelled, CoreRemove called, then the row swept
   out of the set whose ports the core may reach. Gone
   marks a controller that is no longer on the bus, which the core then
   does not touch (RdcuCtlStop's gone); Point the PnP request
   (RDCU_EHCI_HB_*), for the hand-back's rule (section 5.3.1). IRQL:
   PASSIVE_LEVEL; no lock held. */
static void FdoStop(PRDCU_EHCI_EXT Ext, BOOLEAN Gone, int Point)
{
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    LONG pending;
#endif

    RdcuEhciCoreEnterRundown();
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    pending = InterlockedExchange(&Ext->TakeOverPending, 0);
    if (pending == 1 || pending == 4) {
        UsbLog(LOG_INFO, "controller take-over cancelled: %s\n",
               Point == RDCU_EHCI_HB_STOP ? "stop" :
               Point == RDCU_EHCI_HB_SURPRISE ? "surprise removal" : "remove");
    }
#else
    (void)InterlockedExchange(&Ext->TakeOverPending, 0);
#endif
    if (Ext->Started) {
        UsbLog(LOG_INFO, "controller stop: registers at %08x%s\n", Ext->MmioRaw, Gone ? ", gone from the bus" : "");
        /* CoreRemove disconnects before the sweep hides the port window. */
        CoreRemove(Ext, Gone, Point);
        StartLeaveSlot(Ext);
    }
    CoreLeave();
}

/* The root hub given in BusRelations, after whatever a filter above put
   there. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS FdoBusRelations(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PDEVICE_RELATIONS old = (PDEVICE_RELATIONS)Irp->IoStatus.Information;
    PDEVICE_RELATIONS rel;
    ULONG count;
    ULONG i;

    if (Ext->RootHub == NULL || !Ext->Started || Ext->TakeOverPending != 0) {
        return PassDown(Ext, Irp);
    }
    count = (old != NULL) ? old->Count : 0;
    rel = (PDEVICE_RELATIONS)ExAllocatePoolWithTag(NonPagedPool, sizeof(DEVICE_RELATIONS) + count * sizeof(PDEVICE_OBJECT), RDCU_EHCI_TAG);
    if (rel == NULL) {
        return Complete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    for (i = 0; i < count; i++) {
        rel->Objects[i] = old->Objects[i];
    }
    rel->Objects[count] = Ext->RootHub;
    rel->Count = count + 1;
    ObReferenceObject(Ext->RootHub);
    ((PRDCU_EHCI_EXT)Ext->RootHub->DeviceExtension)->Reported = TRUE;
    if (old != NULL) {
        ExFreePool(old);
    }
    Irp->IoStatus.Information = (ULONG_PTR)rel;
    Irp->IoStatus.Status = STATUS_SUCCESS;
    return PassDown(Ext, Irp);
}

/* The capabilities as the PCI bus driver fills them, passed up unchanged;
   its DeviceState table kept for the power path (section 5.4.2) and
   logged (section 5.4.10). IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS FdoCapabilities(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PDEVICE_CAPABILITIES caps = IoGetCurrentIrpStackLocation(Irp)->Parameters.DeviceCapabilities.Capabilities;
    NTSTATUS st;
    ULONG i;

    st = ForwardAndWait(Ext, Irp);
    if (NT_SUCCESS(st)) {
        for (i = 0; i < RDCU_EHCI_S_MAX; i++) {
            Ext->DevState[i] = (ULONG)caps->DeviceState[i];
        }
        UsbLog(LOG_INFO, "power: the PDO's DeviceState S0 to S5: %u %u %u %u %u %u (1 D0 to 4 D3, 0 unspecified)\n",
               Ext->DevState[1], Ext->DevState[2], Ext->DevState[3], Ext->DevState[4], Ext->DevState[5],
               Ext->DevState[6]);
    }
    return Complete(Irp, st, Irp->IoStatus.Information);
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS FdoPnp(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS st;

    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
        return FdoStart(Ext, Irp);

    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
        Irp->IoStatus.Status = STATUS_SUCCESS;
        return PassDown(Ext, Irp);

    case IRP_MN_STOP_DEVICE:
        RdcuEhciDoorCtrlStop(Ext);
        FdoStop(Ext, FALSE, RDCU_EHCI_HB_STOP);
        Irp->IoStatus.Status = STATUS_SUCCESS;
        return PassDown(Ext, Irp);

    case IRP_MN_SURPRISE_REMOVAL:
        Ext->Removed = TRUE;
        RdcuEhciDoorCtrlStop(Ext);
        FdoStop(Ext, TRUE, RDCU_EHCI_HB_SURPRISE);
        Irp->IoStatus.Status = STATUS_SUCCESS;
        return PassDown(Ext, Irp);

    case IRP_MN_REMOVE_DEVICE:
        /* no power request of this FDO is in progress from here on
           (question 417) */
        PowerDrain(Ext);
        /* the names deleted, the door closed and drained before the root
           hub is orphaned and the FDO deleted (design record 0020, section
           6.3) */
        RdcuEhciDoorCtrlRemove(Ext);
        FdoStop(Ext, Ext->Removed, Ext->Removed ? RDCU_EHCI_HB_SURPRISE : RDCU_EHCI_HB_REMOVE);
        RootHubDrop(Ext);
        Irp->IoStatus.Status = STATUS_SUCCESS;
        st = PassDown(Ext, Irp);
        IoDetachDevice(Ext->Lower);
        IoDeleteDevice(Ext->Self);
        return st;

    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (stack->Parameters.QueryDeviceRelations.Type == BusRelations) {
            return FdoBusRelations(Ext, Irp);
        }
        return PassDown(Ext, Irp);

    case IRP_MN_QUERY_CAPABILITIES:
        return FdoCapabilities(Ext, Irp);

    case IRP_MN_QUERY_PNP_DEVICE_STATE:
        /* A failure reported after the start IRP completed. */
        if (!Ext->PowerFailed) {
            return PassDown(Ext, Irp);
        }
        st = ForwardAndWait(Ext, Irp);
        if (!NT_SUCCESS(st)) {
            Irp->IoStatus.Information = 0;
        }
        return Complete(Irp, STATUS_SUCCESS, Irp->IoStatus.Information | PNP_DEVICE_FAILED);

    default:
        return PassDown(Ext, Irp);
    }
}

/* The root hub's FDO, and the FDO over a hub's or a composite's PDO: this
   driver again over its own PDO. BusRelations is the tree's devnodes under
   that PDO (rdcu_ehci_tree.c); at the remove, those devnodes are dropped
   first; everything else goes down to the PDO. IRQL: PASSIVE_LEVEL; no
   lock held. */
static NTSTATUS RootHubFdoPnp(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS st;

    switch (stack->MinorFunction) {
    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (stack->Parameters.QueryDeviceRelations.Type == BusRelations) {
            st = RdcuEhciTreeRelations(Ext->Pdo, Irp);
            if (!NT_SUCCESS(st)) {
                return Complete(Irp, st, 0);
            }
        }
        return PassDown(Ext, Irp);

    case IRP_MN_START_DEVICE:
        st = ForwardAndWait(Ext, Irp);
        /* started: its power path acts as policy owner from here on */
        Ext->Started = (BOOLEAN)NT_SUCCESS(st);
        if (NT_SUCCESS(st)) {
            /* a root hub's or a hub's names and interface; its door opened
               (design record 0020, sections 3.2 and 7.1) */
            st = RdcuEhciDoorHubStart(Ext);
            Ext->Started = (BOOLEAN)NT_SUCCESS(st);
        }
        return Complete(Irp, st, Irp->IoStatus.Information);

    case IRP_MN_STOP_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
        Ext->Started = FALSE;
        RdcuEhciDoorHubStop(Ext);
        Irp->IoStatus.Status = STATUS_SUCCESS;
        return PassDown(Ext, Irp);

    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
        Irp->IoStatus.Status = STATUS_SUCCESS;
        return PassDown(Ext, Irp);

    case IRP_MN_REMOVE_DEVICE:
        Ext->Started = FALSE;
        PowerDrain(Ext);
        RdcuEhciDoorHubRemove(Ext);
        RdcuEhciTreeDropChildren(Ext->Pdo);
        Irp->IoStatus.Status = STATUS_SUCCESS;
        st = PassDown(Ext, Irp);
        IoDetachDevice(Ext->Lower);
        IoDeleteDevice(Ext->Self);
        return st;

    default:
        return PassDown(Ext, Irp);
    }
}

/* ------------------------------------------------------------------ */
/* Dispatch                                                             */
/* ------------------------------------------------------------------ */

/* IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS NTAPI DispatchPnp(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Dev->DeviceExtension;

    switch (ext->Kind) {
    case RDCU_EHCI_KIND_FDO:
        return FdoPnp(ext, Irp);
    case RDCU_EHCI_KIND_RH_PDO:
        return RootHubPdoPnp(ext, Irp);
    case RDCU_EHCI_KIND_DEV_PDO:
    case RDCU_EHCI_KIND_HUB_PDO:
    case RDCU_EHCI_KIND_COMP_PDO:
        return RdcuEhciTreePdoPnp(ext, Irp);
    default:
        return RootHubFdoPnp(ext, Irp);
    }
}

/* Whether a device object is one of the device layer's PDOs. IRQL: any;
   no lock held. */
static BOOLEAN IsTreePdo(PRDCU_EHCI_EXT Ext)
{
    return (BOOLEAN)(Ext->Kind == RDCU_EHCI_KIND_DEV_PDO || Ext->Kind == RDCU_EHCI_KIND_HUB_PDO ||
                     Ext->Kind == RDCU_EHCI_KIND_COMP_PDO);
}

/* Power: the controller FDO's (section 5.4.2), the root hub's, a hub's
   and a composite's FDO's (section 5.4.9); the root hub's PDO and the
   device layer's PDOs answer theirs. IRQL: PASSIVE_LEVEL
   (DO_POWER_PAGABLE); no lock held. */
static NTSTATUS NTAPI DispatchPower(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Dev->DeviceExtension;

    if (ext->Kind == RDCU_EHCI_KIND_RH_PDO) {
        return RootHubPdoPower(ext, Irp);
    }
    if (IsTreePdo(ext)) {
        return RdcuEhciTreePdoPower(ext, Irp);
    }
    if (ext->Kind == RDCU_EHCI_KIND_FDO) {
        return FdoPower(ext, Irp);
    }
    return NodeFdoPower(ext, Irp);
}

/* WMI and anything else sent to this driver: down the stack from an FDO,
   completed as it came at a PDO. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS NTAPI DispatchOther(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Dev->DeviceExtension;

    if (ext->Kind == RDCU_EHCI_KIND_RH_PDO || IsTreePdo(ext)) {
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
    return PassDown(ext, Irp);
}

/* The URBs and port requests a class driver sends its device's PDO, to the
   device layer (usbdi.c through rdcu_ehci_tree.c); down the stack from an
   FDO; completed as they came at the root hub's PDO. IRQL: <=
   DISPATCH_LEVEL (a class driver may send these at DISPATCH_LEVEL); no lock
   held. */
static NTSTATUS NTAPI DispatchInternal(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Dev->DeviceExtension;

    if (IsTreePdo(ext)) {
        return RdcuEhciTreePdoInternal(ext, Irp);
    }
    if (ext->Kind == RDCU_EHCI_KIND_RH_PDO) {
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
    return PassDown(ext, Irp);
}

/* A controller's PDO (an EHCI's, or on the older systems a UHCI's or an
   OHCI's), or this driver's own root hub, hub or composite PDO, which the
   INF binds to this driver again. IRQL:
   PASSIVE_LEVEL; no lock held. */
static NTSTATUS NTAPI AddDevice(PDRIVER_OBJECT Driver, PDEVICE_OBJECT Pdo)
{
    PDEVICE_OBJECT fdo;
    PRDCU_EHCI_EXT ext;
    ULONG kind = RDCU_EHCI_KIND_FDO;
    ULONG serial = 0;
    WCHAR nameBuf[40];
    UNICODE_STRING name;
    PUNICODE_STRING named = NULL;
    NTSTATUS st;

    if (Pdo->DriverObject == Driver) {
        ULONG below = ((PRDCU_EHCI_EXT)Pdo->DeviceExtension)->Kind;

        if (below == RDCU_EHCI_KIND_RH_PDO) {
            kind = RDCU_EHCI_KIND_RH_FDO;
        } else if (below == RDCU_EHCI_KIND_HUB_PDO || below == RDCU_EHCI_KIND_COMP_PDO) {
            kind = RDCU_EHCI_KIND_NODE_FDO;
        } else {
            /* a device PDO is Windows' class drivers', never this driver's */
            return STATUS_INVALID_DEVICE_REQUEST;
        }
    }
    if (kind == RDCU_EHCI_KIND_FDO) {
        /* named, so that its \DosDevices names have a target (design
           record 0020, section 3.1) */
        serial = (ULONG)InterlockedIncrement(&FdoSerial);
        st = RdcuEhciDoorCtrlName(serial, &name, nameBuf, sizeof(nameBuf) / sizeof(nameBuf[0]));
        if (!NT_SUCCESS(st)) {
            return st;
        }
        named = &name;
    }
    st = IoCreateDevice(Driver, sizeof(RDCU_EHCI_EXT), named,
                        kind == RDCU_EHCI_KIND_FDO ? FILE_DEVICE_CONTROLLER : FILE_DEVICE_BUS_EXTENDER,
                        0, FALSE, &fdo);
    if (!NT_SUCCESS(st)) {
        return st;
    }
    ext = (PRDCU_EHCI_EXT)fdo->DeviceExtension;
    ext->Kind = kind;
    ext->FdoSerial = serial;
    RdcuEhciDoorFdoInit(ext);
    ext->Self = fdo;
    ext->Pdo = Pdo;
    ext->DState = RDCU_EHCI_D0;
    ext->PowerRefs = 1;
    KeInitializeEvent(&ext->PowerIdle, NotificationEvent, FALSE);
    ext->Lower = IoAttachDeviceToDeviceStack(fdo, Pdo);
    if (ext->Lower == NULL) {
        IoDeleteDevice(fdo);
        return STATUS_NO_SUCH_DEVICE;
    }
    fdo->Flags |= DO_POWER_PAGABLE;
    fdo->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}

/* The unload, every device gone: queued jobs and PCI PDO completions
   finished, the worker ends, and the contiguous memory goes back unless a controller
   kept it. Each controller left the core at its FDO's stop or remove
   (CoreRemove); one whose memory is kept keeps its host state for the
   run. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID NTAPI Unload(PDRIVER_OBJECT Driver)
{
    LARGE_INTEGER t;
    ULONG freed;

    (void)Driver;
    while (RdcuEhciJobs != 0) {
        t.QuadPart = -(LONGLONG)(10 * 10000);
        KeDelayExecutionThread(KernelMode, FALSE, &t);
    }
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    WatchStop();
#endif
    InterlockedExchange((PLONG)&Stopping, 1);
    KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
    if (WorkerHandle != NULL) {
        if (OnNt) {
            (void)ZwWaitForSingleObject(WorkerHandle, FALSE, NULL);
        } else {
            (void)KeWaitForSingleObject(&WorkerExited, Executive, KernelMode, FALSE, NULL);
        }
        ZwClose(WorkerHandle);
        WorkerHandle = NULL;
    }
    /* the DPCs' last runs, the worker ended and every controller gone
       (design record 0023, section 5.1) */
    PollStop();
    freed = RdcuEhciDmaFreeAll();
    UsbLog(LOG_INFO, "unloaded: %u contiguous block(s) given back, %u devnode(s) left\n", freed, RdcuEhciTreeCount());
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT Driver, PUNICODE_STRING RegistryPath)
{
    NTSTATUS st;
    ULONG i;
    int side;

    /* The platform's facts first, with no path too (0 and 0; design record
       0025, sections 9.2 and 9.3). */
    RDCU_PLAT_INIT_PATH(RegistryPath);
    RdcuEhciDriver = Driver;
    if (!RdcuEhciOsInit()) {
        return STATUS_UNSUCCESSFUL;
    }
    /* The text ring before the first line, so that the export holds every
       line UsbLog and UsbHexDump make, each put once by the shared layer's
       tap before it goes to the debugger (rdc-usb-core's usblogx.h; its
       record 0060, section 8). A refused set-up leaves the tap unset and
       the export without a text section. */
    if (RdcuLogSetup(LogRing, sizeof(LogRing)) == RDCU_OK) {
        UsbLogTap = RdcuLogPut;
    }
    /* Unsure, neither kernel, the load is refused: OnNt's other side is the
       98 SE and ME paths (the worker's chained end, the event's join, the
       cancelled status without its error bit), which an unsure answer
       would take on NT (RdcuEhciPlatSide; question 1335). Nothing is held
       yet. */
    side = RdcuEhciPlatSide(RdcuPlatIsVmm(), RdcuPlatIsNt());
    if (side == RDCU_EHCI_PLAT_REFUSE) {
        UsbLog(LOG_ERR, "the kernel is not known (plat.facts %08x): not loaded\n", (ULONG)RdcuPlatFacts());
        return STATUS_UNSUCCESSFUL;
    }
    OnNt = (side == RDCU_EHCI_PLAT_NT) ? TRUE : FALSE;
    QuietDeferral = (side == RDCU_EHCI_PLAT_VMM) ? 1 : 0;
    KeInitializeSpinLock(&CoreGate);
    KeInitializeEvent(&WorkerExited, NotificationEvent, FALSE);
    /* the system's own cancelled status: 0xC0010000 on 2000 and XP (the
       NT kernel), 0x00010000 on 98 SE and ME (rdcu_ehci_usbdi.h) */
    RdcuEhciCanceled = OnNt ? (USBD_STATUS)0xC0010000L : (USBD_STATUS)0x00010000L;
    RdcuEhciTreeInit();
    RdcuEhciDoorInit(OnNt);

    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) {
        Driver->MajorFunction[i] = DispatchOther;
    }
    /* the user-mode door (design record 0020, section 4.1) */
    Driver->MajorFunction[IRP_MJ_CREATE] = RdcuEhciDoorCreateClose;
    Driver->MajorFunction[IRP_MJ_CLOSE] = RdcuEhciDoorCreateClose;
    Driver->MajorFunction[IRP_MJ_CLEANUP] = RdcuEhciDoorCleanup;
    Driver->MajorFunction[IRP_MJ_DEVICE_CONTROL] = RdcuEhciDoorControl;
    Driver->MajorFunction[IRP_MJ_PNP] = DispatchPnp;
    Driver->MajorFunction[IRP_MJ_POWER] = DispatchPower;
    Driver->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL] = DispatchInternal;
    Driver->DriverExtension->AddDevice = AddDevice;
    Driver->DriverUnload = Unload;

    /* DriverEntry and the unload both run in the system process, whose
       handle table holds the handle. */
    st = PsCreateSystemThread(&WorkerHandle, THREAD_ALL_ACCESS, NULL, NULL, NULL, WorkerThread, NULL);
    if (!NT_SUCCESS(st)) {
        WorkerHandle = NULL;
        UsbLog(LOG_ERR, "the worker thread could not be made (%x)\n", st);
        return st;
    }
    PollStart();
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    WatchStart();
#endif
    UsbLog(LOG_INFO, "rdcuehci.sys loaded: EHCI host controllers and their devices (design records 0015 and 0016)\n");
    /* The kernel's facts, as read above (design record 0025, section 6;
       question 1336). */
    UsbLog(LOG_INFO, "plat.facts %08x\n", (ULONG)RdcuPlatFacts());
    return STATUS_SUCCESS;
}
