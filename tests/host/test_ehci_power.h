/*
 * EHCI watchdog delivery driven with a connected interrupt object.
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

typedef int *PKINTERRUPT;
static struct RdcuHost CaseHost;
static int CaseInterrupt;
static int EnteredIsr, IrqExcluded, IrqEnabled;
static int CoreStopped, CoreClosed, StopCalls, FinalMasks, FinalMaskLogs;
static int SilentLogs, DxLogs, MissingHeaderLogs, UnrestoredHeaderLogs;
static int CoreWorkCalls, UhciUsbintrMasked;
static BOOLEAN KickOnNone;
static int CoreCalls, RegisterReads, WindowOffWrites, WindowOffLogs, GoneMaskLogs;
static int WindowOffUnavailableLogs;
static int PendingSource, OwedMaskExpected, RefusePciMask, UnimplementedPciMask;
static int StartedLine, MaskArmed, PciMaskWrites, FinalPciMaskWrites, PciMaskProven;
static ULONG RefuseWindowOff, ExpectedWindowOff;
static int WindowIsClosed, ExpectWindowClosed, OffReadMissing, NoHeaderOnRead;
static int OffReadShort, OffReadReplaced, OffReads, GoneHeaderLogs;
static ULONG BeforeDxCommand;
static RDCU_STATUS RetryMaskAnswer;
static RDCU_BOOL HaltProof;
static RDCU_STATUS PowerAnswer;
static int Polls, MaskCalls, RestoreCalls, Fences, Disconnects, DeliveryWrites;
static RDCU_STATUS MaskAnswer, RestoreAnswer;
static ULONG NowMs, CompletedTransfers;
static ULONG HeaderBar, HeaderCommand, HeaderId;
static ULONG CorruptCommand, DisableAtRestore, HeaderReadLimit;
static int HeaderReads, HeaderWrites, FirstWriteAfterRead, Connects;
static int ShortReads, ShortAfterRepair, OnesReads, RefuseBarWrite, ApplyPciMaskOnFailure;
static RDCU_START StartSeen;
static RDCU_STATUS StartAnswer, FirstStartAnswer;
static BOOLEAN FirstStartKeepsDma, FirstStartGoesAway;
static int StartCalls, StartReleases, LineRefusalLogs;
static int ModelRetainedSleep, CoreSleeping, LowerD0Ok;
static int ResumeCalls, SnapshotCalls, KeptForever, UnexpectedResumeLogs, ReadbackGone;
static int DeferredCalls, RestartCalls;
static NTSTATUS ConnectAnswer;

#define CASE_PCI_INT_DISABLE 0x0400UL

static BOOLEAN NTAPI Isr(PKINTERRUPT Interrupt, PVOID Context);

static LONG InterlockedIncrement(volatile LONG *value)
{
    return ++*value;
}

static void RdcuEhciOsWindowClose(struct RdcuHost *host, BOOLEAN closed)
{
    CHECK(CoreState.Held && host == &CaseHost && (!closed || CoreCalls == 0),
          "change the window before any core call");
    WindowIsClosed = closed;
}

static void CaseCoreCall(void)
{
    CHECK(CoreState.Held && CaseExt.Host == &CaseHost && !IrqExcluded,
          "passive controller work owns the lifecycle gate");
    CHECK(WindowIsClosed == ExpectWindowClosed,
          "PCI validation sets the register window state before every core call");
    CaseWorkRan();
    CoreCalls++;
}

static ULONG WindowEnable(void)
{
    return CaseExt.WinKind == RDCU_WINDOW_IO ? RDCU_EHCI_CMD_IOSE : RDCU_EHCI_CMD_MSE;
}

static int WindowAnswers(void)
{
    return HeaderId == CaseExt.PciId && HeaderBar == CaseExt.StartBar0 &&
           (HeaderCommand & WindowEnable()) != 0;
}

static ULONG ReadRegister(void)
{
    RegisterReads++;
    if (WindowIsClosed) {
        return 0xFFFFFFFFUL;
    }
    CHECK(!(HeaderCommand & WindowEnable()) || HeaderBar == CaseExt.StartBar0,
          "core register access with decode enabled at the wrong BAR");
    return WindowAnswers() ? 0 : 0xFFFFFFFFUL;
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
    SnapshotCalls++;
    if (ModelRetainedSleep) {
        CHECK(ResumeCalls == 1 && IrqEnabled &&
              (RestoreCalls != 0 || CaseExt.HcType == RDCU_EHCI_HC_EHCI),
              "take the baseline only after the resumed line is enabled");
    }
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
    if (CoreSleeping && CaseExt.HcType == RDCU_EHCI_HC_EHCI) {
        return RDCU_FALSE;
    }
    return ReadRegister() != 0xFFFFFFFFUL && IrqEnabled ? RDCU_TRUE : RDCU_FALSE;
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
    if (NT_SUCCESS(ConnectAnswer)) {
        *irq = &CaseInterrupt;
    }
    return ConnectAnswer;
}

/* The host grants Command ownership even for polled starts. In these
   cases IrqNeedsCommand depends on StartedLine or an owed register mask. */
static void ModelPciMask(void)
{
    ULONG command = HeaderId == CaseExt.PciId ? HeaderCommand : 0xFFFFUL;

    PciMaskProven = FALSE;
    if ((!StartedLine && !MaskArmed) || command == 0xFFFFUL) {
        return;
    }
    PciMaskWrites++;
    FinalPciMaskWrites += CoreStopped;
    if (!RefusePciMask && !UnimplementedPciMask) {
        HeaderCommand = command | CASE_PCI_INT_DISABLE;
    }
    command = HeaderCommand;
    PciMaskProven = !RefusePciMask && command != 0xFFFFUL &&
                    (command & CASE_PCI_INT_DISABLE) != 0;
}

static void IoDisconnectInterrupt(PKINTERRUPT irq)
{
    CHECK(irq == &CaseInterrupt && CaseExt.IntArmed == 0 && !IrqExcluded,
          "disconnect drains the disarmed handler");
    if (PendingSource && HeaderId == CaseExt.PciId && LowerD0Ok) {
        CHECK(!IrqEnabled || PciMaskProven ||
              (OwedMaskExpected && FinalMaskLogs + GoneMaskLogs == 1),
              "disconnect leaves a pending interrupt masked or reports the owed mask");
    }
    IrqExcluded = TRUE;
    FinishEnteredIsr();
    IrqExcluded = FALSE;
    Disconnects++;
}

RDCU_STATUS RdcuCtlDelivery(RDCU_CTL *ctl, RDCU_U32 mode)
{
    int answers;

    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && !CoreClosed && (!CoreStopped || !Disconnects),
          "delivery uses the live controller handle before disconnect and close");
    if (mode == RDCU_IRQ_NONE && CoreSleeping && CaseExt.HcType == RDCU_EHCI_HC_EHCI) {
        /* The shared delivery entry leaves a sleeping EHCI to its stop. */
        MaskCalls++;
        return RDCU_OK;
    }
    if (mode == RDCU_IRQ_NONE && WindowIsClosed) {
        ModelPciMask();
    }
    answers = ReadRegister() != 0xFFFFFFFFUL;
    if ((CaseExt.Interrupt != NULL && answers) || mode == RDCU_IRQ_LINE) {
        CHECK(CaseExt.IntArmed && CaseExt.Interrupt == &CaseInterrupt,
              "register delivery changes while the connected ISR remains eligible");
    }
    if (mode == RDCU_IRQ_LINE) {
        CHECK(!CaseExt.PciKnown || (HeaderBar == CaseExt.StartBar0 &&
              ((HeaderCommand ^ CaseExt.StartCmd) & ~CASE_PCI_INT_DISABLE) == 0),
              "D0 validates the saved PCI window before restoring delivery");
        RestoreCalls++;
        DisableAtRestore = HeaderCommand & CASE_PCI_INT_DISABLE;
        if (!answers) {
            return RDCU_E_FAILED;
        }
        if (RestoreAnswer == RDCU_OK) {
            HeaderCommand &= ~CASE_PCI_INT_DISABLE;
            IrqEnabled = TRUE;
            DeliveryWrites++;
        }
        return RestoreAnswer;
    }
    MaskCalls++;
    if (ModelRetainedSleep && !WindowIsClosed &&
        CaseExt.HcType == RDCU_EHCI_HC_EHCI && MaskCalls == 1) {
        CHECK(ResumeCalls == 1 && IrqEnabled, "EHCI resume enables delivery before the present stop masks it");
    }
    if (KickOnNone) {
        RdcuEhciWorkerEvent = 1;
    }
    FinalMasks += CoreStopped;
    if (!answers) {
        return RDCU_E_FAILED;
    }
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
          (length == at + 4 || length == 256 || length == 6),
          "read PCI configuration for the retained function");
    if (CaseExt.DState != RDCU_EHCI_D0) {
        CHECK((!CaseExt.IntArmed || (ModelRetainedSleep && CaseExt.HcType == RDCU_EHCI_HC_EHCI)) &&
              !Connects && !RestoreCalls, "D0 completes PCI reads before connecting, rearming, or restoring LINE");
    }
    HeaderReads++;
    if (HeaderReads == NoHeaderOnRead) {
        return 0;
    }
    if (WindowOffWrites) {
        if (++OffReads <= OffReadMissing) {
            if (OffReads == 2) {
                HeaderId = 0xFFFFFFFFUL;
            }
            return 0;
        }
        if (OffReadReplaced) {
            HeaderId = CaseExt.PciId ^ 0x10000UL;
        }
        if (OffReadShort || OffReadReplaced) {
            length = 4;
        }
    }
    if (ReadbackGone && HeaderWrites) {
        HeaderId = 0xFFFFFFFFUL;
    }
    if (ShortAfterRepair && HeaderWrites == 2) {
        length = 4;
    } else if (ShortReads != 0) {
        ShortReads--;
        length = 4;
    } else if (OnesReads != 0) {
        OnesReads--;
        memset(hdr, 0xFF, length);
        return length;
    }
    if (HeaderReadLimit && length > HeaderReadLimit) {
        length = HeaderReadLimit;
    }
    memset(hdr, 0, length);
    for (i = 0; i < 4; i++) {
        if (length >= at + 4) {
            hdr[at + i] = (UCHAR)(HeaderBar >> (8 * i));
        }
        hdr[i] = (UCHAR)(HeaderId >> (8 * i));
    }
    if (length >= 6) {
        hdr[4] = (UCHAR)HeaderCommand;
        hdr[5] = (UCHAR)(HeaderCommand >> 8);
    }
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
        ULONG high = HeaderCommand & 0xFF00UL;

        CHECK(at == 4 && length == 1, "write only the Command low byte");
        if ((value & 7) == 0) {
            CHECK(WindowIsClosed && !CoreCalls && !RegisterReads,
                  "close the host window before the PCI Command disable write");
            CHECK(value == ExpectedWindowOff,
                  "window-off preserves unrelated bits from the usable Command or saved fallback");
            WindowOffWrites++;
            HeaderCommand = high | value | (HeaderCommand & RefuseWindowOff);
            CHECK((HeaderCommand & 0xFF00UL) == high,
                  "window-off leaves Interrupt Disable and the Command high byte untouched");
        } else {
            HeaderCommand = (high | (value & 0xFFUL)) ^ CorruptCommand;
        }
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
    if (strcmp(format, "%02x:%02x.%u: start failed with the interrupt line (status %d); retrying polled\n") == 0) {
        CHECK(StartCalls == 1 && StartReleases == 1 && CaseExt.Interrupt == NULL,
              "report the line refusal after releasing the first start");
        LineRefusalLogs++;
    }
    if (strcmp(format, "%s at %02x:%02x.%u: resume: the PCI header saved at start is missing or invalid; controller stopped as present\n") == 0) {
        MissingHeaderLogs++;
    }
    if (strcmp(format, "resume: configuration header still not as at the start (BAR at %02x %08x, command %04x); controller stopped as present\n") == 0) {
        UnrestoredHeaderLogs++;
    }
    if (strcmp(format, "%s at %02x:%02x.%u: resume: PCI I/O, memory or bus mastering still enabled after the Command write (command %02x)\n") == 0) {
        CHECK(WindowOffWrites == 1 && (HeaderCommand & 7), "log Command bits that fail to clear");
        WindowOffLogs++;
    }
    if (strcmp(format, "%s at %02x:%02x.%u: resume: PCI Command read-back unavailable after disabling the window\n") == 0) {
        CHECK(WindowOffWrites == 1, "log an unreadable Command after the window-off write");
        WindowOffUnavailableLogs++;
    }
    if (strcmp(format, "%s at %02x:%02x.%u: resume: %s and the interrupt mask is not proven\n") == 0) {
        CHECK(ResumeCalls == 1 && !CoreClosed && !Disconnects,
              "log the unproven resume mask before disconnect and close");
        GoneMaskLogs++;
    }
    if (strcmp(format, "resume: configuration header still not as at the start (BAR at %02x %08x, command %04x); controller stopped as gone\n") == 0) {
        GoneHeaderLogs++;
    }
    if (strcmp(format, "power: %s answered %d, not expected\n") == 0) {
        UnexpectedResumeLogs++;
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
    CHECK(gone || !CoreSleeping || !LowerD0Ok ||
          (CaseExt.HcType == RDCU_EHCI_HC_EHCI && WindowIsClosed),
          "a retained controller resumes before a present stop unless the EHCI window is closed");
    CHECK(!gone || !LowerD0Ok || HeaderId != CaseExt.PciId || NoHeaderOnRead,
          "a present function must not use the gone stop");
    CoreSleeping = FALSE;
    if (!gone && WindowIsClosed) {
        ModelPciMask();
        /* Unreadable USBINTR leaves Irq.Armed set for the final NONE. */
        MaskArmed = TRUE;
    }
    StopCalls++;
    CoreStopped = TRUE;
    if (gone || ReadRegister() == 0xFFFFFFFFUL || !HaltProof) {
        CaseHost.DmaKept = TRUE;
        return RDCU_FALSE;
    }
    return RDCU_TRUE;
}

RDCU_STATUS RdcuCtlSuspend(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CaseExt.IntPowerBusy, "suspend under the power guard");
    if (ModelRetainedSleep && PowerAnswer == RDCU_OK) {
        CoreSleeping = TRUE;
        IrqEnabled = FALSE;
        if (CaseExt.HcType != RDCU_EHCI_HC_EHCI) {
            ModelPciMask();
        }
    }
    return PowerAnswer;
}

RDCU_STATUS RdcuCtlResume(RDCU_CTL *ctl)
{
    RDCU_STATUS answer = PowerAnswer;
    int ehci = CaseExt.HcType == RDCU_EHCI_HC_EHCI;

    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CaseExt.IntPowerBusy, "resume under the power guard");
    ResumeCalls++;
    if (ModelRetainedSleep) {
        CHECK(CoreSleeping && LowerD0Ok, "resume follows retained sleep and successful lower D0");
        CHECK(CaseExt.IntArmed == (CaseExt.Interrupt != NULL), "retained handler armed on resume entry");
        CoreSleeping = FALSE;
    }
    if (ReadRegister() == 0xFFFFFFFFUL) {
        if (!ehci) {
            ModelPciMask();
        }
        answer = RDCU_E_GONE;
    } else if (ModelRetainedSleep && answer == RDCU_OK) {
        if (!ehci && CaseExt.Interrupt != NULL) {
            /* The core opens its window before it returns to the host. */
            IrqEnabled = IrqExcluded = TRUE;
            CHECK(Isr(CaseExt.Interrupt, &CaseExt), "ISR reaches the core during resume");
            IrqEnabled = IrqExcluded = FALSE;
        }
        if (ehci) {
            IrqEnabled = TRUE;
        }
    }
    CoreStopped = answer == RDCU_E_LOST || answer == RDCU_E_FAILED || answer == RDCU_E_GONE;
    if (answer == RDCU_E_GONE) {
        CaseHost.DmaKept = TRUE;
    }
    return answer;
}

static void PowerCtlClose(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CaseExt.Interrupt == NULL && !CaseExt.IntArmed,
          "close after interrupt disarm and disconnect");
    CHECK(!ModelRetainedSleep || !CaseExt.IntDxDropped,
          "disconnect clears the retained Dx flag before closing the controller");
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
    if (StartCalls == 1 && FirstStartAnswer != RDCU_OK) {
        CaseHost.DmaKept = FirstStartKeepsDma;
        CaseHost.Cancel = FirstStartGoesAway ? RDCU_CANCEL_GONE : RDCU_CANCEL_STOPPING;
        CaseHost.WorkOwed = 1;
        return FirstStartAnswer;
    }
    CHECK(CaseHost.Cancel == RDCU_CANCEL_NONE && CaseHost.WorkOwed == 0,
          "start has a clean cancel word and no work owed");
    return StartAnswer;
}

static void PowerCtlRelease(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && CoreClosed == StartReleases + 1 && !CaseHost.WorkOwed,
          "release a failed start after close and discard its work");
    StartReleases++;
}

static int *DeferredThread;

void RdcuCtlDeferred(RDCU_CTL *ctl)
{
    CaseCoreCall();
    CHECK(ctl == CaseHost.Ctl && DeferredThread == KeGetCurrentThread() && CaseHost.InDeferred,
          "poll still serves transfers while line observation is suppressed");
    DeferredCalls++;
}

static ULONG Restart(PRDCU_EHCI_EXT ext, int stage)
{
    CHECK(ext == &CaseExt && stage == RDCU_EHCI_RS_RELEASE && PowerAnswer == RDCU_E_LOST &&
          CaseHost.State == RDCU_EHCI_HS_STOPPED && CoreClosed == 1 && !ext->IntDxDropped,
          "LOST hands off to restart only after disconnect and close");
    RestartCalls++;
    return 0;
}

static BOOLEAN Report(PRDCU_EHCI_EXT ext)
{
    ext->PowerFailed = TRUE;
    return TRUE;
}

#define CoreKeepIf(ext, what, status) ((void)(ext), (void)(what), (void)(status))
#define RdcuEhciDmaKeepForever() ((void)++KeptForever)
#undef RunSteps
#undef WakeHandle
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
#undef CoreKeepIf
#undef RdcuEhciDmaKeepForever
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
    CoreCalls = RegisterReads = WindowOffWrites = WindowOffLogs = GoneMaskLogs = 0;
    PendingSource = OwedMaskExpected = RefusePciMask = UnimplementedPciMask = 0;
    StartedLine = TRUE;
    PciMaskWrites = FinalPciMaskWrites = PciMaskProven = MaskArmed = 0;
    OffReadShort = OffReadReplaced = OffReads = GoneHeaderLogs = WindowOffUnavailableLogs = 0;
    RefuseWindowOff = ExpectedWindowOff = 0;
    WindowIsClosed = ExpectWindowClosed = OffReadMissing = NoHeaderOnRead = 0;
    BeforeDxCommand = 0;
    DxLogs = MissingHeaderLogs = UnrestoredHeaderLogs = 0;
    CoreWorkCalls = StartCalls = StartReleases = 0;
    UhciUsbintrMasked = FALSE;
    StartAnswer = FirstStartAnswer = RDCU_OK;
    FirstStartKeepsDma = FirstStartGoesAway = FALSE;
    LineRefusalLogs = 0;
    HaltProof = RDCU_TRUE;
    PowerAnswer = RDCU_OK;
    Polls = MaskCalls = RestoreCalls = Fences = Disconnects = DeliveryWrites = 0;
    RetryMaskAnswer = MaskAnswer = RestoreAnswer = RDCU_OK;
    NowMs = CompletedTransfers = 0;
    ModelRetainedSleep = CoreSleeping = LowerD0Ok = 0;
    ResumeCalls = SnapshotCalls = KeptForever = UnexpectedResumeLogs = ReadbackGone = 0;
    DeferredCalls = RestartCalls = 0;
    ConnectAnswer = STATUS_SUCCESS;
    HeaderReads = HeaderWrites = FirstWriteAfterRead = Connects = 0;
    ShortReads = ShortAfterRepair = OnesReads = RefuseBarWrite = ApplyPciMaskOnFailure = 0;
    CorruptCommand = DisableAtRestore = HeaderReadLimit = 0;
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
    FirstStartAnswer = RDCU_E_FAILED;
    StartAnswer = RDCU_E_BUSY;
    CHECK(HcStart(&CaseExt) == USB_ERR_BUSY && StartCalls == 2 &&
          Connects == 1 && Disconnects == 1 && CoreClosed == 2 && StartReleases == 2 &&
          CaseHost.State == RDCU_EHCI_HS_RELEASED && LineRefusalLogs == 1,
          "failed polling retry returns its status after both starts unwind");
    CoreLeave();

    for (i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        ResetWatchdog();
        CHECK(CoreEnter(CoreRundown), "line refusal owns the lifecycle gate");
        CaseHost.State = RDCU_EHCI_HS_CREATED;
        CaseExt.HcType = types[i].Type;
        CaseExt.PciClass = types[i].Class;
        CaseExt.WinKind = types[i].Window;
        CaseExt.Interrupt = NULL;
        CaseExt.IntArmed = 0;
        FirstStartAnswer = RDCU_E_FAILED;
        if (HcStart(&CaseExt) == USB_OK) {
            CHECK(StartCalls == 2 && StartSeen.IrqMode == RDCU_IRQ_NONE &&
                  Connects == 1 && Disconnects == 1 && CaseExt.Interrupt == NULL &&
                  !CaseExt.IntArmed && !CaseExt.IntDxDropped &&
                  CaseHost.State == RDCU_EHCI_HS_RUNNING && CaseHost.WorkOwed == 1,
                  "line refusal falls back to a running polled controller");
            IntRearmAfterDx(&CaseExt);
            CHECK(Connects == 1 && !RestoreCalls && !CaseExt.IntArmed &&
                  LineRefusalLogs == 1, "D0 does not reconnect a refused line");
            /* The restart's start stage enters with the controller released. */
            CaseHost.State = RDCU_EHCI_HS_RELEASED;
            CaseHost.WorkOwed = 0;
            CHECK(HcStart(&CaseExt) == USB_OK && StartCalls == 3 &&
                  StartSeen.IrqMode == RDCU_IRQ_NONE && Connects == 1 &&
                  Disconnects == 1 && CaseExt.Interrupt == NULL && LineRefusalLogs == 1,
                  "restart uses polling without reconnecting a refused line");
        } else {
            CHECK(0, "line refusal falls back to a running polled controller");
        }
        CoreLeave();
    }

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "cancelled start owns the lifecycle gate");
    CaseHost.State = RDCU_EHCI_HS_CREATED;
    CaseExt.Interrupt = NULL;
    CaseExt.IntArmed = 0;
    FirstStartAnswer = RDCU_E_FAILED;
    FirstStartGoesAway = TRUE;
    CHECK(HcStart(&CaseExt) == RDCU_EHCI_R_IO &&
          StartCalls == 1 && StartSeen.IrqMode == RDCU_IRQ_LINE &&
          Connects == 1 && Disconnects == 1 && CoreClosed == 1 && StartReleases == 1 &&
          CaseHost.State == RDCU_EHCI_HS_RELEASED && CaseHost.Cancel == RDCU_CANCEL_GONE &&
          !LineRefusalLogs, "gone cancellation prohibits a polling retry after a failed line start");
    CoreLeave();

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "abandoned line start owns the lifecycle gate");
    CaseHost.State = RDCU_EHCI_HS_CREATED;
    CaseExt.Interrupt = NULL;
    CaseExt.IntArmed = 0;
    FirstStartAnswer = RDCU_E_CANCELLED;
    CHECK(HcStart(&CaseExt) == RDCU_E_CANCELLED &&
          StartCalls == 1 && StartSeen.IrqMode == RDCU_IRQ_LINE &&
          Connects == 1 && Disconnects == 1 && CoreClosed == 1 && StartReleases == 1 &&
          CaseExt.Interrupt == NULL && CaseHost.State == RDCU_EHCI_HS_RELEASED &&
          CaseHost.Cancel == RDCU_CANCEL_STOPPING && !CaseExt.IntLineRefused &&
          !LineRefusalLogs, "cancelled line start releases without polling and preserves status");
    CoreLeave();

    for (i = 0; i < 2; i++) {
        ResetWatchdog();
        CHECK(CoreEnter(CoreRundown), "unsafe start failure owns the lifecycle gate");
        CaseHost.State = RDCU_EHCI_HS_CREATED;
        CaseExt.Interrupt = NULL;
        CaseExt.IntArmed = 0;
        FirstStartAnswer = i == 0 ? RDCU_E_GONE : RDCU_E_FAILED;
        FirstStartKeepsDma = (BOOLEAN)(i != 0);
        CHECK(HcStart(&CaseExt) == (i == 0 ? RDCU_EHCI_R_NODEV : USB_ERR_DMAKEPT) &&
              StartCalls == 1 && Connects == 1 && Disconnects == 1 &&
              CoreClosed == 1 && StartReleases == 1 && CaseExt.Interrupt == NULL &&
              CaseHost.State == RDCU_EHCI_HS_RELEASED && !LineRefusalLogs,
              "gone or kept DMA prohibits a polling retry");
        CoreLeave();
    }
}

static void test_forced_line_start(void)
{
    static const char *families[] = { "VMM 95/98/Me", "NT 3.x/4", "2000/XP" };
    unsigned int family;
    int mode;

    /* The staged HcStart and IntConnect are shared by all three families.
       Their resource parser gives them the same translated line here. */
    for (family = 0; family < sizeof(families) / sizeof(families[0]); family++) {
        for (mode = 0; mode <= 2; mode++) {
            int result;

            ResetWatchdog();
            OnNt = family != 0;
            CHECK(CoreEnter(CoreRundown), "failed connect owns the lifecycle gate");
            CaseHost.State = RDCU_EHCI_HS_CREATED;
            CaseExt.Interrupt = NULL;
            CaseExt.IntArmed = 0;
            CaseExt.IrqPreference = RdcuEhciIrqDefault(1, mode, RDCU_EHCI_HC_EHCI);
            CaseExt.IntLineRequired = (BOOLEAN)(mode == 1);
            ConnectAnswer = STATUS_UNSUCCESSFUL;
            result = HcStart(&CaseExt);
            CHECK(Connects == (mode == 2 ? 0 : 1), families[family]);
            if (mode == 1) {
                CHECK(result == RDCU_EHCI_R_IO && StartCalls == 0 &&
                      CaseExt.IntConnectFailure == STATUS_UNSUCCESSFUL,
                      "mode 1 fails on a granted line that cannot connect");
            } else {
                CHECK(result == USB_OK && StartCalls == 1 &&
                      StartSeen.IrqMode == RDCU_IRQ_NONE,
                      "modes 0 and 2 start polled");
            }
            CoreLeave();
        }
    }
    OnNt = TRUE;

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "missing line owns the lifecycle gate");
    CaseHost.State = RDCU_EHCI_HS_CREATED;
    CaseExt.Interrupt = NULL;
    CaseExt.IntArmed = 0;
    CaseExt.IntGranted = FALSE;
    CaseExt.IntLineRequired = TRUE;
    CHECK(HcStart(&CaseExt) == USB_OK && Connects == 0 && StartCalls == 1 &&
          StartSeen.IrqMode == RDCU_IRQ_NONE, "mode 1 polls without a granted line");
    CoreLeave();

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "failed line start owns the lifecycle gate");
    CaseHost.State = RDCU_EHCI_HS_CREATED;
    CaseExt.Interrupt = NULL;
    CaseExt.IntArmed = 0;
    CaseExt.IntLineRequired = TRUE;
    FirstStartAnswer = RDCU_E_FAILED;
    CHECK(HcStart(&CaseExt) == RDCU_EHCI_R_IO && StartCalls == 1 &&
          Disconnects == 1 && StartReleases == 1 && LineRefusalLogs == 0,
          "mode 1 releases a failed line start without a polling retry");
    CoreLeave();
}

static void test_passive_poll_in_dx(void)
{
    int state;

    for (state = 0; state < 5; state++) {
        ResetWatchdog();
        EventIrql = PASSIVE_LEVEL;
        CHECK(CoreEnter(CoreRundown), "passive poll owns the lifecycle gate");
        IntBaseline(&CaseExt);
        CaseExt.IntDxDropped = (BOOLEAN)(state == 1);
        if (state == 2) {
            CaseExt.DState = RDCU_EHCI_D0 + 3;
        }
        CaseExt.IntArmed = state != 3;
        CaseExt.IntRestoreOwed = (BOOLEAN)(state == 4);
        CHECK(IntLineActive(&CaseExt) == (state == 0 || state == 4),
              "a dropped line, non-D0 device, or closed gate is inactive");
        CompletedTransfers++;
        NowMs = 100;
        PowerPollAll();
        NowMs = 2200;
        PowerPollAll();
        CHECK(DeferredCalls == 2 && SilentLogs == (state == 0) &&
              !RestoreCalls && CaseExt.IntRestoreOwed == (state == 4),
              "passive polls serve transfers without observing a line whose restore is owed");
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
                    result = HcResume(&CaseExt, FALSE);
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
    int reads = RegisterReads;

    BeforeDxCommand = HeaderCommand;
    HeaderCommand &= ~WindowEnable();
    if (CaseExt.Interrupt != NULL) {
        IrqExcluded = TRUE;
        CHECK(!Isr(CaseExt.Interrupt, &CaseExt),
              "the retained ISR declines a shared interrupt as lower power invalidates decode");
        CHECK(RegisterReads == reads, "the retained ISR does not read registers with the Dx window off");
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

        HeaderCommand = BeforeDxCommand;
        CoreCalls = RegisterReads = 0;
        memset(&irp, 0, sizeof(irp));
        CaseExt.PowerRefs = 1;
        irp.IoStatus.Status = STATUS_SUCCESS;
        CaseReturnLine = IntReturnFromDx;
        CaseWakeHost = WakeHandle;
        LowerD0Ok = TRUE;
        if (snapshotMissing) {
            ExpectWindowClosed = TRUE;
            MaskAnswer = RetryMaskAnswer = RDCU_OK;
        }
        StartNextAt(&irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
        PowerResume(&CaseExt, &irp);
        check_power_caller(&irp, STATUS_SUCCESS, 0);
        if (snapshotMissing) {
            CHECK(!ResumeCalls && !RestoreCalls && StopCalls == 1 && MaskCalls == masks + 3 &&
                  FinalMasks == 2 && Disconnects == 1 && CoreClosed == 1 && StartReleases == 1 &&
                  !CaseExt.IntArmed && !CaseExt.IntDxDropped && FinalMaskLogs == 1 &&
                  PowerInvalidates == 1 && KeptForever == 1 && HeaderReads == 2 && WindowOffWrites == 1,
                  "D0 stops a dropped line with a missing start header as present with decode off");
        } else {
            CHECK(!Connects && RestoreCalls == 1 && Disconnects == gone &&
                  HeaderReads == 1 && !HeaderWrites && DisableAtRestore == disabled &&
                  (HeaderCommand & CASE_PCI_INT_DISABLE) == 0 &&
                  !CaseExt.IntRestoreOwed && !CaseExt.IntDxDropped,
                  "D0 checks the header and leaves Interrupt Disable to the core on LINE");
        }
    }

    for (i = 0; i < 2; i++) {
        reset_gate_caller(&irp, 100);
        SetWatchdogLine();
        if (i != 0) {
            CaseExt.HcType = RDCU_EHCI_HC_OHCI;
            CaseExt.WinKind = RDCU_WINDOW_MEMORY;
            CaseExt.StartBar0 = HeaderBar = 0xFABC1000UL;
            CaseExt.StartCmd = HeaderCommand = 6;
        }
        CaseDropLine = IntDropForDx;
        CaseExt.DevStage = DEV_SUSPEND;
        CaseExt.DevTarget = PowerDeviceD0 + 3;
        irp.IoStatus.Status = STATUS_SUCCESS;
        CaseLowerPower = LowerDx;
        PowerSuspend(&CaseExt, &irp);
        CaseLowerPower = NULL;
        check_power_caller(&irp, STATUS_SUCCESS, 1);
        CHECK(CaseExt.IntDxDropped && !CaseExt.Suspended && !CoreSleeping,
              "a refused suspend leaves a running controller with its line dropped");

        HeaderBar += 0x1000UL;
        HeaderCommand = CaseExt.StartCmd;
        RefuseBarWrite = TRUE;
        PendingSource = IrqEnabled = TRUE;
        ExpectWindowClosed = TRUE;
        RefusePciMask = OwedMaskExpected = TRUE;
        CoreCalls = RegisterReads = 0;
        memset(&irp, 0, sizeof(irp));
        CaseExt.PowerRefs = 1;
        irp.IoStatus.Status = STATUS_SUCCESS;
        CaseReturnLine = IntReturnFromDx;
        CaseWakeHost = WakeHandle;
        LowerD0Ok = TRUE;
        StartNextAt(&irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
        PowerResume(&CaseExt, &irp);
        check_power_caller(&irp, STATUS_SUCCESS, 0);
        CHECK(WindowOffWrites == 1 && !(HeaderCommand & 7) && HeaderReads == 3 &&
              !ResumeCalls && StopCalls == 1 && RegisterReads == 4,
              "a dropped line with a wrong BAR stops as present after decode is switched off");
        CHECK(FinalMasks == 2 && FinalMaskLogs == 1 && Disconnects == 1 && CoreClosed == 1 &&
              StartReleases == 1 && KeptForever == 1 && PowerInvalidates == 1,
              "the wrong-BAR stop retries and reports its owed mask before disconnect");
    }
}

static void test_retained_dx_line(void)
{
    static const ULONG types[] = { RDCU_EHCI_HC_UHCI, RDCU_EHCI_HC_OHCI, RDCU_EHCI_HC_EHCI };
    enum { Live, Owed, WatchdogPolled, NoHandler, MasterWasClear,
           MasterRefused, PresentLost, PresentGone,
           BarRefused, PolledClosed, DecodeRefused, ShortHeader, ShortReadback, OnesBar, OnesCommand, MissingHeader, UnknownPci,
           DecodeStuckOn, MasterStuckOn, CompanionMaskRefused, CompanionMaskAbsent,
           OffReadMissingOnce, OffReadMissingTwice, OffReadShortened, OffReadReplacement,
           Replaced, Unreadable, GoneAfterRepair, LowerFailed, MissingReplaced, MissingUnreadable,
           IdentityThenAbsent, MissingIdentityThenAbsent,
           ResumeLost, ResumeFailed, ResumeGone, ResumeBusy, ResumeUnexpected };
    struct _CASE_IRP irp;
    unsigned int i;
    int state;

    for (i = 0; i < sizeof(types) / sizeof(types[0]); i++) {
        for (state = Live; state <= ResumeUnexpected; state++) {
            int ehci = types[i] == RDCU_EHCI_HC_EHCI;
            int connected = state != NoHandler && state != MasterWasClear && state != PolledClosed;
            int retry = state == Owed;
            int line = state == Live || retry;
            int drop = connected && !ehci;
            int gone = state >= Replaced && state <= MissingIdentityThenAbsent;
            int unproven = state >= BarRefused && state <= OffReadReplacement;
            int badBar = state == BarRefused || state == PolledClosed ||
                         (state >= DecodeStuckOn && state <= OffReadReplacement);
            int stopPresent = state == MasterRefused || state >= ResumeBusy;

            if (ehci && state != MasterRefused &&
                (!badBar || state == CompanionMaskRefused || state == CompanionMaskAbsent)) {
                continue;
            }
            reset_gate_caller(&irp, 100);
            SetWatchdogLine();
            CaseExt.HcType = types[i];
            if (types[i] != RDCU_EHCI_HC_UHCI) {
                CaseExt.WinKind = RDCU_WINDOW_MEMORY;
                CaseExt.StartBar0 = HeaderBar = 0xFABC1000UL;
                CaseExt.StartCmd = HeaderCommand = 6;
            }
            StartedLine = connected;
            if (!connected) {
                CaseExt.Interrupt = NULL;
                CaseExt.IntCtl = NULL;
                CaseExt.IntArmed = 0;
                CaseExt.IrqPreference = RDCU_IRQ_NONE;
            }
            if (state != BarRefused) {
                CaseExt.StartCmd |= 0x40UL;
            }
            HeaderCommand = CaseExt.StartCmd;
            if (state == MasterWasClear) {
                CaseExt.StartCmd &= ~EHCI_PCI_BUS_MASTER;
                HeaderCommand = CaseExt.StartCmd;
            }
            CaseExt.IntRestoreOwed = retry;
            CaseExt.IntPolled = state == WatchdogPolled;
            IrqEnabled = ehci || state == Live || state == Replaced;
            EnteredIsr = connected;
            ModelRetainedSleep = TRUE;
            CaseSuspendHost = HcSuspend;
            CaseRunPowerSteps = RunSteps;
            CaseWakeHost = WakeHandle;
            CaseReturnLine = IntReturnFromDx;
            CaseExt.DevStage = DEV_SUSPEND;
            CaseExt.DevTarget = PowerDeviceD0 + 3;
            irp.IoStatus.Status = STATUS_SUCCESS;
            CaseLowerPower = LowerDx;
            PowerSuspend(&CaseExt, &irp);
            CaseLowerPower = NULL;
            check_power_caller(&irp, STATUS_SUCCESS, 1);
            CHECK(CaseExt.Suspended && CaseExt.IntDxDropped == drop &&
                  CaseExt.IntArmed == (ehci && connected) && !EnteredIsr && Fences == connected &&
                  !MaskCalls && !Disconnects && !SnapshotCalls && !IrqEnabled,
                  "successful suspend fences the retained ISR without a second mask");

            LowerD0Ok = state != LowerFailed;
            PendingSource = connected;
            CoreCalls = RegisterReads = 0;
            HeaderCommand = BeforeDxCommand;
            if (state == MasterWasClear || state == MasterStuckOn) {
                HeaderCommand |= EHCI_PCI_BUS_MASTER;
            } else {
                HeaderCommand &= ~EHCI_PCI_BUS_MASTER;
            }
            if (state == MasterRefused || state == PresentLost || state == PresentGone) {
                CorruptCommand = ehci ? 0x40UL : EHCI_PCI_BUS_MASTER;
            }
            if (badBar || state == GoneAfterRepair || (ehci && state == MasterRefused)) {
                HeaderBar += 0x1000UL;
            }
            if (state == DecodeRefused) {
                CorruptCommand = WindowEnable();
                HeaderCommand &= ~WindowEnable();
            }
            if (state == BarRefused) {
                CorruptCommand = 0x40UL;
            }
            ExpectedWindowOff = 0x40UL;
            RefuseBarWrite = badBar;
            RefuseWindowOff = state == DecodeStuckOn ? WindowEnable() :
                              state == MasterStuckOn ? EHCI_PCI_BUS_MASTER : 0;
            OffReadMissing = state == OffReadMissingTwice ? 2 : state == OffReadMissingOnce;
            OffReadShort = state == OffReadShortened;
            OffReadReplaced = state == OffReadReplacement;
            RefusePciMask = state == CompanionMaskRefused;
            UnimplementedPciMask = state == CompanionMaskAbsent;
            PciMaskWrites = FinalPciMaskWrites = PciMaskProven = MaskArmed = 0;
            OwedMaskExpected = unproven;
            CaseExt.StartHeaderValid = state != MissingHeader && state != UnknownPci &&
                                       state != MissingReplaced && state != MissingUnreadable &&
                                       state != MissingIdentityThenAbsent;
            CaseExt.PciKnown = state != UnknownPci;
            if (state == Replaced || state == MissingReplaced) {
                HeaderId ^= 0x10000UL;
                ShortReads = 1;
            } else if (state == Unreadable || state == MissingUnreadable) {
                HeaderId = 0xFFFFFFFFUL;
                OnesReads = 2;
            }
            ReadbackGone = state == GoneAfterRepair;
            if (state == IdentityThenAbsent || state == MissingIdentityThenAbsent) {
                ShortReads = 1;
                NoHeaderOnRead = 2;
            } else if (state == ShortHeader) {
                ShortReads = 2;
            } else if (state == ShortReadback) {
                ShortAfterRepair = TRUE;
            } else if (state == OnesBar) {
                HeaderBar = 0xFFFFFFFFUL;
            } else if (state == OnesCommand) {
                HeaderCommand = 0xFFFFUL;
            } else if (state == UnknownPci) {
                HeaderCommand &= ~WindowEnable();
            }
            if (unproven) {
                /* D0 can bring back a pending, enabled source. A closed
                   address window alone does not mask its interrupt. */
                IrqEnabled = TRUE;
                HeaderCommand &= ~CASE_PCI_INT_DISABLE;
                if (state == OnesCommand) {
                    HeaderCommand = 0xFFFFUL;
                }
            }
            if (state >= ResumeLost) {
                static const RDCU_STATUS answers[] = {
                    RDCU_E_LOST, RDCU_E_FAILED, RDCU_E_GONE, RDCU_E_BUSY, RDCU_E_PARAM
                };

                PowerAnswer = answers[state - ResumeLost];
            } else if (state == PresentLost || state == PresentGone) {
                PowerAnswer = state == PresentLost ? RDCU_E_LOST : RDCU_E_GONE;
            }
            if (PowerAnswer == RDCU_E_LOST || PowerAnswer == RDCU_E_FAILED) {
                MaskAnswer = RDCU_E_FAILED;
            }
            ExpectWindowClosed = unproven;
            if (state == Live) {
                WindowIsClosed = TRUE;
            }
            NowMs = 500;
            RestoreAnswer = retry ? RDCU_E_FAILED : RDCU_OK;
            RdcuEhciWorkerEvent = 0;
            memset(&irp, 0, sizeof(irp));
            CaseExt.PowerRefs = 1;
            irp.IoStatus.Status = state == LowerFailed ? STATUS_DEVICE_NOT_CONNECTED : STATUS_SUCCESS;
            StartNextAt(&irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
            PowerResume(&CaseExt, &irp);
            check_power_caller(&irp, state == LowerFailed ? STATUS_DEVICE_NOT_CONNECTED : STATUS_SUCCESS, 0);
            if (gone) {
                static const int reads[] = { 2, 2, 3, 0, 2, 2, 2, 2 };

                CHECK(!ResumeCalls && !RegisterReads && !RestoreCalls && !MaskCalls && StopCalls == 1 &&
                      Disconnects == connected && !CaseExt.IntDxDropped && !CaseExt.IntArmed &&
                      StartReleases == 1 && KeptForever == 1 && PowerInvalidates == 1 &&
                      !WindowIsClosed && !WindowOffWrites,
                      "a gone function or failed lower D0 takes the register-free stop without a window disable");
                CHECK(HeaderReads == reads[state - Replaced] && HeaderWrites == (state == GoneAfterRepair ? 2 : 0),
                      "gone before or after the repair skips resume and failed lower D0 skips PCI");
                continue;
            }
            if (state == OffReadReplacement || state == OffReadMissingTwice) {
                CHECK(WindowIsClosed && WindowOffWrites == 1 && HeaderWrites == 3 &&
                      OffReads == 2 && !WindowOffLogs && !WindowOffUnavailableLogs && GoneHeaderLogs == 1,
                      state == OffReadReplacement ?
                      "a replacement identity on the second window-off read-back is gone" :
                      "two window-off read-backs without identity take the gone path");
                CHECK(!ResumeCalls && StopCalls == 1 && !MaskCalls && !RegisterReads && !PciMaskWrites &&
                      Disconnects == 1 && CoreClosed == 1 && StartReleases == 1 &&
                      KeptForever == 1 && !RestartCalls && PowerInvalidates == 1,
                      "gone at window-off read-back skips register and PCI mask access");
                continue;
            }
            if (state == OffReadMissingOnce) {
                CHECK(OffReads == 2 && WindowIsClosed && !WindowOffLogs &&
                      !WindowOffUnavailableLogs && !GoneHeaderLogs,
                      "one missing window-off identity is retried and the window stays closed");
            }
            if (unproven) {
                int off = state != UnknownPci;
                int repair = RefuseBarWrite || state == DecodeRefused || state == ShortReadback;
                int reads = state == MissingHeader ? 2 : (state == ShortReadback ? 4 : 3);

                reads += OffReadMissing + (OffReadShort || state == OnesBar);
                CHECK(WindowIsClosed && WindowOffWrites == off && HeaderWrites == off + 2 * repair &&
                      HeaderReads == (off ? reads : 0) &&
                      WindowOffLogs == (RefuseWindowOff != 0) &&
                      WindowOffUnavailableLogs == OffReadShort,
                      "unproven windows close even with unavailable PCI or an unproven Command write");
                CHECK(!RestoreCalls && CoreClosed == 1 && Disconnects == connected &&
                      StartReleases == 1 && KeptForever == 1 && !RestartCalls && PowerInvalidates == 1,
                      "a closed window releases the stopped controller and keeps unproven DMA");
                if (state == BarRefused) {
                    CHECK((HeaderCommand & 0x40UL) != 0,
                          "window-off keeps changed Command bit 6");
                }
                if (state == PolledClosed) {
                    /* The polled UHCI's PIRQ is still masked at D0. */
                    CHECK(!CaseExt.Interrupt && !Disconnects && !PendingSource &&
                          ResumeCalls == !ehci && StopCalls == ehci && MaskCalls == 2 * ehci &&
                          FinalMasks == 2 * ehci && FinalMaskLogs == ehci && GoneMaskLogs == !ehci,
                          "closed polled EHCI retries final NONE and closed companions stop on resume");
                    CHECK(PciMaskWrites == 2 * ehci && FinalPciMaskWrites == PciMaskWrites &&
                          ((HeaderCommand & CASE_PCI_INT_DISABLE) != 0) == ehci,
                          "polled EHCI owes Command only after stop and polled companions owe no Command");
                } else if (ehci) {
                    CHECK(!ResumeCalls && StopCalls == 1 && MaskCalls == 3 &&
                          FinalMasks == 2 && FinalMaskLogs == 1 && !GoneMaskLogs,
                          "closed EHCI skips resume and takes the present stop with final NONE");
                    CHECK(PendingSource && IrqEnabled && PciMaskProven &&
                          (HeaderCommand & CASE_PCI_INT_DISABLE) != 0,
                          "a BAR change leaves the pending EHCI source for the PCI mask");
                } else {
                    int masked = !RefusePciMask && !UnimplementedPciMask;

                    CHECK(ResumeCalls == 1 && !StopCalls && !MaskCalls && RegisterReads == 1 &&
                          PciMaskWrites == 1 && GoneMaskLogs == 1,
                          "closed companions try one PCI mask in resume and report before disconnect");
                    CHECK(PciMaskProven == masked &&
                          ((HeaderCommand & CASE_PCI_INT_DISABLE) != 0) == masked,
                          "refused or unimplemented Interrupt Disable leaves a companion mask unproven");
                }
                continue;
            }
            if (stopPresent) {
                CHECK(ResumeCalls == 1 && StopCalls == 1 && MaskCalls == 2 && FinalMasks == 1 &&
                      !RestoreCalls && !IrqEnabled && (HeaderCommand & CASE_PCI_INT_DISABLE) &&
                      Disconnects == 1 && CoreClosed == 1 && StartReleases == 1 && !RestartCalls && !CaseExt.IntDxDropped &&
                      PowerInvalidates == 1 && KeptForever == !HaltProof,
                      "retained present stop masks before and after stop, releases, and keeps only unproven DMA");
                CHECK(HeaderReads == 2 && HeaderWrites == 2 && !WindowOffWrites && WindowAnswers() &&
                      UnexpectedResumeLogs == (state >= ResumeBusy),
                      "a failed repair with the saved BAR and decode keeps the window on");
                continue;
            }
            if (state == PresentLost || state == PresentGone || state >= ResumeLost) {
                int kept = state == PresentGone || state == ResumeGone;
                int masks = kept ? 0 : 2;

                CHECK(ResumeCalls == 1 && !StopCalls && FinalMasks == masks && MaskCalls == masks &&
                      !RestoreCalls && Disconnects == 1 && !CaseExt.IntArmed && !CaseExt.IntDxDropped &&
                      CoreClosed == 1 && RestartCalls == (state == ResumeLost) &&
                      StartReleases == (state != ResumeLost) && PowerInvalidates == (unsigned int)(state != ResumeLost) &&
                      KeptForever == kept && GoneMaskLogs == (state == PresentGone),
                      "present LOST releases without restart and present GONE logs its unproven mask once");
                continue;
            }
            CHECK(ResumeCalls == 1 && !CaseExt.Suspended && !CaseExt.IntDxDropped &&
                  CaseExt.IntArmed == connected && HeaderWrites == 2 && HeaderReads == 2 &&
                  !Connects && !Disconnects && RestoreCalls == line &&
                  CaseExt.IntRestoreOwed == retry && SnapshotCalls == (state == Live),
                  "D0 restores live or owed LINE and preserves watchdog polling");
            CHECK(RdcuEhciWorkerEvent, "successful resume wakes the worker for queued door work");
            if (retry || state == WatchdogPolled) {
                CHECK(CoreEnter(CoreRundown), "worker takes the lifecycle gate in D0");
                if (retry) {
                    RestoreAnswer = RDCU_OK;
                    NowMs = 599;
                    CHECK(IntWatchAll() && RestoreCalls == 1 && !IrqEnabled && !SnapshotCalls,
                          "an owed restore waits for the full retry interval");
                    NowMs = 600;
                    CHECK(IntWatchAll() && RestoreCalls == 2 && IrqEnabled && SnapshotCalls == 1 &&
                          !CaseExt.IntRestoreOwed, "the retry enables LINE before baselining");
                } else {
                    (void)IntWatchAll();
                    CHECK(MaskCalls == 1 && Disconnects == 1 && !RestoreCalls,
                          "the worker finishes watchdog containment without enabling LINE");
                }
                CoreLeave();
            }
        }
    }
    Fdos[0] = NULL;
}

static void check_window_off_command(void)
{
    static const struct {
        ULONG Length, StartBit, LiveBit, WrittenBit;
        int RefuseDecode;
        const char *Description;
    } cases[] = {
        { 0, 0,    0x40, 0x40, 0, "all-ones BAR preserves live Command bit 6 set" },
        { 0, 0x40, 0,    0,    0, "all-ones BAR preserves live Command bit 6 clear" },
        { 6, 0,    0x40, 0x40, 0, "six-byte header preserves live Command bit 6 set" },
        { 6, 0x40, 0,    0,    0, "six-byte header preserves live Command bit 6 clear" },
        { 4, 0x40, 0,    0x40, 0, "four-byte header uses the saved Command bit 6" },
        { 0, 0,    0,    0,    1, "all-ones BAR still allows a stuck decode bit to be read" }
    };
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        ResetWatchdog();
        CHECK(CoreEnter(CoreRundown), "window-off validation owns the lifecycle gate");
        CaseExt.StartCmd |= cases[i].StartBit;
        HeaderCommand |= cases[i].LiveBit;
        HeaderReadLimit = cases[i].Length;
        if (!HeaderReadLimit) {
            HeaderBar = 0xFFFFFFFFUL;
        }
        ExpectedWindowOff = cases[i].WrittenBit;
        RefuseWindowOff = cases[i].RefuseDecode ? WindowEnable() : 0;
        CHECK(HeaderCheck(&CaseExt, TRUE) == EHCI_HEADER_CLOSED &&
              HeaderReads == 4 && WindowOffWrites == 1,
              "unreadable BAR closes the window with one Command write");
        CHECK((HeaderCommand & 0x40UL) == cases[i].WrittenBit, cases[i].Description);
        CHECK(WindowOffLogs == cases[i].RefuseDecode &&
              WindowOffUnavailableLogs == (cases[i].Length == 4),
              cases[i].Description);
        CoreLeave();
    }
}

static void test_dx_header_restore(void)
{
    static const struct {
        int ShortStart, ShortWake, OnesWake, ReplaceId, RefuseBar, WakeDisabled;
        ULONG Corrupt;
        int Reads, Writes, Gate, ConnectFails;
    } cases[] = {
        { 0, 0, 0, 0, 0, 0, 0,                     2, 2, 0, 0 },
        { 1, 0, 0, 0, 0, 0, 0,                     2, 1, RDCU_EHCI_WAKE_STOP, 0 },
        { 0, 1, 0, 0, 0, 0, 0,                     3, 2, 0, 0 },
        { 0, 0, 1, 0, 0, 0, 0,                     3, 2, 0, 0 },
        { 0, 1, 1, 0, 0, 0, 0,                     2, 0, RDCU_EHCI_WAKE_GONE, 0 },
        { 0, 0, 0, 1, 0, 0, 0,                     2, 0, RDCU_EHCI_WAKE_GONE, 0 },
        { 0, 0, 0, 2, 0, 0, 0,                     2, 0, RDCU_EHCI_WAKE_GONE, 0 },
        { 0, 0, 0, 0, 1, 0, 0,                     3, 3, RDCU_EHCI_WAKE_STOP, 0 },
        { 0, 0, 0, 0, 0, 0, 4,                     2, 2, RDCU_EHCI_WAKE_STOP, 0 },
        { 0, 0, 0, 0, 0, 0, 0x40,                  2, 2, RDCU_EHCI_WAKE_STOP, 0 },
        { 0, 0, 0, 0, 0, 0, CASE_PCI_INT_DISABLE,   2, 2, 0, 0 },
        { 0, 0, 0, 0, 0, 1, 0,                     2, 2, 0, 0 },
        { 0, 0, 0, 0, 0, 1, CASE_PCI_INT_DISABLE,   2, 2, 0, 0 },
        { 0, 0, 0, 0, 0, 0, 0,                     2, 2, 0, 1 }
    };
    struct _CASE_IRP irp;
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int gate = cases[i].Gate;
        int line = !gate && !cases[i].ConnectFails;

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
        IrqEnabled = FALSE;
        ConnectAnswer = cases[i].ConnectFails ? STATUS_UNSUCCESSFUL : STATUS_SUCCESS;

        irp.IoStatus.Status = STATUS_SUCCESS;
        CaseReturnLine = IntReturnFromDx;
        StartNextAt(&irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
        PowerResume(&CaseExt, &irp);
        check_power_caller(&irp, STATUS_SUCCESS, 0);
        CHECK(HeaderReads == cases[i].Reads && HeaderWrites == cases[i].Writes && !CaseExt.IntDxDropped,
              "D0 bounds read retries, repairs only the saved function, and reads back every write");
        CHECK(!HeaderWrites || FirstWriteAfterRead == (cases[i].ShortWake && cases[i].OnesWake ?
              2 : 1 + cases[i].ShortWake + cases[i].OnesWake),
              "D0 retries a short or all-ones header without writing");
        CHECK(Connects == !gate && CaseExt.IntArmed == line && RestoreCalls == line &&
              CaseWakeGone == (unsigned int)(gate == RDCU_EHCI_WAKE_GONE) &&
              CaseWakeStop == (unsigned int)(gate == RDCU_EHCI_WAKE_STOP) &&
              PowerInvalidates == (unsigned int)(gate != 0),
              "D0 restores LINE only after BAR and host Command verification");
        CHECK(MissingHeaderLogs == cases[i].ShortStart &&
              UnrestoredHeaderLogs == (gate == RDCU_EHCI_WAKE_STOP && !cases[i].ShortStart),
              "both present header diagnostics describe a stop as present");
        CHECK(!line || (DisableAtRestore == ((cases[i].WakeDisabled ? CASE_PCI_INT_DISABLE : 0) ^
                                           (cases[i].Corrupt & CASE_PCI_INT_DISABLE)) &&
                       (HeaderCommand & CASE_PCI_INT_DISABLE) == 0),
              "D0 accepts bit 10 read-back changes and leaves the bit for the core on LINE");
        if (cases[i].ConnectFails) {
            CHECK(CoreEnter(CoreRundown), "poll after a failed reconnect owns the lifecycle gate");
            PowerPollAll();
            CHECK(DeferredCalls == 1 && !CaseExt.Interrupt && !CaseExt.IntCtl && !CaseExt.IntArmed &&
                  !IrqEnabled && !RestoreCalls && !CaseExt.IntRestoreOwed && !Disconnects,
                  "failed reconnect continues polling with the gate closed and no LINE request");
            CoreLeave();
        }
    }
    check_window_off_command();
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
        CHECK(HeaderCheck(&CaseExt, FALSE) == EHCI_HEADER_GOOD && MissingHeaderLogs == 0,
              "ordinary resume and restart skip a missing or invalid snapshot");
        (void)HeaderCheck(&CaseExt, TRUE);
        CHECK(WindowIsClosed == shortRead,
              "returning the line without a snapshot closes a present function's window");
        CHECK(HeaderReads == 2 && HeaderWrites == shortRead && WindowOffWrites == shortRead &&
              MissingHeaderLogs == shortRead,
              "a missing snapshot uses identity and only disables decode on our function");
        CoreLeave();
    }

    ResetWatchdog();
    CHECK(CoreEnter(CoreRundown), "restart header validation owns the lifecycle gate");
    CaseHost.State = RDCU_EHCI_HS_RELEASED;
    CaseExt.Interrupt = NULL;
    CaseExt.IntArmed = 0;
    CaseExt.SleepStopped = TRUE;
    HeaderBar += 0x1000UL;
    RefuseBarWrite = TRUE;
    CHECK(WakeHandle(&CaseExt, RDCU_EHCI_WAKE_START) && CaseExt.PowerFailed &&
          !CaseExt.SleepStopped && !ResumeCalls && !StopCalls && !RestartCalls &&
          !MaskCalls && !CoreClosed && !StartReleases && !KeptForever && WindowOffWrites == 1,
          "a present header failure on restart disables decode without touching the core");
    CoreLeave();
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
    CHECK(IntReturnFromDx(&CaseExt) == EHCI_HEADER_GOOD && CaseExt.IntArmed && CaseExt.IntPolled && !RestoreCalls,
          "D0 rearms the retained handler and preserves polling");
    MaskAnswer = RDCU_OK;
    (void)IntWatchAll();
    CHECK(MaskCalls == 3 && Disconnects == 1 && !CaseExt.IntArmed,
          "the worker can finish containment after D0");
    CoreLeave();
}
