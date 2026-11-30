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
typedef PVOID PFILE_OBJECT;
typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink, *Blink;
} LIST_ENTRY, *PLIST_ENTRY;
#define CONTAINING_RECORD(p, type, member) ((type *)((char *)(p) - offsetof(type, member)))
#define TRUE 1
#define NT_SUCCESS(s) ((NTSTATUS)(s) >= 0)
#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_BUFFER_TOO_SMALL ((NTSTATUS)0xC0000023UL)
#define STATUS_INVALID_PARAMETER ((NTSTATUS)0xC000000DUL)
#define STATUS_DEVICE_NOT_CONNECTED ((NTSTATUS)0xC000009DUL)
#define STATUS_DEVICE_NOT_READY ((NTSTATUS)0xC00000A3UL)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AUL)
#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001UL)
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
    struct _DOOR_HUB_READ *DoorHubRetired;
    int DmaKept;
};
typedef struct {
    struct RdcuHost *Host;
    RDCU_DEV *Handle;
    ULONG MaxControl;
} RDCU_EHCI_DEV;

typedef struct {
    struct { struct { ULONG InputBufferLength, OutputBufferLength; } DeviceIoControl; } Parameters;
    PFILE_OBJECT FileObject;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
typedef struct {
    struct { PVOID SystemBuffer; } AssociatedIrp;
    struct { struct { PVOID DriverContext[4]; LIST_ENTRY ListEntry; } Overlay; } Tail;
    IO_STACK_LOCATION Stack;
    PVOID CancelRoutine;
    NTSTATUS Status;
    ULONG_PTR Information;
} IRP, *PIRP;

typedef struct {
    PIRP Outer;
    PUCHAR Bounce;
    RDCU_EHCI_DPLAN Plan;
} DOOR_FWD;

typedef struct {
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
typedef struct {
    TEST_XHCI_CORE *Core;
    LIST_ENTRY DoorIrps;
    ULONG DoorReadRetiredCount;
    struct _HCD_DOOR_READ *DoorReadRetired;
    int DmaKept;
    ULONG DoorForwarded, DoorForwardFailed;
} HCD_CONTROLLER, *PHCD_CONTROLLER;

typedef struct {
    ULONG Parent;
} HCD_DOOR_NODE;
typedef struct {
    ULONG Status, ConfigTotal, ConfigBytes, SpeedClass;
    UCHAR DeviceDesc[18];
} HCD_DOOR_CONN;

#define HCD_CONN_CONNECTED 1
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
static int CompleteCancelledInWait;
static HCD_CONTROLLER Xhci;
static RDCU_U32 SharedSignalReason, XhciWaitReason;
static RDCU_STATUS LateStatus = RDCU_E_CANCELLED;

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

static PVOID IoSetCancelRoutine(PIRP irp, PVOID routine)
{
    PVOID old = irp->CancelRoutine;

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

static NTSTATUS hcdDoorPend(PHCD_CONTROLLER hc, const HCD_DOOR_NODE *node, ULONG location, PIRP irp)
{
    (void)hc;
    (void)node;
    (void)location;
    (void)irp;
    Pended++;
    return STATUS_PENDING;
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
    (void)DoorComplete(Irp, Status, Info);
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

    CHECK_EQ(ms, 5000, "hub door deadline");
    Waits++;
    CHECK(x != NULL, "wait only after submit accepts");
    SignalledEvent = NULL;
    if (CompleteCancelledInWait && CancelledCount != 0) {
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
    if (host == (RDCU_HOST *)&Xhci) {
        CancelReason = XhciWaitReason;
    } else if (WaitResult == RDCU_WAIT_SIGNALLED) {
        CancelReason = SharedSignalReason;
    }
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

RDCU_BOOL RdcuXferCancelOne(RDCU_PIPE *pipe, RDCU_XFER *x)
{
    CHECK(x == Pending && pipe == x->Pipe, "cancel the timed-out transfer alone");
    CHECK(CancelledCount < sizeof(Cancelled) / sizeof(Cancelled[0]),
          "fixture has room for the cancellation");
    if (CancelledCount >= sizeof(Cancelled) / sizeof(Cancelled[0])) {
        return RDCU_FALSE;
    }
    Cancelled[CancelledCount++] = Pending;
    Pending = NULL;
    Cancels++;
    return RDCU_TRUE;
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

static void TestShared(ULONG max, ULONG len, ULONG reply, NTSTATUS expected)
{
    RDCU_EHCI_DEV dev;
    struct RdcuHost host;
    DOOR_FWD ctx;
    IRP irp;
    ULONG actual = 123;
    NTSTATUS status;

    memset(&host, 0, sizeof(host));
    memset(Buffer, 0xC7, sizeof(Buffer));
    irp.AssociatedIrp.SystemBuffer = Buffer;
    dev.Host = &host;
    dev.Handle = (RDCU_DEV *)&host;
    dev.MaxControl = max;
    ctx.Outer = &irp;
    ctx.Bounce = Bounce;
    ctx.Plan.Port = 1;
    ctx.Plan.Value = 0x0201;
    ctx.Plan.Index = 0x0409;
    ctx.Plan.Length = len;
    Requested = len;
    Reply = reply;
    Submitted = 0;
    status = DoorReadHubRequest(&dev, &ctx.Plan, ctx.Bounce, &actual);
    DoorAnswer(&ctx, status, actual);
    CHECK_EQ(irp.Status, expected, "shared-controller status");
    if (NT_SUCCESS(expected)) {
        CHECK_EQ(Submitted, 1, "one full shared-controller request");
        CHECK_EQ(actual, reply, "shared-controller actual");
        CheckReply(irp.Information, reply);
    } else {
        CHECK_EQ(Submitted, 0, "oversize shared request never submitted");
        CHECK_EQ(irp.Information, 0, "shared refusal has zero information");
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
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    ctrl.Host = &host;
    ctrl.HcType = hcType;
    host.Fdo = &ctrl;
    plan.Length = Requested = 8192;
    WaitResult = wait;
    CancelReason = reason;
    Cancels = 0;
    if (wait == RDCU_WAIT_SIGNALLED) {
        int held = hcType == RDCU_EHCI_HC_EHCI;

        /* The word may change after the wait decides to return signalled. */
        CancelReason = RDCU_CANCEL_NONE;
        SharedSignalReason = reason;
        ReplyStatus = RDCU_E_CANCELLED;
        Reply = 0;
        CHECK_EQ(DoorReadHubRequest(&dev, &plan, Bounce, &actual), expected,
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
        CancelReason = SharedSignalReason = RDCU_CANCEL_NONE;
        return;
    }
    CHECK_EQ(DoorReadHubRequest(&dev, &plan, Bounce, &actual), expected, "abandoned wait");
    CHECK_EQ(actual, 0, "no abandoned data");
    CHECK_EQ(Cancels, 1, "abandoned wait requests cancellation once");
    CHECK(CancelledCount != 0, "abandoned wait leaves an accepted transfer");
    old = CancelledCount != 0 ? (DOOR_HUB_READ *)Cancelled[0]->Context : NULL;
    CHECK(old != NULL && host.DoorHubRetired == old, "cancelled read is retired immediately");
    ServiceHubRead(&ctrl);
    CHECK_EQ(DmaLive, 1, "worker preserves DMA before callback");
    CHECK_EQ(PoolLive, 1, "worker preserves transfer record before callback");

    WaitResult = RDCU_WAIT_SIGNALLED;
    CancelReason = RDCU_CANCEL_NONE;
    if (complete) {
        Reply = 19;
        CHECK_EQ(DoorReadHubRequest(&dev, &plan, Bounce, &actual), STATUS_SUCCESS,
                 "new door read completes while the cancelled transfer is pending");
        CHECK_EQ(actual, 19, "new door read returns its own data length");
        CHECK(CancelledCount != 0 && Cancelled[0]->Context == old && !old->Done,
              "old transfer still awaits callback after the new read");
        CHECK_EQ(DmaLive, 1, "new completion leaves the old DMA allocated");
        CHECK_EQ(PoolLive, 1, "new completion leaves the old transfer allocated");

        CompleteCancelledInWait = 1;
        Reply = 31;
        CHECK_EQ(DoorReadHubRequest(&dev, &plan, Bounce, &actual), STATUS_SUCCESS,
                 "live read completes after an unrelated late callback");
        CompleteCancelledInWait = 0;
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
    ULONG actual = 123;

    memset(&host, 0, sizeof(host));
    dev.Host = &host;
    dev.Handle = (RDCU_DEV *)&host;
    dev.MaxControl = 65535;
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    plan.Length = Requested = 8192;
    FailDma = failDma;
    SubmitStatus = submit;
    CancelReason = reason;
    Submitted = Waits = DmaAttempts = 0;
    CHECK_EQ(DoorReadHubRequest(&dev, &plan, Bounce, &actual), expected, "error status");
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
    irp->AssociatedIrp.SystemBuffer = Buffer;
    irp->Tail.Overlay.DriverContext[0] = dev;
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
    XhciIrp(&irp, &dev, len, sizeof(Buffer));
    Reply = reply;
    CHECK_EQ(hcdDoorDescriptor(&Xhci, &node, &irp, Buffer, XHCI_HUB_DR_REQUEST_BYTES,
                               sizeof(Buffer), &info), STATUS_PENDING, "xHCI dispatch status");
    CHECK_EQ(Pended, 1, "valid live request pends");
    CHECK_EQ(info, 0, "dispatch returns no live descriptor bytes");
    hcdDoorServeOne(&Xhci, &irp);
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
    irp->CancelRoutine = irp;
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
    CHECK(second.CancelRoutine == &second && second.Status == STATUS_PENDING,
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
    CHECK(first.CancelRoutine == &first && first.Status == STATUS_PENDING,
          "deferred head stays cancellable");
    CHECK(second.CancelRoutine == &second && second.Status == STATUS_PENDING,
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

    memset(&dev, 0, sizeof(dev));
    dev.Ep0Halted = 1;
    XhciIrp(&disabled, &dev, 32, sizeof(Buffer));
    QueueXhciIrp(&disabled);
    HcdDoorService(&Xhci, 0);
    CHECK_EQ(disabled.Status, STATUS_DEVICE_NOT_READY, "disabled service refuses a deferred read");

    XhciIrp(&cleanup, &dev, 32, sizeof(Buffer));
    cleanup.Stack.FileObject = (PFILE_OBJECT)&cleanup;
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
        CompleteCancelledInWait = 1;
        LateStatus = late;
        TestXhci(8192, 31);
        CompleteCancelledInWait = 0;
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
    plan.Value = 0x0201;
    plan.Index = 0x0409;
    plan.Length = Requested = 8192;
    WaitResult = RDCU_WAIT_TIMED_OUT;
    CHECK_EQ(DoorReadHubRequest(&dev, &plan, Bounce, &actual), STATUS_UNSUCCESSFUL,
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
            status = DoorReadHubRequest(&dev, &plan, Bounce, &actual);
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
                  STATUS_UNSUCCESSFUL, 0, 1);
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
    InitializeListHead(&Xhci.DoorIrps);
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
    printf("test_door_desc: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
