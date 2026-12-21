/*
 * test_hcdmap.c - the driver's map pump with DMA and scheduler fakes.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "rdcutypes.h"
#include "rdcuhost.h"

#define NTAPI __stdcall
typedef unsigned long ULONG_PTR;
#include "../wdm/rdcu_hcdmap.h"
#include "../wdm/rdcu_hcdperf.h"
#include "../wdm/rdcu_wsvc_pure.h"
#include "test_harness.h"

typedef LONG NTSTATUS, *PLONG;
typedef UCHAR KIRQL;
typedef int KSPIN_LOCK;
typedef struct { LONG HighPart; ULONG LowPart; } PHYSICAL_ADDRESS;
typedef struct { LONG HighPart; ULONG LowPart; } LARGE_INTEGER;
typedef struct { void *DeviceExtension; } DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef PVOID PIRP;
typedef enum { DeallocateObject, DeallocateObjectKeepRegisters } IO_ALLOCATION_ACTION;
typedef IO_ALLOCATION_ACTION (NTAPI *EXECUTE)(PDEVICE_OBJECT, PIRP, PVOID, PVOID);
typedef struct _KDPC KDPC, *PKDPC;
typedef VOID (NTAPI *DPC_ROUTINE)(PKDPC, PVOID, PVOID, PVOID);

struct _KDPC {
    DPC_ROUTINE Run;
    PVOID Grant;
    int Queued;
    ULONG Cpu;
};

typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink, *Blink;
} LIST_ENTRY, *PLIST_ENTRY;

typedef struct _DMA_ADAPTER DMA_ADAPTER;
typedef struct {
    NTSTATUS (*AllocateAdapterChannel)(DMA_ADAPTER *, PDEVICE_OBJECT, ULONG, EXECUTE, PVOID);
    PHYSICAL_ADDRESS (*MapTransfer)(DMA_ADAPTER *, PVOID, PVOID, PVOID, ULONG *, BOOLEAN);
    BOOLEAN (*FlushAdapterBuffers)(DMA_ADAPTER *, PVOID, PVOID, PVOID, ULONG, BOOLEAN);
    VOID (*FreeMapRegisters)(DMA_ADAPTER *, PVOID, ULONG);
} DMA_OPERATIONS;

struct _DMA_ADAPTER {
    const DMA_OPERATIONS *DmaOperations;
};

typedef struct {
    ULONG CommonBufferPinned;
    int Hc;
} TEST_CORE;

typedef struct {
    struct { PDEVICE_OBJECT Self; } Common;
    TEST_CORE *Core;
    DMA_ADAPTER *Dma;
    KSPIN_LOCK MapLock, XferLock;
    LIST_ENTRY MapQueue;
    KDPC MapDpc, MapDoneDpc;
    LONG MapDpcsInFlight, UxWorkInFlight;
    ULONG MapRegisters;
    ULONG MapBusy, MapPhase, MapInCall, MapRefusals, MapGrantState;
    ULONG_PTR MapProcessor;
    ULONG MapGrantPump, UasMapPump;
    ULONG MapQuarantined, MapsQuarantinedLate;
    ULONG MapsSynchronous, MapsDeferred, PerfEnabled;
    HCD_PERF_STAGES PerfStages;
} HCD_CONTROLLER, *PHCD_CONTROLLER;

typedef struct {
    ULONG OwnClient;
    struct { ULONG Transport; } Xport;
} HCD_DEVICE_PDO, *PHCD_DEVICE_PDO;

#define XHCI_XPORT_UAS 2
#define XHCI_PIPE_XFER_BULK 2
#define URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER 9
#define URB_FUNCTION_ISOCH_TRANSFER 10
enum { INLINE, DEFERRED, REMOTE_EARLY, REMOTE_LATE_DPC, REFUSED };

typedef struct {
    LIST_ENTRY MapLink;
    PHCD_CONTROLLER Controller;
    ULONG WideIsoIn;
    PVOID Mdl, MapBase;
    ULONG MapCount, Piece, PieceStart, PageRoom, PumpOk;
    ULONG Pages[2];
    struct { RDCU_XFER Xfer; } X;
    HCD_PERF_URB Perf;
    int Id, Action;
} HCD_URB_XFER, *PHCD_URB_XFER;

#define PASSIVE_LEVEL 0
#define DISPATCH_LEVEL 2
#define KernelMode 0
#define NT_SUCCESS(status) ((status) >= 0)
#define UNREFERENCED_PARAMETER(p) ((void)(p))
#define MmGetMdlVirtualAddress(mdl) (mdl)
#define ADDRESS_AND_SIZE_TO_SPAN_PAGES(va, bytes) ((void)(va), (void)(bytes), 1UL)
#define CONTAINING_RECORD(p, type, member) ((type *)((char *)(p) - offsetof(type, member)))
#define HCD_IO_UX_MEASURED(u) (Hc.PerfEnabled && (u)->Id >= 0)
#define HcdIoUxPerf(u) (&(u)->Perf)
#define IsListEmpty(head) ((head)->Flink == (head))

static HCD_CONTROLLER Hc;
static TEST_CORE Core;
static DEVICE_OBJECT Device;
static HCD_URB_XFER Pieces[12];
static UCHAR Buffer[16];
static KIRQL Irql;
static ULONG Cpu, Tick, NtMajor, ProcessorReads, Legacy, CompletionMapPhase;
static int Vmm, Nt;
static int Starts, Completions, Repost, PostOnIdle, ChannelHeld, CallActive;
static int Bounces;
static UCHAR InBacking[sizeof(Buffer)];
static int Flushes, Frees, BadMap, Waits, QuarantineNotes, DrainWork;
static int DoneQueued, KickQueued, Order[12], Result[12];
static PKDPC RunningDpc, StartedIn[12];
static EXECUTE Pending;
static PVOID PendingContext;

static VOID HcdDmaUxQueue(PHCD_CONTROLLER hc, PHCD_URB_XFER u);
static VOID HcdDmaUxUnmap(PHCD_CONTROLLER hc, PHCD_URB_XFER u);
static VOID HcdDmaMapKick(PHCD_CONTROLLER hc);
static VOID NTAPI hcdMapDpc(PKDPC dpc, PVOID context, PVOID arg1, PVOID arg2);
static VOID NTAPI hcdMapDoneDpc(PKDPC dpc, PVOID context, PVOID arg1, PVOID arg2);
static IO_ALLOCATION_ACTION NTAPI hcdMapExecute(PDEVICE_OBJECT device, PIRP irp,
                                                PVOID mapBase, PVOID context);

static int RdcuPlatIsNt(VOID) { return Nt; }
static int RdcuPlatIsVmm(VOID) { return Vmm; }
static ULONG HcdPoolNtMajor(VOID) { return NtMajor; }
static ULONG HcdPoolLegacyNt(VOID) { return Legacy; }

static ULONG KeGetCurrentProcessorNumber(VOID)
{
    ProcessorReads++;
    return Cpu;
}

static VOID InsertTailList(PLIST_ENTRY head, PLIST_ENTRY entry)
{
    entry->Blink = head->Blink;
    entry->Flink = head;
    head->Blink->Flink = entry;
    head->Blink = entry;
}

static PLIST_ENTRY RemoveHeadList(PLIST_ENTRY head)
{
    PLIST_ENTRY entry = head->Flink;

    head->Flink = entry->Flink;
    entry->Flink->Blink = head;
    return entry;
}

static VOID KeRaiseIrql(KIRQL level, KIRQL *old)
{
    *old = Irql;
    Irql = level;
}

static VOID KeLowerIrql(KIRQL level) { Irql = level; }

static VOID KeAcquireSpinLock(KSPIN_LOCK *lock, KIRQL *old)
{
    CHECK(!*lock, "spin lock acquired once");
    KeRaiseIrql(DISPATCH_LEVEL, old);
    *lock = 1;
}

static VOID KeReleaseSpinLock(KSPIN_LOCK *lock, KIRQL old)
{
    CHECK(*lock && Irql == DISPATCH_LEVEL, "held spin lock released at DISPATCH_LEVEL");
    *lock = 0;
    KeLowerIrql(old);
    if (lock == &Hc.MapLock && !Hc.MapBusy && Completions == 1 && PostOnIdle) {
        PostOnIdle = 0;
        /* A producer runs after the owner drops MapLock on its idle exit. */
        HcdDmaUxQueue(&Hc, &Pieces[1]);
        CHECK_EQ(Starts, 2, "producer starts its own turn before the old owner returns");
    }
}

static LONG InterlockedIncrement(PLONG value) { return ++*value; }
static LONG InterlockedDecrement(PLONG value) { return --*value; }

static BOOLEAN KeInsertQueueDpc(PKDPC dpc, PVOID arg1, PVOID arg2)
{
    UNREFERENCED_PARAMETER(arg2);
    CHECK(Hc.MapDpcsInFlight > 0, "DPC counted before publication");
    if (dpc->Queued) {
        return 0;
    }
    dpc->Queued = 1;
    dpc->Grant = arg1;
    dpc->Cpu = Cpu;
    if (dpc == &Hc.MapDoneDpc) {
        DoneQueued++;
    } else {
        KickQueued++;
    }
    return 1;
}

static VOID run_dpc(PKDPC dpc)
{
    KIRQL old;
    ULONG previousCpu = Cpu;
    PKDPC previousDpc = RunningDpc;

    CHECK(dpc->Queued, "DPC has been queued");
    if (dpc->Queued) {
        dpc->Queued = 0;
        Cpu = dpc->Cpu;
        KeRaiseIrql(DISPATCH_LEVEL, &old);
        RunningDpc = dpc;
        dpc->Run(dpc, &Hc, dpc->Grant, NULL);
        RunningDpc = previousDpc;
        KeLowerIrql(old);
        Cpu = previousCpu;
    }
}

static VOID HcdRelativeMs(LARGE_INTEGER *due, ULONG ms)
{
    due->LowPart = ms;
}

static NTSTATUS KeDelayExecutionThread(int mode, BOOLEAN alertable, LARGE_INTEGER *due)
{
    UNREFERENCED_PARAMETER(mode);
    UNREFERENCED_PARAMETER(alertable);
    UNREFERENCED_PARAMETER(due);
    CHECK(Irql == PASSIVE_LEVEL && !Hc.MapLock, "drain waits unlocked at PASSIVE_LEVEL");
    Waits++;
    if (Waits > 128) {
        CHECK(0, "drain makes progress");
        exit(1);
    }
    if (Hc.MapDoneDpc.Queued) {
        run_dpc(&Hc.MapDoneDpc);
    }
    if (Hc.MapDpc.Queued) {
        run_dpc(&Hc.MapDpc);
    }
    if (DrainWork) {
        Hc.UxWorkInFlight = 0;
    }
    return 0;
}

static VOID XhciLogNote(int *ext, const char *label, ULONG rounds)
{
    CHECK(ext == &Core.Hc && strcmp(label, "dma.map.quarantined") == 0 && rounds > 0,
          "quarantine is reported");
    QuarantineNotes++;
}

static VOID HcdTscStamp(XHCI_XSTAT_STAMP *stamp)
{
    stamp->Lo = ++Tick;
    stamp->Hi = 0;
    stamp->Cpu = Cpu;
}

static VOID HcdIoUxMapped(PHCD_URB_XFER u, ULONG result)
{
    if (!Hc.MapBusy && (result != 0 || Hc.MapGrantPump)) {
        CHECK(0, "busy spans the mapping handoff");
        exit(1);
    }
    CHECK(Irql == DISPATCH_LEVEL && !Hc.MapLock && !Hc.XferLock,
          "mapping handoff at DISPATCH_LEVEL without locks");
    CompletionMapPhase = Hc.MapPhase;
    Order[Completions] = u->Id;
    Result[Completions++] = (int)result;
    HcdDmaUxUnmap(&Hc, u);
    /* Simulate storage freed on completion. A post-allocator eligibility
     * read now sees poison; retirement must use the controller's state. */
    memset(u, 0, sizeof(*u));
    if (Repost) {
        Repost = 0;
        HcdDmaUxQueue(&Hc, &Pieces[1]);
        CHECK_EQ(Starts, 1, "completion reentry only queues");
    }
}

static IO_ALLOCATION_ACTION run_grant(VOID)
{
    IO_ALLOCATION_ACTION answer;
    EXECUTE exec = Pending;

    Pending = NULL;
    answer = exec(&Device, NULL, Buffer, PendingContext);
    ChannelHeld = 0;
    return answer;
}

static NTSTATUS allocate(DMA_ADAPTER *adapter, PDEVICE_OBJECT device, ULONG count,
                         EXECUTE exec, PVOID context)
{
    PHCD_URB_XFER u = (PHCD_URB_XFER)context;

    UNREFERENCED_PARAMETER(adapter);
    CHECK(device == &Device && Irql == DISPATCH_LEVEL && !Hc.MapLock && count == 1,
          "allocator receives the device and wait context at DISPATCH_LEVEL");
    CHECK(!ChannelHeld && !CallActive, "one live FDO channel request");
    if (ChannelHeld || CallActive) {
        return -1;
    }
    StartedIn[Starts++] = RunningDpc;
    if (u->Action == REFUSED) {
        return -1;
    }
    ChannelHeld = CallActive = 1;
    Pending = exec;
    PendingContext = context;
    if (u->Action == REMOTE_EARLY || u->Action == REMOTE_LATE_DPC) {
        int early = u->Action == REMOTE_EARLY;

        Cpu = 1;
        (void)run_grant();
        if (early) {
            run_dpc(&Hc.MapDoneDpc);
            if (Hc.UasMapPump) {
                CHECK(Hc.MapBusy && Hc.MapInCall, "remote pump DPC waits for allocator return");
                CHECK_EQ(Starts, 1, "remote pump DPC cannot reuse the wait block");
            } else {
                CHECK(!Hc.MapBusy, "ordinary remote DPC releases the empty queue as shipped");
            }
        }
        Cpu = 0;
    } else if (u->Action == INLINE) {
        (void)run_grant();
    }
    CallActive = 0;
    return 0;
}

static PHYSICAL_ADDRESS map_transfer(DMA_ADAPTER *adapter, PVOID mdl,
                                     PVOID registers, PVOID va, ULONG *run,
                                     BOOLEAN write)
{
    PHYSICAL_ADDRESS address;

    UNREFERENCED_PARAMETER(adapter);
    CHECK(mdl == Buffer && registers == Buffer && va == Buffer &&
          *run == sizeof(Buffer), "HAL maps the original extent");
    UNREFERENCED_PARAMETER(write);
    address.LowPart = 0x1000;
    address.HighPart = BadMap;
    return address;
}

static BOOLEAN flush(DMA_ADAPTER *adapter, PVOID mdl, PVOID registers,
                     PVOID va, ULONG bytes, BOOLEAN write)
{
    UNREFERENCED_PARAMETER(adapter);
    CHECK(mdl == Buffer && registers == Buffer && va == Buffer &&
          bytes == (BadMap ? 0 : sizeof(Buffer)), "flush mapped extent");
    if (!write) {
        memcpy(va, InBacking, bytes);
    }
    Flushes++;
    return 1;
}

static VOID free_registers(DMA_ADAPTER *adapter, PVOID registers, ULONG count)
{
    UNREFERENCED_PARAMETER(adapter);
    CHECK(registers == Buffer && count == 1 && Flushes == Frees + 1,
          "flush precedes register release");
    Frees++;
}

static const DMA_OPERATIONS Operations = { allocate, map_transfer, flush, free_registers };
static DMA_ADAPTER Dma = { &Operations };

static VOID hcdUxBounceQueue(PHCD_URB_XFER u)
{
    CHECK(u->MapBase == NULL, "explicit bounce holds no HAL registers");
    Bounces++;
}

#include "test_hcdmap.inc"

static VOID reset(ULONG enabled)
{
    int i;

    memset(&Hc, 0, sizeof(Hc));
    memset(&Core, 0, sizeof(Core));
    memset(Pieces, 0, sizeof(Pieces));
    Hc.Common.Self = &Device;
    Device.DeviceExtension = &Hc;
    Hc.Dma = &Dma;
    Hc.MapRegisters = 2;
    Bounces = 0;
    Hc.Core = &Core;
    Hc.MapQueue.Flink = Hc.MapQueue.Blink = &Hc.MapQueue;
    Hc.MapDpc.Run = hcdMapDpc;
    Hc.MapDoneDpc.Run = hcdMapDoneDpc;
    Hc.PerfEnabled = 1;
    Hc.UasMapPump = enabled;
    for (i = 0; i < (int)(sizeof(Pieces) / sizeof(Pieces[0])); i++) {
        Pieces[i].Controller = &Hc;
        Pieces[i].Id = i;
        Pieces[i].PumpOk = enabled;
        Pieces[i].Mdl = Buffer;
        Pieces[i].Piece = sizeof(Buffer);
        Pieces[i].MapCount = 1;
        Pieces[i].PageRoom = 2;
        Pieces[i].X.Xfer.Direction = RDCU_DIR_OUT;
    }
    Irql = PASSIVE_LEVEL;
    Cpu = Tick = ProcessorReads = Legacy = 0;
    NtMajor = 5;
    Nt = 1;
    Vmm = 0;
    Starts = Completions = Repost = PostOnIdle = ChannelHeld = CallActive = 0;
    Flushes = Frees = BadMap = Waits = QuarantineNotes = DrainWork = 0;
    DoneQueued = KickQueued = 0;
    Pending = NULL;
}

static VOID finish_grant(VOID)
{
    KIRQL old;

    KeRaiseIrql(DISPATCH_LEVEL, &old);
    (void)run_grant();
    KeLowerIrql(old);
}

static VOID test_inline_reentry(VOID)
{
    reset(1);
    Nt = 0;
    Vmm = 1;
    Repost = 1;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK_EQ(Completions, 2, "inline continuation drains the reentrant post");
    CHECK(Order[0] == 0 && Order[1] == 1, "inline admission is FIFO");
    CHECK_EQ(DoneQueued, 0, "inline grant never queues MapDoneDpc");
    CHECK_EQ(Hc.PerfStages.MapsInline, 2, "both inline grants are measured");
    CHECK_EQ(Hc.PerfStages.PumpLoopStarts, 1, "reentrant post starts in the same loop");
    CHECK_EQ(Hc.PerfStages.PumpRetiredInline, 2, "both inline grants retired by the pump");
    CHECK_EQ(Hc.PerfStages.MapDoneDpcs, 0, "inline grants run no done DPC");
    CHECK(!Hc.MapBusy && !Hc.MapDpcsInFlight && Irql == PASSIVE_LEVEL,
          "inline turn leaves the pump and caller idle");
    HcdDmaMapDrain(&Hc);
    CHECK_EQ(Waits, 0, "drain sees the inline turn idle");
}

static VOID test_budget(VOID)
{
    int i;

    reset(1);
    for (i = 0; i < 10; i++) {
        InsertTailList(&Hc.MapQueue, &Pieces[i].MapLink);
    }
    hcdMapStart(&Hc, 0);
    CHECK_EQ(Starts, 8, "turn admits at most eight grants");
    CHECK(!Hc.MapBusy && Hc.MapDpc.Queued, "counted kick reserves the idle pump");
    HcdDmaUxQueue(&Hc, &Pieces[10]);
    CHECK_EQ(Starts, 8, "producer cannot bypass the counted kick");
    CHECK_EQ(Hc.MapDpcsInFlight, 1, "budget continuation is a counted kick");
    HcdDmaMapKick(&Hc);
    CHECK_EQ(Hc.MapDpcsInFlight, 1, "coalesced kick rolls back its count");
    HcdDmaMapDrain(&Hc);
    CHECK_EQ(Starts, 11, "kick starts the remaining grants");
    for (i = 0; i < 10; i++) {
        CHECK_EQ(Order[i], i, "budget and kick preserve FIFO order");
    }
    CHECK_EQ(KickQueued, 1, "one kick for one exhausted turn");
    CHECK_EQ(Hc.PerfStages.PumpLoopStarts, 9, "both turns count their inline continuations");
    CHECK_EQ(Hc.PerfStages.PumpHandOffs, 1, "one budget exit measured");
    CHECK(!Hc.MapBusy && !Hc.MapDpcsInFlight, "drain waits for the kick to finish");

    reset(0);
    for (i = 0; i < 10; i++) {
        InsertTailList(&Hc.MapQueue, &Pieces[i].MapLink);
    }
    hcdMapStart(&Hc, 0);
    CHECK_EQ(Starts, 1, "setting off starts one map from a full queue");
    HcdDmaMapDrain(&Hc);
    CHECK(Completions == 10 && DoneQueued == 10 && KickQueued == 0,
          "setting off uses one done DPC per grant without a pump continuation");
    for (i = 1; i < 10; i++) {
        CHECK(StartedIn[i] == &Hc.MapDoneDpc, "every released restart comes from done DPC");
    }
}

static VOID test_post_on_idle(VOID)
{
    reset(1);
    PostOnIdle = 1;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK_EQ(Completions, 2, "producer maps the post in the idle release window");
    CHECK(IsListEmpty(&Hc.MapQueue) && !Hc.MapBusy, "both turns leave the pump idle");
    CHECK(Hc.PerfStages.PumpLoopStarts == 0 && Hc.PerfStages.PumpHandOffs == 0,
          "each producer starts its own turn");
}

static VOID test_transitions(VOID)
{
    int first, second;

    for (first = 0; first < 2; first++) {
        for (second = 0; second < 2; second++) {
            reset(first || second);
            Pieces[0].PumpOk = first;
            Pieces[1].PumpOk = second;
            Repost = 1;
            HcdDmaUxQueue(&Hc, &Pieces[0]);
            if (!first) {
                CHECK_EQ(Starts, 1, "ordinary first grant waits for its done DPC");
                CHECK_EQ(ProcessorReads, 0, "ordinary grant skips processor proof");
                CHECK(Hc.MapDoneDpc.Queued && !Hc.MapDpc.Queued, "released continuation");
                run_dpc(&Hc.MapDoneDpc);
                CHECK(StartedIn[1] == &Hc.MapDoneDpc, "ordinary head advances in done DPC");
            } else if (!second) {
                CHECK_EQ(Starts, 1, "pump cannot start an ordinary head inline");
                CHECK(Hc.MapDpc.Queued && !Hc.MapBusy && Hc.MapDpcsInFlight == 1,
                      "pump hands off to counted MapDpc before going idle");
                run_dpc(&Hc.MapDpc);
                CHECK(StartedIn[1] == &Hc.MapDpc, "ordinary head starts in MapDpc");
            } else {
                CHECK_EQ(Starts, 2, "pump follows pump in the same context");
                CHECK(StartedIn[1] == NULL, "no DPC needed between eligible grants");
            }
            HcdDmaMapDrain(&Hc);
            CHECK_EQ(DoneQueued, 2 - first - second, "one done DPC for each ordinary grant");
            CHECK_EQ(Hc.PerfStages.MapsInline, 2, "released timing counts all in-call grants");
            CHECK_EQ(Hc.MapsSynchronous, 2, "released grant count includes both paths");
            CHECK_EQ(Hc.PerfStages.PumpLoopStarts, first && second, "only two eligible heads loop");
            CHECK_EQ(Hc.PerfStages.PumpHandOffs, first && !second, "only pump to ordinary hands off");
            CHECK_EQ(Hc.PerfStages.PumpRetiredInline, first + second, "only eligible grants retire inline");
            CHECK(Completions == 2 && Order[0] == 0 && Order[1] == 1, "FIFO completion");
        }
    }
}

static VOID test_deferred(VOID)
{
    ULONG eligible;

    for (eligible = 0; eligible <= 1; eligible++) {
        reset(eligible);
        Pieces[0].Action = DEFERRED;
        Pieces[1].Action = DEFERRED;
        HcdDmaUxQueue(&Hc, &Pieces[0]);
        HcdDmaUxQueue(&Hc, &Pieces[1]);
        HcdDmaUxQueue(&Hc, &Pieces[2]);
        HcdDmaMapKick(&Hc);
        run_dpc(&Hc.MapDpc);
        CHECK(Starts == 1 && ChannelHeld && Hc.MapBusy && !Hc.MapInCall &&
              !Hc.MapDpcsInFlight, "ownerless kick cannot start behind a deferred grant");
        finish_grant();
        run_dpc(&Hc.MapDoneDpc);
        CHECK(StartedIn[1] == &Hc.MapDoneDpc && ChannelHeld, "done DPC starts second request");
        finish_grant();
        HcdDmaMapDrain(&Hc);
        CHECK(StartedIn[2] == &Hc.MapDoneDpc, "done DPC starts third request");
        CHECK(Completions == 3 && Order[0] == 0 && Order[1] == 1 && Order[2] == 2,
              "deferred grants and queued inline work preserve FIFO");
        CHECK_EQ(Hc.PerfStages.MapsDeferred, 2, "deferred grants measured");
        CHECK_EQ(Hc.PerfStages.DeferredMap.Count, 2, "same-CPU deferred delays measured");
        CHECK_EQ(DoneQueued, 3 - eligible, "eligible inline grant skips its done DPC");
        CHECK(!Hc.MapBusy && !Hc.MapDpcsInFlight, "drain waits for the deferred release");
    }
}

static VOID test_processor_proof(VOID)
{
    reset(0);
    Pieces[0].Action = REMOTE_EARLY;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK(DoneQueued == 1 && !Hc.MapDpcsInFlight && !Hc.MapBusy &&
          Hc.PerfStages.MapsInline == 1 && !ProcessorReads,
          "ordinary remote grant runs one done DPC and counts the in-call grant");

    reset(1);
    Pieces[0].Action = REMOTE_EARLY;
    InsertTailList(&Hc.MapQueue, &Pieces[0].MapLink);
    InsertTailList(&Hc.MapQueue, &Pieces[1].MapLink);
    hcdMapStart(&Hc, 0);
    CHECK_EQ(Starts, 1, "other-CPU grant requires a DPC even inside the call");
    CHECK_EQ(Hc.PerfStages.MapsInline, 1, "remote in-call grant still counts as in-call");
    CHECK_EQ(Hc.PerfStages.PumpRetiredInline, 0, "remote grant cannot retire inline");
    CHECK(Hc.MapDoneDpc.Queued && Hc.MapDpcsInFlight == 1,
          "allocator return requeues an early remote release");
    run_dpc(&Hc.MapDoneDpc);
    CHECK_EQ(Completions, 2, "remote deferred release resumes the FIFO");

    reset(1);
    Pieces[0].Action = REMOTE_LATE_DPC;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    HcdDmaUxQueue(&Hc, &Pieces[1]);
    CHECK_EQ(Starts, 1, "remote in-call grant leaves continuation to DPC after return");
    HcdDmaMapDrain(&Hc);
    CHECK(StartedIn[1] == &Hc.MapDoneDpc && DoneQueued == 1,
          "remote DPC after return runs once and starts the next request");

    reset(1);
    Nt = 0;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK(Hc.MapDoneDpc.Queued && Hc.MapBusy, "unknown platform falls back to DPC");
    CHECK_EQ(ProcessorReads, 0, "unknown platform does not read the NT processor number");
    if (Hc.MapDoneDpc.Queued) {
        HcdDmaMapDrain(&Hc);
    }

    reset(1);
    NtMajor = 0;
    Legacy = 1;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK(Hc.MapDoneDpc.Queued && Hc.MapBusy, "unread version on legacy NT falls back to DPC");
    CHECK_EQ(ProcessorReads, 0, "unread version on legacy NT does not read the processor number");
    HcdDmaMapDrain(&Hc);

    reset(1);
    NtMajor = 0;
    Legacy = 0;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK_EQ(Hc.PerfStages.MapsInline, 1, "unread version on non-legacy NT (boot start) proves an inline grant");
    CHECK_EQ(ProcessorReads, 2, "unread version on non-legacy NT samples the processor");
    CHECK_EQ(DoneQueued, 0, "a boot-start grant needs no DPC");

    reset(1);
    NtMajor = 3;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK(Hc.MapDoneDpc.Queued && Hc.MapBusy, "NT 3.x falls back to DPC");
    CHECK_EQ(ProcessorReads, 0, "NT 3.x does not read the processor number");
    HcdDmaMapDrain(&Hc);

    reset(1);
    NtMajor = 4;
    HcdDmaUxQueue(&Hc, &Pieces[0]);
    CHECK_EQ(Hc.PerfStages.MapsInline, 1, "NT 4.0 can prove an inline grant");
    CHECK_EQ(ProcessorReads, 2, "NT 4.0 samples the processor at allocation and grant");
    CHECK_EQ(DoneQueued, 0, "proven NT 4.0 grant needs no DPC");
}

static VOID test_quarantine(VOID)
{
    KIRQL old;

    ULONG eligible;

    for (eligible = 0; eligible <= 1; eligible++) {
        reset(eligible);
        Pieces[0].Action = DEFERRED;
        HcdDmaUxQueue(&Hc, &Pieces[0]);
        HcdDmaUxQueue(&Hc, &Pieces[1]);
        Core.CommonBufferPinned = 1;
        HcdDmaMapDrain(&Hc);
        CHECK_EQ(Waits, HCD_MAP_QUARANTINE_ROUNDS - 1, "drain waits before quarantine");
        CHECK(Hc.MapQuarantined && Hc.MapBusy && QuarantineNotes == 1,
              "outstanding HAL-only grant quarantined");
        PendingContext = NULL;
        KeRaiseIrql(DISPATCH_LEVEL, &old);
        CHECK_EQ(run_grant(), DeallocateObject, "late grant gives the channel back");
        KeLowerIrql(old);
        CHECK_EQ(Hc.MapsQuarantinedLate, 1, "late grant recorded");
        HcdDmaUxQueue(&Hc, &Pieces[2]);
        CHECK_EQ(Starts, 1, "quarantined map remains closed to further posts");
        CHECK_EQ(DoneQueued, 0, "late grant queues no release DPC");
    }
}

static VOID test_failure_and_off(VOID)
{
    ULONG eligible;

    for (eligible = 0; eligible <= 1; eligible++) {
        reset(eligible);
        Pieces[0].Action = REFUSED;
        Hc.PerfEnabled = 0;
        InsertTailList(&Hc.MapQueue, &Pieces[0].MapLink);
        InsertTailList(&Hc.MapQueue, &Pieces[1].MapLink);
        hcdMapStart(&Hc, 0);
        CHECK_EQ(Result[0], 0, "allocator failure hands off a failed map");
        CHECK_EQ(Hc.MapRefusals, 1, "allocator refusal counted");
        CHECK(Hc.MapDpc.Queued && !Hc.MapInCall && Hc.MapPhase == HCD_MAP_PHASE_IDLE,
              "allocator failure hands pending work to counted kick");
        Hc.UxWorkInFlight = DrainWork = 1;
        HcdDmaMapDrain(&Hc);
        CHECK_EQ(Completions, 2, "allocator failure does not strand later work");
        CHECK_EQ(Hc.PerfStages.PumpRetiredInline, 0, "map pump counters are gated");
        CHECK_EQ(Hc.PerfStages.MapsInline, 0, "map timing is gated");

        reset(eligible);
        BadMap = 1;
        HcdDmaUxQueue(&Hc, &Pieces[0]);
        CHECK(Result[0] == 0 && Flushes == 1 && Frees == 1,
              "mapping failure flushes and frees once before failed completion");
        HcdDmaMapDrain(&Hc);

        reset(eligible);
        Pieces[0].PageRoom = 0;
        HcdDmaUxQueue(&Hc, &Pieces[0]);
        CHECK(Result[0] == 2 && Flushes == 1 && Frees == 1,
              "bounce handoff flushes and frees the complete mapped extent");
        HcdDmaMapDrain(&Hc);

        reset(eligible);
        Pieces[0].Action = REFUSED;
        HcdDmaUxQueue(&Hc, &Pieces[0]);
        CHECK(Completions == 1 && Result[0] == 0 &&
              CompletionMapPhase == HCD_MAP_PHASE_IDLE,
              "a refused channel is idle at failed completion");
        CHECK(Hc.MapDpc.Queued && Hc.MapDpcsInFlight == 1,
              "a refused channel publishes a counted kick on either path");
        HcdDmaMapDrain(&Hc);
    }
}

#include "test_hcdmap_eligibility.inc"

static VOID test_dispatch(VOID)
{
    HCD_DEVICE_PDO pdo;
    ULONG bits, candidate;
    USHORT function;
    ULONG pipeType;
    PHCD_URB_XFER u = &Pieces[0];

    for (bits = 0; bits < 32; bits++) {
        reset((bits & 1) ? 7 : 0);
        pdo.OwnClient = (bits & 2) != 0;
        pdo.Xport.Transport = (bits & 4) ? XHCI_XPORT_UAS : 0;
        function = (bits & 8) ? URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER
                             : URB_FUNCTION_ISOCH_TRANSFER;
        pipeType = (bits & 16) ? XHCI_PIPE_XFER_BULK : 3;
        candidate = hcdMapPumpCandidate(&Hc, &pdo, function);
        set_pump_eligibility(u, candidate, pipeType);
        CHECK_EQ(u->PumpOk, bits == 31, "dispatch permits only enabled own-client UAS bulk");
        HcdDmaUxQueue(&Hc, u);
        HcdDmaMapDrain(&Hc);
        CHECK_EQ(DoneQueued, bits != 31, "ineligible dispatch uses the released DPC path");
    }
}

static VOID test_wide_iso_route(VOID)
{
    PHCD_URB_XFER u = &Pieces[0];

    reset(0);
    memset(Buffer, 0x5a, sizeof(Buffer));
    memset(InBacking, 0xa5, sizeof(InBacking));
    u->WideIsoIn = 1;
    u->X.Xfer.Direction = RDCU_DIR_IN;
    hcdUxMapPiece(u);
    CHECK(Bounces == 1 && Starts == 0 && u->MapBase == NULL,
          "wide staged IN bypasses the HAL even when the map fits");
    HcdDmaUxUnmap(&Hc, u);
    CHECK(Flushes == 0 && Frees == 0 && Buffer[0] == 0x5a,
          "no HAL copy-back can overwrite the staged view");

    reset(0);
    u->X.Xfer.Direction = RDCU_DIR_IN;
    hcdUxMapPiece(u);
    HcdDmaMapDrain(&Hc);
    CHECK(Bounces == 0 && Starts == 1 && Completions == 1 && Result[0] == 1,
          "unstaged IN takes the HAL map");
    CHECK(Flushes == 1 && Frees == 1 && Buffer[0] == 0xa5,
          "unstaged IN gets the fake HAL copy-back");
}

int main(VOID)
{
    RdcuHostNoDialogs();
    test_inline_reentry();
    test_budget();
    test_post_on_idle();
    test_transitions();
    test_dispatch();
    test_wide_iso_route();
    test_deferred();
    test_processor_proof();
    test_quarantine();
    test_failure_and_off();
    printf("test_hcdmap: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
