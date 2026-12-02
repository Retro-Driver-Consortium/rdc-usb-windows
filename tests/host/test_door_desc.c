/* Host models of the shared-controller and xHCI descriptor doors. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "rdcuhost.h"
#include "xhci.h"
#include "xhci_hub.h"
#include "../ehci/rdcu_ehci_pure.h"
#include "test_harness.h"

typedef LONG NTSTATUS;
typedef ULONG *PULONG;
typedef ULONG_PTR *PULONG_PTR;
typedef UCHAR BOOLEAN;
typedef UCHAR KIRQL;
#define DISPATCH_LEVEL 2
typedef struct { PVOID FsContext2; } FILE_OBJECT, *PFILE_OBJECT;
typedef PVOID PDEVICE_OBJECT;
typedef int KEVENT, *PKEVENT;
typedef LONG *PLONG;
typedef struct { LONG Milliseconds; } LARGE_INTEGER;
typedef struct _KDPC KDPC, *PKDPC;
typedef void (NTAPI *TEST_DPC)(PKDPC, PVOID, PVOID, PVOID);
struct _KDPC { TEST_DPC Run; PVOID Context; };
typedef struct { ULONG When; PKDPC Dpc; } KTIMER;
typedef struct _IRP IRP, *PIRP;
typedef void (NTAPI *TEST_CANCEL)(PDEVICE_OBJECT, PIRP);
typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink, *Blink;
} LIST_ENTRY, *PLIST_ENTRY;
#define CONTAINING_RECORD(p, type, member) ((type *)((char *)(p) - offsetof(type, member)))
#define TRUE 1
#define FALSE 0
#define IO_NO_INCREMENT 0
#define NT_SUCCESS(s) ((NTSTATUS)(s) >= 0)
#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_BUFFER_TOO_SMALL ((NTSTATUS)0xC0000023UL)
#define STATUS_INVALID_PARAMETER ((NTSTATUS)0xC000000DUL)
#define STATUS_DEVICE_NOT_CONNECTED ((NTSTATUS)0xC000009DUL)
#define STATUS_DEVICE_NOT_READY ((NTSTATUS)0xC00000A3UL)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AUL)
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001UL)
#define STATUS_DEVICE_BUSY ((NTSTATUS)0x80000011UL)
#define STATUS_PENDING ((NTSTATUS)0x103L)
#define STATUS_CANCELLED ((NTSTATUS)0xC0000120UL)
#define USB_REQ_GET_DESCRIPTOR 6
#define RDCU_EHCI_TAG 0
#define NonPagedPool 0
#define ExAllocatePoolWithTag(pool, bytes, tag) PoolAlloc(bytes)
#define ExFreePool(p) PoolFree(p)
#define RtlZeroMemory(p, n) memset(p, 0, n)
#define RtlCopyMemory(d, s, n) memcpy(d, s, n)

typedef struct {
    struct RdcuHost *Host;
    ULONG HcType;
} RDCU_EHCI_EXT, *PRDCU_EHCI_EXT;

struct RdcuHost {
    PRDCU_EHCI_EXT Fdo;
    ULONG DoorHubRetiredCount;
    struct _DOOR_HUB_READ *DoorHubRetired, *DoorHubActive;
    int DmaKept;
};
typedef struct {
    struct RdcuHost *Host;
    RDCU_DEV *Handle;
    ULONG MaxControl, Gen;
    BOOLEAN Live;
} RDCU_EHCI_DEV;

#define RDCU_EHCI_DEV_MAX 1
static RDCU_EHCI_DEV RdcuEhciDevs[RDCU_EHCI_DEV_MAX];

typedef struct {
    struct { struct { ULONG InputBufferLength, OutputBufferLength; } DeviceIoControl; } Parameters;
    PFILE_OBJECT FileObject;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
struct _IRP {
    struct { PVOID SystemBuffer; } AssociatedIrp;
    struct { struct { PVOID DriverContext[4]; LIST_ENTRY ListEntry; } Overlay; } Tail;
    IO_STACK_LOCATION Stack;
    TEST_CANCEL CancelRoutine;
    NTSTATUS Status;
    ULONG_PTR Information;
    ULONG Completions;
    int Cancel;
    KIRQL CancelIrql;
    struct { NTSTATUS Status; ULONG_PTR Information; } IoStatus;
};

typedef struct {
    PIRP Outer;
    PUCHAR Bounce;
    RDCU_EHCI_DPLAN Plan;
    RDCU_EHCI_FWD Fwd;
    PRDCU_EHCI_EXT Ctrl;
    ULONG DevGen;
    UCHAR DevIndex;
} DOOR_FWD;

typedef struct _HCD_CONTROLLER HCD_CONTROLLER, *PHCD_CONTROLLER;
typedef struct {
    PHCD_CONTROLLER Controller;
    LONG Refs;
    int Gone, Frozen;
    ULONG Ep0Halted;
    struct { ULONG CancelPending, DrainPending; } Ep0Pipe;
    struct { int State; } Susp;
} HCD_USB_DEVICE, *PHCD_USB_DEVICE;
typedef struct {
    int Locked, ControllerFailed;
} TEST_HC;
typedef struct { TEST_HC Hc; ULONG ThreadStop; } TEST_XHCI_CORE;
static TEST_XHCI_CORE XhciCore;
struct _HCD_CONTROLLER {
    TEST_XHCI_CORE *Core;
    LIST_ENTRY DoorIrps;
    ULONG DoorQueueOpen, DoorTimerActive;
    LONG CancelsRunning;
    KTIMER DoorTimer;
    KDPC DoorDpc;
    ULONG DoorReadRetiredCount;
    struct _HCD_DOOR_READ *DoorReadRetired;
    int DmaKept;
    ULONG DoorForwarded, DoorForwardFailed;
    int PowerGateHeld;
};

typedef struct {
    ULONG Parent;
    PLONG Io;
    PKEVENT IoDone;
} HCD_DOOR_NODE;
typedef struct {
    ULONG Status, ConfigTotal, ConfigBytes, SpeedClass;
    UCHAR DeviceDesc[18];
} HCD_DOOR_CONN;

#define HCD_CONN_CONNECTED 1
#define KernelMode 0
#define XhciDescPowerTabByte(b, speed) (b)
#define hcdCopy(d, s, n) memcpy(d, s, n)
#define HCD_DEV_FROZEN(dev) ((dev)->Frozen)
#define HcdSuspDoorServes(dev) ((dev)->Susp.State == 0)
#define XhciLogNote(hc, text, value) ((void)0)
#define RdcuXhciDevHandle(dev) (NoDevice ? NULL : (RDCU_DEV *)(dev))
#define XhciPipeNtStatus(s) STATUS_UNSUCCESSFUL
#define HcdPoolAlloc PoolAlloc
#define HcdPoolFree PoolFree
#define IoGetCurrentIrpStackLocation(irp) (&(irp)->Stack)

static ULONG Requested, Reply, Submitted, Cancels, Pended, Waits, DmaAttempts;
static int DmaLive, PoolLive, FailDma, FailPool, NoDevice, NoPipe;
static RDCU_U32 SubmitCancelReason;
static ULONG Wakes;
static RDCU_DEVADDR AllocatedAddress;
static RDCU_STATUS SubmitStatus, ReplyStatus;
static RDCU_U32 WaitResult = RDCU_WAIT_SIGNALLED, CancelReason;
static RDCU_XFER *Pending, *Cancelled[8];
static ULONG CancelledCount;
static RDCU_EVENT *SignalledEvent;
static int CompleteCancelledWithLiveRead;
static HCD_CONTROLLER Xhci;
static RDCU_U32 SharedCancelReason, XhciWaitReason;
static RDCU_STATUS LateStatus = RDCU_E_CANCELLED;
static KIRQL CurrentIrql;
static RDCU_U32 ClockMs;
static PKDPC QueuedDoorDpc;
static int RdcuEhciWorkerEvent;
static PHCD_USB_DEVICE DoorDevice;
static LONG DoorIo;
static KEVENT DoorIoDone;
static ULONG WaitMs;
static ULONG LastWaitMs;

static void KeRaiseIrql(KIRQL irql, KIRQL *oldIrql)
{
    CHECK(CurrentIrql == 0 && irql == DISPATCH_LEVEL, "raise from PASSIVE to DISPATCH");
    *oldIrql = CurrentIrql;
    CurrentIrql = irql;
}

static void KeLowerIrql(KIRQL oldIrql)
{
    CHECK(CurrentIrql == DISPATCH_LEVEL && oldIrql == 0, "restore the caller's IRQL");
    CurrentIrql = oldIrql;
}

RDCU_U32 RdcuSvcClockMs(void)
{
    return ClockMs;
}

static LONG KeSetEvent(int *event, LONG increment, BOOLEAN wait)
{
    CHECK(event == &RdcuEhciWorkerEvent && increment == IO_NO_INCREMENT && !wait,
          "shared callback wakes the worker without waiting");
    *event = 1;
    return 0;
}

static void IoAcquireCancelSpinLock(KIRQL *oldIrql)
{
    KeRaiseIrql(DISPATCH_LEVEL, oldIrql);
}

static void IoReleaseCancelSpinLock(KIRQL oldIrql)
{
    KeLowerIrql(oldIrql);
}

static BOOLEAN DoorTakeOuter(DOOR_FWD *job)
{
    CHECK_EQ(CurrentIrql, DISPATCH_LEVEL, "take the outer request under the cancel lock");
    if (!job->Fwd.Routine) {
        return FALSE;
    }
    job->Fwd.Routine = 0;
    return TRUE;
}

static void DoorDrop(DOOR_FWD *job)
{
    CHECK_EQ(CurrentIrql, 0, "drop the job outside the cancel lock");
    CHECK(job->Fwd.Refs != 0, "drop only a held reference");
    job->Fwd.Refs--;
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
    entry->Blink->Flink = entry->Flink;
    entry->Flink->Blink = entry->Blink;
}

static PLIST_ENTRY RemoveHeadList(PLIST_ENTRY head)
{
    PLIST_ENTRY entry = head->Flink;

    RemoveEntryList(entry);
    return entry;
}

static TEST_CANCEL IoSetCancelRoutine(PIRP irp, TEST_CANCEL routine)
{
    TEST_CANCEL old = irp->CancelRoutine;

    CHECK_EQ(XhciCore.Hc.Locked, 1, "claim cancel routine under the controller lock");
    irp->CancelRoutine = routine;
    return old;
}

static void HcdThreadWake(PHCD_CONTROLLER hc)
{
    CHECK_EQ(hc->Core->Hc.Locked, 0, "wake outside the controller lock");
    Wakes++;
}

static void XhciControllerLockAcquire(TEST_HC *hc, KIRQL *oldIrql)
{
    CHECK_EQ(hc->Locked, 0, "controller lock is not nested");
    *oldIrql = 0;
    hc->Locked = 1;
}

static void XhciControllerLockRelease(TEST_HC *hc, KIRQL oldIrql)
{
    (void)oldIrql;
    CHECK_EQ(hc->Locked, 1, "controller lock was acquired");
    hc->Locked = 0;
}

static void *PoolAlloc(size_t bytes)
{
    void *p = FailPool ? NULL : malloc(bytes);

    if (p != NULL) {
        PoolLive++;
    }
    return p;
}

static void PoolFree(void *p)
{
    ULONG i;

    for (i = 0; i < CancelledCount; i++) {
        if (Cancelled[i]->Context == p) {
            CHECK(0, "transfer record retained until callback or release");
            return;
        }
    }
    PoolLive--;
    free(p);
}

static ULONG hcdDoorPortValid(const HCD_DOOR_NODE *node, ULONG port)
{
    (void)node;
    return port == 1;
}

static ULONG hcdDoorLocation(const HCD_DOOR_NODE *node, ULONG port)
{
    return node->Parent + port;
}

static PHCD_USB_DEVICE hcdDoorDeviceRef(PHCD_CONTROLLER hc, ULONG parent,
                                       ULONG location)
{
    (void)parent;
    (void)location;
    DoorDevice->Controller = hc;
    DoorDevice->Refs++;
    return DoorDevice;
}

static void IoMarkIrpPending(PIRP irp)
{
    irp->Status = irp->IoStatus.Status;
    Pended++;
}

static LONG InterlockedIncrement(PLONG n)
{
    return ++*n;
}

static LONG InterlockedDecrement(PLONG n)
{
    return --*n;
}

static void HcdRelativeMs(LARGE_INTEGER *due, ULONG ms)
{
    due->Milliseconds = (LONG)ms;
}

static VOID KeInitializeTimer(KTIMER *timer)
{
    timer->Dpc = NULL;
}

static VOID KeInitializeDpc(KDPC *dpc, TEST_DPC run, PVOID context)
{
    dpc->Run = run;
    dpc->Context = context;
}

static BOOLEAN KeSetTimer(KTIMER *timer, LARGE_INTEGER due, KDPC *dpc)
{
    CHECK(timer->Dpc == NULL && due.Milliseconds > 0, "arm a fresh one-shot");
    timer->When = ClockMs + due.Milliseconds;
    timer->Dpc = dpc;
    return FALSE;
}

static BOOLEAN KeCancelTimer(KTIMER *timer)
{
    BOOLEAN armed = timer->Dpc != NULL;

    timer->Dpc = NULL;
    return armed;
}

static void QueueDueDoorTimer(void)
{
    KTIMER *timer = &Xhci.DoorTimer;

    if (timer->Dpc != NULL && (LONG)(ClockMs - timer->When) >= 0) {
        CHECK(QueuedDoorDpc == NULL, "only one door DPC queued");
        QueuedDoorDpc = timer->Dpc;
        timer->Dpc = NULL;
    }
}

static void RunDoorTimer(void)
{
    QueueDueDoorTimer();
    if (QueuedDoorDpc != NULL) {
        PKDPC dpc = QueuedDoorDpc;
        KIRQL irql;

        QueuedDoorDpc = NULL;
        KeRaiseIrql(DISPATCH_LEVEL, &irql);
        dpc->Run(dpc, dpc->Context, NULL, NULL);
        KeLowerIrql(irql);
    }
}

static NTSTATUS KeDelayExecutionThread(int mode, BOOLEAN alertable,
                                        LARGE_INTEGER *due)
{
    (void)mode;
    (void)alertable;
    ClockMs += due->Milliseconds;
    RunDoorTimer();
    return STATUS_SUCCESS;
}

static void hcdDoorConnection(PHCD_CONTROLLER hc, ULONG parent, ULONG location,
                              HCD_DOOR_CONN *c, PUCHAR buf, ULONG len, ULONG flags)
{
    (void)hc;
    (void)parent;
    (void)location;
    (void)flags;
    memset(c, 0, sizeof(*c));
    c->Status = HCD_CONN_CONNECTED;
    if (buf != NULL) {
        c->ConfigTotal = c->ConfigBytes = len < 32 ? len : 32;
        memset(buf, 0x5A, c->ConfigBytes);
    } else {
        memset(c->DeviceDesc, 0x5A, sizeof(c->DeviceDesc));
    }
}

static NTSTATUS DoorComplete(PIRP Irp, NTSTATUS Status, ULONG_PTR Info)
{
    Irp->Status = Status;
    Irp->Information = Info;
    return Status;
}

static void hcdDoorFinish(PIRP Irp, NTSTATUS Status, ULONG_PTR Info)
{
    PHCD_USB_DEVICE dev = (PHCD_USB_DEVICE)Irp->Tail.Overlay.DriverContext[0];

    CHECK_EQ(XhciCore.Hc.Locked, 0, "complete outside the controller lock");
    Irp->Completions++;
    (void)DoorComplete(Irp, Status, Info);
    if (Irp->Tail.Overlay.DriverContext[1] != NULL) {
        CHECK(dev->Refs > 0 && DoorIo > 0, "completion owns both references");
        dev->Refs--;
        if (--DoorIo == 0) {
            DoorIoDone = 1;
        }
    }
}

static void CheckSetup(const RDCU_U8 *setup, ULONG len)
{
    CHECK_EQ(setup[0], 0x80, "device-to-host standard device request");
    CHECK_EQ(setup[1], 6, "GET_DESCRIPTOR");
    CHECK_EQ(setup[2], 1, "descriptor index");
    CHECK_EQ(setup[3], 2, "configuration descriptor");
    CHECK_EQ(setup[4] | (setup[5] << 8), 0x0409, "wIndex");
    CHECK_EQ(setup[6] | (setup[7] << 8), len, "wLength matches submitted bytes");
    CHECK_EQ(len, Requested, "full requested length sent");
    Submitted++;
}

void *RdcuSvcDmaAlloc(RDCU_HOST *host, RDCU_SIZE size, RDCU_SIZE align,
                     RDCU_SIZE boundary, RDCU_DEVADDR *pa)
{
    size_t *block;

    CHECK_EQ(XhciCore.Hc.Locked, 0, "allocate outside the controller lock");
    DmaAttempts++;
    CHECK_EQ(size, Requested, "request-sized DMA");
    CHECK_EQ(align, RDCU_PAGE_SIZE, "page-aligned DMA");
    CHECK_EQ(boundary, host == (RDCU_HOST *)&Xhci ? 0x80000000UL : 0UL, "DMA boundary");
    if (FailDma) {
        return NULL;
    }
    block = (size_t *)malloc(sizeof(*block) + size);
    if (block == NULL) {
        return NULL;
    }
    *block = size;
    *pa = AllocatedAddress = host == (RDCU_HOST *)&Xhci ? 0x1F000 : 0x10000;
    DmaLive++;
    return block + 1;
}

void RdcuSvcDmaFree(RDCU_HOST *host, void *buf, RDCU_SIZE size)
{
    size_t *block = (size_t *)buf;
    ULONG i;

    if (Pending != NULL && Pending->Buffer == buf) {
        CHECK(0, "live DMA retained until callback");
        return;
    }
    for (i = 0; i < CancelledCount; i++) {
        if (Cancelled[i]->Buffer == buf) {
            CHECK(0, "cancelled DMA retained until callback or release");
            return;
        }
    }
    CHECK(buf != NULL, "release only allocated DMA");
    CHECK_EQ(XhciCore.Hc.Locked, 0, "free outside the controller lock");
    if (buf == NULL || (host == (RDCU_HOST *)&Xhci ? Xhci.DmaKept : host->DmaKept)) {
        return;
    }
    CHECK_EQ(size, block[-1], "free the full DMA allocation");
    DmaLive--;
    free(block - 1);
}

void RdcuSvcEventInit(RDCU_HOST *host, RDCU_EVENT *event, RDCU_U32 kind)
{
    (void)host;
    (void)event;
    CHECK_EQ(kind, RDCU_EVENT_NOTIFICATION, "completion event kind");
}

void RdcuSvcEventSet(RDCU_HOST *host, RDCU_EVENT *event)
{
    if (host == (RDCU_HOST *)&Xhci) {
        CHECK_EQ(XhciCore.Hc.Locked, 1, "callback publishes completion under the controller lock");
    }
    SignalledEvent = event;
}

static void CompleteHub(RDCU_XFER *x, RDCU_STATUS status, ULONG reply)
{
    ULONG actual = (reply < x->Length) ? reply : (ULONG)x->Length;

    x->Status = status;
    x->Actual = actual;
    if (x->Buffer != NULL) {
        memset(x->Buffer, 0x5A, actual);
    }
    x->Complete(x);
}

static void CompleteCancelled(ULONG index, RDCU_STATUS status)
{
    RDCU_XFER *x = Cancelled[index];

    Cancelled[index] = Cancelled[--CancelledCount];
    CompleteHub(x, status, 0);
}

RDCU_U32 RdcuSvcEventWait(RDCU_HOST *host, RDCU_EVENT *event, RDCU_U32 ms)
{
    RDCU_XFER *x = Pending;

    LastWaitMs = ms;
    CHECK_EQ(ms, WaitMs, "hub door deadline");
    CHECK(CurrentIrql == 0, "the door waits at PASSIVE");
    Waits++;
    CHECK(x != NULL, "wait only after submit accepts");
    SignalledEvent = NULL;
    if (CompleteCancelledWithLiveRead && CancelledCount != 0) {
        CompleteCancelled(0, LateStatus);
        CHECK(SignalledEvent != NULL && SignalledEvent != event,
              "late callback signals only its own event");
        CHECK(Pending == x, "late callback leaves the new transfer alone");
        CHECK(x->Status == RDCU_OK && x->Actual == 0,
              "late callback leaves the new transfer result alone");
        CHECK_EQ(DmaLive, 2, "callback leaves DMA freeing to PASSIVE code");
        CHECK_EQ(PoolLive, 2, "callback leaves pool freeing to PASSIVE code");
    }
    if (WaitResult == RDCU_WAIT_SIGNALLED && x != NULL) {
        Pending = NULL;
        if (host == (RDCU_HOST *)&Xhci && ReplyStatus == RDCU_E_STALL) {
            PHCD_USB_DEVICE dev = (PHCD_USB_DEVICE)x->Pipe;

            dev->Ep0Halted = 1;
        }
        CompleteHub(x, ReplyStatus, Reply);
        CHECK(SignalledEvent == event, "live callback signals its waiter");
    }
    CHECK(host == (RDCU_HOST *)&Xhci, "only xHCI waits for a door callback");
    CancelReason = XhciWaitReason;
    return WaitResult;
}

RDCU_U32 RdcuSvcWaitCancelled(RDCU_HOST *host)
{
    (void)host;
    return CancelReason;
}

RDCU_PIPE *RdcuDevPipe0(RDCU_DEV *dev)
{
    return NoPipe ? NULL : (RDCU_PIPE *)dev;
}

RDCU_STATUS RdcuXferSubmit(RDCU_PIPE *pipe, RDCU_XFER *x)
{
    CHECK(pipe != NULL && pipe == x->Pipe, "submit to the hub's EP0");
    CHECK_EQ(x->DevAddr, x->Length != 0 ? AllocatedAddress : 0,
             "program the DMA address");
    CHECK_EQ(x->Flags, RDCU_XFER_SHORT_OK, "short reply allowed");
    CHECK_EQ(x->Direction, RDCU_DIR_IN, "IN data stage");
    CheckSetup(x->Setup, (ULONG)x->Length);
    if (SubmitStatus == RDCU_OK) {
        CHECK(Pending == NULL, "only one live door request");
        Pending = x;
    } else if (SubmitCancelReason != RDCU_CANCEL_NONE) {
        CancelReason = SubmitCancelReason;
    }
    return SubmitStatus;
}

static RDCU_BOOL DeferPendingCompletion(void)
{
    CHECK(CancelledCount < sizeof(Cancelled) / sizeof(Cancelled[0]),
          "fixture has room for the cancellation");
    if (CancelledCount >= sizeof(Cancelled) / sizeof(Cancelled[0])) {
        return RDCU_FALSE;
    }
    Cancelled[CancelledCount++] = Pending;
    Pending = NULL;
    return RDCU_TRUE;
}

RDCU_BOOL RdcuXferCancelOne(RDCU_PIPE *pipe, RDCU_XFER *x)
{
    CHECK(x == Pending && pipe == x->Pipe, "cancel the timed-out transfer alone");
    Cancels++;
    return DeferPendingCompletion();
}

#include "door_desc_routes.h"

static UCHAR Buffer[65536 + XHCI_HUB_DR_REQUEST_BYTES];
static UCHAR Bounce[65536];

static void CheckReply(ULONG_PTR info, ULONG actual)
{
    CHECK_EQ(info, XHCI_HUB_DR_REQUEST_BYTES + actual, "information is header plus actual");
    CHECK_EQ(Buffer[XHCI_HUB_DR_REQUEST_BYTES + actual - 1], 0x5A, "last received byte");
    CHECK_EQ(Buffer[XHCI_HUB_DR_REQUEST_BYTES + actual], 0xC7, "following byte preserved");
}

/* Drive the worker separately from the core callback. */
static NTSTATUS RunSharedRead(RDCU_EHCI_DEV *dev, const RDCU_EHCI_DPLAN *plan, ULONG *actual)
{
    struct RdcuHost *host = dev->Host;
    IRP irp;
    DOOR_FWD job;
    NTSTATUS status;
    ULONG waits = Waits;

    *actual = 0;
    memset(&irp, 0, sizeof(irp));
    memset(&job, 0, sizeof(job));
    memset(Buffer, 0xC7, sizeof(Buffer));
    irp.AssociatedIrp.SystemBuffer = Buffer;
    irp.Status = STATUS_PENDING;
    job.Outer = &irp;
    job.Bounce = Bounce;
    job.Plan = *plan;
    job.Ctrl = host->Fdo;
    job.Fwd.Routine = 1;
    job.Fwd.Refs = 2;
    RdcuEhciDevs[0].Host = host;
    RdcuEhciDevs[0].Handle = dev->Handle;
    RdcuEhciDevs[0].Live = TRUE;
    RdcuEhciWorkerEvent = 0;

    status = DoorReadHubRequest(dev, &job);
    CHECK_EQ(Waits, waits, "shared submission never waits");
    if (status != STATUS_PENDING) {
        CHECK(host->DoorHubActive == NULL, "refusal leaves no active read");
        DoorHubAnswer(&job, status, 0);
        DoorDrop(&job);
    } else {
        CHECK(host->DoorHubActive != NULL && Pending != NULL, "accepted read awaits completion");
        ServiceHubRead(job.Ctrl);
        CHECK(irp.Status == STATUS_PENDING, "worker leaves an incomplete read pending");
        if (Pending != NULL && WaitResult == RDCU_WAIT_SIGNALLED) {
            RDCU_XFER *x = Pending;

            if (CompleteCancelledWithLiveRead && CancelledCount != 0) {
                CompleteCancelled(0, LateStatus);
                CHECK(Pending == x && x->Status == RDCU_OK && x->Actual == 0,
                      "late callback leaves the active transfer alone");
                CHECK_EQ(DmaLive, 2, "late callback leaves DMA freeing to the worker");
                CHECK_EQ(PoolLive, 2, "late callback leaves pool freeing to the worker");
                CHECK(irp.Status == STATUS_PENDING, "late callback does not answer the live door");
                CHECK(RdcuEhciWorkerEvent, "retired completion wakes the worker");
                RdcuEhciWorkerEvent = 0;
            }
            Pending = NULL;
            CompleteHub(x, ReplyStatus, Reply);
            CHECK(RdcuEhciWorkerEvent, "shared completion wakes the worker");
            CHECK(irp.Status == STATUS_PENDING, "callback leaves the answer to the worker");
        } else if (WaitResult == RDCU_WAIT_TIMED_OUT) {
            ClockMs += DOOR_FWD_TIMEOUT_MS;
        }
        CancelReason = SharedCancelReason;
        ServiceHubRead(job.Ctrl);
        if (Pending != NULL && CancelReason != RDCU_CANCEL_NONE) {
            /* The controller transition owns retirement after cancellation. */
            CHECK(DeferPendingCompletion(), "controller transition retains the pending transfer");
        }
    }
    CHECK(host->DoorHubActive == NULL, "worker releases the active slot");
    CHECK_EQ(job.Fwd.Refs, 0, "worker and outer request drop both references");
    CHECK(irp.Status != STATUS_PENDING, "worker answers the read");
    if (irp.Status == STATUS_SUCCESS) {
        *actual = (ULONG)irp.Information - RDCU_EHCI_DESC_REQ_BYTES;
        if (Reply != 0) {
            CheckReply(irp.Information, Reply);
        } else {
            CHECK_EQ(irp.Information, RDCU_EHCI_DESC_REQ_BYTES, "empty reply has only its header");
        }
    } else {
        CHECK_EQ(irp.Information, 0, "failed worker answer has zero information");
    }
    return irp.Status;
}

static void TestShared(ULONG max, ULONG len, ULONG reply, NTSTATUS expected)
{
    RDCU_EHCI_DEV dev;
    struct RdcuHost host;
    RDCU_EHCI_EXT ctrl;
    RDCU_EHCI_DPLAN plan;
    ULONG actual = 123;
    NTSTATUS status;

    memset(&host, 0, sizeof(host));
    host.Fdo = &ctrl;
    ctrl.Host = &host;
    ctrl.HcType = RDCU_EHCI_HC_EHCI;
    dev.Host = &host;
    dev.Handle = (RDCU_DEV *)&host;
    dev.MaxControl = max;
    plan.Port = 1;
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    plan.Length = len;
    Requested = len;
    Reply = reply;
    Submitted = 0;
    status = RunSharedRead(&dev, &plan, &actual);
    CHECK_EQ(status, expected, "shared-controller status");
    if (NT_SUCCESS(expected)) {
        CHECK_EQ(Submitted, 1, "one full shared-controller request");
        CHECK_EQ(actual, reply, "shared-controller actual");
    } else {
        CHECK_EQ(Submitted, 0, "oversize shared request never submitted");
        CHECK_EQ(actual, 0, "shared refusal returns no data");
    }
    CHECK_EQ(DmaLive, 0, "shared DMA retired");
    CHECK_EQ(PoolLive, 0, "shared transfer record retired");
}

static void TestAbandoned(ULONG hcType, RDCU_U32 wait, RDCU_U32 reason, NTSTATUS expected,
                          int complete, int kept)
{
    struct RdcuHost host;
    RDCU_EHCI_EXT ctrl;
    RDCU_EHCI_DEV dev;
    RDCU_EHCI_DPLAN plan;
    DOOR_HUB_READ *old;
    ULONG actual;

    memset(&host, 0, sizeof(host));
    dev.Host = &host;
    dev.Handle = (RDCU_DEV *)&host;
    dev.MaxControl = 65535;
    plan.Port = 1;
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    ctrl.Host = &host;
    ctrl.HcType = hcType;
    host.Fdo = &ctrl;
    plan.Length = Requested = 8192;
    WaitResult = wait;
    CancelReason = RDCU_CANCEL_NONE;
    SharedCancelReason = reason;
    Cancels = 0;
    if (wait == RDCU_WAIT_SIGNALLED) {
        int held = hcType == RDCU_EHCI_HC_EHCI;

        /* The word may change after the wait decides to return signalled. */
        ReplyStatus = RDCU_E_CANCELLED;
        Reply = 0;
        CHECK_EQ(RunSharedRead(&dev, &plan, &actual), expected,
                 "signalled cancellation status");
        CHECK_EQ(actual, 0, "no data from signalled cancellation");
        CHECK_EQ(Cancels, 0, "signalled completion needs no cancel request");
        CHECK_EQ(host.DoorHubRetiredCount, held, "only EHCI retires signalled cancellation");
        CHECK_EQ(DmaLive, held, "OHCI frees cancelled DMA after completion");
        CHECK_EQ(PoolLive, held, "OHCI frees the completed record");
        ServiceHubRead(&ctrl);
        CHECK_EQ(DmaLive, held, "worker preserves signalled EHCI cancelled DMA");
        CHECK_EQ(PoolLive, held, "worker preserves the signalled EHCI record");
        RdcuEhciDoorRelease(&host);
        CHECK(host.DoorHubRetired == NULL, "release clears signalled retired list");
        CHECK_EQ(host.DoorHubRetiredCount, 0, "release clears signalled retired count");
        CHECK_EQ(DmaLive, 0, "release frees signalled cancelled DMA");
        CHECK_EQ(PoolLive, 0, "release frees signalled cancelled record");
        ReplyStatus = RDCU_OK;
        CancelReason = SharedCancelReason = RDCU_CANCEL_NONE;
        return;
    }
    CHECK_EQ(RunSharedRead(&dev, &plan, &actual), expected, "abandoned wait");
    CHECK_EQ(actual, 0, "no abandoned data");
    CHECK_EQ(Cancels, reason == RDCU_CANCEL_NONE ? 1 : 0,
             "only the timeout requests cancellation through EP0");
    CHECK(CancelledCount != 0, "abandoned wait leaves an accepted transfer");
    old = CancelledCount != 0 ? (DOOR_HUB_READ *)Cancelled[0]->Context : NULL;
    CHECK(old != NULL && host.DoorHubRetired == old, "cancelled read is retired immediately");
    ServiceHubRead(&ctrl);
    CHECK_EQ(DmaLive, 1, "worker preserves DMA before callback");
    CHECK_EQ(PoolLive, 1, "worker preserves transfer record before callback");

    WaitResult = RDCU_WAIT_SIGNALLED;
    CancelReason = SharedCancelReason = RDCU_CANCEL_NONE;
    if (complete) {
        Reply = 19;
        CHECK_EQ(RunSharedRead(&dev, &plan, &actual), STATUS_SUCCESS,
                 "new door read completes while the cancelled transfer is pending");
        CHECK_EQ(actual, 19, "new door read returns its own data length");
        CHECK(CancelledCount != 0 && Cancelled[0]->Context == old && !old->Done,
              "old transfer still awaits callback after the new read");
        CHECK_EQ(DmaLive, 1, "new completion leaves the old DMA allocated");
        CHECK_EQ(PoolLive, 1, "new completion leaves the old transfer allocated");

        CompleteCancelledWithLiveRead = 1;
        Reply = 31;
        CHECK_EQ(RunSharedRead(&dev, &plan, &actual), STATUS_SUCCESS,
                 "live read completes after an unrelated late callback");
        CompleteCancelledWithLiveRead = 0;
        CHECK_EQ(actual, 31, "late callback does not replace the new reply");
        CHECK(CancelledCount == 0, "late callback ran during the live wait");
        ServiceHubRead(&ctrl);
        CHECK_EQ(DmaLive, hcType == RDCU_EHCI_HC_EHCI, "EHCI DMA waits for release");
        CHECK_EQ(PoolLive, hcType == RDCU_EHCI_HC_EHCI, "worker reaps only safe retired reads");
    }

    /* The fake core has ended its delivery before the host releases the list. */
    if (kept && CancelledCount != 0) {
        Cancelled[0]->Status = RDCU_E_KEPT;
    }
    CancelledCount = 0;
    RdcuEhciDoorRelease(&host);
    CHECK(host.DoorHubRetiredCount == 0 && host.DoorHubRetired == NULL, "release leaves no door reads");
    CHECK_EQ(DmaLive, kept, "release frees DMA that the core did not keep");
    CHECK_EQ(PoolLive, kept, "release frees records that the core did not keep");
    if (kept && old != NULL && PoolLive != 0) {
        /* Reclaim the fixture's synthetic kept transfer. */
        DoorHubFree(&host, old);
    }
}

static void TestSubmitError(int failDma, RDCU_STATUS submit, RDCU_U32 reason, NTSTATUS expected)
{
    struct RdcuHost host;
    RDCU_EHCI_DEV dev;
    RDCU_EHCI_DPLAN plan;
    RDCU_EHCI_EXT ctrl;
    ULONG actual = 123;

    memset(&host, 0, sizeof(host));
    dev.Host = &host;
    dev.Handle = (RDCU_DEV *)&host;
    dev.MaxControl = 65535;
    host.Fdo = &ctrl;
    ctrl.Host = &host;
    ctrl.HcType = RDCU_EHCI_HC_EHCI;
    plan.Port = 1;
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    plan.Length = Requested = 8192;
    FailDma = failDma;
    SubmitStatus = submit;
    CancelReason = reason;
    Submitted = Waits = DmaAttempts = 0;
    CHECK_EQ(RunSharedRead(&dev, &plan, &actual), expected, "error status");
    CHECK_EQ(actual, 0, "error returns no data");
    CHECK_EQ(Submitted, failDma ? 0 : 1, "submission only after DMA allocation");
    CHECK_EQ(Waits, 0, "no wait on allocation or submit failure");
    CHECK_EQ(DmaAttempts, 1, "one DMA attempt");
    CHECK_EQ(PoolLive, 0, "failed request releases its pool record");
    CHECK_EQ(DmaLive, 0, "failed request releases its DMA");
    CHECK(Pending == NULL, "failed request leaves no accepted transfer");
    FailDma = 0;
    SubmitStatus = RDCU_OK;
    CancelReason = RDCU_CANCEL_NONE;
}

static void XhciIrp(PIRP irp, PHCD_USB_DEVICE dev, ULONG len, ULONG outLen)
{
    memset(irp, 0, sizeof(*irp));
    memset(Buffer, 0xC7, sizeof(Buffer));
    memset(Buffer, 0, XHCI_HUB_DR_REQUEST_BYTES);
    Buffer[0] = 1;
    Buffer[6] = 1;
    Buffer[7] = 2;
    Buffer[8] = 9;
    Buffer[9] = 4;
    Buffer[10] = (UCHAR)len;
    Buffer[11] = (UCHAR)(len >> 8);
    Requested = len;
    Submitted = Pended = DmaAttempts = 0;
    DoorDevice = dev;
    irp->AssociatedIrp.SystemBuffer = Buffer;
    irp->Tail.Overlay.DriverContext[0] = dev;
    irp->Tail.Overlay.DriverContext[3] = (PVOID)(ULONG_PTR)ClockMs;
    irp->Stack.Parameters.DeviceIoControl.InputBufferLength = XHCI_HUB_DR_REQUEST_BYTES;
    irp->Stack.Parameters.DeviceIoControl.OutputBufferLength = outLen;
}

static void TestXhci(ULONG len, ULONG reply)
{
    HCD_USB_DEVICE dev;
    IRP irp;
    HCD_DOOR_NODE node;
    ULONG_PTR info = 0;
    ULONG i;

    memset(&dev, 0, sizeof(dev));
    node.Parent = 0;
    node.Io = &DoorIo;
    node.IoDone = &DoorIoDone;
    XhciIrp(&irp, &dev, len, sizeof(Buffer));
    Reply = reply;
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer, XHCI_HUB_DR_REQUEST_BYTES,
                               sizeof(Buffer), &info), STATUS_PENDING, "xHCI dispatch status");
    CHECK_EQ(Pended, 1, "valid live request pends");
    CHECK_EQ(info, 0, "dispatch returns no live descriptor bytes");
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(irp.Status, STATUS_SUCCESS, "xHCI worker status");
    CHECK_EQ(Submitted, 1, "one full xHCI request");
    CHECK_EQ(irp.Information, XHCI_HUB_DR_REQUEST_BYTES + reply, "xHCI information");
    for (i = 0; i < reply && Buffer[XHCI_HUB_DR_REQUEST_BYTES + i] == 0x5A; i++) {
    }
    CHECK_EQ(i, reply, "all reply bytes copied");
    CHECK_EQ(Buffer[XHCI_HUB_DR_REQUEST_BYTES + reply], 0xC7, "byte beyond reply preserved");
}

static void TestXhciAdmission(void)
{
    HCD_USB_DEVICE dev;
    IRP irp;
    HCD_DOOR_NODE node;
    XHCI_HUB_DESC_PLAN plan;
    ULONG_PTR info = 0;
    ULONG actual = 123;
    ULONG len = 65535;
    ULONG tooSmall = XHCI_HUB_DR_REQUEST_BYTES + len - 1;

    memset(&dev, 0, sizeof(dev));
    node.Parent = 0;
    node.Io = &DoorIo;
    node.IoDone = &DoorIoDone;
    XhciIrp(&irp, &dev, len, tooSmall);
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer, XHCI_HUB_DR_REQUEST_BYTES,
                               tooSmall, &info), STATUS_BUFFER_TOO_SMALL, "short output rejected");
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer, XHCI_HUB_DR_REQUEST_BYTES - 1,
                               sizeof(Buffer), &info), STATUS_BUFFER_TOO_SMALL, "short input rejected");
    Buffer[0] = 0;
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer, XHCI_HUB_DR_REQUEST_BYTES,
                               sizeof(Buffer), &info), STATUS_INVALID_PARAMETER, "invalid port rejected");
    Buffer[0] = 1;
    hcdDoorServeOne(&Xhci, &irp);
    CHECK_EQ(irp.Status, STATUS_BUFFER_TOO_SMALL, "worker rechecks output room");
    CHECK_EQ(irp.Information, 0, "short output returns no data");
    CHECK_EQ(info, 0, "refusal returns no data");

    /* One more than wLength can encode, at the internal transfer boundary. */
    memset(&plan, 0, sizeof(plan));
    plan.Length = Requested = 65536;
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    CHECK_EQ(hcdDoorReadDescriptor(&Xhci, (RDCU_DEV *)&dev, &plan, Bounce, &actual),
             STATUS_INVALID_PARAMETER, "reject beyond client EP0 limit");
    CHECK_EQ(actual, 0, "over-limit transfer returns no data");
    CHECK_EQ(Submitted, 0, "no rejected request submitted");
    CHECK_EQ(DmaAttempts, 0, "no DMA for rejected request");

    Buffer[6] = 0;
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer, XHCI_HUB_DR_REQUEST_BYTES,
                               sizeof(Buffer), &info), STATUS_SUCCESS, "cached configuration");
    CheckReply(info, 32);
    Buffer[7] = 1;
    memset(Buffer + XHCI_HUB_DR_REQUEST_BYTES, 0xC7, sizeof(Bounce));
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer, XHCI_HUB_DR_REQUEST_BYTES,
                               sizeof(Buffer), &info), STATUS_SUCCESS, "cached device descriptor");
    CheckReply(info, 18);
    CHECK_EQ(Pended, 0, "invalid requests and cached replies never pend");
}

static void TestXhciDeviceGone(void)
{
    HCD_USB_DEVICE dev;
    IRP irp;

    memset(&dev, 0, sizeof(dev));
    XhciIrp(&irp, &dev, 4096, sizeof(Buffer));
    ReplyStatus = RDCU_E_GONE;
    Reply = 0;
    hcdDoorServeOne(&Xhci, &irp);
    CHECK_EQ(Submitted, 1, "child removed after submit");
    CHECK_EQ(irp.Status, STATUS_DEVICE_NOT_CONNECTED, "child removal status");
    CHECK_EQ(irp.Information, 0, "child removal returns no data");
    CHECK_EQ(DmaLive, 0, "child removal completes ownership of DMA");
    CHECK_EQ(PoolLive, 0, "child removal completes ownership of the transfer");
    ReplyStatus = RDCU_OK;
}

static void TestXhciRefusal(int failPool, int failDma, int noDevice, int noPipe,
                            RDCU_STATUS submit, RDCU_U32 reason, NTSTATUS expected)
{
    HCD_USB_DEVICE dev;
    IRP irp;
    ULONG forwarded = Xhci.DoorForwarded, failed = Xhci.DoorForwardFailed;
    ULONG waits = Waits;

    memset(&dev, 0, sizeof(dev));
    XhciIrp(&irp, &dev, 8192, sizeof(Buffer));
    FailPool = failPool;
    FailDma = failDma;
    NoDevice = noDevice;
    NoPipe = noPipe;
    SubmitStatus = submit;
    SubmitCancelReason = reason;
    hcdDoorServeOne(&Xhci, &irp);
    CHECK_EQ(irp.Status, expected, "xHCI pre-wait failure status");
    CHECK_EQ(irp.Information, 0, "xHCI refusal returns no data");
    CHECK_EQ(Submitted, submit != RDCU_OK ? 1 : 0, "submit attempted only when prepared");
    CHECK_EQ(DmaAttempts, failPool || noDevice ? 0 : 1, "xHCI DMA attempts");
    CHECK_EQ(Waits, waits, "xHCI refusal never waits");
    CHECK_EQ(Xhci.DoorForwarded, forwarded, "xHCI refusal was never forwarded");
    CHECK_EQ(Xhci.DoorForwardFailed, failed, "xHCI refusal was never a forwarded failure");
    CHECK_EQ(Xhci.DoorReadRetiredCount, 0, "xHCI refusal never retires storage");
    CHECK_EQ(DmaLive, 0, "xHCI refusal leaves no DMA");
    CHECK_EQ(PoolLive, 0, "xHCI refusal leaves no record");
    FailPool = FailDma = NoDevice = NoPipe = 0;
    SubmitStatus = RDCU_OK;
    CancelReason = SubmitCancelReason = RDCU_CANCEL_NONE;
}

static void TestXhciSignalledCancel(RDCU_U32 reason, NTSTATUS expected)
{
    HCD_USB_DEVICE dev;
    IRP irp;
    ULONG forwarded = Xhci.DoorForwarded, failed = Xhci.DoorForwardFailed;
    ULONG cancels = Cancels;

    memset(&dev, 0, sizeof(dev));
    XhciIrp(&irp, &dev, 8192, sizeof(Buffer));
    ReplyStatus = RDCU_E_CANCELLED;
    XhciWaitReason = reason;
    hcdDoorServeOne(&Xhci, &irp);
    CHECK_EQ(irp.Status, expected, "xHCI signalled cancellation status");
    CHECK_EQ(irp.Information, 0, "xHCI signalled cancellation returns no data");
    CHECK_EQ(Cancels, cancels, "xHCI signalled cancellation needs no cancel call");
    CHECK_EQ(Xhci.DoorForwarded, forwarded + 1, "xHCI accepted read counted");
    CHECK_EQ(Xhci.DoorForwardFailed, failed + 1, "xHCI accepted failure counted");
    CHECK_EQ(Xhci.DoorReadRetiredCount, 0, "xHCI signalled cancellation leaves no retired read");
    CHECK_EQ(DmaLive, 0, "xHCI signalled cancellation frees DMA");
    CHECK_EQ(PoolLive, 0, "xHCI signalled cancellation frees the record");
    ReplyStatus = RDCU_OK;
    CancelReason = XhciWaitReason = RDCU_CANCEL_NONE;
}

static void QueueXhciIrp(PIRP irp)
{
    irp->Status = STATUS_PENDING;
    irp->CancelRoutine = hcdDoorCancel;
    InsertTailList(&Xhci.DoorIrps, &irp->Tail.Overlay.ListEntry);
}

static void TestXhciService(int sameDevice)
{
    HCD_USB_DEVICE firstDev, secondDev;
    PHCD_USB_DEVICE target = sameDevice ? &firstDev : &secondDev;
    IRP first, second;
    UCHAR secondBuffer[XHCI_HUB_DR_REQUEST_BYTES + 32];
    ULONG wakes = Wakes;
    ULONG waits = Waits;

    memset(&firstDev, 0, sizeof(firstDev));
    memset(&secondDev, 0, sizeof(secondDev));
    XhciIrp(&first, &firstDev, 32, sizeof(Buffer));
    XhciIrp(&second, target, 32, sizeof(secondBuffer));
    memcpy(secondBuffer, Buffer, sizeof(secondBuffer));
    second.AssociatedIrp.SystemBuffer = secondBuffer;
    QueueXhciIrp(&first);
    QueueXhciIrp(&second);
    ReplyStatus = RDCU_E_STALL;
    Reply = 0;
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(first.Status, STATUS_UNSUCCESSFUL, "first door read stalls");
    CHECK_EQ(firstDev.Ep0Halted, 1, "STALL leaves EP0 recovery to the worker");
    CHECK_EQ(Wakes, wakes + 1, "worker asks for another pass");
    CHECK_EQ(Submitted, 1, "one read in the pass with a STALL");
    CHECK_EQ(second.Status, STATUS_PENDING, "second read remains queued");

    target->Ep0Halted = 1;
    ReplyStatus = RDCU_OK;
    Reply = 16;
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(Submitted, 1, "halted EP0 defers submit");
    target->Ep0Halted = 0;
    target->Ep0Pipe.CancelPending = 1;
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(Submitted, 1, "pending selective cancel defers submit");
    target->Ep0Pipe.CancelPending = 0;
    target->Ep0Pipe.DrainPending = 1;
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(Submitted, 1, "pending drain defers submit");
    CHECK_EQ(Waits, waits + 1, "EP0 recovery never waits inside the door");
    CHECK_EQ(DmaAttempts, 1, "EP0 recovery never allocates a door buffer");
    CHECK_EQ(Wakes, wakes + 1, "blocked request waits for the worker poll");
    CHECK(second.CancelRoutine == hcdDoorCancel && second.Status == STATUS_PENDING,
          "deferred read stays cancellable");

    target->Ep0Pipe.DrainPending = 0;
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(Submitted, 2, "later pass submits after recovery");
    CHECK_EQ(second.Status, STATUS_SUCCESS, "deferred read completes");
    CHECK_EQ(second.Information, XHCI_HUB_DR_REQUEST_BYTES + 16, "second read length");
    CHECK(IsListEmpty(&Xhci.DoorIrps), "both reads left the queue");
}

static void TestXhciServiceBypass(void)
{
    HCD_USB_DEVICE recovering, ready;
    IRP first, second, other;

    memset(&recovering, 0, sizeof(recovering));
    memset(&ready, 0, sizeof(ready));
    recovering.Ep0Halted = 1;
    XhciIrp(&first, &recovering, 32, sizeof(Buffer));
    XhciIrp(&second, &recovering, 32, sizeof(Buffer));
    XhciIrp(&other, &ready, 32, sizeof(Buffer));
    QueueXhciIrp(&first);
    QueueXhciIrp(&second);
    QueueXhciIrp(&other);

    ReplyStatus = RDCU_OK;
    Reply = 16;
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(other.Status, STATUS_SUCCESS, "healthy device bypasses deferred reads");
    CHECK_EQ(Submitted, 1, "only the healthy device submits");
    CHECK(first.CancelRoutine == hcdDoorCancel && first.Status == STATUS_PENDING,
          "deferred head stays cancellable");
    CHECK(second.CancelRoutine == hcdDoorCancel && second.Status == STATUS_PENDING,
          "later read for the same device stays cancellable");

    recovering.Ep0Halted = 0;
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(first.Status, STATUS_SUCCESS, "older deferred read served first");
    CHECK_EQ(second.Status, STATUS_PENDING, "later read stays queued for next pass");
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(second.Status, STATUS_SUCCESS, "later deferred read completes");
    CHECK(IsListEmpty(&Xhci.DoorIrps), "bypass leaves no reads queued");
    HcdDoorService(&Xhci, 0);
}

static void TestXhciServiceRefuse(void)
{
    HCD_USB_DEVICE dev;
    IRP disabled, cleanup, frozen, suspended, gone;
    FILE_OBJECT file;

    memset(&dev, 0, sizeof(dev));
    dev.Ep0Halted = 1;
    XhciIrp(&disabled, &dev, 32, sizeof(Buffer));
    QueueXhciIrp(&disabled);
    HcdDoorService(&Xhci, 0);
    CHECK_EQ(disabled.Status, STATUS_DEVICE_NOT_READY, "disabled service refuses a deferred read");

    XhciIrp(&cleanup, &dev, 32, sizeof(Buffer));
    cleanup.Stack.FileObject = &file;
    QueueXhciIrp(&cleanup);
    hcdDoorRefuseOf(&Xhci, NULL, cleanup.Stack.FileObject, STATUS_CANCELLED);
    CHECK_EQ(cleanup.Status, STATUS_CANCELLED, "file cleanup refuses a deferred read");

    XhciIrp(&frozen, &dev, 32, sizeof(Buffer));
    dev.Frozen = 1;
    QueueXhciIrp(&frozen);
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(frozen.Status, STATUS_DEVICE_NOT_CONNECTED, "frozen device is refused before recovery");

    XhciIrp(&suspended, &dev, 32, sizeof(Buffer));
    dev.Frozen = 0;
    dev.Susp.State = 1;
    QueueXhciIrp(&suspended);
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(suspended.Status, STATUS_UNSUCCESSFUL, "suspended device is refused before recovery");

    XhciIrp(&gone, &dev, 32, sizeof(Buffer));
    dev.Susp.State = 0;
    dev.Gone = 1;
    QueueXhciIrp(&gone);
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(gone.Status, STATUS_DEVICE_NOT_CONNECTED, "gone device is refused before recovery");
    CHECK_EQ(Submitted, 0, "refusals never submit a read");
    CHECK(IsListEmpty(&Xhci.DoorIrps), "all refused reads left the queue");

    /* Detach any IRPs a failing case left queued before returning. */
    dev.Ep0Halted = 0;
    HcdDoorService(&Xhci, 0);
}

static void TestXhciServiceReap(int keep)
{
    HCD_USB_DEVICE dev;
    IRP irp;
    void *buffer = NULL;
    ULONG forwarded = Xhci.DoorForwarded;
    ULONG failed = Xhci.DoorForwardFailed;

    memset(&dev, 0, sizeof(dev));
    XhciIrp(&irp, &dev, 8192, sizeof(Buffer));
    WaitResult = RDCU_WAIT_TIMED_OUT;
    QueueXhciIrp(&irp);
    HcdDoorService(&Xhci, 1);
    CHECK_EQ(irp.Status, STATUS_CANCELLED, "xHCI service abandons timed-out wait");
    CHECK_EQ(CancelledCount, 1, "timed-out read awaits callback");
    CHECK_EQ(Xhci.DoorForwarded, forwarded + 1, "abandoned wait counts its accepted submit");
    CHECK_EQ(Xhci.DoorForwardFailed, failed + 1, "abandoned wait counts a failed forward");
    if (CancelledCount != 0) {
        Cancelled[0]->Status = RDCU_E_CANCELLED;
        HcdDoorService(&Xhci, 1);
        CHECK_EQ(Xhci.DoorReadRetiredCount, 1, "published status alone cannot release the slot");
        CHECK_EQ(DmaLive, 1, "published status alone cannot release DMA");
        CHECK_EQ(PoolLive, 1, "published status alone cannot release the record");
        buffer = Cancelled[0]->Buffer;
        Xhci.DmaKept = keep;
        CompleteCancelled(0, RDCU_E_CANCELLED);
    }
    CHECK_EQ(Xhci.DoorReadRetiredCount, 1, "callback leaves storage for worker");
    WaitResult = RDCU_WAIT_SIGNALLED;
    XhciIrp(&irp, &dev, 8192, sizeof(Buffer));
    QueueXhciIrp(&irp);
    HcdDoorService(&Xhci, 0);
    CHECK_EQ(irp.Status, STATUS_DEVICE_NOT_READY, "closed service refuses queued read");
    CHECK(IsListEmpty(&Xhci.DoorIrps), "closed service empties queue");
    CHECK_EQ(Submitted, 0, "closed service does not submit");
    CHECK_EQ(Xhci.DoorReadRetiredCount, 0, "closed service still reaps");
    CHECK_EQ(DmaLive, keep, "reap leaves the DMA pinned only when kept");
    CHECK_EQ(PoolLive, 0, "closed service reaps transfer record");
    CHECK(Xhci.DoorReadRetired == NULL, "reap removes the retired record");
    HcdDoorReadRelease(&Xhci);
    Xhci.DmaKept = 0;
    if (keep && buffer != NULL && DmaLive != 0) {
        /* Reclaim the fake allocator's pinned buffer after the test. */
        RdcuSvcDmaFree((RDCU_HOST *)&Xhci, buffer, 8192);
    }
}

static void TestXhciAbandoned(RDCU_U32 wait, RDCU_U32 reason, NTSTATUS expected,
                              int complete, RDCU_STATUS late, int kept)
{
    HCD_USB_DEVICE dev;
    IRP irp;
    HCD_DOOR_READ *old;

    memset(&dev, 0, sizeof(dev));
    XhciIrp(&irp, &dev, 8192, sizeof(Buffer));
    WaitResult = wait;
    XhciWaitReason = reason;
    Cancels = 0;
    hcdDoorServeOne(&Xhci, &irp);
    CHECK_EQ(irp.Status, expected, "xHCI abandoned wait status");
    CHECK_EQ(irp.Information, 0, "abandoned xHCI read returns no data");
    CHECK_EQ(Cancels, 1, "one selective cancel");
    old = Xhci.DoorReadRetired;
    CHECK(CancelledCount != 0 && old != NULL && Cancelled[0]->Context == old, "read retired immediately");
    hcdDoorReadReap(&Xhci);
    CHECK_EQ(DmaLive, 1, "xHCI DMA survives pending cancellation");
    CHECK_EQ(PoolLive, 1, "xHCI record survives pending cancellation");

    WaitResult = RDCU_WAIT_SIGNALLED;
    CancelReason = XhciWaitReason = RDCU_CANCEL_NONE;
    if (complete) {
        TestXhci(8192, 19);
        CHECK(CancelledCount != 0 && Cancelled[0]->Context == old, "new read leaves pending cancel alone");
        CompleteCancelledWithLiveRead = 1;
        LateStatus = late;
        TestXhci(8192, 31);
        CompleteCancelledWithLiveRead = 0;
        LateStatus = RDCU_E_CANCELLED;
        CHECK(CancelledCount == 0, "late xHCI callback ran");
        hcdDoorReadReap(&Xhci);
        CHECK_EQ(Xhci.DoorReadRetiredCount, 0, "late callback makes the xHCI slot reapable");
        CHECK_EQ(DmaLive, 0, "xHCI DMA reaped after late callback");
        CHECK_EQ(PoolLive, 0, "xHCI record reaped after late callback");
    }
    if (kept && CancelledCount != 0) {
        Cancelled[0]->Status = RDCU_E_KEPT;
    }
    CancelledCount = 0;
    HcdDoorReadRelease(&Xhci);
    CHECK(Xhci.DoorReadRetiredCount == 0 && Xhci.DoorReadRetired == NULL, "xHCI release clears lists");
    CHECK_EQ(DmaLive, kept, "xHCI release frees DMA unless kept");
    CHECK_EQ(PoolLive, kept, "xHCI release frees records unless kept");
    if (kept && old != NULL && PoolLive != 0) {
        hcdDoorReadFree(old);
    }
}

static void TestEhciCancelledRelease(int proven)
{
    struct RdcuHost host;
    RDCU_EHCI_EXT ctrl;
    RDCU_EHCI_DEV dev;
    RDCU_EHCI_DPLAN plan;
    void *buffer;
    ULONG actual;

    memset(&host, 0, sizeof(host));
    host.Fdo = &ctrl;
    ctrl.Host = &host;
    ctrl.HcType = RDCU_EHCI_HC_EHCI;
    dev.Host = &host;
    dev.Handle = (RDCU_DEV *)&host;
    dev.MaxControl = 65535;
    plan.Port = 1;
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    plan.Length = Requested = 8192;
    WaitResult = RDCU_WAIT_TIMED_OUT;
    CHECK_EQ(RunSharedRead(&dev, &plan, &actual), STATUS_UNSUCCESSFUL,
             "EHCI timed-out read is cancelled");
    CHECK_EQ(CancelledCount, 1, "EHCI cancel awaits its callback");
    if (CancelledCount == 0) {
        RdcuEhciDoorRelease(&host);
        WaitResult = RDCU_WAIT_SIGNALLED;
        return;
    }
    buffer = Cancelled[0]->Buffer;

    /* QhKeep can produce the same callback as a proven unlink without
       telling the host to keep DMA. Only release supplies halt proof here. */
    CompleteCancelled(0, RDCU_E_CANCELLED);
    ServiceHubRead(&ctrl);
    CHECK_EQ(host.DoorHubRetiredCount, 1, "EHCI callback without unlink proof keeps the slot");
    CHECK_EQ(DmaLive, 1, "EHCI callback without unlink proof keeps DMA");
    CHECK_EQ(PoolLive, 1, "EHCI callback without unlink proof keeps the record");

    host.DmaKept = !proven;
    RdcuEhciDoorRelease(&host);
    CHECK_EQ(host.DoorHubRetiredCount, 0, "EHCI release clears the slot");
    CHECK_EQ(PoolLive, 0, "EHCI release frees the record after its callback");
    CHECK_EQ(DmaLive, !proven, "EHCI release keeps DMA if halt is unproven");
    if (DmaLive != 0) {
        /* Reclaim a buffer that the fixture's controller cannot reach. */
        host.DmaKept = 0;
        RdcuSvcDmaFree(&host, buffer, plan.Length);
    }
    WaitResult = RDCU_WAIT_SIGNALLED;
}

static void TestRetiredLimit(int xhci)
{
    struct RdcuHost host;
    RDCU_EHCI_EXT ctrl;
    RDCU_EHCI_DEV dev;
    RDCU_EHCI_DPLAN plan;
    HCD_USB_DEVICE xhciDev;
    IRP irp;
    ULONG actual, i;
    NTSTATUS status;
    NTSTATUS timeout = xhci ? STATUS_CANCELLED : STATUS_UNSUCCESSFUL;

    memset(&host, 0, sizeof(host));
    memset(&xhciDev, 0, sizeof(xhciDev));
    host.Fdo = &ctrl;
    ctrl.Host = &host;
    ctrl.HcType = RDCU_EHCI_HC_EHCI;
    dev.Host = &host;
    dev.Handle = (RDCU_DEV *)&host;
    dev.MaxControl = 65535;
    plan.Port = 1;
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    plan.Length = Requested = 8192;
    if (xhci) {
        XhciIrp(&irp, &xhciDev, plan.Length, sizeof(Buffer));
    }
    WaitResult = RDCU_WAIT_TIMED_OUT;
    CancelReason = XhciWaitReason = RDCU_CANCEL_NONE;
    Submitted = DmaAttempts = 0;

    for (i = 0; i < 6; i++) {
        if (i == 5 && CancelledCount >= 2) {
            if (xhci) {
                /* A cancelled callback behind pending reads can be reaped. */
                CompleteCancelled(0, RDCU_E_CANCELLED);
                hcdDoorReadReap(&Xhci);
                CHECK_EQ(Xhci.DoorReadRetiredCount, 3, "one xHCI read reaped");
                CHECK_EQ(DmaLive, 3, "xHCI reap frees only completed DMA");
                CHECK_EQ(PoolLive, 3, "xHCI reap frees only completed records");
                while (CancelledCount != 0) {
                    CompleteCancelled(0, RDCU_E_CANCELLED);
                }
                hcdDoorReadReap(&Xhci);
                CHECK_EQ(Xhci.DoorReadRetiredCount, 0, "all four xHCI slots recovered");
                CHECK_EQ(DmaLive, 0, "all four xHCI DMA buffers reaped");
                CHECK_EQ(PoolLive, 0, "all four xHCI records reaped");
                WaitResult = RDCU_WAIT_SIGNALLED;
                ReplyStatus = RDCU_OK;
                Reply = 19;
            } else {
                /* An older successful completion can be freed behind a hold. */
                CompleteCancelled(CancelledCount - 1, RDCU_E_CANCELLED);
                CompleteCancelled(0, RDCU_OK);
                ServiceHubRead(&ctrl);
                CHECK_EQ(host.DoorHubRetiredCount, 3, "one EHCI read reaped");
                CHECK(host.DoorHubRetired != NULL && host.DoorHubRetired->Done &&
                      host.DoorHubRetired->Xfer.Status == RDCU_E_CANCELLED,
                      "EHCI reap preserves the held head");
                CHECK_EQ(DmaLive, 3, "EHCI reap frees only the eligible DMA");
                CHECK_EQ(PoolLive, 3, "EHCI reap frees only the eligible record");
            }
        }
        if (xhci) {
            if (i == 4) {
                xhciDev.Ep0Halted = 1;
                QueueXhciIrp(&irp);
                HcdDoorService(&Xhci, 1);
                CHECK_EQ(irp.Status, STATUS_DEVICE_NOT_READY,
                         "at the cap a serving take refuses even while EP0 is halted");
                CHECK(IsListEmpty(&Xhci.DoorIrps), "cap refusal leaves no queued read");
                xhciDev.Ep0Halted = 0;
                if (irp.Status == STATUS_PENDING) {
                    hcdDoorRefuse(&Xhci, NULL, STATUS_CANCELLED);
                }
            } else {
                hcdDoorServeOne(&Xhci, &irp);
            }
            status = irp.Status;
            actual = (ULONG)irp.Information;
        } else {
            status = RunSharedRead(&dev, &plan, &actual);
        }
        if (xhci && i == 5) {
            CHECK_EQ(status, STATUS_SUCCESS, "xHCI fifth read admitted without release");
            CHECK_EQ(actual, XHCI_HUB_DR_REQUEST_BYTES + 19, "xHCI fifth read returns data");
        } else {
            CHECK_EQ(status, i == 4 ? STATUS_DEVICE_NOT_READY : timeout,
                     "four timeouts, cap refusal, then admission after reap");
            CHECK_EQ(actual, 0, "no data from a timeout or cap refusal");
        }
        CHECK_EQ(Submitted, i < 4 ? i + 1 : i, "cap refusal never submits");
        CHECK_EQ(DmaAttempts, Submitted, "cap refusal never allocates DMA");
        if (i == 4) {
            CHECK_EQ(CancelledCount, 4, "four callbacks still owed at the cap");
            CHECK_EQ(xhci ? Xhci.DoorReadRetiredCount : host.DoorHubRetiredCount,
                     4, "each read without a callback holds its slot");
            CHECK_EQ(DmaLive, 4, "each read without a callback holds its DMA");
            CHECK_EQ(PoolLive, 4, "each read without a callback holds its record");
        }
    }

    CHECK_EQ(DmaLive, xhci ? 0 : 4, "DMA still live before release");
    CHECK_EQ(PoolLive, xhci ? 0 : 4, "records still live before release");
    while (CancelledCount != 0) {
        CompleteCancelled(0, RDCU_E_CANCELLED);
    }
    if (xhci) {
        HcdDoorReadRelease(&Xhci);
        CHECK(Xhci.DoorReadRetired == NULL, "release clears xHCI list");
        CHECK_EQ(Xhci.DoorReadRetiredCount, 0, "release clears xHCI count");
    } else {
        RdcuEhciDoorRelease(&host);
        CHECK(host.DoorHubRetired == NULL, "release clears EHCI list");
        CHECK_EQ(host.DoorHubRetiredCount, 0, "release clears EHCI count");
    }
    CHECK_EQ(DmaLive, 0, "release frees all retired DMA");
    CHECK_EQ(PoolLive, 0, "release frees all retired records");
    WaitResult = RDCU_WAIT_SIGNALLED;
}

/* A service pass must own the power gate. A long pass can keep the
 * gate held without reaching the descriptor service. */
static void TryXhciDoorPass(void)
{
    if (!Xhci.PowerGateHeld) {
        Xhci.PowerGateHeld = 1;
        HcdDoorService(&Xhci, 1);
        Xhci.PowerGateHeld = 0;
    }
}

static void TestXhciDeadline(int winner, ULONG start)
{
    HCD_USB_DEVICE dev;
    HCD_DOOR_NODE node;
    IRP irp;
    TEST_CANCEL cancel = NULL;
    NTSTATUS answer = STATUS_DEVICE_BUSY;
    ULONG_PTR info = 0;

    HcdDoorQueueClose(&Xhci);
    HcdDoorQueueOpen(&Xhci);
    ClockMs = start;
    Xhci.PowerGateHeld = 1;
    memset(&dev, 0, sizeof(dev));
    node.Parent = 0;
    node.Io = &DoorIo;
    node.IoDone = &DoorIoDone;
    DoorIoDone = 0;
    XhciIrp(&irp, &dev, 32, sizeof(Buffer));
    Reply = 19;
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer,
                              XHCI_HUB_DR_REQUEST_BYTES, sizeof(Buffer), &info),
             STATUS_PENDING, "live descriptor queued");
    ClockMs += winner == 3 ? 400 : 499;
    TryXhciDoorPass();
    RunDoorTimer();
    CHECK_EQ(irp.Completions, 0, "queued descriptor keeps its grace");
    CHECK_EQ(Submitted, 0, "busy power gate prevents service");
    if (winner == 1) {
        /* Cancel owns the routine while waiting to acquire the queue lock. */
        cancel = irp.CancelRoutine;
        irp.CancelRoutine = NULL;
        irp.Cancel = TRUE;
        answer = STATUS_CANCELLED;
    } else if (winner == 2) {
        hcdDoorRefuse(&Xhci, &dev, STATUS_DEVICE_NOT_CONNECTED);
        answer = STATUS_DEVICE_NOT_CONNECTED;
    } else if (winner == 3) {
        Xhci.PowerGateHeld = 0;
        TryXhciDoorPass();
        CHECK_EQ(LastWaitMs, 5000, "service at 400 ms gets the full transfer wait");
        answer = STATUS_SUCCESS;
    }
    ClockMs = start + 500;
    if (winner == 4) {
        /* The timer is due but its DPC has not run yet. */
        Xhci.PowerGateHeld = 0;
        TryXhciDoorPass();
        CHECK_EQ(irp.Completions, 1, "a late take expires the request before submit");
    }
    if (winner == 0) {
        CHECK(Xhci.PowerGateHeld, "power gate remains held when the timer expires");
    }
    RunDoorTimer();
    Xhci.PowerGateHeld = 0;
    if (cancel != NULL) {
        CHECK_EQ(irp.Completions, 0, "timer cannot take the IRP owned by cancel");
        IoAcquireCancelSpinLock(&irp.CancelIrql);
        cancel(NULL, &irp);
    }
    CHECK_EQ(irp.Status, answer, "door deadline gives the winning status at 500 ms");
    CHECK_EQ(irp.Completions, 1, "door deadline completes exactly once");
    CHECK_EQ(Submitted, winner == 3, "only the free controller submits");
    CHECK_EQ(irp.Information, winner == 3 ? XHCI_HUB_DR_REQUEST_BYTES + Reply : 0,
             "only a served descriptor returns data");
    hcdDoorRefuse(&Xhci, NULL, STATUS_DEVICE_NOT_READY);
    TryXhciDoorPass();
    CHECK_EQ(irp.Completions, 1, "flush and serve cannot retake a completed IRP");
    CHECK_EQ(dev.Refs, 0, "winner releases the device reference");
    CHECK_EQ(DoorIo, 0, "winner releases the I/O count");
    CHECK(DoorIoDone, "winner signals the I/O drain");
    CHECK(IsListEmpty(&Xhci.DoorIrps), "winning request unlinked");
    HcdDoorQueueClose(&Xhci);
    CHECK(!Xhci.DoorTimerActive && !Xhci.DoorTimer.Dpc, "close drains the deadline");
}

/* Both pending IRPs have their own descriptor buffer and enqueue time. */
static void TestXhciDeadlineRearm(void)
{
    HCD_USB_DEVICE dev;
    HCD_DOOR_NODE node;
    IRP first, second;
    UCHAR firstBuffer[sizeof(Buffer)];
    ULONG_PTR info = 0;

    HcdDoorQueueOpen(&Xhci);
    ClockMs = 1000;
    memset(&dev, 0, sizeof(dev));
    node.Parent = 0;
    node.Io = &DoorIo;
    node.IoDone = &DoorIoDone;
    DoorIoDone = 0;
    XhciIrp(&first, &dev, 32, sizeof(firstBuffer));
    memcpy(firstBuffer, Buffer, sizeof(firstBuffer));
    first.AssociatedIrp.SystemBuffer = firstBuffer;
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &first, firstBuffer,
                              XHCI_HUB_DR_REQUEST_BYTES, sizeof(firstBuffer), &info),
             STATUS_PENDING, "first descriptor queued");
    ClockMs = 1200;
    XhciIrp(&second, &dev, 32, sizeof(Buffer));
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &second, Buffer,
                              XHCI_HUB_DR_REQUEST_BYTES, sizeof(Buffer), &info),
             STATUS_PENDING, "later descriptor queued");

    ClockMs = 1500;
    RunDoorTimer();
    CHECK_EQ(first.Completions, 1, "first request expires at its deadline");
    CHECK_EQ(first.Status, STATUS_DEVICE_BUSY, "first deadline returns busy");
    CHECK_EQ(second.Completions, 0, "later request stays pending");
    CHECK(Xhci.DoorTimerActive && Xhci.DoorTimer.Dpc != NULL,
          "DPC re-arms the timer for the later request");
    CHECK_EQ(Xhci.DoorTimer.When, 1700, "timer uses the later request's deadline");
    ClockMs = 1699;
    RunDoorTimer();
    CHECK_EQ(second.Completions, 0, "later request keeps its full grace");
    ClockMs = 1700;
    RunDoorTimer();
    CHECK_EQ(second.Completions, 1, "later request expires at its deadline");
    CHECK_EQ(second.Status, STATUS_DEVICE_BUSY, "later deadline returns busy");
    CHECK_EQ(first.Completions, 1, "re-armed DPC never completes the first request again");
    CHECK(!Xhci.DoorTimerActive && !Xhci.DoorTimer.Dpc, "empty queue leaves timer idle");
    CHECK_EQ(dev.Refs, 0, "both deadlines release their device references");
    CHECK_EQ(DoorIo, 0, "both deadlines release their I/O counts");
    CHECK(DoorIoDone, "both deadlines drain I/O");
    HcdDoorQueueClose(&Xhci);
}

static void TestXhciCloseQueuedDpc(void)
{
    HCD_USB_DEVICE dev;
    HCD_DOOR_NODE node;
    IRP irp;
    ULONG_PTR info = 0;

    HcdDoorQueueOpen(&Xhci);
    ClockMs = 1000;
    memset(&dev, 0, sizeof(dev));
    node.Parent = 0;
    node.Io = &DoorIo;
    node.IoDone = &DoorIoDone;
    DoorIoDone = 0;
    XhciIrp(&irp, &dev, 32, sizeof(Buffer));
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer,
                              XHCI_HUB_DR_REQUEST_BYTES, sizeof(Buffer), &info),
             STATUS_PENDING, "descriptor queued before close");
    ClockMs = 1500;
    QueueDueDoorTimer();
    CHECK(Xhci.DoorTimerActive && !Xhci.DoorTimer.Dpc && QueuedDoorDpc,
          "timer has expired and its DPC is already queued");

    HcdDoorQueueClose(&Xhci);
    CHECK_EQ(ClockMs, 1501, "close waits for the queued DPC");
    CHECK(!QueuedDoorDpc && !Xhci.DoorTimerActive && !Xhci.DoorTimer.Dpc,
          "close drains the queued DPC and leaves the timer idle");
    CHECK_EQ(irp.Completions, 1, "close and queued DPC complete the request once");
    CHECK_EQ(irp.Status, STATUS_DEVICE_NOT_READY, "close supplies the refusal status");
    CHECK_EQ(dev.Refs, 0, "close releases the device reference");
    CHECK_EQ(DoorIo, 0, "close releases the I/O count");
    CHECK(DoorIoDone && IsListEmpty(&Xhci.DoorIrps), "close drains the queue and I/O");
}

int main(void)
{
    /* OHCI and EHCI report a 65,535-byte client EP0 limit. */
    TestShared(65535, 8192, 8192, STATUS_SUCCESS);
    TestShared(65535, 65472, 65472, STATUS_SUCCESS);
    TestShared(65535, 65473, 0, STATUS_INVALID_PARAMETER);
    TestShared(65535, 8192, 19, STATUS_SUCCESS);
    /* UHCI at eight-byte EP0 MPS and at the 4 KiB transfer cap. */
    TestShared(2048, 2048, 2048, STATUS_SUCCESS);
    TestShared(2048, 2049, 0, STATUS_INVALID_PARAMETER);
    TestShared(4096, 4096, 4096, STATUS_SUCCESS);
    TestShared(4096, 4097, 0, STATUS_INVALID_PARAMETER);
    TestShared(0, 1, 0, STATUS_INVALID_PARAMETER);
    TestSubmitError(1, RDCU_OK, RDCU_CANCEL_NONE, STATUS_INSUFFICIENT_RESOURCES);
    TestSubmitError(0, RDCU_E_REFUSED, RDCU_CANCEL_NONE, STATUS_UNSUCCESSFUL);
    TestSubmitError(0, RDCU_E_REFUSED, RDCU_CANCEL_GONE, STATUS_DEVICE_NOT_CONNECTED);
    TestSubmitError(0, RDCU_E_BUSY, RDCU_CANCEL_GONE, STATUS_DEVICE_NOT_CONNECTED);
    TestAbandoned(RDCU_EHCI_HC_OHCI, RDCU_WAIT_TIMED_OUT, RDCU_CANCEL_NONE,
                  STATUS_UNSUCCESSFUL, 1, 0);
    TestAbandoned(RDCU_EHCI_HC_EHCI, RDCU_WAIT_TIMED_OUT, RDCU_CANCEL_NONE,
                  STATUS_UNSUCCESSFUL, 1, 0);
    TestAbandoned(RDCU_EHCI_HC_EHCI, RDCU_WAIT_CANCELLED, RDCU_CANCEL_GONE,
                  STATUS_DEVICE_NOT_CONNECTED, 0, 0);
    TestAbandoned(RDCU_EHCI_HC_EHCI, RDCU_WAIT_CANCELLED, RDCU_CANCEL_STOPPING,
                  STATUS_DEVICE_NOT_READY, 0, 1);
    TestAbandoned(RDCU_EHCI_HC_EHCI, RDCU_WAIT_SIGNALLED, RDCU_CANCEL_NONE,
                  STATUS_UNSUCCESSFUL, 0, 0);
    TestAbandoned(RDCU_EHCI_HC_EHCI, RDCU_WAIT_SIGNALLED, RDCU_CANCEL_GONE,
                  STATUS_DEVICE_NOT_CONNECTED, 0, 0);
    TestAbandoned(RDCU_EHCI_HC_OHCI, RDCU_WAIT_SIGNALLED, RDCU_CANCEL_NONE,
                  STATUS_UNSUCCESSFUL, 0, 0);
    TestAbandoned(RDCU_EHCI_HC_OHCI, RDCU_WAIT_SIGNALLED, RDCU_CANCEL_GONE,
                  STATUS_DEVICE_NOT_CONNECTED, 0, 0);
    TestEhciCancelledRelease(1);
    TestEhciCancelledRelease(0);
    TestRetiredLimit(0);
    Xhci.Core = &XhciCore;
    HcdDoorQueueInit(&Xhci);
    HcdDoorQueueOpen(&Xhci);
    WaitMs = 5000;
    TestXhci(4096, 4096);
    TestXhci(4097, 4097);
    TestXhci(8192, 8192);
    TestXhci(65535, 65535);
    TestXhci(4096, 19);
    TestXhci(0, 0);
    TestXhciAdmission();
    TestXhciDeviceGone();
    TestXhciRefusal(1, 0, 0, 0, RDCU_OK, RDCU_CANCEL_NONE, STATUS_INSUFFICIENT_RESOURCES);
    TestXhciRefusal(0, 1, 0, 0, RDCU_OK, RDCU_CANCEL_NONE, STATUS_INSUFFICIENT_RESOURCES);
    TestXhciRefusal(0, 0, 1, 0, RDCU_OK, RDCU_CANCEL_NONE, STATUS_DEVICE_NOT_CONNECTED);
    TestXhciRefusal(0, 0, 0, 1, RDCU_OK, RDCU_CANCEL_NONE, STATUS_DEVICE_NOT_CONNECTED);
    TestXhciRefusal(0, 0, 0, 0, RDCU_E_REFUSED, RDCU_CANCEL_NONE, STATUS_CANCELLED);
    TestXhciRefusal(0, 0, 0, 0, RDCU_E_BUSY, RDCU_CANCEL_GONE, STATUS_DEVICE_NOT_CONNECTED);
    TestXhciSignalledCancel(RDCU_CANCEL_NONE, STATUS_CANCELLED);
    TestXhciSignalledCancel(RDCU_CANCEL_GONE, STATUS_DEVICE_NOT_CONNECTED);
    TestXhciService(1);
    TestXhciService(0);
    TestXhciServiceBypass();
    TestXhciServiceRefuse();
    TestXhciServiceReap(0);
    TestXhciServiceReap(1);
    TestXhciAbandoned(RDCU_WAIT_TIMED_OUT, RDCU_CANCEL_NONE, STATUS_CANCELLED,
                      1, RDCU_E_CANCELLED, 0);
    TestXhciAbandoned(RDCU_WAIT_TIMED_OUT, RDCU_CANCEL_NONE, STATUS_CANCELLED,
                      1, RDCU_OK, 0);
    TestXhciAbandoned(RDCU_WAIT_CANCELLED, RDCU_CANCEL_STOPPING, STATUS_CANCELLED,
                      0, RDCU_OK, 1);
    TestXhciAbandoned(RDCU_WAIT_CANCELLED, RDCU_CANCEL_GONE, STATUS_DEVICE_NOT_CONNECTED,
                      0, RDCU_OK, 0);
    TestRetiredLimit(1);
    CHECK_EQ(DmaLive, 0, "all releasable DMA freed");
    CHECK_EQ(PoolLive, 0, "all releasable records freed");
    TestXhciDeadline(0, 1000);
    TestXhciDeadline(0, 0xFFFFFF00UL);
    TestXhciDeadline(1, 1000);
    TestXhciDeadline(2, 1000);
    TestXhciDeadline(3, 1000);
    TestXhciDeadline(4, 1000);
    TestXhciDeadlineRearm();
    TestXhciCloseQueuedDpc();
    printf("test_door_desc: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
