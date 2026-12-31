/* Exercise the Windows xHCI transfer work-item paths with kernel fakes.
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "rdcutypes.h"
#include "rdcuhost.h"
#include "rdcu_wsvc_pure.h"
#include "../wdm/rdcu_hcdperf.h"

typedef LONG *PLONG;
typedef LONG NTSTATUS;
typedef UCHAR KIRQL;
typedef int KSPIN_LOCK;
typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink, *Blink;
} LIST_ENTRY, *PLIST_ENTRY;
typedef struct { int Id; } DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef struct { struct { NTSTATUS Status; ULONG Information; } IoStatus; } IRP, *PIRP;
typedef struct { struct { LONG Status; ULONG Function; } UrbHeader; } URB, *PURB;

#define CHECK(p) do { Checks++; if (!(p)) { \
    Failures++; printf("FAIL line %d: %s\n", __LINE__, #p); \
} } while (0)
#define NTAPI __stdcall
#define PASSIVE_LEVEL 0
#define DISPATCH_LEVEL 2
#define DelayedWorkQueue 1
#define IO_NO_INCREMENT 0
#define HCD_USBD_DEVICE_GONE (-1)
#define HCD_USBD_NO_MEMORY (-2)
#define URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER 9
#define URB_FUNCTION_CONTROL_TRANSFER 8
#define XHCI_PARK_KIND_DRAIN 1
#define HCD_UX_CORE 1
#define HCD_UX_MAPPING 2
#define HCD_UX_ENDED 3
#define CONTAINING_RECORD(p, type, member) ((type *)((char *)(p) - offsetof(type, member)))
#define UNREFERENCED_PARAMETER(p) ((void)(p))
#define HCD_URB_OUT(irp) ((void)(irp))

typedef struct { ULONG Live; } WORK_ENTRY;
typedef WORK_ENTRY *PIO_WORKITEM, WORK_QUEUE_ITEM;
#include "xhci_work_macros.h"
#if defined(_M_AMD64)
typedef VOID (NTAPI *TEST_WORK_ROUTINE)(PDEVICE_OBJECT, PVOID);
#else
typedef VOID (NTAPI *TEST_WORK_ROUTINE)(PVOID);
#endif

#if defined(TEST_BOUNCE_LIFECYCLE)
#define PAGE_SIZE RDCU_PAGE_SIZE
#define XHCI_PIPE_XFER_ISOCH 1
#define HCD_STAGE_WINDOWS 2
#define HCD_STAGE_WINDOW_PAGES 1
#define HCD_USBD_CANCELED (-3)
#define HCD_UX_HELD 4
#define FALSE 0
#define KernelMode 0
#define STATUS_SUCCESS 0
typedef struct { ULONG Ms; } LARGE_INTEGER;
#define STATUS_DEVICE_CONFIGURATION_ERROR (-4)
typedef struct { ULONG CopyMapCapacity; } RDCU_XHCI_STAGE_OPTIONS;
typedef struct { ULONG Size, Staging; } RDCU_XHCI_STAGE_SNAPSHOT;
typedef struct { struct { ULONG MaxEsitPayload; } Ep; } HCD_PIPE, *PHCD_PIPE;
#endif

typedef struct {
    struct { struct { ULONG Unreadable; } Tol; } Hc;
#if defined(TEST_BOUNCE_LIFECYCLE)
    ULONG ResumeKeepOn, ResumeKeepBot, CommonBufferPinned;
#endif
} TEST_CORE;
typedef struct {
    struct { PDEVICE_OBJECT Self; } Common;
    TEST_CORE *Core;
    KSPIN_LOCK XferLock;
    LIST_ENTRY Xfers;
    ULONG MapQuarantined, MapInCall, MapsSynchronous, MapsDeferred;
    ULONG PerfEnabled;
    HCD_PERF_STAGES PerfStages;
    LONG UxWorkInFlight, UrbsCompleted;
#if defined(TEST_BOUNCE_LIFECYCLE)
    RDCU_XHCI_STAGE_OPTIONS StageOptions;
    PVOID Ctl, BotWin, StageWin[HCD_STAGE_WINDOWS];
    ULONG StageWinBusy[HCD_STAGE_WINDOWS], StageNt, StageEnabled, MapRegisters;
    LONG BotWinBusy, UxBounced, MapDpcsInFlight;
    KSPIN_LOCK MapLock;
    ULONG MapBusy, MapPhase;
    struct { LONG Refused; } Perf;
#endif
} HCD_CONTROLLER, *PHCD_CONTROLLER;
typedef struct { LONG Refs; } HCD_USB_DEVICE, *PHCD_USB_DEVICE;
typedef struct { LONG UrbsPending; } HCD_DEVICE_PDO, *PHCD_DEVICE_PDO;
typedef struct {
    LONG Urbs;
#if defined(TEST_BOUNCE_LIFECYCLE)
    RDCU_WSVC_CALL_GATE Gate;
    LIST_ENTRY Held;
#endif
} TEST_SLOT;
typedef struct _HCD_URB_XFER {
    HCD_WORK_ITEM Work;
    ULONG Signature, State, BounceBytes, Isoch, OwnMdl, PieceStart;
    PHCD_CONTROLLER Controller;
    PHCD_USB_DEVICE Device;
    PHCD_DEVICE_PDO Pdo;
    PIRP Irp;
    PVOID Urb, Pipe, Mdl, ParkHandle, ParkParent;
    ULONG *LengthOut;
    PUCHAR Bounce;
    LIST_ENTRY Link;
    RDCU_WSVC_XFER_LIFE Life;
#if defined(TEST_BOUNCE_LIFECYCLE)
    ULONG WideIsoIn, Latched, Control, Length, Limit, Piece, PageRoom, PieceBounced;
    RDCU_DEVADDR BouncePa, Pages[2];
    LIST_ENTRY MapLink;
    struct { RDCU_XFER Xfer; } X;
#else
    struct { struct { RDCU_STATUS Status; } Xfer; } X;
#endif
} HCD_URB_XFER, *PHCD_URB_XFER;
#define HCD_IO_UX_MEASURED(u) ((u)->Controller->PerfEnabled)
static HCD_PERF_URB Timing;
static const XHCI_XSTAT_STAMP *PerfStamp;
static ULONG PerfDones, PerfReads, StampCalls;

static DEVICE_OBJECT Fdo;
static HCD_CONTROLLER Host;
static TEST_CORE Core;
static HCD_USB_DEVICE Device;
static HCD_DEVICE_PDO Pdo;
static TEST_SLOT Slot;
static IRP Irp;
static URB Urb;
static HCD_URB_XFER Transfer, Mapping, Other;
static UCHAR Buffer[32];
static WORK_ENTRY Items[4];
static WORK_ENTRY *QueuedItem;
static TEST_WORK_ROUTINE QueuedRoutine;
static PVOID QueuedContext;
static KIRQL Irql;
static int Locked, AllocationFails;
static ULONG Checks, Failures, Traces, Allocations, Frees, Queues;
static ULONG DmaFrees, TransferFrees, Completions, Refusals;

#if defined(TEST_BOUNCE_LIFECYCLE)
static ULONG Lifecycle, EffectiveStaging, CoreSubmits, HalQueues, DmaAllocations;
static int DmaFails, RunningWorker;
static ULONG DrainWaits;
static UCHAR BouncePage[PAGE_SIZE];
#endif

static void SetQueued(WORK_ENTRY *item)
{
    CHECK(item != NULL && !QueuedItem && !Locked);
    #if defined(TEST_BOUNCE_LIFECYCLE)
    CHECK(Host.UxWorkInFlight == (RunningWorker ? 2 : 1));
#else
    CHECK(Host.UxWorkInFlight == 1);
#endif
    Queues++;
    QueuedItem = item;
}

#if defined(_M_AMD64)
static PIO_WORKITEM IoAllocateWorkItem(PDEVICE_OBJECT device)
{
    ULONG index = Allocations++;

    CHECK(device == &Fdo && index < sizeof(Items) / sizeof(Items[0]));
    if (AllocationFails || index >= sizeof(Items) / sizeof(Items[0])) return NULL;
    Items[index].Live = 1;
    return &Items[index];
}

static void IoFreeWorkItem(PIO_WORKITEM item)
{
    CHECK(item && item != QueuedItem && item->Live);
    if (item) item->Live = 0;
    Frees++;
}

static void IoQueueWorkItem(PIO_WORKITEM item, TEST_WORK_ROUTINE routine,
                           ULONG queue, PVOID context)
{
    CHECK(item && item->Live && queue == DelayedWorkQueue);
    QueuedRoutine = routine;
    QueuedContext = context;
    SetQueued(item);
}
#else
static void ExInitializeWorkItem(WORK_QUEUE_ITEM *item, TEST_WORK_ROUTINE routine,
                                 PVOID context)
{
    CHECK(item == &Transfer.Work);
    QueuedRoutine = routine;
    QueuedContext = context;
}

static void ExQueueWorkItem(WORK_QUEUE_ITEM *item, ULONG queue)
{
    CHECK(queue == DelayedWorkQueue);
    SetQueued(item);
}
#endif

static void KeAcquireSpinLock(KSPIN_LOCK *lock, KIRQL *old)
{
#if defined(TEST_BOUNCE_LIFECYCLE)
    CHECK((lock == &Host.XferLock || lock == &Host.MapLock) && !Locked);
#else
    CHECK(lock == &Host.XferLock && !Locked);
#endif
    Locked = 1;
    *old = Irql;
    Irql = DISPATCH_LEVEL;
}

static void KeReleaseSpinLock(KSPIN_LOCK *lock, KIRQL old)
{
#if defined(TEST_BOUNCE_LIFECYCLE)
    CHECK((lock == &Host.XferLock || lock == &Host.MapLock) && Locked);
#else
    CHECK(lock == &Host.XferLock && Locked);
#endif
    Locked = 0;
    Irql = old;
}

#define XhciControllerLockAcquire(lock, old) do { (void)(lock); (void)(old); CHECK(0); } while (0)
#define XhciControllerLockRelease(lock, old) do { (void)(lock); (void)(old); CHECK(0); } while (0)

static LONG InterlockedIncrement(PLONG p) { return ++*p; }
static LONG InterlockedDecrement(PLONG p)
{
    CHECK(*p > 0);
    return --*p;
}

static void HcdPoolFree(PVOID ptr)
{
    PHCD_URB_XFER u = (PHCD_URB_XFER)ptr;

    CHECK(!Locked && !u->Signature && !u->Life.Refs);
#if defined(_M_AMD64)
    CHECK(!u->Work);
#endif
    TransferFrees++;
}

void RdcuSvcDmaFree(RDCU_HOST *host, PVOID ptr, RDCU_SIZE bytes)
{
    CHECK(host == (RDCU_HOST *)&Host);
#if defined(TEST_BOUNCE_LIFECYCLE)
    if (Lifecycle) {
        CHECK(ptr == BouncePage && bytes == sizeof(BouncePage));
    } else
#endif
    {
        CHECK(ptr == Buffer && bytes == sizeof(Buffer));
    }
    CHECK(Irql == PASSIVE_LEVEL && !Locked && !TransferFrees);
    DmaFrees++;
}

static void RemoveEntryList(PLIST_ENTRY entry)
{
    entry->Flink->Blink = entry->Blink;
    entry->Blink->Flink = entry->Flink;
}

static void AddTransfer(PHCD_URB_XFER u)
{
    LIST_ENTRY *head = &Host.Xfers;

    u->Link.Flink = head;
    u->Link.Blink = head->Blink;
    head->Blink->Flink = &u->Link;
    head->Blink = &u->Link;
}

static void hcdUxNotes(PHCD_CONTROLLER hc, PHCD_URB_XFER u, PVOID pipe,
                       LONG usbd, ULONG moved)
{
    CHECK(hc == &Host && u == &Transfer && !pipe && !usbd && !moved);
}

static TEST_SLOT *HcdSlotHost(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    CHECK(hc == &Host && dev == &Device);
    return &Slot;
}

static void hcdUxCancelOff(PIRP irp) { CHECK(irp == &Irp); }
static void HcdPoolMdlFree(PVOID mdl) { (void)mdl; CHECK(0); }
static void HcdIoIsoRefused(PURB urb, LONG usbd)
{
#if defined(TEST_BOUNCE_LIFECYCLE)
    CHECK(Lifecycle && urb == &Urb &&
          (usbd == HCD_USBD_NO_MEMORY || usbd == HCD_USBD_CANCELED));
#else
    (void)urb;
    (void)usbd;
    CHECK(0);
#endif
}
static ULONG XhciPipeNtStatus(ULONG usbd) { return usbd; }
static void IoCompleteRequest(PIRP irp, ULONG priority)
{
    CHECK(irp == &Irp && !priority && !Locked && !Completions);
    Completions++;
}

static ULONG HcdIoPark(PHCD_DEVICE_PDO pdo, PIRP irp, PURB urb, PVOID handle,
                      PVOID parent, ULONG kind, ULONG contained)
{
    (void)pdo; (void)irp; (void)urb; (void)handle; (void)parent;
    (void)kind; (void)contained;
    CHECK(0);
    return 0;
}

static ULONG HcdIoRefuseLater(PHCD_DEVICE_PDO pdo, PIRP irp, PURB urb, LONG usbd)
{
    CHECK(pdo == &Pdo && irp == &Irp && urb == &Urb);
#if defined(TEST_BOUNCE_LIFECYCLE)
    if (Lifecycle && usbd == HCD_USBD_CANCELED) {
        Refusals++;
        return 0;
    }
#endif
    CHECK(usbd == HCD_USBD_NO_MEMORY);
    Refusals++;
    return 0;
}

static void hcdUxEnd(PHCD_URB_XFER u, LONG usbd, ULONG moved, ULONG how,
                     const XHCI_XSTAT_STAMP *ended);
static void hcdUxPieceRefused(PHCD_URB_XFER u, LONG usbd);

/* Record 0247: a stamped callback's end accounts its interval under the
 * transfer lock; a refusal (no stamp) does not. */
static void hcdUxPerfDone(PHCD_URB_XFER u, const XHCI_XSTAT_STAMP *ended)
{
    CHECK(u == &Transfer && ended != NULL && ended == PerfStamp && Locked);
    PerfDones++;
}

static HCD_PERF_URB *HcdIoUxPerf(PHCD_URB_XFER u)
{
    CHECK(u == &Transfer && Locked == (u->State == HCD_UX_ENDED));
    PerfReads++;
    return &Timing;
}

static void HcdTscStamp(XHCI_XSTAT_STAMP *s)
{
    CHECK(!Locked && !Completions);
    StampCalls++;
    s->Lo = 8;
    s->Hi = s->Cpu = 0;
}

#if defined(TEST_BOUNCE_LIFECYCLE)
static void KeRaiseIrql(KIRQL level, KIRQL *old)
{
    *old = Irql;
    Irql = level;
}

static void KeLowerIrql(KIRQL old) { Irql = old; }
static LONG InterlockedExchange(PLONG p, LONG value)
{
    LONG old = *p;
    *p = value;
    return old;
}

static void InsertTailList(PLIST_ENTRY head, PLIST_ENTRY entry)
{
    entry->Flink = head;
    entry->Blink = head->Blink;
    head->Blink->Flink = entry;
    head->Blink = entry;
}

static RDCU_STATUS RdcuXhciStageConfigure(PVOID ctl, RDCU_XHCI_STAGE_OPTIONS *options)
{
    CHECK(ctl == &Host && options == &Host.StageOptions && Irql == PASSIVE_LEVEL);
    return RDCU_OK;
}

static RDCU_STATUS RdcuXhciStageSnapshot(PVOID ctl, RDCU_XHCI_STAGE_SNAPSHOT *stage)
{
    CHECK(ctl == &Host && stage->Size == sizeof(*stage));
    stage->Staging = EffectiveStaging;
    return RDCU_OK;
}

static void XhciLogNote(PVOID core, const char *label, ULONG value)
{
    CHECK(core == &Core.Hc && !strcmp(label, "stage.switch") && value == EffectiveStaging);
}

static int RdcuPlatIsNt(void) { return 1; }

static PVOID HcdPoolWindowMdl(ULONG bytes)
{
    CHECK(bytes == PAGE_SIZE);
    return NULL;
}

PVOID RdcuSvcDmaAlloc(RDCU_HOST *host, RDCU_SIZE bytes, RDCU_SIZE align,
                            RDCU_SIZE span, RDCU_DEVADDR *pa)
{
    CHECK(Lifecycle && host == (RDCU_HOST *)&Host && Irql == PASSIVE_LEVEL);
    CHECK(bytes == PAGE_SIZE && align == PAGE_SIZE && span == PAGE_SIZE);
    DmaAllocations++;
    *pa = 0x100000UL;
    return DmaFails ? NULL : BouncePage;
}

static PUCHAR HcdStageMdlVa(PHCD_CONTROLLER hc, PVOID mdl)
{
    (void)hc;
    (void)mdl;
    CHECK(0);
    return NULL;
}

static void hcdUxBounceBytes(PHCD_CONTROLLER hc, ULONG in, ULONG bytes)
{
    (void)hc;
    (void)in;
    (void)bytes;
    CHECK(0);
}

static void HcdDmaUxQueue(PHCD_CONTROLLER hc, PHCD_URB_XFER u)
{
    CHECK(hc == &Host && u == &Transfer && Irql == DISPATCH_LEVEL);
    HalQueues++;
}

#define MmGetMdlVirtualAddress(mdl) (mdl)
#define ADDRESS_AND_SIZE_TO_SPAN_PAGES(va, bytes) ((void)(va), (void)(bytes), 1UL)

static void hcdUxDrop(PHCD_URB_XFER u);

#include "xhci_work_iso.h"
#else
/* Reaching this worker is the end of the queue test. DMA disposal uses the
 * actual driver worker extracted below. */
static HCD_WORK_ROUTINE(hcdUxBounceWork)
{
    HCD_WORK_UNUSED_DEVICE();
    CHECK(context == &Transfer);
    (VOID)InterlockedDecrement(&Host.UxWorkInFlight);
}

#endif

#if defined(XHCI_WORK_FREE)
#define XHCI_DBG_TEXT(message)
#define EXPECTED_KEPT_TRACES 0
#elif defined(_M_AMD64)
#define EXPECTED_KEPT_TRACES 1
static void XHCI_DBG_TEXT(const char *message)
{
    CHECK(Locked && !Completions);
    CHECK(!strcmp(message, "hcd: bounce disposal skipped, work item missing"));
    Traces++;
}
#endif

#include "xhci_work_bodies.h"

static void run_map_grant(PHCD_CONTROLLER hc, PHCD_URB_XFER u)
{
    ULONG synchronous;
    KIRQL oldIrql;
    HCD_PERF_URB *perf;
    XHCI_XSTAT_STAMP executed;

#include "xhci_work_map.inc"
}

static ULONG run_dispatch_stamp(PHCD_CONTROLLER hc, PURB urb)
{
    ULONG function;
    XHCI_XSTAT_STAMP entered;
    const XHCI_XSTAT_STAMP *dispatch;

#include "xhci_work_dispatch.inc"
    return dispatch != NULL ? dispatch->Lo : 0;
}

static void hcdUxPieceRefused(PHCD_URB_XFER u, LONG usbd)
{
    hcdUxEnd(u, usbd, 0, HCD_UX_END_REFUSED, NULL);
}

static void RunWorker(void)
{
    TEST_WORK_ROUTINE routine = QueuedRoutine;
    PVOID context = QueuedContext;

    CHECK(QueuedItem && routine && context == &Transfer);
    if (!QueuedItem || !routine) return;
    QueuedItem = NULL;
    QueuedRoutine = NULL;
    QueuedContext = NULL;
    Irql = PASSIVE_LEVEL;
#if defined(TEST_BOUNCE_LIFECYCLE)
    RunningWorker = 1;
    if (!Lifecycle && routine == hcdUxBounceWork) {
        Transfer.Bounce = Buffer;
        Transfer.BounceBytes = sizeof(Buffer);
    }
#endif
#if defined(_M_AMD64)
    routine(&Fdo, context);
#else
    routine(context);
#endif
#if defined(TEST_BOUNCE_LIFECYCLE)
    RunningWorker = 0;
#endif
}

static void Reset(void)
{
    memset(&Host, 0, sizeof(Host));
    memset(&Transfer, 0, sizeof(Transfer));
    memset(&Mapping, 0, sizeof(Mapping));
    memset(&Other, 0, sizeof(Other));
    memset(Items, 0, sizeof(Items));
#if defined(TEST_BOUNCE_LIFECYCLE)
    memset(&Slot, 0, sizeof(Slot));
    Slot.Held.Flink = Slot.Held.Blink = &Slot.Held;
    Host.Ctl = &Host;
    Host.MapRegisters = 1;
    Transfer.Mdl = Buffer;
    Transfer.Length = Transfer.Piece = sizeof(Buffer);
    Transfer.PageRoom = 2;
    Transfer.X.Xfer.Direction = RDCU_DIR_IN;
    Lifecycle = EffectiveStaging = CoreSubmits = HalQueues = DmaAllocations = 0;
    DmaFails = RunningWorker = 0;
    DrainWaits = 0;
#endif
    Host.Core = &Core;
    Host.Common.Self = &Fdo;
    Host.Xfers.Flink = Host.Xfers.Blink = &Host.Xfers;
    Transfer.Signature = 1;
    Transfer.Controller = &Host;
    Transfer.Device = &Device;
    Transfer.Pdo = &Pdo;
    Transfer.Irp = &Irp;
    Transfer.Urb = &Urb;
    Transfer.State = HCD_UX_MAPPING;
    RdcuWsvcXferLifeInit(&Transfer.Life, 1);
    AddTransfer(&Transfer);
    Pdo.UrbsPending = Device.Refs = Slot.Urbs = 1;
    Irql = DISPATCH_LEVEL;
    Locked = AllocationFails = 0;
    Allocations = Frees = Queues = Traces = 0;
    DmaFrees = TransferFrees = Completions = Refusals = 0;
    PerfReads = StampCalls = 0;
    QueuedItem = NULL;
    QueuedRoutine = NULL;
    QueuedContext = NULL;
}

static void CheckMapGrants(void)
{
    Reset();
    memset(&Timing, 0, sizeof(Timing));
    Timing.MapRequest.Lo = 3;
    Host.MapInCall = 1;
    run_map_grant(&Host, &Transfer);
    CHECK(Host.MapsSynchronous == 1 && Host.MapsDeferred == 0);
    CHECK(Host.PerfStages.MapsInline == 0 && StampCalls == 0);
    CHECK(Timing.Map.Lo == 0);

    Host.PerfEnabled = 1;
    run_map_grant(&Host, &Transfer);
    CHECK(Host.PerfStages.MapsInline == 1 && Host.PerfStages.MapsDeferred == 0);
    CHECK(Host.PerfStages.DeferredMap.Count == 0);
    CHECK(Timing.Map.Lo == 8 && StampCalls == 1);

    Host.MapInCall = 0;
    Transfer.PieceStart = 1;
    Timing.Map.Lo = 7;
    run_map_grant(&Host, &Transfer);
    CHECK(Host.MapsSynchronous == 2 && Host.MapsDeferred == 1);
    CHECK(Host.PerfStages.MapsInline == 1 && Host.PerfStages.MapsDeferred == 1);
    CHECK(Host.PerfStages.DeferredMap.Count == 1 && Host.PerfStages.DeferredMap.Max == 5);
    CHECK(Timing.Map.Lo == 7 && StampCalls == 2);
}

static void CheckDispatchStamp(void)
{
    Reset();
    Urb.UrbHeader.Function = URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER;
    CHECK(run_dispatch_stamp(NULL, &Urb) == 0);
    CHECK(run_dispatch_stamp(&Host, &Urb) == 0 && StampCalls == 0);
    Host.PerfEnabled = 1;
    CHECK(run_dispatch_stamp(&Host, &Urb) == 8 && StampCalls == 1);
    Urb.UrbHeader.Function = URB_FUNCTION_CONTROL_TRANSFER;
    CHECK(run_dispatch_stamp(&Host, &Urb) == 0 && StampCalls == 1);
}

static void CheckMeasuredRefusal(void)
{
    Reset();
    Host.PerfEnabled = 1;
    hcdUxPieceRefused(&Transfer, HCD_USBD_NO_MEMORY);
    CHECK(Refusals == 1 && TransferFrees == 1);
    CHECK(PerfReads == 0 && StampCalls == 0);
}

static void CheckDeferred(void)
{
    Reset();
    hcdUxBounceQueue(&Transfer);
    CHECK(Queues == 1 && QueuedRoutine == hcdUxBounceWork);
#if defined(_M_AMD64)
    CHECK(Allocations == 1 && Transfer.Work == &Items[0]);
#endif
    RunWorker();
    CHECK(!Host.UxWorkInFlight);
    Irql = DISPATCH_LEVEL;
    hcdUxBounceQueue(&Transfer);
    CHECK(Queues == 2 && QueuedRoutine == hcdUxBounceWork);
#if defined(_M_AMD64)
    CHECK(Allocations == 1 && Transfer.Work == &Items[0]);
#endif
    RunWorker();
    Transfer.Bounce = Buffer;
    Transfer.BounceBytes = sizeof(Buffer);
    Irql = DISPATCH_LEVEL;
    PerfDones = 0;
    hcdUxEnd(&Transfer, 0, 0, HCD_UX_END_DONE, NULL);
    CHECK(!PerfDones);
    CHECK(Completions == 1 && !Pdo.UrbsPending && !Slot.Urbs && !Device.Refs);
    CHECK(Transfer.Life.Ended && Transfer.Life.Refs == 1 && !TransferFrees);
    CHECK(Queues == 3 && QueuedRoutine == hcdUxBounceFreeWork && !DmaFrees);
    RunWorker();
    CHECK(DmaFrees == 1 && TransferFrees == 1 && !Host.UxWorkInFlight);
    CHECK(!Transfer.Bounce && !Traces);
#if defined(_M_AMD64)
    CHECK(Allocations == 1 && Frees == 1 && !Items[0].Live && !Transfer.Work);
#else
    CHECK(!Allocations && !Frees);
#endif
}

static void CheckInlineFree(void)
{
    Reset();
    hcdUxBounceQueue(&Transfer);
    RunWorker();
    Transfer.Bounce = Buffer;
    Transfer.BounceBytes = sizeof(Buffer);
    {
        static const XHCI_XSTAT_STAMP stamp = {1, 0, 0};

        PerfStamp = &stamp;
        PerfDones = 0;
        Host.PerfEnabled = 1;
        memset(&Timing, 0, sizeof(Timing));
        Timing.Dispatch = stamp;
        Timing.Callback.Lo = 3;
        hcdUxEnd(&Transfer, 0, 0, HCD_UX_END_DONE, &stamp);
        CHECK(PerfDones == 1);
        CHECK(Host.PerfStages.Urb[0].Total.Count == 1);
        CHECK(Host.PerfStages.Urb[0].Total.Max == 7);
        CHECK(Host.PerfStages.Urb[0].CallbackComplete.Max == 5);
        PerfStamp = NULL;
    }
    CHECK(DmaFrees == 1 && TransferFrees == 1 && !Transfer.Bounce);
    CHECK(Completions == 1 && !Pdo.UrbsPending && !Slot.Urbs && !Device.Refs);
    CHECK(Queues == 1 && !QueuedItem && !Host.UxWorkInFlight && !Traces);
#if defined(_M_AMD64)
    CHECK(Allocations == 1 && Frees == 1 && !Transfer.Work && !Items[0].Live);
#else
    CHECK(!Allocations && !Frees);
#endif
}

#if defined(_M_AMD64)
static void CheckReservationFailure(void)
{
    Reset();
    AllocationFails = 1;
    hcdUxBounceQueue(&Transfer);
    CHECK(Allocations == 1 && !Queues && !Host.UxWorkInFlight);
    CHECK(Refusals == 1 && Urb.UrbHeader.Status == HCD_USBD_NO_MEMORY);
    CHECK(TransferFrees == 1 && !Frees && !Traces);
}

static void CheckKeptWork(KIRQL endIrql)
{
    Reset();
    CHECK(HcdWorkAllocate(Transfer.Work, &Fdo));
    CHECK(HcdWorkAllocate(Mapping.Work, &Fdo));
    CHECK(HcdWorkAllocate(Other.Work, &Fdo));
    Transfer.State = HCD_UX_CORE;
    Transfer.X.Xfer.Status = RDCU_E_KEPT;
    Transfer.Bounce = Buffer;
    Transfer.BounceBytes = sizeof(Buffer);
    Mapping.State = HCD_UX_MAPPING;
    Other.State = HCD_UX_CORE;
    Other.X.Xfer.Status = RDCU_OK;
    AddTransfer(&Mapping);
    AddTransfer(&Other);
    Irql = PASSIVE_LEVEL;
    HcdIoUxReleaseKeptWork(&Host);
    CHECK(Frees == 1 && !Transfer.Work && Mapping.Work && Other.Work);
    Host.MapQuarantined = 1;
    HcdIoUxReleaseKeptWork(&Host);
    HcdIoUxReleaseKeptWork(&Host);
    CHECK(Frees == 2 && !Mapping.Work && Other.Work == &Items[2]);
    CHECK(Transfer.Bounce == Buffer && !DmaFrees && !TransferFrees && !Locked);
    Irql = endIrql;
    hcdUxEnd(&Transfer, 0, 0, HCD_UX_END_DONE, NULL);
    CHECK(Allocations == 3 && Completions == 1 && !DmaFrees);
    CHECK(Traces == EXPECTED_KEPT_TRACES && !Queues && !Host.UxWorkInFlight);
    CHECK(!Transfer.Work && TransferFrees == 1 && Transfer.Bounce == Buffer && Frees == 2);
    HcdWorkFree(Other.Work);
    CHECK(!Other.Work);
}
#endif

#if defined(TEST_BOUNCE_LIFECYCLE)
static void HcdRelativeMs(LARGE_INTEGER *due, ULONG ms) { due->Ms = ms; }

static NTSTATUS KeDelayExecutionThread(int mode, int alertable, LARGE_INTEGER *due)
{
    CHECK(mode == KernelMode && !alertable && due->Ms == 1);
    CHECK(Irql == PASSIVE_LEVEL && !Locked && QueuedItem);
    DrainWaits++;
    if (DrainWaits > 2 || !QueuedItem) {
        CHECK(0);
        Host.UxWorkInFlight = 0;
        return -1;
    }
    RunWorker();
    return 0;
}

#include "xhci_work_drain.h"

static void DispatchIso(ULONG in, ULONG payload)
{
    HCD_PIPE pipe;

    pipe.Ep.MaxEsitPayload = payload;
    Transfer.Isoch = 1;
    Irql = DISPATCH_LEVEL;
    classify_iso(&Transfer, &pipe, in, XHCI_PIPE_XFER_ISOCH);
    hcdUxMapPiece(&Transfer);
}

static void CheckBounceLifecycle(void)
{
    ULONG outcome;

    for (outcome = 0; outcome < 3; outcome++) {
        Reset();
        Lifecycle = 1;
        Irql = PASSIVE_LEVEL;
        CHECK(HcdStageOpen(&Host) == STATUS_SUCCESS && !Host.StageEnabled);
        DispatchIso(1, PAGE_SIZE + 1);
        CHECK(HalQueues == 1 && !Queues && !DmaAllocations);

        /* Reopen this controller's resources with staging enabled. */
        EffectiveStaging = 1;
        Irql = PASSIVE_LEVEL;
        CHECK(HcdStageOpen(&Host) == STATUS_SUCCESS && Host.StageEnabled);
        DispatchIso(0, PAGE_SIZE + 1);
        DispatchIso(1, PAGE_SIZE);
        CHECK(HalQueues == 3 && !Queues);
        DispatchIso(1, PAGE_SIZE + 1);
        CHECK(HalQueues == 3 && Queues == 1 && Host.UxWorkInFlight == 1);
        CHECK(!DmaAllocations && !Completions && !Refusals);
        DmaFails = outcome == 1;
        Transfer.Latched = outcome == 2;
        RunWorker();
        CHECK(DmaAllocations == 1 && HalQueues == 3);
        if (outcome == 0) {
            CHECK(CoreSubmits == 1 && !Refusals && !Completions);
            CHECK(Transfer.PieceBounced && Transfer.X.Xfer.PageCount == 1 &&
                  Transfer.X.Xfer.Pages == Transfer.Pages &&
                  Transfer.Pages[0] == 0x100000UL && !Transfer.X.Xfer.PageOffset);
            Irql = DISPATCH_LEVEL;
            hcdUxEnd(&Transfer, 0, 0, HCD_UX_END_DONE, NULL);
        } else {
            CHECK(!CoreSubmits && !Completions && Refusals == 1);
            CHECK(Urb.UrbHeader.Status ==
                  (outcome == 1 ? HCD_USBD_NO_MEMORY : HCD_USBD_CANCELED));
        }
        CHECK(Host.UrbsCompleted == 1 && !Pdo.UrbsPending && !Slot.Urbs);
        if (!DmaFails) {
            CHECK(Host.UxWorkInFlight == 1 && !DmaFrees && !TransferFrees);
            CHECK(Queues == 2 && QueuedRoutine == hcdUxBounceFreeWork);
        }
        Irql = PASSIVE_LEVEL;
        HcdDmaMapDrain(&Host);
        CHECK(DrainWaits == (ULONG)!DmaFails);
        CHECK(!Host.UxWorkInFlight && !QueuedItem && !Device.Refs);
        CHECK(TransferFrees == 1 && DmaFrees == (ULONG)!DmaFails);

        EffectiveStaging = 0;
        Irql = PASSIVE_LEVEL;
        CHECK(HcdStageOpen(&Host) == STATUS_SUCCESS && !Host.StageEnabled);
    }
}
#endif

#if defined(TEST_BOUNCE_LIFECYCLE)
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, size_t, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualProtect(void *, size_t, unsigned long, unsigned long *);
#define HCD_UX_SIGNATURE 0x52465855UL
static void hcdUxDone(RDCU_XFER *t) { (void)t; }
static void OtherDone(RDCU_XFER *t) { (void)t; }
#include "xhci_work_client.inc"

/* Whose transfer it is: another owner's Context may name an object that
 * ends with its page, so nothing past it may be read. */
static void CheckClientOf(void)
{
    RDCU_XFER t;
    UCHAR *page;
    unsigned long was;

    page = (UCHAR *)VirtualAlloc(NULL, 8192, 0x3000UL, 4UL);
    CHECK(page != NULL && VirtualProtect(page + 4096, 4096, 1UL, &was));
    CHECK(offsetof(HCD_URB_XFER, Signature) >= sizeof(PVOID));
    memset(&t, 0, sizeof(t));
    t.Complete = OtherDone;
    t.Context = page + 4096 - sizeof(PVOID);
    CHECK(HcdIoUxOfClient(&t) == NULL);
    memset(&Transfer, 0, sizeof(Transfer));
    Transfer.Signature = HCD_UX_SIGNATURE;
    Transfer.X.Xfer.Context = &Transfer;
    Transfer.X.Xfer.Complete = hcdUxDone;
    CHECK(HcdIoUxOfClient(&Transfer.X.Xfer) == &Transfer);
    t = Transfer.X.Xfer;        /* the callback's copy */
    CHECK(HcdIoUxOfClient(&t) == &Transfer);
    Transfer.Signature = 0;
    CHECK(HcdIoUxOfClient(&t) == NULL);
    t.Context = NULL;
    CHECK(HcdIoUxOfClient(&t) == NULL && HcdIoUxOfClient(NULL) == NULL);
    memset(&Transfer, 0, sizeof(Transfer));
}
#endif

int main(void)
{
#if defined(TEST_BOUNCE_LIFECYCLE)
    CheckClientOf();
#endif
    CheckMapGrants();
    CheckDispatchStamp();
    CheckMeasuredRefusal();
    CheckDeferred();
    CheckInlineFree();
#if defined(TEST_BOUNCE_LIFECYCLE)
    CheckBounceLifecycle();
#endif
#if defined(_M_AMD64)
    CheckReservationFailure();
    CheckKeptWork(PASSIVE_LEVEL);
    CheckKeptWork(DISPATCH_LEVEL);
#endif
    printf("test_xhci_work: %lu checks, %lu failures\n", Checks, Failures);
    return Failures != 0;
}
