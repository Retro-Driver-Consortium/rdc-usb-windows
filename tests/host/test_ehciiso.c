/* The device layer's URB, DMA cache, completion and cancel paths. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "rdcuhost.h"
#include "test_harness.h"

typedef unsigned char UCHAR, BOOLEAN;
typedef unsigned short USHORT;
typedef unsigned long ULONG, USBD_STATUS;
typedef RDCU_UPTR ULONG_PTR;
typedef long LONG, NTSTATUS;
typedef int KIRQL, KSPIN_LOCK;
typedef void VOID, *PVOID, *PDEVICE_OBJECT, *USBD_PIPE_HANDLE, *PMDL;
typedef int XHCI_FUNC, XHCI_XPORT, RDCU_EHCI_PLACE;
typedef struct {
    int Live;
    ULONG MaxXfer;
    RDCU_DEV *Handle;
    ULONG AltKnown;
    UCHAR AltNow[32];
} RDCU_EHCI_DEV;
typedef struct { RDCU_DEVADDR QuadPart; ULONG LowPart; } PHYSICAL_ADDRESS;
typedef struct Link { struct Link *Flink, *Blink; } LIST_ENTRY, *PLIST_ENTRY, RDCU_EHCI_LINK;
typedef struct Irp IRP, *PIRP;
typedef void (*CANCEL)(PDEVICE_OBJECT, PIRP);
struct Irp {
    struct { NTSTATUS Status; ULONG Information; } IoStatus;
    struct { struct { PVOID DriverContext[1]; LIST_ENTRY ListEntry; } Overlay; } Tail;
    CANCEL CancelRoutine;
    int Cancel, CancelIrql, Completed;
};
typedef struct { ULONG Offset, Length; USBD_STATUS Status; } USBD_ISO_PACKET_DESCRIPTOR;
struct _URB_ISOCH_TRANSFER {
    ULONG NumberOfPackets, TransferBufferLength, ErrorCount, StartFrame;
    USBD_PIPE_HANDLE PipeHandle;
    PVOID TransferBuffer;
    PMDL TransferBufferMDL;
    USBD_ISO_PACKET_DESCRIPTOR IsoPacket[1024];
};
typedef struct {
    struct { USHORT Function; USBD_STATUS Status; } UrbHeader;
    struct _URB_ISOCH_TRANSFER UrbIsochronousTransfer;
    struct { ULONG TransferBufferLength; } UrbBulkOrInterruptTransfer, UrbControlTransfer;
} URB, *PURB;

#define NTAPI
#define TRUE 1
#define FALSE 0
#define USB_OK RDCU_OK
#define USB_ERR_STALL RDCU_E_STALL
#define USB_ERR_BABBLE RDCU_E_BABBLE
#define USB_ERR_TIMEOUT RDCU_E_TIMEOUT
#define USB_ERR_NODEV RDCU_E_GONE
#define USB_ERR_ABORTED RDCU_E_CANCELLED
#define USB_ERR_NOMEM RDCU_E_NOMEM
#define USB_ERR_PARAM RDCU_E_PARAM
#define USB_ERR_BUSY RDCU_E_BUSY
#define USB_ERR_IO RDCU_E_IO
#define USB_EP_ISOCH 1
#define URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER 9
#define USBD_STATUS_SUCCESS 0UL
#define USBD_STATUS_NOT_ACCESSED 0xc000000fUL
#define USBD_STATUS_XACT_ERROR 0xc0000011UL
#define USBD_STATUS_STALL_PID 0xc0000004UL
#define USBD_STATUS_BABBLE_DETECTED 0xc0000012UL
#define USBD_STATUS_DEV_NOT_RESPONDING 0xc0000005UL
#define USBD_STATUS_INSUFFICIENT_RESOURCES 0x80000100UL
#define USBD_STATUS_INVALID_PARAMETER 0x80000300UL
#define USBD_STATUS_INVALID_URB_FUNCTION 0x80000200UL
#define USBD_STATUS_INVALID_PIPE_HANDLE 0x80000600UL
#define USBD_STATUS_ISOCH_REQUEST_FAILED 0xc0000b00UL
#define USBD_SUCCESS(s) ((LONG)(s) >= 0)
#define STATUS_SUCCESS 0L
#define STATUS_PENDING 0x103L
#define STATUS_CANCELLED ((LONG)0xc0000120UL)
#define STATUS_NO_SUCH_DEVICE ((LONG)0xc000000eUL)
#define STATUS_INSUFFICIENT_RESOURCES ((LONG)0xc000009aUL)
#define STATUS_INVALID_PARAMETER ((LONG)0xc000000dUL)
#define STATUS_UNSUCCESSFUL ((LONG)0xc0000001UL)
#define LOG_ERR 1
#define LOG_TRACE 3
#define UsbDebugLevel 0
#define NonPagedPool 0
#define IO_NO_INCREMENT 0
#define RDCU_EHCI_DEV_MAX 1
#define RDCU_EHCI_QUEUE_UNDO 1
#define RdcuEhciQueueCancel(already, removed) ((already) && (removed))
#define RtlZeroMemory(p, n) memset(p, 0, n)
#define RtlCopyMemory(d, s, n) memcpy(d, s, n)
#define IoMarkIrpPending(irp) ((void)(irp))
#define MmGetSystemAddressForMdl(mdl) (mdl)
#define InterlockedIncrement(p) (++*(p))
#define InterlockedDecrement(p) (--*(p))
#define CONTAINING_RECORD(ptr, type, member) ((type *)((char *)(ptr) - offsetof(type, member)))
#define InitializeListHead(p) ((p)->Flink = (p)->Blink = (p))
#define IsListEmpty(p) ((p)->Flink == (p))

#include "ehci_usbdi_iso_types.h"

struct RdcuPipe {
    RDCU_XFER *Loan[UD_ISO_INFLIGHT];
    ULONG Outstanding, Window, Packets, Submits, Busy, CancelRequests;
    ULONG MaxPacketBytes, MaxPackets, MaxTransfer;
    ULONG CancelRemaining, BusyRefusals, ReturnedPackets;
    int NextStatus;
};
static KSPIN_LOCK UdLock;
static LIST_ENTRY Cancelled;
static UD_EP0 Ep0[RDCU_EHCI_DEV_MAX];
static volatile LONG Kick;
static int poolLive, dmaLive, poolBeforeFailure = -1;
static ULONG nextPa;

static void RemoveEntryList(PLIST_ENTRY e)
{
    e->Blink->Flink = e->Flink;
    e->Flink->Blink = e->Blink;
}

static PLIST_ENTRY RemoveHeadList(PLIST_ENTRY head)
{
    PLIST_ENTRY e = head->Flink;
    RemoveEntryList(e);
    return e;
}

static void InsertTailList(PLIST_ENTRY head, PLIST_ENTRY e)
{
    e->Blink = head->Blink;
    e->Flink = head;
    head->Blink->Flink = e;
    head->Blink = e;
}

static void RdcuEhciLinkAppendAll(PLIST_ENTRY dest, PLIST_ENTRY src)
{
    while (!IsListEmpty(src)) {
        InsertTailList(dest, RemoveHeadList(src));
    }
}

static void KeAcquireSpinLock(KSPIN_LOCK *lock, KIRQL *irql) { *irql = (*lock)++; }
static void KeReleaseSpinLock(KSPIN_LOCK *lock, KIRQL irql) { *lock = irql; }
static void IoReleaseCancelSpinLock(KIRQL irql) { (void)irql; }
static void OsWakeWorker(void) {}
static void UsbLog(int level, const char *format, ...) { (void)level; (void)format; }
static BOOLEAN RdcuEhciDmaKept(void) { return FALSE; }
static CANCEL IoSetCancelRoutine(PIRP irp, CANCEL routine)
{
    CANCEL old = irp->CancelRoutine;
    irp->CancelRoutine = routine;
    return old;
}

static void IoCompleteRequest(PIRP irp, int priority)
{
    (void)priority;
    CHECK_EQ(UdLock, 0, "complete outside UdLock");
    CHECK_EQ(irp->Completed, 0, "complete the IRP once");
    irp->Completed++;
}

static PVOID ExAllocatePoolWithTag(int pool, size_t bytes, ULONG tag)
{
    PVOID p;
    (void)pool;
    (void)tag;
    if (poolBeforeFailure == 0) return NULL;
    if (poolBeforeFailure > 0) poolBeforeFailure--;
    p = malloc(bytes);
    poolLive += p != NULL;
    return p;
}

static void ExFreePool(PVOID p)
{
    poolLive--;
    free(p);
}

static PVOID MmAllocateContiguousMemory(ULONG bytes, PHYSICAL_ADDRESS hi)
{
    PVOID p = malloc(bytes);
    CHECK(hi.QuadPart == 0xffffffffUL, "DMA address limit");
    CHECK(bytes <= UD_CHUNK, "no large DMA allocation");
    dmaLive += p != NULL;
    return p;
}

static void MmFreeContiguousMemory(PVOID p)
{
    dmaLive--;
    free(p);
}

static PHYSICAL_ADDRESS MmGetPhysicalAddress(PVOID p)
{
    PHYSICAL_ADDRESS a;
    (void)p;
    nextPa += UD_CHUNK;
    a.QuadPart = a.LowPart = nextPa;
    return a;
}

static UD_PIPE *PipeOf(UD_FUNC *f, USBD_PIPE_HANDLE h)
{
    return h == &f->Pipe[0] ? &f->Pipe[0] : NULL;
}

static BOOLEAN StartReq(UD_REQ *r)
{
    (void)r;
    CHECK(FALSE, "fixture submits only isochronous transfers");
    return FALSE;
}

RDCU_STATUS RdcuXferSubmit(RDCU_PIPE *p, RDCU_XFER *x)
{
    ULONG i, bytes = 0;
    CHECK(p->Outstanding <= p->Window && p->Window <= UD_ISO_INFLIGHT, "piece queue bound");
    if (p->BusyRefusals != 0 || p->Outstanding >= p->Window) {
        if (p->BusyRefusals != 0) p->BusyRefusals--;
        p->Busy++;
        return RDCU_E_BUSY;
    }
    CHECK_EQ(p->CancelRemaining, 0, "no submits during a pipe cancellation");
    CHECK(x->Length <= p->MaxTransfer, "transfer byte cap");
    CHECK(x->PacketCount != 0 && x->PacketCount <= p->MaxPackets, "transfer packet cap");
    CHECK(x->DevAddr != 0 && x->Pages == NULL, "contiguous DMA");
    CHECK_EQ(x->StartPolicy, RDCU_ISO_ASAP, "ASAP placement");
    for (i = 0; i < x->PacketCount; i++) {
        CHECK_EQ(x->Packets[i].Offset, bytes, "rebase piece-local packet offset");
        CHECK(x->Packets[i].Length <= p->MaxPacketBytes, "high-bandwidth packet cap");
        bytes += x->Packets[i].Length;
    }
    CHECK_EQ(bytes, x->Length, "whole packets occupy the piece");
    p->Packets += x->PacketCount;
    p->Submits++;
    p->Loan[p->Outstanding++] = x;
    return RDCU_OK;
}

RDCU_U32 RdcuXferCancelRequest(RDCU_PIPE *p)
{
    p->CancelRequests++;
    p->CancelRemaining = p->Outstanding;
    return p->CancelRemaining;
}

static BOOLEAN failAll;     /* each packet but failGood fails in a transfer that ran */
static ULONG failGood;

static void ReturnPiece(RDCU_PIPE *p, ULONG first, BOOLEAN partial)
{
    RDCU_XFER *x = p->Loan[0];
    ULONG i;
    BOOLEAN aborted = p->CancelRemaining != 0;
    CHECK(p->Outstanding > 0, "core has a piece to complete");
    if (!p->Outstanding) return;
    p->Outstanding--;
    memmove(p->Loan, p->Loan + 1, p->Outstanding * sizeof(*p->Loan));
    if (aborted) p->CancelRemaining--;
    x->Status = aborted ? USB_ERR_ABORTED : p->NextStatus;
    p->NextStatus = USB_OK;
    x->StartFrame = p->ReturnedPackets;   /* fixture schedules one packet per frame */
    p->ReturnedPackets += x->PacketCount;
    for (i = 0; i < x->PacketCount; i++) {
        RDCU_ISO_PACKET *packet = &x->Packets[i];
        ULONG index = first + i;
        ULONG actual = packet->Length;
        packet->Status = x->Status;
        if (x->Status != USB_OK || (partial && index == 42) || (failAll && index != failGood)) {
            actual = 0;
            if (x->Status == USB_OK) packet->Status = USB_ERR_IO;
        } else if (partial && index == 21) {
            actual = 17;
        }
        packet->Actual = actual;
        if (x->Direction == RDCU_DIR_IN) {
            memset((UCHAR *)x->Buffer + packet->Offset, 1 + index % 251, actual);
        }
    }
    x->Complete(x);
}

RDCU_STATUS RdcuXferCancel(RDCU_PIPE *p)
{
    (void)RdcuXferCancelRequest(p);
    while (p->CancelRemaining) {
        ReturnPiece(p, 0, FALSE);
    }
    return RDCU_OK;
}

#include "ehci_usbdi_iso.h"

static UD_FUNC *Funcs;
static RDCU_EHCI_DEV *ResetDev;
static RDCU_STATUS openStatus, selectStatus, hookStatus;
static int opens, closes, selects;
static RDCU_PIPE *opened;

RDCU_STATUS RdcuPipeOpen(RDCU_DEV *d, const RDCU_U8 *ep, RDCU_PIPE **pipe)
{
    (void)d;
    (void)ep;
    *pipe = opened;
    opens++;
    return openStatus;
}

RDCU_STATUS RdcuPipeClose(RDCU_PIPE *pipe)
{
    (void)pipe;
    closes++;
    return RDCU_OK;
}

RDCU_STATUS RdcuPipeIsoInfo(RDCU_PIPE *pipe, RDCU_ISO_INFO *info)
{
    (void)pipe;
    (void)info;
    return RDCU_OK;
}

RDCU_STATUS RdcuDevSelectAlt(RDCU_DEV *d, RDCU_U32 iface, RDCU_U32 alt)
{
    (void)d;
    (void)iface;
    (void)alt;
    selects++;
    return selectStatus;
}

static int HidRestoreDevice(RDCU_EHCI_DEV *d) { (void)d; return (int)hookStatus; }
static int MscRestoreDevice(RDCU_EHCI_DEV *d) { (void)d; return USB_OK; }
static int RtsxUsbRestoreDevice(RDCU_EHCI_DEV *d) { (void)d; return USB_OK; }
static int UvcRestoreDevice(RDCU_EHCI_DEV *d) { (void)d; return USB_OK; }
static int AudioRestoreDevice(RDCU_EHCI_DEV *d) { (void)d; return USB_OK; }

#include "ehci_usbdi_reset.h"

static UD_FUNC func;
static RDCU_EHCI_DEV dev;
static RDCU_PIPE core;
static struct Irp irp[2];
static URB urb[2];
static UCHAR data[2][1024 * 3072 + 13];

static void Setup(ULONG window, ULONG packetBytes)
{
    UD_PIPE *p = &func.Pipe[0];

    memset(&func, 0, sizeof(func));
    memset(&core, 0, sizeof(core));
    memset(irp, 0, sizeof(irp));
    memset(urb, 0, sizeof(urb));
    memset(data, 0xcc, sizeof(data));
    InitializeListHead(&Cancelled);
    InitializeListHead(&p->Wait);
    Kick = 0;
    func.Dev = &dev;
    dev.Live = 1;
    dev.MaxXfer = UD_CHUNK;
    p->P = &core;
    p->F = &func;
    p->Type = USB_EP_ISOCH;
    p->DirIn = TRUE;
    p->IsoMaxPackets = core.MaxPackets = 128;
    p->IsoMaxPacketBytes = core.MaxPacketBytes = packetBytes;
    core.MaxTransfer = dev.MaxXfer;
    core.Window = window;
}

static NTSTATUS Submit(int slot, ULONG count, ULONG bytes, ULONG padding)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[slot].UrbIsochronousTransfer;
    ULONG i;

    t->PipeHandle = &func.Pipe[0];
    t->TransferBuffer = data[slot];
    t->TransferBufferLength = count * bytes + padding;
    t->NumberOfPackets = count;
    t->StartFrame = 777;
    for (i = 0; i < count; i++) {
        t->IsoPacket[i].Offset = i * bytes + padding;
    }
    return Isoch(&func, &irp[slot], &urb[slot]);
}

static void Worker(void)
{
    UD_PIPE *p = &func.Pipe[0];
    KIRQL irql;
    LIST_ENTRY done;

    CompleteList(&Cancelled);
    if (!Kick) return;
    Kick = 0;
    BufRefill();
    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    if (p->Abort == 1) CancelIsoPipe(p);
    Pump(&func, p, &done);
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
}

static ULONG Drain(BOOLEAN partial)
{
    ULONG first = 0;
    while (core.Outstanding) {
        ULONG n = core.Loan[0]->PacketCount;
        ReturnPiece(&core, first, partial);
        first += n;
        if (Kick) Worker();
    }
    return first;
}

static void Clean(void)
{
    int c;
    while (BufDrop != NULL) {
        UD_BUF *b = BufDrop;
        BufDrop = b->Next;
        MmFreeContiguousMemory(b->Va);
        ExFreePool(b);
    }
    for (c = 0; c < 3; c++) {
        while (BufFree[c] != NULL) {
            UD_BUF *b = BufFree[c];
            BufFree[c] = b->Next;
            MmFreeContiguousMemory(b->Va);
            ExFreePool(b);
        }
        BufCount[c] = BufNeed[c] = 0;
    }
    CHECK_EQ(func.Pending, 0, "all requests retired");
    CHECK_EQ(func.Pipe[0].Active, 0, "all DMA loans returned");
    CHECK(IsListEmpty(&func.Pipe[0].Wait), "empty wait queue");
    CHECK_EQ(poolLive, 0, "no outstanding pool allocations");
    CHECK_EQ(dmaLive, 0, "no outstanding DMA allocations");
}

static void Read(ULONG count, ULONG bytes, ULONG window, ULONG padding, BOOLEAN partial)
{
    ULONG i, expected = count * bytes;
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;

    Setup(window, bytes);
    CHECK_EQ(Submit(0, count, bytes, padding), STATUS_PENDING, "URB queued");
    CHECK(Kick && !core.Outstanding && !irp[0].Completed, "wait for worker refill");
    Worker();
    CHECK(core.Outstanding && !irp[0].Completed, "multiple pieces form one pending URB");
    CHECK_EQ(Drain(partial), count, "all packets returned in order");
    CHECK_EQ(core.Packets, count, "each packet submitted once");
    if (window < UD_ISO_INFLIGHT) {
        CHECK(core.Busy != 0, "retry after busy with active pieces");
    }
    if (partial) expected -= bytes * 2 - 17;
    CHECK_EQ(irp[0].Completed, 1, "one completion for all pieces");
    CHECK_EQ(irp[0].IoStatus.Status, STATUS_SUCCESS, "request ran to end");
    CHECK_EQ(t->TransferBufferLength, expected, "aggregate actual bytes");
    CHECK_EQ(t->StartFrame, 0, "report the first piece's frame, including frame zero");
    CHECK_EQ(t->ErrorCount, partial ? 1 : 0, "aggregate per-packet errors");
    if (padding) CHECK_EQ(data[0][padding - 1], 0xcc, "leading padding untouched");
    for (i = 0; i < count; i++) {
        ULONG actual = partial && i == 42 ? 0 : (partial && i == 21 ? 17 : bytes);
        ULONG off = i * bytes + padding;
        CHECK_EQ(t->IsoPacket[i].Offset, off, "caller offset unchanged");
        CHECK_EQ(t->IsoPacket[i].Length, actual, "packet actual length");
        CHECK_EQ(t->IsoPacket[i].Status, actual ? USBD_STATUS_SUCCESS : USBD_STATUS_XACT_ERROR, "packet status");
        if (actual) {
            CHECK_EQ(data[0][off], 1 + i % 251, "copy at caller offset");
            CHECK_EQ(data[0][off + actual - 1], 1 + i % 251, "copy last actual byte");
        }
        if (actual < bytes) CHECK_EQ(data[0][off + actual], 0xcc, "short or failed packet tail untouched");
    }
    Clean();
}

static void Cancel(BOOLEAN wholePipe)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;
    ULONG i, returned, submitted;

    Setup(UD_ISO_INFLIGHT, 3060);
    CHECK_EQ(Submit(0, 256, 3060, 0), STATUS_PENDING, "queue a large URB");
    Worker();
    returned = core.Loan[0]->PacketCount;
    ReturnPiece(&core, 0, FALSE);
    submitted = core.Packets;
    CHECK(returned < submitted && submitted < 256, "completed, active and unsent packets");
    CHECK_EQ(irp[0].Completed, 0, "partial completion keeps the URB pending");
    if (wholePipe) {
        AbortPipe(&func.Pipe[0]);
    } else {
        CANCEL routine = IoSetCancelRoutine(&irp[0], NULL);
        irp[0].Cancel = 1;
        routine(NULL, &irp[0]);
        CHECK_EQ(irp[0].Completed, 0, "cancel waits for the core callbacks");
        CHECK_EQ(Submit(1, 8, 3060, 0), STATUS_PENDING, "a new URB waits behind cancellation");
        Worker();
        CHECK_EQ(core.Packets, submitted, "cancel stops accepting pieces");
        while (core.CancelRemaining > 1) {
            ReturnPiece(&core, 0, FALSE);
            CHECK_EQ(irp[0].Completed, 0, "earlier cancelled pieces retain the IRP");
            CHECK_EQ(core.Packets, submitted, "no new piece before last cancel callback");
        }
        ReturnPiece(&core, 0, FALSE);
        if (Kick) Worker();
        CHECK_EQ(Drain(FALSE), 8, "the next request runs after the cancel");
        CHECK_EQ(irp[1].Completed, 1, "next request completes independently");
    }
    CHECK_EQ(irp[0].Completed, 1, "cancel completes once");
    CHECK_EQ(irp[0].IoStatus.Status, STATUS_CANCELLED, "cancelled final status");
    CHECK_EQ(core.CancelRequests, 1, "one pipe cancel");
    CHECK_EQ(t->TransferBufferLength, returned * 3060, "completed bytes survive cancel");
    for (i = submitted; i < 256; i++) {
        CHECK_EQ(t->IsoPacket[i].Status, USBD_STATUS_NOT_ACCESSED, "unsent packet remains unaccessed");
    }
    Clean();
}

static void RejectOversizedPacket(void)
{
    Setup(UD_ISO_INFLIGHT, 3060);
    CHECK_EQ(Submit(0, 128, 3061, 0), STATUS_INVALID_PARAMETER, "packet exceeds endpoint capacity");
    CHECK_EQ(irp[0].Completed, 1, "invalid request completes once");
    CHECK_EQ(core.Submits, 0, "reject before submitting any pieces");
    Clean();
}

static void FailPieceAllocation(void)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;
    ULONG first;

    Setup(UD_ISO_INFLIGHT, 3060);
    BufRefill();
    poolBeforeFailure = 2;   /* the URB and the first piece */
    CHECK_EQ(Submit(0, 128, 3060, 0), STATUS_PENDING, "queue with one piece allocated");
    poolBeforeFailure = -1;
    CHECK_EQ(core.Outstanding, 1, "one accepted piece survives allocation failure");
    CHECK_EQ(irp[0].Completed, 0, "still waiting for the accepted piece");
    first = core.Loan[0]->PacketCount;
    ReturnPiece(&core, 0, FALSE);
    CHECK_EQ(irp[0].Completed, 1, "retire the IRP when its last accepted piece returns");
    CHECK_EQ(irp[0].IoStatus.Status, STATUS_INSUFFICIENT_RESOURCES, "allocation failure status");
    CHECK_EQ(t->TransferBufferLength, first * 3060, "keep the accepted piece's bytes");
    CHECK_EQ(t->IsoPacket[first].Status, USBD_STATUS_NOT_ACCESSED, "failed piece was not sent");
    Clean();
}

static void RetryIdleBusy(void)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;

    Setup(1, 3060);
    core.BusyRefusals = 2;
    CHECK_EQ(Submit(0, 42, 3060, 0), STATUS_PENDING, "queue before a busy worker pass");
    Worker();
    CHECK_EQ(core.Busy, 1, "first worker pass encounters busy on the idle pipe");
    CHECK(Kick && !core.Submits && !irp[0].Completed, "busy schedules another pass");
    Worker();
    CHECK_EQ(core.Busy, 2, "retry once per worker pass");
    CHECK(Kick && !core.Submits && !irp[0].Completed, "repeated busy keeps the URB pending");
    Worker();
    CHECK_EQ(core.Outstanding, 1, "first piece accepted after busy");
    core.BusyRefusals = 1;
    ReturnPiece(&core, 0, FALSE);
    CHECK(Kick && !core.Outstanding && !irp[0].Completed, "busy after last callback needs a worker pass");
    CHECK_EQ(core.Packets, 21, "busy leaves the tail unsent");
    Worker();
    CHECK_EQ(core.Outstanding, 1, "tail accepted on the next worker pass");
    CHECK_EQ(Drain(FALSE), 21, "tail returns once");
    CHECK_EQ(core.Packets, 42, "no packet skipped or resubmitted");
    CHECK_EQ(irp[0].Completed, 1, "busy URB completes once");
    CHECK_EQ(urb[0].UrbHeader.Status, USBD_STATUS_SUCCESS, "busy is retried successfully");
    CHECK_EQ(t->StartFrame, 0, "retry preserves the first piece's frame");
    CHECK_EQ(t->TransferBufferLength, 42 * 3060, "retry preserves earlier bytes");
    Clean();
}

static void Write(void)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;
    ULONG count = 45, bytes = 3060, padding = 13;
    ULONG i, offset = padding;

    Setup(UD_ISO_INFLIGHT, bytes);
    func.Pipe[0].DirIn = FALSE;
    for (i = 0; i < count; i++) {
        memset(data[0] + padding + i * bytes, i + 1, bytes);
    }
    CHECK_EQ(Submit(0, count, bytes, padding), STATUS_PENDING, "queue a multi-piece OUT URB");
    Worker();
    CHECK_EQ(core.Outstanding, 3, "OUT has three pieces");
    for (i = 0; i < core.Outstanding; i++) {
        RDCU_XFER *x = core.Loan[i];
        CHECK_EQ(x->Direction, RDCU_DIR_OUT, "submit OUT direction");
        CHECK(memcmp(x->Buffer, data[0] + offset, x->Length) == 0, "copy complete OUT piece at its URB offset");
        offset += x->Length;
    }
    CHECK_EQ(offset, padding + count * bytes, "OUT pieces cover the payload");
    CHECK_EQ(Drain(FALSE), count, "all OUT packets returned");
    CHECK_EQ(irp[0].Completed, 1, "OUT completes once");
    CHECK_EQ(urb[0].UrbHeader.Status, USBD_STATUS_SUCCESS, "OUT succeeds");
    CHECK_EQ(t->TransferBufferLength, count * bytes, "report OUT bytes");
    CHECK_EQ(t->ErrorCount, 0, "no OUT errors");
    CHECK_EQ(data[0][padding - 1], 0xcc, "OUT leaves the caller's padding alone");
    for (i = 0; i < count; i++) {
        CHECK_EQ(t->IsoPacket[i].Offset, padding + i * bytes, "OUT caller offset unchanged");
        CHECK_EQ(t->IsoPacket[i].Length, 0, "OUT packet length stays zero");
        CHECK_EQ(t->IsoPacket[i].Status, USBD_STATUS_SUCCESS, "OUT packet status");
    }
    Clean();
}

/* Each packet failed, in transfers that ran to their end: one, and three. */
static void FailPackets(ULONG count, ULONG good)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;
    ULONG i;

    Setup(3, 192);
    CHECK_EQ(Submit(0, count, 192, 0), STATUS_PENDING, "queue a URB whose packets fail");
    Worker();
    failAll = TRUE;
    failGood = good;
    (void)Drain(FALSE);
    failAll = FALSE;
    CHECK_EQ(irp[0].Completed, 1, "one completion");
    CHECK_EQ(t->ErrorCount, good < count ? count - 1 : count, "each failed packet counted");
    for (i = 0; i < count; i++) {
        CHECK_EQ(t->IsoPacket[i].Status, i == good ? USBD_STATUS_SUCCESS : USBD_STATUS_XACT_ERROR, "packet status");
    }
    CHECK_EQ(urb[0].UrbHeader.Status, good < count ? USBD_STATUS_SUCCESS : USBD_STATUS_ISOCH_REQUEST_FAILED,
             "the URB fails when each packet failed, and only then");
    CHECK_EQ(irp[0].IoStatus.Status, good < count ? STATUS_SUCCESS : STATUS_UNSUCCESSFUL, "and the IRP with it");
    Clean();
}

static void FailPiece(void)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;

    Setup(3, 3060);
    CHECK_EQ(Submit(0, 128, 3060, 0), STATUS_PENDING, "queue a URB with an unsent tail");
    Worker();
    CHECK_EQ(core.Packets, 63, "only three pieces are accepted");
    core.NextStatus = USB_ERR_IO;
    ReturnPiece(&core, 0, FALSE);
    CHECK_EQ(irp[0].Completed, 0, "failure waits for the other accepted pieces");
    CHECK_EQ(Drain(FALSE), 42, "other pieces return successfully");
    CHECK_EQ(core.Packets, 63, "failed piece stops the unsent tail");
    CHECK_EQ(irp[0].Completed, 1, "failed transfer completes once");
    CHECK_EQ(urb[0].UrbHeader.Status, USBD_STATUS_ISOCH_REQUEST_FAILED, "map piece failure to URB status");
    CHECK_EQ(t->TransferBufferLength, 42 * 3060, "successful pieces contribute bytes after failure");
    CHECK_EQ(t->ErrorCount, 21, "count failed packets in the piece");
    CHECK_EQ(t->IsoPacket[0].Status, USBD_STATUS_XACT_ERROR, "failed piece packet status");
    CHECK_EQ(t->IsoPacket[21].Status, USBD_STATUS_SUCCESS, "later piece packet status");
    CHECK_EQ(t->IsoPacket[63].Status, USBD_STATUS_NOT_ACCESSED, "tail remains unsent");
    Clean();
}

static void SharedWindow(BOOLEAN cancel)
{
    struct _URB_ISOCH_TRANSFER *a = &urb[0].UrbIsochronousTransfer;
    struct _URB_ISOCH_TRANSFER *b = &urb[1].UrbIsochronousTransfer;

    Setup(3, 3060);
    CHECK_EQ(Submit(0, 42, 3060, 0), STATUS_PENDING, "queue the first streaming URB");
    CHECK_EQ(Submit(1, 128, 3060, 0), STATUS_PENDING, "queue the second streaming URB");
    Worker();
    CHECK_EQ(core.Outstanding, 3, "two URBs share a three-piece window");
    CHECK_EQ(core.Packets, 63, "first URB's two pieces precede the second URB's first piece");
    ReturnPiece(&core, 0, FALSE);
    CHECK_EQ(core.Packets, 84, "the second URB refills while the first is still active");
    CHECK(!irp[0].Completed && !irp[1].Completed, "both URBs remain pending");
    if (cancel) {
        CANCEL routine = IoSetCancelRoutine(&irp[0], NULL);
        irp[0].Cancel = 1;
        routine(NULL, &irp[0]);
        Worker();
        CHECK_EQ(core.CancelRequests, 1, "cancel uses the shared pipe");
        CHECK_EQ(Drain(FALSE), 63, "both URBs' outstanding pieces return");
        CHECK_EQ(core.Packets, 84, "sibling's unsent tail stays unsent");
        CHECK_EQ(urb[0].UrbHeader.Status, USBD_STATUS_CANCELED, "first URB is cancelled");
        CHECK_EQ(urb[1].UrbHeader.Status, USBD_STATUS_CANCELED, "sibling URB is also cancelled");
        CHECK_EQ(irp[1].Cancel, 0, "sibling IRP was never cancelled");
        CHECK_EQ(a->TransferBufferLength, 21 * 3060, "keep first URB's completed bytes");
        CHECK_EQ(b->TransferBufferLength, 0, "sibling returned no bytes");
        CHECK_EQ(b->IsoPacket[42].Status, USBD_STATUS_NOT_ACCESSED, "sibling tail was never submitted");
    } else {
        ReturnPiece(&core, 21, FALSE);
        CHECK_EQ(irp[0].Completed, 1, "first URB completes before the second");
        CHECK_EQ(irp[1].Completed, 0, "second URB remains pending");
        CHECK_EQ(Drain(FALSE), 128, "second URB drains its full stream");
        CHECK_EQ(core.Packets, 170, "two complete URBs were submitted");
        CHECK_EQ(urb[0].UrbHeader.Status, USBD_STATUS_SUCCESS, "first URB succeeds");
        CHECK_EQ(urb[1].UrbHeader.Status, USBD_STATUS_SUCCESS, "second URB succeeds");
        CHECK_EQ(a->TransferBufferLength, 42 * 3060, "first URB's byte total");
        CHECK_EQ(b->TransferBufferLength, 128 * 3060, "second URB's byte total");
    }
    CHECK_EQ(irp[0].Completed, 1, "first URB completes once");
    CHECK_EQ(irp[1].Completed, 1, "second URB completes once");
    CHECK_EQ(a->StartFrame, 0, "first URB's scheduled frame");
    CHECK_EQ(b->StartFrame, 42, "second URB's scheduled frame");
    Clean();
}

static void DeviceGone(BOOLEAN closePipe)
{
    struct _URB_ISOCH_TRANSFER *t = &urb[0].UrbIsochronousTransfer;

    Setup(2, 3060);
    CHECK_EQ(Submit(0, 128, 3060, 0), STATUS_PENDING, "queue a URB with an active and unsent part");
    CHECK_EQ(Submit(1, 8, 3060, 0), STATUS_PENDING, "queue a wholly unsent URB behind it");
    Worker();
    CHECK_EQ(core.Outstanding, 2, "two pieces active at removal");
    if (closePipe) {
        func.Pipe[0].P = NULL;
    } else {
        dev.Live = 0;
    }
    ReturnPiece(&core, 0, FALSE);
    CHECK_EQ(irp[0].Completed, 0, "removal retains a URB with an active piece");
    CHECK_EQ(irp[1].Completed, 1, "removal completes the wholly unsent URB");
    CHECK_EQ(irp[1].IoStatus.Status, STATUS_NO_SUCH_DEVICE, "queued URB reports device gone");
    CHECK_EQ(urb[1].UrbIsochronousTransfer.StartFrame, 777, "unsent URB retains input frame");
    ReturnPiece(&core, 21, FALSE);
    CHECK_EQ(core.Packets, 42, "removal stops accepting pieces");
    CHECK_EQ(irp[0].Completed, 1, "last callback retires active URB");
    CHECK_EQ(irp[0].IoStatus.Status, STATUS_NO_SUCH_DEVICE, "active URB reports device gone");
    CHECK_EQ(t->TransferBufferLength, 42 * 3060, "removal retains returned bytes");
    CHECK_EQ(t->IsoPacket[42].Status, USBD_STATUS_NOT_ACCESSED, "removed pipe's tail stays unsent");
    Clean();
}

/* A reset's restore answers RDCU_E_NOMEM where a select or a pipe's open had
   no memory, so that the core drops the device (core design record 0122);
   another failed open is an I/O error. */
static void ResetRestore(void)
{
    static UD_FUNC f;
    static RDCU_EHCI_DEV d;
    RDCU_DEV *handle = (RDCU_DEV *)&d;

    memset(&f, 0, sizeof(f));
    memset(&d, 0, sizeof(d));
    d.Handle = handle;
    f.Dev = &d;
    f.Pipe[0].Used = f.Pipe[1].Used = 1;
    Funcs = &f;
    ResetDev = &d;
    opens = selects = 0;
    openStatus = RDCU_E_NOMEM;
    CHECK_EQ(RdcuSvcDevResetRestore(NULL, handle), RDCU_E_NOMEM, "open with no memory");
    CHECK_EQ(opens, 1, "no open after the failed one");
    openStatus = RDCU_E_FAILED;
    CHECK_EQ(RdcuSvcDevResetRestore(NULL, handle), RDCU_E_IO, "other failed open");
    openStatus = RDCU_OK;           /* no handle given back */
    CHECK_EQ(RdcuSvcDevResetRestore(NULL, handle), RDCU_E_IO, "open with no handle");
    f.Iface[0].F = &f;
    f.Iface[0].Alt = 1;
    selectStatus = RDCU_E_NOMEM;
    opens = 0;
    CHECK_EQ(RdcuSvcDevResetRestore(NULL, handle), RDCU_E_NOMEM, "select with no memory");
    CHECK_EQ(opens, 0, "no open after the failed select");
    hookStatus = RDCU_E_NOMEM;
    selects = 0;
    CHECK_EQ(RdcuSvcDevResetRestore(NULL, handle), RDCU_E_NOMEM, "class restore with no memory");
    CHECK_EQ(selects, 0, "no select after the failed restore");
    Funcs = NULL;
    ResetDev = NULL;
}

/* A pipe's reset: an isochronous one stays open, with its place on its hub;
   any other is closed and opened again for its toggle. */
static void ResetKeepsPlace(void)
{
    UD_PIPE *p = &func.Pipe[0];
    RDCU_PIPE again;

    Setup(128, 3060);
    CHECK(p->P == &core && p->Type == USB_EP_ISOCH, "an isochronous pipe open");
    opens = closes = 0;
    openStatus = RDCU_E_NOBW;           /* its place would be gone */
    CHECK_EQ(PipeReopen(p), USB_OK, "its reset succeeds");
    CHECK(opens == 0 && closes == 0 && p->P == &core, "neither closed nor opened");

    memset(&again, 0, sizeof(again));
    p->Type = 3;                        /* interrupt */
    openStatus = RDCU_OK;
    opened = &again;
    CHECK_EQ(PipeReopen(p), USB_OK, "an interrupt pipe's reset succeeds");
    CHECK(opens == 1 && closes == 1 && p->P == &again, "closed and opened again");
    opened = NULL;

    p->Type = USB_EP_ISOCH;
    dev.Live = 0;
    CHECK_EQ(PipeReopen(p), USB_ERR_NODEV, "not on a device that is gone");
    dev.Live = 1;
    p->P = NULL;
    CHECK_EQ(PipeReopen(p), USB_ERR_NODEV, "nor a pipe that is not open");
    openStatus = RDCU_OK;
}

int main(void)
{
    ResetRestore();
    ResetKeepsPlace();
    Read(128, 3060, UD_ISO_INFLIGHT, 0, FALSE);
    Read(256, 3072, UD_ISO_INFLIGHT, 13, TRUE);
    Read(1024, 3072, 3, 13, FALSE);
    Read(1024, 1, UD_ISO_INFLIGHT, 13, FALSE);
    RejectOversizedPacket();
    FailPieceAllocation();
    Cancel(FALSE);
    Cancel(TRUE);
    RetryIdleBusy();
    Write();
    FailPackets(10, ~0UL);
    FailPackets(10, 9);
    FailPackets(10, 0);
    FailPackets(256, ~0UL);
    FailPackets(256, 200);
    FailPiece();
    SharedWindow(FALSE);
    SharedWindow(TRUE);
    DeviceGone(FALSE);
    DeviceGone(TRUE);
    printf("test_ehciiso: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
