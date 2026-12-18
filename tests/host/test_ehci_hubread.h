/*
 * Forwarded hub reads driven through the production door service with
 * modelled core transfers, door counts, and cancel-lock ownership.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stddef.h>

typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink, *Blink;
} LIST_ENTRY, *PLIST_ENTRY;

typedef unsigned char *PUCHAR;
typedef void *PFILE_OBJECT;

typedef struct _HUB_READ_FDO {
    struct RdcuHost *Host;
    int DoorLock;
    RDCU_EHCI_GATE Gate;
    LIST_ENTRY DoorFwd;
    BOOLEAN Suspended;
    ULONG HcType, HubDescState;
    RDCU_EHCI_HUBDESC HubDesc;
} *PRDCU_EHCI_EXT;

struct RdcuHost {
    struct _DOOR_HUB_READ *DoorHubActive, *DoorHubRetired;
    unsigned int DoorHubRetiredCount;
    PRDCU_EHCI_EXT Fdo;
    struct _CASE_EXT *PowerFdo;
    volatile LONG WorkOwed;
    ULONG WorkAt, WorkPeriodMs;
    void *Window;
    ULONG WindowLen;
    RDCU_SETTING Settings[RDCU_SET_COUNT];
    volatile LONG InDeferred;
    unsigned int State;
    RDCU_CTL *Ctl;
    LONG Cancel;
    BOOLEAN DmaKept;
};

typedef struct {
    struct RdcuHost *Host;
    RDCU_DEV *Handle;
    ULONG Gen, MaxControl, HubPorts;
    BOOLEAN Live;
} RDCU_EHCI_DEV;

typedef struct {
    LIST_ENTRY Link;
    PIRP Outer, Inner;
    PRDCU_EHCI_EXT Ctrl, Recv;
    PFILE_OBJECT File;
    RDCU_EHCI_FWD Fwd;
    RDCU_EHCI_DPLAN Plan;
    PUCHAR Bounce;
    ULONG Kind, Seen, Deadline, DevIndex, DevGen;
} DOOR_FWD;

#define STATUS_PENDING 0x103L
#define STATUS_UNSUCCESSFUL ((NTSTATUS)RDCU_EHCI_ST_UNSUCCESSFUL)
#define STATUS_INVALID_PARAMETER ((NTSTATUS)RDCU_EHCI_ST_INVALID_PARAMETER)
#define STATUS_CANCELLED ((NTSTATUS)RDCU_EHCI_ST_CANCELLED)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)RDCU_EHCI_ST_NO_RESOURCES)
#define STATUS_DEVICE_NOT_READY ((NTSTATUS)RDCU_EHCI_ST_NOT_READY)
#define STATUS_DEVICE_NOT_CONNECTED ((NTSTATUS)RDCU_EHCI_ST_NOT_CONNECTED)
#define NT_SUCCESS(s) ((s) >= 0)
#define CONTAINING_RECORD(ptr, type, field) ((type *)((char *)(ptr) - offsetof(type, field)))
#define NonPagedPool 0
#define IO_NO_INCREMENT 0
#define RDCU_EHCI_TAG 0
#define RDCU_EHCI_DEV_MAX 1
#define RDCU_EHCI_HS_RUNNING 1
#define USB_OK 0
#define USB_ERR_NODEV (-1)
#define LOG_INFO 0
#define RtlZeroMemory(p, n) memset(p, 0, n)
#define ExAllocatePoolWithTag(pool, n, tag) malloc(n)
#define UsbLog(level, text, index, result) ((void)(result))

static RDCU_EHCI_DEV RdcuEhciDevs[RDCU_EHCI_DEV_MAX];
static struct _HUB_READ_FDO HubCtrl, HubRecv, HubOther;
static struct RdcuHost HubHost;
static DOOR_FWD HubJob;
static unsigned char HubBounce[4];
static RDCU_XFER *HubPending;
static RDCU_STATUS HubSubmitStatus;
static int HubInline, HubTtHeld, HubCancelLock, RdcuEhciWorkerEvent;
static unsigned int HubSubmits, HubCancels, HubDmaLive, HubAnswers, HubDrops;
static ULONG HubReceived;
static NTSTATUS HubStatus;

static void HubLock(int *lock, KIRQL *irql)
{
    CHECK(!*lock, "hub door spin lock acquired once");
    *lock = 1;
    *irql = 0;
}

static void HubUnlock(int *lock, KIRQL irql)
{
    CHECK(*lock && irql == 0, "hub door spin lock released");
    *lock = 0;
}

static void IoAcquireCancelSpinLock(KIRQL *irql)
{
    HubLock(&HubCancelLock, irql);
}

static void IoReleaseCancelSpinLock(KIRQL irql)
{
    HubUnlock(&HubCancelLock, irql);
}

static int KeSetEvent(int *event, int increment, int wait)
{
    (void)increment;
    (void)wait;
    *event = 1;
    return 0;
}

static ULONG OsTimeMs(void)
{
    return EventMs;
}

static void DoorLeave(PRDCU_EHCI_EXT ext)
{
    CHECK(ext->Gate.Count != 0, "one existing door count released");
    (void)RdcuEhciGateLeave(&ext->Gate);
}

static void DoorDrop(DOOR_FWD *job)
{
    if (RdcuEhciFwdDrop(&job->Fwd)) {
        job->Link.Blink->Flink = job->Link.Flink;
        job->Link.Flink->Blink = job->Link.Blink;
        DoorLeave(job->Recv);
        DoorLeave(job->Ctrl);
        HubDrops++;
    }
}

static BOOLEAN DoorTakeOuter(DOOR_FWD *job)
{
    CHECK(HubCancelLock, "outer ownership decided under the cancel lock");
    return (BOOLEAN)RdcuEhciFwdTakeOuter(&job->Fwd);
}

static NTSTATUS DoorComplete(PIRP irp, NTSTATUS status, ULONG info)
{
    CHECK(!HubCancelLock && irp == &HubJob, "the owned outer request is answered unlocked");
    HubAnswers++;
    HubStatus = status;
    HubReceived = info;
    return status;
}

static void DoorAnswer(DOOR_FWD *job, NTSTATUS status, ULONG actual)
{
    (void)DoorComplete(job->Outer, status, actual);
}

static int IoCancelIrp(PIRP irp)
{
    (void)irp;
    CHECK(0, "hub reads do not use inner IRP cancellation");
    return 0;
}

static NTSTATUS DoorDescLength(ULONG len, ULONG max)
{
    return len <= max ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

static int DoorReadHubDesc(RDCU_EHCI_DEV *dev, PUCHAR buf, ULONG *actual)
{
    (void)dev;
    (void)buf;
    (void)actual;
    return USB_ERR_NODEV;
}

void *RdcuSvcDmaAlloc(RDCU_HOST *host, RDCU_SIZE size, RDCU_SIZE align,
                      RDCU_SIZE boundary, RDCU_DEVADDR *addr)
{
    CHECK(host == &HubHost && align == RDCU_PAGE_SIZE && boundary == 0, "one contiguous DMA buffer");
    *addr = 0x1000;
    HubDmaLive++;
    return malloc(size);
}

void RdcuSvcDmaFree(RDCU_HOST *host, void *buffer, RDCU_SIZE size)
{
    CHECK(host == &HubHost && HubDmaLive != 0 && buffer != NULL && size == sizeof(HubBounce),
          "the transfer's DMA can be given back once");
    HubDmaLive--;
    free(buffer);
}

RDCU_PIPE *RdcuDevPipe0(RDCU_DEV *dev)
{
    return (RDCU_PIPE *)dev;
}

static void complete_hub_transfer(RDCU_STATUS status)
{
    RDCU_XFER *x = HubPending;

    CHECK(x != NULL && HubDmaLive == 1 && !HubTtHeld,
          "the callback can still reach the transfer and its DMA");
    if (x == NULL)
        return;
    HubPending = NULL;
    x->Status = status;
    if (status == RDCU_OK) {
        memset(x->Buffer, 0x5A, x->Length);
        x->Actual = x->Length;
    }
    x->Complete(x);
}

RDCU_STATUS RdcuXferSubmit(RDCU_PIPE *pipe, RDCU_XFER *xfer)
{
    CHECK(pipe == xfer->Pipe && !HubCancelLock, "submit uses the current client EP0 pipe");
    HubSubmits++;
    if (HubSubmitStatus != RDCU_OK)
        return HubSubmitStatus;
    HubPending = xfer;
    if (HubInline)
        complete_hub_transfer(RDCU_OK);
    return RDCU_OK;
}

RDCU_BOOL RdcuXferCancelOne(RDCU_PIPE *pipe, RDCU_XFER *xfer)
{
    CHECK(xfer == HubPending && pipe == xfer->Pipe && !HubCancelLock,
          "only a current pending transfer is cancelled, unlocked");
    HubCancels++;
    return RDCU_TRUE;
}

#define KeAcquireSpinLock HubLock
#define KeReleaseSpinLock HubUnlock
#include "test_ehci_hubread.inc"
#undef KeAcquireSpinLock
#undef KeReleaseSpinLock

#define RDCU_EHCI_HS_STOPPED 2
#define RDCU_EHCI_HS_RELEASED 3
#define USB_ERR_IO RDCU_EHCI_R_IO
#define USB_ERR_BUSY RDCU_EHCI_R_BUSY
#define USB_ERR_DMAKEPT RDCU_EHCI_R_DMAKEPT

static int HubStopStep;

static void HubIntDisconnect(PRDCU_EHCI_EXT fdo)
{
    CHECK(fdo == &HubCtrl && HubStopStep == 0, "disconnect is step 4, before close");
    HubStopStep++;
}

void RdcuCtlClose(RDCU_CTL *ctl)
{
    CHECK(ctl == HubHost.Ctl && HubStopStep == 1, "close follows interrupt rundown");
    HubStopStep++;
}

void RdcuCtlRelease(RDCU_CTL *ctl)
{
    CHECK(ctl == HubHost.Ctl && HubHost.DoorHubActive == NULL &&
          HubCtrl.Gate.Count == 0 && HubRecv.Gate.Count == 0,
          "read and counts end before the core release");
    complete_hub_transfer(RDCU_E_CANCELLED);
}

static LONG InterlockedExchange(volatile LONG *value, LONG next)
{
    LONG old = *value;
    *value = next;
    return old;
}

typedef LONG *PLONG;
#define IntDisconnect HubIntDisconnect
#include "test_ehci_release.inc"
#undef IntDisconnect

static void reset_hub_read(void)
{
    memset(&HubHost, 0, sizeof(HubHost));
    memset(&HubCtrl, 0, sizeof(HubCtrl));
    memset(&HubRecv, 0, sizeof(HubRecv));
    memset(&HubJob, 0, sizeof(HubJob));
    memset(HubBounce, 0, sizeof(HubBounce));
    HubCtrl.Host = &HubHost;
    HubHost.Fdo = &HubCtrl;
    HubHost.State = RDCU_EHCI_HS_RUNNING;
    HubCtrl.HcType = RDCU_EHCI_HC_EHCI;
    RdcuEhciDevs[0].Host = &HubHost;
    RdcuEhciDevs[0].Handle = (RDCU_DEV *)&HubRecv;
    RdcuEhciDevs[0].Gen = 3;
    RdcuEhciDevs[0].MaxControl = sizeof(HubBounce);
    RdcuEhciDevs[0].Live = TRUE;
    RdcuEhciGateOpen(&HubCtrl.Gate);
    RdcuEhciGateOpen(&HubRecv.Gate);
    (void)RdcuEhciGateEnter(&HubCtrl.Gate);
    (void)RdcuEhciGateEnter(&HubRecv.Gate);
    HubJob.Ctrl = &HubCtrl;
    HubJob.Recv = &HubRecv;
    HubJob.File = &HubRecv;
    HubJob.Outer = &HubJob;
    HubJob.Plan.Length = sizeof(HubBounce);
    HubJob.Bounce = HubBounce;
    HubJob.Kind = DOOR_K_HUB;
    HubJob.DevGen = 3;
    RdcuEhciFwdInit(&HubJob.Fwd);
    RdcuEhciFwdSubmitting(&HubJob.Fwd);
    (void)RdcuEhciFwdSubmitDone(&HubJob.Fwd);
    (void)RdcuEhciFwdDrop(&HubJob.Fwd);   /* builder's reference */
    HubCtrl.DoorFwd.Flink = HubCtrl.DoorFwd.Blink = &HubJob.Link;
    HubJob.Link.Flink = HubJob.Link.Blink = &HubCtrl.DoorFwd;
    EventMs = 100;
    EventCancel = RDCU_CANCEL_NONE;
    HubSubmitStatus = RDCU_OK;
    HubInline = HubTtHeld = RdcuEhciWorkerEvent = 0;
    HubSubmits = HubCancels = HubAnswers = HubDrops = 0;
    HubStatus = STATUS_PENDING;
    HubReceived = 0;
    CHECK(HubPending == NULL && HubDmaLive == 0, "the preceding read finished retirement");
}

static void check_hub_answer(NTSTATUS status)
{
    CHECK(HubAnswers == 1 && HubStatus == status, "the expected outer result is published exactly once");
    CHECK(HubDrops == 1 && HubCtrl.Gate.Count == 0 && HubRecv.Gate.Count == 0,
          "both context door counts are released exactly once");
    CHECK(HubHost.DoorHubActive == NULL, "the finished job no longer occupies the active slot");
}

static void test_hub_read(void)
{
    reset_hub_read();
    HubTtHeld = 1; /* A split error reported just after this pass's Clear TT. */
    RdcuEhciDoorService(&HubCtrl);
    CHECK(EventMs == 100 && HubSubmits == 1 && HubAnswers == 0 && HubPending != NULL,
          "the pass returns promptly with the held read still outstanding");
    EventMs += 10;
    RdcuEhciDoorService(&HubCtrl);
    CHECK(HubAnswers == 0 && HubSubmits == 1, "a pass with TT still held neither ends nor resubmits the read");
    if (HubPending != NULL) {
        HubTtHeld = 0;           /* The next eligible WorkAll clears the TT. */
        complete_hub_transfer(RDCU_OK);
    }
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_SUCCESS);
    CHECK(HubReceived == sizeof(HubBounce) && HubBounce[0] == 0x5A && HubDmaLive == 0,
          "the next completed pass returns data and retires the DMA");

    reset_hub_read();
    HubSubmitStatus = RDCU_E_REFUSED;
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_UNSUCCESSFUL);
    CHECK(HubDmaLive == 0 && HubCancels == 0, "refusal retires unused DMA directly");

    reset_hub_read();
    HubInline = 1;
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_SUCCESS);
    CHECK(HubDmaLive == 0 && HubReceived == sizeof(HubBounce), "inline completion retires after submit returns");

    reset_hub_read();
    (void)RdcuEhciGateClose(&HubRecv.Gate);
    RdcuEhciDoorService(&HubCtrl);
    CHECK(HubSubmits == 0 && HubAnswers == 1 && HubStatus == STATUS_DEVICE_NOT_CONNECTED,
          "a closed receiver cannot start a queued read even if the controller door is open");
    if (HubPending != NULL) {   /* Give the old body its callback and retire it. */
        complete_hub_transfer(RDCU_OK);
        RdcuEhciDoorService(&HubCtrl);
    }
    CHECK(HubDrops == 1 && HubRecv.Gate.Count == 0, "the closed receiver's queued reference is returned");

    reset_hub_read();
    EventMs = 0xFFFFFF00UL;
    RdcuEhciDoorService(&HubCtrl);
    EventMs += DOOR_FWD_TIMEOUT_MS;
    complete_hub_transfer(RDCU_OK);
    EventMs++;
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_SUCCESS);

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    EventMs += DOOR_FWD_TIMEOUT_MS + 1;
    complete_hub_transfer(RDCU_OK);
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_UNSUCCESSFUL);
    CHECK(HubReceived == 0, "late data is discarded when the deadline wins");

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    EventMs += DOOR_FWD_TIMEOUT_MS;
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_UNSUCCESSFUL);
    CHECK(HubDmaLive == 1 && HubCancels == 1, "a pending deadline retires without freeing the DMA");
    complete_hub_transfer(RDCU_E_CANCELLED);
    RdcuEhciDoorService(&HubCtrl);
    CHECK(HubDmaLive == 1 && HubHost.DoorHubRetiredCount == 1,
          "EHCI cancellation can follow an unproven unlink");
    RdcuEhciDoorRelease(&HubHost);
    CHECK(HubDmaLive == 0 && HubHost.DoorHubRetiredCount == 0, "release gives the retired DMA to the halt-aware allocator");

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    complete_hub_transfer(RDCU_OK);
    RdcuEhciFwdCancelRoutine(&HubJob.Fwd);   /* the I/O manager gave cancel ownership */
    (void)DoorComplete(HubJob.Outer, STATUS_CANCELLED, 0);
    DoorDrop(&HubJob);
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_CANCELLED);
    CHECK(HubDmaLive == 0 && HubReceived == 0, "completion never overwrites a cancelled outer result");

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    DoorWalk(&HubCtrl, DOOR_SEEN_CLEANUP, &HubRecv, HubJob.File, STATUS_CANCELLED);
    CHECK(HubAnswers == 1 && HubPending != NULL, "cleanup answers without waiting for the callback");
    (void)RdcuEhciGateClose(&HubCtrl.Gate);
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_CANCELLED);
    CHECK(HubCancels == 1 && HubDmaLive == 1, "closed admission still permits retirement");
    complete_hub_transfer(RDCU_OK);
    RdcuEhciDoorService(&HubCtrl);
    CHECK(HubDmaLive == 0 && HubAnswers == 1, "a late callback after cleanup has only its read record");

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    RdcuEhciDoorEndHubRead(&HubCtrl, &HubOther, STATUS_DEVICE_NOT_CONNECTED, TRUE);
    CHECK(HubAnswers == 0 && HubPending != NULL, "removing another receiver leaves the read");
    DoorWalk(&HubCtrl, DOOR_SEEN_HUBREMOVE, &HubRecv, NULL, STATUS_DEVICE_NOT_CONNECTED);
    RdcuEhciDoorEndHubRead(&HubCtrl, &HubRecv, STATUS_DEVICE_NOT_CONNECTED, TRUE);
    check_hub_answer(STATUS_DEVICE_NOT_CONNECTED);
    CHECK(HubDmaLive == 1 && HubCancels == 1, "hub removal drains without waiting for the callback");
    complete_hub_transfer(RDCU_OK);
    RdcuEhciDoorRelease(&HubHost);

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    (void)RdcuEhciGateClose(&HubCtrl.Gate);
    DoorWalk(&HubCtrl, DOOR_SEEN_REMOVE, NULL, NULL, STATUS_DEVICE_NOT_CONNECTED);
    RdcuEhciDoorEndHubRead(&HubCtrl, NULL, STATUS_DEVICE_NOT_CONNECTED, FALSE);
    check_hub_answer(STATUS_DEVICE_NOT_CONNECTED);
    CHECK(HubDmaLive == 1 && HubCancels == 0, "controller removal leaves unlink and DMA to core retirement");
    complete_hub_transfer(RDCU_OK);
    RdcuEhciDoorRelease(&HubHost);

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    HubStopStep = 0;
    HcClose(&HubCtrl);
    CHECK_EQ(HubStopStep, 2, "interrupt rundown and close both finished");
    HubHost.State = RDCU_EHCI_HS_STOPPED;
    CHECK(HcRelease(&HubCtrl) == USB_OK && HubHost.State == RDCU_EHCI_HS_RELEASED,
          "release finishes a stopped host even with an active read");
    check_hub_answer(STATUS_DEVICE_NOT_CONNECTED);
    CHECK(HubDmaLive == 0 && HubCancels == 0 && HubHost.DoorHubRetiredCount == 0,
          "release frees retired DMA after the callback and issues no unlink");
    if (HubHost.DoorHubActive != NULL) {
        RdcuEhciDoorEndHubRead(&HubCtrl, NULL, STATUS_DEVICE_NOT_CONNECTED, FALSE);
        RdcuEhciDoorRelease(&HubHost);
    }

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    RdcuEhciDoorEndHubRead(&HubCtrl, NULL, STATUS_DEVICE_NOT_READY, FALSE);
    check_hub_answer(STATUS_DEVICE_NOT_READY);
    CHECK(HubPending != NULL && HubDmaLive == 1, "unproven stop holds DMA without a callback");
    if (HubPending != NULL) {
        DOOR_HUB_READ *retained = HubHost.DoorHubRetired;

        HubPending->Status = RDCU_E_KEPT;
        RdcuEhciDoorRelease(&HubHost);
        CHECK(HubDmaLive == 1 && retained != NULL && HubHost.DoorHubRetiredCount == 0,
              "an explicitly kept transfer survives release");
        if (HubDmaLive != 0 && retained != NULL) {
            CHECK(retained->Job == NULL, "the kept record no longer holds a door reference");
            DoorHubFree(&HubHost, retained);  /* reclaim the model's retained allocation */
        }
        HubPending = NULL;
    }

    reset_hub_read();
    RdcuEhciDoorService(&HubCtrl);
    RdcuEhciDevs[0].Gen++;
    RdcuEhciDevs[0].Handle = (RDCU_DEV *)&HubOther;
    RdcuEhciDoorService(&HubCtrl);
    check_hub_answer(STATUS_DEVICE_NOT_CONNECTED);
    CHECK(HubCancels == 0 && HubDmaLive == 1, "slot reuse never cancels through the stale pipe");
    complete_hub_transfer(RDCU_OK);
    RdcuEhciDoorRelease(&HubHost);
}
