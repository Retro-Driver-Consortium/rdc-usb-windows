/*
 * n5_main.c - xhcinet.sys's entry, initialisation, halt, OIDs and power
 * (design record 35 sections 7.3, 7.5 to 7.7 and 8.3; task 45.59 step
 * S6). The data path is n5_data.c, the interface glue n5_cm.c.
 *
 * IRQL: as each function says; NDIS's own contract for each handler.
 */

#include "rdcunet.h"
#include "../../rdcu_version.h"
#include "rdcuplat.h"
#include "rdcuplatp.h"
#if defined(_M_IX86)
#define RDCU_READ_9X_VERSION
#define RDCU_N5_READ_VMM_VERSION
#include "rdcu_n5_fe.h"
#endif

#if defined(XHCI_FLAVOUR_QEMU)
#define NET_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_QEMU"
#elif defined(XHCI_FLAVOUR_RELEASE)
#define NET_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_RELEASE"
#else
#error "no build flavour was defined. src/net/ndis5/sources derives XHCI_FLAVOUR_RELEASE or _QEMU from BUILD_ALT_DIR; build through scripts\build-driver.cmd."
#endif

static volatile const char netFlavourMarker[] = NET_FLAVOUR_NAME;
static volatile const char netVersionString[] = "rdcunet " XHCI_VER_STR;

#if defined(NDIS51_MINIPORT)
#define NET_NDIS_MAJOR  5
#define NET_NDIS_MINOR  1
#else
#define NET_NDIS_MAJOR  5
#define NET_NDIS_MINOR  0
#endif

#define NET_VENDOR_DESC "Thunderbolt networking (RDC)"

static NDIS_HANDLE netWrapper;

/*
 * An event wait that returns only once the event is signalled: Windows
 * 98 can return from KeWaitForSingleObject unsatisfied
 * (docs/usb-xhci-info/win98-wdm.md), and every caller here frees or
 * reuses what the signaller holds. IRQL: PASSIVE_LEVEL.
 * Takes no lock; none may be held (a wait).
 */
static VOID netWait(PVOID object)
{
    while (KeWaitForSingleObject(object, Executive, KernelMode, FALSE,
                                 NULL) != STATUS_SUCCESS) {
        NdisMSleep(1000);
    }
}

static const NDIS_OID netOids[] = {
    OID_GEN_SUPPORTED_LIST,
    OID_GEN_HARDWARE_STATUS,
    OID_GEN_MEDIA_SUPPORTED,
    OID_GEN_MEDIA_IN_USE,
    OID_GEN_MAXIMUM_LOOKAHEAD,
    OID_GEN_MAXIMUM_FRAME_SIZE,
    OID_GEN_LINK_SPEED,
    OID_GEN_TRANSMIT_BUFFER_SPACE,
    OID_GEN_RECEIVE_BUFFER_SPACE,
    OID_GEN_TRANSMIT_BLOCK_SIZE,
    OID_GEN_RECEIVE_BLOCK_SIZE,
    OID_GEN_VENDOR_ID,
    OID_GEN_VENDOR_DESCRIPTION,
    OID_GEN_VENDOR_DRIVER_VERSION,
    OID_GEN_CURRENT_PACKET_FILTER,
    OID_GEN_CURRENT_LOOKAHEAD,
    OID_GEN_DRIVER_VERSION,
    OID_GEN_MAXIMUM_TOTAL_SIZE,
    OID_GEN_PROTOCOL_OPTIONS,
    OID_GEN_MAC_OPTIONS,
    OID_GEN_MEDIA_CONNECT_STATUS,
    OID_GEN_MAXIMUM_SEND_PACKETS,
    OID_GEN_XMIT_OK,
    OID_GEN_RCV_OK,
    OID_GEN_XMIT_ERROR,
    OID_GEN_RCV_ERROR,
    OID_GEN_RCV_NO_BUFFER,
    OID_802_3_PERMANENT_ADDRESS,
    OID_802_3_CURRENT_ADDRESS,
    OID_802_3_MULTICAST_LIST,
    OID_802_3_MAXIMUM_LIST_SIZE,
    OID_802_3_RCV_ERROR_ALIGNMENT,
    OID_802_3_XMIT_ONE_COLLISION,
    OID_802_3_XMIT_MORE_COLLISIONS,
    OID_PNP_CAPABILITIES,
    OID_PNP_QUERY_POWER,
    OID_PNP_SET_POWER
};

/*
 * Live adapters, from a successful initialisation to the start of the
 * halt: Query and Set check their context here first, so a late call
 * after a halt never touches a freed adapter (a Windows 98 SE NDIS
 * ordering the usb-wdm-free cdcnet record reports for an
 * NDIS 5 WDM miniport there).
 */
static PNET_ADAPTER netLive[NET_LIVE_MAX];
static NDIS_SPIN_LOCK netLiveLock;

/* The slot holding `a` given `with`: 1 when one held it, 0 when none did
 * (every slot taken, for an insertion). IRQL: <= DISPATCH_LEVEL (a spin
 * lock); takes netLiveLock, a leaf, calling nothing under it; no lock held
 * by its callers (netInitialize, netHalt). */
static ULONG netLiveSet(PNET_ADAPTER a, PNET_ADAPTER with)
{
    ULONG i;
    ULONG done = 0;

    NdisAcquireSpinLock(&netLiveLock);
    for (i = 0; i < NET_LIVE_MAX; i++) {
        if (netLive[i] == a) {
            netLive[i] = with;
            done = 1;
            break;
        }
    }
    NdisReleaseSpinLock(&netLiveLock);
    return done;
}

/* IRQL: <= DISPATCH_LEVEL (a spin lock); takes netLiveLock, a leaf, calling
 * nothing under it; called by netQuery and netSet with no lock held. */
static ULONG netIsLive(PNET_ADAPTER a)
{
    ULONG i;
    ULONG live = 0;

    NdisAcquireSpinLock(&netLiveLock);
    for (i = 0; i < NET_LIVE_MAX; i++) {
        if (netLive[i] == a && a != NULL) {
            live = 1;
            break;
        }
    }
    NdisReleaseSpinLock(&netLiveLock);
    return live;
}

/* ------------------------------------------------------------------ */
/* Configuration                                                       */
/* ------------------------------------------------------------------ */

/* XhciNetMtu (section 8.3): out of range refused, the default stands,
 * and *refused is the value read (logged once the interface is held).
 * IRQL: PASSIVE_LEVEL. Takes no lock; none held by netInitialize. */
static ULONG netReadMtu(NDIS_HANDLE wcc, PULONG refused)
{
    NDIS_STRING name = NDIS_STRING_CONST("RdcUsbNetMtu");
    PNDIS_CONFIGURATION_PARAMETER p;
    NDIS_HANDLE cfg;
    NDIS_STATUS status;
    ULONG mtu = NET_MTU_DEFAULT;

    NdisOpenConfiguration(&status, &cfg, wcc);
    if (status != NDIS_STATUS_SUCCESS) {
        return mtu;
    }
    NdisReadConfiguration(&status, &p, cfg, &name, NdisParameterInteger);
    if (status == NDIS_STATUS_SUCCESS &&
        p->ParameterType == NdisParameterInteger) {
        ULONG v = (ULONG)p->ParameterData.IntegerData;

        if (v >= NET_MTU_MIN && v <= NET_MTU_MAX) {
            mtu = v;
        } else {
            *refused = v;
        }
    }
    NdisCloseConfiguration(cfg);
    return mtu;
}

/* ------------------------------------------------------------------ */
/* The PASSIVE_LEVEL thread                                            */
/* ------------------------------------------------------------------ */

/*
 * Every queued send completed with `status`, the sender waited out, and
 * what it put back meanwhile completed too: a sender that met a full ring
 * as the link went down requeues its packet after the first flush.
 * IRQL: PASSIVE_LEVEL.
 * Takes TxLock for each look at the sender's flags and sleeps with it
 * released; no lock held at entry (netWorker, netHalt).
 */
static VOID netSendsQuiet(PNET_ADAPTER a, NDIS_STATUS status)
{
    ULONG busy;

    NetFlushSends(a, status);
    for (;;) {
        NdisAcquireSpinLock(&a->TxLock);
        busy = a->TxServing | a->TxActive;
        NdisReleaseSpinLock(&a->TxLock);
        if (!busy) {
            break;
        }
        NdisMSleep(1000);
    }
    NetFlushSends(a, status);
    for (;;) {
        NdisAcquireSpinLock(&a->TxLock);
        busy = a->TxActive;
        NdisReleaseSpinLock(&a->TxLock);
        if (!busy) {
            break;
        }
        NdisMSleep(1000);
    }
}

#if defined(_M_IX86)
#if defined(XHCI_FLAVOUR_QEMU)
/* XhciQemuThreadExitSleep's bound: the image went 100 to 118 s after the
 * adapter's removal (record 35 section 19), so a sleep that is to outlast
 * it needs more than 10 s. */
#define NET_END_SLEEP_MAX 300000UL

/* A relative due time of `ms` milliseconds (at most NET_END_SLEEP_MAX),
 * from 32-bit arithmetic. Any IRQL. Pure, takes no lock. */
static VOID netEndInterval(PLARGE_INTEGER due, ULONG ms)
{
    ULONG ticks;

    ticks = ms * 10000UL;
    due->LowPart = 0UL - ticks;
    due->HighPart = (ticks == 0) ? 0 : -1;
}
#endif

/*
 * The worker's end on 98 SE and ME (design record 35 section 19; the event
 * form of src\hcd_ctl.c's HcdThreadEnd9x, record 15 section 4.5.22). The
 * halt there waits for WorkExited alone and NDIS lets the image go after
 * the adapter's removal, so the signal must be the thread's last contact
 * with the image: the thread builds on its own stack the frames of
 * KeSetEvent(&a->WorkExited, IO_NO_INCREMENT, FALSE) and
 * PsTerminateSystemThread(STATUS_SUCCESS), the latter's entry as the
 * former's return address and 0 in its own return slot (it does not
 * return; were it to, the thread would fault at 0 rather than run on), and
 * jumps to KeSetEvent. Both entries are read from the import table before
 * the jump, which is the image's last instruction and comes before the
 * signal. ESP is set back to its value at the routine's first statement
 * before the frames are built. In the qemu flavour the record goes through
 * the connection manager's log first, the sleep is chained between the two
 * calls (KeDelayExecutionThread, its interval in this frame, above the
 * chained frames: upward from the logged stack address the delay's return
 * into PsTerminateSystemThread, KernelMode, FALSE, the interval's address,
 * 0, STATUS_SUCCESS), and the control ends as before, the sleep an
 * ordinary call between the signal and the end. Never returns. IRQL:
 * PASSIVE_LEVEL, the ending worker.
 * Takes no lock; none held (the worker's last statements).
 */
static VOID netWorkerEnd9x(PNET_ADAPTER a)
{
    PKEVENT kEvent;
    ULONG aSignal;
    ULONG aEnd;
    ULONG aBase;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG aDelay;
    ULONG sleepMs;
    ULONG old;
    LARGE_INTEGER interval;
#endif

    kEvent = &a->WorkExited;
    aSignal = (ULONG)KeSetEvent;
    aEnd = (ULONG)PsTerminateSystemThread;
    __asm mov aBase, esp
#if defined(XHCI_FLAVOUR_QEMU)
    sleepMs = a->QemuEndSleepMs;
    old = a->QemuEndOld;
    aDelay = (ULONG)KeDelayExecutionThread;
    netEndInterval(&interval, sleepMs);
    NetCmLog(a, "net.end9x", ((old != 0 ? 3UL : 1UL) << 28) | sleepMs);
    NetCmLog(a, "net.end9x.self", (ULONG)netWorkerEnd9x);
    NetCmLog(a, "net.end9x.signal", aSignal);
    NetCmLog(a, "net.end9x.delay", (sleepMs != 0) ? aDelay : 0UL);
    NetCmLog(a, "net.end9x.end", aEnd);
    NetCmLog(a, "net.end9x.stack",
             (sleepMs != 0 && old == 0) ? aBase - 24UL : 0UL);
    if (old != 0) {
        /* The control: nothing of the adapter is read after the signal. */
        (VOID)KeSetEvent(kEvent, IO_NO_INCREMENT, FALSE);
        if (sleepMs != 0) {
            (VOID)KeDelayExecutionThread(KernelMode, FALSE, &interval);
        }
        (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
    }
    if (sleepMs != 0) {
        __asm {
            mov esp, aBase
            lea eax, interval
            push 0              /* the end: STATUS_SUCCESS */
            push 0              /* the end: its return slot */
            push eax            /* the sleep: Interval */
            push 0              /* the sleep: Alertable, FALSE */
            push 0              /* the sleep: WaitMode, KernelMode */
            push aEnd           /* the sleep returns into the end */
            push 0              /* KeSetEvent: Wait, FALSE */
            push 0              /* KeSetEvent: Increment */
            push kEvent         /* KeSetEvent: Event */
            push aDelay         /* KeSetEvent returns into the sleep */
            mov eax, aSignal
            jmp eax
        }
    }
#endif
    __asm {
        mov esp, aBase
        push 0                  /* the end: STATUS_SUCCESS */
        push 0                  /* the end: its return slot */
        push 0                  /* KeSetEvent: Wait, FALSE */
        push 0                  /* KeSetEvent: Increment */
        push kEvent             /* KeSetEvent: Event */
        push aEnd               /* KeSetEvent returns into the end */
        mov eax, aSignal
        jmp eax
    }
}
#endif

/* IRQL: PASSIVE_LEVEL; no lock held at entry. Publish the retry only
 * after the initial Open has returned, so the worker is its sole caller
 * until joined. OID_GEN_MEDIA_CONNECT_STATUS already answers down. */
static NDIS_STATUS netOpenInitial(PNET_ADAPTER a, BOOLEAN deferState)
{
    LONG status = NetCmOpen(a, deferState);

    if (deferState && status == XHCI_CM_NET_E_STATE) {
        NdisAcquireSpinLock(&a->TxLock);
        a->OpenRetry = 1;
        NdisReleaseSpinLock(&a->TxLock);
        (VOID)KeSetEvent(&a->WorkEvent, IO_NO_INCREMENT, FALSE);
        return NDIS_STATUS_SUCCESS;
    }
    return status == XHCI_CM_NET_OK ? NDIS_STATUS_SUCCESS
                                    : NDIS_STATUS_FAILURE;
}

/* IRQL: DISPATCH_LEVEL, TxLock held, no lock acquired. */
static int netRetryReady(PNET_ADAPTER a)
{
    return !a->Halting && !a->WorkStop && !a->PowerD3 &&
           a->WorkReq == NET_WORK_NONE && a->OpenRetry != 0 &&
           a->OpenRetry <= NET_OPEN_RETRY_LIMIT;
}

/* IRQL: PASSIVE_LEVEL. No lock held at entry. Recheck admission under
 * TxLock after the timed wait. From admission onward an Open is in flight:
 * Halt joins this worker before closing it. Open can wait for callbacks
 * that take TxLock, so the call must run with that lock released. */
static ULONG netTakeWork(PNET_ADAPTER a, PULONG attempt)
{
    ULONG req;
    ULONG remaining = NET_OPEN_RETRY_US;
    LARGE_INTEGER timeout;
    NTSTATUS wait;

    *attempt = 0;
    NdisAcquireSpinLock(&a->TxLock);
    while (netRetryReady(a)) {
        /* Discard the startup wake. Work queued after this check signals
         * the event, including work queued before the wait starts. */
        KeClearEvent(&a->WorkEvent);
        NdisReleaseSpinLock(&a->TxLock);
        timeout.QuadPart = -(LONG)remaining * 10;
        wait = KeWaitForSingleObject(&a->WorkEvent, Executive, KernelMode,
                                     FALSE, &timeout);
        if (wait != STATUS_SUCCESS && wait != STATUS_TIMEOUT) {
            /* A 9x wait can return unsatisfied. Yield and keep the retry
             * bounded even if every wait returns early. */
            NdisMSleep(1000);
            remaining -= 1000;
        }
        NdisAcquireSpinLock(&a->TxLock);
        if (wait == STATUS_TIMEOUT || remaining == 0) {
            if (netRetryReady(a)) {
                *attempt = a->OpenRetry++;
            }
            break;
        }
    }
    req = a->WorkReq;
    a->WorkReq = NET_WORK_NONE;
    if (!a->WorkStop) {
        KeClearEvent(&a->WorkEvent);
    } else if (req == NET_WORK_NONE) {
        req = NET_WORK_EXIT;
    }
    NdisReleaseSpinLock(&a->TxLock);
    return req;
}

/* IRQL: PASSIVE_LEVEL, no lock at entry. TxLock protects the retry
 * state update; Open and the log run without it. */
static VOID netRetryOpen(PNET_ADAPTER a, ULONG attempt)
{
    LONG status;

#if NET_DP_TRACE
    netEarlyTrace("net.cm.open.retry", attempt);
#endif
    status = NetCmOpen(a, TRUE);
#if NET_DP_TRACE
    netEarlyTrace("net.cm.open.late", (ULONG)status);
#endif
    if (status != XHCI_CM_NET_E_STATE) {
        NdisAcquireSpinLock(&a->TxLock);
        a->OpenRetry = status == XHCI_CM_NET_OK ? 0
                                               : NET_OPEN_RETRY_LIMIT + 1;
        NdisReleaseSpinLock(&a->TxLock);
    } else if (attempt == NET_OPEN_RETRY_LIMIT) {
        NetCmLog(a, "net.open.timeout", attempt);
    }
}

/* IRQL: PASSIVE_LEVEL, no lock held at entry. TxLock protects admission
 * and the retry state update. A live startup retry owns Open. After
 * exhaustion, D0 tries Open unlocked and clears the retry state on success.
 * If Open still fails, complete D0 successfully with media disconnected
 * and keep the exhausted state so a later D0 can try again. */
static NDIS_STATUS netPowerOpen(PNET_ADAPTER a)
{
    ULONG halting;
    ULONG retry;

    NdisAcquireSpinLock(&a->TxLock);
    halting = a->Halting;
    retry = a->OpenRetry;
    NdisReleaseSpinLock(&a->TxLock);
    if (halting) {
        return NDIS_STATUS_FAILURE;
    }
    if (retry != 0 && retry <= NET_OPEN_RETRY_LIMIT) {
        return NDIS_STATUS_SUCCESS;
    }
    if (NetCmOpen(a, FALSE) != XHCI_CM_NET_OK) {
        return retry == 0 ? NDIS_STATUS_FAILURE : NDIS_STATUS_SUCCESS;
    }
    if (retry > NET_OPEN_RETRY_LIMIT) {
        NdisAcquireSpinLock(&a->TxLock);
        a->OpenRetry = 0;
        NdisReleaseSpinLock(&a->TxLock);
    }
    return NDIS_STATUS_SUCCESS;
}

/* Power OIDs and the late initial CM Open. IRQL: PASSIVE_LEVEL. Takes
 * TxLock in short steps, released before calls and waits. No lock held
 * at entry. */
static VOID netWorker(PVOID ctx)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    ULONG req;
    ULONG was;
    ULONG attempt;

    for (;;) {
        req = netTakeWork(a, &attempt);
        if (req == NET_WORK_EXIT) {
            break;
        }
        if (attempt != 0) {
            netRetryOpen(a, attempt);
        } else if (req == NET_WORK_D3) {
            NetCmClose(a);
            NdisAcquireSpinLock(&a->TxLock);
            was = a->LinkUp;
            a->LinkUp = 0;
            a->LinkGen++;
            /* Close admits no LinkChange after it, so report the link's
             * end here (NDIS 6 does the same at D3). */
#if NET_DEFER
            if (a->Serialized && was) {
                NetUpMedia(a, FALSE);
                was = 0;
            }
#endif
            NdisReleaseSpinLock(&a->TxLock);
            if (was) {
                NET_TRACE_EVENT("net.dp.media.worker", NDIS_STATUS_MEDIA_DISCONNECT);
                NdisMIndicateStatus(a->Handle, NDIS_STATUS_MEDIA_DISCONNECT,
                                    NULL, 0);
                NdisMIndicateStatusComplete(a->Handle);
            }
            netSendsQuiet(a, NET_STATUS_DOWN);
#if NET_DEFER
            if (a->Serialized) {
                NetUpPowerDone(a, NDIS_STATUS_SUCCESS, 1);
                continue;
            }
            NetUpQuiet(a);
#endif
            NdisMSetInformationComplete(a->Handle, NDIS_STATUS_SUCCESS);
        } else if (req == NET_WORK_D0) {
            NDIS_STATUS status;

#if NET_DEFER
            NetUpWake(a);
#endif
            status = netPowerOpen(a);

#if NET_DEFER
            if (a->Serialized) {
                NetUpPowerDone(a, status, 0);
                continue;
            }
#endif
            if (status == NDIS_STATUS_SUCCESS) {
                a->PowerD3 = 0;
            }
            NdisMSetInformationComplete(a->Handle, status);
        } else {
            netWait(&a->WorkEvent);
        }
    }
#if defined(_M_IX86)
    /* 98 SE and ME, where the halt joins WorkExited alone: nothing of the
     * image runs after its signal (record 35 section 19). */
    if (!(RdcuPlatIsNt() && IoIsWdmVersionAvailable(1, 0x10))) {
        netWorkerEnd9x(a);
    }
#endif
    (VOID)KeSetEvent(&a->WorkExited, IO_NO_INCREMENT, FALSE);
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

static VOID netStopWorker(PNET_ADAPTER a);

#if defined(XHCI_FLAVOUR_QEMU)
/* A qemu-only value of the adapter's key, 0 when absent: task 50.27's
 * XhciQemuThreadRefNet, the reference attempts of the worker's start to
 * count as failed; and on x86 the worker's end on 98 SE and ME (record 35
 * section 19), XhciQemuThreadExitSleep and XhciQemuThreadExitOld. Never
 * written by an INF. IRQL: PASSIVE_LEVEL. Takes no lock; none held. */
static ULONG netReadQemuDword(NDIS_HANDLE wcc, PNDIS_STRING name)
{
    PNDIS_CONFIGURATION_PARAMETER p;
    NDIS_HANDLE cfg;
    NDIS_STATUS status;
    ULONG v = 0;

    NdisOpenConfiguration(&status, &cfg, wcc);
    if (status != NDIS_STATUS_SUCCESS) {
        return 0;
    }
    NdisReadConfiguration(&status, &p, cfg, name, NdisParameterInteger);
    if (status == NDIS_STATUS_SUCCESS &&
        p->ParameterType == NdisParameterInteger) {
        v = (ULONG)p->ParameterData.IntegerData;
    }
    NdisCloseConfiguration(cfg);
    return v;
}

/* IRQL: PASSIVE_LEVEL. Takes no lock; none held. */
static ULONG netReadQemuThreadRef(NDIS_HANDLE wcc)
{
    NDIS_STRING name = NDIS_STRING_CONST("RdcUsbQemuThreadRefNet");
    ULONG v;

    v = netReadQemuDword(wcc, &name);
    return (v > 1000) ? 1000UL : v;
}

#if defined(_M_IX86)
/* IRQL: PASSIVE_LEVEL, the initialisation. Takes no lock; none held. */
static VOID netReadQemuEnd(PNET_ADAPTER a, NDIS_HANDLE wcc)
{
    NDIS_STRING sleep = NDIS_STRING_CONST("RdcUsbQemuThreadExitSleep");
    NDIS_STRING old = NDIS_STRING_CONST("RdcUsbQemuThreadExitOld");
    ULONG v;

    v = netReadQemuDword(wcc, &sleep);
    a->QemuEndSleepMs = (v > NET_END_SLEEP_MAX) ? NET_END_SLEEP_MAX : v;
    a->QemuEndOld = (netReadQemuDword(wcc, &old) == 1UL) ? 1UL : 0UL;
}
#endif
#endif

/*
 * Task 50.27 (design record 15 section 4.5.21, "The thread starts' join",
 * the rule of the three drivers' threads; src\hcd_ctl.c's
 * HcdThreadReference): on NT the worker's object from its handle, the
 * reference retried every 10 ms until had and the handle closed only then,
 * so the halt always joins on the object. A NULL object type: PsThreadType
 * is a data import. Fail-closed: a reference that never succeeds keeps the
 * initialisation here for good, logged at the first failed attempt.
 * Returns the failed attempts; `inject` of them are forced (the qemu
 * flavour), each object given back. IRQL: PASSIVE_LEVEL.
 * Takes no lock; none held across its sleeps.
 */
static ULONG netRefThread(PNET_ADAPTER a, HANDLE h, PVOID *object,
                          ULONG inject)
{
    NTSTATUS status;
    ULONG failed;

    failed = 0;
    for (;;) {
        *object = NULL;
        status = ObReferenceObjectByHandle(h, THREAD_ALL_ACCESS, NULL,
                                           KernelMode, object, NULL);
        if (NT_SUCCESS(status) && inject != 0) {
            inject--;
            ObDereferenceObject(*object);
            *object = NULL;
            status = STATUS_UNSUCCESSFUL;
        }
        if (NT_SUCCESS(status)) {
            break;
        }
        failed++;
        if (failed == 1) {
            NetCmLog(a, "net.thread.ref.fail", (ULONG)status);
        }
        NdisMSleep(10000);
    }
    (VOID)ZwClose(h);
    return failed;
}

/* IRQL: PASSIVE_LEVEL. Takes no lock; none held by its caller,
 * netInitialize. */
static NDIS_STATUS netStartWorker(PNET_ADAPTER a, ULONG inject)
{
    HANDLE h;
    NTSTATUS status;
    ULONG failed;

    KeInitializeEvent(&a->WorkEvent, NotificationEvent, FALSE);
    KeInitializeEvent(&a->WorkExited, NotificationEvent, FALSE);
    a->WorkThread = NULL;
    status = PsCreateSystemThread(&h, THREAD_ALL_ACCESS, NULL, NULL, NULL,
                                  netWorker, a);
    if (!NT_SUCCESS(status)) {
        return NDIS_STATUS_RESOURCES;
    }
    /* The join differs by target, as src\cm\cm_thr.c's: the thread
     * object on NT (WDM 1.10 and later), whose signal alone says the
     * thread has left the image, always had (netRefThread; until task
     * 50.27 a failed reference failed the start and left only the exit
     * event, set before PsTerminateSystemThread, to wait on); the exit
     * event on Windows 98 and ME, where a wait on a thread object faults
     * (win98-wdm.md). */
    if (RdcuPlatIsNt() && IoIsWdmVersionAvailable(1, 0x10)) {
        failed = netRefThread(a, h, &a->WorkThread, inject);
        if (failed != 0) {
            NetCmLog(a, "net.thread.ref.retry", failed);
        }
    } else {
        (VOID)ZwClose(h);
    }
    return NDIS_STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL. Takes TxLock for the stop flag, released before the
 * waits; no lock held at entry (netHalt, netInitialize's failure). */
static VOID netStopWorker(PNET_ADAPTER a)
{
    NdisAcquireSpinLock(&a->TxLock);
    a->WorkStop = 1;
    NdisReleaseSpinLock(&a->TxLock);
    (VOID)KeSetEvent(&a->WorkEvent, IO_NO_INCREMENT, FALSE);
    if (a->WorkThread != NULL) {
        netWait(a->WorkThread);
        ObDereferenceObject(a->WorkThread);
        a->WorkThread = NULL;
    } else {
        netWait(&a->WorkExited);
    }
}

/* ------------------------------------------------------------------ */
/* Initialise and halt                                                 */
/* ------------------------------------------------------------------ */

/* IRQL: PASSIVE_LEVEL (called by netInitialize's failures and by the halt);
 * no lock held, the adapter's own spin locks are freed here. */
static VOID netFreeAdapter(PNET_ADAPTER a)
{
#if defined(_M_IX86)
    NetFePnpUnhook(a->FeFdo);
#endif
    NetRxFree(a);
    NetCmRelease(a);
#if NET_DEFER
    NetUpFree(a);
    NdisFreeSpinLock(&a->UpLock);
#endif
    NdisFreeSpinLock(&a->RxLock);
    NdisFreeSpinLock(&a->TxLock);
    NdisFreeMemory(a, sizeof(*a), 0);
}

#if defined(_M_IX86) && defined(XHCI_FLAVOUR_QEMU)
/* IRQL: <= DISPATCH_LEVEL. Takes no lock; a caller may hold a lock.
 * Use the same debug console as the CM mirror without a HAL import.
 * The caller supplies at most eight values. */
static VOID netEarlyTraceValues(const char *label, const ULONG *values,
                                UINT count)
{
    static const char hex[] = "0123456789ABCDEF";
    char line[30 + 8 * 9 + 1];
    UINT i = 0;
    UINT field;
    UINT shift;
    UCHAR outByte;

    while (*label != '\0' && i < 30) {
        line[i++] = *label++;
    }
    for (field = 0; field < count; field++) {
        line[i++] = ' ';
        for (shift = 32; shift != 0; shift -= 4) {
            line[i++] = hex[(values[field] >> (shift - 4)) & 0xF];
        }
    }
    line[i++] = '\n';
    for (shift = 0; shift < i; shift++) {
        /* A C name equal to a register name (ch, cl, al, ...) is read by the
         * inline assembler as the register: the byte must not be called ch. */
        outByte = (UCHAR)line[shift];
        __asm {
            mov al, outByte
            out 0E9h, al
        }
    }
}
/* IRQL: <= DISPATCH_LEVEL. Takes no lock; a caller may hold a lock. */
VOID netEarlyTrace(const char *label, ULONG value)
{
    netEarlyTraceValues(label, &value, 1);
}
#else
#define netEarlyTrace(label, value) ((VOID)0)
#endif

#if NET_DP_TRACE
/* IRQL: <= DISPATCH_LEVEL. Uses netLiveLock as a leaf even when the
 * caller holds TxLock. Release it before any port write or NDIS upcall. */
ULONG NetTraceIncrement(ULONG *count)
{
    ULONG value;

    NdisAcquireSpinLock(&netLiveLock);
    value = ++(*count);
    NdisReleaseSpinLock(&netLiveLock);
    return value;
}

/* IRQL: <= DISPATCH_LEVEL, no lock held by the caller or taken here.
 * Query observes a running adapter; Halt observes it after the drain. */
static VOID netTraceSummary(PNET_ADAPTER a, const char *label)
{
    ULONG values[8];

    values[0] = a->TxOk;
    values[1] = a->TraceSendFail;
    values[2] = a->TraceRxCb;
    values[3] = a->RxOk;
    values[4] = 0; /* RX has no miniport packet-filter drops. */
    values[5] = a->TraceRxDropOther;
    values[6] = a->TraceLinkUp;
    values[7] = a->TraceLinkDown;
    netEarlyTraceValues(label, values, 8);
}
#endif

/* MiniportInitialize. IRQL: PASSIVE_LEVEL. Takes no lock itself (netLiveSet
 * takes netLiveLock, released at once); none held at entry. */
static NDIS_STATUS netInitialize(PNDIS_STATUS openError, PUINT medium,
                                 PNDIS_MEDIUM media, UINT mediaCount,
                                 NDIS_HANDLE handle, NDIS_HANDLE wcc)
{
#if !defined(_M_AMD64)
    NDIS_PHYSICAL_ADDRESS high = NDIS_PHYSICAL_ADDRESS_CONST(-1, -1);
#endif
    PNET_ADAPTER a;
    PDEVICE_OBJECT pdo;
    PDEVICE_OBJECT fdo;
    PDEVICE_OBJECT lower;
    NET_CM_INFO info;
    NDIS_STATUS status;
    UINT i;
    ULONG asked;
    ULONG attributes = NDIS_ATTRIBUTE_DESERIALIZE;
    int serial = 0;
#if defined(_M_IX86)
    RDCU_N5_VERSION version = { 0, 0, 0 };
    ULONG vmmVersion;
#endif

    netEarlyTrace("net.init.enter", mediaCount);
    *openError = NDIS_STATUS_SUCCESS;
    for (i = 0; i < mediaCount; i++) {
        if (media[i] == NdisMedium802_3) {
            break;
        }
    }
    if (i == mediaCount) {
        netEarlyTrace("net.init.fail.1", NDIS_STATUS_UNSUPPORTED_MEDIA);
        return NDIS_STATUS_UNSUPPORTED_MEDIA;
    }
    *medium = i;

#if defined(_M_AMD64)
    status = NdisAllocateMemoryWithTag((PVOID *)&a, sizeof(*a), NET_TAG);
#else
    status = NdisAllocateMemory((PVOID *)&a, sizeof(*a), 0, high);
#endif
    if (status != NDIS_STATUS_SUCCESS) {
        netEarlyTrace("net.init.fail.2", NDIS_STATUS_RESOURCES);
        return NDIS_STATUS_RESOURCES;
    }
    NetZero(a, sizeof(*a));
    a->Handle = handle;
    NdisAllocateSpinLock(&a->TxLock);
    NdisAllocateSpinLock(&a->RxLock);
    KeInitializeEvent(&a->RxDrained, NotificationEvent, FALSE);
    NetTxInit(&a->Tx);
    a->Lookahead = NET_MTU_DEFAULT;

    asked = 0;
    a->Mtu = netReadMtu(wcc, &asked);
    a->MaxFrame = a->Mtu + NET_ETH_HDR;

#if defined(_M_IX86)
    vmmVersion = RdcuN5VmmVersion();
    RdcuRead9xVersion(&version, vmmVersion);
    serial = RdcuPlatIs98Fe(version.Major, version.Minor, version.Build,
                           vmmVersion);
#if NET_DEFER
    a->CopyReceives = RdcuN5CopyReceives(serial, vmmVersion, version.Build);
#endif
    netEarlyTrace("net.fe.serial", (ULONG)serial);
    netEarlyTrace("net.fe.build", version.Build);
    attributes = RdcuN5Attributes(serial, attributes);
#endif
#if defined(NDIS51_MINIPORT)
    attributes |= NDIS_ATTRIBUTE_SURPRISE_REMOVE_OK;
#endif
#if NET_DEFER
    a->Serialized = !(attributes & NDIS_ATTRIBUTE_DESERIALIZE);
#endif
    NdisMSetAttributesEx(handle, a, 0, attributes, NdisInterfaceInternal);
    netEarlyTrace("net.init.attrs", attributes);
#if NET_DEFER
    if (NetUpInit(a) != NDIS_STATUS_SUCCESS) {
        netEarlyTrace("net.init.fail.3", NDIS_STATUS_RESOURCES);
        netFreeAdapter(a);
        return NDIS_STATUS_RESOURCES;
    }
#endif

    pdo = NULL;
    fdo = NULL;
    lower = NULL;
    NdisMGetDeviceProperty(handle, &pdo, &fdo, &lower, NULL, NULL);
    netEarlyTrace("net.dev.pdo", (ULONG)pdo);
    netEarlyTrace("net.dev.fdo", (ULONG)fdo);
    netEarlyTrace("net.dev.lower", (ULONG)lower);
    if (lower == NULL) {
        netEarlyTrace("net.init.fail.4", NDIS_STATUS_ADAPTER_NOT_FOUND);
        netFreeAdapter(a);
        return NDIS_STATUS_ADAPTER_NOT_FOUND;
    }
    a->Lower = lower;
#if defined(_M_IX86)
    if (RdcuN5CopyReceives(serial, vmmVersion, version.Build)) {
        /* An unread 4.10 build too: SE's NDIS has a handler, which stays. */
        a->FeFdo = fdo;
        NetFePnpHook(fdo, lower);
    }
#endif

    status = NetCmAcquire(a);
    if (status != NDIS_STATUS_SUCCESS) {
        netEarlyTrace("net.init.fail.5", status);
        netFreeAdapter(a);
        return status;
    }
    if (asked != 0) {
        NetCmLog(a, "net.mtu.range", asked);
    }
    if (!NetCmIfMacWait(&a->Cm, &info)) {
        /* No MAC from this start (record 35 section 6.5): the adapter is
         * not registered with 00:00:00:00:00:00. */
        netEarlyTrace("net.mac.timeout", NET_CMIF_MAC_WAIT_MS);
        NetCmLog(a, "net.mac.none", NET_CMIF_MAC_WAIT_MS);
        NetCmLog(a, "net.init.fail.6", NDIS_STATUS_ADAPTER_NOT_FOUND);
        netFreeAdapter(a);
        return NDIS_STATUS_ADAPTER_NOT_FOUND;
    }
    for (i = 0; i < 6; i++) {
        ((volatile UCHAR *)a->Mac)[i] = info.Mac[i];
    }

    status = NetRxAlloc(a);
    if (status != NDIS_STATUS_SUCCESS) {
        NetCmLog(a, "net.nomem", a->MaxFrame);
        NetCmLog(a, "net.init.fail.7", status);
        netFreeAdapter(a);
        return status;
    }
#if defined(XHCI_FLAVOUR_QEMU)
#if defined(_M_IX86)
    netReadQemuEnd(a, wcc);
#endif
    status = netStartWorker(a, netReadQemuThreadRef(wcc));
#else
    status = netStartWorker(a, 0);
#endif
    if (status != NDIS_STATUS_SUCCESS) {
        NetCmLog(a, "net.init.fail.8", status);
        netFreeAdapter(a);
        return status;
    }
    /* A slot of the live table before Open: an adapter that would answer
     * no OID is not initialised, and none of Open's callbacks has run
     * when this one fails. */
    if (!netLiveSet(NULL, a)) {
        NetCmLog(a, "net.live.full", NET_LIVE_MAX);
        NetCmLog(a, "net.init.fail.9", NDIS_STATUS_RESOURCES);
        netStopWorker(a);
        netFreeAdapter(a);
        return NDIS_STATUS_RESOURCES;
    }

    status = netOpenInitial(a, (BOOLEAN)(RdcuPlatIsVmm() != 0));
    if (status != NDIS_STATUS_SUCCESS) {
        (VOID)netLiveSet(a, NULL);
        NetCmLog(a, "net.init.fail.10", status);
        netStopWorker(a);
        netFreeAdapter(a);
        return status;
    }
    NetCmLog(a, "net.init", a->Mtu);
    return NDIS_STATUS_SUCCESS;
}

/*
 * MiniportHalt (section 7.6): Close (a logout, the directory withdrawn,
 * no callback after it), every queued send failed, the sender waited
 * out, on 98 SE and ME the deferred upcalls stopped and what they held
 * completed or given back (section 7.8), every indicated packet back,
 * then everything freed. IRQL: PASSIVE_LEVEL.
 * No lock held at entry. Takes TxLock for Halting and RxLock for each RxOut
 * check, released before waits and teardown; netLiveSet takes and releases
 * netLiveLock separately.
 */
static VOID netHalt(NDIS_HANDLE ctx)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    ULONG out;

    NdisAcquireSpinLock(&a->TxLock);
    a->Halting = 1;
    NdisReleaseSpinLock(&a->TxLock);
    (VOID)netLiveSet(a, NULL);

    netStopWorker(a);
    NetCmClose(a);
    a->LinkUp = 0;
    netSendsQuiet(a, NDIS_STATUS_FAILURE);
#if NET_DEFER
    NetUpStop(a);
#endif

    /* No receive callback runs after Close, so RxOut only falls from
     * here; but a split indicated after the receive callback read
     * Halting clear can have set RxDrained between two of its packets
     * (n5_data.c, netDeliver). So the count, not the event, decides:
     * read under RxLock, the event cleared there while packets are out
     * and waited for, until a read finds none. The last return sets the
     * event and drops RxLock before this lock is taken, so nothing of
     * the adapter is touched once zero is read. */
    for (;;) {
        NdisAcquireSpinLock(&a->RxLock);
        out = a->RxOut;
        if (out != 0) {
            KeClearEvent(&a->RxDrained);
        }
        NdisReleaseSpinLock(&a->RxLock);
        if (out == 0) {
            break;
        }
        netWait(&a->RxDrained);
    }
    NET_TRACE_SAMPLE(netTraceSummary(a, "net.dp.summary.halt"));
    netFreeAdapter(a);
}

#if defined(NDIS51_MINIPORT)
/* MiniportShutdown: the connection manager ends the service at its own
 * shutdown; nothing here touches hardware. IRQL: any. Takes no lock;
 * touches nothing. */
static VOID netShutdown(NDIS_HANDLE ctx)
{
    UNREFERENCED_PARAMETER(ctx);
}

/* MiniportPnPEventNotify: a surprise removal fails the queued sends at
 * once (the halt follows). IRQL: PASSIVE_LEVEL. Takes TxLock for the link
 * fields, released before NetServe; no lock held at entry. */
static VOID netPnpEvent(NDIS_HANDLE ctx, NDIS_DEVICE_PNP_EVENT event,
                        PVOID buffer, ULONG length)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;

    UNREFERENCED_PARAMETER(buffer);
    UNREFERENCED_PARAMETER(length);
    if (event == NdisDevicePnPEventSurpriseRemoved) {
        NdisAcquireSpinLock(&a->TxLock);
        a->LinkUp = 0;
        a->LinkGen++;
        NdisReleaseSpinLock(&a->TxLock);
        NetServe(a);
    }
}
#endif

/* ------------------------------------------------------------------ */
/* OIDs                                                                */
/* ------------------------------------------------------------------ */

/* MiniportQueryInformation. IRQL: <= DISPATCH_LEVEL. Takes no lock itself
 * (netIsLive takes netLiveLock, released at once); no lock held at entry. */
static NDIS_STATUS netQuery(NDIS_HANDLE ctx, NDIS_OID oid, PVOID buf,
                            ULONG len, PULONG written, PULONG needed)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    NDIS_PNP_CAPABILITIES caps;
    const VOID *src;
    ULONG size = sizeof(ULONG);
    ULONG v = 0;
    USHORT version;
    NDIS_MEDIUM medium = NdisMedium802_3;
    NET_CM_INFO info;

    *written = 0;
    *needed = 0;
    if (!netIsLive(a)) {
        return NDIS_STATUS_FAILURE;
    }
    src = &v;

    switch (oid) {
    case OID_GEN_SUPPORTED_LIST:
        src = netOids;
        size = sizeof(netOids);
        break;
    case OID_GEN_HARDWARE_STATUS:
        v = NdisHardwareStatusReady;
        break;
    case OID_GEN_MEDIA_SUPPORTED:
    case OID_GEN_MEDIA_IN_USE:
        src = &medium;
        size = sizeof(medium);
        break;
    case OID_GEN_MAXIMUM_LOOKAHEAD:
    case OID_GEN_MAXIMUM_FRAME_SIZE:
        v = a->Mtu;
        break;
    case OID_GEN_CURRENT_LOOKAHEAD:
        v = a->Lookahead;
        NET_TRACE_EVENT("net.dp.lookahead.query", v);
        break;
    case OID_GEN_MAXIMUM_TOTAL_SIZE:
    case OID_GEN_TRANSMIT_BLOCK_SIZE:
    case OID_GEN_RECEIVE_BLOCK_SIZE:
        v = a->MaxFrame;
        break;
    case OID_GEN_LINK_SPEED:
        /* In units of 100 bit/s; 10 Gbit/s when unknown (section 7.5),
         * which is 100,000,000 units, within a ULONG. */
        NetCmQuery(a, &info);
        v = NetCmIfRateMbps(&info);
        if (v == 0) {
            v = 10000UL;
        }
        v *= 10000UL;
        NET_TRACE_EVENT("net.dp.speed.query", v);
        break;
    case OID_GEN_TRANSMIT_BUFFER_SPACE:
        v = a->MaxFrame * 32UL;
        break;
    case OID_GEN_RECEIVE_BUFFER_SPACE:
        v = a->MaxFrame * a->RxPackets;
        break;
    case OID_GEN_VENDOR_ID:
        v = ((ULONG)a->Mac[0] << 16) | ((ULONG)a->Mac[1] << 8) |
            (ULONG)a->Mac[2];
        break;
    case OID_GEN_VENDOR_DESCRIPTION:
        src = NET_VENDOR_DESC;
        size = sizeof(NET_VENDOR_DESC);
        break;
    case OID_GEN_VENDOR_DRIVER_VERSION:
        v = 0x00010000UL;
        break;
    case OID_GEN_DRIVER_VERSION:
        version = (USHORT)((NET_NDIS_MAJOR << 8) | NET_NDIS_MINOR);
        src = &version;
        size = sizeof(version);
        break;
    case OID_GEN_CURRENT_PACKET_FILTER:
        v = a->Filter;
        break;
    case OID_GEN_MAC_OPTIONS:
        v = NDIS_MAC_OPTION_COPY_LOOKAHEAD_DATA |
            NDIS_MAC_OPTION_TRANSFERS_NOT_PEND |
            NDIS_MAC_OPTION_NO_LOOPBACK;
        break;
    case OID_GEN_MEDIA_CONNECT_STATUS:
        v = a->LinkUp ? NdisMediaStateConnected : NdisMediaStateDisconnected;
        NET_TRACE_SAMPLE({
            netEarlyTrace("net.dp.media.query", v);
            netTraceSummary(a, "net.dp.summary.media");
        });
        break;
    case OID_GEN_MAXIMUM_SEND_PACKETS:
        v = 16;
        break;
    case OID_GEN_XMIT_OK:
        v = a->TxOk;
        break;
    case OID_GEN_RCV_OK:
        v = a->RxOk;
        break;
    case OID_GEN_XMIT_ERROR:
        v = NetTxErrorTotal(a);
        break;
    case OID_GEN_RCV_ERROR:
        v = NetRxErrorTotal(a);
        break;
    case OID_GEN_RCV_NO_BUFFER:
        v = a->RxNoBuffer;
        break;
    case OID_802_3_PERMANENT_ADDRESS:
    case OID_802_3_CURRENT_ADDRESS:
        src = a->Mac;
        size = 6;
        break;
    case OID_802_3_MULTICAST_LIST:
        src = a->Mcast;
        size = a->McCount * 6;
        NET_TRACE_EVENT("net.dp.mcast.query", a->McCount);
        break;
    case OID_802_3_MAXIMUM_LIST_SIZE:
        v = NET_MCAST_MAX;
        NET_TRACE_EVENT("net.dp.mcast.max", v);
        break;
    case OID_802_3_RCV_ERROR_ALIGNMENT:
    case OID_802_3_XMIT_ONE_COLLISION:
    case OID_802_3_XMIT_MORE_COLLISIONS:
        v = 0;
        break;
    case OID_PNP_CAPABILITIES:
        NetZero(&caps, sizeof(caps));
        caps.WakeUpCapabilities.MinMagicPacketWakeUp =
            NdisDeviceStateUnspecified;
        caps.WakeUpCapabilities.MinPatternWakeUp =
            NdisDeviceStateUnspecified;
        caps.WakeUpCapabilities.MinLinkChangeWakeUp =
            NdisDeviceStateUnspecified;
        src = &caps;
        size = sizeof(caps);
        break;
    case OID_PNP_QUERY_POWER:
        size = 0;
        break;
    default:
        return NDIS_STATUS_NOT_SUPPORTED;
    }

    if (size > len) {
        *needed = size;
        return NDIS_STATUS_INVALID_LENGTH;
    }
    NetCopy((PUCHAR)buf, (const UCHAR *)src, size);
    *written = size;
    return NDIS_STATUS_SUCCESS;
}

/* MiniportSetInformation. IRQL: <= DISPATCH_LEVEL. Takes TxLock for the
 * power request alone, released before the worker's event is set; no lock
 * held at entry. */
static NDIS_STATUS netSet(NDIS_HANDLE ctx, NDIS_OID oid, PVOID buf,
                          ULONG len, PULONG read, PULONG needed)
{
    PNET_ADAPTER a = (PNET_ADAPTER)ctx;
    ULONG v;

    *read = 0;
    *needed = 0;
    if (!netIsLive(a)) {
        return NDIS_STATUS_FAILURE;
    }

    switch (oid) {
    case OID_802_3_MULTICAST_LIST:
        NET_TRACE_EVENT("net.dp.mcast.set.bytes", len);
        if (len % 6 != 0) {
            return NDIS_STATUS_INVALID_LENGTH;
        }
        if (len > NET_MCAST_MAX * 6) {
            return NDIS_STATUS_MULTICAST_FULL;
        }
        NetCopy((PUCHAR)a->Mcast, (const UCHAR *)buf, len);
        a->McCount = len / 6;
        *read = len;
        return NDIS_STATUS_SUCCESS;
    case OID_PNP_QUERY_POWER:
        return NDIS_STATUS_SUCCESS;
    default:
        break;
    }

    if (len < sizeof(ULONG)) {
        *needed = sizeof(ULONG);
        return NDIS_STATUS_INVALID_LENGTH;
    }
    v = *(ULONG UNALIGNED *)buf;
    *read = sizeof(ULONG);

    switch (oid) {
    case OID_GEN_CURRENT_PACKET_FILTER:
        /* Every filter accepted: a point-to-point link passes up every
         * frame the peer sends, and the stack filters (section 7.5). */
        a->Filter = v;
        NET_TRACE_EVENT("net.dp.filter.set", v);
        return NDIS_STATUS_SUCCESS;
    case OID_GEN_CURRENT_LOOKAHEAD:
        NET_TRACE_EVENT("net.dp.lookahead.set", v);
        if (v > a->Mtu) {
            return NDIS_STATUS_INVALID_DATA;
        }
        a->Lookahead = v;
        return NDIS_STATUS_SUCCESS;
    case OID_GEN_PROTOCOL_OPTIONS:
        return NDIS_STATUS_SUCCESS;
    case OID_PNP_SET_POWER:
        NdisAcquireSpinLock(&a->TxLock);
        if ((NDIS_DEVICE_POWER_STATE)v == NdisDeviceStateD0) {
            a->WorkReq = NET_WORK_D0;
        } else {
            a->PowerD3 = 1;
            a->WorkReq = NET_WORK_D3;
#if NET_DEFER
            NetUpSleep(a);
#endif
        }
        NdisReleaseSpinLock(&a->TxLock);
        (VOID)KeSetEvent(&a->WorkEvent, IO_NO_INCREMENT, FALSE);
        return NDIS_STATUS_PENDING;
    default:
        *read = 0;
        return NDIS_STATUS_NOT_SUPPORTED;
    }
}

/* ------------------------------------------------------------------ */
/* Entry                                                               */
/* ------------------------------------------------------------------ */

NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path);

/* IRQL: PASSIVE_LEVEL. Takes no lock (netLiveLock is only allocated here);
 * none held. */
NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path)
{
    NDIS_MINIPORT_CHARACTERISTICS chars;
    NDIS_STATUS status;

    netEarlyTrace("net.entry", 0);
    /* A missing or unusual 9x path can leave the platform unsure. Only
     * a positive NT answer permits the thread-object wait or direct upcalls. */
    RDCU_PLAT_INIT_PATH(path);
    if (netFlavourMarker[0] == 0 || netVersionString[0] == 0) {
        return STATUS_UNSUCCESSFUL;
    }
    NdisAllocateSpinLock(&netLiveLock);
#if defined(_M_IX86)
    NetFePnpInit();
#endif
    NdisMInitializeWrapper(&netWrapper, driver, path, NULL);
    NetZero(&chars, sizeof(chars));
    chars.MajorNdisVersion = NET_NDIS_MAJOR;
    chars.MinorNdisVersion = NET_NDIS_MINOR;
    chars.InitializeHandler = netInitialize;
    chars.HaltHandler = netHalt;
    chars.QueryInformationHandler = netQuery;
    chars.SetInformationHandler = netSet;
    chars.ResetHandler = NetReset;
    chars.SendPacketsHandler = NetSendPackets;
    chars.ReturnPacketHandler = NetReturnPacket;
#if defined(NDIS51_MINIPORT)
    chars.AdapterShutdownHandler = netShutdown;
    chars.PnPEventNotifyHandler = netPnpEvent;
#endif
    netEarlyTrace("net.reg.ver", (chars.MajorNdisVersion << 8) |
                               chars.MinorNdisVersion);
    netEarlyTrace("net.reg.size", sizeof(chars));
    status = NdisMRegisterMiniport(netWrapper, &chars, sizeof(chars));
    netEarlyTrace("net.reg.status", (ULONG)status);
    if (status != NDIS_STATUS_SUCCESS) {
        netEarlyTrace("net.reg.fail", (ULONG)status);
        NdisTerminateWrapper(netWrapper, NULL);
        return STATUS_UNSUCCESSFUL;
    }
    return STATUS_SUCCESS;
}
