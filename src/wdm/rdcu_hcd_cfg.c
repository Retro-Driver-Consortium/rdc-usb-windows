/*
 * The Windows request adapters for the core configuration queue.
 * This file retains request custody, buffer writeback and completion.
 */

#include <ntddk.h>
#include <usbdi.h>
#include <usbioctl.h>
#include "rdcu_hcd.h"
#include "hcd_svc.h"
#include "xhci_hw.h"
#include "xhci_xfer.h"
#include "xhci_pipe.h"
#include "xhci_stream.h"
#include "rdcu_usbdx.h"
#include "rdcu_hcd_cfgpure.h"
#include "rdcu_sext.h"
#include "rdcu_xfer.h"
#include "xhci_own.h"
#include "xhci_adapt.h"
#include "xhci_dbg.h"

/* URB functions, Windows 2000 DDK inc\usbdi.h. */
#define HCD_URB_SELECT_CONFIGURATION    0x0000
#define HCD_URB_SELECT_INTERFACE        0x0001
#define HCD_URB_ABORT_PIPE              0x0002
#define HCD_URB_RESET_PIPE              0x001E
/* Windows XP's halves of it (WDK 7.1 inc\api\usb.h; task 28-A.1). */
#define HCD_URB_SYNC_RESET_PIPE         0x0030
#define HCD_URB_SYNC_CLEAR_STALL        0x0031

/* The interface handle a client gets back: an opaque nonzero cookie the
 * select-interface path (26-A.5, later) decodes. */
#define HCD_IFACE_COOKIE(n) ((USBD_INTERFACE_HANDLE)RDCU_CFGP_IFACE_COOKIE(n))
static VOID hcdCfgComplete(PHCD_USB_DEVICE dev, PIRP irp, PURB urb,
                           LONG usbd);

/* ----------------------------------------------------------------------- */
/* Queueing                                                                 */
/* ----------------------------------------------------------------------- */

/* The URB a pended IRP carries, or NULL for RESET_PORT, which carries none.
 * By the control code, never by Argument1: Parameters.Others.Argument1
 * aliases OutputBufferLength, so a request without a URB need not hold NULL
 * there. IRQL: any.
 * Takes no lock of its own; the caller may hold the controller lock or none. */
static PURB hcdCfgUrbOf(PIRP irp)
{
    PIO_STACK_LOCATION stack;

    stack = IoGetCurrentIrpStackLocation(irp);
    if (stack->Parameters.DeviceIoControl.IoControlCode !=
        IOCTL_INTERNAL_USB_SUBMIT_URB) {
        return NULL;
    }
    return (PURB)stack->Parameters.Others.Argument1;
}

/* The pipe a held command names (35-T.6), so an abort of that pipe covers
 * it as it covers the pipe's transfers (HcdIoAbortMark): RESET_PIPE and the
 * two SYNC requests carry one; a select names none.
 * IRQL: any, as its callers' (<= DISPATCH_LEVEL). Takes no lock; it reads
 * the URB the caller names. */
static PVOID hcdCfgHeldHandle(PURB urb)
{
    switch (urb->UrbHeader.Function) {
    case URB_FUNCTION_RESET_PIPE:
    case XHCI_PIPE_URB_SYNC_RESET_PIPE:
    case XHCI_PIPE_URB_SYNC_CLEAR_STALL:
        return urb->UrbPipeRequest.PipeHandle;
    case HCD_URB_OPEN_STATIC_STREAMS:
    case HCD_URB_CLOSE_STATIC_STREAMS:
        /* The endpoint's own handle, where a pipe request carries it
         * (hcd.h); the dispatch checked the length (hcd_urb.c). */
        return urb->UrbPipeRequest.PipeHandle;
    default:
        return NULL;
    }
}

/* These two private queue words occupy the IRP's existing list entry.
 * They are used exclusively by the core until Done or withdrawal. */
C_ASSERT(sizeof(RDCU_XHCI_CFG_LINK) == sizeof(LIST_ENTRY));

/* IRQL: any; no lock acquired. The IRP's reference is held by the caller. */
static RDCU_XHCI_CFG_LINK *hcdCfgLink(PIRP irp)
{
    return (RDCU_XHCI_CFG_LINK *)&irp->Tail.Overlay.ListEntry;
}

/* IRQL: any; no lock acquired. The caller owns the IRP or its queue token. */
static PIRP hcdCfgIrp(RDCU_XHCI_CFG_LINK *link)
{
    return CONTAINING_RECORD((PLIST_ENTRY)link, IRP, Tail.Overlay.ListEntry);
}

/* IRQL: <= DISPATCH_LEVEL with the controller lock held. The request
 * owns its buffers and device while queued. A raw pipe name is opaque. */
void RdcuSvcXhciCfgDescribe(RDCU_HOST *host, RDCU_XHCI_CFG_LINK *link,
                           RDCU_XHCI_CFG_OP *op)
{
    PIRP irp;
    PURB urb;
    PHCD_DEVICE_PDO pdo;
    PRDCU_STREAMS_REQUEST rq;
    ULONG code;

    UNREFERENCED_PARAMETER(host);
    RtlZeroMemory(op, sizeof(*op));
    irp = hcdCfgIrp(link);
    urb = hcdCfgUrbOf(irp);
    pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
    op->Device = RdcuXhciDevHandle(
        (PHCD_USB_DEVICE)irp->Tail.Overlay.DriverContext[0]);
    op->Binding = pdo;
    op->Cookie = irp;
    op->Function = pdo->Function;
    op->InterfaceMask = pdo->InterfaceMask;
    op->Speed = pdo->SpeedClass;
    op->PipeIsRecord = RDCU_TRUE;
    op->HasRequestData = urb != NULL ? RDCU_TRUE : RDCU_FALSE;
    if (urb == NULL) {
        code = IoGetCurrentIrpStackLocation(irp)
                   ->Parameters.DeviceIoControl.IoControlCode;
        if (code == IOCTL_RDCU_OPEN_STREAMS || code == IOCTL_RDCU_CLOSE_STREAMS) {
            rq = (PRDCU_STREAMS_REQUEST)
                IoGetCurrentIrpStackLocation(irp)->Parameters.Others.Argument1;
            op->Kind = code == IOCTL_RDCU_OPEN_STREAMS ?
                RDCU_XHCI_CFG_STREAMS_OPEN : RDCU_XHCI_CFG_STREAMS_CLOSE;
            op->Pipe = (RDCU_PIPE *)rq->PipeHandle;
            if (code == IOCTL_RDCU_OPEN_STREAMS) {
                op->Streams = rq->StreamsRequested;
                op->StreamFlags = rq->Flags;
            }
        } else if (code == IOCTL_INTERNAL_USB_RESET_PORT) {
            op->Kind = RDCU_XHCI_CFG_RESET_PORT;
        }
        return;
    }
    switch (urb->UrbHeader.Function) {
    case HCD_URB_SELECT_CONFIGURATION:
        op->Kind = RDCU_XHCI_CFG_SELECT_CONFIG;
        return;
    case HCD_URB_SELECT_INTERFACE:
        op->Kind = RDCU_XHCI_CFG_SELECT_IFACE;
        return;
    case HCD_URB_ABORT_PIPE:
        op->Kind = RDCU_XHCI_CFG_ABORT;
        break;
    case HCD_URB_RESET_PIPE:
        op->Kind = RDCU_XHCI_CFG_RESET_BOTH;
        break;
    case HCD_URB_SYNC_RESET_PIPE:
        op->Kind = RDCU_XHCI_CFG_RESET_HOST;
        break;
    case HCD_URB_SYNC_CLEAR_STALL:
        op->Kind = RDCU_XHCI_CFG_RESET_DEVICE;
        break;
    case HCD_URB_OPEN_STATIC_STREAMS:
        op->Kind = RDCU_XHCI_CFG_STREAMS_OPEN;
        op->Exact = RDCU_TRUE;
        op->Streams = ((PHCD_URB_OPEN_STREAMS)urb)->NumberOfStreams;
        break;
    case HCD_URB_CLOSE_STATIC_STREAMS:
        op->Kind = RDCU_XHCI_CFG_STREAMS_CLOSE;
        break;
    default:
        return;
    }
    op->Pipe = (RDCU_PIPE *)urb->UrbPipeRequest.PipeHandle;
}

/* Pend one IRP for the thread - a URB, or RESET_PORT; the caller's device
 * reference passes to it. IRQL: <= DISPATCH_LEVEL.
 * No spin lock held on entry; the controller lock is taken for the whole of the
 * queueing or of the refusal's decision. The core may wake work inside
 * the lock. The host releases the lock before completion or parking
 * and drops the reference after the release when it refuses the IRP. */
NTSTATUS HcdCfgQueue(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                     PHCD_DEVICE_PDO pdo, PIRP irp)
{
    KIRQL oldIrql;
    PURB urb;
    PVOID handle;
    PVOID endpoint;
    RDCU_XHCI_CFG_LINK *link;
    RDCU_STATUS status;

    urb = hcdCfgUrbOf(irp);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    irp->Tail.Overlay.DriverContext[1] = irp->Tail.Overlay.DriverContext[0];
    irp->Tail.Overlay.DriverContext[0] = dev;
    irp->Tail.Overlay.DriverContext[2] = pdo;
    link = hcdCfgLink(irp);
    link->Next = NULL;
    link->State = 0;
    status = RdcuXhciCfgSubmitLocked(hc->Ctl, link);
    if (status == RDCU_OK) {
        (VOID)InterlockedIncrement((PLONG)&pdo->UrbsPending);
        IoMarkIrpPending(irp);
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        return STATUS_PENDING;
    }
    irp->Tail.Overlay.DriverContext[0] = irp->Tail.Overlay.DriverContext[1];
    if (status == RDCU_E_KEPT) {
        /* 35-T.6: a URB that passed hcd_urb.c's test as the containment
         * set it - tested before Gone, which the containment's drain sets
         * on a device whose PDO stays listed, and whose refusal would
         * complete STATUS_DEVICE_NOT_CONNECTED. No command runs again in
         * this lifetime, so an abort is answered as one on a departed PDO,
         * and anything else is held (HcdIoHoldUnreadable) under the pipe it
         * names, so that pipe's abort covers it - and, for a stream's,
         * its endpoint's, resolved here while the record is referenced. */
        handle = hcdCfgHeldHandle(urb);
        endpoint = hcdCfgHeldEndpoint(dev, handle);
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        if (urb->UrbHeader.Function == URB_FUNCTION_ABORT_PIPE) {
            HcdIoAbortMark(pdo, irp, urb->UrbPipeRequest.PipeHandle, 0);
            (VOID)HcdIoParkedRelease(pdo, 1);
            urb->UrbHeader.Status = USBD_STATUS_SUCCESS;
            return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
        }
        return HcdIoHoldUnreadable(pdo, irp, urb, handle, endpoint);
    }
    if (status == RDCU_E_GONE) {
        /* The thread has begun freeing the device and has flushed its
         * queued URBs already: one queued now would hold a reference
         * nothing ever returns. Refused at the next tick, not inline. */
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        if (urb == NULL) {
            /* No URB to carry a status, and no client resubmits a port
             * reset from its completion routine: completed now. */
            return HcdCompleteIrp(irp, STATUS_NO_SUCH_DEVICE, 0);
        }
        /* A select that reached the device as it left: on a departed PDO
         * (unlisted before the drain marks the device gone, design record
         * 13 section 10.5) it hands back the held isochronous requests as
         * the departed branch does (HcdIoIsoRelease, section 18.5). A
         * stop's or a reset's drain leaves the PDO listed and is not a
         * departure. No lock is held here. */
        if (urb->UrbHeader.Function == URB_FUNCTION_SELECT_CONFIGURATION &&
            !pdo->Listed) {
            (VOID)HcdIoIsoRelease(pdo);
        }
        return HcdIoRefuseLater(pdo, irp, urb, HCD_USBD_DEVICE_GONE);
    }
    if (status == RDCU_E_REFUSED) {
        /* 37.3: past the shutdown latch no D0 comes to serve it (record 13
         * section 5.8). A URB is refused DEVICE_NOT_RESPONDING at the next
         * tick - never DEVICE_GONE, which a completion would park; a
         * request without one (RESET_PORT, the streams requests) is
         * completed now, as hcdCfgComplete would complete it, since the
         * refusal's DPC reads Argument1 as a URB. */
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        if (urb == NULL) {
            return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
        }
        return HcdIoRefuseLater(pdo, irp, urb,
                                XHCI_USBD_STATUS_DEV_NOT_RESPONDING);
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    (VOID)InterlockedDecrement((PLONG)&dev->Refs);
    if (urb == NULL) {
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    return HcdIoRefuseLater(pdo, irp, urb, USBD_STATUS_INVALID_URB_FUNCTION);
}

/* IRQL: <= DISPATCH_LEVEL (the deferral's cancel routine calls it), no lock
 * held: it completes the IRP. */
static VOID hcdCfgComplete(PHCD_USB_DEVICE dev, PIRP irp, PURB urb,
                           LONG usbd)
{
    PHCD_DEVICE_PDO pdo;

    pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
    if (urb != NULL) {
        urb->UrbHeader.Status = usbd;
        XHCI_DBG_VALUE("hcd: thread URB done, function/status",
                       ((ULONG)urb->UrbHeader.Function << 24) |
                           ((ULONG)usbd & 0x00FFFFFFUL));
        irp->IoStatus.Status = (NTSTATUS)XhciPipeNtStatus((ULONG)usbd);
    } else if (usbd == XHCI_USBD_STATUS_SUCCESS) {
        irp->IoStatus.Status = STATUS_SUCCESS;
    } else if (usbd == HCD_USBD_DEVICE_GONE) {
        irp->IoStatus.Status = STATUS_NO_SUCH_DEVICE;
    } else if (XhciPipeUsbdIsCancel((ULONG)usbd)) {
        irp->IoStatus.Status = STATUS_CANCELLED;
    } else {
        irp->IoStatus.Status = STATUS_UNSUCCESSFUL;
    }
    irp->IoStatus.Information = 0;
    HCD_URB_OUT(irp);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
    (VOID)InterlockedDecrement((PLONG)&dev->Refs);
}

/* IRQL: PASSIVE_LEVEL, no lock on entry. Closing is already set.
 * Detach all owned requests even when there is no powered work pass. */
VOID HcdCfgFlushPdoDeferred(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                            PHCD_DEVICE_PDO pdo)
{
    LIST_ENTRY mine;
    PLIST_ENTRY entry;
    RDCU_DEV *device;
    RDCU_XHCI_CFG_LINK *link;
    PIRP irp;
    KIRQL oldIrql;

    InitializeListHead(&mine);
    device = RdcuXhciDevHandle(dev);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    while ((link = RdcuXhciCfgClaimBindingLocked(device, pdo)) != NULL) {
        if (!RdcuXhciCfgWithdraw(device, link)) {
            break;
        }
        irp = hcdCfgIrp(link);
        InsertTailList(&mine, &irp->Tail.Overlay.ListEntry);
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    while (!IsListEmpty(&mine)) {
        entry = RemoveHeadList(&mine);
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        hcdCfgComplete(dev, irp, hcdCfgUrbOf(irp), HCD_USBD_CANCELED);
    }
}

/*
 * A queued slow URB of a contained controller's device (35-T.6, design
 * record 17 section 4.6), as the containment's drain reaches it: completed
 * DEVICE_GONE it would read STATUS_DEVICE_NOT_CONNECTED while its PDO may
 * still be listed. An abort succeeds, as one on a departed PDO does, its
 * horizon released; anything else is held on its PDO (HcdIoPark), keeping
 * the count in UrbsPending it was queued with, and released as a held
 * request is - cancel, an abort covering it, or the PDO's stop or removal.
 * Where the hold declines, the deferred refusal completes it CANCELLED or
 * DELETE_PENDING. The device reference goes back either way. On the
 * controller thread, or in the stop's drain.
 * IRQL: PASSIVE_LEVEL (the controller thread, or synchronously during the
 * controller's stop, after that thread has been joined, from the core drain).
 * No spin lock held on entry; the controller lock is taken around the endpoint
 * lookup alone and released before the hold, the refusal or the completion.
 */
static VOID hcdCfgHoldUnreadable(PHCD_USB_DEVICE dev, PIRP irp, PURB urb)
{
    PHCD_DEVICE_PDO pdo;
    PVOID handle;
    PVOID endpoint;
    KIRQL oldIrql;

    pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
    if (urb->UrbHeader.Function == URB_FUNCTION_ABORT_PIPE) {
        /* Its horizon was marked at dispatch (hcd_urb.c), so only what
         * that horizon covers is released. */
        (VOID)HcdIoParkedRelease(pdo, 1);
        hcdCfgComplete(dev, irp, urb, XHCI_USBD_STATUS_SUCCESS);
        return;
    }
    /* Its dispatch stamp back, kept across the queue (HcdCfgQueue): an
     * abort submitted after it covers it, whether that abort already ran or
     * runs later; a stamp taken here would put it past an abort already
     * run, held behind it for good. */
    irp->Tail.Overlay.DriverContext[0] = irp->Tail.Overlay.DriverContext[1];
    handle = hcdCfgHeldHandle(urb);
    /* The flush runs before the pipes are freed (HcdCfgDeviceGone). */
    XhciControllerLockAcquire(&dev->Controller->Core->Hc, &oldIrql);
    endpoint = hcdCfgHeldEndpoint(dev, handle);
    XhciControllerLockRelease(&dev->Controller->Core->Hc, oldIrql);
    if (!HcdIoPark(pdo, irp, urb, handle, endpoint, XHCI_PARK_KIND_DEPART,
                   1)) {
        (VOID)HcdIoRefuseLater(pdo, irp, urb, HCD_USBD_CANCELED);
        (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
    }
    (VOID)InterlockedDecrement((PLONG)&dev->Refs);
}

/* IRQL: PASSIVE_LEVEL, power gate held or the thread joined, no spin
 * lock held. The power path has closed admission. */
ULONG HcdCfgShutFlush(PHCD_CONTROLLER hc)
{
    return RdcuXhciCfgFlushAll(hc->Ctl, RDCU_XHCI_CFG_SHUTDOWN);
}

/* ----------------------------------------------------------------------- */
/* SELECT_CONFIGURATION                                                     */
/* ----------------------------------------------------------------------- */

/* An interface record too short for its alternate's pipes is answered with
 * the length it needs, as both shipping usbport binaries answer it (Windows
 * 2000 at image VA 0x2A963, NUSB at 0x2A181; external/reactos/usbport/
 * device.c, USBPORT_InitInterfaceInfo), so a caller that resizes from the
 * returned Length can retry (batch (c)).
 * IRQL: PASSIVE_LEVEL (the thread's pass). Takes no lock of its own, and no spin lock is held
 * by the caller. */
static VOID hcdCfgNeedLength(PUSBD_INTERFACE_INFORMATION ii,
                             const XHCI_PIPE_IFACE *iface)
{
    ii->Length = (USHORT)(FIELD_OFFSET(USBD_INTERFACE_INFORMATION, Pipes) +
                          iface->EndpointCount *
                              sizeof(USBD_PIPE_INFORMATION));
}

/* ----------------------------------------------------------------------- */
/* The selections' host parts (rdc-usb-core's record 0050, section 3.5)     */
/* ----------------------------------------------------------------------- */

/* A selection's carrier, nothing in it yet. Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread). No spin lock held and none taken.
 */
static VOID hcdCfgSelectInit(PXHCI_CFG_SELECT sel)
{
    ULONG i;

    for (i = 0; i < sizeof(*sel); i++) {
        ((PUCHAR)sel)[i] = 0;
    }
}

/*
 * A select's interface entries from `first` up to `end`, the list's bound
 * (XhciPipeSelectListBytes), decoded into `sel` for the core's selection
 * (XHCI_CFG_SELECT; rdc-usb-core's record 0050, question 346) as found and
 * not judged: while an entry's fixed part lies inside the list, its
 * Length, number and alternate, and the pipe entries its Length holds; one
 * whose Length is short of the fixed part or runs past the list's end is
 * marked malformed and ends the decoding, as the walk stops at it. No
 * pipe entry is read. The entries and their pipe answers are one block of
 * the pool (hcdCfgSelectFree). XHCI_USBD_STATUS_SUCCESS, or
 * HCD_USBD_NO_MEMORY with nothing taken (question 1030). Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread); the pool allocation it makes
 * is <= DISPATCH_LEVEL.
 * No spin lock held and none taken.
 */
static LONG hcdCfgSelectDecode(PXHCI_CFG_SELECT sel, PUCHAR first,
                               PUCHAR end, ULONG fixed)
{
    PUSBD_INTERFACE_INFORMATION ii;
    PXHCI_CFG_ENTRY en;
    PUCHAR block;
    PUCHAR p;
    ULONG capacity;
    ULONG count;
    ULONG slots;
    ULONG bytes;
    ULONG i;

    count = 0;
    slots = 0;
    for (p = first; p + fixed <= end; p += ii->Length) {
        ii = (PUSBD_INTERFACE_INFORMATION)p;
        count++;
        if (ii->Length < fixed || p + ii->Length > end) {
            break;
        }
        capacity = (ii->Length - fixed) / sizeof(USBD_PIPE_INFORMATION);
        slots += capacity < XHCI_PIPE_MAX_ENDPOINTS ? capacity
                                                    : XHCI_PIPE_MAX_ENDPOINTS;
    }
    if (count == 0) {
        return XHCI_USBD_STATUS_SUCCESS;
    }
    /* The pipe answers first: they hold a pointer, the entries none. */
    bytes = slots * sizeof(XHCI_CFG_PIPE) + count * sizeof(XHCI_CFG_ENTRY);
    block = (PUCHAR)HcdPoolAlloc(bytes);
    if (block == NULL) {
        return HCD_USBD_NO_MEMORY;
    }
    for (i = 0; i < bytes; i++) {
        block[i] = 0;
    }
    sel->Pipes = (PXHCI_CFG_PIPE)block;
    sel->Entries = (PXHCI_CFG_ENTRY)(block + slots * sizeof(XHCI_CFG_PIPE));
    slots = 0;
    p = first;
    for (i = 0; i < count; i++) {
        ii = (PUSBD_INTERFACE_INFORMATION)p;
        en = &sel->Entries[i];
        en->Length = ii->Length;
        en->Number = ii->InterfaceNumber;
        en->Alternate = ii->AlternateSetting;
        en->Offset = (ULONG)(p - first);
        en->PipeFirst = slots;
        if (ii->Length < fixed || p + ii->Length > end) {
            en->Malformed = 1;
            break;
        }
        en->Capacity = (ii->Length - fixed) / sizeof(USBD_PIPE_INFORMATION);
        slots += en->Capacity < XHCI_PIPE_MAX_ENDPOINTS
                     ? en->Capacity
                     : XHCI_PIPE_MAX_ENDPOINTS;
        p += ii->Length;
    }
    sel->Count = count;
    return XHCI_USBD_STATUS_SUCCESS;
}

/* The block hcdCfgSelectDecode took, if it took one. Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread). No spin lock held and none taken.
 */
static VOID hcdCfgSelectFree(PXHCI_CFG_SELECT sel)
{
    if (sel->Pipes != NULL) {
        HcdPoolFree(sel->Pipes);
        sel->Pipes = NULL;
    }
}

/*
 * The core's answers written into the URB's entries from `first`, exactly
 * as it marks them (rdc-usb-core's record 0050, section 3.5): the handle
 * of each pipe it cleared, written NULL; the interface's outputs it
 * answered; each pipe it answered; and a short entry's Length raised to
 * the size it needs (hcdCfgNeedLength). No other member is written.
 * Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread). No spin lock held and none taken.
 */
static VOID hcdCfgSelectWrite(const XHCI_CFG_SELECT *sel, PUCHAR first)
{
    PUSBD_INTERFACE_INFORMATION ii;
    const XHCI_CFG_ENTRY *en;
    const XHCI_CFG_PIPE *pa;
    XHCI_PIPE_IFACE need;
    ULONG i;
    ULONG e;

    for (i = 0; i < sel->Count; i++) {
        en = &sel->Entries[i];
        ii = (PUSBD_INTERFACE_INFORMATION)(first + en->Offset);
        for (e = 0; e < en->Cleared; e++) {
            ii->Pipes[e].PipeHandle = NULL;
        }
        if (en->Answered) {
            ii->Class = (UCHAR)en->Class;
            ii->SubClass = (UCHAR)en->SubClass;
            ii->Protocol = (UCHAR)en->Protocol;
            ii->InterfaceHandle = HCD_IFACE_COOKIE(en->Number);
            ii->NumberOfPipes = en->NumberOfPipes;
        }
        for (e = 0; e < en->PipesAnswered; e++) {
            pa = &sel->Pipes[en->PipeFirst + e];
            ii->Pipes[e].MaximumPacketSize = (USHORT)pa->MaxPacketSize;
            ii->Pipes[e].EndpointAddress = (UCHAR)pa->Address;
            ii->Pipes[e].Interval = (UCHAR)pa->Interval;
            ii->Pipes[e].PipeType = (USBD_PIPE_TYPE)pa->Type;
            ii->Pipes[e].PipeHandle = (USBD_PIPE_HANDLE)pa->Handle;
        }
        if (en->Needed != 0) {
            need.EndpointCount = en->Needed;
            hcdCfgNeedLength(ii, &need);
        }
    }
}

/* ----------------------------------------------------------------------- */
/* The port reset's upcalls (design record 0060, section 17.3)              */
/* ----------------------------------------------------------------------- */

/* The endpoint descriptor of `pipe` in the configuration `info` gives,
 * as RdcuCfgpPipeDescriptor chooses it: at the alternate the pipe's
 * interface is at now first, then the offset noted at this driver's open
 * of it, then any alternate's (a pipe a function's select made, which
 * RdcuPipeOpen never gave). 1 with *offset, else 0. Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread); takes no lock (the slow
 * queue's gate is closed around the reset and the selects that call it). */
ULONG HcdCfgPipeOffset(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                       const RDCU_DEV_INFO *info, PHCD_PIPE pipe,
                       PULONG offset)
{
    ULONG alt;

    if (info->Config == RDCU_NULL || pipe->Dci >= 32) {
        return 0;
    }
    alt = pipe->Interface < 32 ? dev->Alternate[pipe->Interface] : 0;
    return RdcuCfgpPipeDescriptor(info->Config, info->ConfigLength,
                                  pipe->Interface, alt,
                                  pipe->EndpointAddress,
                                  HcdCfgSlot(hc, dev)->OpenOffset[pipe->Dci],
                                  offset) == RDCU_CFGP_OK;
}

/*
 * Begin (question 1623): each of the device's pipes standing now
 * (dev->Pipes[2..31], the records its clients hold) noted with its
 * endpoint descriptor's offset in RdcuDevInfo's Config, its record and its
 * contract handle (RdcuXhciPipeHandle); nothing else, the slow queue's
 * gate already closed around the reset (HcdIoGateClose). A pipe whose
 * descriptor is not found is not noted, and so not opened again: the core
 * keeps its record as it stands. Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread, inside RdcuDevReset); takes
 * no lock and never waits.
 */
VOID HcdCfgResetBegin(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                      RDCU_DEV *rdev)
{
    PHCD_CFG_SLOT slot;
    RDCU_DEV_INFO info;
    PHCD_PIPE pipe;
    ULONG offset;
    ULONG dci;

    slot = HcdCfgSlot(hc, dev);
    slot->ResetNotes = 0;
    slot->ResetOpened = 0;
    if (RdcuDevInfo(rdev, &info) != RDCU_OK) {
        return;
    }
    for (dci = 2; dci < 32; dci++) {
        pipe = dev->Pipes[dci];
        if (pipe == NULL || !HcdCfgPipeOffset(hc, dev, &info, pipe, &offset)) {
            continue;
        }
        slot->ResetNote[slot->ResetNotes].Offset = offset;
        slot->ResetNote[slot->ResetNotes].Record = (PVOID)pipe;
        slot->ResetNote[slot->ResetNotes].Handle =
            (PVOID)RdcuXhciPipeHandle(pipe);
        slot->ResetNotes++;
    }
}

/*
 * Restore: each interface at a non-zero alternate selected again
 * (RdcuDevSelectAlt, which at the alternate the reset restored sends
 * nothing), then each noted pipe opened again (RdcuPipeOpen); a contract
 * handle or a record that differs from the one noted fails the restore
 * RDCU_E_IO, a promise of the part broken, since no client's handle may
 * change. The first failure ends it. The device is restored whole, once,
 * as RESET_PORT has always restored it. Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread, inside RdcuDevReset); no
 * lock held; may wait inside the device layer's calls.
 */
RDCU_STATUS HcdCfgResetRestore(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                               RDCU_DEV *rdev)
{
    PHCD_CFG_SLOT slot;
    RDCU_DEV_INFO info;
    RDCU_PIPE *handle;
    RDCU_STATUS st;
    ULONG n;
    ULONG i;

    slot = HcdCfgSlot(hc, dev);
    for (n = 0; n < 32; n++) {
        if (dev->Alternate[n] != 0) {
            st = RdcuDevSelectAlt(rdev, n, dev->Alternate[n]);
            if (st != RDCU_OK) {
                return st;
            }
        }
    }
    if (RdcuDevInfo(rdev, &info) != RDCU_OK) {
        return RDCU_E_GONE;
    }
    for (i = 0; i < slot->ResetNotes; i++) {
        handle = RDCU_NULL;
        st = RdcuPipeOpen(rdev, info.Config + slot->ResetNote[i].Offset,
                          &handle);
        if (st != RDCU_OK) {
            return st;
        }
        /* The open fences a pipe whose streams the reset kept (contract
         * 0.49, its record 0123), and only RdcuPipeStreamsClose lifts that,
         * which this driver does not use: its own close of the streams would
         * leave the pipe refusing every transfer. While they are open the
         * submit refuses the pipe without the fence too. No submit passes
         * before the reset's end. */
        ((PHCD_PIPE_HOST)(PVOID)handle)->Fenced = 0;
        slot->ResetNote[i].Opened = (PVOID)handle;
        slot->ResetOpened = i + 1;
        if ((PVOID)handle != slot->ResetNote[i].Handle ||
            (PVOID)RdcuXhciPipe(handle) != slot->ResetNote[i].Record) {
            XHCI_DBG_VALUE("hcd: reset port, restored handle changed, note",
                           i);
            return RDCU_E_IO;
        }
    }
    return RDCU_OK;
}

/* End: the notes cleared. On a failure nothing is closed here: before End
 * the core has left every pipe of the device unopened and paused, those
 * Restore opened included, and asked the device's cycle, and it reports
 * the device absent inside the call after End, its PDOs' removal
 * following as for any absence (rdc-usb-core's xhci_adapt_dev.c,
 * XhciAdaptDevReset); a close of a paused pipe would drain what the cycle
 * tears down. Thread only.
 * IRQL: PASSIVE_LEVEL (the controller thread, inside RdcuDevReset); no
 * lock held; never waits. */
VOID HcdCfgResetEnd(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                    RDCU_STATUS status)
{
    PHCD_CFG_SLOT slot;

    UNREFERENCED_PARAMETER(status);
    slot = HcdCfgSlot(hc, dev);
    slot->ResetNotes = 0;
    slot->ResetOpened = 0;
}

/* The kits' interface and pipe entries are the layouts the pure unit
 * writes (rdcu_hcd_cfgpure.h), and its statuses are the core's. */
C_ASSERT(sizeof(RDCU_CFGP_PIPE_INFO) == sizeof(USBD_PIPE_INFORMATION));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, Interval) ==
         FIELD_OFFSET(USBD_PIPE_INFORMATION, Interval));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, PipeType) ==
         FIELD_OFFSET(USBD_PIPE_INFORMATION, PipeType));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, PipeHandle) ==
         FIELD_OFFSET(USBD_PIPE_INFORMATION, PipeHandle));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, MaximumTransferSize) ==
         FIELD_OFFSET(USBD_PIPE_INFORMATION, MaximumTransferSize));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, PipeFlags) ==
         FIELD_OFFSET(USBD_PIPE_INFORMATION, PipeFlags));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, InterfaceHandle) ==
         FIELD_OFFSET(USBD_INTERFACE_INFORMATION, InterfaceHandle));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, NumberOfPipes) ==
         FIELD_OFFSET(USBD_INTERFACE_INFORMATION, NumberOfPipes));
C_ASSERT(FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, Pipes) ==
         FIELD_OFFSET(USBD_INTERFACE_INFORMATION, Pipes));
C_ASSERT(RDCU_CFGP_USBD_INVALID_PARAMETER == HCD_USBD_INVALID_PARAMETER);
C_ASSERT(RDCU_CFGP_USBD_BUFFER_TOO_SMALL == HCD_USBD_BUFFER_TOO_SMALL);
C_ASSERT(RDCU_CFGP_USBD_SUCCESS == XHCI_USBD_STATUS_SUCCESS);

/* The configuration handle a select returns and SELECT_INTERFACE quotes:
 * the device for a device PDO, the PDO itself for a function, so a
 * sibling's handle is refused.
 * IRQL: any. Takes no lock of its own. */
static USBD_CONFIGURATION_HANDLE hcdCfgHandle(PHCD_USB_DEVICE dev,
                                              PHCD_DEVICE_PDO pdo)
{
    return pdo->Function ? (USBD_CONFIGURATION_HANDLE)pdo
                         : (USBD_CONFIGURATION_HANDLE)dev;
}

/* IRQL: PASSIVE_LEVEL inside the generic select path, no lock held or
 * acquired. The direct carrier has no function, mask or composite record.
 * Queued selects supply their own source. */
void HcdCfgSelectSource(struct _HCD_CONTROLLER *hc,
                        struct _HCD_USB_DEVICE *dev, RDCU_U32 *function,
                        RDCU_U32 *mask, const RDCU_U8 **record,
                        RDCU_U32 *recordLength)
{
    UNREFERENCED_PARAMETER(hc);
    UNREFERENCED_PARAMETER(dev);
    *function = 0;
    *mask = 0;
    *record = RDCU_NULL;
    *recordLength = 0;
}

/* The streams request completed, its PDO's and device's counts given back,
 * once the device's gate is open again (design record 0060, step W4), so
 * that a completion routine's next transfer is not held behind it. Thread
 * only; IRQL: PASSIVE_LEVEL; no spin lock held. */
static VOID hcdCfgStreamsEnd(PHCD_USB_DEVICE dev, PHCD_DEVICE_PDO pdo,
                             PIRP irp)
{
    HCD_URB_OUT(irp);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
    (VOID)InterlockedDecrement((PLONG)&dev->Refs);
}

/* IRQL: DISPATCH_LEVEL with the cancel lock on entry. Release it before
 * taking the controller lock. Only the owner of the detached wrapper
 * may complete it, with neither lock held. */
static VOID NTAPI hcdCfgWorkCancel(PDEVICE_OBJECT object, PIRP irp)
{
    PHCD_USB_DEVICE dev;
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    RDCU_BOOL withdrawn;

    UNREFERENCED_PARAMETER(object);
    IoReleaseCancelSpinLock(irp->CancelIrql);
    dev = (PHCD_USB_DEVICE)irp->Tail.Overlay.DriverContext[0];
    hc = dev->Controller;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    withdrawn = RdcuXhciCfgWithdraw(RdcuXhciDevHandle(dev), hcdCfgLink(irp));
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    if (withdrawn) {
        hcdCfgComplete(dev, irp, hcdCfgUrbOf(irp), HCD_USBD_CANCELED);
    }
}

/* IRQL: PASSIVE_LEVEL, device gate held, no spin lock. Ref takes and
 * drops PdoListLock. The referenced record survives a swap. */
static RDCU_STATUS hcdCfgWorkComposite(PHCD_CONTROLLER hc, RDCU_DEV *device,
                                       PHCD_USB_DEVICE dev,
                                       RDCU_XHCI_CFG_PREP *prep)
{
    PHCD_COMP_RECORD rec;
    RDCU_STATUS status;

    rec = HcdCompRecordRef(hc, dev);
    status = RDCU_OK;
    if (rec != NULL) {
        status = RdcuXhciCfgCopyComposite(device, prep, rec->Bytes, rec->Length);
        HcdCompRecordRelease(rec);
    }
    return status;
}

/* IRQL: PASSIVE_LEVEL, device gate held, no spin lock. Marshal a
 * function's request into its existing selection carrier. */
static RDCU_STATUS hcdCfgWorkFunction(PHCD_CFG_WORK work, PURB urb,
                                      PHCD_DEVICE_PDO pdo,
                                      RDCU_XHCI_CFG_PREP *prep)
{
    struct _URB_SELECT_CONFIGURATION *sc;
    PXHCI_CFG_SELECT sel;
    PUCHAR end;
    ULONG fixed;
    LONG answer;

    sc = &urb->UrbSelectConfiguration;
    sel = &work->Direct;
    hcdCfgSelectInit(sel);
    fixed = FIELD_OFFSET(USBD_INTERFACE_INFORMATION, Pipes);
    if (sc->ConfigurationDescriptor != NULL) {
        if ((ULONG)sc->Interface.Length < fixed) {
            work->First.Length = sc->Interface.Length;
            work->First.Malformed = 1;
            sel->FirstShort = 1;
            sel->Count = 1;
            sel->Entries = &work->First;
        } else {
            end = (PUCHAR)&sc->Interface +
                  XhciPipeSelectListBytes(
                      (ULONG)urb->UrbHeader.Length,
                      (ULONG)FIELD_OFFSET(struct _URB_SELECT_CONFIGURATION,
                                          Interface),
                      (ULONG)sc->Interface.Length, fixed);
            answer = hcdCfgSelectDecode(sel, (PUCHAR)&sc->Interface, end,
                                        fixed);
            if (answer != XHCI_USBD_STATUS_SUCCESS) {
                prep->ExactStatus = (RDCU_U32)answer;
                return RDCU_E_NOMEM;
            }
        }
    }
    sel->Config = (const UCHAR *)sc->ConfigurationDescriptor;
    sel->Function = work->Op.Function;
    sel->InterfaceMask = work->Op.InterfaceMask;
    sel->FirstInterface = pdo->Func.FirstInterface;
    prep->DirectSelect = sel;
    return RDCU_OK;
}

/* IRQL: PASSIVE_LEVEL, device gate held, no spin lock. Keep the walk and
 * its refusal/writeback ahead of RdcuDevSelectConfig. */
static RDCU_STATUS hcdCfgWorkConfig(PHCD_CFG_WORK work, PURB urb,
                                    RDCU_XHCI_CFG_PREP *prep)
{
    struct _URB_SELECT_CONFIGURATION *sc;
    RDCU_CFGP_SELECT *s;
    RDCU_CFGP_ENTRY en;
    ULONG more;
    ULONG e;
    ULONG n;

    sc = &urb->UrbSelectConfiguration;
    s = &work->Config;
    s->Config = (const UCHAR *)sc->ConfigurationDescriptor;
    s->List = (PUCHAR)&sc->Interface;
    s->HeaderLength = (ULONG)urb->UrbHeader.Length;
    s->ListOffset = (ULONG)FIELD_OFFSET(struct _URB_SELECT_CONFIGURATION,
                                       Interface);
    XHCI_DBG_VALUE("hcd: select, URB length", urb->UrbHeader.Length);
    XHCI_DBG_VALUE("hcd: select, ConfigurationDescriptor",
                   (ULONG)(ULONG_PTR)sc->ConfigurationDescriptor);
    if (RdcuCfgpSelectWalk(s) != RDCU_CFGP_OK) {
        XHCI_DBG_VALUE("hcd: select refused, entry/verdict",
                       (s->Count << 8) | s->Verdict);
        RdcuCfgpSelectWrite(s, RDCU_CFGP_PHASE_WALK, NULL, 0);
        prep->ExactStatus = (RDCU_U32)RdcuCfgpUsbd(s->Verdict);
        return RDCU_E_PARAM;
    }
    if (s->Config != NULL) {
        XHCI_DBG_VALUE("hcd: select, first interface length/number/alternate",
                       ((ULONG)sc->Interface.Length << 16) |
                           ((ULONG)sc->Interface.InterfaceNumber << 8) |
                           sc->Interface.AlternateSetting);
        work->Pairs = (PUCHAR)HcdPoolAlloc(2 * s->Count);
        if (work->Pairs == NULL) {
            prep->ExactStatus = (RDCU_U32)HCD_USBD_NO_MEMORY;
            return RDCU_E_NOMEM;
        }
        (VOID)RdcuCfgpSelectPairs(s, work->Pairs, 2 * s->Count);
    }
    work->Walked = 1;
    prep->Config = s->Config;
    prep->ConfigLength = s->Config != NULL ? s->Total : 0;
    prep->Pairs = work->Pairs;
    prep->PairCount = s->Count;
    prep->OffsetCount = s->Endpoints;
    prep->Offsets = work->Offsets;
    n = 0;
    if (s->Endpoints <= XHCI_PIPE_MAX_ENDPOINTS) {
        for (more = RdcuCfgpSelectFirst(s, &en); more;
             more = RdcuCfgpSelectNext(s, &en)) {
            for (e = 0; e < en.Iface.EndpointCount; e++) {
                work->Offsets[n++] = en.Iface.EndpointOffset[e];
            }
        }
    } else {
        prep->OffsetCount = XHCI_PIPE_MAX_ENDPOINTS + 1;
    }
    return RDCU_OK;
}

/* IRQL: PASSIVE_LEVEL, device gate held, no spin lock. Capture the old
 * endpoints' descriptor offsets for possible reopen after rollback. */
static RDCU_STATUS hcdCfgWorkInterface(PHCD_CONTROLLER hc,
                                       PHCD_USB_DEVICE dev,
                                       PHCD_DEVICE_PDO pdo,
                                       PHCD_CFG_WORK work, PURB urb,
                                       RDCU_XHCI_CFG_PREP *prep)
{
    struct _URB_SELECT_INTERFACE *si;
    RDCU_CFGP_IFSEL *s;
    RDCU_DEV_INFO info;
    PHCD_PIPE pipe;
    ULONG dci;

    si = &urb->UrbSelectInterface;
    if (dev->Selected == NULL || dev->ConfigValue == 0 ||
        si->ConfigurationHandle != hcdCfgHandle(dev, pdo)) {
        XHCI_DBG_VALUE("hcd: select interface refused, handle/selected",
                       ((si->ConfigurationHandle != hcdCfgHandle(dev, pdo))
                            ? 0x100UL : 0UL) |
                           ((dev->Selected == NULL) ? 0x10UL : 0UL) |
                           ((dev->ConfigValue == 0) ? 1UL : 0UL));
        prep->ExactStatus = (RDCU_U32)HCD_USBD_INVALID_PARAMETER;
        return RDCU_E_PARAM;
    }
    s = &work->Iface;
    s->Info = (PRDCU_CFGP_IFACE_INFO)&si->Interface;
    if (RdcuDevInfo(work->Op.Device, &info) == RDCU_OK) {
        s->Config = info.Config;
        s->ConfigLength = info.ConfigLength;
    }
    s->Function = work->Op.Function;
    s->InterfaceMask = work->Op.InterfaceMask;
    if (RdcuCfgpIfaceJudge(s) != RDCU_CFGP_OK) {
        XHCI_DBG_VALUE("hcd: select interface refused, length/number/alt",
                       (s->Length << 16) | (s->Number << 8) | s->Alternate);
        RdcuCfgpIfaceWrite(s, RDCU_CFGP_PHASE_WALK, NULL, 0);
        prep->ExactStatus = (RDCU_U32)RdcuCfgpUsbd(s->Verdict);
        return RDCU_E_PARAM;
    }
    if ((ULONG)urb->UrbHeader.Length <
        FIELD_OFFSET(struct _URB_SELECT_INTERFACE, Interface) + s->Length) {
        XHCI_DBG_VALUE("hcd: select interface, URB header short, header/length",
                       ((ULONG)urb->UrbHeader.Length << 16) | s->Length);
    }
    RdcuCfgpIfaceWrite(s, RDCU_CFGP_PHASE_CLEAR, NULL, 0);
    work->Walked = 1;
    prep->Interface = s->Number;
    prep->Alternate = s->Alternate;
    prep->Offsets = s->Iface.EndpointOffset;
    prep->OffsetCount = s->Iface.EndpointCount;
    prep->RestoreOffsets = work->OldOffsets;
    for (dci = 2; dci < 32; dci++) {
        pipe = dev->Pipes[dci];
        if (pipe != NULL && pipe->Interface == s->Number &&
            HcdCfgPipeOffset(hc, dev, &info, pipe, &work->OldOffsets[dci])) {
            prep->RestoreMask |= 1UL << dci;
        }
    }
    return RDCU_OK;
}

/* IRQL: PASSIVE_LEVEL, device gate held, no spin lock. Selection answers
 * are written before the gate opens, when the returned handles are live. */
static VOID hcdCfgWorkSelectWrite(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                                  PHCD_DEVICE_PDO pdo, PHCD_CFG_WORK work,
                                  PURB urb, const RDCU_XHCI_CFG_PREP *prep,
                                  const RDCU_XHCI_CFG_RESULT *result)
{
    RDCU_CFGP_ANSWER answers[RDCU_XHCI_CFG_ANSWERS];
    PHCD_PIPE pipe;
    ULONG phase;
    ULONG i;
    ULONG dci;

    if (prep->DirectSelect != NULL) {
        hcdCfgSelectWrite(&work->Direct,
                          (PUCHAR)&urb->UrbSelectConfiguration.Interface);
        if (work->Direct.Handle == XHCI_CFG_HANDLE_NULL) {
            urb->UrbSelectConfiguration.ConfigurationHandle = NULL;
        } else if (work->Direct.Handle == XHCI_CFG_HANDLE_SET) {
            urb->UrbSelectConfiguration.ConfigurationHandle =
                hcdCfgHandle(dev, pdo);
        }
        hcdCfgSelectFree(&work->Direct);
    } else if (work->Walked) {
        if (work->Op.Kind == RDCU_XHCI_CFG_SELECT_CONFIG && result->Selected) {
            for (dci = 0; dci < 32; dci++) {
                HcdCfgSlot(hc, dev)->OpenOffset[dci] = 0;
            }
        }
        for (i = 0; i < result->Count; i++) {
            pipe = RdcuXhciPipe(result->Handles[i]);
            answers[i].MaxPacketSize = pipe->MaxPacketSize;
            answers[i].Address = pipe->EndpointAddress;
            answers[i].Interval = pipe->Interval;
            answers[i].Type = pipe->TransferType;
            answers[i].Handle = pipe;
        }
        for (i = 0; i < RDCU_XHCI_CFG_ANSWERS; i++) {
            dci = result->OpenedDci[i];
            if (dci != 0 && dci < 32) {
                HcdCfgSlot(hc, dev)->OpenOffset[dci] = result->OpenedOffsets[i];
            }
        }
        phase = result->Status == RDCU_OK ? RDCU_CFGP_PHASE_DONE :
                                          RDCU_CFGP_PHASE_FAILED;
        if (work->Op.Kind == RDCU_XHCI_CFG_SELECT_CONFIG) {
            RdcuCfgpSelectWrite(&work->Config, phase, answers, result->Count);
            switch (RdcuCfgpSelectHandle(&work->Config, phase)) {
            case RDCU_CFGP_HANDLE_SET:
                urb->UrbSelectConfiguration.ConfigurationHandle = dev;
                break;
            case RDCU_CFGP_HANDLE_NULL:
                urb->UrbSelectConfiguration.ConfigurationHandle = NULL;
                break;
            }
        } else {
            for (dci = 2; dci < 32; dci++) {
                if ((result->Restored & (1UL << dci)) != 0) {
                    HcdCfgSlot(hc, dev)->OpenOffset[dci] = work->OldOffsets[dci];
                }
            }
            if (phase == RDCU_CFGP_PHASE_DONE) {
                RdcuCfgpIfaceWrite(&work->Iface, phase, answers, result->Count);
                XHCI_DBG_VALUE("hcd: interface selected, number/alt",
                               (work->Iface.Number << 8) | work->Iface.Alternate);
            } else {
                XHCI_DBG_VALUE("hcd: select interface failed, USBD status",
                               result->ExactStatus);
            }
        }
    }
    if (work->Pairs != NULL) {
        HcdPoolFree(work->Pairs);
        work->Pairs = NULL;
    }
}

/* IRQL: PASSIVE_LEVEL, device gate held, no spin lock. Keep the two
 * stream clients' different output layouts and status conventions. */
static VOID hcdCfgWorkStreamsWrite(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                                   PHCD_DEVICE_PDO pdo, PHCD_CFG_WORK work,
                                   PURB urb, const RDCU_XHCI_CFG_RESULT *r)
{
    PRDCU_STREAMS_REQUEST rq;
    PHCD_URB_OPEN_STREAMS open;
    PHCD_STREAM_INFO info;
    PVOID handles[RDCU_STREAMS_MAX + 1];
    PVOID *opened;
    ULONG i;
    ULONG bytes;
    KIRQL oldIrql;

    if (urb == NULL) {
        rq = (PRDCU_STREAMS_REQUEST)
            IoGetCurrentIrpStackLocation(work->Irp)->Parameters.Others.Argument1;
        opened = NULL;
        if (r->StreamsReason == RDCU_STREAMS_SUCCESS &&
            work->Op.Kind == RDCU_XHCI_CFG_STREAMS_OPEN) {
            for (i = 1; i <= r->Count; i++) {
                handles[i] = RdcuXhciPipe(r->Handles[i]);
            }
            opened = handles;
        }
        work->Irp->IoStatus.Status = (NTSTATUS)RdcuSextRequestWrite(
            rq, r->StreamsReason, dev->Gone, r->StreamFlags, r->Count, opened);
        work->Irp->IoStatus.Information = 0;
        return;
    }
    if (r->StreamsReason == RDCU_STREAMS_SUCCESS) {
        if (work->Op.Kind == RDCU_XHCI_CFG_STREAMS_OPEN) {
            open = (PHCD_URB_OPEN_STREAMS)urb;
            XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
            bytes = hc->Core->Xstat.CommandBytes;
            XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
            if (bytes == 0) {
                bytes = RDCU_POLICY_DEFAULT_BYTES;
            }
            info = open->Streams;
            for (i = 0; i < r->Count; i++) {
                info[i].PipeHandle = RdcuXhciPipe(r->Handles[i + 1]);
                info[i].StreamID = i + 1;
                info[i].MaximumTransferSize = bytes;
                info[i].PipeFlags = 0;
            }
            hc->Core->Counters.UsbdxStreamOpens++;
        } else {
            hc->Core->Counters.UsbdxStreamCloses++;
        }
    }
    if (XhciUsbdxNoteWanted((ULONG)InterlockedIncrement((PLONG)&pdo->NoteStreams),
                            XHCI_USBDX_NOTE_STREAMS_MAX)) {
        XhciLogNote(&hc->Core->Hc,
                    work->Op.Kind == RDCU_XHCI_CFG_STREAMS_CLOSE ?
                        "usbdx.close" : "usbdx.open",
                    XhciUsbdxNoteStreams(work->Endpoint, r->StreamsReason,
                                         work->Op.Streams, r->Count));
    }
    if (r->StreamsReason != RDCU_STREAMS_SUCCESS) {
        (VOID)InterlockedIncrement((PLONG)&hc->Core->Counters.UsbdxStreamRefused);
        XhciLogNote(&hc->Core->Hc, "usbdx.streams",
                    ((ULONG)urb->UrbHeader.Function << 24) |
                        ((r->StreamsReason & 0xFFUL) << 16) |
                        (work->Op.Streams & 0xFFFFUL));
    }
    work->Irp->Tail.Overlay.DriverContext[3] = (PVOID)(ULONG_PTR)
        XhciUsbdxStreamsUsbd(r->StreamsReason, dev->Gone);
}

/* IRQL: DISPATCH_LEVEL for DEFER/CLAIM, controller lock held.
 * PREPARE/FINISH/SETTLE run at PASSIVE_LEVEL inside the device gate,
 * with no spin lock held on entry or return. PREPARE briefly takes the
 * controller lock to read pipe ownership. Composite lookup takes PdoListLock.
 * A cancel routine releases the cancel lock before the controller lock. */
RDCU_STATUS RdcuSvcXhciCfgPrepare(RDCU_HOST *host, RDCU_XHCI_CFG_OP *op,
                                 RDCU_U32 phase, RDCU_XHCI_CFG_PREP *prep,
                                 const RDCU_XHCI_CFG_RESULT *result)
{
    PHCD_CONTROLLER hc;
    PHCD_CFG_WORK work;
    PHCD_USB_DEVICE dev;
    PHCD_DEVICE_PDO pdo;
    PHCD_PIPE pipe;
    PURB urb;
    PIRP irp;
    KIRQL oldIrql;
    RDCU_STATUS status;

    hc = (PHCD_CONTROLLER)host;
    irp = (PIRP)op->Cookie;
    work = &hc->CfgWork;
    pdo = (PHCD_DEVICE_PDO)op->Binding;
    if (phase == RDCU_XHCI_CFG_DEFER) {
        if (pdo->Closing) {
            return RDCU_E_REFUSED;
        }
        (VOID)IoSetCancelRoutine(irp, hcdCfgWorkCancel);
        if (irp->Cancel && IoSetCancelRoutine(irp, NULL) != NULL) {
            return RDCU_E_CANCELLED;
        }
        return RDCU_OK;
    }
    if (phase == RDCU_XHCI_CFG_CLAIM) {
        return IoSetCancelRoutine(irp, NULL) != NULL ? RDCU_OK : RDCU_E_BUSY;
    }
    dev = RdcuXhciDev(op->Device);
    urb = hcdCfgUrbOf(irp);
    if (phase == RDCU_XHCI_CFG_FINISH) {
        switch (op->Kind) {
        case RDCU_XHCI_CFG_SELECT_CONFIG:
        case RDCU_XHCI_CFG_SELECT_IFACE:
            hcdCfgWorkSelectWrite(hc, dev, pdo, work, urb, prep, result);
            break;
        case RDCU_XHCI_CFG_STREAMS_OPEN:
        case RDCU_XHCI_CFG_STREAMS_CLOSE:
            hcdCfgWorkStreamsWrite(hc, dev, pdo, work, urb, result);
            break;
        }
        return RDCU_OK;
    }
    if (phase == RDCU_XHCI_CFG_SETTLE) {
        HcdStreamsDeclDrop(hc, pdo, dev,
                           op->Kind == RDCU_XHCI_CFG_SELECT_CONFIG,
                           result->Status == RDCU_OK ? 1UL : 0UL,
                           result->Status == RDCU_OK ? prep->Interface : 0);
        return RDCU_OK;
    }
    /* Early refusals reach FINISH too, including the short function entry.
     * Start with an empty carrier, no completed walk and no owned pairs. */
    RtlZeroMemory(work, sizeof(*work));
    work->Op = *op;
    work->Irp = irp;
    if (op->Function && (op->Kind == RDCU_XHCI_CFG_SELECT_CONFIG ||
                         op->Kind == RDCU_XHCI_CFG_SELECT_IFACE)) {
        status = hcdCfgWorkComposite(hc, op->Device, dev, prep);
        if (status != RDCU_OK) {
            return status;
        }
    }
    if (op->Kind == RDCU_XHCI_CFG_SELECT_CONFIG) {
        return op->Function ? hcdCfgWorkFunction(work, urb, pdo, prep) :
                              hcdCfgWorkConfig(work, urb, prep);
    }
    if (op->Kind == RDCU_XHCI_CFG_SELECT_IFACE) {
        return hcdCfgWorkInterface(hc, dev, pdo, work, urb, prep);
    }
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    pipe = RdcuXhciPipe(prep->LivePipe);
    work->Endpoint = pipe != NULL ? pipe->EndpointAddress : 0UL;
    if (pipe != NULL && !HcdPdoOwnsPipe(pdo, dev, pipe)) {
        prep->LivePipe = RDCU_NULL;
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    if (op->Kind == RDCU_XHCI_CFG_ABORT && prep->LivePipe != RDCU_NULL) {
        HcdIoPipeLatch(hc, dev, pipe);
    }
    if (op->Kind == RDCU_XHCI_CFG_STREAMS_OPEN && urb != NULL) {
        prep->StreamFlags = HcdStreamsDeclTake(
            hc, pdo, dev, ((PHCD_URB_OPEN_STREAMS)urb)->PipeHandle);
    }
    return RDCU_OK;
}

/* IRQL: PASSIVE_LEVEL, gate open and no spin lock. Finish or park the
 * sole owned request, returning its device reference by the old path. */
void RdcuSvcXhciCfgDone(RDCU_HOST *host, void *cookie,
                       const RDCU_XHCI_CFG_RESULT *result)
{
    PIRP irp;
    PURB urb;
    PHCD_DEVICE_PDO pdo;
    PHCD_USB_DEVICE dev;
    LONG usbd;

    UNREFERENCED_PARAMETER(host);
    irp = (PIRP)cookie;
    urb = hcdCfgUrbOf(irp);
    dev = (PHCD_USB_DEVICE)irp->Tail.Overlay.DriverContext[0];
    pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
    if (result->StreamsDispatched && urb != NULL) {
        usbd = (LONG)(ULONG_PTR)irp->Tail.Overlay.DriverContext[3];
    } else if (result->FlushReason == RDCU_XHCI_CFG_SHUTDOWN) {
        usbd = XHCI_USBD_STATUS_DEV_NOT_RESPONDING;
    } else if (result->Status == RDCU_E_GONE ||
               result->FlushReason == RDCU_XHCI_CFG_UNREADABLE) {
        usbd = HCD_USBD_DEVICE_GONE;
    } else if (result->ExactStatus != 0) {
        usbd = (LONG)result->ExactStatus;
    } else {
        usbd = (LONG)RdcuWsvcStatusUsbd((RDCU_WSVC_I32)result->Status);
    }
    if (result->FlushReason == RDCU_XHCI_CFG_UNREADABLE && urb != NULL) {
        hcdCfgHoldUnreadable(dev, irp, urb);
    } else if (result->StreamsDispatched && urb == NULL) {
        hcdCfgStreamsEnd(dev, pdo, irp);
    } else {
        hcdCfgComplete(dev, irp, urb, usbd);
    }
}
