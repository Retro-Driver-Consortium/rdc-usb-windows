/*
 * Exercise the Windows suspend adapter and workers with scheduled kernel fakes.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "rdcuhost.h"
#include "rdcuxhc.h"
#include "xhci_susp.h"
#include "xhci_func.h"
#include "xhci.h"

typedef LONG NTSTATUS;
typedef LONG *PLONG;
typedef UCHAR KIRQL;
typedef ULONG KSPIN_LOCK;
typedef ULONG KEVENT;
typedef PVOID HANDLE;
typedef struct { ULONG Ms; } LARGE_INTEGER;
typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink, *Blink;
} LIST_ENTRY, *PLIST_ENTRY;
typedef struct { PVOID DeviceExtension; } DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef struct _IRP IRP, *PIRP;
typedef VOID (NTAPI *TEST_CANCEL)(PDEVICE_OBJECT, PIRP);
typedef struct {
    PDEVICE_OBJECT DeviceObject;
    struct { struct { ULONG PowerState; } WaitWake; } Parameters;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
struct _IRP {
    struct { struct { PVOID DriverContext[4]; LIST_ENTRY ListEntry; } Overlay; } Tail;
    struct { NTSTATUS Status; } IoStatus;
    IO_STACK_LOCATION Stack;
    TEST_CANCEL CancelRoutine;
    KIRQL CancelIrql;
    int CancelArmed, Cancel, Pending, Completions;
};
typedef struct { ULONG DeviceState; } POWER_STATE;
typedef struct {
    PDEVICE_OBJECT Self;
    ULONG DevicePower, SystemPower;
} COMMON;
typedef struct _HCD_DEVICE_PDO {
    struct _HCD_DEVICE_PDO *Sibling;
    struct _HCD_CONTROLLER *Controller;
    COMMON Common;
    ULONG Composite, Function, InterfaceMask, Group, Generation, Hub, SpeedClass;
    ULONG Serial, PwrSeq, PwrState, PwrWanted, PwrDxEpoch, PwrClosed, PwrStarted;
    ULONG WokeHold, FwArmed, ArmNow, WakeStamp, IdleState, IdleOwed, IdleBatchCur;
    ULONG IdleEntryBatch, IdleEntryEpoch, IdleQueued, IdleEntryOwned;
    struct _HCD_USB_DEVICE *Device;
    PIRP PwrIrp, WaitWakeIrp, IdleSlot;
    LIST_ENTRY IdleEntry;
    volatile LONG PwrReport, PowerPending, IdlePending, Busy;
} HCD_DEVICE_PDO, *PHCD_DEVICE_PDO;
typedef struct _HCD_USB_DEVICE {
    XHCI_SUSP_LINK Susp;
    PDEVICE_OBJECT Pdo;
    ULONG IdleBatch, FwCapable;
} HCD_USB_DEVICE, *PHCD_USB_DEVICE;
typedef struct {
    KSPIN_LOCK Hc;
    ULONG PowerDown, PowerEpoch, ShutLatched, WakeSeq;
    XHCI_SUSP_IDLE_FUNC SuspIdle[RDCU_XHCI_SUSP_MAX_FUNCS];
    PHCD_USB_DEVICE SlotDevice[XHCI_MAX_SLOTS + 1];
    struct { ULONG IdleBatches, SuspDxStale; } Counters;
} TEST_CORE;
typedef struct _HCD_CONTROLLER HCD_CONTROLLER, *PHCD_CONTROLLER;

#define CONTAINING_RECORD(p, type, member) ((type *)((char *)(p) - offsetof(type, member)))
#define FALSE 0
#define KernelMode 0
#define Executive 0
#define IO_NO_INCREMENT 0
#define PowerDeviceD0 XHCI_SUSP_D0
#define PowerSystemWorking 1
#define DevicePowerState 1
#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_NO_SUCH_DEVICE ((NTSTATUS)0xC000000EUL)
#define STATUS_NOT_SUPPORTED ((NTSTATUS)0xC00000BBUL)
#define STATUS_CANCELLED ((NTSTATUS)0xC0000120UL)
#define STATUS_POWER_STATE_INVALID ((NTSTATUS)0xC00002D3UL)
#define STATUS_PENDING ((NTSTATUS)0x00000103UL)
#define STATUS_INVALID_DEVICE_STATE ((NTSTATUS)0xC0000184UL)
#define STATUS_DEVICE_BUSY ((NTSTATUS)0x80000011UL)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AUL)
#define DelayedWorkQueue 1
#define UNREFERENCED_PARAMETER(p) ((void)(p))

#include "suspbridge_types.h"

struct _HCD_CONTROLLER {
    TEST_CORE *Core;
    HCD_SUSP_BATCH SuspBatch;
    LIST_ENTRY IdleQueue, SuspDonePending, SuspDoneList;
    struct _HCD_SUSP_CB *SuspCb;
    PHCD_SUSP_DONE SuspGrower;
    ULONG SuspGrowStop, SuspDoneStop, SuspDoneIdle, SuspDoneCount;
    volatile LONG SuspDoneHolds, SuspDoneClosed;
    KSPIN_LOCK SuspDoneLock, PdoListLock;
};

static HCD_CONTROLLER Host;
static TEST_CORE Core;
static HCD_USB_DEVICE Device;
static HCD_DEVICE_PDO Parent, Client, Sibling;
static DEVICE_OBJECT ParentObject, FirstObject, SecondObject;
static IRP First, Second, Third;
typedef struct { PIRP Owner; ULONG Frees; } TEST_WORKITEM;
static TEST_WORKITEM FirstWork, SecondWork;
typedef TEST_WORKITEM *PIO_WORKITEM;
typedef struct { PVOID Context; } WORK_QUEUE_ITEM;
#include "xhci_work_macros.h"
#if defined(_M_AMD64)
typedef VOID (NTAPI *TEST_WORK_ROUTINE)(PDEVICE_OBJECT, PVOID);
#else
typedef VOID (NTAPI *TEST_WORK_ROUTINE)(PVOID);
#endif
static TEST_WORK_ROUTINE WakeWorker;
static PVOID WakeContext;
static int FailReserve, WakeDispatch;
static ULONG ReserveCalls, WakeSignals, CancelUnlocks;
static HCD_SUSP_DONE Worker, Spare;
static RDCU_XHCI_SUSP_RECEIPT Held;
static ULONG Checks, Failures, Locks, Reports, Callbacks, Joins, Delays;
static ULONG WorkerDepth, WorkerExits;
static int WaitForPublication, RunSpare, WaitForRundown;
#define CHECK(p) do { Checks++; if (!(p)) { \
    Failures++; printf("FAIL line %d: %s\n", __LINE__, #p); \
} } while (0)

#if defined(_M_AMD64)
static PIO_WORKITEM IoAllocateWorkItem(PDEVICE_OBJECT device)
{
    CHECK(device == &FirstObject && Locks == (Host.PdoListLock | Core.Hc));
    CHECK(!Client.WaitWakeIrp && !Client.PowerPending && !First.CancelRoutine);
    ReserveCalls++;
    return FailReserve ? NULL : &FirstWork;
}

static void IoQueueWorkItem(PIO_WORKITEM item, TEST_WORK_ROUTINE routine,
                           ULONG queue, PVOID context)
{
    CHECK(item == &FirstWork && !FirstWork.Frees && queue == DelayedWorkQueue);
    CHECK(context == &First && !WakeWorker && !Locks && !Client.Busy);
    WakeWorker = routine;
    WakeContext = context;
}

static void IoFreeWorkItem(PVOID item)
{
    TEST_WORKITEM *work = (TEST_WORKITEM *)item;

    CHECK(work == &FirstWork || work == &SecondWork);
    if (work == &FirstWork || work == &SecondWork) {
        CHECK(work->Frees == 0 && work->Owner->Completions == 0);
        CHECK(work->Owner->Tail.Overlay.DriverContext[3] == work);
        work->Frees++;
    }
}
#else
static void ExInitializeWorkItem(WORK_QUEUE_ITEM *item, TEST_WORK_ROUTINE routine,
                                 PVOID context)
{
    CHECK(item == (WORK_QUEUE_ITEM *)&First.Tail.Overlay.DriverContext[0]);
    WakeWorker = routine;
    item->Context = context;
}

static void ExQueueWorkItem(WORK_QUEUE_ITEM *item, ULONG queue)
{
    CHECK(queue == DelayedWorkQueue && !Locks && !Client.Busy);
    WakeContext = item->Context;
}
#endif

static void check_wake_work(TEST_WORKITEM *work)
{
#if defined(_M_AMD64)
    CHECK(work->Frees == 1);
    CHECK(work->Owner->Tail.Overlay.DriverContext[3] == NULL);
#else
    CHECK(work->Frees == 0);
#endif
}

static void InitializeListHead(PLIST_ENTRY head)
{
    head->Flink = head->Blink = head;
}

static int IsListEmpty(PLIST_ENTRY head)
{
    return head->Flink == head;
}

static void InsertTailList(PLIST_ENTRY head, PLIST_ENTRY entry)
{
    entry->Flink = head;
    entry->Blink = head->Blink;
    head->Blink->Flink = entry;
    head->Blink = entry;
}

static void RemoveEntryList(PLIST_ENTRY entry)
{
    entry->Flink->Blink = entry->Blink;
    entry->Blink->Flink = entry->Flink;
}

static PLIST_ENTRY RemoveHeadList(PLIST_ENTRY head)
{
    PLIST_ENTRY entry = head->Flink;

    RemoveEntryList(entry);
    return entry;
}

static void KeAcquireSpinLock(KSPIN_LOCK *lock, KIRQL *old)
{
    CHECK(!(Locks & *lock) && *lock > Locks);
    *old = (KIRQL)Locks;
    Locks |= *lock;
}

static void KeReleaseSpinLock(KSPIN_LOCK *lock, KIRQL old)
{
    CHECK(Locks == ((ULONG)old | *lock));
    Locks = old;
}

#define XhciControllerLockAcquire KeAcquireSpinLock
#define XhciControllerLockRelease KeReleaseSpinLock

static LONG InterlockedExchange(volatile LONG *word, LONG value)
{
    LONG old = *word;

    *word = value;
    return old;
}

static LONG InterlockedIncrement(volatile LONG *word)
{
    return ++*word;
}

static LONG InterlockedDecrement(volatile LONG *word)
{
    CHECK(*word > 0);
    return --*word;
}

static VOID NTAPI hcdSuspWakeCancel(PDEVICE_OBJECT device, PIRP irp);

static TEST_CANCEL IoSetCancelRoutine(PIRP irp, TEST_CANCEL cancel)
{
    int armed = irp->CancelArmed;

    CHECK(Locks & Core.Hc);
    if (cancel) {
        CHECK(irp->Pending && Client.PowerPending && Client.WaitWakeIrp == irp);
#if defined(_M_AMD64)
        CHECK(irp->Tail.Overlay.DriverContext[3] == &FirstWork);
#endif
    }
    irp->CancelRoutine = cancel;
    irp->CancelArmed = cancel != NULL;
    if (armed) return &hcdSuspWakeCancel;
    return (TEST_CANCEL)0;
}

static void IoReleaseCancelSpinLock(KIRQL irql)
{
    CHECK(irql == First.CancelIrql && !Locks);
    CancelUnlocks++;
}

static PIO_STACK_LOCATION IoGetCurrentIrpStackLocation(PIRP irp)
{
    return &irp->Stack;
}

static void IoMarkIrpPending(PIRP irp)
{
    CHECK(!irp->Pending);
    irp->Pending = 1;
}

/* Eligibility and thread signaling are outside the work-item transaction. */
static ULONG hcdSuspPdoEligible(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    return hc == &Host && pdo == &Client;
}

static ULONG hcdSuspPdoWasEligible(PHCD_DEVICE_PDO pdo) { return pdo == &Client; }
static ULONG hcdSuspRemoteWake(PHCD_DEVICE_PDO pdo) { return pdo == &Client; }
static ULONG hcdSuspWakeOff9x(VOID) { return 0; }
static void HcdThreadWake(PHCD_CONTROLLER hc)
{
    CHECK(hc == &Host && !Locks);
    WakeSignals++;
}

static PDEVICE_OBJECT HcdDevicePdoOf(PHCD_USB_DEVICE dev)
{
    return dev->Pdo;
}

PHCD_USB_DEVICE RdcuXhciDev(RDCU_DEV *dev)
{
    return (PHCD_USB_DEVICE)dev;
}

static ULONG KeSetEvent(KEVENT *event, ULONG increment, ULONG wait)
{
    CHECK(!increment && !wait);
    return ++*event;
}

static void HcdRelativeMs(LARGE_INTEGER *due, ULONG ms)
{
    due->Ms = ms;
}

static void KeDelayExecutionThread(ULONG mode, ULONG alertable, LARGE_INTEGER *due);
static void IoCompleteRequest(PIRP irp, ULONG increment);
static void NTAPI hcdSuspDoneThread(PVOID context);

static void PoStartNextPowerIrp(PIRP irp)
{
    CHECK(!Locks && irp->Completions == 0);
}

static ULONG PoSetPowerState(PDEVICE_OBJECT object, ULONG kind, POWER_STATE state)
{
    CHECK(!Locks && (object == &FirstObject || object == &SecondObject) &&
          kind == DevicePowerState &&
          state.DeviceState == PowerDeviceD0);
    Reports++;
    return 0;
}

static NTSTATUS HcdCompleteIrp(PIRP irp, NTSTATUS status, ULONG info)
{
    CHECK(!info);
    irp->IoStatus.Status = status;
    IoCompleteRequest(irp, 0);
    return status;
}

static ULONG KeWaitForSingleObject(PVOID object, ULONG reason, ULONG mode,
                                   ULONG alertable, LARGE_INTEGER *due)
{
    (void)object;
    (void)reason;
    (void)mode;
    (void)alertable;
    (void)due;
    CHECK(0);
    Host.SuspDoneStop = 1;
    return 0;
}

static void hcdSuspDoneExit(PHCD_SUSP_DONE worker)
{
    CHECK(!Locks && worker->Hc == &Host);
    WorkerExits++;
}

static void hcdSuspDoneJoin(PHCD_SUSP_DONE worker)
{
    CHECK(!Locks && Host.SuspDoneClosed && !Host.SuspDoneHolds);
    Joins++;
    WorkerDepth++;
    hcdSuspDoneThread(worker);
    WorkerDepth--;
}

static ULONG hcdSuspDoneGrowStep(PHCD_CONTROLLER hc)
{
    CHECK(hc == &Host && !Locks && hc->SuspDoneStop);
    WorkerDepth++;
    hcdSuspDoneThread(&Worker);
    WorkerDepth--;
    return 0;
}

#include "suspbridge_bodies.h"

static void KeDelayExecutionThread(ULONG mode, ULONG alertable, LARGE_INTEGER *due)
{
    CHECK(!Locks && mode == KernelMode && !alertable);
    Delays++;
    if (WaitForPublication && Host.SuspDoneHolds) {
        WaitForPublication = 0;
        CHECK(due->Ms == 1 && Host.SuspDoneClosed && !Host.SuspDoneStop);
        CHECK(First.Completions == 0 && Client.PowerPending == 1);
        RdcuSvcXhciSuspPublish((RDCU_HOST *)&Host, (RDCU_DEV *)&Device, &Held);
        CHECK(!Held.Batch && !Host.SuspDoneHolds && !IsListEmpty(&Host.SuspDonePending));
    } else if (WaitForRundown && Client.PowerPending) {
        WaitForRundown = 0;
        CHECK(due->Ms == 1 && Client.PwrClosed && First.Completions == 0);
        WorkerDepth++;
        hcdSuspDoneThread(&Worker);
        WorkerDepth--;
    }
}

static void IoCompleteRequest(PIRP irp, ULONG increment)
{
    CHECK(!Locks && !increment && (WorkerDepth || WakeDispatch) && irp->Completions == 0);
    if (irp == &First && RunSpare) {
        RunSpare = 0;
        CHECK(Client.PowerPending == 1 && Sibling.PowerPending == 1);
        WorkerDepth++;
        hcdSuspDoneThread(&Spare);
        WorkerDepth--;
        CHECK(Second.Completions == 1 && Sibling.PowerPending == 0);
        CHECK(First.Completions == 0 && Client.PowerPending == 1);
    }
    irp->Completions++;
}

static void reset(void)
{
    memset(&Host, 0, sizeof(Host));
    memset(&Core, 0, sizeof(Core));
    memset(&Device, 0, sizeof(Device));
    memset(&Parent, 0, sizeof(Parent));
    memset(&Client, 0, sizeof(Client));
    memset(&Sibling, 0, sizeof(Sibling));
    memset(&First, 0, sizeof(First));
    memset(&Second, 0, sizeof(Second));
    memset(&Third, 0, sizeof(Third));
    FirstWork.Owner = &First;
    SecondWork.Owner = &Second;
    FirstWork.Frees = SecondWork.Frees = 0;
    memset(&Worker, 0, sizeof(Worker));
    memset(&Spare, 0, sizeof(Spare));
    memset(&Held, 0, sizeof(Held));
    Locks = Reports = Callbacks = Joins = Delays = WorkerDepth = WorkerExits = 0;
    WaitForPublication = RunSpare = WaitForRundown = 0;
    WakeWorker = NULL;
    WakeContext = NULL;
    FailReserve = WakeDispatch = 0;
    ReserveCalls = WakeSignals = CancelUnlocks = 0;
    InitializeListHead(&Host.IdleQueue);
    InitializeListHead(&Host.SuspDoneList);
    InitializeListHead(&Host.SuspDonePending);
    Host.PdoListLock = 1;
    Core.Hc = 2;
    Host.SuspDoneLock = 4;
    Host.Core = &Core;
    Worker.Hc = Spare.Hc = &Host;
    ParentObject.DeviceExtension = &Parent;
    FirstObject.DeviceExtension = &Client;
    SecondObject.DeviceExtension = &Sibling;
    Client.Common.Self = &FirstObject;
    Sibling.Common.Self = &SecondObject;
    Client.Controller = Sibling.Controller = &Host;
    Client.Common.SystemPower = Sibling.Common.SystemPower = PowerSystemWorking;
    Parent.Sibling = &Client;
    Client.Sibling = &Sibling;
    Device.Pdo = &ParentObject;
    Parent.Composite = 1;
    Parent.Group = 17;
    Parent.Generation = 23;
    Parent.SpeedClass = XHCI_SPEED_SUPER;
    Client.Serial = 31;
    Client.PwrSeq = 11;
    Client.Function = 1;
    Client.InterfaceMask = 1;
    Sibling.Serial = 32;
    Sibling.PwrSeq = 12;
    Sibling.Function = 2;
    Sibling.InterfaceMask = 2;
    Client.PwrState = Sibling.PwrState = XHCI_SUSP_D2;
    Client.PwrWanted = Sibling.PwrWanted = XHCI_SUSP_D2;
    Held.Size = sizeof(Held);
    Held.Version = RDCU_XHCI_SUSP_VERSION;
}

static void action(RDCU_XHCI_SUSP_ACTION *in, ULONG kind)
{
    memset(in, 0, sizeof(*in));
    in->Size = sizeof(*in);
    in->Version = RDCU_XHCI_SUSP_VERSION;
    in->Kind = kind;
}

static void commit(const RDCU_XHCI_SUSP_ACTION *in)
{
    RdcuSvcXhciSuspCommit((RDCU_HOST *)&Host, (RDCU_DEV *)&Device, in, &Held);
}

static void publish(void)
{
    RdcuSvcXhciSuspPublish((RDCU_HOST *)&Host, (RDCU_DEV *)&Device, &Held);
}

static void drain(void)
{
    InsertTailList(&Host.SuspDoneList, &Worker.Link);
    Host.SuspDoneCount = 1;
    HcdSuspDoneDrain(&Host);
    CHECK(Host.SuspDoneStop && Host.SuspDoneClosed && !Host.SuspDoneHolds &&
          IsListEmpty(&Host.SuspDonePending) && Joins == 1);
}

static void check_speeds(void)
{
    RDCU_XHCI_SUSP_FACTS facts;
    KIRQL old;

    reset();
    memset(&facts, 0, sizeof(facts));
    facts.Size = sizeof(facts);
    facts.Version = RDCU_XHCI_SUSP_VERSION;
    KeAcquireSpinLock(&Core.Hc, &old);
    Parent.SpeedClass = XHCI_SPEED_LOW;
    CHECK(RdcuSvcXhciSuspRead((RDCU_HOST *)&Host, (RDCU_DEV *)&Device, &facts));
    CHECK(facts.Present && facts.Count == 2 && facts.SpeedClass == RDCU_SPEED_LOW);
    Parent.SpeedClass = XHCI_SPEED_FULL;
    CHECK(RdcuSvcXhciSuspRead((RDCU_HOST *)&Host, (RDCU_DEV *)&Device, &facts));
    CHECK(facts.Present && facts.Count == 2 && facts.SpeedClass == RDCU_SPEED_FULL);
    Parent.SpeedClass = XHCI_SPEED_UNKNOWN;
    CHECK(!RdcuSvcXhciSuspRead((RDCU_HOST *)&Host, (RDCU_DEV *)&Device, &facts));
    CHECK(!facts.Present && !facts.Count);
    KeReleaseSpinLock(&Core.Hc, old);
}

static void check_stop(void)
{
    RDCU_XHCI_SUSP_ACTION in;
    RDCU_XHCI_SUSP_FACTS facts;
    KIRQL old;

    reset();
    Client.WaitWakeIrp = &First;
    First.Tail.Overlay.DriverContext[3] = &FirstWork;
    Client.WakeStamp = 18;
    Client.PowerPending = 1;
    First.CancelArmed = 1;
    Sibling.WaitWakeIrp = &Second;
    Sibling.WakeStamp = 19;
    Sibling.PowerPending = 1;
    memset(&facts, 0, sizeof(facts));
    facts.Size = sizeof(facts);
    facts.Version = RDCU_XHCI_SUSP_VERSION;
    action(&in, RDCU_XHCI_SUSP_CLAIM_WAKE_MARKED);
    in.WakeWatermark = 20;
    KeAcquireSpinLock(&Core.Hc, &old);
    CHECK(RdcuSvcXhciSuspRead((RDCU_HOST *)&Host, (RDCU_DEV *)&Device, &facts));
    CHECK(facts.Count == 2 && facts.Group == 17 && facts.Generation == 23 &&
          facts.Functions[0].Id == Client.Serial && facts.Functions[1].Id == Sibling.Serial);
    commit(&in);
    CHECK(Held.ClaimedWake == 1 && !Client.WaitWakeIrp && Sibling.WaitWakeIrp == &Second);
    CHECK(Host.SuspDoneHolds == 1 && Held.Batch && Client.WokeHold && !Sibling.WokeHold);
    CHECK(IsListEmpty(&Host.SuspDonePending) && !First.Completions);
    KeReleaseSpinLock(&Core.Hc, old);
    WaitForPublication = 1;
    drain();
    CHECK(!WaitForPublication && First.Completions == 1 && Client.PowerPending == 0);
    CHECK(First.IoStatus.Status == STATUS_SUCCESS && !Second.Completions);
    check_wake_work(&FirstWork);
    publish();
    CHECK(First.Completions == 1 && !Host.SuspDoneHolds);
}

static void check_remove(void)
{
    RDCU_XHCI_SUSP_ACTION in;
    HCD_SUSP_SETTLE gone;
    KIRQL old;

    reset();
    Client.WaitWakeIrp = &First;
    Sibling.WaitWakeIrp = &Second;
    Client.PowerPending = Sibling.PowerPending = 1;
    First.CancelArmed = Second.CancelArmed = 1;
    First.Tail.Overlay.DriverContext[3] = &FirstWork;
    Second.Tail.Overlay.DriverContext[3] = &SecondWork;
    action(&in, RDCU_XHCI_SUSP_CAPABILITY_CHANGED);
    KeAcquireSpinLock(&Core.Hc, &old);
    commit(&in);
    CHECK(Held.ClaimedWake == 2 && Host.SuspDoneHolds == 1);
    KeReleaseSpinLock(&Core.Hc, old);
    publish();
    CHECK(!First.Completions && !Second.Completions &&
          Client.PowerPending == 1 && Sibling.PowerPending == 1);

    KeAcquireSpinLock(&Host.PdoListLock, &old);
    CHECK(!HcdSuspUnlinkLocked(&Host, &Client, &gone));
    KeReleaseSpinLock(&Host.PdoListLock, old);
    HcdSuspUnlinkFinish(&Host, &gone);
    CHECK(Client.PwrClosed && Client.PowerPending == 1);
    RunSpare = 1;
    WaitForRundown = 1;
    Host.SuspDoneStop = 1;
    HcdSuspPdoRundown(&Client);
    CHECK(!RunSpare && !WaitForRundown && WorkerExits == 2);
    CHECK(First.Completions == 1 && Second.Completions == 1 &&
          Client.PowerPending == 0 && Sibling.PowerPending == 0);
    CHECK(First.IoStatus.Status == STATUS_NOT_SUPPORTED &&
          Second.IoStatus.Status == STATUS_NOT_SUPPORTED);
    check_wake_work(&FirstWork);
    check_wake_work(&SecondWork);
}

static void check_report_and_idle(void)
{
    RDCU_XHCI_SUSP_ACTION in;
    RDCU_XHCI_SUSP_FUNCTION_ACTION *f;
    HCD_SUSP_CB callback;
    KIRQL old;

    reset();
    memset(&callback, 0, sizeof(callback));
    Host.SuspCb = &callback;
    Client.PwrWanted = XHCI_SUSP_D0;
    Client.PwrStarted = 1;
    Client.IdleState = XHCI_SUSP_IDLE_HELD;
    Client.IdleSlot = &Third;
    Client.IdlePending = 1;
    action(&in, RDCU_XHCI_SUSP_APPLY_DECISION);
    in.Count = 1;
    f = &in.Functions[0];
    f->Size = sizeof(*f);
    f->Version = RDCU_XHCI_SUSP_VERSION;
    f->Id = Client.Serial;
    f->Sequence = Client.PwrSeq - 1;
    f->ToActive = 1;
    KeAcquireSpinLock(&Core.Hc, &old);
    commit(&in);
    CHECK(Held.Retry && !Held.Batch && Client.PwrState == XHCI_SUSP_D2);
    f->Sequence = Client.PwrSeq;
    commit(&in);
    CHECK(Held.Batch && Host.SuspDoneHolds == 1 && !Reports);
    action(&in, RDCU_XHCI_SUSP_TRY_IDLE_BATCH);
    commit(&in);
    CHECK(Held.BatchReady && !callback.Wake && Host.SuspDoneHolds == 1);
    KeReleaseSpinLock(&Core.Hc, old);
    publish();
    CHECK(Reports == 1 && callback.Wake == 1 && !Held.Batch && !Held.BatchReady);
    CHECK(Client.IdlePending == 2 && Client.IdleState == XHCI_SUSP_IDLE_QUEUED);
    CHECK(!Third.Completions && !Host.SuspDoneHolds);
    publish();
    CHECK(Reports == 1 && callback.Wake == 1);
}

static void check_unpowered(void)
{
    reset();
    Core.PowerDown = Core.ShutLatched = 1;
    Core.PowerEpoch = 2;
    Core.SlotDevice[1] = &Device;
    Client.PwrIrp = &First;
    Client.PwrDxEpoch = 1;
    Client.PowerPending = 1;
    Sibling.PwrIrp = &Second;
    Sibling.PwrWanted = XHCI_SUSP_D0;
    Sibling.PowerPending = 1;
    InsertTailList(&Host.SuspDoneList, &Worker.Link);
    Host.SuspDoneCount = 1;
    HcdSuspSettleStale(&Host);
    CHECK(!Client.PwrIrp && Sibling.PwrIrp == &Second && !Host.SuspDoneHolds);
    CHECK(Core.Counters.SuspDxStale == 1 && !First.Completions);
    HcdSuspSettleLatched(&Host);
    CHECK(!Sibling.PwrIrp && !Host.SuspDoneHolds && !Second.Completions);
    HcdSuspDoneDrain(&Host);
    CHECK(First.Completions == 1 && Second.Completions == 1 &&
          Client.PowerPending == 0 && Sibling.PowerPending == 0);
}

static void check_cancel_completion(void)
{
    reset();
    Client.PowerPending = 1;
    First.Tail.Overlay.DriverContext[3] = &FirstWork;
    WorkerDepth++;
    hcdSuspCompleteWake(&Client, &First, STATUS_CANCELLED);
    WorkerDepth--;
    CHECK(First.IoStatus.Status == STATUS_CANCELLED && First.Completions == 1);
    check_wake_work(&FirstWork);
    CHECK(Client.PowerPending == 0);
}

static void check_wait_wake(void)
{
    NTSTATUS status = STATUS_NOT_SUPPORTED;
    TEST_CANCEL cancel;

    reset();
    Client.PwrState = XHCI_SUSP_D0;
    Client.PwrSeq = 0;
    Client.Common.Self = &FirstObject;
    First.Stack.DeviceObject = &FirstObject;
    First.Stack.Parameters.WaitWake.PowerState = PowerSystemWorking;
    First.Tail.Overlay.DriverContext[0] = &SecondWork;
#if defined(_M_AMD64)
    FailReserve = WakeDispatch = 1;
    CHECK(HcdSuspPdoWaitWake(&Client, &First, &status) == 1);
    CHECK(status == STATUS_INSUFFICIENT_RESOURCES && First.Completions == 1);
    CHECK(ReserveCalls == 1 && !WakeSignals && !WakeWorker && !Locks);
    CHECK(!Client.WaitWakeIrp && !Client.PowerPending && !Client.PwrSeq &&
          !Core.WakeSeq && !First.Pending && !First.CancelRoutine);
    CHECK(!First.Tail.Overlay.DriverContext[3] && !FirstWork.Frees);
    FailReserve = WakeDispatch = First.Completions = 0;
#endif
    CHECK(HcdSuspPdoWaitWake(&Client, &First, &status) == 1);
    CHECK(status == STATUS_PENDING && First.Pending && !First.Completions);
    CHECK(Client.WaitWakeIrp == &First && Client.PowerPending == 1);
    CHECK(WakeSignals == 1 && !Locks);
#if defined(_M_AMD64)
    CHECK(ReserveCalls == 2 && First.Tail.Overlay.DriverContext[3] == &FirstWork);
#endif
    cancel = First.CancelRoutine;
    CHECK(cancel == hcdSuspWakeCancel);
    if (!cancel) return;
    First.CancelRoutine = NULL;
    First.CancelArmed = 0;
    First.Cancel = 1;
    cancel(&FirstObject, &First);
    CHECK(!Client.WaitWakeIrp && Client.PwrSeq == 2 && !Client.Busy);
    CHECK(CancelUnlocks == 1 && WakeSignals == 2);
    CHECK(Client.PowerPending == 1 && !First.Completions && !FirstWork.Frees);
    CHECK(WakeWorker != NULL && WakeContext == &First);
    if (!WakeWorker) return;
    WorkerDepth++;
#if defined(_M_AMD64)
    CHECK(First.Tail.Overlay.DriverContext[0] == &SecondWork);
    WakeWorker(&FirstObject, WakeContext);
#else
    WakeWorker(WakeContext);
#endif
    WorkerDepth--;
    CHECK(First.IoStatus.Status == STATUS_CANCELLED && First.Completions == 1);
    check_wake_work(&FirstWork);
    CHECK(!Client.PowerPending && !Locks);
}

int main(void)
{
    check_cancel_completion();
    check_wait_wake();
    check_speeds();
    check_stop();
    check_remove();
    check_report_and_idle();
    check_unpowered();
    printf("%lu checks, %lu failures\n", Checks, Failures);
    return Failures != 0;
}
