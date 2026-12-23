/*
 * test_hcddrain.c - the release ISR and DPC bodies on a model of queue
 * admission, and the release claim checked against the core adapter.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>
#include "rdcuhost.h"
#include "../include/xhci_poll.h"
#include "../wdm/rdcu_hcdperf.h"
#include "test_harness.h"

typedef PVOID PKINTERRUPT, PKDPC;
typedef UCHAR KIRQL;
typedef unsigned short USHORT;
typedef LONG *PLONG;

#define XHCI_TRB_TYPE_TRANSFER_EVENT 32
#define XHCI_EVENT_TYPE_INDEX(type) ((type) - XHCI_TRB_TYPE_TRANSFER_EVENT)

typedef struct {
    ULONG EventDelivery;
    ULONG EventCounts[1];
} XHCI_EXTENSION, *PXHCI_EXTENSION;

typedef struct {
    XHCI_EXTENSION Hc;
    int CtlClosed;
    struct {
        ULONG IntrDelivery;
    } Counters;
} XHCI_CORE;

typedef struct {
    XHCI_CORE *Core;
    RDCU_HOST *Host;
    int HostPolled;
} XHCI_ADAPT_CTL, *PXHCI_ADAPT_CTL;

typedef struct {
    XHCI_CORE *Core;
    RDCU_CTL *Ctl;
    ULONG PollDelivery, BarLength;
    ULONG RestoreBme, BmeNoteValue;
    const char *BmeNote;
    LONG LineConnectStatus;
    PUCHAR BarVa;
    LONG InterruptOwed, WakeOwed, CancelOwed, DpcsInFlight;
    int DpcClosed, DeferLock;
    ULONG DeferRunning, DeferOwed;
    ULONG PerfEnabled;
    HCD_PERF_STAGES PerfStages;
    int XferLock;
} HCD_CONTROLLER, *PHCD_CONTROLLER;

static HCD_CONTROLLER Hc;
static XHCI_ADAPT_CTL Adapter;
static XHCI_CORE Core;
static int Claim, Claims, Queued, Drains, Peeks, BeforeClaimDrain;
static PVOID QueuedArg1, QueuedArg2;
static ULONG Tick;

static int InterruptDuringDrain, Completed, PeekAfter;
static int Mode4Live, Judges, JudgesAfterRepeat;

static VOID NTAPI hcdIsrDpc(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2);

static LONG InterlockedExchange(LONG *word, LONG value)
{
    LONG old = *word;

    *word = value;
    return old;
}

static LONG InterlockedDecrement(LONG *word)
{
    return --*word;
}

static ULONG hcdQueueDrain(PHCD_CONTROLLER hc, PVOID arg1, PVOID arg2)
{
    if (Queued) {
        return 0;
    }
    Queued = 1;
    QueuedArg1 = arg1;
    QueuedArg2 = arg2;
    hc->DpcsInFlight++;
    return 1;
}

static void run_drain(PVOID arg1)
{
    CHECK(Queued, "a DPC is queued");
    Queued = 0;
    hcdIsrDpc(NULL, &Hc, arg1 != NULL ? arg1 : QueuedArg1, QueuedArg2);
}

static BOOLEAN XhciIsr(XHCI_EXTENSION *ext)
{
    CHECK(ext == &Core.Hc, "the controller's interrupt is tested");
    if (BeforeClaimDrain) {
        run_drain(NULL);
    }
    Claims++;
    return (BOOLEAN)Claim;
}

void RdcuSvcKick(RDCU_HOST *host)
{
    (void)hcdQueueDrain((PHCD_CONTROLLER)host, NULL, NULL);
}

/* The brake, thread wake and cancel signalling are outside these cases. */
#define HcdMsg4DpcBrake(hc) ((void)(hc))
#define HcdThreadWake(hc) ((void)(hc))
#define HcdCancelSignal(hc) ((void)(hc))
static int HcdMsg4Live(PHCD_CONTROLLER hc)
{
    (void)hc;
    return Mode4Live;
}
#define XhciControllerLockAcquire(ext, irql) ((void)(ext), (void)(*(irql) = 0))
#define XhciControllerLockRelease(ext, irql) ((void)(ext), (void)(irql))
static void HcdMsg4DrainLocked(XHCI_CORE *core, ULONG *lost)
{
    CHECK(core == &Core, "the judge reads the same controller");
    Judges++;
    if (Completed == 2) {
        JudgesAfterRepeat++;
    }
    *lost = 0;
}

static void KeAcquireSpinLock(int *lock, KIRQL *irql)
{
    CHECK(!*lock, "deferred gate lock is free");
    *lock = 1;
    *irql = 0;
}

static void KeReleaseSpinLock(int *lock, KIRQL irql)
{
    (void)irql;
    CHECK(*lock, "deferred gate lock is held");
    *lock = 0;
}

static BOOLEAN NTAPI hcdIsr(PKINTERRUPT Interrupt, PVOID Context);

static void HcdTscStamp(XHCI_XSTAT_STAMP *stamp)
{
    stamp->Lo = Tick;
    stamp->Hi = 7;
    stamp->Cpu = 1;
}

void RdcuCtlDeferred(RDCU_CTL *ctl)
{
    CHECK(ctl == Hc.Ctl && !Hc.DeferLock, "deferred call runs unlocked");
    Drains++;
    Core.Hc.EventCounts[0] += 3;
    if (InterruptDuringDrain) {
        InterruptDuringDrain = 0;
        CHECK(hcdIsr(NULL, &Hc), "the second CPU claims the interrupt");
        run_drain(NULL);
        CHECK_EQ(Peeks, 0, "the second CPU leaves the peek to the owner");
    }
    Completed++;
}

static void hcdRearmPeek(PHCD_CONTROLLER hc)
{
    (void)hc;
    CHECK(!hc->DeferLock, "peek runs unlocked");
    Peeks++;
    PeekAfter = Completed;
}

#include "test_hcddrain.inc"

static RDCU_STATUS StartStatus;
static RDCU_SETTING ExtendedTbcRow;
static RDCU_SETTING PacketAlignRow, DoorbellReadbackRow;

/* Host fixture, no kernel IRQL or lock. Model the core's coarse delivery. */
RDCU_STATUS RdcuCtlStart(RDCU_CTL *ctl, const RDCU_START *start,
                         RDCU_STARTED *started)
{
    (void)ctl;
    (void)started;
    CHECK_EQ(start->SettingCount, 12, "contract table count");
    CHECK_EQ(start->SettingsVersion, 6, "contract table version");
    ExtendedTbcRow = start->Settings[RDCU_SET_XHCI_EXTENDED_TBC];
    PacketAlignRow = start->Settings[RDCU_SET_XHCI_PACKET_ALIGN];
    DoorbellReadbackRow = start->Settings[RDCU_SET_XHCI_DOORBELL_READBACK];
    if (start->SettingCount > RDCU_SET_ISO_QUEUE_MS) {
        const RDCU_SETTING *queue = &start->Settings[RDCU_SET_ISO_QUEUE_MS];

        CHECK_EQ(queue->Id, 9, "isochronous queue row index");
        CHECK_EQ(queue->Value, 0, "isochronous queue default");
        CHECK_EQ(queue->State, RDCU_SET_ABSENT, "isochronous queue absent");
    }
    if (start->IrqMode == RDCU_IRQ_NONE) {
        Core.Counters.IntrDelivery = XHCI_POLL_DELIVERY_POLL;
    } else if (start->IrqMode == RDCU_IRQ_LINE) {
        Core.Counters.IntrDelivery = XHCI_POLL_DELIVERY_LINE;
    } else {
        CHECK_EQ(start->IrqMode, RDCU_IRQ_MESSAGE, "message start uses the coarse contract");
        Core.Counters.IntrDelivery = XHCI_POLL_DELIVERY_MESSAGE;
    }
    return StartStatus;
}

/* This release fixture tests delivery on a Windows-owned PCI bus. */
#define hcdBmeHost() 0
#define XHCI_PCI_COMMAND 4
#define MP_STATUS_SUCCESS 0
#define XhciReadPciConfig(ext, reg, value, size) 1
#define XHCI_DBG_VALUE(note, value) ((void)0)
#define HcdQuirkPowerAccess(core, on) ((void)(core), (void)(on))
#define NT_SUCCESS(status) ((status) >= 0)
#define XhciLogNote(ext, note, value) ((void)(ext), (void)(note), (void)(value))
#define hcdLogLineFallback(hc) ((void)(hc))
#define HcdBmeNotes(hc) ((void)(hc))
typedef LONG NTSTATUS;
#define HCD_VALUE_EXTENDED_TBC L"RdcUsbXhciExtendedTbc"
#define HCD_VALUE_PACKET_ALIGN L"RdcUsbXhciPacketAlign"
#define HCD_VALUE_DOORBELL_READBACK L"RdcUsbXhciDoorbellReadback"
#define STATUS_OBJECT_TYPE_MISMATCH ((long)-2)
static long ExtendedTbcStatus = -1;
static ULONG ExtendedTbcValue;
static long AlignStatus = -1, ReadbackStatus = -1;
static ULONG AlignValue, ReadbackValue;

static long hcdReadDword(PHCD_CONTROLLER hc, const wchar_t *name, ULONG *value)
{
    (void)hc;
    if (wcscmp(name, HCD_VALUE_PACKET_ALIGN) == 0) {
        *value = AlignValue;
        return AlignStatus;
    }
    if (wcscmp(name, HCD_VALUE_DOORBELL_READBACK) == 0) {
        *value = ReadbackValue;
        return ReadbackStatus;
    }
    *value = ExtendedTbcValue;
    return ExtendedTbcStatus;
}

#include "test_hcdstart.inc"

/* Host fixture, no kernel IRQL or lock. */
static void test_start_delivery(void)
{
    static const struct {
        ULONG Delivery;
        RDCU_STATUS Status;
        ULONG Published;
        const char *Name;
    } cases[] = {
        { XHCI_POLL_DELIVERY_MSI, RDCU_OK, XHCI_POLL_DELIVERY_MSI, "start publishes MSI" },
        { XHCI_POLL_DELIVERY_MSIX, RDCU_OK, XHCI_POLL_DELIVERY_MSIX, "start publishes MSI-X" },
        { XHCI_POLL_DELIVERY_MESSAGE, RDCU_OK, XHCI_POLL_DELIVERY_MESSAGE, "unknown subtype stays generic" },
        { XHCI_POLL_DELIVERY_LINE, RDCU_OK, XHCI_POLL_DELIVERY_LINE, "line stays line" },
        { XHCI_POLL_DELIVERY_POLL, RDCU_OK, XHCI_POLL_DELIVERY_POLL, "poll stays poll" },
        { XHCI_POLL_DELIVERY_MSI, RDCU_E_FAILED, XHCI_POLL_DELIVERY_MESSAGE, "failed start leaves the core counter" }
    };
    size_t i;

    Hc.Core = &Core;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        StartStatus = cases[i].Status;
        Hc.PollDelivery = cases[i].Delivery;
        CHECK_EQ(hcdStartContract(&Hc), cases[i].Status, "start returns the core status");
        CHECK_EQ(Core.Counters.IntrDelivery, cases[i].Published, cases[i].Name);
    }
}

static void reset_fixture(void)
{
    memset(&Hc, 0, sizeof(Hc));
    memset(&Core, 0, sizeof(Core));
    Hc.Core = &Core;
    Hc.Ctl = (RDCU_CTL *)(PVOID)&Adapter;
    Adapter.Core = &Core;
    Adapter.Host = (RDCU_HOST *)(PVOID)&Hc;
    Adapter.HostPolled = 0;
    Core.Hc.EventDelivery = XHCI_POLL_DELIVERY_LINE;
    Claim = 1;
    Tick = 1;
    QueuedArg1 = QueuedArg2 = NULL;
    Claims = Queued = Drains = Peeks = BeforeClaimDrain = 0;
    InterruptDuringDrain = Completed = PeekAfter = 0;
    Mode4Live = Judges = JudgesAfterRepeat = 0;
}

static void test_release_claim(void)
{
    int claimed, polled, coreAnswer, coreQueued;

    for (claimed = 0; claimed <= 1; claimed++) {
        for (polled = 0; polled <= 1; polled++) {
            reset_fixture();
            Claim = claimed;
            Adapter.HostPolled = polled;
            coreAnswer = xhciAdaptCtlInterrupt(Hc.Ctl);
            coreQueued = Queued;
            CHECK_EQ(Claims, 1, "core tests claim even when polled");

            reset_fixture();
            Claim = claimed;
            Adapter.HostPolled = polled;
            CHECK_EQ(hcdIsr(NULL, &Hc), coreAnswer, "release returns the core's claim answer");
            CHECK_EQ(Claims, 1, "release tests claim even when polled");
            CHECK_EQ(Queued, coreQueued, "release queues in the same cases as the core");
        }
    }
}

static void test_peek(void)
{
    reset_fixture();
    RdcuSvcKick(Adapter.Host);
    run_drain(NULL);
    CHECK_EQ(Peeks, 0, "kick-queued drain skips the peek");

    reset_fixture();
    CHECK(hcdIsr(NULL, &Hc), "ISR claims the interrupt");
    run_drain(NULL);
    CHECK_EQ(Peeks, 1, "ISR-queued drain peeks");

    reset_fixture();
    (void)hcdQueueDrain(&Hc, NULL, NULL);
    CHECK(hcdIsr(NULL, &Hc), "ISR is absorbed by the queued drain");
    /* Supply Arg1 directly to exercise the DPC branch with debt present. */
    run_drain(HCD_DRAIN_FROM_PEEK);
    CHECK_EQ(Peeks, 0, "FROM_PEEK Arg1 skips the peek even with interrupt debt");

    reset_fixture();
    RdcuSvcKick(Adapter.Host);
    CHECK(hcdIsr(NULL, &Hc), "ISR is absorbed by the queued kick");
    run_drain(NULL);
    CHECK_EQ(Peeks, 1, "kick-queued drain peeks with interrupt debt");

    reset_fixture();
    Core.Hc.EventDelivery = XHCI_POLL_DELIVERY_POLL;
    Hc.InterruptOwed = 1;
    RdcuSvcKick(Adapter.Host);
    run_drain(NULL);
    CHECK_EQ(Peeks, 0, "poll delivery skips the re-arm peek even with debt");
}

static void test_debt_after_claim(void)
{
    int preAckPeeks;

    reset_fixture();
    RdcuSvcKick(Adapter.Host);
    /* Model the queued kick draining on another CPU before the ISR acks. */
    BeforeClaimDrain = 1;
    CHECK(hcdIsr(NULL, &Hc), "ISR claims after the concurrent kick drain");
    CHECK(Drains == 1 && Peeks == 0, "pre-ack drain has no debt");
    preAckPeeks = Peeks;
    run_drain(NULL);
    CHECK(Drains == 2 && Peeks == preAckPeeks + 1, "the post-ack drain has the debt and peeks");
}

static void test_deferred_owner(void)
{
    reset_fixture();
    Mode4Live = 1;
    RdcuSvcKick(Adapter.Host);
    InterruptDuringDrain = 1;
    run_drain(NULL);
    CHECK_EQ(Completed, 2, "kick owner repeats the deferred pass");
    CHECK_EQ(Peeks, 1, "kick owner peeks once for the interrupt");
    CHECK_EQ(PeekAfter, 2, "kick owner peeks after the requested drain");
    CHECK(!Hc.DeferRunning && Hc.DeferOwed == 0, "kick owner leaves the gate idle");
    CHECK_EQ(Judges, 2, "kick owner judges its own drain and the requested drain");
    CHECK_EQ(JudgesAfterRepeat, 1, "one judge follows the kick's repeat pass");

    reset_fixture();
    Mode4Live = 1;
    InterruptDuringDrain = 1;
    HcdCtlDeferredRun(&Hc, 0);
    CHECK_EQ(Completed, 2, "timer owner repeats the deferred pass");
    CHECK_EQ(Peeks, 1, "timer owner peeks once for the interrupt");
    CHECK_EQ(PeekAfter, 2, "timer owner peeks after the requested drain");
    CHECK(!Hc.DeferRunning && Hc.DeferOwed == 0, "timer owner leaves the gate idle");
    CHECK_EQ(Judges, 1, "timer owner only judges the requested drain");
    CHECK_EQ(JudgesAfterRepeat, 1, "one judge follows the timer's repeat pass");

    reset_fixture();
    Mode4Live = 1;
    HcdCtlDeferredRun(&Hc, 0);
    CHECK_EQ(Completed, 1, "uncontended timer runs once");
    CHECK_EQ(Judges, 0, "uncontended timer has no judge");
    CHECK_EQ(Peeks, 0, "uncontended timer has no re-arm peek");
    CHECK(!Hc.DeferRunning && Hc.DeferOwed == 0, "uncontended timer leaves the gate idle");
}

static void test_perf_drain(void)
{
    reset_fixture();
    Hc.PerfEnabled = 1;
    CHECK(hcdIsr(NULL, &Hc), "timed ISR claims");
    Tick = 22;
    CHECK(hcdIsr(NULL, &Hc), "second ISR coalesces");
    Tick = 31;
    run_drain(NULL);
    CHECK_EQ(Peeks, 1, "ISR low count of one is still an interrupt");
    CHECK_EQ(Hc.PerfStages.IsrDpc.Count, 1, "one matched ISR insertion");
    CHECK_EQ(Hc.PerfStages.IsrDpc.Max, 30, "coalescing keeps first stamp");
    CHECK_EQ(Hc.PerfStages.Events.Count, 1, "one ISR DPC event sample");
    CHECK_EQ(Hc.PerfStages.Events.Max, 3, "transfer events from actual drain");

    RdcuSvcKick(Adapter.Host);
    run_drain(NULL);
    CHECK_EQ(Hc.PerfStages.IsrDpc.Count, 1, "kick has no ISR timestamp");
    CHECK_EQ(Drains, 2, "kick DPC still drains");
    CHECK_EQ(Hc.PerfStages.Events.Count, 1, "kick DPC has no ISR event sample");
    CHECK_EQ(Hc.PerfStages.Events.SumLo, 3, "only ISR DPC events counted");

    Hc.DpcClosed = 1;
    RdcuSvcKick(Adapter.Host);
    run_drain(NULL);
    CHECK_EQ(Hc.PerfStages.Events.Count, 1, "closed kick is not sampled");
    CHECK_EQ(Hc.PerfStages.Events.SumLo, 3, "closed DPC drains nothing");

    reset_fixture();
    Hc.PerfEnabled = 1;
    CHECK(hcdIsr(NULL, &Hc), "timed ISR queues a DPC");
    Hc.DpcClosed = 1;
    run_drain(NULL);
    CHECK_EQ(Hc.PerfStages.Events.Count, 1, "closed ISR DPC is sampled");
    CHECK_EQ(Hc.PerfStages.Events.SumLo, 0, "closed ISR DPC sample is zero");
}

/* Host process entry, no kernel IRQL or lock. */
static void test_start_settings(void)
{
    HCD_CONTROLLER hc;

    memset(&hc, 0, sizeof(hc));
    hc.Core = &Core;
    hcdStartContract(&hc);
    CHECK_EQ(ExtendedTbcRow.Id, 8, "ETE row index");
    CHECK_EQ(ExtendedTbcRow.State, RDCU_SET_ABSENT, "unset ETE");
    CHECK_EQ(ExtendedTbcRow.Value, 0, "unset ETE value");
    ExtendedTbcStatus = 0;
    ExtendedTbcValue = 2;
    hcdStartContract(&hc);
    CHECK_EQ(ExtendedTbcRow.State, RDCU_SET_FOUND, "present ETE DWORD");
    CHECK_EQ(ExtendedTbcRow.Value, 2, "core receives the original DWORD");
    ExtendedTbcStatus = STATUS_OBJECT_TYPE_MISMATCH;
    hcdStartContract(&hc);
    CHECK_EQ(ExtendedTbcRow.State, RDCU_SET_INVALID, "invalid registry type");
    CHECK_EQ(ExtendedTbcRow.Value, 0, "no value for invalid registry type");

    /* The core fixture testPacketAndDoorbellSettings checks the enabled defaults. */
    CHECK_EQ(PacketAlignRow.Id, 10, "packet alignment row index");
    CHECK_EQ(DoorbellReadbackRow.Id, 11, "doorbell read-back row index");
    CHECK_EQ(PacketAlignRow.State, RDCU_SET_ABSENT, "unset packet alignment");
    CHECK_EQ(DoorbellReadbackRow.State, RDCU_SET_ABSENT, "unset doorbell read-back");

    AlignStatus = ReadbackStatus = 0;
    AlignValue = 0;
    ReadbackValue = 1;
    hcdStartContract(&hc);
    CHECK_EQ(PacketAlignRow.State, RDCU_SET_FOUND, "packet alignment DWORD");
    CHECK_EQ(PacketAlignRow.Value, 0, "packet alignment disabled");
    CHECK_EQ(DoorbellReadbackRow.State, RDCU_SET_FOUND, "doorbell read-back DWORD");
    CHECK_EQ(DoorbellReadbackRow.Value, 1, "doorbell read-back enabled");

    AlignValue = 1;
    ReadbackValue = 0;
    hcdStartContract(&hc);
    CHECK_EQ(PacketAlignRow.State, RDCU_SET_FOUND, "packet alignment DWORD");
    CHECK_EQ(PacketAlignRow.Value, 1, "packet alignment enabled");
    CHECK_EQ(DoorbellReadbackRow.State, RDCU_SET_FOUND, "doorbell read-back DWORD");
    CHECK_EQ(DoorbellReadbackRow.Value, 0, "doorbell read-back disabled");

    /* 2 (every controller) and an out-of-range value pass through as
     * found; the core interprets them. */
    AlignValue = 2;
    ReadbackValue = 2;
    hcdStartContract(&hc);
    CHECK_EQ(PacketAlignRow.State, RDCU_SET_FOUND, "packet alignment DWORD 2");
    CHECK_EQ(PacketAlignRow.Value, 2, "packet alignment every controller");
    CHECK_EQ(DoorbellReadbackRow.State, RDCU_SET_FOUND, "doorbell read-back DWORD 2");
    CHECK_EQ(DoorbellReadbackRow.Value, 2, "doorbell read-back every controller");
    AlignValue = 7;
    ReadbackValue = 0xFFFFFFFFUL;
    hcdStartContract(&hc);
    CHECK_EQ(PacketAlignRow.State, RDCU_SET_FOUND, "packet alignment DWORD 7");
    CHECK_EQ(PacketAlignRow.Value, 7, "packet alignment value passed through");
    CHECK_EQ(DoorbellReadbackRow.State, RDCU_SET_FOUND, "doorbell read-back all ones");
    CHECK_EQ(DoorbellReadbackRow.Value, 0xFFFFFFFFUL, "doorbell read-back value passed through");

    AlignStatus = ReadbackStatus = STATUS_OBJECT_TYPE_MISMATCH;
    hcdStartContract(&hc);
    CHECK_EQ(PacketAlignRow.State, RDCU_SET_INVALID, "invalid packet alignment type");
    CHECK_EQ(PacketAlignRow.Value, 0, "no packet alignment value for invalid type");
    CHECK_EQ(DoorbellReadbackRow.State, RDCU_SET_INVALID, "invalid doorbell read-back type");
    CHECK_EQ(DoorbellReadbackRow.Value, 0, "no doorbell read-back value for invalid type");
}

int main(void)
{
    RdcuHostNoDialogs();
    test_start_delivery();
    test_release_claim();
    test_peek();
    test_debt_after_claim();
    test_deferred_owner();
    test_perf_drain();
    test_start_settings();
    printf("test_hcddrain: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
