/*
 * EHCI watchdog delivery driven with a connected interrupt object.
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

typedef int *PKINTERRUPT;
static struct RdcuHost CaseHost;
static int CaseInterrupt;
static int EnteredIsr, IrqExcluded, IrqEnabled;
static int CoreStopped, CoreClosed, StopCalls, FinalMasks, FinalMaskLogs;
static int SilentLogs, DxLogs, MissingHeaderLogs, CoreWorkCalls, UhciUsbintrMasked;
static BOOLEAN DecodeValid, KickOnNone;
static RDCU_STATUS RetryMaskAnswer;
static RDCU_BOOL HaltProof;
static RDCU_STATUS PowerAnswer;
static int Polls, MaskCalls, RestoreCalls, Fences, Disconnects, DeliveryWrites;
static RDCU_STATUS MaskAnswer, RestoreAnswer;
static ULONG NowMs, CompletedTransfers;
static ULONG HeaderBar, HeaderCommand, HeaderId;
static ULONG CorruptCommand, DisableAtRestore;
static int HeaderReads, HeaderWrites, FirstWriteAfterRead, Connects;
static int ShortReads, OnesReads, RefuseBarWrite, ApplyPciMaskOnFailure;
static RDCU_START StartSeen;
static RDCU_STATUS StartAnswer;
static int StartCalls, StartReleases;

#define CASE_PCI_INT_DISABLE 0x0400UL

static BOOLEAN NTAPI Isr(PKINTERRUPT Interrupt, PVOID Context);

static LONG InterlockedIncrement(volatile LONG *value)
{
    return ++*value;
}

static void CaseCoreCall(void)
{
    CHECK(CoreState.Held && CaseExt.Host == &CaseHost && !IrqExcluded,
          "passive controller work owns the lifecycle gate");
    CaseWorkRan();
}

static RDCU_U32 PowerClock(void)
{
    return NowMs;
}

RDCU_STATUS RdcuCtlSnapshot(RDCU_CTL *ctl, void *buffer, RDCU_SIZE max, RDCU_SIZE *bytes)
{
    RDCU_U32 *snap = buffer;

    (void)ctl;
    CaseCoreCall();
    memset(snap, 0, max);
    *bytes = max;
    snap[RDCU_SNAPH_MAGIC] = RDCU_SNAP_MAGIC;
    snap[RDCU_SNAPH_VERSION] = RDCU_SNAP_VERSION;
    snap[RDCU_SNAPH_BODY_VERSION] = RDCU_SNAP_BODY_USB;
    snap[RDCU_SNAPH_COUNTER_WORDS] = RDCU_CTLC_XFERS_FAILED + 1;
    snap[RDCU_SNAPH_CORE] = RDCU_LOG_CORE_UHCI;
    snap[RDCU_SNAPH_COUNTERS_AT] = RDCU_SNAP_HEADER_BYTES;
    snap[RDCU_SNAPH_WORDS + RDCU_CTLC_XFERS_OK] = CompletedTransfers;
    return RDCU_OK;
}

RDCU_BOOL RdcuCtlInterrupt(RDCU_CTL *ctl)
{
    CHECK(ctl == CaseHost.Ctl && IrqExcluded, "handler runs under interrupt exclusion");
    CHECK(DecodeValid, "closed Dx gate prevents shared ISR access to the invalid window");
    return IrqEnabled ? RDCU_TRUE : RDCU_FALSE;
}

static BOOLEAN PollQueue(void)
{
    CHECK(IrqExcluded, "an ISR queues its own poll");
    Polls++;
    return TRUE;
}

/* An already entered ISR can publish the claim as exclusion is acquired.
   Model the publication separately from entry so a missing fence is visible. */
static void FinishEnteredIsr(void)
{
    if (EnteredIsr) {
        EnteredIsr = FALSE;
        CaseExt.IntClaims++;
        (void)PollQueue();
    }
}

static BOOLEAN KeSynchronizeExecution(PKINTERRUPT irq, BOOLEAN (NTAPI *run)(PVOID), PVOID ctx)
{
    BOOLEAN answer;

    CHECK(irq == &CaseInterrupt && !IrqExcluded && CoreState.Held, "synchronize with the connected ISR");
    IrqExcluded = TRUE;
    FinishEnteredIsr();
    answer = run(ctx);
    CHECK(ctx == NULL || !CaseExt.IntArmed, "close the Dx gate inside interrupt exclusion");
    IrqExcluded = FALSE;
    Fences++;
    return answer;
}

static NTSTATUS IoConnectInterrupt(PKINTERRUPT *irq, BOOLEAN (NTAPI *handler)(PKINTERRUPT, PVOID),
                                  PVOID ctx, PVOID lock, ULONG vector, ULONG irql, ULONG sync,
                                  ULONG mode, BOOLEAN shared, ULONG affinity, BOOLEAN floating)
{
    (void)lock;
    (void)vector;
    (void)irql;
    (void)sync;
    (void)mode;
    (void)shared;
    (void)affinity;
    (void)floating;
    CHECK(handler == Isr && ctx == &CaseExt && CaseExt.IntArmed == 0,
          "publish a connected interrupt with its gate closed");
    CHECK(!CaseExt.PciKnown || (HeaderBar == CaseExt.StartBar0 &&
          ((HeaderCommand ^ CaseExt.StartCmd) & ~CASE_PCI_INT_DISABLE) == 0),
          "D0 validates the saved PCI window before connecting");
    Connects++;
    *irq = &CaseInterrupt;
    return STATUS_SUCCESS;
}

static void IoDisconnectInterrupt(PKINTERRUPT irq)
{
    CHECK(irq == &CaseInterrupt && CaseExt.IntArmed == 0 && !IrqExcluded,
          "disconnect drains the disarmed handler");
    IrqExcluded = TRUE;
    FinishEnteredIsr();
    IrqExcluded = FALSE;
    Disconnects++;
}

RDCU_STATUS RdcuCtlDelivery(RDCU_CTL *ctl, RDCU_U32 mode)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && !CoreClosed && (!CoreStopped || !Disconnects),
          "delivery uses the live controller handle before disconnect and close");
    if ((CaseExt.Interrupt != NULL && DecodeValid) || mode == RDCU_IRQ_LINE) {
        CHECK(CaseExt.IntArmed && CaseExt.Interrupt == &CaseInterrupt,
              "register delivery changes while the connected ISR remains eligible");
    }
    if (mode == RDCU_IRQ_LINE) {
        CHECK(!CaseExt.PciKnown || (HeaderBar == CaseExt.StartBar0 &&
              ((HeaderCommand ^ CaseExt.StartCmd) & ~CASE_PCI_INT_DISABLE) == 0),
              "D0 validates the saved PCI window before restoring delivery");
        RestoreCalls++;
        DisableAtRestore = HeaderCommand & CASE_PCI_INT_DISABLE;
        if (RestoreAnswer == RDCU_OK) {
            HeaderCommand &= ~CASE_PCI_INT_DISABLE;
            IrqEnabled = TRUE;
            DeliveryWrites++;
        }
        return RestoreAnswer;
    }
    MaskCalls++;
    if (KickOnNone) {
        RdcuEhciWorkerEvent = 1;
    }
    FinalMasks += CoreStopped;
    {
        int retry = CoreStopped ? FinalMasks == 2 : MaskCalls == 2;
        RDCU_STATUS answer = retry ? RetryMaskAnswer : MaskAnswer;

        if (answer != RDCU_OK) {
            if (answer == RDCU_E_FAILED && ApplyPciMaskOnFailure) {
                HeaderCommand |= CASE_PCI_INT_DISABLE;
            }
            return answer;
        }
    }
    CHECK(!IrqExcluded, "core acquires interrupt exclusion for register OFF");
    IrqExcluded = TRUE;
    FinishEnteredIsr();
    HeaderCommand |= CASE_PCI_INT_DISABLE;
    IrqEnabled = FALSE;
    DeliveryWrites++;
    IrqExcluded = FALSE;
    return RDCU_OK;
}

static ULONG RdcuEhciCfgHeader(ULONG bus, ULONG dev, ULONG fn, UCHAR *hdr, ULONG length)
{
    ULONG at = RdcuEhciHeaderBar(CaseExt.WinKind);
    unsigned int i;

    CHECK(CoreState.Held && CaseExt.PciBus == bus && CaseExt.PciDev == dev && CaseExt.PciFn == fn &&
          (length == at + 4 || length == 256), "read the retained function's saved-window BAR");
    if (CaseExt.DState != RDCU_EHCI_D0) {
        CHECK(!CaseExt.IntArmed && !Connects && !RestoreCalls,
              "D0 completes PCI reads before connecting, arming, or restoring LINE");
    }
    HeaderReads++;
    if (ShortReads != 0) {
        ShortReads--;
        return 4;
    }
    if (OnesReads != 0) {
        OnesReads--;
        memset(hdr, 0xFF, length);
        return length;
    }
    memset(hdr, 0, length);
    for (i = 0; i < 4; i++) {
        hdr[at + i] = (UCHAR)(HeaderBar >> (8 * i));
        hdr[i] = (UCHAR)(HeaderId >> (8 * i));
    }
    hdr[4] = (UCHAR)HeaderCommand;
    hdr[5] = (UCHAR)(HeaderCommand >> 8);
    return length;
}

static void RdcuEhciCfgWrite(PRDCU_EHCI_EXT ext, ULONG at, ULONG value, ULONG length)
{
    CHECK(CoreState.Held && ext == &CaseExt && Connects == 0 && RestoreCalls == 0,
          "change PCI configuration before connecting or enabling delivery");
    CHECK(HeaderId == ext->PciId && value != 0xFFFFUL && !ShortReads && !OnesReads,
          "write only from a readable header of the saved function");
    if (HeaderWrites++ == 0) {
        FirstWriteAfterRead = HeaderReads;
    }
    if (at == RdcuEhciHeaderBar(ext->WinKind)) {
        CHECK(length == 4, "restore the BAR as a dword");
        if (!RefuseBarWrite) {
            HeaderBar = value;
        }
    } else {
        CHECK(at == 4 && length == 1, "restore only the Command low byte");
        HeaderCommand = ((HeaderCommand & 0xFF00UL) | (value & 0xFFUL)) ^ CorruptCommand;
    }
}

static void PowerLog(int level, const char *format, ...)
{
    (void)level;
    if (strcmp(format, "%s at %02x:%02x.%u: could not mask the controller's interrupt before disconnecting it (status %d)\n") == 0) {
        CHECK(CoreStopped && FinalMasks == 2 && !Disconnects && !CoreClosed,
              "report an unproven final mask before mandatory disconnect and close");
        FinalMaskLogs++;
    }
    if (strcmp(format, "%s at %02x:%02x.%u: could not mask the controller's interrupt before low power (status %d); its interrupt line may fire with no handler\n") == 0) {
        CHECK(MaskCalls == 2 && !Fences && CaseExt.IntArmed,
              "report unproven Dx containment after the retry and before closing the gate");
        DxLogs++;
    }
    if (strcmp(format, "%s at %02x:%02x.%u: no interrupts arrive although transfers complete; polling keeps serving the controller\n") == 0) {
        SilentLogs++;
    }
    if (strcmp(format, "%s at %02x:%02x.%u: resume: the PCI header saved at start is missing or invalid; controller stopped as removed\n") == 0) {
        MissingHeaderLogs++;
    }
}

static void PowerEndHubRead(PRDCU_EHCI_EXT ext, PRDCU_EHCI_EXT receiver, NTSTATUS status, BOOLEAN wait)
{
    CHECK(ext == &CaseExt && receiver == NULL && !wait &&
          (status == STATUS_DEVICE_NOT_CONNECTED || status == STATUS_DEVICE_NOT_READY),
          "end the active read before teardown");
}

void RdcuSvcWaitCancel(RDCU_HOST *host, RDCU_U32 cancel)
{
    CHECK(host == &CaseHost && cancel != RDCU_CANCEL_NONE, "cancel before stopping");
    host->Cancel = cancel;
}

#define Fdo PowerFdo
#include "test_ehci_notice.inc"
#undef Fdo

RDCU_U32 RdcuCtlWork(RDCU_CTL *ctl, RDCU_U32 *notBefore)
{
    (void)notBefore;
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && !CoreClosed, "work uses the running controller handle");
    if (CaseHost.Cancel == RDCU_CANCEL_NONE) {
        CHECK(WorkerLooks == 1 && !Disconnects && CaseExt.IntRestoreOwed,
              "production WorkAll runs after the pre-work line check");
        CoreWorkCalls++;
        /* USBINTR is off but neither PIRQ nor PCI Interrupt Disable
           contained the unmaskable UHCI causes. */
        UhciUsbintrMasked = TRUE;
        RdcuSvcDeliveryPolled(&CaseHost);
    }
    return RDCU_WORK_IDLE;
}

RDCU_BOOL RdcuCtlStop(RDCU_CTL *ctl, RDCU_BOOL gone)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && !CoreClosed && !Disconnects &&
          (CaseHost.Cancel == RDCU_CANCEL_GONE) == (gone != RDCU_FALSE),
          "stop with the connected handler still available");
    StopCalls++;
    CoreStopped = TRUE;
    return HaltProof;
}

RDCU_STATUS RdcuCtlSuspend(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CaseExt.IntPowerBusy, "suspend under the power guard");
    return PowerAnswer;
}

RDCU_STATUS RdcuCtlResume(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CaseExt.IntPowerBusy, "resume under the power guard");
    CoreStopped = TRUE;  /* The failure answers exercised here include the internal stop. */
    return PowerAnswer;
}

static void PowerCtlClose(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CaseExt.Interrupt == NULL && !CaseExt.IntArmed,
          "close after interrupt disarm and disconnect");
    CoreClosed++;
}

static RDCU_STATUS PowerCtlStart(RDCU_CTL *ctl, const RDCU_START *start, RDCU_STARTED *started)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && !CaseExt.IntArmed &&
          (start->IrqMode == RDCU_IRQ_LINE) == (CaseExt.Interrupt == &CaseInterrupt),
          "core start sees the connected handler with the gate closed, or starts polled");
    StartSeen = *start;
    StartCalls++;
    started->WorkPeriodMs = 20;
    return StartAnswer;
}

static void PowerCtlRelease(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CoreClosed == 1, "release a failed start after close");
    StartReleases++;
}

static int *DeferredThread;

void RdcuCtlDeferred(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && DeferredThread == KeGetCurrentThread() && CaseHost.InDeferred,
          "poll still serves transfers while line observation is suppressed");
}

#define RDCU_EHCI_HS_CREATED 0
#define UsbMemSet memset
#define RdcuEhciOsStartSettings(host) ((void)(host))
#define RdcuEhciClockResolutionMs() 10
#define RdcuCtlStart PowerCtlStart
#define RdcuCtlRelease PowerCtlRelease
#undef RdcuEhciPollAll
#define RdcuEhciPollAll PowerPollAll
#undef HcSuspend
#undef PmState
#define HcClose PowerHcClose
#define HcRelease PowerHcRelease
#define RdcuCtlClose PowerCtlClose
#define RdcuEhciDoorEndHubRead PowerEndHubRead
#undef UsbLog
#define UsbLog PowerLog
#define RdcuSvcClockMs PowerClock
#define TypeName(type) ((void)(type), "controller")
#include "test_ehci_watchdog.inc"
#undef RdcuEhciPollAll
#undef RdcuCtlRelease
#undef RdcuCtlStart
#undef RdcuEhciClockResolutionMs
#undef RdcuEhciOsStartSettings
#undef UsbMemSet
#undef TypeName
#undef RdcuSvcClockMs
#undef RdcuEhciDoorEndHubRead
#undef RdcuCtlClose
#undef HcClose
#undef HcRelease
#undef UsbLog
#define UsbLog CaseLog

static void SetWatchdogLine(void)
{
    memset(&CaseHost, 0, sizeof(CaseHost));
    CaseHost.Ctl = (RDCU_CTL *)&CaseHost;
    CaseHost.State = RDCU_EHCI_HS_RUNNING;
    CaseHost.PowerFdo = &CaseExt;
    CaseHost.WorkPeriodMs = 100;
    CaseExt.HcType = RDCU_EHCI_HC_UHCI;
    CaseExt.WinKind = RDCU_WINDOW_IO;
    CaseExt.StartBar0 = HeaderBar = 0x1001UL;
    CaseExt.StartCmd = HeaderCommand = 5;
    CaseExt.PciId = HeaderId = 0x43211234UL;
    CaseExt.PciKnown = CaseExt.StartHeaderValid = TRUE;
    CaseExt.Host = &CaseHost;
    CaseExt.DState = RDCU_EHCI_D0;
    CaseExt.IntArmed = 1;
    CaseExt.IrqPreference = RDCU_IRQ_LINE;
    CaseExt.IntGranted = TRUE;
    CaseExt.Interrupt = &CaseInterrupt;
    CaseExt.IntCtl = CaseHost.Ctl;
    Fdos[0] = &CaseExt;
    IrqEnabled = 1;
    EnteredIsr = IrqExcluded = 0;
    CoreStopped = CoreClosed = StopCalls = FinalMasks = FinalMaskLogs = SilentLogs = 0;
    DecodeValid = TRUE;
    DxLogs = MissingHeaderLogs = CoreWorkCalls = StartCalls = StartReleases = 0;
    UhciUsbintrMasked = FALSE;
    StartAnswer = RDCU_OK;
    HaltProof = RDCU_TRUE;
    PowerAnswer = RDCU_OK;
    Polls = MaskCalls = RestoreCalls = Fences = Disconnects = DeliveryWrites = 0;
    RetryMaskAnswer = MaskAnswer = RestoreAnswer = RDCU_OK;
    NowMs = CompletedTransfers = 0;
    HeaderReads = HeaderWrites = FirstWriteAfterRead = Connects = 0;
    ShortReads = OnesReads = RefuseBarWrite = ApplyPciMaskOnFailure = 0;
    CorruptCommand = DisableAtRestore = 0;
}

static void ResetWatchdog(void)
{
    memset(&CaseExt, 0, sizeof(CaseExt));
    memset(&CoreState, 0, sizeof(CoreState));
    CoreOwner = NULL;
    SetWatchdogLine();
}

static void test_start_interrupt_caps(void)
{
    static const struct {
        ULONG Type, Class, Window;
    } types[] = {
        { RDCU_EHCI_HC_UHCI, RDCU_PCI_CLASS_UHCI, RDCU_WINDOW_IO },
        { RDCU_EHCI_HC_OHCI, RDCU_PCI_CLASS_OHCI, RDCU_WINDOW_MEMORY },
        { RDCU_EHCI_HC_EHCI, RDCU_PCI_CLASS_EHCI, RDCU_WINDOW_MEMORY }
    };
    unsigned int i;
    int line;

    for (i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        for (line = 0; line <= 1; line++) {
            ResetWatchdog();
            CHECK(CoreEnter(CoreRundown), "start owns the lifecycle gate");
            CaseHost.State = RDCU_EHCI_HS_CREATED;
            CaseExt.HcType = types[i].Type;
            CaseExt.PciClass = types[i].Class;
            CaseExt.WinKind = types[i].Window;
            CaseExt.Interrupt = NULL;
            CaseExt.IntArmed = 0;
            CaseExt.IntGranted = (BOOLEAN)line;
            CHECK(HcStart(&CaseExt) == USB_OK && StartCalls == 1 &&
                  CaseHost.State == RDCU_EHCI_HS_RUNNING && CaseHost.WorkPeriodMs == 20,
                  "start runs the selected controller");
            CHECK(StartSeen.Id.Class == types[i].Class &&
                  StartSeen.IrqMode == (line ? RDCU_IRQ_LINE : RDCU_IRQ_NONE) &&
                  (StartSeen.Caps & (RDCU_CAP_WORK_THREAD | RDCU_CAP_INTX_OWNED)) ==
                      (RDCU_CAP_WORK_THREAD | RDCU_CAP_INTX_OWNED),
                  "each controller start grants INTx ownership and keeps the worker capability");
            CoreLeave();
        }
    }

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "failed start owns the lifecycle gate");
    CaseHost.State = RDCU_EHCI_HS_CREATED;
    CaseExt.Interrupt = NULL;
    CaseExt.IntArmed = 0;
    StartAnswer = RDCU_E_FAILED;
    CHECK(HcStart(&CaseExt) != USB_OK && Connects == 1 && Disconnects == 1 &&
          CoreClosed == 1 && StartReleases == 1 && CaseHost.State == RDCU_EHCI_HS_RELEASED,
          "failed line start disconnects, closes, and releases the controller");
    CoreLeave();
}

static void test_passive_poll_in_dx(void)
{
    int state;

    for (state = 0; state < 4; state++) {
        ResetWatchdog();
        EventIrql = PASSIVE_LEVEL;
        CHECK(CoreEnter(CoreRundown), "passive poll owns the lifecycle gate");
        IntBaseline(&CaseExt);
        CaseExt.IntDxDropped = (BOOLEAN)(state == 1);
        if (state == 2) {
            CaseExt.DState = RDCU_EHCI_D0 + 3;
        }
        CaseExt.IntArmed = state != 3;
        CHECK(IntLineActive(&CaseExt) == (state == 0),
              "a dropped line, non-D0 device, or closed gate is inactive");
        CompletedTransfers++;
        NowMs = 100;
        PowerPollAll();
        NowMs = 2200;
        PowerPollAll();
        CHECK(SilentLogs == (state == 0), "only a live line can be reported silent by a passive poll");
        CoreLeave();
    }
}

static void WatchAt(ULONG now)
{
    NowMs = now;
    IntWatch(&CaseExt, now);
}

static void test_watchdog_delivery(void)
{
    static const RDCU_STATUS settled[] = { RDCU_OK, RDCU_E_GONE };
    unsigned int i;

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "watchdog enters with lifecycle gate");
    IntBaseline(&CaseExt);
    WatchAt(100);
    CompletedTransfers++;
    WatchAt(200);
    WatchAt(2100);
    CHECK(SilentLogs == 1 && MaskCalls == 0 && RestoreCalls == 0 && Disconnects == 0 &&
          CaseExt.IntArmed, "host observes transfer silence without requesting delivery");
    CaseExt.IntClaims += 20100;
    WatchAt(2200);
    CHECK(MaskCalls == 0 && RestoreCalls == 0 && Disconnects == 0 &&
          CaseExt.IntArmed, "host leaves storm fallback to the core");
    CoreLeave();

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "restore retries enter with lifecycle gate");
    IntBaseline(&CaseExt);
    CaseExt.IntRestoreOwed = TRUE;
    RestoreAnswer = RDCU_E_BUSY;
    WatchAt(99);
    CHECK(RestoreCalls == 0, "restore waits for the first full interval");
    WatchAt(100);
    CHECK(RestoreCalls == 1 && CaseExt.IntRestoreOwed && Disconnects == 0,
          "BUSY preserves the restore debt");
    RestoreAnswer = RDCU_E_FAILED;
    WatchAt(199);
    CHECK(RestoreCalls == 1, "BUSY restarts the restore interval");
    WatchAt(200);
    CHECK(RestoreCalls == 2 && CaseExt.IntRestoreOwed && Disconnects == 0,
          "FAILED preserves the restore debt");
    RestoreAnswer = RDCU_OK;
    WatchAt(299);
    CHECK(RestoreCalls == 2, "FAILED restarts the restore interval");
    WatchAt(300);
    CHECK(RestoreCalls == 3 && !CaseExt.IntRestoreOwed && Disconnects == 0 &&
          CaseExt.IntLookMs == 300 && MaskCalls == 0,
          "successful retry settles the debt and starts a new baseline");
    CaseExt.IntRestoreOwed = TRUE;
    RestoreAnswer = RDCU_E_GONE;
    WatchAt(400);
    CHECK(RestoreCalls == 4 && Disconnects == 1 && !CaseExt.IntRestoreOwed,
          "GONE on a restore retry disconnects");
    CoreLeave();

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "publish a polled notice before the worker runs");
    RdcuSvcDeliveryPolled(&CaseHost);
    CoreLeave();
    MaskAnswer = RetryMaskAnswer = RDCU_E_FAILED;
    KickOnNone = TRUE;
    RdcuEhciWorkerEvent = 1;
    Stopping = WorkerWaits = WorkerLooks = WorkerDelays = 0;
    QuietDeferral = 0;
    WorkerWatch = IntWatchAll;
    WorkerThread(NULL);
    WorkerWatch = NULL;
    CHECK(WorkerLooks == 2 && MaskCalls == 1,
          "first NONE is immediate and the second worker check cannot retry at the same time");
    CHECK(WorkerWaits == 1 && WorkerDelays == 1 && RdcuEhciWorkerEvent,
          "the worker delays even when FAILED NONE signals its event");

    CHECK(CoreEnter(CoreRundown), "check the containment retry deadline");
    NowMs = RDCU_EHCI_IRQ_LOOK_MS - 1;
    (void)IntWatchAll();
    CHECK(MaskCalls == 1, "persistent FAILED cannot retry before the deadline");
    NowMs++;
    (void)IntWatchAll();
    CHECK(MaskCalls == 2 && CaseExt.IntArmed && !Disconnects,
          "persistent FAILED retries at the deadline and keeps the handler armed");
    CoreLeave();
    KickOnNone = FALSE;
    RdcuEhciWorkerEvent = 0;

    for (i = 0; i < sizeof(settled) / sizeof(settled[0]); i++) {
        ResetWatchdog();
        CaseExt.IntRestoreOwed = TRUE;
        CaseHost.WorkOwed = 1;
        NowMs = RDCU_EHCI_IRQ_LOOK_MS - 1;
        MaskAnswer = RDCU_E_FAILED;
        RetryMaskAnswer = RDCU_E_BUSY;
        ApplyPciMaskOnFailure = TRUE;
        EnteredIsr = TRUE;
        Stopping = WorkerWaits = WorkerLooks = WorkerDelays = 0;
        QuietDeferral = 0;
        WorkerWaitResult = STATUS_TIMEOUT;
        WorkerWatch = IntWatchAll;
        WorkerThread(NULL);
        WorkerWatch = NULL;
        CHECK(WorkerLooks == 2 && CoreWorkCalls == 1 && RestoreCalls == 0 && MaskCalls == 1,
              "worker dispatches real work then requests containment on the polled notice");
        CHECK(UhciUsbintrMasked && IrqEnabled && (HeaderCommand & CASE_PCI_INT_DISABLE) &&
              CaseExt.IntPolled && !CaseExt.IntRestoreOwed && CaseExt.IntArmed &&
              CaseExt.Interrupt == &CaseInterrupt && !Fences && !Disconnects,
              "FAILED keeps polling and residual UHCI claims even with bit 10 set");

        CHECK(CoreEnter(CoreRundown), "a later pass owns the lifecycle gate");
        NowMs += RDCU_EHCI_IRQ_LOOK_MS;
        CaseExt.IntPowerBusy = TRUE;
        (void)IntWatchAll();
        CHECK(MaskCalls == 1, "power entry defers containment");
        CaseExt.IntPowerBusy = FALSE;
        (void)IntWatchAll();
        CHECK(MaskCalls == 2 && CaseExt.IntPolled && CaseExt.IntArmed &&
              CaseExt.Interrupt == &CaseInterrupt && !Fences && !Disconnects,
              "BUSY keeps the handler and polled delivery until the next pass");
        MaskAnswer = settled[i];
        NowMs += RDCU_EHCI_IRQ_LOOK_MS - 1;
        (void)IntWatchAll();
        CHECK(MaskCalls == 2, "BUSY also restarts the retry interval");
        NowMs++;
        (void)IntWatchAll();
        CHECK(MaskCalls == 3 && !RestoreCalls && Fences == 1 && Disconnects == 1 &&
              !CaseExt.IntPolled && !CaseExt.IntArmed && CaseExt.Interrupt == NULL &&
              !EnteredIsr && Polls == 1,
              "OK and GONE fence, disarm and disconnect the handler");
        CoreLeave();
    }
    Fdos[0] = NULL;
}

static void test_final_mask(void)
{
    static const struct {
        RDCU_STATUS First, Retry;
        int Attempts, Logs;
    } cases[] = {
        { RDCU_OK,             RDCU_E_FAILED, 1, 0 },
        { RDCU_E_GONE,         RDCU_E_FAILED, 1, 0 },
        { RDCU_E_FAILED,       RDCU_OK,       2, 0 },
        { RDCU_E_BUSY,         RDCU_E_GONE,   2, 0 },
        { RDCU_E_NOT_SUPPLIED, RDCU_OK,       2, 0 },
        { RDCU_E_FAILED,       RDCU_E_BUSY,   2, 1 },
        { RDCU_E_BUSY,         RDCU_E_FAILED, 2, 1 }
    };
    static const char *sites[] = { "present stop", "suspend failure", "resume LOST", "resume FAILED" };
    unsigned int site, i;
    int connected;

    for (site = 0; site < sizeof(sites) / sizeof(sites[0]); site++) {
        for (connected = 0; connected <= 1; connected++) {
            for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
                int result;

                ResetWatchdog();
                if (!connected) {
                    CaseExt.IntArmed = 0;
                    CaseExt.Interrupt = NULL;
                    CaseExt.IntCtl = NULL;
                }
                CHECK(CoreEnter(CoreRundown), "teardown owns the gate");
                if (!connected) {
                    CHECK(IntMaskLine(&CaseExt) == RDCU_E_NOT_SUPPLIED && MaskCalls == 0,
                          "pre-stop mask skip supplies no proof");
                }
                MaskAnswer = cases[i].First;
                RetryMaskAnswer = cases[i].Retry;
                HaltProof = cases[i].First != RDCU_E_GONE ? RDCU_TRUE : RDCU_FALSE;
                if (site == 0) {
                    result = HcStop(&CaseExt, FALSE);
                } else if (site == 1) {
                    PowerAnswer = RDCU_E_FAILED;
                    result = HcSuspend(&CaseExt);
                } else {
                    PowerAnswer = site == 2 ? RDCU_E_LOST : RDCU_E_FAILED;
                    result = HcResume(&CaseExt);
                }
                CHECK(result == (site == 0 ? (HaltProof ? USB_OK : USB_ERR_DMAKEPT) :
                                RdcuEhciSeamStatus(PowerAnswer, CaseHost.DmaKept)),
                      "mask answer does not replace the halt or power result");
                CHECK(StopCalls == (site < 2) && FinalMasks == cases[i].Attempts &&
                      MaskCalls == cases[i].Attempts + (site < 2 && connected), sites[site]);
                CHECK(FinalMaskLogs == cases[i].Logs && Disconnects == connected &&
                      CoreClosed == 1 && CaseHost.State == RDCU_EHCI_HS_STOPPED,
                      "mandatory teardown reports only unproven masks and closes");
                CoreLeave();
            }
        }
    }
}

static void LowerDx(void)
{
    DecodeValid = FALSE;
    if (CaseExt.Interrupt != NULL) {
        IrqExcluded = TRUE;
        CHECK(!Isr(CaseExt.Interrupt, &CaseExt),
              "the retained ISR declines a shared interrupt as lower power invalidates decode");
        IrqExcluded = FALSE;
    }
}

static void test_dx_forward_and_return(void)
{
    static const struct {
        ULONG Type;
        RDCU_STATUS Mask, Retry;
        int PciMaskOnFailure, SnapshotMissing;
    } cases[] = {
        { RDCU_EHCI_HC_UHCI, RDCU_OK,       RDCU_OK,       0, 0 },
        { RDCU_EHCI_HC_UHCI, RDCU_E_FAILED, RDCU_OK,       0, 0 },
        { RDCU_EHCI_HC_EHCI, RDCU_E_BUSY,   RDCU_E_FAILED, 1, 0 },
        { RDCU_EHCI_HC_OHCI, RDCU_E_FAILED, RDCU_E_BUSY,   0, 0 },
        { RDCU_EHCI_HC_UHCI, RDCU_E_FAILED, RDCU_E_GONE,   0, 0 },
        { RDCU_EHCI_HC_UHCI, RDCU_E_GONE,   RDCU_E_GONE,   0, 0 },
        { RDCU_EHCI_HC_UHCI, RDCU_E_BUSY,   RDCU_E_BUSY,   0, 1 }
    };
    struct _CASE_IRP irp;
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int masks = cases[i].Mask == RDCU_OK ? 1 : 2;
        RDCU_STATUS result = masks == 1 ? cases[i].Mask : cases[i].Retry;
        int snapshotMissing = cases[i].SnapshotMissing;
        int contained = result == RDCU_OK;
        int gone = result == RDCU_E_GONE;
        ULONG disabled = (contained || cases[i].PciMaskOnFailure) ? CASE_PCI_INT_DISABLE : 0;

        reset_gate_caller(&irp, 100);
        SetWatchdogLine();
        CaseExt.StartHeaderValid = !snapshotMissing;
        CaseExt.HcType = cases[i].Type;
        CaseDropLine = IntDropForDx;
        CaseExt.DevStage = DEV_SUSPEND;
        CaseExt.DevTarget = PowerDeviceD0 + 3;
        if (CaseExt.HcType != RDCU_EHCI_HC_UHCI) {
            CaseExt.WinKind = RDCU_WINDOW_MEMORY;
            CaseExt.StartBar0 = HeaderBar = 0xFABC1000UL;
            CaseExt.StartCmd = HeaderCommand = 6;
        }
        irp.IoStatus.Status = STATUS_SUCCESS;
        MaskAnswer = cases[i].Mask;
        RetryMaskAnswer = cases[i].Retry;
        RestoreAnswer = gone ? RDCU_E_GONE : RDCU_OK;
        ApplyPciMaskOnFailure = cases[i].PciMaskOnFailure;
        EnteredIsr = TRUE;
        CaseLowerPower = LowerDx;
        PowerSuspend(&CaseExt, &irp);
        CaseLowerPower = NULL;
        check_power_caller(&irp, STATUS_SUCCESS, 1);
        CHECK(MaskCalls == masks && !Disconnects && Fences == 1 &&
              CaseExt.Interrupt == &CaseInterrupt && !CaseExt.IntArmed &&
              !EnteredIsr && CaseExt.IntDxDropped,
              "Dx retries NONE once and fences the retained handler with its gate closed");
        CHECK(!HeaderReads && !HeaderWrites && DxLogs == !contained &&
              (HeaderCommand & CASE_PCI_INT_DISABLE) == disabled &&
              IrqEnabled == !contained,
              "Dx leaves PCI containment to the core and reports unproven containment once");

        CHECK(CoreEnter(CoreRundown), "watchdog takes the gate during Dx");
        (void)IntWatchAll();
        CoreLeave();
        CHECK(MaskCalls == masks && !RestoreCalls && !Disconnects,
              "watchdog leaves Dx delivery alone");

        DecodeValid = TRUE;
        memset(&irp, 0, sizeof(irp));
        CaseExt.PowerRefs = 1;
        irp.IoStatus.Status = STATUS_SUCCESS;
        CaseReturnLine = IntReturnFromDx;
        StartNextAt(&irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
        PowerResume(&CaseExt, &irp);
        check_power_caller(&irp, STATUS_SUCCESS, 0);
        CHECK(!Connects && RestoreCalls == !snapshotMissing && Disconnects == gone &&
              HeaderReads == !snapshotMissing && !HeaderWrites && DisableAtRestore == disabled &&
              (HeaderCommand & CASE_PCI_INT_DISABLE) == 0 &&
              CaseWakeGone == (unsigned int)snapshotMissing &&
              !CaseExt.IntRestoreOwed && !CaseExt.IntDxDropped,
              "D0 checks the header and leaves Interrupt Disable to the core on LINE");
    }
}

static void test_dx_header_restore(void)
{
    static const struct {
        int ShortStart, ShortWake, OnesWake, ReplaceId, RefuseBar, WakeDisabled;
        ULONG Corrupt;
        int Reads, Writes, Gone;
    } cases[] = {
        { 0, 0, 0, 0, 0, 0, 0,                     2, 2, 0 },
        { 1, 0, 0, 0, 0, 0, 0,                     0, 0, 1 },
        { 0, 1, 0, 0, 0, 0, 0,                     3, 2, 0 },
        { 0, 0, 1, 0, 0, 0, 0,                     3, 2, 0 },
        { 0, 1, 1, 0, 0, 0, 0,                     2, 0, 1 },
        { 0, 0, 0, 1, 0, 0, 0,                     1, 0, 1 },
        { 0, 0, 0, 2, 0, 0, 0,                     1, 0, 1 },
        { 0, 0, 0, 0, 1, 0, 0,                     2, 2, 1 },
        { 0, 0, 0, 0, 0, 0, 4,                     2, 2, 1 },
        { 0, 0, 0, 0, 0, 0, 0x40,                  2, 2, 1 },
        { 0, 0, 0, 0, 0, 0, CASE_PCI_INT_DISABLE,   2, 2, 0 },
        { 0, 0, 0, 0, 0, 1, 0,                     2, 2, 0 },
        { 0, 0, 0, 0, 0, 1, CASE_PCI_INT_DISABLE,   2, 2, 0 }
    };
    struct _CASE_IRP irp;
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int gone = cases[i].Gone;

        reset_gate_caller(&irp, 100);
        SetWatchdogLine();
        CHECK(CoreEnter(CoreRundown), "take the gate for the start snapshot");
        if (!cases[i].WakeDisabled) {
            HeaderCommand |= CASE_PCI_INT_DISABLE;
        }
        ShortReads = cases[i].ShortStart;
        PowerAtStart(&CaseExt);
        CoreLeave();
        CHECK(CaseExt.PciKnown && CaseExt.StartHeaderValid == !cases[i].ShortStart,
              "the valid start snapshot is separate from knowing the PCI location");
        CaseExt.DState = PowerDeviceD0 + 3;
        CaseExt.IntArmed = 0;
        CaseExt.Interrupt = NULL;
        CaseExt.IntCtl = NULL;
        CaseExt.IntDxDropped = TRUE;
        HeaderBar += 0x1000UL;
        HeaderCommand = cases[i].WakeDisabled ? CASE_PCI_INT_DISABLE : 0;
        HeaderId ^= cases[i].ReplaceId == 1 ? 0x10000UL : (cases[i].ReplaceId == 2 ? 1UL : 0);
        HeaderReads = 0;
        ShortReads = cases[i].ShortWake;
        OnesReads = cases[i].OnesWake;
        RefuseBarWrite = cases[i].RefuseBar;
        CorruptCommand = cases[i].Corrupt;

        irp.IoStatus.Status = STATUS_SUCCESS;
        CaseReturnLine = IntReturnFromDx;
        StartNextAt(&irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
        PowerResume(&CaseExt, &irp);
        check_power_caller(&irp, STATUS_SUCCESS, 0);
        CHECK(HeaderReads == cases[i].Reads && HeaderWrites == cases[i].Writes && !CaseExt.IntDxDropped,
              "D0 bounds read retries, repairs only the saved function, and reads back every write");
        CHECK(!HeaderWrites || FirstWriteAfterRead == 1 + cases[i].ShortWake + cases[i].OnesWake,
              "D0 retries a short or all-ones header without writing");
        CHECK(Connects == !gone && CaseExt.IntArmed == !gone && RestoreCalls == !gone &&
              CaseWakeGone == (unsigned int)gone && PowerInvalidates == (unsigned int)gone,
              "D0 restores LINE only after BAR and host Command verification");
        CHECK(gone || (DisableAtRestore == ((cases[i].WakeDisabled ? CASE_PCI_INT_DISABLE : 0) ^
                                           (cases[i].Corrupt & CASE_PCI_INT_DISABLE)) &&
                       (HeaderCommand & CASE_PCI_INT_DISABLE) == 0),
              "D0 accepts bit 10 read-back changes and leaves the bit for the core on LINE");
    }
}

static void test_missing_start_header(void)
{
    int shortRead;

    for (shortRead = 0; shortRead <= 1; shortRead++) {
        ResetWatchdog();
        CHECK(CoreEnter(CoreRundown), "header validation owns the lifecycle gate");
        ShortReads = shortRead;
        if (!shortRead) {
            HeaderId = 0xFFFFFFFFUL;
        }
        PowerAtStart(&CaseExt);
        CHECK(CaseExt.PciKnown && !CaseExt.StartHeaderValid,
              "invalid and short snapshots leave the PCI function known");
        HeaderReads = 0;
        CHECK(HeaderOk(&CaseExt, FALSE) && MissingHeaderLogs == 0,
              "ordinary resume and restart skip a missing or invalid snapshot");
        CHECK(!HeaderOk(&CaseExt, TRUE) && MissingHeaderLogs == 1,
              "returning the line requires a valid start snapshot");
        CHECK(!HeaderReads && !HeaderWrites, "missing snapshots cause no PCI inspection or repair");
        CoreLeave();
    }
}

static void test_dx_line_policy(void)
{
    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "power line changes enter with the lifecycle gate");
    EnteredIsr = TRUE;
    IntSync(&CaseExt, FALSE);
    CHECK(Fences == 1 && Polls == 1 && !EnteredIsr,
          "power fence drains an entered handler");
    IntDropForDx(&CaseExt);
    CHECK(MaskCalls == 1 && !Disconnects && !IrqEnabled && !CaseExt.IntArmed &&
          CaseExt.IntDxDropped && CaseHost.State == RDCU_EHCI_HS_RUNNING,
          "unsupported suspend masks and fences the line while the core stays running");
    IntReturnFromDx(&CaseExt);
    CHECK(RestoreCalls == 1 && IrqEnabled && CaseExt.IntArmed && !CaseExt.IntDxDropped &&
          CaseHost.State == RDCU_EHCI_HS_RUNNING,
          "D0 restores the retained line without restarting the core");
    IntDisconnect(&CaseExt);
    CaseExt.IrqPreference = RDCU_IRQ_NONE;
    IntDropForDx(&CaseExt);
    IntReturnFromDx(&CaseExt);
    CHECK(MaskCalls == 1 && RestoreCalls == 1 && CaseExt.Interrupt == NULL && !CaseExt.IntDxDropped,
          "the Dx and D0 line policy leaves a polled controller alone");
    CoreLeave();

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "power serializes with watchdog containment");
    RdcuSvcDeliveryPolled(&CaseHost);
    MaskAnswer = RetryMaskAnswer = RDCU_E_FAILED;
    IntDropForDx(&CaseExt);
    CHECK(!CaseExt.IntArmed && CaseExt.IntPolled && CaseExt.Interrupt == &CaseInterrupt,
          "Dx closes even a retained polled handler after its containment retry");
    CHECK(IntReturnFromDx(&CaseExt) && CaseExt.IntArmed && CaseExt.IntPolled && !RestoreCalls,
          "D0 rearms the retained handler and preserves polling");
    MaskAnswer = RDCU_OK;
    (void)IntWatchAll();
    CHECK(MaskCalls == 3 && Disconnects == 1 && !CaseExt.IntArmed,
          "the worker can finish containment after D0");
    CoreLeave();
}
