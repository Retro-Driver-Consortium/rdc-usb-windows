/*
 * usbdi.c - Windows 2000 / XP (x86 and x64): the USB devices (and the
 * functions of composite devices) USBNT has no driver of its own for are
 * reported on the USBNT device bus with the ids Windows' hub driver gives
 * them (USB\VID_v&PID_p&REV_r, USB\Class_c&SubClass_s&Prot_p, &MI_nn), and
 * their drivers - Windows' own (printers, serial adapters, HID devices,
 * modems, Bluetooth, ...) and vendors' - talk to them through the USB
 * driver interface: URBs (IOCTL_INTERNAL_USB_SUBMIT_URB), the port
 * requests and the USBDI bus interface.  UsbPdo=2 gives every device but
 * the hubs to Windows' drivers, UsbPdo=0 none.
 *
 * Transfers run on the core's pipes asynchronously; data goes through
 * contiguous buffers below 4 GB (a cache refilled by the worker), in 64 KB
 * pieces for bulk and interrupt pipes.  Configuration and pipe changes run
 * in the worker.
 */

/* rdcuehci.sys (design record 0016, section 4.2): this driver's host and
   the kit's gaps in place of USBNT's headers and the XP kit's; the
   composite split is rdcuxhci.sys's (xhci_func.h; question 241). */
#include "rdcu_ehci_usbdi.h"
#include "xhci_func.h"
#include "xhci_xport.h"
#include "rdcu_usbid.h"

#define UD_TAG          0x44555355      /* 'USUD' */
#define UD_PIPES        32
#define UD_ISO_INFLIGHT 8
#define UD_ISO_DRAINING 2
#define UD_CHUNK        0x10000

#ifndef USBD_STATUS_DEVICE_GONE
#define USBD_STATUS_DEVICE_GONE ((USBD_STATUS)0xC0007000L)
#endif
#ifndef USBD_STATUS_CANCELED
#define USBD_STATUS_CANCELED ((USBD_STATUS)0xC0010000L)
#endif

/* ------------------------------------------------------------------ */
/* Objects                                                              */
/* ------------------------------------------------------------------ */

typedef struct _UD_FUNC UD_FUNC;

typedef struct _UD_PIPE {
    RDCU_PIPE      *P;                  /* rdcuehci.sys: the core's pipe (P2), NULL while closed */
    const UCHAR    *Ep;                 /* rdcuehci.sys: its endpoint descriptor in the device's configuration */
    USHORT          MaxPacket;          /* rdcuehci.sys: wMaxPacketSize's bits 10:0 */
    UCHAR           DirIn;
    UCHAR           Interval;
    UD_FUNC        *F;
    UCHAR           Addr;
    UCHAR           Type;
    UCHAR           If;
    UCHAR           Used;
    UCHAR           Abort;              /* 1: worker cancel requested, 2: ISO cancel draining */
    UCHAR           Pad[3];
    ULONG           MaxXfer;
    LIST_ENTRY      Wait;               /* requests not on the wire yet */
    ULONG           Active;             /* core submissions on the wire */
    ULONG           IsoMaxPackets;
    ULONG           IsoMaxPacketBytes;
} UD_PIPE;

typedef struct _UD_IFACE {              /* what SELECT_* hands out as the interface handle */
    UD_FUNC        *F;
    UCHAR           Num;
    UCHAR           Alt;
} UD_IFACE;

struct _UD_FUNC {
    UD_FUNC        *Next;
    RDCU_EHCI_DEV  *Dev;                /* NULL once the device is gone */
    ULONG           Gen;
    UCHAR           DevIndex;
    UCHAR           First, Count;       /* interfaces of a function of a composite device */
    BOOLEAN         Whole;              /* the whole device */
    BOOLEAN         Dead;               /* unplugged (or the port cycled) */
    BOOLEAN         Started;
    BOOLEAN         Resetting;          /* device-wide queue gate during physical reset */
    BOOLEAN         ResetFailed;        /* no transfers until a successful reset */
    BOOLEAN         Suspended;          /* function D3: no new transfers */
    BOOLEAN         GoneReported;       /* the bus relations no longer have it */
    BOOLEAN         NameDone;           /* the device node's name was looked at */
    UCHAR           ChildNames;         /* composite device: times the names of usbccgp's functions were set */
    ULONG           StartedAt;
    UCHAR           Config;             /* configuration value selected, 0 = none */
    UCHAR           Speed;
    PDEVICE_OBJECT  Pdo;
    LONG            Pending;            /* requests not completed */
    BOOLEAN         Retiring;           /* REMOVE seen; pending work retains function */
    /* rdcuehci.sys: a devnode kept across its controller's stop (issue
       0018; design record 0016, section 14): stopped by PnP and not
       removed, and dormant while its device is away */
    BOOLEAN         PnpStopped;
    BOOLEAN         Dormant;
    BOOLEAN         Ghost;              /* rdcuehci.sys: started with its device gone (RdcuEhciGhostUrb) */
    BOOLEAN         RemoveSeen;         /* rdcuehci.sys: a REMOVE since it last started with its device */
    LIST_ENTRY      GhostHeld;          /* rdcuehci.sys: a ghost's held transfers, under UdLock */
    BOOLEAN         GhostClosed;        /* rdcuehci.sys: its STOP or removal drained it; holds no more, under UdLock */
    RDCU_EHCI_PLACE Place;              /* rdcuehci.sys: its controller's PCI location and port path */
    UCHAR           DevDesc[18];
    UCHAR          *Cfg;                /* configuration descriptor as the function sees it */
    ULONG           CfgLen;
    UCHAR          *DevCfg;             /* rdcuehci.sys: the device's, whole, as the core chose it */
    ULONG           DevCfgLen;
    UCHAR           ConfigValue;        /* rdcuehci.sys: the configuration the core chose */
    char            Product[48];
    char            Serial[32];
    char            Mfg[32];
    UCHAR           Port, RootPort, HcIndex, Depth;
    UD_IFACE        Iface[32];
    UD_PIPE         Pipe[UD_PIPES];
    XHCI_FUNC       Fn;                 /* a function of a composite device: its interfaces (XhciFuncSplit) */
    XHCI_XPORT      Xport;              /* rdcuehci.sys: its storage transport, decided at its making (record 0079) */
};

typedef struct _UD_BUF {
    struct _UD_BUF *Next;
    UCHAR          *Va;
    ULONG           Pa;
    ULONG           Size;
    int             Class;
} UD_BUF;

typedef struct _UD_REQ {
    RDCU_XFER       X;                  /* rdcuehci.sys: the contract's transfer (RdcuXferSubmit) */
    LIST_ENTRY      Link;
    PIRP            Irp;
    PURB            Urb;
    UD_FUNC        *F;
    UD_PIPE        *Pipe;               /* NULL: default control pipe */
    UCHAR          *Client;             /* the caller's buffer (system address) */
    ULONG           Len, Done, Seg;
    UCHAR           In;
    UCHAR           OnWire;
    UCHAR           Ctl;                /* control transfer */
    UCHAR           Synth;              /* 2: cancelled while on the default pipe */
    UCHAR           CancelSeen;         /* the cancel routine ran and left the IRP to the completion */
    UD_BUF         *Buf;
    UCHAR           Setup[8];
    RDCU_ISO_PACKET *Iso;
    ULONG           IsoCount, IsoNext, IsoActive, IsoFrame;
    USBD_STATUS     IsoStatus;
} UD_REQ;

typedef struct _UD_ISO_PIECE {
    RDCU_XFER       X;
    UD_REQ         *Req;
    UD_BUF         *Buf;
    ULONG           First;
} UD_ISO_PIECE;

/* the default control pipe is the device's: one queue per device for all its functions */
typedef struct _UD_EP0 {
    LIST_ENTRY      Wait;
    UD_REQ         *Active;
    BOOLEAN         Retry;
    BOOLEAN         Reset;              /* a control transfer failed (stall): the worker resets the pipe first */
} UD_EP0;

static KSPIN_LOCK UdLock;
/* rdcuehci.sys: RdcuEhciLinkAppendAll moves LIST_ENTRYs (issue 0022). */
typedef char UdLinkLayout[(sizeof(RDCU_EHCI_LINK) == sizeof(LIST_ENTRY) &&
                           FIELD_OFFSET(RDCU_EHCI_LINK, Flink) == FIELD_OFFSET(LIST_ENTRY, Flink) &&
                           FIELD_OFFSET(RDCU_EHCI_LINK, Blink) == FIELD_OFFSET(LIST_ENTRY, Blink)) ? 1 : -1];
static BOOLEAN UdInit;
static LIST_ENTRY Cancelled;            /* IRPs the cancel routine finished: the worker completes them */
static UD_FUNC *Funcs;
static void ReapRetired(void);
static UD_EP0 Ep0[RDCU_EHCI_DEV_MAX];
static void PipeClose(UD_FUNC *F, UD_PIPE *P);        /* rdcuehci.sys */
static void XportOf(RDCU_EHCI_DEV *Dev, BOOLEAN Whole, const XHCI_FUNC *Fn, XHCI_XPORT *Out);  /* rdcuehci.sys */
static int PipeOpenAgain(RDCU_EHCI_DEV *Dev, UD_PIPE *P);
static ULONG WinBuild;
static volatile LONG Kick;              /* the worker has queued work to look at */
/* A SELECT_CONFIGURATION in progress (design record 0016, section 15): set
   and cleared by SelectConfig with the core's mutex held; while it is set,
   Job queues every job instead of running it at once, so that a completion
   that runs inside the selection (a pipe's drain finishing an active
   transfer) cannot start a nested selection or open pipes in it. */
static volatile LONG UdSelecting;

/* functions to create on the next BusRelations */
typedef struct _UD_WANT {
    UCHAR   Dev, First, Count, Whole;
    ULONG   Gen;
    XHCI_FUNC Fn;                       /* a function: its interfaces (XhciFuncSplit) */
} UD_WANT;
#define UD_MAX_WANT 32
static UD_WANT Want[UD_MAX_WANT];
static int NWant;

/* ------------------------------------------------------------------ */
/* Buffers (contiguous, below 4 GB, never across 64 KB for bulk)        */
/* ------------------------------------------------------------------ */

static const ULONG BufSize[3] = { 0x1000, 0x10000, 0x40000 };
static const int BufMin[3] = { 16, 4, 0 };
static const int BufKeep[3] = { 64, 16, 4 };
static UD_BUF *BufFree[3];
static int BufCount[3], BufNeed[3];
static UD_BUF *BufDrop;

static int BufClass(ULONG Size)
{
    int c;

    for (c = 0; c < 3; c++) {
        if (Size <= BufSize[c]) {
            return c;
        }
    }
    return -1;
}

/* UdLock held */
static UD_BUF *BufGet(ULONG Size)
{
    int c = BufClass(Size);
    UD_BUF *b;

    if (c < 0) {
        return NULL;
    }
    b = BufFree[c];
    if (b == NULL) {
        BufNeed[c]++;
        Kick = 1;
        return NULL;
    }
    BufFree[c] = b->Next;
    BufCount[c]--;
    return b;
}

static void BufPut(UD_BUF *b)
{
    if (BufCount[b->Class] >= BufKeep[b->Class]) {
        b->Next = BufDrop;
        BufDrop = b;
        Kick = 1;
        return;
    }
    b->Next = BufFree[b->Class];
    BufFree[b->Class] = b;
    BufCount[b->Class]++;
}

/* worker (PASSIVE_LEVEL) */
static void BufRefill(void)
{
    KIRQL irql;
    int c;

    for (c = 0; c < 3; c++) {
        for (;;) {
            PHYSICAL_ADDRESS hi;
            UD_BUF *b;
            BOOLEAN more;
            KeAcquireSpinLock(&UdLock, &irql);
            more = BufCount[c] < BufMin[c] + BufNeed[c] && BufCount[c] < BufKeep[c];
            KeReleaseSpinLock(&UdLock, irql);
            if (!more) {
                break;
            }
            b = (UD_BUF *)ExAllocatePoolWithTag(NonPagedPool, sizeof(*b), UD_TAG);
            if (b == NULL) {
                break;
            }
            /* MmAllocateContiguousMemorySpecifyCache is registered by no
               Windows 98 (wdm9x.csv), and EHCI has no 64 KB rule for a
               transfer's pages (EHCI 1.0, section 3.5): contiguous memory
               below 4 GB, as the host's own (design record 0016, section 4.2) */
            hi.QuadPart = 0xFFFFFFFF;
            b->Va = (UCHAR *)MmAllocateContiguousMemory(BufSize[c], hi);
            if (b->Va == NULL) {
                ExFreePool(b);
                UsbLog(LOG_ERR, "usbdi: no contiguous memory for a %u byte buffer\n", BufSize[c]);
                break;
            }
            b->Pa = MmGetPhysicalAddress(b->Va).LowPart;
            b->Size = BufSize[c];
            b->Class = c;
            KeAcquireSpinLock(&UdLock, &irql);
            b->Next = BufFree[c];
            BufFree[c] = b;
            BufCount[c]++;
            KeReleaseSpinLock(&UdLock, irql);
        }
        KeAcquireSpinLock(&UdLock, &irql);
        BufNeed[c] = 0;
        KeReleaseSpinLock(&UdLock, irql);
    }
    for (;;) {
        UD_BUF *b;
        KeAcquireSpinLock(&UdLock, &irql);
        b = BufDrop;
        if (b != NULL) {
            BufDrop = b->Next;
        }
        KeReleaseSpinLock(&UdLock, irql);
        if (b == NULL) {
            break;
        }
        /* a controller whose halt was not proven may still reach it: kept
           for the run (rdc-usb-core record 0015) */
        if (RdcuEhciDmaKept()) {
            continue;
        }
        MmFreeContiguousMemory(b->Va);
        ExFreePool(b);
    }
}

/* ------------------------------------------------------------------ */
/* Completion                                                           */
/* ------------------------------------------------------------------ */

static USBD_STATUS UsbdStatus(LONG St, UD_FUNC *F)
{
    switch (St) {
    case USB_OK:        return USBD_STATUS_SUCCESS;
    case USB_ERR_STALL: return USBD_STATUS_STALL_PID;
    case USB_ERR_BABBLE: return USBD_STATUS_BABBLE_DETECTED;
    case USB_ERR_TIMEOUT: return USBD_STATUS_DEV_NOT_RESPONDING;
    case USB_ERR_NODEV: return USBD_STATUS_DEVICE_GONE;
    case USB_ERR_ABORTED: return (F->Dead || F->Dev == NULL) ? USBD_STATUS_DEVICE_GONE : USBD_STATUS_CANCELED;
    case USB_ERR_NOMEM: return USBD_STATUS_INSUFFICIENT_RESOURCES;
    case USB_ERR_PARAM: return USBD_STATUS_INVALID_PARAMETER;
    default:            return USBD_STATUS_XACT_ERROR;
    }
}

static NTSTATUS NtStatusOf(USBD_STATUS U)
{
    /* first: on 98 SE and ME the cancelled status is 0x00010000, which
       carries no error bit (design record 0016, section 4.2) */
    if (U == USBD_STATUS_CANCELED) {
        return STATUS_CANCELLED;
    }
    if (USBD_SUCCESS(U)) {
        return STATUS_SUCCESS;
    }
    if (U == USBD_STATUS_DEVICE_GONE) {
        return STATUS_NO_SUCH_DEVICE;
    }
    if (U == USBD_STATUS_INSUFFICIENT_RESOURCES) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    if (U == USBD_STATUS_INVALID_PARAMETER || U == USBD_STATUS_INVALID_URB_FUNCTION ||
        U == USBD_STATUS_INVALID_PIPE_HANDLE) {
        return STATUS_INVALID_PARAMETER;
    }
    return STATUS_UNSUCCESSFUL;
}

/* IRQL: DISPATCH_LEVEL, UdLock held. The caller completes the IRPs
   after letting go of the lock. */
static void Finish(UD_REQ *r, USBD_STATUS U, PLIST_ENTRY Done)
{
    PURB u = r->Urb;
    PIRP irp = r->Irp;

    u->UrbHeader.Status = U;
    if (UsbDebugLevel >= LOG_TRACE) {
        UsbLog(LOG_TRACE, "usbdi: irp %p done %x%s\n", irp, U, r->CancelSeen ? " (cancelled)" : "");
    }
    if (r->IsoCount) {
        u->UrbIsochronousTransfer.TransferBufferLength = r->Done;
        if (r->OnWire) {
            u->UrbIsochronousTransfer.StartFrame = r->IsoFrame;
        }
    } else if (u->UrbHeader.Function == URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER) {
        u->UrbBulkOrInterruptTransfer.TransferBufferLength = r->Done;
    } else {
        u->UrbControlTransfer.TransferBufferLength = r->Done;
    }
    if (r->Buf != NULL) {
        BufPut(r->Buf);
        r->Buf = NULL;
    }
    irp->IoStatus.Status = NtStatusOf(U);
    irp->IoStatus.Information = 0;
    if (!r->CancelSeen && IoSetCancelRoutine(irp, NULL) == NULL && irp->Cancel) {
        /* the cancel routine is about to run: it completes the IRP (UdLock orders the two) */
        irp->Tail.Overlay.DriverContext[0] = (PVOID)(ULONG_PTR)-1;
    } else {
        irp->Tail.Overlay.DriverContext[0] = NULL;
        InsertTailList(Done, &irp->Tail.Overlay.ListEntry);
    }
    InterlockedDecrement(&r->F->Pending);
    ExFreePool(r);
}

static void CompleteList(PLIST_ENTRY Done)
{
    while (!IsListEmpty(Done)) {
        PIRP irp = CONTAINING_RECORD(RemoveHeadList(Done), IRP, Tail.Overlay.ListEntry);
        if (UsbDebugLevel >= LOG_TRACE) {
            UsbLog(LOG_TRACE, "usbdi: irp %p completed\n", irp);
        }
        IoCompleteRequest(irp, IO_NO_INCREMENT);
    }
}

/* Stop submitting a URB's tail. Its accepted pieces still own their
   buffers and borrows of the parent until their callbacks run.
   IRQL: DISPATCH_LEVEL, UdLock held. */
static void IsoEnd(UD_REQ *r, USBD_STATUS U, PLIST_ENTRY Done)
{
    if (r->IsoNext < r->IsoCount) {
        RemoveEntryList(&r->Link);
        r->IsoNext = r->IsoCount;
    }
    if (r->IsoStatus == USBD_STATUS_SUCCESS || U == USBD_STATUS_DEVICE_GONE ||
        (U == USBD_STATUS_CANCELED && r->IsoStatus != USBD_STATUS_DEVICE_GONE)) {
        r->IsoStatus = U;
    }
    if (r->IsoActive == 0) {
        /* Every packet failed: the request itself failed (usb.h, record
           0294). Windows XP's usbaudio.sys, told of success, takes its
           lock twice for such a request and stops the system. */
        if (r->IsoStatus == USBD_STATUS_SUCCESS && r->IsoCount != 0 &&
            r->Urb->UrbIsochronousTransfer.ErrorCount == r->IsoCount) {
            r->IsoStatus = USBD_STATUS_ISOCH_REQUEST_FAILED;
        }
        Finish(r, r->IsoStatus, Done);
    }
}

/* IRQL: DISPATCH_LEVEL, UdLock held. */
static void DrainPipeWait(UD_PIPE *P, USBD_STATUS U, PLIST_ENTRY Done)
{
    while (!IsListEmpty(&P->Wait)) {
        UD_REQ *r = CONTAINING_RECORD(P->Wait.Flink, UD_REQ, Link);

        if (r->IsoCount != 0) {
            IsoEnd(r, U, Done);
        } else {
            RemoveEntryList(&r->Link);
            Finish(r, U, Done);
        }
    }
}

/* Hold back new pieces until the cancelled submissions return.
   IRQL: DISPATCH_LEVEL, UdLock held. The request form cannot call back. */
static void CancelIsoPipe(UD_PIPE *P)
{
    P->Abort = 0;
    if (P->P != NULL && P->Active != 0 && P->F->Dev != NULL && P->F->Dev->Live) {
        P->Abort = UD_ISO_DRAINING;
        (void)RdcuXferCancelRequest(P->P);
    }
}

static void PumpIso(UD_FUNC *F, UD_PIPE *P, PLIST_ENTRY Done);

/* IRQL: <= DISPATCH_LEVEL, UdLock not held on entry. */
static void IsoDone(RDCU_XFER *X)
{
    UD_ISO_PIECE *piece = (UD_ISO_PIECE *)X->Context;
    UD_REQ *r = piece->Req;
    UD_FUNC *f = r->F;
    UD_PIPE *p = r->Pipe;
    struct _URB_ISOCH_TRANSFER *t = &r->Urb->UrbIsochronousTransfer;
    LIST_ENTRY done;
    KIRQL irql;
    USBD_STATUS u;
    ULONG i;

    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    u = UsbdStatus(X->Status, f);
    if (piece->First == 0) {
        r->IsoFrame = X->StartFrame;
    }
    for (i = 0; i < X->PacketCount; i++) {
        const RDCU_ISO_PACKET *pk = &X->Packets[i];
        USBD_ISO_PACKET_DESCRIPTOR *d = &t->IsoPacket[piece->First + i];

        d->Status = pk->Status == USB_OK ? USBD_STATUS_SUCCESS : USBD_STATUS_XACT_ERROR;
        if (r->In) {
            d->Length = pk->Actual;
            if (pk->Actual != 0) {
                RtlCopyMemory(r->Client + d->Offset, piece->Buf->Va + pk->Offset, pk->Actual);
            }
        }
        r->Done += pk->Actual;
        if (pk->Status != USB_OK) {
            t->ErrorCount++;
        }
    }
    BufPut(piece->Buf);
    ExFreePool(piece);
    r->IsoActive--;
    p->Active--;
    if (u == USBD_STATUS_XACT_ERROR) {
        u = USBD_STATUS_ISOCH_REQUEST_FAILED;
    }
    if (u != USBD_STATUS_SUCCESS || r->IsoNext == r->IsoCount) {
        IsoEnd(r, u, &done);
    }
    if (p->Abort == UD_ISO_DRAINING && p->Active == 0) {
        p->Abort = 0;
    }
    PumpIso(f, p, &done);
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    if (Kick) {
        OsWakeWorker();
    }
}

/* IRQL: DISPATCH_LEVEL, UdLock held. FALSE leaves the URB at the head
   for a retry by the worker or a completion on the pipe. */
static BOOLEAN StartIso(UD_REQ *r, PLIST_ENTRY Done)
{
    UD_PIPE *p = r->Pipe;
    const USBD_ISO_PACKET_DESCRIPTOR *packets = r->Urb->UrbIsochronousTransfer.IsoPacket;
    ULONG first = r->IsoNext;
    ULONG base = packets[first].Offset;
    ULONG limit = r->F->Dev->MaxXfer;
    ULONG n = 0, len = 0;
    UD_BUF *buf;
    UD_ISO_PIECE *piece;
    RDCU_XFER *x;
    int st;

    if (limit == 0 || limit > UD_CHUNK) {
        limit = UD_CHUNK;
    }
    while (first + n < r->IsoCount && (p->IsoMaxPackets == 0 || n < p->IsoMaxPackets)) {
        RDCU_ISO_PACKET *pk = &r->Iso[first + n];

        if (pk->Length > limit - len) {
            break;
        }
        pk->Offset = packets[first + n].Offset - base;
        len += pk->Length;
        n++;
    }
    if (n == 0) {
        IsoEnd(r, USBD_STATUS_INVALID_PARAMETER, Done);
        return TRUE;
    }
    buf = BufGet(len);
    if (buf == NULL) {
        return FALSE;
    }
    piece = (UD_ISO_PIECE *)ExAllocatePoolWithTag(NonPagedPool, sizeof(*piece), UD_TAG);
    if (piece == NULL) {
        BufPut(buf);
        IsoEnd(r, USBD_STATUS_INSUFFICIENT_RESOURCES, Done);
        return TRUE;
    }
    piece->Req = r;
    piece->Buf = buf;
    piece->First = first;
    x = &piece->X;
    RtlZeroMemory(x, sizeof(*x));
    x->Pipe = p->P;
    x->Buffer = buf->Va;
    x->DevAddr = buf->Pa;
    x->Length = len;
    x->Direction = r->In ? RDCU_DIR_IN : RDCU_DIR_OUT;
    x->Packets = r->Iso + first;
    x->PacketCount = n;
    x->StartPolicy = RDCU_ISO_ASAP;
    x->Flags = RDCU_XFER_SHORT_OK;
    x->Complete = IsoDone;
    x->Context = piece;
    if (!r->In && len != 0) {
        RtlCopyMemory(buf->Va, r->Client + base, len);
    }
    st = RdcuXferSubmit(x->Pipe, x);
    if (st != USB_OK) {
        ExFreePool(piece);
        BufPut(buf);
        if (st == USB_ERR_BUSY) {
            if (p->Active == 0) {
                Kick = 1;   /* no callback from this pipe can retry the submit */
            }
            return FALSE;
        }
        IsoEnd(r, UsbdStatus(st, r->F), Done);
        return TRUE;
    }
    r->OnWire = 1;
    r->IsoActive++;
    p->Active++;
    r->IsoNext += n;
    if (r->IsoNext == r->IsoCount) {
        RemoveEntryList(&r->Link);
    }
    return TRUE;
}

/* Keep the head linked while it has unsent pieces. That gives the pieces
   of an URB first use of the pipe's next ASAP positions and lets a drain
   find the tail even while earlier pieces are on the wire.
   IRQL: DISPATCH_LEVEL, UdLock held. */
static void PumpIso(UD_FUNC *F, UD_PIPE *P, PLIST_ENTRY Done)
{
    while (P->Abort == 0 && P->Active < UD_ISO_INFLIGHT && !IsListEmpty(&P->Wait)) {
        UD_REQ *r = CONTAINING_RECORD(P->Wait.Flink, UD_REQ, Link);

        if (F->Resetting) {
            return;
        }
        if (F->Dead || F->Dev == NULL || !F->Dev->Live || P->P == NULL) {
            IsoEnd(r, USBD_STATUS_DEVICE_GONE, Done);
        } else if (F->ResetFailed || F->Suspended) {
            IsoEnd(r, USBD_STATUS_XACT_ERROR, Done);
        } else if (!StartIso(r, Done)) {
            return;
        }
    }
}

static BOOLEAN StartReq(UD_REQ *r);

/* The next requests of a pipe (or a device's control pipe) go on the
   wire. IRQL: DISPATCH_LEVEL, UdLock held. */
static void Pump(UD_FUNC *F, UD_PIPE *P, PLIST_ENTRY Done)
{
    PLIST_ENTRY wait = P ? &P->Wait : &Ep0[F->DevIndex].Wait;

    if (P != NULL && P->Type == USB_EP_ISOCH) {
        PumpIso(F, P, Done);
        return;
    }
    while (!IsListEmpty(wait)) {
        UD_REQ *r = CONTAINING_RECORD(wait->Flink, UD_REQ, Link);
        if (P ? P->Active != 0
              : (Ep0[r->F->DevIndex].Active != NULL || Ep0[r->F->DevIndex].Reset)) {
            return;
        }
        if (r->F->Dead || r->F->Dev == NULL) {
            RemoveEntryList(&r->Link);
            Finish(r, USBD_STATUS_DEVICE_GONE, Done);
            continue;
        }
        if (!StartReq(r)) {
            return;                         /* no buffer yet, or the core uses the control pipe */
        }
        RemoveEntryList(&r->Link);
        if (r->OnWire == 2) {               /* failed at once */
            Finish(r, UsbdStatus(r->X.Status, r->F), Done);
        }
    }
}

/* IRQL: <= DISPATCH_LEVEL, UdLock not held on entry. */
static void XferDone(RDCU_XFER *X)
{
    UD_REQ *r = (UD_REQ *)X->Context;
    UD_FUNC *f = r->F;
    UD_PIPE *p = r->Pipe;
    LIST_ENTRY done;
    KIRQL irql;
    ULONG got = X->Actual;
    USBD_STATUS u;

    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    r->OnWire = 0;
    if (p != NULL) {
        p->Active--;
    } else if (Ep0[f->DevIndex].Active == r) {
        Ep0[f->DevIndex].Active = NULL;
    }
    /* a stall leaves the default pipe halted on xHCI: it is reset (in the worker) before the next request,
       as UsbControl does for the core's own requests */
    if (r->Ctl && (X->Status == USB_ERR_STALL || X->Status == USB_ERR_IO || X->Status == USB_ERR_BABBLE)) {
        Ep0[f->DevIndex].Reset = TRUE;
        Kick = 1;
    }
    u = UsbdStatus(X->Status, f);
    if (r->In && got != 0) {
        RtlCopyMemory(r->Client + r->Done, r->Buf->Va + (r->Ctl ? 64 : 0), got);
    }
    r->Done += got;
    if (u == USBD_STATUS_SUCCESS && !r->Ctl && got == r->Seg && r->Done < r->Len) {
        /* the next piece of a long bulk / interrupt transfer */
        if (StartReq(r) && r->OnWire == 2) {
            Finish(r, UsbdStatus(r->X.Status, f), &done);
        } else if (!r->OnWire) {
            InsertHeadList(&p->Wait, &r->Link);         /* waits for its turn again */
        }
    } else {
        if (u == USBD_STATUS_STALL_PID && p != NULL) {
            u = USBD_STATUS_STALL_PID;
        }
        Finish(r, u, &done);
    }
    Pump(f, p, &done);
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    if (Kick) {
        OsWakeWorker();
    }
}

/*
 * Puts a request (its next piece) on the wire. IRQL: DISPATCH_LEVEL,
 * UdLock held. FALSE: it has to wait
 * (no buffer yet, the control pipe is busy).  OnWire = 1 on the wire, 2 failed at once.
 */
static BOOLEAN StartReq(UD_REQ *r)
{
    UD_FUNC *f = r->F;
    RDCU_EHCI_DEV *dev = f->Dev;
    RDCU_XFER *x = &r->X;
    int st;

    if (f->Resetting) return FALSE;
    if (f->ResetFailed || f->Suspended) {
        r->X.Status = USB_ERR_IO;
        r->OnWire = 2;
        return TRUE;
    }
    if (dev == NULL || !dev->Live) {      /* rdcuehci.sys: absent (RdcuSvcDevAbsent) */
        r->X.Status = USB_ERR_NODEV;
        r->OnWire = 2;
        return TRUE;
    }
    RtlZeroMemory(x, sizeof(*x));
    x->Complete = XferDone;
    x->Context = r;
    x->Flags = RDCU_XFER_SHORT_OK;      /* rdcuehci.sys: a short IN ends the transfer, as on the seam */
    if (r->Ctl) {
        if (Ep0[f->DevIndex].Active != NULL) {
            return FALSE;
        }
        if (r->Buf == NULL && (r->Buf = BufGet(64 + r->Len)) == NULL) {
            return FALSE;
        }
        RtlCopyMemory(x->Setup, r->Setup, 8);
        if (!r->In && r->Len) {
            RtlCopyMemory(r->Buf->Va + 64, r->Client, r->Len);
        }
        /* rdcuehci.sys: the default pipe's client transfer (P6) */
        x->Pipe = RdcuDevPipe0(dev->Handle);
        x->Buffer = r->Buf->Va + 64;
        x->DevAddr = r->Buf->Pa + 64;
        x->Length = r->Len;
        x->Direction = r->In ? RDCU_DIR_IN : RDCU_DIR_OUT;
        st = RdcuXferSubmit(x->Pipe, x);
        if (st == USB_ERR_BUSY) {
            Ep0[f->DevIndex].Retry = TRUE;      /* the core's own control transfer: the worker tries again */
            Kick = 1;
            return FALSE;
        }
        if (st == USB_OK) {
            Ep0[f->DevIndex].Active = r;
            r->OnWire = 1;
        } else {
            x->Status = st;
            r->OnWire = 2;
        }
        return TRUE;
    }
    {
        ULONG maxp = r->Pipe->MaxPacket ? r->Pipe->MaxPacket : 8;
        ULONG hcmax = dev->MaxXfer ? dev->MaxXfer : UD_CHUNK;
        ULONG seg = r->Len - r->Done;
        if (r->Buf == NULL && (r->Buf = BufGet(seg > UD_CHUNK ? UD_CHUNK : (seg ? seg : 1))) == NULL) {
            return FALSE;
        }
        if (seg > r->Buf->Size) {
            seg = r->Buf->Size;
        }
        if (seg > hcmax) {
            seg = hcmax;
        }
        if (seg < r->Len - r->Done) {
            seg -= seg % maxp;              /* every piece but the last is whole packets */
        }
        r->Seg = seg;
        if (!r->In && seg) {
            RtlCopyMemory(r->Buf->Va, r->Client + r->Done, seg);
        }
        x->Pipe = r->Pipe->P;
        x->Buffer = r->Buf->Va;
        x->DevAddr = r->Buf->Pa;
        x->Length = seg;
        x->Direction = r->In ? RDCU_DIR_IN : RDCU_DIR_OUT;
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        /* The private fixture URB requests the core's terminating-packet
         * policy on the final piece. The sink is USB 46F4:5A50, endpoint 1. */
        if (!r->In && r->Pipe->Type == USB_EP_BULK && r->Pipe->Addr == 1 &&
            seg != 0 && seg == r->Len - r->Done &&
            dev->DevDesc[8] == 0xf4 && dev->DevDesc[9] == 0x46 &&
            dev->DevDesc[10] == 0x50 && dev->DevDesc[11] == 0x5a &&
            (r->Urb->UrbBulkOrInterruptTransfer.TransferFlags & 0x80000000UL)) {
            x->Flags |= RDCU_XFER_ZERO_PACKET;
        }
#endif
    }
    st = (x->Pipe != NULL) ? RdcuXferSubmit(x->Pipe, x) : USB_ERR_NODEV;
    if (st == USB_OK) {
        r->Pipe->Active++;
        r->OnWire = 1;
    } else {
        x->Status = st;
        r->OnWire = 2;
    }
    return TRUE;
}

/* ------------------------------------------------------------------ */
/* Cancel                                                               */
/* ------------------------------------------------------------------ */

/* IRQL: DISPATCH_LEVEL, the cancel spin lock is held on entry. */
static VOID NTAPI CancelIrp(PDEVICE_OBJECT Dev, PIRP Irp)
{
    UD_REQ *r;
    LIST_ENTRY done;
    KIRQL irql;
    BOOLEAN complete = FALSE;

    (void)Dev;
    IoReleaseCancelSpinLock(Irp->CancelIrql);
    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    r = (UD_REQ *)Irp->Tail.Overlay.DriverContext[0];
    if (UsbDebugLevel >= LOG_TRACE) {
        UsbLog(LOG_TRACE, "usbdi: cancel irp %p req %p wire %d\n", Irp, r,
               (r != NULL && r != (UD_REQ *)(ULONG_PTR)-1) ? r->OnWire : -1);
    }
    if (r == (UD_REQ *)(ULONG_PTR)-1) {
        complete = TRUE;                    /* finished meanwhile, left to us */
    } else if (r != NULL) {
        if (r->IsoCount != 0) {
            if (r->IsoActive != 0) {
                r->CancelSeen = 1;
                if (r->Pipe->Abort == 0) {
                    r->Pipe->Abort = 1;
                }
            }
            IsoEnd(r, USBD_STATUS_CANCELED, &done);
            complete = Irp->Tail.Overlay.DriverContext[0] == (PVOID)(ULONG_PTR)-1;
            Kick = 1;
        } else if (!r->OnWire) {
            RemoveEntryList(&r->Link);
            Finish(r, USBD_STATUS_CANCELED, &done);
            complete = Irp->Tail.Overlay.DriverContext[0] == (PVOID)(ULONG_PTR)-1;
        } else {
            /* on the wire: the worker takes it off, the completion completes the IRP */
            r->CancelSeen = 1;
            if (r->Pipe != NULL) {
                r->Pipe->Abort = 1;
            } else {
                Ep0[r->F->DevIndex].Retry = TRUE;
                r->Synth = 2;
            }
            Kick = 1;
        }
    }
    /* never completed here, inside IoCancelIrp: usbccgp's timeout (and usbport's behaviour) expect the
       completion to come afterwards - completed in IoCancelIrp, usbccgp completes the IRP a second time */
    /* rdcuehci.sys: moved by RdcuEhciLinkAppendAll, the entry never given
       to InsertTailList as RemoveHeadList(...) (issue 0022) */
    RdcuEhciLinkAppendAll((RDCU_EHCI_LINK *)&Cancelled, (RDCU_EHCI_LINK *)&done);
    if (complete) {
        InsertTailList(&Cancelled, &Irp->Tail.Overlay.ListEntry);
    }
    if (!IsListEmpty(&Cancelled)) {
        Kick = 1;
    }
    KeReleaseSpinLock(&UdLock, irql);
    if (Kick) {
        OsWakeWorker();
    }
}

/* ------------------------------------------------------------------ */
/* Submitting                                                           */
/* ------------------------------------------------------------------ */

static UCHAR *ClientBuffer(PVOID Buf, PMDL Mdl)
{
    if (Mdl != NULL) {
        /* the kit's Safe form calls MmMapLockedPagesSpecifyCache, which no
           Windows 98 registers (design record 0016, section 4.2) */
        return (UCHAR *)MmGetSystemAddressForMdl(Mdl);
    }
    return (UCHAR *)Buf;
}

static NTSTATUS Queue(UD_REQ *r)
{
    UD_FUNC *f = r->F;
    LIST_ENTRY done;
    KIRQL irql;
    PIRP irp = r->Irp;
    PLIST_ENTRY wait;

    InitializeListHead(&done);
    InterlockedIncrement(&f->Pending);
    IoMarkIrpPending(irp);
    irp->Tail.Overlay.DriverContext[0] = r;
    /* rdcuehci.sys: queued and the cancel routine set under UdLock, so a
       cancel never finds the request off its queue; a cancel already past
       its routine runs once UdLock is let go and finds it queued
       (RdcuEhciQueueCancel) */
    KeAcquireSpinLock(&UdLock, &irql);
    wait = r->Pipe ? &r->Pipe->Wait : &Ep0[f->DevIndex].Wait;
    InsertTailList(wait, &r->Link);
    IoSetCancelRoutine(irp, CancelIrp);
    if (RdcuEhciQueueCancel(irp->Cancel, irp->Cancel && IoSetCancelRoutine(irp, NULL) != NULL)
        == RDCU_EHCI_QUEUE_UNDO) {
        RemoveEntryList(&r->Link);
        irp->Tail.Overlay.DriverContext[0] = NULL;
        KeReleaseSpinLock(&UdLock, irql);
        r->Urb->UrbHeader.Status = USBD_STATUS_CANCELED;
        InterlockedDecrement(&f->Pending);
        ExFreePool(r);
        irp->IoStatus.Status = STATUS_CANCELLED;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        return STATUS_PENDING;
    }
    if (UsbDebugLevel >= LOG_TRACE) {
        UsbLog(LOG_TRACE, "usbdi: dev %u irp %p urb %x ep %02x len %u setup %02x %02x %02x%02x %02x%02x\n", f->DevIndex,
               irp, r->Urb->UrbHeader.Function, r->Pipe ? r->Pipe->Addr : 0, r->Len, r->Setup[0], r->Setup[1],
               r->Setup[3], r->Setup[2], r->Setup[7], r->Setup[6]);
    }
    Pump(f, r->Pipe, &done);
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    if (Kick) {
        OsWakeWorker();
    }
    return STATUS_PENDING;
}

static NTSTATUS Fail(PIRP Irp, PURB Urb, USBD_STATUS U)
{
    if (UsbDebugLevel >= LOG_TRACE) {
        UsbLog(LOG_TRACE, "usbdi: irp %p urb %x failed %x\n", Irp, Urb->UrbHeader.Function, U);
    }
    Urb->UrbHeader.Status = U;
    Irp->IoStatus.Status = NtStatusOf(U);
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return NtStatusOf(U);
}

static NTSTATUS Succeed(PIRP Irp, PURB Urb)
{
    if (UsbDebugLevel >= LOG_TRACE) {
        UsbLog(LOG_TRACE, "usbdi: irp %p urb %x done at once\n", Irp, Urb->UrbHeader.Function);
    }
    Urb->UrbHeader.Status = USBD_STATUS_SUCCESS;
    Irp->IoStatus.Status = STATUS_SUCCESS;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static UD_REQ *NewReq(UD_FUNC *F, PIRP Irp, PURB Urb, ULONG Iso)
{
    UD_REQ *r = (UD_REQ *)ExAllocatePoolWithTag(NonPagedPool, sizeof(UD_REQ) + Iso * sizeof(RDCU_ISO_PACKET), UD_TAG);

    if (r != NULL) {
        RtlZeroMemory(r, sizeof(*r));
        InitializeListHead(&r->Link);       /* rdcuehci.sys: a removal before the insert is harmless */
        r->F = F;
        r->Irp = Irp;
        r->Urb = Urb;
        if (Iso) {
            r->Iso = (RDCU_ISO_PACKET *)(r + 1);
            r->IsoCount = Iso;
        }
    }
    return r;
}

/* a control transfer on the device's default pipe */
/* IRQL: <= DISPATCH_LEVEL; no lock held. Takes UdLock when queuing. */
static NTSTATUS Control(UD_FUNC *F, PIRP Irp, PURB Urb, UCHAR Type, UCHAR Req, USHORT Value, USHORT Index,
                        PVOID Buf, PMDL Mdl, ULONG Len, BOOLEAN In)
{
    UD_REQ *r;

    if (Len > 0x10000 - 64) {
        return Fail(Irp, Urb, USBD_STATUS_INVALID_PARAMETER);
    }
    /* The split gives the function one filtered copy of the enumeration
       configuration, presented at index zero (record 0016, sections 5 and 8). */
    if (!F->Whole && In && Type == 0 && Req == USB_REQ_GET_DESCRIPTOR && Value == (USB_DT_CONFIG << 8) &&
        F->Cfg != NULL) {
        UCHAR *dst = ClientBuffer(Buf, Mdl);
        ULONG n = Len < F->CfgLen ? Len : F->CfgLen;
        if (dst == NULL) {
            return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
        }
        RtlCopyMemory(dst, F->Cfg, n);
        Urb->UrbControlTransfer.TransferBufferLength = n;
        return Succeed(Irp, Urb);
    }
    /* A whole-device function sees the enumeration choice at index zero
       while its value is active. Use DevCfg because a client's selection
       can free the core's Dev->Config (record 0016, section 15). */
    if (F->Whole && In && Type == 0 && Req == USB_REQ_GET_DESCRIPTOR && Value == (USB_DT_CONFIG << 8) &&
        F->Dev->ConfigValue == F->ConfigValue &&
        F->Dev->ConfigIndex != 0 && F->DevCfg != NULL) {
        UCHAR *dst = ClientBuffer(Buf, Mdl);
        ULONG n = Len < F->DevCfgLen ? Len : F->DevCfgLen;
        if (dst == NULL) {
            return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
        }
        RtlCopyMemory(dst, F->DevCfg, n);
        Urb->UrbControlTransfer.TransferBufferLength = n;
        return Succeed(Irp, Urb);
    }
    r = NewReq(F, Irp, Urb, 0);
    if (r == NULL) {
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    r->Ctl = 1;
    r->In = In;
    r->Len = Len;
    r->Client = Len ? ClientBuffer(Buf, Mdl) : NULL;
    if (Len && r->Client == NULL) {
        ExFreePool(r);
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    r->Setup[0] = (UCHAR)(Type | (In ? 0x80 : 0));
    r->Setup[1] = Req;
    r->Setup[2] = (UCHAR)Value;
    r->Setup[3] = (UCHAR)(Value >> 8);
    r->Setup[4] = (UCHAR)Index;
    r->Setup[5] = (UCHAR)(Index >> 8);
    r->Setup[6] = (UCHAR)Len;
    r->Setup[7] = (UCHAR)(Len >> 8);
    /* a function may not name a sibling's interface, as usbccgp refuses it
       (XhciFuncSetupAllowed, rdcuxhci.sys's rule; design record 0016,
       section 4.3) */
    if (!F->Whole && !XhciFuncSetupAllowed(r->Setup, F->Fn.InterfaceMask, F->Fn.DeviceMask)) {
        ExFreePool(r);
        return Fail(Irp, Urb, USBD_STATUS_INVALID_PARAMETER);
    }
    return Queue(r);
}

static UD_PIPE *PipeOf(UD_FUNC *F, USBD_PIPE_HANDLE H)
{
    UD_PIPE *p = (UD_PIPE *)H;

    if (p < &F->Pipe[0] || p >= &F->Pipe[UD_PIPES] || !p->Used || p->P == NULL) {
        return NULL;
    }
    return p;
}

static NTSTATUS Transfer(UD_FUNC *F, PIRP Irp, PURB Urb)
{
    struct _URB_BULK_OR_INTERRUPT_TRANSFER *t = &Urb->UrbBulkOrInterruptTransfer;
    UD_PIPE *p = PipeOf(F, t->PipeHandle);
    UD_REQ *r;

    if (p == NULL) {
        return Fail(Irp, Urb, USBD_STATUS_INVALID_PIPE_HANDLE);
    }
    r = NewReq(F, Irp, Urb, 0);
    if (r == NULL) {
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    r->Pipe = p;
    r->In = p->DirIn;
    r->Len = t->TransferBufferLength;
    r->Client = r->Len ? ClientBuffer(t->TransferBuffer, t->TransferBufferMDL) : NULL;
    if (r->Len && r->Client == NULL) {
        ExFreePool(r);
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    return Queue(r);
}

/* IRQL: <= DISPATCH_LEVEL, no lock held on entry. */
static NTSTATUS Isoch(UD_FUNC *F, PIRP Irp, PURB Urb)
{
    struct _URB_ISOCH_TRANSFER *t = &Urb->UrbIsochronousTransfer;
    UD_PIPE *p = PipeOf(F, t->PipeHandle);
    UD_REQ *r;
    ULONG i, n = t->NumberOfPackets;

    if (p == NULL || p->Type != USB_EP_ISOCH) {
        return Fail(Irp, Urb, USBD_STATUS_INVALID_PIPE_HANDLE);
    }
    if (n == 0 || n > 1024 || t->TransferBufferLength == 0) {
        return Fail(Irp, Urb, USBD_STATUS_INVALID_PARAMETER);
    }
    r = NewReq(F, Irp, Urb, n);
    if (r == NULL) {
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    r->Pipe = p;
    r->In = p->DirIn;
    r->Len = t->TransferBufferLength;
    r->Client = ClientBuffer(t->TransferBuffer, t->TransferBufferMDL);
    if (r->Client == NULL) {
        ExFreePool(r);
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    t->ErrorCount = 0;
    for (i = 0; i < n; i++) {
        ULONG off = t->IsoPacket[i].Offset;
        ULONG end = i + 1 < n ? t->IsoPacket[i + 1].Offset : t->TransferBufferLength;
        if (end < off || end > t->TransferBufferLength || end - off > 0xffff ||
            (p->IsoMaxPacketBytes != 0 && end - off > p->IsoMaxPacketBytes)) {
            ExFreePool(r);
            return Fail(Irp, Urb, USBD_STATUS_INVALID_PARAMETER);
        }
        r->Iso[i].Length = end - off;
        t->IsoPacket[i].Length = 0;
        t->IsoPacket[i].Status = USBD_STATUS_NOT_ACCESSED;
    }
    return Queue(r);
}

/* ------------------------------------------------------------------ */
/* Configuration (worker)                                               */
/* ------------------------------------------------------------------ */

static const UCHAR *FindIface(RDCU_EHCI_DEV *Dev, UCHAR Num, UCHAR Alt)
{
    const UCHAR *end = Dev->Config + Dev->ConfigLen, *d = Dev->Config;

    while ((d = UsbNextDesc(d, end)) != NULL) {
        if (d[1] == USB_DT_INTERFACE && d[0] >= 9 && d[2] == Num && d[3] == Alt) {
            return d;
        }
    }
    return NULL;
}

static BOOLEAN Owns(UD_FUNC *F, UCHAR If)
{
    /* a function's interfaces are XhciFuncSplit's mask (design record
       0016, section 5) */
    return F->Whole || (If < 32 && (F->Fn.InterfaceMask & (1UL << If)) != 0);
}

/* Every pipe of interface If (0xFF: all) closes, completions collected.
   IRQL: PASSIVE_LEVEL (the worker); core mutex held, UdLock not held. */
static void ClosePipesCollect(UD_FUNC *F, UCHAR If, PLIST_ENTRY Done)
{
    KIRQL irql;
    int i;

    for (i = 0; i < UD_PIPES; i++) {
        UD_PIPE *p = &F->Pipe[i];
        if (!p->Used || (If != 0xFF && p->If != If)) {
            continue;
        }
        /* rdcuehci.sys: the handle taken out under UdLock, so that no
           submit (StartReq, under UdLock) uses it once its close begins;
           what is on the wire completes (cancelled); a device's absence
           leaves its pipes to the core, which closes them after it
           (rdc-usb-core question 1163) */
        PipeClose(F, p);
        KeAcquireSpinLock(&UdLock, &irql);
        DrainPipeWait(p, F->Dev ? USBD_STATUS_CANCELED : USBD_STATUS_DEVICE_GONE, Done);
        p->Used = 0;
        KeReleaseSpinLock(&UdLock, irql);
    }
}

/* IRQL: PASSIVE_LEVEL (the worker); core mutex held, UdLock not held. */
static void ClosePipes(UD_FUNC *F, UCHAR If)
{
    LIST_ENTRY done;

    InitializeListHead(&done);
    ClosePipesCollect(F, If, &done);
    CompleteList(&done);
}

/* IRQL: PASSIVE_LEVEL (the worker); core mutex held, UdLock not held. */
static NTSTATUS OpenIface(UD_FUNC *F, PUSBD_INTERFACE_INFORMATION Info)
{
    RDCU_EHCI_DEV *dev = F->Dev;
    const UCHAR *d, *end = dev->Config + dev->ConfigLen;
    ULONG i, n = 0, want;
    int slot = 0;

    d = FindIface(dev, Info->InterfaceNumber, Info->AlternateSetting);
    if (d == NULL || !Owns(F, Info->InterfaceNumber)) {
        return STATUS_INVALID_PARAMETER;
    }
    want = d[4];
    /* GET_USBD_INTERFACE_SIZE(n): an interface without endpoints has no pipe entry at all */
    if (Info->Length < FIELD_OFFSET(USBD_INTERFACE_INFORMATION, Pipes) + want * sizeof(USBD_PIPE_INFORMATION)) {
        UsbLog(LOG_ERR, "usbdi: device %u: interface %u.%u: %u bytes for %u pipe(s)\n", dev->Index,
               Info->InterfaceNumber, Info->AlternateSetting, Info->Length, want);
        return STATUS_BUFFER_TOO_SMALL;
    }
    Info->Class = d[5];
    Info->SubClass = d[6];
    Info->Protocol = d[7];
    Info->Reserved = 0;
    F->Iface[Info->InterfaceNumber & 31].F = F;
    F->Iface[Info->InterfaceNumber & 31].Num = Info->InterfaceNumber;
    F->Iface[Info->InterfaceNumber & 31].Alt = Info->AlternateSetting;
    Info->InterfaceHandle = &F->Iface[Info->InterfaceNumber & 31];
    for (d = UsbNextDesc(d, end); d != NULL && n < want; d = UsbNextDesc(d, end)) {
        UD_PIPE *p;
        USHORT mps;
        if (d[1] == USB_DT_INTERFACE) {
            break;
        }
        if (d[1] != USB_DT_ENDPOINT || d[0] < 7) {
            continue;
        }
        while (slot < UD_PIPES && F->Pipe[slot].Used) {
            slot++;
        }
        if (slot >= UD_PIPES) {
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        p = &F->Pipe[slot];
        RtlZeroMemory(p, sizeof(*p));
        InitializeListHead(&p->Wait);
        p->F = F;
        p->If = Info->InterfaceNumber;
        p->Addr = d[2];
        p->Type = (UCHAR)(d[3] & 3);
        p->Ep = d;
        if (PipeOpenAgain(dev, p) != USB_OK) {
            UsbLog(LOG_ERR, "usbdi: device %u: endpoint %02x does not open\n", dev->Index, d[2]);
            return STATUS_UNSUCCESSFUL;
        }
        p->MaxPacket = (USHORT)(GET16(d + 4) & 0x7FF);
        p->DirIn = (UCHAR)((d[2] & 0x80) != 0);
        p->Interval = d[6];
        p->Used = 1;
        mps = GET16(d + 4);
        i = n++;
        Info->Pipes[i].MaximumPacketSize = (USHORT)((mps & 0x7FF) * (dev->Speed == USB_SPEED_HIGH &&
                                           (p->Type == USB_EP_ISOCH || p->Type == USB_EP_INTERRUPT) ? ((mps >> 11) & 3) + 1 : 1));
        Info->Pipes[i].EndpointAddress = d[2];
        Info->Pipes[i].Interval = d[6];
        Info->Pipes[i].PipeType = (USBD_PIPE_TYPE)p->Type;
        Info->Pipes[i].PipeHandle = (USBD_PIPE_HANDLE)p;
        if (Info->Pipes[i].MaximumTransferSize == 0 || Info->Pipes[i].MaximumTransferSize > 0x400000) {
            Info->Pipes[i].MaximumTransferSize = 0x10000;
        }
        p->MaxXfer = Info->Pipes[i].MaximumTransferSize;
    }
    Info->NumberOfPipes = n;
    return STATUS_SUCCESS;
}

/* rdcuehci.sys: a pipe's handle taken out under UdLock, so that a submit,
   which StartReq makes under UdLock, never uses it once its close has
   begun, then the pipe closed, but where its device is absent: the core
   closes those itself (rdc-usb-core question 1163). And a pipe opened again
   from its endpoint descriptor, its handle given to the submits under
   UdLock; FALSE when it does not open. IRQL: PASSIVE_LEVEL (the worker);
   the core's mutex held. */
static void PipeClose(UD_FUNC *F, UD_PIPE *P)
{
    RDCU_PIPE *h;
    KIRQL irql;

    KeAcquireSpinLock(&UdLock, &irql);
    h = P->P;
    P->P = NULL;
    KeReleaseSpinLock(&UdLock, irql);
    if (h != NULL && F->Dev != NULL && F->Dev->Live) {
        (void)RdcuPipeClose(h);
    }
}

/* USB_ERR_NOMEM where the core had no memory for the open, which a reset's
   restore hands back so that the core drops the device (core design record
   0122), else USB_ERR_IO. IRQL: PASSIVE_LEVEL (the worker); the core's
   mutex held; UdLock not held on entry (it is taken here, to give the
   handle to the submits). */
static int PipeOpenAgain(RDCU_EHCI_DEV *Dev, UD_PIPE *P)
{
    RDCU_PIPE *h = NULL;
    RDCU_ISO_INFO iso;
    KIRQL irql;
    RDCU_STATUS r;

    r = RdcuPipeOpen(Dev->Handle, P->Ep, &h);
    if (r != RDCU_OK || h == NULL) {
        return (r == RDCU_E_NOMEM) ? USB_ERR_NOMEM : USB_ERR_IO;
    }
    RtlZeroMemory(&iso, sizeof(iso));
    if (P->Type == USB_EP_ISOCH) {
        (void)RdcuPipeIsoInfo(h, &iso);
    }
    KeAcquireSpinLock(&UdLock, &irql);
    P->IsoMaxPackets = iso.MaxPackets;
    P->IsoMaxPacketBytes = iso.MaxPacketBytes;
    P->P = h;
    KeReleaseSpinLock(&UdLock, irql);
    return USB_OK;
}

/* An interface's alternate selected through the core (P3: its pipes closed
   and the new alternate's periodic endpoints reserved before
   SET_INTERFACE), so that the core opens that alternate's endpoints. Not
   sent where the alternate is the one the row knows the core and the
   device to have, unless Always, as the seam's SELECT_CONFIGURATION sent
   none for an alternate 0. IRQL:
   PASSIVE_LEVEL (the worker); the core's mutex held. */
static int SelectAlt(RDCU_EHCI_DEV *Dev, UCHAR If, UCHAR Alt, BOOLEAN Always)
{
    RDCU_STATUS r;

    if (If < 32 && !Always && (Dev->AltKnown & (1UL << If)) != 0 && Dev->AltNow[If] == Alt) {
        return USB_OK;
    }
    r = RdcuDevSelectAlt(Dev->Handle, If, Alt);
    if (r != RDCU_OK) {
        return (int)r;
    }
    if (If < 32) {
        Dev->AltNow[If] = Alt;
        Dev->AltKnown |= 1UL << If;
    }
    return USB_OK;
}

/* A pipe closed and opened again from its endpoint descriptor: the host's
   data toggle back to DATA0 with nothing sent to the device, as the seam's
   UsbResetPipeToggle reset it, which the contract has no entry for
   (question 1358). An isochronous pipe has no toggle, every packet being
   DATA0, and its transfers are ended before this: it stays open, and so
   keeps its place on its hub's translator, which another pipe opened
   between the close and the open could take. usbaudio.sys resets a stream's
   pipes after every request. IRQL: PASSIVE_LEVEL (the worker); the core's
   mutex held. */
static int PipeReopen(UD_PIPE *P)
{
    RDCU_EHCI_DEV *dev = P->F->Dev;

    if (P->P == NULL || dev == NULL || !dev->Live) {
        return USB_ERR_NODEV;
    }
    if (P->Type == USB_EP_ISOCH) {
        return USB_OK;
    }
    PipeClose(P->F, P);
    return (PipeOpenAgain(dev, P) == USB_OK) ? USB_OK : USB_ERR_IO;
}

typedef struct _UD_JOB {
    UD_FUNC        *F;
    PIRP            Irp;
    PURB            Urb;
    ULONG           Code;               /* IOCTL; 0 = URB */
    NTSTATUS        St;
    WORK_QUEUE_ITEM Wi;                 /* IoAllocateWorkItem is no Windows 98's */
} UD_JOB;

#define UD_JOB_POWER ((ULONG)-1)

/* rdcuehci.sys: the interface row cleared, so the reset's restore upcall
   never reselects a stale alternate after a configuration changed (record
   0016, section 15). IRQL: PASSIVE_LEVEL (the worker); the core's mutex
   held. */
static void ClearIface(UD_FUNC *F)
{
    RtlZeroMemory(F->Iface, sizeof(F->Iface));
}

/* IRQL: PASSIVE_LEVEL (the worker); core mutex held, UdLock not held.
   The requests still waiting on the closed pipes are gathered by
   ClosePipesCollect and completed only at the end, after the core
   selection, the row refresh and the new pipe opens. A request already on
   the wire can complete inside the selection (the pipe's drain finishes
   it through XferDone); UdSelecting, set for the whole selection, makes Job
   queue whatever such a completion sends, so no work of the device layer
   runs inside an unfinished selection. OpenIface, RdcuEhciDevCfgRefresh
   and UsbLog complete no IRP. */
static void SelectConfig(UD_JOB *J)
{
    UD_FUNC *f = J->F;
    RDCU_EHCI_DEV *dev = f->Dev;
    PURB u = J->Urb;
    struct _URB_SELECT_CONFIGURATION *s = &u->UrbSelectConfiguration;
    PUSBD_INTERFACE_INFORMATION info;
    UCHAR *end = (UCHAR *)u + u->UrbHeader.Length;
    ULONG base = FIELD_OFFSET(USBD_INTERFACE_INFORMATION, Pipes);
    NTSTATUS st = STATUS_SUCCESS;
    LIST_ENTRY done;

    InitializeListHead(&done);
    UdSelecting = 1;

    if (u->UrbHeader.Length < FIELD_OFFSET(struct _URB_SELECT_CONFIGURATION, Interface)) {
        goto invalid;
    }
    if (!f->Whole) {
        /* A function of a composite device cannot change the device's
           configuration (record 0016, section 15): it selects its
           interfaces' alternates within the configuration the core chose,
           and a client's descriptor of another configuration is refused. */
        if (s->ConfigurationDescriptor != NULL &&
            (s->ConfigurationDescriptor->bLength < sizeof(USB_CONFIGURATION_DESCRIPTOR) ||
             s->ConfigurationDescriptor->bDescriptorType != USB_DT_CONFIG ||
             s->ConfigurationDescriptor->bConfigurationValue != dev->ConfigValue)) {
            goto invalid;
        }
        if (s->ConfigurationDescriptor != NULL) {
            /* Validate every interface before touching hardware or closing
               current pipes. A composite client must never change a native
               sibling's alternate setting. */
            UCHAR *cursor = (UCHAR *)&s->Interface;
            while (cursor < end) {
                const UCHAR *desc;
                if ((ULONG)(end - cursor) < base) goto invalid;
                info = (PUSBD_INTERFACE_INFORMATION)cursor;
                if (!info->Length) break;       /* optional terminator */
                if (info->Length < base || info->Length > (ULONG)(end - cursor) ||
                    info->InterfaceNumber >= 32 || !Owns(f, info->InterfaceNumber)) goto invalid;
                desc = FindIface(dev, info->InterfaceNumber, info->AlternateSetting);
                if (desc == NULL || info->Length < base + desc[4] * sizeof(USBD_PIPE_INFORMATION)) goto invalid;
                cursor += info->Length;
            }
        }
        ClosePipesCollect(f, 0xFF, &done);
        if (s->ConfigurationDescriptor == NULL) {
            f->Config = 0;
            u->UrbHeader.Status = USBD_STATUS_SUCCESS;
            J->St = STATUS_SUCCESS;
            goto out;
        }
        f->Config = dev->ConfigValue;
        for (info = &s->Interface; (UCHAR *)info + base <= end && info->Length;
             info = (PUSBD_INTERFACE_INFORMATION)((UCHAR *)info + info->Length)) {
            if (SelectAlt(dev, info->InterfaceNumber, info->AlternateSetting, FALSE) != USB_OK) {
                st = STATUS_UNSUCCESSFUL;
                break;
            }
            st = OpenIface(f, info);
            if (!NT_SUCCESS(st)) {
                break;
            }
        }
        s->ConfigurationHandle = (USBD_CONFIGURATION_HANDLE)f;
        u->UrbHeader.Status = NT_SUCCESS(st) ? USBD_STATUS_SUCCESS : USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR;
        J->St = st;
        if (!NT_SUCCESS(st)) {
            UsbLog(LOG_ERR, "usbdi: device %u: configuration failed (%x)\n", f->DevIndex, st);
        }
        goto out;
    }

    /* The whole device (record 0016, section 15): the client's configuration
       selected through the core (RdcuDevSelectConfig; rdc-usb-core record
       0071, section 10), which copies the descriptor, frees the enumeration's
       buffer and reserves the endpoints; the row is then refreshed from a
       new RdcuDevInfo whatever the answer, and the pipes open from the
       refreshed configuration, no RdcuDevSelectAlt between. */
    if (s->ConfigurationDescriptor == NULL) {
        RDCU_STATUS r;

        ClosePipesCollect(f, 0xFF, &done);
        ClearIface(f);
        r = RdcuDevSelectConfig(dev->Handle, RDCU_NULL, 0, RDCU_NULL, 0);
        RdcuEhciDevCfgRefresh(dev);
        f->Config = 0;
        s->ConfigurationHandle = NULL;
        if (r == RDCU_OK) {
            dev->AltKnown = 0xFFFFFFFFUL;
            RtlZeroMemory(dev->AltNow, sizeof(dev->AltNow));
            u->UrbHeader.Status = USBD_STATUS_SUCCESS;
            J->St = STATUS_SUCCESS;
        } else if (r == RDCU_E_GONE) {
            u->UrbHeader.Status = USBD_STATUS_DEVICE_GONE;
            J->St = STATUS_NO_SUCH_DEVICE;
        } else {
            /* As with a descriptor selection, NOMEM cannot establish
               whether the change began; keep the row chosen and unknown. */
            if (r != RDCU_E_BUSY && r != RDCU_E_PARAM) {
                dev->CfgChosen = 1;
                dev->AltKnown = 0;
            }
            UsbLog(LOG_ERR, "usbdi: device %u: unconfigure failed (%d)\n", dev->Index, (int)r);
            u->UrbHeader.Status = USBD_STATUS_SET_CONFIG_FAILED;
            J->St = STATUS_UNSUCCESSFUL;
        }
        goto out;
    }
    {
        RDCU_EHCI_SEL sel;
        RDCU_STATUS r;
        ULONG total;
        ULONG listBytes;
        int i;
        const RDCU_U8 *given;
        ULONG givenLen;
        UCHAR *fit = NULL;

        total = GET16((const UCHAR *)s->ConfigurationDescriptor + 2);
        listBytes = (ULONG)(end - (UCHAR *)&s->Interface);
        if (RdcuEhciSelectWalk(&sel, (const RDCU_EHCI_U8 *)s->ConfigurationDescriptor, total,
                               (const RDCU_EHCI_U8 *)&s->Interface, listBytes, base,
                               sizeof(USBD_PIPE_INFORMATION)) != RDCU_EHCI_SEL_OK) {
            goto invalid;
        }
        /* rdcuehci.sys: on a High Speed link, a SuperSpeed configuration
           fitted to High Speed before the core copies it, so that the
           pipes open from High Speed's descriptors (design record 0079,
           section 4; question 1903): its companions left out, bulk above
           512 given as 512, its own wTotalLength. The pairs are the
           client's descriptor's, whose interfaces and alternates the fitted
           one keeps; the client's descriptor is not written. Nothing to fit,
           a descriptor the fitting does not take, or no memory: the
           client's descriptor as it is, as before. */
        given = (const RDCU_U8 *)s->ConfigurationDescriptor;
        givenLen = sel.Total;
        if (dev->Speed == USB_SPEED_HIGH) {
            fit = (UCHAR *)ExAllocatePoolWithTag(NonPagedPool, sel.Total, UD_TAG);
            if (fit == NULL) {
                UsbLog(LOG_ERR, "usbdi: device %u: no memory to fit its configuration to High Speed\n", dev->Index);
            } else {
                ULONG n = RdcuEhciFitHigh((const RDCU_EHCI_U8 *)given, sel.Total, fit, sel.Total);

                if (n != 0) {
                    UsbLog(LOG_INFO, "usbdi: device %u: a SuperSpeed configuration fitted to High Speed, "
                           "%u bytes of %u\n", dev->Index, n, sel.Total);
                    given = fit;
                    givenLen = n;
                }
            }
        }
        ClosePipesCollect(f, 0xFF, &done);
        ClearIface(f);
        r = RdcuDevSelectConfig(dev->Handle, given, givenLen, sel.Pairs, sel.Count);
        if (fit != NULL) {
            /* the core copied what it keeps (rdcuhost.h, RdcuDevSelectConfig) */
            ExFreePool(fit);
        }
        RdcuEhciDevCfgRefresh(dev);
        if (r != RDCU_OK) {
            f->Config = 0;
            if (r == RDCU_E_GONE) {
                u->UrbHeader.Status = USBD_STATUS_DEVICE_GONE;
                J->St = STATUS_NO_SUCH_DEVICE;
            } else {
                /* NOMEM may be the copy or a reservation after the change;
                   the status cannot distinguish them, so mark both unsettled.
                   BUSY cannot arise here: the reset gate runs on this same
                   worker sequence, with no completion to reenter selection. */
                if (r != RDCU_E_BUSY && r != RDCU_E_PARAM) {
                    /* the core may already have made the client's
                       configuration active (SET_CONFIGURATION accepted, a
                       SET_INTERFACE failed): mark it chosen so Plan never
                       splits it, and the alternates unknown */
                    dev->CfgChosen = 1;
                    dev->AltKnown = 0;
                    UsbLog(LOG_ERR, "usbdi: device %u: configuration left unsettled (%d)\n",
                           dev->Index, (int)r);
                }
                u->UrbHeader.Status = USBD_STATUS_SET_CONFIG_FAILED;
                J->St = STATUS_UNSUCCESSFUL;
            }
            goto out;
        }
        /* RDCU_OK: the core's copy is the active configuration; each
           interface ends at the alternate of its last pair, the rest at 0 */
        dev->AltKnown = 0xFFFFFFFFUL;
        RtlZeroMemory(dev->AltNow, sizeof(dev->AltNow));
        for (i = 0; i < (int)sel.Count; i++) {
            dev->AltNow[sel.Pairs[2 * i]] = sel.Pairs[2 * i + 1];
        }
        dev->CfgChosen = 1;
        f->Config = (UCHAR)sel.Value;
        for (info = &s->Interface; (UCHAR *)info + base <= end && info->Length;
             info = (PUSBD_INTERFACE_INFORMATION)((UCHAR *)info + info->Length)) {
            st = OpenIface(f, info);
            if (!NT_SUCCESS(st)) {
                break;
            }
        }
        s->ConfigurationHandle = (USBD_CONFIGURATION_HANDLE)f;
        u->UrbHeader.Status = NT_SUCCESS(st) ? USBD_STATUS_SUCCESS : USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR;
        J->St = st;
        if (!NT_SUCCESS(st)) {
            UsbLog(LOG_ERR, "usbdi: device %u: configuration failed (%x)\n", f->DevIndex, st);
        }
        goto out;
    }
invalid:
    u->UrbHeader.Status = USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR;
    J->St = STATUS_INVALID_PARAMETER;
out:
    UdSelecting = 0;
    CompleteList(&done);
}

static void SelectIface(UD_JOB *J)
{
    UD_FUNC *f = J->F;
    PUSBD_INTERFACE_INFORMATION info = &J->Urb->UrbSelectInterface.Interface;
    NTSTATUS st;

    if (!Owns(f, info->InterfaceNumber)) {
        J->Urb->UrbHeader.Status = USBD_STATUS_INVALID_PARAMETER;
        J->St = STATUS_INVALID_PARAMETER;
        return;
    }
    ClosePipes(f, info->InterfaceNumber);
    if (SelectAlt(f->Dev, info->InterfaceNumber, info->AlternateSetting, TRUE) != USB_OK &&
        info->AlternateSetting != 0) {
        J->Urb->UrbHeader.Status = USBD_STATUS_STALL_PID;
        J->St = STATUS_UNSUCCESSFUL;
        return;
    }
    st = OpenIface(f, info);
    J->Urb->UrbHeader.Status = NT_SUCCESS(st) ? USBD_STATUS_SUCCESS : USBD_STATUS_INVALID_PARAMETER;
    J->St = st;
}

/* IRQL: PASSIVE_LEVEL, the core mutex is held, UdLock is not held on entry. */
static void AbortPipe(UD_PIPE *P)
{
    LIST_ENTRY done;
    KIRQL irql;

    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    DrainPipeWait(P, USBD_STATUS_CANCELED, &done);
    P->Abort = (P->Type == USB_EP_ISOCH && P->Active != 0) ? UD_ISO_DRAINING : 0;
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    if (P->P != NULL && P->Active != 0 && P->F->Dev != NULL && P->F->Dev->Live) {
        (void)RdcuXferCancel(P->P);         /* rdcuehci.sys: the work form, waits for the callbacks */
    }
}

static void PipeRequest(UD_JOB *J)
{
    UD_PIPE *p = PipeOf(J->F, J->Urb->UrbPipeRequest.PipeHandle);
    USHORT fn = J->Urb->UrbHeader.Function;
    int status = USB_OK;

    if (p == NULL) {
        J->Urb->UrbHeader.Status = USBD_STATUS_INVALID_PIPE_HANDLE;
        J->St = STATUS_INVALID_PARAMETER;
        return;
    }
    if (fn == URB_FUNCTION_ABORT_PIPE) {
        AbortPipe(p);
    } else {
        AbortPipe(p);
        if (fn != URB_FUNCTION_SYNC_RESET_PIPE && p->Type != USB_EP_ISOCH) {
            status = RdcuPipeReset(p->P); /* device clear and host DATA0 reset (P4) */
        } else {
            status = PipeReopen(p);     /* rdcuehci.sys: the host's DATA0 alone (question 1358) */
        }
    }
    J->Urb->UrbHeader.Status = UsbdStatus(status, J->F);
    J->St = NtStatusOf(J->Urb->UrbHeader.Status);
}

/* Preserve public pipe handles across a real port reset. All functions on a
 * composite device share the port; gate/drain every one before touching it. */
/* rdcuehci.sys: the reset is the core's (P5, RdcuDevReset of kind
   RDCU_RESET_PORT): its three upcalls below close this device's pipes at
   its beginning, select the alternates and open the pipes again at its
   restore, after the core has reset the port and set the configuration
   again, and close what they opened when it failed (rdc-usb-core record
   0056, step 9). The device being reset, for the upcalls; under the
   core's mutex. */
static RDCU_EHCI_DEV *ResetDev;

static void ResetPort(UD_JOB *J)
{
    RDCU_EHCI_DEV *dev = J->F->Dev;
    UD_FUNC *f;
    LIST_ENTRY done;
    KIRQL irql;
    int i, r = USB_OK;

    /* Native HID/storage/card readers/video/audio participate in rundown/restore. Other classes and
       hubs must not lose their live endpoint contexts to a shared reset. */
    if ((dev->NativeIf & ~(HidResetInterfaces(dev) | MscResetInterfaces(dev) | RtsxUsbResetInterfaces(dev) | UvcResetInterfaces(dev) | AudioResetInterfaces(dev))) || dev->IsHub) { J->St = STATUS_NOT_SUPPORTED; return; }
    if (!CliBeginDeviceReset(dev)) { J->St = STATUS_DEVICE_BUSY; return; }
    KeAcquireSpinLock(&UdLock, &irql);
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dev == dev && !f->Dead) { f->Resetting = TRUE; }
    }
    KeReleaseSpinLock(&UdLock, irql);
    HidBeginDeviceReset(dev);
    MscBeginDeviceReset(dev);
    RtsxUsbBeginDeviceReset(dev);
    UvcBeginDeviceReset(dev);
    AudioBeginDeviceReset(dev);
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dev != dev || f->Dead) continue;
        for (i = 0; i < UD_PIPES; i++) if (f->Pipe[i].Used) {
            AbortPipe(&f->Pipe[i]);
        }
    }
    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    while (!IsListEmpty(&Ep0[dev->Index].Wait)) {
        UD_REQ *request = CONTAINING_RECORD(RemoveHeadList(&Ep0[dev->Index].Wait), UD_REQ, Link);
        Finish(request, USBD_STATUS_CANCELED, &done);
    }
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    (void)RdcuXferCancel(RdcuDevPipe0(dev->Handle));
    ResetDev = dev;
    r = (int)RdcuDevReset(dev->Handle, RDCU_RESET_PORT);
    ResetDev = NULL;
    AudioEndDeviceReset(dev, r);
    UvcEndDeviceReset(dev, r);
    RtsxUsbEndDeviceReset(dev, r);
    MscEndDeviceReset(dev, r);
    HidEndDeviceReset(dev, r);
    KeAcquireSpinLock(&UdLock, &irql);
    Ep0[dev->Index].Reset = Ep0[dev->Index].Retry = FALSE;
    for (f = Funcs; f != NULL; f = f->Next) if (f->Dev == dev && !f->Dead) {
        f->ResetFailed = (BOOLEAN)(r != USB_OK);
        f->Resetting = FALSE;
    }
    Kick = 1;
    KeReleaseSpinLock(&UdLock, irql);
    OsWakeWorker();
    CliEndDeviceReset(dev, r);
    J->St = NtStatusOf(UsbdStatus(r, J->F));
}

/* rdcuehci.sys: the port reset's beginning (rdcuhost.h,
   RdcuSvcDevResetBegin): every pipe of the device's live functions closed
   inside it, where the gate lets this host's own closes pass; the core
   then sets every interface to alternate 0. IRQL: PASSIVE_LEVEL, inside
   RdcuDevReset; the core's mutex held. */
void RdcuSvcDevResetBegin(RDCU_HOST *Host, RDCU_DEV *Dev)
{
    UD_FUNC *f;
    int i;

    (void)Host;
    if (ResetDev == NULL || ResetDev->Handle != Dev) {
        return;
    }
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dev != ResetDev || f->Dead) continue;
        for (i = 0; i < UD_PIPES; i++) if (f->Pipe[i].Used) {
            PipeClose(f, &f->Pipe[i]);
        }
    }
    RtlZeroMemory(ResetDev->AltNow, sizeof(ResetDev->AltNow));
    ResetDev->AltKnown = 0xFFFFFFFFUL;
}

/* rdcuehci.sys: the restore (RdcuSvcDevResetRestore), the port reset and
   the configuration's setting having succeeded: the class drivers' hooks,
   then each function's alternates and its pipes, by the same endpoint
   descriptors, so that their handles stay the clients'. The first failure
   is the answer. IRQL: PASSIVE_LEVEL, inside RdcuDevReset; the core's
   mutex held. */
RDCU_STATUS RdcuSvcDevResetRestore(RDCU_HOST *Host, RDCU_DEV *Dev)
{
    RDCU_EHCI_DEV *dev = ResetDev;
    UD_FUNC *f;
    int i, r = USB_OK;

    (void)Host;
    if (dev == NULL || dev->Handle != Dev) {
        return RDCU_OK;
    }
    if (r == USB_OK) r = HidRestoreDevice(dev);
    if (r == USB_OK) r = MscRestoreDevice(dev);
    if (r == USB_OK) r = RtsxUsbRestoreDevice(dev);
    if (r == USB_OK) r = UvcRestoreDevice(dev);
    if (r == USB_OK) r = AudioRestoreDevice(dev);
    for (f = Funcs; r == USB_OK && f != NULL; f = f->Next) {
        if (f->Dev != dev || f->Dead) continue;
        for (i = 0; r == USB_OK && i < 32; i++) {
            if (f->Iface[i].F != NULL && f->Iface[i].Alt != 0)
                r = SelectAlt(dev, f->Iface[i].Num, f->Iface[i].Alt, TRUE);
        }
    }
    for (f = Funcs; r == USB_OK && f != NULL; f = f->Next) {
        if (f->Dev != dev || f->Dead) continue;
        for (i = 0; r == USB_OK && i < UD_PIPES; i++) if (f->Pipe[i].Used) {
            r = PipeOpenAgain(dev, &f->Pipe[i]);
        }
    }
    return (RDCU_STATUS)r;
}

/* rdcuehci.sys: the reset's end (RdcuSvcDevResetEnd): on a failure the
   pipes the restore opened are closed again. IRQL: PASSIVE_LEVEL, inside
   RdcuDevReset; the core's mutex held. */
void RdcuSvcDevResetEnd(RDCU_HOST *Host, RDCU_DEV *Dev, RDCU_STATUS Status)
{
    UD_FUNC *f;
    int i;

    (void)Host;
    if (ResetDev == NULL || ResetDev->Handle != Dev || Status == RDCU_OK) {
        return;
    }
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dev != ResetDev || f->Dead) continue;
        for (i = 0; i < UD_PIPES; i++) if (f->Pipe[i].Used) {
            PipeClose(f, &f->Pipe[i]);
        }
    }
}

/* USBNT's controller sleep (usbsleep.h) is not included: the controller's
   sleep is task 24.6 (design record 0016, section 4.2). */

/* Function D3 leaves the shared port powered for other functions. Drain this
 * function only; preserve endpoint contexts/data toggles for D0. Controller
 * sleep/re-enumeration belongs to the parent FDO, not to this logical idle. */
static void SetFunctionPower(UD_JOB *J)
{
    UD_FUNC *f = J->F, *sibling;
    RDCU_EHCI_DEV *dev = f->Dev;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(J->Irp);
    DEVICE_POWER_STATE state = sp->Parameters.Power.State.DeviceState;
    LIST_ENTRY done;
    PLIST_ENTRY link, next;
    KIRQL irql;
    BOOLEAN cancelEp0 = FALSE;
    int i;

    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    if (state == PowerDeviceD3) {
        /* Prevent a completed EP0 request from starting a sibling request
         * between the ownership check and UsbCancelPipe below. */
        for (sibling = Funcs; sibling != NULL; sibling = sibling->Next)
            if (sibling->Dev == dev && !sibling->Dead) sibling->Resetting = TRUE;
        f->Suspended = TRUE;
        for (link = Ep0[dev->Index].Wait.Flink; link != &Ep0[dev->Index].Wait; link = next) {
            UD_REQ *r = CONTAINING_RECORD(link, UD_REQ, Link);
            next = link->Flink;
            if (r->F == f) {
                RemoveEntryList(link);
                Finish(r, USBD_STATUS_CANCELED, &done);
            }
        }
        cancelEp0 = Ep0[dev->Index].Active != NULL && Ep0[dev->Index].Active->F == f;
    } else {
        f->Suspended = FALSE;
    }
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    if (state == PowerDeviceD3) {
        for (i = 0; i < UD_PIPES; i++) if (f->Pipe[i].Used) AbortPipe(&f->Pipe[i]);
        if (cancelEp0) (void)RdcuXferCancel(RdcuDevPipe0(dev->Handle));
        KeAcquireSpinLock(&UdLock, &irql);
        for (sibling = Funcs; sibling != NULL; sibling = sibling->Next)
            if (sibling->Dev == dev && !sibling->Dead) sibling->Resetting = FALSE;
        KeReleaseSpinLock(&UdLock, irql);
    }
    Kick = 1;
    OsWakeWorker();
    PoSetPowerState(f->Pdo, DevicePowerState, sp->Parameters.Power.State);
    J->St = STATUS_SUCCESS;
}

static void JobW(void *A)
{
    UD_JOB *j = (UD_JOB *)A;

    if (j->F->Dead || j->F->Dev == NULL) {
        if (j->Urb != NULL) {
            j->Urb->UrbHeader.Status = USBD_STATUS_DEVICE_GONE;
        }
        j->St = STATUS_NO_SUCH_DEVICE;
        return;
    }
    /* a function's power job before the check of a sleeping device, so
       that a class driver's D3 or D0 succeeds in whatever order the
       system sends it beside the controller's suspend (design record
       0015, section 5.4.9; question 295): it touches no register */
    if (j->Code == UD_JOB_POWER) {
        SetFunctionPower(j);
        return;
    }
    if (j->F->Dev->Host->Fdo->Suspended) {     /* rdcuehci.sys: its controller asleep */
        if (j->Urb != NULL) j->Urb->UrbHeader.Status = USBD_STATUS_XACT_ERROR;
        j->St = STATUS_DEVICE_NOT_READY;
        return;
    }
    if (j->F->Suspended) {
        if (j->Urb != NULL) j->Urb->UrbHeader.Status = USBD_STATUS_XACT_ERROR;
        j->St = STATUS_DEVICE_NOT_READY;
        return;
    }
    if (j->Code == IOCTL_INTERNAL_USB_RESET_PORT) {
        ResetPort(j);
        return;
    }
    if (j->F->ResetFailed) {
        j->Urb->UrbHeader.Status = USBD_STATUS_XACT_ERROR;
        j->St = STATUS_UNSUCCESSFUL;
        return;
    }
    switch (j->Urb->UrbHeader.Function) {
    case URB_FUNCTION_SELECT_CONFIGURATION:
        SelectConfig(j);
        break;
    case URB_FUNCTION_SELECT_INTERFACE:
        SelectIface(j);
        break;
    default:
        PipeRequest(j);
        break;
    }
}

/* A system worker thread's (ExQueueWorkItem): IRQL PASSIVE_LEVEL, no lock
   held. The count of queued jobs the unload waits on falls last (design
   record 0016, section 4.2). */
static VOID NTAPI JobWork(PVOID Ctx)
{
    UD_JOB *j = (UD_JOB *)Ctx;

    if (!WdmRunInWorker(JobW, j)) {
        j->St = STATUS_IO_TIMEOUT;
        if (j->Urb != NULL) j->Urb->UrbHeader.Status = USBD_STATUS_XACT_ERROR;
    }
    j->Irp->IoStatus.Status = j->St;
    if (j->Code == UD_JOB_POWER) PoStartNextPowerIrp(j->Irp);
    IoCompleteRequest(j->Irp, IO_NO_INCREMENT);
    InterlockedDecrement(&j->F->Pending);
    ExFreePool(j);
    InterlockedDecrement(&RdcuEhciJobs);
}

/* runs in the worker: now (PASSIVE_LEVEL) or through a work item */
static NTSTATUS Job(UD_FUNC *F, PIRP Irp, PURB Urb, ULONG Code)
{
    UD_JOB *j;

    /* rdcuehci.sys: never at once inside a deferred run of the core, where
       a completion routine may send it: its work would call the core's work
       entries from deferred context (rdc-usb-core record 0056, step 9);
       queued, it runs once the worker lets the core's mutex go */
    /* nor inside a SELECT_CONFIGURATION (UdSelecting): queued, it runs
       once the selection has ended and the mutex is let go */
    if (KeGetCurrentIrql() == PASSIVE_LEVEL && !RdcuEhciInDeferred() && !UdSelecting) {
        UD_JOB jj;
        RtlZeroMemory(&jj, sizeof(jj));
        jj.F = F;
        jj.Irp = Irp;
        jj.Urb = Urb;
        jj.Code = Code;
        if (UsbDebugLevel >= LOG_TRACE) {
            UsbLog(LOG_TRACE, "usbdi: irp %p job %x\n", Irp, Urb ? Urb->UrbHeader.Function : Code);
        }
        if (!WdmRunInWorker(JobW, &jj)) {
            jj.St = STATUS_IO_TIMEOUT;
            if (jj.Urb != NULL) jj.Urb->UrbHeader.Status = USBD_STATUS_XACT_ERROR;
        }
        Irp->IoStatus.Status = jj.St;
        if (Code == UD_JOB_POWER) PoStartNextPowerIrp(Irp);
        IoCompleteRequest(Irp, IO_NO_INCREMENT);
        return jj.St;
    }
    j = (UD_JOB *)ExAllocatePoolWithTag(NonPagedPool, sizeof(*j), UD_TAG);
    if (j == NULL) {
        Irp->IoStatus.Status = STATUS_INSUFFICIENT_RESOURCES;
        if (Code == UD_JOB_POWER) PoStartNextPowerIrp(Irp);
        IoCompleteRequest(Irp, IO_NO_INCREMENT);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    j->F = F;
    j->Irp = Irp;
    j->Urb = Urb;
    j->Code = Code;
    InterlockedIncrement(&F->Pending);
    IoMarkIrpPending(Irp);
    InterlockedIncrement(&RdcuEhciJobs);
    ExInitializeWorkItem(&j->Wi, JobWork, j);
    ExQueueWorkItem(&j->Wi, DelayedWorkQueue);
    return STATUS_PENDING;
}

/* ------------------------------------------------------------------ */
/* URBs                                                                 */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* rdcuehci.sys: a ghost's answers (issue 0018; question 564)           */
/* ------------------------------------------------------------------ */

/* RdcuEhciGhostUrb names the URB functions by the kit's values. */
typedef char GhostUrbValues[(URB_FUNCTION_SELECT_CONFIGURATION == 0x0000 && URB_FUNCTION_ABORT_PIPE == 0x0002 &&
                             URB_FUNCTION_CONTROL_TRANSFER == 0x0008 &&
                             URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER == 0x0009 &&
                             URB_FUNCTION_ISOCH_TRANSFER == 0x000A &&
                             URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE == 0x000B &&
                             URB_FUNCTION_SYNC_RESET_PIPE_AND_CLEAR_STALL == 0x001E &&
                             URB_FUNCTION_SYNC_RESET_PIPE == 0x0030 && URB_FUNCTION_SYNC_CLEAR_STALL == 0x0031)
                            ? 1 : -1];

/* Handles a ghost hands out, which nothing resolves: its held transfers
   name none of its pipes, and every other request is answered without
   one. */
#define GHOST_IFACE_COOKIE(n) ((USBD_INTERFACE_HANDLE)(ULONG_PTR)(0x48430000UL | (n)))
#define GHOST_PIPE_COOKIE(a)  ((USBD_PIPE_HANDLE)(ULONG_PTR)(0x48470000UL | (a)))

/* A ghost's held transfer ended as cancelled, its request taken off the
   held list by the caller. Completed by this thread: a ghost serves 98 SE
   and ME, whose class drivers sit on this driver's own devnodes, so
   usbccgp's second completion, which the queues' cancel avoids, cannot
   come (record 0016, section 4.1). IRQL: <= DISPATCH_LEVEL; no lock
   held. */
static void GhostEnd(UD_REQ *R)
{
    PIRP irp = R->Irp;
    UD_FUNC *f = R->F;

    R->Urb->UrbHeader.Status = USBD_STATUS_CANCELED;
    R->Urb->UrbBulkOrInterruptTransfer.TransferBufferLength = 0;
    ExFreePool(R);
    irp->IoStatus.Status = STATUS_CANCELLED;
    irp->IoStatus.Information = 0;
    InterlockedDecrement(&f->Pending);
    if (UsbDebugLevel >= LOG_TRACE) {
        UsbLog(LOG_TRACE, "usbdi: irp %p held by a ghost, cancelled\n", irp);
    }
    IoCompleteRequest(irp, IO_NO_INCREMENT);
}

/* The cancel routine of a ghost's held transfer: the request taken off the
   held list unless a drain took it first (DriverContext[0] cleared), then
   ended here. IRQL: DISPATCH_LEVEL; the cancel spin lock held, let go. */
static VOID NTAPI GhostCancel(PDEVICE_OBJECT Dev, PIRP Irp)
{
    UD_REQ *r;
    KIRQL irql;

    (void)Dev;
    IoReleaseCancelSpinLock(Irp->CancelIrql);
    KeAcquireSpinLock(&UdLock, &irql);
    r = (UD_REQ *)Irp->Tail.Overlay.DriverContext[0];
    if (r != NULL) {
        RemoveEntryList(&r->Link);
        Irp->Tail.Overlay.DriverContext[0] = NULL;
    }
    KeReleaseSpinLock(&UdLock, irql);
    if (r != NULL) {
        GhostEnd(r);
    }
}

/* A ghost's held transfers ended as cancelled: at an abort or reset of a
   pipe, at its STOP, its surprise removal and its REMOVE; at the last
   three (Close) it holds nothing more, so a transfer dispatched while the
   drain runs is refused rather than held past it. One whose cancel
   routine is already running is left to it. IRQL: <= DISPATCH_LEVEL; no
   lock held. */
static void GhostDrain(UD_FUNC *F, BOOLEAN Close)
{
    LIST_ENTRY mine;
    PLIST_ENTRY e;
    KIRQL irql;

    if (!F->Ghost) {
        return;
    }
    InitializeListHead(&mine);
    KeAcquireSpinLock(&UdLock, &irql);
    if (Close) {
        F->GhostClosed = TRUE;
    }
    e = F->GhostHeld.Flink;
    while (e != &F->GhostHeld) {
        UD_REQ *r = CONTAINING_RECORD(e, UD_REQ, Link);

        e = e->Flink;
        if (IoSetCancelRoutine(r->Irp, NULL) != NULL) {
            RemoveEntryList(&r->Link);
            r->Irp->Tail.Overlay.DriverContext[0] = NULL;
            InsertTailList(&mine, &r->Link);
        }
    }
    KeReleaseSpinLock(&UdLock, irql);
    while (!IsListEmpty(&mine)) {
        GhostEnd(CONTAINING_RECORD(RemoveHeadList(&mine), UD_REQ, Link));
    }
}

/* A ghost's transfer held until cancelled or drained, the cancel routine
   set under UdLock as Queue sets it. IRQL: <= DISPATCH_LEVEL; no lock
   held. */
static NTSTATUS GhostHold(UD_FUNC *F, PIRP Irp, PURB U)
{
    UD_REQ *r = NewReq(F, Irp, U, 0);
    KIRQL irql;

    if (r == NULL) {
        return Fail(Irp, U, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    InterlockedIncrement(&F->Pending);
    IoMarkIrpPending(Irp);
    Irp->Tail.Overlay.DriverContext[0] = r;
    U->UrbHeader.Status = USBD_STATUS_PENDING;
    KeAcquireSpinLock(&UdLock, &irql);
    if (F->GhostClosed) {
        /* its STOP or removal has drained it: refused as a departed
           device's, never held past the drain */
        Irp->Tail.Overlay.DriverContext[0] = NULL;
        KeReleaseSpinLock(&UdLock, irql);
        U->UrbHeader.Status = USBD_STATUS_DEVICE_GONE;
        InterlockedDecrement(&F->Pending);
        ExFreePool(r);
        Irp->IoStatus.Status = STATUS_NO_SUCH_DEVICE;
        IoCompleteRequest(Irp, IO_NO_INCREMENT);
        return STATUS_PENDING;
    }
    InsertTailList(&F->GhostHeld, &r->Link);
    IoSetCancelRoutine(Irp, GhostCancel);
    if (RdcuEhciQueueCancel(Irp->Cancel, Irp->Cancel && IoSetCancelRoutine(Irp, NULL) != NULL)
        == RDCU_EHCI_QUEUE_UNDO) {
        RemoveEntryList(&r->Link);
        Irp->Tail.Overlay.DriverContext[0] = NULL;
        KeReleaseSpinLock(&UdLock, irql);
        U->UrbHeader.Status = USBD_STATUS_CANCELED;
        InterlockedDecrement(&F->Pending);
        ExFreePool(r);
        Irp->IoStatus.Status = STATUS_CANCELLED;
        IoCompleteRequest(Irp, IO_NO_INCREMENT);
        return STATUS_PENDING;
    }
    KeReleaseSpinLock(&UdLock, irql);
    UsbLog(LOG_INFO, "usbdi: device %u: ghost held a transfer\n", F->DevIndex);
    return STATUS_PENDING;
}

/* A ghost's SELECT_CONFIGURATION: every interface asked for checked
   against the function's copy of its configuration (its own interface, an
   alternate the copy has, room for its pipes), then answered from the copy
   with handles nothing resolves; nothing is configured. IRQL: <=
   DISPATCH_LEVEL; no lock held. */
static NTSTATUS GhostSelect(UD_FUNC *F, PIRP Irp, PURB U)
{
    struct _URB_SELECT_CONFIGURATION *s = &U->UrbSelectConfiguration;
    UCHAR *end = (UCHAR *)U + U->UrbHeader.Length;
    ULONG base = FIELD_OFFSET(USBD_INTERFACE_INFORMATION, Pipes);
    PUSBD_INTERFACE_INFORMATION info;
    ULONG n = 0;
    int pass;

    if (U->UrbHeader.Length < FIELD_OFFSET(struct _URB_SELECT_CONFIGURATION, Interface)) {
        return Fail(Irp, U, USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR);
    }
    if (s->ConfigurationDescriptor == NULL) {
        s->ConfigurationHandle = NULL;
        return Succeed(Irp, U);
    }
    if (F->Cfg == NULL) {
        return Fail(Irp, U, USBD_STATUS_DEVICE_GONE);
    }
    /* pass 0 checks every entry, pass 1 answers */
    for (pass = 0; pass < 2; pass++) {
        UCHAR *cursor;

        for (cursor = (UCHAR *)&s->Interface; cursor < end; cursor += info->Length) {
            ULONG at, e, pipes;

            if ((ULONG)(end - cursor) < base) {
                if (pass == 0) return Fail(Irp, U, USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR);
                break;
            }
            info = (PUSBD_INTERFACE_INFORMATION)cursor;
            if (info->Length == 0) {
                break;
            }
            at = RdcuEhciCfgFindIface(F->Cfg, F->CfgLen, info->InterfaceNumber, info->AlternateSetting);
            if (info->Length < base || info->Length > (ULONG)(end - cursor) || info->InterfaceNumber >= 32 ||
                !Owns(F, info->InterfaceNumber) || at == RDCU_EHCI_CFG_NONE ||
                info->Length < base + F->Cfg[at + 4] * sizeof(USBD_PIPE_INFORMATION)) {
                if (pass == 0) return Fail(Irp, U, USBD_STATUS_INAVLID_CONFIGURATION_DESCRIPTOR);
                break;
            }
            if (pass == 0) {
                continue;
            }
            info->Class = F->Cfg[at + 5];
            info->SubClass = F->Cfg[at + 6];
            info->Protocol = F->Cfg[at + 7];
            info->Reserved = 0;
            info->InterfaceHandle = GHOST_IFACE_COOKIE(info->InterfaceNumber);
            pipes = 0;
            for (e = 0; e < F->Cfg[at + 4]; e++) {
                ULONG ep = RdcuEhciCfgEndpoint(F->Cfg, F->CfgLen, at, e);
                USHORT mps;
                UCHAR type;

                if (ep == RDCU_EHCI_CFG_NONE) {
                    break;
                }
                mps = GET16(F->Cfg + ep + 4);
                type = (UCHAR)(F->Cfg[ep + 3] & 3);
                info->Pipes[e].MaximumPacketSize = (USHORT)((mps & 0x7FF) *
                    (F->Speed == USB_SPEED_HIGH && (type == USB_EP_ISOCH || type == USB_EP_INTERRUPT) ?
                     ((mps >> 11) & 3) + 1 : 1));
                info->Pipes[e].EndpointAddress = F->Cfg[ep + 2];
                info->Pipes[e].Interval = F->Cfg[ep + 6];
                info->Pipes[e].PipeType = (USBD_PIPE_TYPE)type;
                info->Pipes[e].PipeHandle = GHOST_PIPE_COOKIE(F->Cfg[ep + 2]);
                if (info->Pipes[e].MaximumTransferSize == 0 || info->Pipes[e].MaximumTransferSize > 0x400000) {
                    info->Pipes[e].MaximumTransferSize = 0x10000;
                }
                pipes++;
            }
            info->NumberOfPipes = pipes;
            n++;
        }
    }
    s->ConfigurationHandle = (USBD_CONFIGURATION_HANDLE)F;
    UsbLog(LOG_INFO, "usbdi: device %u: ghost answered SELECT_CONFIGURATION, %u interface(s)\n", F->DevIndex, n);
    return Succeed(Irp, U);
}

/* A ghost's URB (RdcuEhciGhostUrb). IRQL: <= DISPATCH_LEVEL; no lock
   held. */
static NTSTATUS GhostUrb(UD_FUNC *F, PIRP Irp, PURB U)
{
    USHORT fn = U->UrbHeader.Function;
    UCHAR setup[8];
    const UCHAR *setupp = NULL;
    PVOID buf = NULL;
    PMDL mdl = NULL;
    ULONG len = 0;
    ULONG which;

    switch (RdcuEhciGhostUrb(fn)) {
    case RDCU_EHCI_GHOST_SELECT:
        return GhostSelect(F, Irp, U);
    case RDCU_EHCI_GHOST_HOLD:
        return GhostHold(F, Irp, U);
    case RDCU_EHCI_GHOST_ABORT:
        GhostDrain(F, FALSE);
        return Succeed(Irp, U);
    case RDCU_EHCI_GHOST_CONTROL:
        if (fn == URB_FUNCTION_CONTROL_TRANSFER) {
            setupp = U->UrbControlTransfer.SetupPacket;
            buf = U->UrbControlTransfer.TransferBuffer;
            mdl = U->UrbControlTransfer.TransferBufferMDL;
            len = U->UrbControlTransfer.TransferBufferLength;
        } else {
            struct _URB_CONTROL_DESCRIPTOR_REQUEST *dr = &U->UrbControlDescriptorRequest;

            setup[0] = 0x80;
            setup[1] = USB_REQ_GET_DESCRIPTOR;
            setup[2] = dr->Index;
            setup[3] = dr->DescriptorType;
            setup[4] = (UCHAR)dr->LanguageId;
            setup[5] = (UCHAR)(dr->LanguageId >> 8);
            setup[6] = (UCHAR)dr->TransferBufferLength;
            setup[7] = (UCHAR)(dr->TransferBufferLength >> 8);
            setupp = setup;
            buf = dr->TransferBuffer;
            mdl = dr->TransferBufferMDL;
            len = dr->TransferBufferLength;
        }
        which = XhciFuncGhostDescriptor(setupp);
        if (which != XHCI_FUNC_GHOST_NONE) {
            const UCHAR *from = which == XHCI_FUNC_GHOST_DEVICE ? F->DevDesc : F->Cfg;
            ULONG fromLen = which == XHCI_FUNC_GHOST_DEVICE ? sizeof(F->DevDesc) : (F->Cfg != NULL ? F->CfgLen : 0);
            ULONG n = XhciFuncGhostCopyLength(len, (ULONG)setupp[6] | ((ULONG)setupp[7] << 8), fromLen);
            UCHAR *dst = n ? ClientBuffer(buf, mdl) : NULL;

            if (n != 0 && dst == NULL) {
                return Fail(Irp, U, USBD_STATUS_INSUFFICIENT_RESOURCES);
            }
            if (n != 0) {
                RtlCopyMemory(dst, from, n);
            }
            U->UrbControlTransfer.TransferBufferLength = n;
            UsbLog(LOG_INFO, "usbdi: device %u: ghost answered a descriptor, type %u\n", F->DevIndex, which);
            return Succeed(Irp, U);
        }
        break;
    default:
        break;
    }
    UsbLog(LOG_INFO, "usbdi: device %u: ghost refused URB function %x\n", F->DevIndex, fn);
    return Fail(Irp, U, USBD_STATUS_DEVICE_GONE);
}

static NTSTATUS Urb(UD_FUNC *F, PIRP Irp, PURB U)
{
    USHORT fn = U->UrbHeader.Function;
    struct _URB_CONTROL_DESCRIPTOR_REQUEST *dr = &U->UrbControlDescriptorRequest;
    struct _URB_CONTROL_FEATURE_REQUEST *fr = &U->UrbControlFeatureRequest;
    struct _URB_CONTROL_GET_STATUS_REQUEST *gs = &U->UrbControlGetStatusRequest;
    struct _URB_CONTROL_VENDOR_OR_CLASS_REQUEST *vc = &U->UrbControlVendorClassRequest;

    if (F->Ghost && (F->Dead || F->Dev == NULL)) {
        return GhostUrb(F, Irp, U);
    }
    if (F->Dead || F->Dev == NULL) {
        return Fail(Irp, U, USBD_STATUS_DEVICE_GONE);
    }
    U->UrbHeader.Status = USBD_STATUS_PENDING;
    switch (fn) {
    case URB_FUNCTION_SELECT_CONFIGURATION:
    case URB_FUNCTION_SELECT_INTERFACE:
    case URB_FUNCTION_ABORT_PIPE:
    case URB_FUNCTION_SYNC_RESET_PIPE_AND_CLEAR_STALL:
    case URB_FUNCTION_SYNC_RESET_PIPE:
    case URB_FUNCTION_SYNC_CLEAR_STALL:
        return Job(F, Irp, U, 0);
    case URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER:
        return Transfer(F, Irp, U);
    case URB_FUNCTION_ISOCH_TRANSFER:
        return Isoch(F, Irp, U);
    case URB_FUNCTION_CONTROL_TRANSFER: {
        struct _URB_CONTROL_TRANSFER *c = &U->UrbControlTransfer;
        UCHAR *s = c->SetupPacket;
        BOOLEAN in = (c->TransferFlags & USBD_TRANSFER_DIRECTION_IN) != 0 || (s[0] & 0x80) != 0;
        if (c->PipeHandle != NULL && PipeOf(F, c->PipeHandle) == NULL) {
            return Fail(Irp, U, USBD_STATUS_INVALID_PIPE_HANDLE);
        }
        return Control(F, Irp, U, (UCHAR)(s[0] & 0x7F), s[1], (USHORT)(s[2] | (s[3] << 8)),
                       (USHORT)(s[4] | (s[5] << 8)), c->TransferBuffer, c->TransferBufferMDL,
                       c->TransferBufferLength, in);
    }
    case URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE:
    case URB_FUNCTION_GET_DESCRIPTOR_FROM_INTERFACE:
    case URB_FUNCTION_GET_DESCRIPTOR_FROM_ENDPOINT: {
        UCHAR rcp = fn == URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE ? 0 :
                    fn == URB_FUNCTION_GET_DESCRIPTOR_FROM_INTERFACE ? 1 : 2;
        return Control(F, Irp, U, rcp, USB_REQ_GET_DESCRIPTOR, (USHORT)((dr->DescriptorType << 8) | dr->Index),
                       dr->LanguageId, dr->TransferBuffer, dr->TransferBufferMDL, dr->TransferBufferLength, TRUE);
    }
    case URB_FUNCTION_SET_DESCRIPTOR_TO_DEVICE:
    case URB_FUNCTION_SET_DESCRIPTOR_TO_INTERFACE:
    case URB_FUNCTION_SET_DESCRIPTOR_TO_ENDPOINT: {
        UCHAR rcp = fn == URB_FUNCTION_SET_DESCRIPTOR_TO_DEVICE ? 0 :
                    fn == URB_FUNCTION_SET_DESCRIPTOR_TO_INTERFACE ? 1 : 2;
        return Control(F, Irp, U, rcp, 7, (USHORT)((dr->DescriptorType << 8) | dr->Index), dr->LanguageId,
                       dr->TransferBuffer, dr->TransferBufferMDL, dr->TransferBufferLength, FALSE);
    }
    case URB_FUNCTION_SET_FEATURE_TO_DEVICE:
    case URB_FUNCTION_SET_FEATURE_TO_INTERFACE:
    case URB_FUNCTION_SET_FEATURE_TO_ENDPOINT:
    case URB_FUNCTION_SET_FEATURE_TO_OTHER:
    case URB_FUNCTION_CLEAR_FEATURE_TO_DEVICE:
    case URB_FUNCTION_CLEAR_FEATURE_TO_INTERFACE:
    case URB_FUNCTION_CLEAR_FEATURE_TO_ENDPOINT:
    case URB_FUNCTION_CLEAR_FEATURE_TO_OTHER: {
        BOOLEAN set = fn == URB_FUNCTION_SET_FEATURE_TO_DEVICE || fn == URB_FUNCTION_SET_FEATURE_TO_INTERFACE ||
                      fn == URB_FUNCTION_SET_FEATURE_TO_ENDPOINT || fn == URB_FUNCTION_SET_FEATURE_TO_OTHER;
        UCHAR rcp = (fn == URB_FUNCTION_SET_FEATURE_TO_DEVICE || fn == URB_FUNCTION_CLEAR_FEATURE_TO_DEVICE) ? 0 :
                    (fn == URB_FUNCTION_SET_FEATURE_TO_INTERFACE || fn == URB_FUNCTION_CLEAR_FEATURE_TO_INTERFACE) ? 1 :
                    (fn == URB_FUNCTION_SET_FEATURE_TO_ENDPOINT || fn == URB_FUNCTION_CLEAR_FEATURE_TO_ENDPOINT) ? 2 : 3;
        return Control(F, Irp, U, rcp, (UCHAR)(set ? USB_REQ_SET_FEATURE : USB_REQ_CLEAR_FEATURE), fr->FeatureSelector,
                       fr->Index, NULL, NULL, 0, FALSE);
    }
    case URB_FUNCTION_GET_STATUS_FROM_DEVICE:
    case URB_FUNCTION_GET_STATUS_FROM_INTERFACE:
    case URB_FUNCTION_GET_STATUS_FROM_ENDPOINT:
    case URB_FUNCTION_GET_STATUS_FROM_OTHER: {
        UCHAR rcp = fn == URB_FUNCTION_GET_STATUS_FROM_DEVICE ? 0 : fn == URB_FUNCTION_GET_STATUS_FROM_INTERFACE ? 1 :
                    fn == URB_FUNCTION_GET_STATUS_FROM_ENDPOINT ? 2 : 3;
        return Control(F, Irp, U, rcp, USB_REQ_GET_STATUS, 0, gs->Index, gs->TransferBuffer, gs->TransferBufferMDL,
                       gs->TransferBufferLength < 2 ? gs->TransferBufferLength : 2, TRUE);
    }
    case URB_FUNCTION_VENDOR_DEVICE:
    case URB_FUNCTION_VENDOR_INTERFACE:
    case URB_FUNCTION_VENDOR_ENDPOINT:
    case URB_FUNCTION_VENDOR_OTHER:
    case URB_FUNCTION_CLASS_DEVICE:
    case URB_FUNCTION_CLASS_INTERFACE:
    case URB_FUNCTION_CLASS_ENDPOINT:
    case URB_FUNCTION_CLASS_OTHER: {
        BOOLEAN vendor = fn == URB_FUNCTION_VENDOR_DEVICE || fn == URB_FUNCTION_VENDOR_INTERFACE ||
                         fn == URB_FUNCTION_VENDOR_ENDPOINT || fn == URB_FUNCTION_VENDOR_OTHER;
        UCHAR rcp = (fn == URB_FUNCTION_VENDOR_DEVICE || fn == URB_FUNCTION_CLASS_DEVICE) ? 0 :
                    (fn == URB_FUNCTION_VENDOR_INTERFACE || fn == URB_FUNCTION_CLASS_INTERFACE) ? 1 :
                    (fn == URB_FUNCTION_VENDOR_ENDPOINT || fn == URB_FUNCTION_CLASS_ENDPOINT) ? 2 : 3;
        return Control(F, Irp, U, (UCHAR)((vendor ? USB_RT_VENDOR : USB_RT_CLASS) | rcp | vc->RequestTypeReservedBits),
                       vc->Request, vc->Value, vc->Index, vc->TransferBuffer, vc->TransferBufferMDL,
                       vc->TransferBufferLength, (BOOLEAN)((vc->TransferFlags & USBD_TRANSFER_DIRECTION_IN) != 0));
    }
    case URB_FUNCTION_GET_CONFIGURATION: {
        struct _URB_CONTROL_GET_CONFIGURATION_REQUEST *g = &U->UrbControlGetConfigurationRequest;
        return Control(F, Irp, U, 0, USB_REQ_GET_CONFIGURATION, 0, 0, g->TransferBuffer, g->TransferBufferMDL,
                       g->TransferBufferLength ? 1 : 0, TRUE);
    }
    case URB_FUNCTION_GET_INTERFACE: {
        struct _URB_CONTROL_GET_INTERFACE_REQUEST *g = &U->UrbControlGetInterfaceRequest;
        return Control(F, Irp, U, 1, 10, 0, g->Interface, g->TransferBuffer, g->TransferBufferMDL,
                       g->TransferBufferLength ? 1 : 0, TRUE);
    }
    case URB_FUNCTION_GET_MS_FEATURE_DESCRIPTOR: {
        /* the vendor code is in the MS OS string descriptor (0xEE); the usual devices use the request the
           descriptor names - a vendor request with wIndex = the feature */
        /* the 2000 DDK's URB union does not hold it (rdcu_ehci_usbdi.h) */
        struct _URB_OS_FEATURE_DESCRIPTOR_REQUEST *m = (struct _URB_OS_FEATURE_DESCRIPTOR_REQUEST *)U;
        return Control(F, Irp, U, (UCHAR)(USB_RT_VENDOR | (m->Recipient & 3)), 0x01 /* common vendor code */,
                       (USHORT)(m->InterfaceNumber | (m->MS_PageIndex << 8)), m->MS_FeatureDescriptorIndex,
                       m->TransferBuffer, m->TransferBufferMDL, m->TransferBufferLength, TRUE);
    }
    case URB_FUNCTION_GET_CURRENT_FRAME_NUMBER:
        U->UrbGetCurrentFrameNumber.FrameNumber = OsTimeMs();
        return Succeed(Irp, U);
    case URB_FUNCTION_GET_FRAME_LENGTH:
        U->UrbGetFrameLength.FrameLength = 12000 - 1;
        U->UrbGetFrameLength.FrameNumber = OsTimeMs();
        return Succeed(Irp, U);
    case URB_FUNCTION_TAKE_FRAME_LENGTH_CONTROL:
    case URB_FUNCTION_RELEASE_FRAME_LENGTH_CONTROL:
    case URB_FUNCTION_SET_FRAME_LENGTH:
        return Succeed(Irp, U);
    default:
        UsbLog(LOG_DBG, "usbdi: device %u: URB function %x not supported\n", F->DevIndex, fn);
        return Fail(Irp, U, USBD_STATUS_INVALID_URB_FUNCTION);
    }
}

/* IRP_MJ_INTERNAL_DEVICE_CONTROL of a USB PDO */
NTSTATUS UsbdiInternal(UD_FUNC *F, PIRP Irp)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(Irp);
    ULONG code = sp->Parameters.DeviceIoControl.IoControlCode;
    NTSTATUS st;

    if (code != IOCTL_INTERNAL_USB_SUBMIT_URB) {
        UsbLog(LOG_DBG, "usbdi: device %u: irp %p ioctl %x\n", F->DevIndex, Irp, code);
    }
    switch (code) {
    case IOCTL_INTERNAL_USB_SUBMIT_URB:
        return Urb(F, Irp, (PURB)sp->Parameters.Others.Argument1);
    case IOCTL_INTERNAL_USB_GET_PORT_STATUS:
        if (sp->Parameters.Others.Argument1 != NULL) {
            *(PULONG)sp->Parameters.Others.Argument1 = (F->Dead || F->Dev == NULL) ? 0 :
                                                       (USBD_PORT_ENABLED | USBD_PORT_CONNECTED);
        }
        st = STATUS_SUCCESS;
        break;
    case IOCTL_INTERNAL_USB_RESET_PORT:
        if (F->Dead || F->Dev == NULL) {
            st = STATUS_NO_SUCH_DEVICE;
            break;
        }
        return Job(F, Irp, NULL, code);
    case IOCTL_INTERNAL_USB_CYCLE_PORT:
        /* the device leaves and comes back: Windows loads its driver anew */
        F->Dead = TRUE;
        Kick = 1;
        OsWakeWorker();
        st = STATUS_SUCCESS;
        break;
    case IOCTL_INTERNAL_USB_ENABLE_PORT:
        st = STATUS_SUCCESS;
        break;
    case IOCTL_INTERNAL_USB_GET_HUB_COUNT:
        if (sp->Parameters.Others.Argument1 != NULL) {
            (*(PULONG)sp->Parameters.Others.Argument1)++;
        }
        st = STATUS_SUCCESS;
        break;
    case IOCTL_INTERNAL_USB_GET_BUS_INFO:
        if (Irp->AssociatedIrp.SystemBuffer != NULL &&
            sp->Parameters.DeviceIoControl.OutputBufferLength >= sizeof(USB_BUS_NOTIFICATION)) {
            PUSB_BUS_NOTIFICATION b = (PUSB_BUS_NOTIFICATION)Irp->AssociatedIrp.SystemBuffer;
            RtlZeroMemory(b, sizeof(*b));
            b->NotificationType = 0;
            b->TotalBandwidth = F->Speed == USB_SPEED_HIGH ? 480000 : 12000;
            b->ConsumedBandwidth = 0;
            b->ControllerNameLength = 0;
            Irp->IoStatus.Information = sizeof(*b);
            st = STATUS_SUCCESS;
        } else {
            st = STATUS_BUFFER_TOO_SMALL;
        }
        break;
    default:
        st = STATUS_NOT_SUPPORTED;      /* idle notification (selective suspend), hub and controller names */
        break;
    }
    Irp->IoStatus.Status = st;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return st;
}

/* ------------------------------------------------------------------ */
/* USBDI bus interface                                                  */
/* ------------------------------------------------------------------ */

static VOID NTAPI IfRef(PVOID Ctx) { (void)Ctx; }

static VOID NTAPI IfGetVersion(PVOID Ctx, PUSBD_VERSION_INFORMATION Info, PULONG Speed)
{
    UD_FUNC *f = (UD_FUNC *)Ctx;

    UsbLog(LOG_DBG, "usbdi: device %u: USBDI version asked\n", f->DevIndex);
    if (Info != NULL) {
        Info->USBDI_Version = 0x500;        /* Windows XP */
        Info->Supported_USB_Version = 0x200;
    }
    if (Speed != NULL) {
        *Speed = f->Speed == USB_SPEED_HIGH || f->Speed == USB_SPEED_SUPER ? 2 /* USB 2.0 */ : 1;
    }
}

static NTSTATUS NTAPI IfBusTime(PVOID Ctx, PULONG Frame)
{
    (void)Ctx;
    if (Frame != NULL) {
        *Frame = OsTimeMs();
    }
    return STATUS_SUCCESS;
}

static NTSTATUS NTAPI IfIsoOut(PVOID Ctx, PURB U)
{
    (void)Ctx;
    (void)U;
    return STATUS_NOT_SUPPORTED;
}

/* level 0: bandwidth; level 1: bandwidth and the controller's name (usbvideo.sys asks for it) */
static NTSTATUS NTAPI IfBusInfo(PVOID Ctx, ULONG Level, PVOID Buf, PULONG Len, PULONG Actual)
{
    /* rdcuehci.sys: no controller name, as rdcuxhci.sys answers level 1;
       USBNT named another project's driver to a client (design record
       0020, question 529) */
    static const WCHAR name[] = L"";
    UD_FUNC *f = (UD_FUNC *)Ctx;
    ULONG fixed = Level == 0 ? sizeof(USB_BUS_INFORMATION_LEVEL_0) :
                  FIELD_OFFSET(USB_BUS_INFORMATION_LEVEL_1, ControllerNameUnicodeString);
    ULONG need = fixed + (Level == 1 ? sizeof(name) - sizeof(WCHAR) : 0);
    ULONG bw = (f->Speed == USB_SPEED_HIGH || f->Speed == USB_SPEED_SUPER) ? 480000 : 12000;

    UsbLog(LOG_DBG, "usbdi: device %u: bus information level %u, %u bytes\n", f->DevIndex, Level, Len ? *Len : 0);
    if (Actual != NULL) {
        *Actual = need;
    }
    if (Level > 1) {
        return STATUS_NOT_SUPPORTED;
    }
    if (Len == NULL || Buf == NULL || *Len < fixed) {
        return STATUS_BUFFER_TOO_SMALL;
    }
    if (Level == 0) {
        PUSB_BUS_INFORMATION_LEVEL_0 b = (PUSB_BUS_INFORMATION_LEVEL_0)Buf;
        b->TotalBandwidth = bw;
        b->ConsumedBandwidth = 0;
    } else {
        PUSB_BUS_INFORMATION_LEVEL_1 b = (PUSB_BUS_INFORMATION_LEVEL_1)Buf;
        ULONG room = *Len - fixed, n = sizeof(name) - sizeof(WCHAR);
        b->TotalBandwidth = bw;
        b->ConsumedBandwidth = 0;
        b->ControllerNameLength = n;
        RtlCopyMemory(b->ControllerNameUnicodeString, name, room < n ? room : n);
        if (room < n) {
            return STATUS_BUFFER_TOO_SMALL;
        }
    }
    return STATUS_SUCCESS;
}

/* rdcuehci.sys: TRUE exactly when the device's own link is High Speed,
   FALSE for Low and Full Speed, the meaning rdcuxhci.sys's
   hcdBusifHighSpeed gives it (src/wdm/rdcu_hcd_urb.c), so that a client may
   take TRUE as High Speed whatever descriptors it was given (design record
   0079, section 3; question 1902). No device of this driver's controllers
   has a SuperSpeed link. IRQL: any; no lock held. */
static BOOLEAN NTAPI IfHighSpeed(PVOID Ctx)
{
    UD_FUNC *f = (UD_FUNC *)Ctx;

    return f->Speed == USB_SPEED_HIGH;
}

static NTSTATUS QueryInterface(UD_FUNC *F, PIO_STACK_LOCATION Sp, NTSTATUS Cur)
{
    PUSB_BUS_INTERFACE_USBDI_V1 i = (PUSB_BUS_INTERFACE_USBDI_V1)Sp->Parameters.QueryInterface.Interface;
    static const GUID usbdi = { 0xb1a96a13, 0x3de0, 0x4574, { 0x9b, 0x01, 0xc0, 0x8f, 0xea, 0xb3, 0x18, 0xd6 } };
    USHORT ver = Sp->Parameters.QueryInterface.Version;

    if (Sp->Parameters.QueryInterface.InterfaceType != NULL) {
        const GUID *g = Sp->Parameters.QueryInterface.InterfaceType;
        UsbLog(LOG_DBG, "usbdi: device %u: interface %08x-%04x-%04x-%02x%02x version %u size %u\n", F->DevIndex,
               g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1], Sp->Parameters.QueryInterface.Version,
               Sp->Parameters.QueryInterface.Size);
    }
    if (Sp->Parameters.QueryInterface.InterfaceType == NULL ||
        RtlCompareMemory(Sp->Parameters.QueryInterface.InterfaceType, &usbdi, sizeof(GUID)) != sizeof(GUID)) {
        return Cur;
    }
    if (ver > 1) {
        ver = 1;
    }
    if (Sp->Parameters.QueryInterface.Size < (ver == 0 ? sizeof(USB_BUS_INTERFACE_USBDI_V0) :
                                              sizeof(USB_BUS_INTERFACE_USBDI_V1))) {
        return STATUS_INVALID_PARAMETER;
    }
    i->Size = (USHORT)(ver == 0 ? sizeof(USB_BUS_INTERFACE_USBDI_V0) : sizeof(USB_BUS_INTERFACE_USBDI_V1));
    i->Version = ver;
    i->BusContext = F;
    i->InterfaceReference = IfRef;
    i->InterfaceDereference = IfRef;
    i->GetUSBDIVersion = IfGetVersion;
    i->QueryBusTime = IfBusTime;
    i->SubmitIsoOutUrb = IfIsoOut;
    i->QueryBusInformation = IfBusInfo;
    if (ver >= 1) {
        i->IsDeviceHighSpeed = IfHighSpeed;
    }
    return STATUS_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* Plug and Play, power                                                 */
/* ------------------------------------------------------------------ */

static WCHAR *WStr(WCHAR *D, const char *S)
{
    while (*S) {
        *D++ = (WCHAR)(UCHAR)*S++;
    }
    *D = 0;
    return D;
}

static WCHAR *WHex(WCHAR *D, ULONG V, int Digits)
{
    int i;

    for (i = Digits - 1; i >= 0; i--) {
        ULONG n = (V >> (4 * i)) & 15;
        *D++ = (WCHAR)(n < 10 ? L'0' + n : L'A' + n - 10);
    }
    *D = 0;
    return D;
}

static WCHAR *WDec(WCHAR *D, ULONG V, int Digits)
{
    int i;

    for (i = Digits - 1; i >= 0; i--) {
        ULONG p = 1, k;
        for (k = 0; k < (ULONG)i; k++) {
            p *= 10;
        }
        *D++ = (WCHAR)(L'0' + (V / p) % 10);
    }
    *D = 0;
    return D;
}

static WCHAR *VidPid(UD_FUNC *F, WCHAR *P, BOOLEAN Rev)
{
    P = WStr(P, "USB\\VID_");
    P = WHex(P, GET16(F->DevDesc + 8), 4);
    P = WStr(P, "&PID_");
    P = WHex(P, GET16(F->DevDesc + 10), 4);
    if (Rev) {
        P = WStr(P, "&REV_");
        P = WHex(P, GET16(F->DevDesc + 12), 4);
    }
    if (!F->Whole) {
        P = WStr(P, "&MI_");
        P = WHex(P, F->First, 2);
    }
    return P;
}

/* the class of the device, of the function (its interface association, as usbccgp has it) or of its
   (first) interface */
static void ClassOf(UD_FUNC *F, UCHAR *C, UCHAR *S, UCHAR *Pr)
{
    const UCHAR *end = F->Cfg + F->CfgLen, *d = F->Cfg;

    if (!F->Whole) {
        /* the function's class as XhciFuncSplit read it: its association's,
           else its first interface's (design record 0016, section 5) */
        *C = (UCHAR)F->Fn.Class;
        *S = (UCHAR)F->Fn.SubClass;
        *Pr = (UCHAR)F->Fn.Protocol;
        return;
    }
    *C = F->DevDesc[4];
    *S = F->DevDesc[5];
    *Pr = F->DevDesc[6];
    if (F->Whole && *C != 0 && *C != 0xEF) {
        return;
    }
    while ((d = UsbNextDesc(d, end)) != NULL) {
        if (!F->Whole && d[1] == 0x0B && d[0] >= 8 && d[2] == F->First) {
            *C = d[4];
            *S = d[5];
            *Pr = d[6];
            return;
        }
        if (d[1] == USB_DT_INTERFACE && d[0] >= 9 && (F->Whole || d[2] == F->First)) {
            *C = d[5];
            *S = d[6];
            *Pr = d[7];
            return;
        }
    }
}

static int CountIfaces(UD_FUNC *F)
{
    const UCHAR *end = F->Cfg + F->CfgLen, *d = F->Cfg;
    int n = 0;

    while ((d = UsbNextDesc(d, end)) != NULL) {
        if (d[1] == USB_DT_INTERFACE && d[0] >= 9 && d[3] == 0) {
            n++;
        }
    }
    return n;
}

/* a composite device for usbccgp (Windows XP): more than one interface, device class 0 or
   "interface association" (EF / 02 / 01) */
static BOOLEAN Composite(UD_FUNC *F)
{
    return F->Whole && CountIfaces(F) > 1 &&
           (F->DevDesc[4] == 0 || (F->DevDesc[4] == 0xEF && F->DevDesc[5] == 0x02 && F->DevDesc[6] == 0x01));
}

static WCHAR *ClassIds(WCHAR *P, const char *Kind, UCHAR C, UCHAR S, UCHAR Pr)
{
    P = WStr(P, Kind);
    P = WHex(P, C, 2);
    P = WStr(P, "&SubClass_");
    P = WHex(P, S, 2);
    P = WStr(P, "&Prot_");
    P = WHex(P, Pr, 2) + 1;
    P = WStr(P, Kind);
    P = WHex(P, C, 2);
    P = WStr(P, "&SubClass_");
    P = WHex(P, S, 2) + 1;
    /* no bare class id for a USB Audio 2.0 or 3.0 triple, which would hand
       it to a USB Audio 1.0 driver (XhciFuncCompatCount, rdcuxhci.sys's
       rule; design record 0016, section 6) */
    if (XhciFuncCompatCount(C, S, Pr) < 3) {
        return P;
    }
    P = WStr(P, Kind);
    P = WHex(P, C, 2) + 1;
    return P;
}

static BOOLEAN SerialOk(const char *S)
{
    int n = 0;

    for (; *S; S++, n++) {
        if (*S <= ' ' || *S > '~' || *S == ',' || *S == '\\' || *S == '&') {
            return FALSE;
        }
    }
    return n > 0;
}

/* rdcuehci.sys: a function's hardware or compatible ids, or its device id,
   under the storage transport decided at its making (XhciXportId, as
   rdcuxhci.sys's hcdXportQueryId answers them; design record 0079,
   section 1): the chosen setting's class triple alone among the class
   ids, and the VID/PID hardware ids as XhciXportId gives them (a refused
   interface's in the project's own form). TRUE when XhciXportId answered, *St its
   outcome and, on success, *Out just past the answer's last NUL; FALSE where it has no
   answer for this query (the device id of every transport but a refused
   one), the caller then giving the ordinary id. IRQL: PASSIVE_LEVEL
   (IRP_MN_QUERY_ID); no lock held. */
static BOOLEAN XportIds(UD_FUNC *F, ULONG Which, WCHAR *Buf, ULONG Chars, WCHAR **Out, NTSTATUS *St)
{
    char text[200];
    ULONG used = 0, i, r;

    r = XhciXportId(F->DevDesc, &F->Xport, F->Whole ? XHCI_XPORT_NO_MI : F->First, Which, text, sizeof(text),
                    &used);
    if (r == XHCI_XPORT_NO_IDS) {
        return FALSE;
    }
    if (r != XHCI_XPORT_OK || used > Chars) {
        *St = STATUS_UNSUCCESSFUL;
        return TRUE;
    }
    for (i = 0; i < used; i++) {
        Buf[i] = (WCHAR)(UCHAR)text[i];
    }
    *Out = Buf + used;
    *St = STATUS_SUCCESS;
    return TRUE;
}

/* a devnode's device, hardware, compatible or instance id. IRQL: PASSIVE_LEVEL (IRP_MN_QUERY_ID); the
   caller holds no lock, and it takes none */
NTSTATUS UsbdiQueryId(UD_FUNC *F, PIRP Irp, BUS_QUERY_ID_TYPE Type)
{
    WCHAR buf[600], *p = buf;
    UCHAR c, s, pr;
    ULONG n;
    PWCHAR out;
    NTSTATUS st = STATUS_SUCCESS;

    RtlZeroMemory(buf, sizeof(buf));
    ClassOf(F, &c, &s, &pr);
    /* rdcuehci.sys: a storage interface whose transport the bus chose
       (record 0079, section 1): its ids follow that transport, whole as
       XhciXportId gives them, the multi-string's terminator included */
    if (F->Xport.Transport != XHCI_XPORT_NONE &&
        (Type == BusQueryHardwareIDs || Type == BusQueryCompatibleIDs ||
         (Type == BusQueryDeviceID && F->Xport.Transport == XHCI_XPORT_REFUSED))) {
        ULONG which = Type == BusQueryHardwareIDs ? XHCI_XPORT_ID_HARDWARE :
                      Type == BusQueryCompatibleIDs ? XHCI_XPORT_ID_COMPATIBLE : XHCI_XPORT_ID_DEVICE;

        if (XportIds(F, which, buf, sizeof(buf) / sizeof(buf[0]), &p, &st)) {
            if (!NT_SUCCESS(st)) {
                return st;
            }
            goto handoff;
        }
        if (Type == BusQueryCompatibleIDs) {
            /* a refused interface has no compatible ids: the query keeps
               the status it arrived with, as rdcuxhci.sys's does */
            return Irp->IoStatus.Status;
        }
    }
    switch (Type) {
    case BusQueryDeviceID:
        p = VidPid(F, p, FALSE) + 1;
        break;
    case BusQueryHardwareIDs:
        p = VidPid(F, p, TRUE) + 1;
        p = VidPid(F, p, FALSE) + 1;
        break;
    case BusQueryCompatibleIDs:
        /* on the NT family only a device of one configuration is composite to Windows (rdcu_usbid.h;
           design record 0251); 98 SE, ME and an unsure system as before */
        if (RdcuUsbIdCompositeIds(RdcuPlatIsNt() ? 1UL : 0UL, Composite(F) ? 1UL : 0UL, F->DevDesc[17])) {
            /* what Windows' hub gives a composite device: the device class, then usbccgp splits it
               (Windows XP; a class driver for the first interface must not take the whole device) */
            p = ClassIds(p, "USB\\DevClass_", F->DevDesc[4], F->DevDesc[5], F->DevDesc[6]);
            p = WStr(p, "USB\\COMPOSITE") + 1;
        } else {
            UCHAR t[3];

            /* a CDC device on the NT family: its first interface's triple, as Windows' hub gives it
               (rdcu_usbid.h; design record 0251); every other device its base class */
            if (F->Whole && RdcuUsbIdCdc(RdcuPlatIsNt() ? 1UL : 0UL, F->DevDesc, F->Cfg, F->CfgLen, t) ==
                                RDCU_USBID_CDC) {
                c = t[0];
                s = t[1];
                pr = t[2];
            }
            p = ClassIds(p, "USB\\Class_", c, s, pr);
        }
        break;
    case BusQueryInstanceID: {
        /* the serial number, else the port on the parent devnode, with nn
           for a function (XhciFuncInstanceId; design record 0016, section
           6, question 242): the core's controller index changes when a
           controller stops and starts */
        char id[XHCI_INSTANCE_ID_BYTES];
        ULONG used = 0;

        /* and &BOT for the Bulk-Only form of a drive that offers UAS
           too, RdcUsbBulkOnlyOwnId on (XHCI_XPORT.OwnId; record 0079,
           section 1) */
        if (XhciFuncInstanceId((F->Whole && SerialOk(F->Serial)) ? F->Serial : NULL, F->Port,
                               F->Whole ? XHCI_INSTANCE_NO_MI : F->First, F->Xport.OwnId, id, sizeof(id),
                               &used) != XHCI_FUNC_OK) {
            return STATUS_UNSUCCESSFUL;
        }
        p = WStr(p, id) + 1;
        break;
    }
    default:
        return Irp->IoStatus.Status;
    }
    *p++ = 0;
handoff:
    n = (ULONG)(p - buf);
    out = (PWCHAR)ExAllocatePoolWithTag(PagedPool, n * sizeof(WCHAR), UD_TAG);
    if (out == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    RtlCopyMemory(out, buf, n * sizeof(WCHAR));
    Irp->IoStatus.Information = (ULONG_PTR)out;
    return STATUS_SUCCESS;
}

/* what a USB class, subclass and protocol are (Device Manager names); NULL: nothing known */
const char *UsbClassName(UCHAR C, UCHAR S, UCHAR P)
{
    switch (C) {
    case 0x01: return S == 1 ? "Audio Control" : S == 2 ? "Audio Streaming" : S == 3 ? "MIDI" : "Audio";
    case 0x02: return S == 2 && P == 0xFF ? "RNDIS Network" : S == 2 ? "Modem" : S == 6 ? "Ethernet (ECM)" : S == 0x0D ? "Ethernet (NCM)" :
                      S == 0x0E ? "Mobile Broadband (MBIM)" : "Communications";
    case 0x03: return S == 1 && P == 1 ? "Keyboard" : S == 1 && P == 2 ? "Mouse" : "Human Interface Device";
    case 0x05: return "Physical Interface Device";
    case 0x06: return "Still Image Device";
    case 0x07: return "Printer";
    case 0x08: return P == 0x62 ? "Mass Storage (UAS)" : "Mass Storage";
    case 0x09: return "Hub";
    case 0x0A: return "CDC Data";
    case 0x0B: return "Smart Card Reader";
    case 0x0D: return "Content Security";
    case 0x0E: return S == 1 ? "Video Control" : S == 2 ? "Video Streaming" : "Video";
    case 0x0F: return "Personal Healthcare";
    case 0x10: return "Audio/Video";
    case 0x11: return "Billboard";
    case 0x12: return "Type-C Bridge";
    case 0xDC: return "Diagnostic";
    case 0xE0: return S == 1 && P == 1 ? "Bluetooth Radio" : S == 1 && P == 3 ? "RNDIS Network" : "Wireless Controller";
    case 0xEF: return S == 4 && P == 1 ? "RNDIS Network" : S == 2 && P == 1 ? "Composite" : "Miscellaneous";
    case 0xFE: return S == 1 ? "Firmware Update (DFU)" : S == 2 ? "IrDA Bridge" : S == 3 ? "Test and Measurement" :
                      "Application Specific";
    case 0xFF: return "Vendor Specific";
    default: return NULL;
    }
}

/* "USB Mass Storage Device", "USB Keyboard": the device a class name stands for */
WCHAR *UsbClassDevice(WCHAR *P, const char *Name)
{
    static const char *noun[] = { "Keyboard", "Mouse", "Printer", "Hub", "Radio", "Reader", "Modem", "Network",
                                  "Device", "Bridge", "(ECM)", "(NCM)", "(MBIM)", "(UAS)", "(DFU)" };
    const char *last = Name, *q;
    ULONG i;

    for (q = Name; *q; q++) {
        if (*q == ' ') {
            last = q + 1;
        }
    }
    P = WStr(P, "USB ");
    P = WStr(P, Name);
    for (i = 0; i < sizeof(noun) / sizeof(noun[0]); i++) {
        const char *a = last, *b = noun[i];
        while (*a && *a == *b) {
            a++;
            b++;
        }
        if (*a == 0 && *b == 0) {
            return P;
        }
    }
    return WStr(P, " Device");
}

/* "<product> - <class> (Interface n)" / "(Interfaces n-m)"; the device: its product string, else the
   manufacturer's, else its ids */
static void PartName(UD_FUNC *F, WCHAR *P, const char *Cls, UCHAR First, UCHAR Count)
{
    if (F->Product[0]) {
        P = WStr(P, F->Product);
    } else if (F->Mfg[0]) {
        P = WStr(P, F->Mfg);
        P = WStr(P, " USB Device");
    } else {
        P = WStr(P, "USB Device VID_");
        P = WHex(P, GET16(F->DevDesc + 8), 4);
        P = WStr(P, " PID_");
        P = WHex(P, GET16(F->DevDesc + 10), 4);
    }
    P = WStr(P, " - ");
    P = WStr(P, Cls != NULL ? Cls : "Function");
    P = WStr(P, Count > 1 ? " (Interfaces " : " (Interface ");
    P = WDec(P, First, First >= 10 ? 2 : 1);
    if (Count > 1) {
        UCHAR last = (UCHAR)(First + Count - 1);
        P = WStr(P, "-");
        P = WDec(P, last, last >= 10 ? 2 : 1);
    }
    WStr(P, ")");
}

/* the name a device or function of one gets: its product string, else the manufacturer's and what it is,
   else what it is and its ids; a function says which interface(s): "UD-3900 - Audio Control (Interface 0)" */
/* a few well known USB NICs whose interface is vendor specific, so the
   class alone does not say "Ethernet"; keep a meaningful name for them */
static const char *UsbVendorDeviceName(USHORT Vid, USHORT Pid)
{
    if (Vid == 0x0BDA) {                /* Realtek USB LAN (RTL8150..8159) */
        switch (Pid) {
        case 0x8150: case 0x8151: case 0x8152: case 0x8153: case 0x8154:
        case 0x8155: case 0x8156: case 0x8157: case 0x8159:
            return "Realtek USB Ethernet";
        }
    }
    return NULL;
}

static void FuncName(UD_FUNC *F, WCHAR *P)
{
    UCHAR c, s, pr;
    const char *cls;
    const char *known;

    ClassOf(F, &c, &s, &pr);
    cls = UsbClassName(c, s, pr);
    known = UsbVendorDeviceName(GET16(F->DevDesc + 8), GET16(F->DevDesc + 10));
    if (F->Whole && known != NULL) {
        WStr(P, known);
        return;
    }
    if (F->Whole) {
        if (F->Product[0]) {
            WStr(P, F->Product);
            return;
        }
        if (F->Mfg[0]) {
            P = WStr(P, F->Mfg);
            P = WStr(P, " ");
        }
        if (Composite(F) || cls == NULL || (c == 0xEF && s == 2 && pr == 1)) {
            P = WStr(P, Composite(F) ? "USB Composite Device" : "USB Device");
        } else {
            P = UsbClassDevice(P, cls);
        }
        if (!F->Mfg[0]) {
            P = WStr(P, " (VID_");
            P = WHex(P, GET16(F->DevDesc + 8), 4);
            P = WStr(P, " PID_");
            P = WHex(P, GET16(F->DevDesc + 10), 4);
            WStr(P, ")");
        }
        return;
    }
    PartName(F, P, cls, F->First, F->Count);
}

/*
 * Windows XP's composite driver (usbccgp) names its functions after the device's product string, or
 * "USB Device" when there is none - several functions alike.  A function that has no driver (Device
 * Manager shows its DeviceDesc) gets the name of its interfaces: "USB Device VID_0414 PID_A00B - Audio
 * Control (Interface 0)" (Enum\USB\VID_v&PID_p&MI_nn, every instance without a service; a few seconds
 * after usbccgp started, and once more later).  UsbInterfaceNames = 0: off.
 */
static void ChildNames(UD_FUNC *F)
{
    const UCHAR *end = F->Cfg + F->CfgLen, *d;
    UCHAR covered[32];
    WCHAR name[160];
    int n;

    RtlZeroMemory(covered, sizeof(covered));
    for (d = F->Cfg; (d = UsbNextDesc(d, end)) != NULL;) {
        if (d[1] == 0x0B && d[0] >= 8 && d[2] < 32) {
            PartName(F, name, UsbClassName(d[4], d[5], d[6]), d[2], d[3]);
            WdmNameUsbFunction(GET16(F->DevDesc + 8), GET16(F->DevDesc + 10), d[2], name);
            for (n = d[2]; n < d[2] + d[3] && n < 32; n++) {
                covered[n] = 1;
            }
        }
    }
    for (d = F->Cfg; (d = UsbNextDesc(d, end)) != NULL;) {
        if (d[1] == USB_DT_INTERFACE && d[0] >= 9 && d[3] == 0 && d[2] < 32 && !covered[d[2]]) {
            PartName(F, name, UsbClassName(d[5], d[6], d[7]), d[2], 1);
            WdmNameUsbFunction(GET16(F->DevDesc + 8), GET16(F->DevDesc + 10), d[2], name);
        }
    }
}

NTSTATUS UsbdiQueryText(UD_FUNC *F, PIRP Irp, DEVICE_TEXT_TYPE Type)
{
    WCHAR buf[160], *p = buf;
    ULONG n;
    PWCHAR out;

    if (Type == DeviceTextDescription) {
        FuncName(F, p);
        while (*p) p++;
    } else if (Type == DeviceTextLocationInformation) {
        p = WStr(p, "Port_#");
        p = WDec(p, F->Port, 4);
        p = WStr(p, ".Hub_#");
        p = WDec(p, F->Depth + 1, 4);
    } else {
        return Irp->IoStatus.Status;
    }
    n = (ULONG)(p - buf) + 1;
    out = (PWCHAR)ExAllocatePoolWithTag(PagedPool, n * sizeof(WCHAR), UD_TAG);
    if (out == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    RtlCopyMemory(out, buf, n * sizeof(WCHAR));
    Irp->IoStatus.Information = (ULONG_PTR)out;
    return STATUS_SUCCESS;
}

static void CloseAllW(void *A)
{
    ClosePipes((UD_FUNC *)A, 0xFF);
}

/* IRP_MJ_PNP of a USB function. The tree owns PDO deletion and pins F
   across this call. IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS UsbdiPnp(UD_FUNC *F, PIRP Irp)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS st = Irp->IoStatus.Status;
    ULONG_PTR info = Irp->IoStatus.Information;

    if (!F->NameDone && sp->MinorFunction != IRP_MN_QUERY_ID && sp->MinorFunction != IRP_MN_QUERY_CAPABILITIES &&
        sp->MinorFunction != IRP_MN_QUERY_DEVICE_TEXT && KeGetCurrentIrql() == PASSIVE_LEVEL) {
        /* a node without a driver keeps the name it got first ("USB Device" from older versions) */
        WCHAR name[160];
        FuncName(F, name);
        F->NameDone = WdmNameDriverless(F->Pdo, name);
    }
    switch (sp->MinorFunction) {
    case IRP_MN_START_DEVICE:
        /* rdcuehci.sys: a devnode whose device has left is started as a
           ghost on 98 SE and ME, as rdcuxhci.sys starts it (issue 0018;
           question 564; XhciFuncGhostStart), else refused */
        if (F->Dead || F->Dev == NULL) {
            if (!XhciFuncGhostStart(RdcuPlatIsNt() ? 1UL : 0UL, 0, 0, 0,
                                    F->RemoveSeen ? 1UL : 0UL, 0)) {
                UsbLog(LOG_INFO, "PnP: device %u (%04x:%04x): START refused, its device gone\n", F->DevIndex,
                       GET16(F->DevDesc + 8), GET16(F->DevDesc + 10));
                st = STATUS_UNSUCCESSFUL;
                break;
            }
            F->GhostClosed = FALSE;
            F->Ghost = TRUE;
            UsbLog(LOG_INFO, "PnP: device %u (%04x:%04x): START answered, its device gone (ghost)\n", F->DevIndex,
                   GET16(F->DevDesc + 8), GET16(F->DevDesc + 10));
        } else {
            F->RemoveSeen = FALSE;
        }
        F->Started = TRUE;
        F->StartedAt = OsTimeMs();
        F->PnpStopped = FALSE;
        st = STATUS_SUCCESS;
        break;
    case IRP_MN_STOP_DEVICE:
        /* rdcuehci.sys: a device that leaves now is kept dormant (issue 0018) */
        F->PnpStopped = TRUE;
        GhostDrain(F, TRUE);
        st = STATUS_SUCCESS;
        break;
    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
        st = STATUS_SUCCESS;
        break;
    case IRP_MN_SURPRISE_REMOVAL:
    case IRP_MN_REMOVE_DEVICE:
        /* the driver is gone: its pipes close (the configuration stays) */
        F->Started = FALSE;
        F->PnpStopped = FALSE;
        if (sp->MinorFunction == IRP_MN_REMOVE_DEVICE) {
            F->RemoveSeen = TRUE;
        }
        GhostDrain(F, TRUE);
        WdmRunInWorkerRundown(CloseAllW, F);
        st = STATUS_SUCCESS;
        break;
    case IRP_MN_QUERY_CAPABILITIES: {
        PDEVICE_CAPABILITIES c = sp->Parameters.DeviceCapabilities.Capabilities;
        int i;
        /* Windows 98 SE's hidclass.sys sets neither Version nor Size and
           passes a whole structure, as rdcuxhci.sys answers it (design
           record 0016, section 4.2) */
        if (!(c->Version == 0 && c->Size == 0) &&
            (c->Version < 1 || c->Size < FIELD_OFFSET(DEVICE_CAPABILITIES, D1Latency))) {
            st = STATUS_UNSUCCESSFUL;
            break;
        }
        c->DeviceState[PowerSystemWorking] = PowerDeviceD0;
        for (i = PowerSystemSleeping1; i < PowerSystemMaximum; i++) {
            c->DeviceState[i] = PowerDeviceD3;
        }
        c->DeviceWake = PowerDeviceUnspecified;
        c->SystemWake = PowerSystemUnspecified;
        c->DeviceD1 = c->DeviceD2 = FALSE;
        c->LockSupported = FALSE;
        c->EjectSupported = FALSE;
        c->Removable = TRUE;
        c->DockDevice = FALSE;
        c->UniqueID = F->Whole && SerialOk(F->Serial);
        c->SilentInstall = FALSE;
        c->RawDeviceOK = FALSE;
        c->SurpriseRemovalOK = TRUE;
        c->Address = F->Port;
        c->UINumber = F->Port;
        st = STATUS_SUCCESS;
        break;
    }
    case IRP_MN_QUERY_ID:
        st = UsbdiQueryId(F, Irp, sp->Parameters.QueryId.IdType);
        info = Irp->IoStatus.Information;
        break;
    case IRP_MN_QUERY_DEVICE_TEXT:
        st = UsbdiQueryText(F, Irp, sp->Parameters.QueryDeviceText.DeviceTextType);
        info = Irp->IoStatus.Information;
        break;
    case IRP_MN_QUERY_INTERFACE:
        st = QueryInterface(F, sp, st);
        break;
    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (sp->Parameters.QueryDeviceRelations.Type == TargetDeviceRelation) {
            PDEVICE_RELATIONS rel = (PDEVICE_RELATIONS)ExAllocatePoolWithTag(PagedPool, sizeof(DEVICE_RELATIONS), UD_TAG);
            if (rel == NULL) {
                st = STATUS_INSUFFICIENT_RESOURCES;
            } else {
                rel->Count = 1;
                rel->Objects[0] = F->Pdo;
                ObReferenceObject(F->Pdo);
                info = (ULONG_PTR)rel;
                st = STATUS_SUCCESS;
            }
        }
        break;
    case IRP_MN_QUERY_BUS_INFORMATION: {
        PPNP_BUS_INFORMATION b = (PPNP_BUS_INFORMATION)ExAllocatePoolWithTag(PagedPool, sizeof(*b), UD_TAG);
        static const GUID usb = { 0x9d7debbc, 0xc85d, 0x11d1, { 0x9e, 0xb4, 0x00, 0x60, 0x08, 0xc3, 0xa1, 0x9a } };
        if (b == NULL) {
            st = STATUS_INSUFFICIENT_RESOURCES;
        } else {
            b->BusTypeGuid = usb;
            b->LegacyBusType = PNPBus;
            b->BusNumber = 0;
            info = (ULONG_PTR)b;
            st = STATUS_SUCCESS;
        }
        break;
    }
    default:
        break;
    }
    Irp->IoStatus.Status = st;
    Irp->IoStatus.Information = info;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return st;
}

NTSTATUS UsbdiPower(UD_FUNC *F, PIRP Irp)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS st = Irp->IoStatus.Status;

    switch (sp->MinorFunction) {
    case IRP_MN_SET_POWER:
    case IRP_MN_QUERY_POWER:
        if (F->Ghost && (F->Dead || F->Dev == NULL)) {
            st = STATUS_SUCCESS;            /* rdcuehci.sys: a ghost touches no device (issue 0018) */
        } else if (F->Dead || F->Dev == NULL) {
            st = STATUS_NO_SUCH_DEVICE;
        } else if (sp->Parameters.Power.Type == DevicePowerState) {
            DEVICE_POWER_STATE state = sp->Parameters.Power.State.DeviceState;
            if (state != PowerDeviceD0 && state != PowerDeviceD3) {
                st = STATUS_NOT_SUPPORTED; /* D1/D2 are not advertised */
            } else if (sp->MinorFunction == IRP_MN_SET_POWER) {
                return Job(F, Irp, NULL, UD_JOB_POWER);
            } else {
                st = STATUS_SUCCESS;
            }
        } else if (sp->Parameters.Power.Type == SystemPowerState &&
                   sp->Parameters.Power.State.SystemState > PowerSystemUnspecified &&
                   sp->Parameters.Power.State.SystemState < PowerSystemMaximum) {
            st = STATUS_SUCCESS; /* parent owns controller system power */
        } else {
            st = STATUS_INVALID_PARAMETER;
        }
        break;
    case IRP_MN_WAIT_WAKE:
        st = STATUS_NOT_SUPPORTED;          /* no remote wake */
        break;
    default:
        break;
    }
    PoStartNextPowerIrp(Irp);
    Irp->IoStatus.Status = st;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return st;
}

/* ------------------------------------------------------------------ */
/* Which devices and functions go to Windows (worker)                   */
/* ------------------------------------------------------------------ */

static void Detach(RDCU_EHCI_DEV *Dev)
{
    UD_FUNC *f;
    LIST_ENTRY done;
    KIRQL irql;

    /* rdcuehci.sys: the row is no longer live (RdcuSvcDevAbsent); a submit
       already under UdLock ends before this goes on, and every later one
       reads the row gone (StartReq) */
    KeAcquireSpinLock(&UdLock, &irql);
    KeReleaseSpinLock(&UdLock, irql);
    InitializeListHead(&done);
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dev == Dev && f->Gen == Dev->Gen) {
            /* rdcuehci.sys: a devnode PnP has stopped and not removed is
               kept dormant for the same device found again (issue 0018;
               design record 0016, section 14); any other goes */
            if (!f->Dead && RdcuEhciDormantKeep(f->Pdo != NULL, f->PnpStopped, f->Retiring)) {
                f->Dormant = TRUE;
                UsbLog(LOG_INFO, "PnP: device %u (%04x:%04x)%s left while stopped: its devnode kept dormant\n",
                       f->DevIndex, GET16(f->DevDesc + 8), GET16(f->DevDesc + 10), f->Whole ? "" : " function");
            } else {
                f->Dead = TRUE;
            }
            ClosePipes(f, 0xFF);
        }
    }
    KeAcquireSpinLock(&UdLock, &irql);
    while (!IsListEmpty(&Ep0[Dev->Index].Wait)) {
        UD_REQ *r = CONTAINING_RECORD(RemoveHeadList(&Ep0[Dev->Index].Wait), UD_REQ, Link);
        Finish(r, USBD_STATUS_DEVICE_GONE, &done);
    }
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    /* the control transfer on the wire ends when the core cancels the default pipe; then the device is ours no more */
    if (Ep0[Dev->Index].Active != NULL) {
        (void)RdcuXferCancelRequest(RdcuDevPipe0(Dev->Handle));   /* rdcuehci.sys: the request form, no wait */
    }
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dev == Dev && (f->Dead || f->Dormant)) {
            f->Dev = NULL;
        }
    }
}

void UsbdiInit(void)
{
    int i;

    if (UdInit) {
        return;
    }
    KeInitializeSpinLock(&UdLock);
    InitializeListHead(&Cancelled);
    for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
        InitializeListHead(&Ep0[i].Wait);
    }
    /* no PsGetVersion (no Windows 98 registers it), no setting the INF does
       not write, no text-mode Setup role, no camera driver of the core's:
       every device but the hubs goes to Windows (UsbPdoMode 2; design
       record 0016, section 4.2) */
    UsbDetachHook = Detach;
    UdInit = TRUE;
}

/* PnP instance IDs are stable across attachment generations. Do not publish
 * a replacement while the old PDO with that ID is still being removed. The
 * worker retries Plan after FreeW unlinks the old function. A new generation
 * must not race an old miniport's REMOVE/unload in the same BusRelations. */
static BOOLEAN SameInstance(UD_FUNC *F, RDCU_EHCI_DEV *Dev, UCHAR First, BOOLEAN Whole)
{
    int i;
    BOOLEAN oldSerial, newSerial;

    if (F->Whole != Whole || (!Whole && F->First != First) ||
        GET16(F->DevDesc + 8) != GET16(Dev->DevDesc + 8) ||
        GET16(F->DevDesc + 10) != GET16(Dev->DevDesc + 10)) return FALSE;
    oldSerial = (BOOLEAN)(Whole && SerialOk(F->Serial));
    newSerial = (BOOLEAN)(Whole && SerialOk(Dev->Serial));
    if (oldSerial != newSerial) return FALSE;
    if (oldSerial) {
        for (i = 0; i < (int)sizeof(F->Serial); i++) {
            UCHAR a = (UCHAR)F->Serial[i], b = (UCHAR)Dev->Serial[i];
            if (a >= 'a' && a <= 'z') a -= 'a' - 'A';
            if (b >= 'a' && b <= 'z') b -= 'a' - 'A';
            if (a != b) return FALSE;
            if (a == 0) return TRUE;
        }
        return FALSE;
    }
    /* rdcuehci.sys: by the controller's PCI location and the whole port
       path, which a restart leaves as they were (issue 0018) */
    {
        RDCU_EHCI_PLACE p;

        RdcuEhciPlaceOf(Dev, &p);
        return (BOOLEAN)RdcuEhciSamePlace(&F->Place, &p);
    }
}

/* rdcuehci.sys: whether the device found is the one a dormant function
   kept (issue 0018): RdcuEhciSameDevice over the copies the function took
   at its making. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static BOOLEAN SameDevice(UD_FUNC *F, RDCU_EHCI_DEV *Dev)
{
    RDCU_EHCI_DEVID kept, found;

    kept.DevDesc = F->DevDesc;
    kept.Config = F->DevCfg;
    kept.ConfigLen = F->DevCfg != NULL ? F->DevCfgLen : 0xFFFFFFFFUL;
    kept.ConfigValue = F->ConfigValue;
    kept.Speed = F->Speed;
    kept.Product = F->Product;
    kept.Serial = F->Serial;
    kept.Mfg = F->Mfg;
    found.DevDesc = Dev->DevDesc;
    found.Config = Dev->Config;
    found.ConfigLen = Dev->Config != NULL ? Dev->ConfigLen : 0;
    found.ConfigValue = Dev->ConfigValue;
    found.Speed = Dev->Speed;
    found.Product = Dev->Product;
    found.Serial = Dev->Serial;
    found.Mfg = Dev->Mfg;
    return (BOOLEAN)RdcuEhciSameDevice(&kept, &found);
}

/* rdcuehci.sys: a dormant function given its device again, the attach it
   now holds taken as its own; its pipes were closed at the detach, and its
   class driver selects its configuration again after its START (issue
   0018). IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void Revive(UD_FUNC *F, RDCU_EHCI_DEV *Dev)
{
    KIRQL irql;

    KeAcquireSpinLock(&UdLock, &irql);
    F->Dev = Dev;
    F->Gen = Dev->Gen;
    F->DevIndex = Dev->Index;
    F->Speed = Dev->Speed;
    F->Config = 0;
    F->Port = Dev->Port;
    F->RootPort = Dev->RootPort;
    F->HcIndex = (UCHAR)Dev->Host->Number;
    F->Depth = Dev->Depth;
    RdcuEhciPlaceOf(Dev, &F->Place);
    F->Resetting = FALSE;
    F->ResetFailed = FALSE;
    F->Suspended = FALSE;
    F->Dormant = FALSE;
    KeReleaseSpinLock(&UdLock, irql);
    UsbLog(LOG_INFO, "PnP: device %u (%04x:%04x)%s given back to its stopped devnode\n", F->DevIndex,
           GET16(F->DevDesc + 8), GET16(F->DevDesc + 10), F->Whole ? "" : " function");
}

static BOOLEAN Covered(RDCU_EHCI_DEV *Dev, UCHAR First, BOOLEAN Whole)
{
    UD_FUNC *f;
    int i;

    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dormant) {
            RDCU_EHCI_PLACE p;
            BOOLEAN same = SameInstance(f, Dev, First, Whole);

            RdcuEhciPlaceOf(Dev, &p);
            switch (RdcuEhciDormantFound(same, same && SameDevice(f, Dev), RdcuEhciSamePlace(&f->Place, &p),
                                         same ? RdcuEhciTreeParentCheck(f->Pdo, Dev) : RDCU_EHCI_PARENT_OTHER)) {
            case RDCU_EHCI_FOUND_REVIVE: {
                /* rdcuehci.sys: given back only under the transport it
                   was made with; another, or another OwnId, under the
                   values this controller's start read, makes it another
                   device at its instance id (design record 0079, section
                   5; question 1904) */
                XHCI_XPORT now;

                XportOf(Dev, f->Whole, &f->Fn, &now);
                if (now.Transport != f->Xport.Transport || now.OwnId != f->Xport.OwnId) {
                    UsbLog(LOG_INFO, "PnP: device %u: its storage transport changed; its dormant devnode goes\n",
                           Dev->Index);
                    f->Dormant = FALSE;
                    f->Dead = TRUE;
                    Kick = 1;
                    return TRUE;
                }
                Revive(f, Dev);
                return TRUE;
            }
            case RDCU_EHCI_FOUND_WAIT:
                /* its parent devnode not given back yet: a later pass */
                return TRUE;
            case RDCU_EHCI_FOUND_REPLACED:
                /* another device at its instance id: the dormant devnode
                   goes as a departed device's, and this one waits for its
                   remove below */
                UsbLog(LOG_INFO, "PnP: device %u: another device where a dormant devnode stood; it goes\n",
                       Dev->Index);
                f->Dormant = FALSE;
                f->Dead = TRUE;
                Kick = 1;
                return TRUE;
            default:
                break;
            }
            continue;
        }
        if (f->Dead && SameInstance(f, Dev, First, Whole)) return TRUE;
        if (!f->Dead && f->Dev == Dev && f->Gen == Dev->Gen && f->Whole == Whole && (Whole || f->First == First)) {
            return TRUE;
        }
    }
    for (i = 0; i < NWant; i++) {
        if (Want[i].Dev == Dev->Index && Want[i].Gen == Dev->Gen && Want[i].Whole == Whole &&
            (Whole || Want[i].First == First)) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOLEAN AddWant(RDCU_EHCI_DEV *Dev, UCHAR First, UCHAR Count, BOOLEAN Whole, const XHCI_FUNC *Fn)
{
    KIRQL irql;

    if (Covered(Dev, First, Whole) || NWant >= UD_MAX_WANT) {
        return FALSE;
    }
    KeAcquireSpinLock(&UdLock, &irql);
    Want[NWant].Dev = Dev->Index;
    Want[NWant].Gen = Dev->Gen;
    Want[NWant].First = First;
    Want[NWant].Count = Count;
    Want[NWant].Whole = Whole;
    if (Fn != NULL) {
        Want[NWant].Fn = *Fn;
    } else {
        RtlZeroMemory(&Want[NWant].Fn, sizeof(XHCI_FUNC));
    }
    NWant++;
    KeReleaseSpinLock(&UdLock, irql);
    return TRUE;
}

/* the functions of a device for Windows: interfaces (with their association) USBNT does not serve */
static BOOLEAN Plan(RDCU_EHCI_DEV *Dev)
{
    const UCHAR *end = Dev->Config + Dev->ConfigLen, *d = Dev->Config;
    int total = 0;
    BOOLEAN change = FALSE;
    UCHAR iadFirst = 0xFF, iadCount = 0;

    while ((d = UsbNextDesc(d, end)) != NULL) {
        if (d[1] == USB_DT_INTERFACE && d[0] >= 9 && d[3] == 0) {
            total++;
        }
    }
    if (total == 0 || (Dev->NativeIf & ((total >= 32) ? 0xFFFFFFFFUL : ((1UL << total) - 1))) ==
                      ((total >= 32) ? 0xFFFFFFFFUL : ((1UL << total) - 1))) {
        return FALSE;                       /* USBNT serves all of it */
    }
    /* a hub is USBNT's even when it could not set it up: Windows' usbhub.sys cannot run on the USBNT
       bus (it needs the root hub and the hub bus interface of usbport) and shows a failed hub
       instead, with nothing behind it */
    for (d = Dev->Config; Dev->DevDesc[4] != USB_CLASS_HUB && (d = UsbNextDesc(d, end)) != NULL;) {
        if (d[1] == USB_DT_INTERFACE && d[0] >= 9 && d[5] == USB_CLASS_HUB) {
            break;
        }
    }
    if (Dev->DevDesc[4] == USB_CLASS_HUB || d != NULL) {
        UsbLog(LOG_ERR, "device %u: hub that USBNT could not set up, it is not given to Windows\n", Dev->Index);
        Dev->NativeIf = 0xFFFFFFFFUL;       /* asked once */
        return FALSE;
    }
    /* a composite device split into its functions as rdcuxhci.sys splits
       it, on every system; any other device whole (XhciFuncSplit; design
       record 0016, section 5, question 241). No interface is the core's
       here (NativeIf 0), so a split names every function. */
    {
        XHCI_FUNC_SET set;
        ULONG i;

        (void)iadFirst;
        (void)iadCount;
        if (XhciFuncSplit(Dev->DevDesc, Dev->Config, Dev->ConfigLen, &set) != XHCI_FUNC_OK || set.Count == 0) {
            return AddWant(Dev, 0, (UCHAR)total, TRUE, NULL);
        }
        for (i = 0; i < set.Count; i++) {
            change |= AddWant(Dev, (UCHAR)set.Func[i].FirstInterface, (UCHAR)set.Func[i].InterfaceCount, FALSE,
                              &set.Func[i]);
        }
    }
    return change;
}

/* Worker, every iteration: TRUE when the bus relations changed.
   IRQL: PASSIVE_LEVEL; core mutex held, UdLock not held on entry. */
BOOLEAN UsbdiService(void)
{
    BOOLEAN change = FALSE;
    UD_FUNC *f;
    int i;
    KIRQL irql;
    LIST_ENTRY done;

    if (!UdInit) {
        return FALSE;
    }
    /* cancelled requests */
    InitializeListHead(&done);
    KeAcquireSpinLock(&UdLock, &irql);
    RdcuEhciLinkAppendAll((RDCU_EHCI_LINK *)&done, (RDCU_EHCI_LINK *)&Cancelled);  /* issue 0022 */
    KeReleaseSpinLock(&UdLock, irql);
    CompleteList(&done);
    if (Kick) {
        Kick = 0;
        BufRefill();
        /* requests that waited for a buffer or for the control pipe, transfers to take off the wire */
        for (f = Funcs; f != NULL; f = f->Next) {
            for (i = 0; i < UD_PIPES; i++) {
                UD_PIPE *p = &f->Pipe[i];
                if (!p->Used) {
                    continue;
                }
                if (p->Type != USB_EP_ISOCH && p->Abort) {
                    p->Abort = 0;
                    if (p->P != NULL && p->Active != 0 && f->Dev != NULL && f->Dev->Live) {
                        (void)RdcuXferCancelRequest(p->P);
                    }
                }
                InitializeListHead(&done);
                KeAcquireSpinLock(&UdLock, &irql);
                if (p->Type == USB_EP_ISOCH && p->Abort == 1) {
                    CancelIsoPipe(p);
                }
                Pump(f, p, &done);
                KeReleaseSpinLock(&UdLock, irql);
                CompleteList(&done);
            }
        }
        for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
            UD_REQ *a = Ep0[i].Active;
            /* the core used the control pipe, a transfer was cancelled - or requests wait for a buffer */
            if (!Ep0[i].Retry && !Ep0[i].Reset && (a != NULL || IsListEmpty(&Ep0[i].Wait))) {
                continue;
            }
            Ep0[i].Retry = FALSE;
            if (Ep0[i].Reset && a == NULL) {
                /* rdcuehci.sys: the core's default pipe needs no reset on
                   the contract: a protocol STALL lasts until the next
                   SETUP (rdcuhost.h, RdcuPipeReset; question 1358) */
                Ep0[i].Reset = FALSE;
            }
            if (a != NULL && a->Synth == 2 && RdcuEhciDevs[i].Live) {
                (void)RdcuXferCancelRequest(RdcuDevPipe0(RdcuEhciDevs[i].Handle));   /* a cancelled control transfer */
            }
            for (f = Funcs; f != NULL; f = f->Next) {
                if (f->DevIndex == i && f->Dev != NULL) {
                    InitializeListHead(&done);
                    KeAcquireSpinLock(&UdLock, &irql);
                    Pump(f, NULL, &done);
                    KeReleaseSpinLock(&UdLock, irql);
                    CompleteList(&done);
                    break;
                }
            }
        }
    }
    ReapRetired();
    /* the functions usbccgp made of a composite device: names (ChildNames) */
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Whole && f->Started && f->Cfg != NULL && f->ChildNames < 2 && Composite(f) &&
            OsTimeMs() - f->StartedAt > (f->ChildNames == 0 ? 3000UL : 20000UL) &&
            KeGetCurrentIrql() == PASSIVE_LEVEL) {
            f->ChildNames++;
            if (OsGetConfig("UsbInterfaceNames", 1)) {
                ChildNames(f);
            }
        }
    }
    if (UsbPdoMode == 0) {
        return FALSE;
    }
    for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
        RDCU_EHCI_DEV *d = &RdcuEhciDevs[i];
        /* a client's selection stands: never split a new function beside the
           whole-device one from the changed configuration (record 0016,
           section 15) */
        if (d->Live && !d->IsHub && d->Config != NULL && !d->CfgChosen) {
            change |= Plan(d);
        }
    }
    /* functions whose device left (or whose port cycled) leave the bus */
    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dead && !f->GoneReported) {
            if (f->Dev != NULL && f->Dev->Gen == f->Gen && f->Dev->Live) {
                /* a cycled port: the device stays, a new function takes its place */
                ClosePipes(f, 0xFF);
                f->Dev = NULL;
            }
            change = TRUE;
            f->GoneReported = TRUE;
        }
    }
    return change;
}

/* the configuration descriptor a function of a composite device sees: its interfaces only */
static void BuildCfg(UD_FUNC *F, RDCU_EHCI_DEV *Dev)
{
    const UCHAR *end = Dev->Config + Dev->ConfigLen, *d;
    UCHAR *o;
    ULONG n = 9;
    UCHAR ifs = 0;
    BOOLEAN keep = FALSE;

    F->Cfg = (UCHAR *)ExAllocatePoolWithTag(NonPagedPool, Dev->ConfigLen, UD_TAG);
    if (F->Cfg == NULL) {
        return;
    }
    if (F->Whole) {
        RtlCopyMemory(F->Cfg, Dev->Config, Dev->ConfigLen);
        F->CfgLen = Dev->ConfigLen;
        return;
    }
    /* the function's own configuration descriptor as rdcuxhci.sys builds it
       (XhciFuncConfig; design record 0016, section 5): never longer than
       the device's */
    (void)end;
    (void)d;
    (void)o;
    (void)ifs;
    (void)keep;
    n = 0;
    if (XhciFuncConfig(Dev->Config, Dev->ConfigLen, &F->Fn, F->Cfg, Dev->ConfigLen, &n) != XHCI_FUNC_OK ||
        n > Dev->ConfigLen) {
        ExFreePool(F->Cfg);
        F->Cfg = NULL;
        F->CfgLen = 0;
        return;
    }
    F->CfgLen = n;
}

/* rdcuehci.sys: the storage transport a function of Dev would be given now
   (design record 0079, sections 1 and 5): the whole device, or the
   function Fn of a split composite device, decided from the device's
   configuration under the inputs its controller's start latched; the same
   for a new function and for a dormant one found again. Changes nothing
   else. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void XportOf(RDCU_EHCI_DEV *Dev, BOOLEAN Whole, const XHCI_FUNC *Fn, XHCI_XPORT *Out)
{
    RdcuEhciXportDecide(Dev->DevDesc, Dev->Config, Dev->Config != NULL ? Dev->ConfigLen : 0, Whole ? 1 : 0,
                        Fn->FirstInterface, Fn->InterfaceCount, Fn->IadOffset,
                        Dev->Host != NULL ? Dev->Host->XportFlags : RdcuEhciXportFlags(1, 1), Out);
}

/* BusRelations: a new function to report, NULL when there is none */
UD_FUNC *UsbdiNewFunc(void)
{
    UD_WANT w;
    UD_FUNC *f;
    RDCU_EHCI_DEV *dev;
    KIRQL irql;

    for (;;) {
        KeAcquireSpinLock(&UdLock, &irql);
        if (NWant == 0) {
            KeReleaseSpinLock(&UdLock, irql);
            return NULL;
        }
        w = Want[0];
        RtlMoveMemory(&Want[0], &Want[1], (NWant - 1) * sizeof(UD_WANT));
        NWant--;
        KeReleaseSpinLock(&UdLock, irql);
        dev = &RdcuEhciDevs[w.Dev];
        if (dev->Live && dev->Gen == w.Gen) {
            break;
        }
    }
    f = (UD_FUNC *)ExAllocatePoolWithTag(NonPagedPool, sizeof(*f), UD_TAG);
    if (f == NULL) {
        return NULL;
    }
    RtlZeroMemory(f, sizeof(*f));
    f->Dev = dev;
    f->Gen = w.Gen;
    f->DevIndex = w.Dev;
    f->First = w.First;
    f->Count = w.Count;
    f->Whole = w.Whole;
    f->Fn = w.Fn;
    f->Speed = dev->Speed;
    f->Config = dev->ConfigValue;
    f->Port = dev->Port;
    f->RootPort = dev->RootPort;
    f->HcIndex = (UCHAR)dev->Host->Number;
    f->Depth = dev->Depth;
    InitializeListHead(&f->GhostHeld);
    RdcuEhciPlaceOf(dev, &f->Place);
    RtlCopyMemory(f->DevDesc, dev->DevDesc, 18);
    RtlCopyMemory(f->Product, dev->Product, sizeof(f->Product));
    RtlCopyMemory(f->Serial, dev->Serial, sizeof(f->Serial));
    RtlCopyMemory(f->Mfg, dev->Mfg, sizeof(f->Mfg));
    f->ConfigValue = dev->ConfigValue;
    BuildCfg(f, dev);
    /* rdcuehci.sys: its storage transport, once, under its controller's
       inputs as its start latched them (design record 0079, section 1) */
    XportOf(dev, f->Whole, &f->Fn, &f->Xport);
    if (f->Xport.Why != XHCI_XPORT_WHY_NOT_UAS) {
        UsbLog(LOG_INFO, "PnP: device %u: storage transport %u (reason %u), alternate %u\n", f->DevIndex,
               f->Xport.Transport, f->Xport.Why, f->Xport.Alternate);
    }
    /* rdcuehci.sys: the device's whole configuration, the identity a
       dormant devnode is given back by (issue 0018); none kept when out of
       memory, and then none is given back */
    if (dev->Config != NULL && dev->ConfigLen != 0) {
        f->DevCfg = (UCHAR *)ExAllocatePoolWithTag(NonPagedPool, dev->ConfigLen, UD_TAG);
        if (f->DevCfg != NULL) {
            RtlCopyMemory(f->DevCfg, dev->Config, dev->ConfigLen);
            f->DevCfgLen = dev->ConfigLen;
        }
    }
    KeAcquireSpinLock(&UdLock, &irql);
    f->Next = Funcs;
    Funcs = f;
    KeReleaseSpinLock(&UdLock, irql);
    UsbLog(LOG_INFO, "PnP: device %u (%04x:%04x)%s to Windows' USB drivers\n", f->DevIndex, GET16(f->DevDesc + 8),
           GET16(f->DevDesc + 10), f->Whole ? "" : " function");
    if (!f->Whole) {
        UsbLog(LOG_INFO, "PnP:   interfaces %u..%u\n", f->First, f->First + f->Count - 1);
    }
    return f;
}

void UsbdiBind(UD_FUNC *F, PDEVICE_OBJECT Pdo)
{
    F->Pdo = Pdo;
}

BOOLEAN UsbdiWanted(UD_FUNC *F)
{
    return F != NULL && !F->Dead;
}

static void DestroyFunc(UD_FUNC *F)
{
    UD_FUNC **pp;
    KIRQL irql;

    KeAcquireSpinLock(&UdLock, &irql);
    for (pp = &Funcs; *pp != NULL; pp = &(*pp)->Next) {
        if (*pp == F) {
            *pp = F->Next;
            break;
        }
    }
    KeReleaseSpinLock(&UdLock, irql);
    if (F->Cfg != NULL) ExFreePool(F->Cfg);
    if (F->DevCfg != NULL) ExFreePool(F->DevCfg);
    ExFreePool(F);
}

/* Completed REMOVE may leave deferred work owning F. Only the USB worker
   unlinks/frees functions; the final Pending decrement relinquishes F. */
static void ReapRetired(void)
{
    UD_FUNC *f = Funcs;
    while (f != NULL) {
        UD_FUNC *next = f->Next;
        if (f->Retiring && InterlockedCompareExchange(&f->Pending, 0, 0) == 0) DestroyFunc(f);
        f = next;
    }
}

static void FreeW(void *A)
{
    UD_FUNC *f = (UD_FUNC *)A;

    f->Dead = TRUE;
    f->Dormant = FALSE;
    f->Started = FALSE;
    if (f->Dev != NULL) ClosePipes(f, 0xFF);
    f->Dev = NULL;
    f->Retiring = TRUE;
    if (InterlockedCompareExchange(&f->Pending, 0, 0) == 0) DestroyFunc(f);
}

/* The PDO is deleted. Close admission/pipes in the worker; pending work keeps
   its function allocation until the worker observes final rundown. Never
   block the worker or free a live function after an arbitrary timeout. */
void UsbdiFreeFunc(UD_FUNC *F)
{
    WdmRunInWorkerRundown(FreeW, F);
}

/* Device Manager (wdmtree.c): is the device, or a function of it, on a PDO for Windows' drivers? */
BOOLEAN UsbdiHasDevice(RDCU_EHCI_DEV *Dev)
{
    UD_FUNC *f;
    KIRQL irql;
    BOOLEAN r = FALSE;

    KeAcquireSpinLock(&UdLock, &irql);
    for (f = Funcs; f != NULL && !r; f = f->Next) {
        r = (BOOLEAN)(f->Dev == Dev && f->Gen == Dev->Gen && !f->Dead);
    }
    KeReleaseSpinLock(&UdLock, irql);
    return r;
}

/* The tree's view of a function (rdcu_ehci_tree.c; design record 0016,
   section 2): its device while the function lives, else NULL, with the
   attach it was made for and whether it is the whole device. IRQL:
   PASSIVE_LEVEL; the core's mutex held, so the worker does not change it
   meanwhile. */
RDCU_EHCI_DEV *UsbdiFuncDevice(UD_FUNC *F, ULONG *Gen, BOOLEAN *Whole)
{
    *Gen = F->Gen;
    *Whole = F->Whole;
    return F->Dead ? NULL : F->Dev;
}

/* rdcuehci.sys (rdcu_ehci_tree.c; issue 0018): whether a function's
   devnode is dormant, its device away since PnP stopped it. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
BOOLEAN UsbdiDormant(UD_FUNC *F)
{
    return (BOOLEAN)(F != NULL && F->Dormant && !F->Dead);
}

/* rdcuehci.sys: a dormant function's START waited its bound: the devnode
   goes as a departed device's, reported gone at the worker's next service.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
void UsbdiDormantEnd(UD_FUNC *F)
{
    if (F->Dormant) {
        F->Dormant = FALSE;
        F->Dead = TRUE;
        Kick = 1;
        UsbLog(LOG_INFO, "PnP: device %u (%04x:%04x)%s not found again: its dormant devnode goes\n",
               F->DevIndex, GET16(F->DevDesc + 8), GET16(F->DevDesc + 10), F->Whole ? "" : " function");
    }
}

/* rdcuehci.sys (rdcu_ehci_door.c; design record 0020, section 5.2): an
   open pipe's endpoint descriptor as the device gave it, from the
   configuration the core chose, in the interface's alternate setting
   selected; else built from what the pipe holds. IRQL: PASSIVE_LEVEL; the
   core's mutex held. */
static void DoorEpDesc(UD_FUNC *F, RDCU_EHCI_DEV *Dev, UD_PIPE *P, UCHAR *Out)
{
    const UCHAR *c = Dev->Config;
    ULONG len = c != NULL ? Dev->ConfigLen : 0;
    ULONG at = 0;
    BOOLEAN in = FALSE;
    ULONG i;

    while (at + 2 <= len && c[at] >= 2 && at + c[at] <= len) {
        const UCHAR *d = c + at;
        if (d[1] == USB_DT_INTERFACE && d[0] >= 9) {
            in = (BOOLEAN)(d[2] == P->If && d[3] == F->Iface[P->If & 31].Alt);
        } else if (in && d[1] == USB_DT_ENDPOINT && d[0] >= 7 && d[2] == P->Addr) {
            for (i = 0; i < 7; i++) {
                Out[i] = d[i];
            }
            return;
        }
        at += c[at];
    }
    Out[0] = 7;
    Out[1] = USB_DT_ENDPOINT;
    Out[2] = P->Addr;
    Out[3] = P->Type;
    Out[4] = (UCHAR)P->MaxPacket;
    Out[5] = (UCHAR)(P->MaxPacket >> 8);
    Out[6] = P->Interval;
}

/* rdcuehci.sys (design record 0020, section 5.2): the open pipes of every
   live function of device Dev (each function of a split composite), each
   endpoint descriptor into Out, at most Max; the count of open pipes,
   however many fit. IRQL: PASSIVE_LEVEL; the core's mutex held, under
   which the worker opens and closes pipes. */
ULONG UsbdiOpenPipes(RDCU_EHCI_DEV *Dev, UCHAR (*Out)[7], ULONG Max)
{
    UD_FUNC *f;
    ULONG n = 0;
    ULONG i;

    for (f = Funcs; f != NULL; f = f->Next) {
        if (f->Dead || f->Dev != Dev || f->Gen != Dev->Gen) {
            continue;
        }
        for (i = 0; i < UD_PIPES; i++) {
            UD_PIPE *p = &f->Pipe[i];
            if (!p->Used || p->P == NULL) {
                continue;
            }
            if (n < Max) {
                DoorEpDesc(f, Dev, p, Out[n]);
            }
            n++;
        }
    }
    return n;
}

/* rdcuehci.sys (rdcu_ehci_door.c; design record 0020, section 6.2): the
   door's entry. A GET_DESCRIPTOR_FROM_DEVICE URB queued on the device's
   default pipe as Control queues a request, with neither of Control's
   configuration substitutions nor its sibling-interface check: the door's
   readers ask for the device's own descriptors, a request to the device as
   a whole that names no interface. F is any live function of the device;
   the request then takes the device's one default-pipe queue. Everything
   after (Queue, the cancel routine, the completion) is as for any request.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
NTSTATUS UsbdiDoorControl(UD_FUNC *F, PIRP Irp, PURB Urb)
{
    struct _URB_CONTROL_DESCRIPTOR_REQUEST *dr = &Urb->UrbControlDescriptorRequest;
    ULONG len = dr->TransferBufferLength;
    USHORT value = (USHORT)((dr->DescriptorType << 8) | dr->Index);
    UD_REQ *r;

    if (len > 0x10000 - 64) {
        return Fail(Irp, Urb, USBD_STATUS_INVALID_PARAMETER);
    }
    r = NewReq(F, Irp, Urb, 0);
    if (r == NULL) {
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    r->Ctl = 1;
    r->In = 1;
    r->Len = len;
    r->Client = len ? ClientBuffer(dr->TransferBuffer, dr->TransferBufferMDL) : NULL;
    if (len && r->Client == NULL) {
        ExFreePool(r);
        return Fail(Irp, Urb, USBD_STATUS_INSUFFICIENT_RESOURCES);
    }
    r->Setup[0] = 0x80;
    r->Setup[1] = USB_REQ_GET_DESCRIPTOR;
    r->Setup[2] = (UCHAR)value;
    r->Setup[3] = (UCHAR)(value >> 8);
    r->Setup[4] = (UCHAR)dr->LanguageId;
    r->Setup[5] = (UCHAR)(dr->LanguageId >> 8);
    r->Setup[6] = (UCHAR)len;
    r->Setup[7] = (UCHAR)(len >> 8);
    return Queue(r);
}
