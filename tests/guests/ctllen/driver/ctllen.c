/*
 * ctllen.c - a test-only WDM function driver for the local emulator's
 * usb-ctllen device (tests/guests/ctllen/README.md). At its start it sends
 * vendor control transfers of a table of lengths down its stack, IN and
 * OUT, as URB_FUNCTION_VENDOR_DEVICE and as URB_FUNCTION_CONTROL_TRANSFER,
 * and writes for each the IRP's status, the URB's status, the count and
 * what the buffer holds to port 0xE9, QEMU's isa-debugcon. Test
 * scaffolding: no part of any driver this repository ships.
 *
 * On QEMU's usb-ccid instead (08E6:4433, whose bulk IN and interrupt IN
 * NAK while it has nothing to say) it runs the cancel program: an IN left
 * pending on each pipe and ended by IoCancelIrp, by URB_FUNCTION_ABORT_PIPE
 * and by the device's unplug, the IRP's and the URB's status and how long
 * each took written the same way (tests/guests/matrix/README.md, the
 * cancel leg).
 *
 * On the private EHCI sink it sends 512 and 511 bytes from the bulk OUT
 * endpoint and checks the sink's counts and the terminating zero packet.
 *
 * One x86 image for Windows 98 SE to 7: it imports nothing of usbd.sys
 * and only what Windows 98's kernel offers a WDM driver.
 *
 * Every routine here runs at PASSIVE_LEVEL unless its comment says
 * otherwise, and none is called with a lock held.
 */

#include <wdm.h>
#include <usbdi.h>
#include <usbdlib.h>
#include <usbioctl.h>

#ifndef USBD_DEFAULT_PIPE_TRANSFER
/* WDK 7.1's usb.h; the Windows 2000 DDK has no name for it. */
#define USBD_DEFAULT_PIPE_TRANSFER 0x00000008
#endif

#define CT_TAG 'lTC0'
#define CT_MAX 65536
#define CT_GUARD 64
#define CT_WAIT_MS 20000

#define REQ_IN 0xC1     /* device to host: wLength bytes of the pattern */
#define REQ_OUT 0xC2    /* host to device: the pattern, checked */
#define REQ_CHECK 0xC3  /* device to host: the last OUT as checked */
#define REQ_MASK 0xC4   /* device to host: which lengths to run, a bit each */

typedef struct _CT_EXT {
    PDEVICE_OBJECT Self;
    PDEVICE_OBJECT Lower;
    PDEVICE_OBJECT Pdo;
    ULONG Started;
    ULONG ThreadMade;
    volatile ULONG Stop;
    PVOID Thread;       /* 2000 and later: referenced; NULL where it could not be */
    KEVENT ThreadDone;
} CT_EXT, *PCT_EXT;

typedef struct _CT_RESULT {
    LONG Irp;
    ULONG Usbd;
    ULONG Count;
    ULONG Cancelled;
    ULONG Stuck;
} CT_RESULT, *PCT_RESULT;

static const ULONG ctLengths[] = {
    64, 2048, 4096, 4097, 8192, 16384, 20416, 20417, 32767, 32768, 65472, 65535, 40000
};
#define CT_LENGTHS (sizeof(ctLengths) / sizeof(ctLengths[0]))

NTSTATUS DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING path);
static NTSTATUS ctAddDevice(PDRIVER_OBJECT drv, PDEVICE_OBJECT pdo);
static NTSTATUS ctPnp(PDEVICE_OBJECT dev, PIRP irp);
static NTSTATUS ctPower(PDEVICE_OBJECT dev, PIRP irp);
static NTSTATUS ctPass(PDEVICE_OBJECT dev, PIRP irp);
static NTSTATUS ctDone(PDEVICE_OBJECT dev, PIRP irp, PVOID ctx);
static VOID ctThread(PVOID ctx);

/* Any IRQL. */
static VOID ctChar(UCHAR c)
{
    WRITE_PORT_UCHAR((PUCHAR)0xE9, c);
}

/* Any IRQL. */
static VOID ctText(const char *s)
{
    while (*s != 0) {
        ctChar((UCHAR)*s++);
    }
}

/* Any IRQL. */
static VOID ctHex(const char *name, ULONG v)
{
    int i;
    ctText(name);
    for (i = 28; i >= 0; i -= 4) {
        ctChar((UCHAR)"0123456789ABCDEF"[(v >> i) & 15]);
    }
}

/* Any IRQL. */
static VOID ctDec(const char *name, ULONG v)
{
    char b[12];
    int i = 11;
    b[11] = 0;
    do {
        b[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v != 0);
    ctText(name);
    ctText(b + i);
}

/* Any IRQL. The device's pattern. */
static UCHAR ctPat(ULONG i, ULONG seed)
{
    return (UCHAR)(i * 7 + (i >> 8) * 13 + seed);
}

/* Any IRQL up to DISPATCH_LEVEL: a completion routine. Keeps the IRP for
 * the submitter, which frees it. */
static NTSTATUS ctDone(PDEVICE_OBJECT dev, PIRP irp, PVOID ctx)
{
    UNREFERENCED_PARAMETER(dev);
    UNREFERENCED_PARAMETER(irp);
    KeSetEvent((PKEVENT)ctx, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* An IRP of this driver's own with the internal request `code`, waited for;
 * cancelled after CT_WAIT_MS. Stuck when the cancel does not end it either:
 * then nothing of it is freed, and the caller stops. The event and the
 * request's memory are the caller's, which must not be on its stack. */
static VOID ctSubmit(PCT_EXT x, PURB urb, ULONG code, PKEVENT ev, PCT_RESULT r)
{
    PIRP irp;
    PIO_STACK_LOCATION sp;
    LARGE_INTEGER lim;

    r->Cancelled = 0;
    r->Stuck = 0;
    irp = IoAllocateIrp(x->Lower->StackSize, FALSE);
    if (irp == NULL) {
        r->Irp = STATUS_INSUFFICIENT_RESOURCES;
        return;
    }
    KeInitializeEvent(ev, NotificationEvent, FALSE);
    sp = IoGetNextIrpStackLocation(irp);
    sp->MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
    sp->Parameters.DeviceIoControl.IoControlCode = code;
    sp->Parameters.Others.Argument1 = urb;
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    IoSetCompletionRoutine(irp, ctDone, ev, TRUE, TRUE, TRUE);
    IoCallDriver(x->Lower, irp);
    lim.QuadPart = -10000 * (LONGLONG)CT_WAIT_MS;
    if (KeWaitForSingleObject(ev, Executive, KernelMode, FALSE, &lim) == STATUS_TIMEOUT) {
        r->Cancelled = 1;
        IoCancelIrp(irp);
        if (KeWaitForSingleObject(ev, Executive, KernelMode, FALSE, &lim) == STATUS_TIMEOUT) {
            r->Stuck = 1;
            r->Irp = STATUS_PENDING;
            return;
        }
    }
    r->Irp = irp->IoStatus.Status;
    IoFreeIrp(irp);
}

/* One control transfer. `how` 0: URB_FUNCTION_VENDOR_DEVICE; 1:
 * URB_FUNCTION_CONTROL_TRANSFER on the default pipe. */
static VOID ctTransfer(PCT_EXT x, PURB urb, PKEVENT ev, ULONG how, BOOLEAN in, UCHAR req,
                       USHORT value, USHORT index, PUCHAR buf, ULONG len, PCT_RESULT r)
{
    ULONG flags = in ? (USBD_TRANSFER_DIRECTION_IN | USBD_SHORT_TRANSFER_OK) : 0;

    RtlZeroMemory(urb, sizeof(*urb));
    r->Usbd = 0;
    if (how == 0) {
        struct _URB_CONTROL_VENDOR_OR_CLASS_REQUEST *v = &urb->UrbControlVendorClassRequest;
        v->Hdr.Length = sizeof(*v);
        v->Hdr.Function = URB_FUNCTION_VENDOR_DEVICE;
        v->TransferFlags = flags;
        v->TransferBufferLength = len;
        v->TransferBuffer = buf;
        v->Request = req;
        v->Value = value;
        v->Index = index;
    } else {
        struct _URB_CONTROL_TRANSFER *c = &urb->UrbControlTransfer;
        c->Hdr.Length = sizeof(*c);
        c->Hdr.Function = URB_FUNCTION_CONTROL_TRANSFER;
        c->TransferFlags = flags | USBD_DEFAULT_PIPE_TRANSFER;
        c->TransferBufferLength = len;
        c->TransferBuffer = buf;
        c->SetupPacket[0] = (UCHAR)(in ? 0xC0 : 0x40);
        c->SetupPacket[1] = req;
        c->SetupPacket[2] = (UCHAR)value;
        c->SetupPacket[3] = (UCHAR)(value >> 8);
        c->SetupPacket[4] = (UCHAR)index;
        c->SetupPacket[5] = (UCHAR)(index >> 8);
        c->SetupPacket[6] = (UCHAR)len;
        c->SetupPacket[7] = (UCHAR)(len >> 8);
    }
    ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, r);
    r->Usbd = (ULONG)urb->UrbHeader.Status;
    r->Count = how == 0 ? urb->UrbControlVendorClassRequest.TransferBufferLength
                        : urb->UrbControlTransfer.TransferBufferLength;
}

static VOID ctResult(PCT_RESULT r)
{
    ctHex(" irp=", (ULONG)r->Irp);
    ctHex(" usbd=", r->Usbd);
    ctDec(" count=", r->Count);
    if (r->Cancelled) {
        ctText(" CANCELLED");
    }
    if (r->Stuck) {
        ctText(" STUCK");
    }
}

/* What an IN left in the buffer: the bytes of the pattern asked for; of the
 * others the first one's place, how many are the fill byte put there before
 * (EE, untouched), zero, or the pattern of another request, whose seed is
 * that of the first other byte; and whether anything past the length was
 * written. */
static VOID ctInspect(PUCHAR buf, ULONG len, ULONG seed)
{
    ULONG i, good = 0, first = 0xFFFFFFFF, ee = 0, zero = 0, other = 0, same = 0, guard = 0;
    UCHAR s = 0;

    for (i = 0; i < len; i++) {
        if (buf[i] == ctPat(i, seed)) {
            good++;
            continue;
        }
        if (first == 0xFFFFFFFF) {
            first = i;
        }
        if (buf[i] == 0xEE) {
            ee++;
            continue;
        }
        if (buf[i] == 0) {
            zero++;
            continue;
        }
        if (other++ == 0) {
            s = (UCHAR)(buf[i] - ctPat(i, 0));
        }
        if ((UCHAR)(buf[i] - ctPat(i, 0)) == s) {
            same++;
        }
    }
    for (i = len; i < CT_MAX + CT_GUARD; i++) {
        if (buf[i] != 0xEE) {
            guard++;
        }
    }
    ctDec(" good=", good);
    if (first != 0xFFFFFFFF) {
        ctDec(" first=", first);
        ctDec(" ee=", ee);
        ctDec(" zero=", zero);
        ctDec(" other=", other);
        ctDec(" ofseed", s);
        ctDec("=", same);
    }
    if (guard != 0) {
        ctDec(" PASTEND=", guard);
    }
}

/* Get the configuration descriptor and select configuration 1 with its one
 * interface, which has no endpoint. A refusal is logged and passed over: a
 * vendor request needs no configuration. FALSE when a request is stuck: the
 * event and the buffer are then still the stack's, as this URB is, and none
 * is to be used or freed. */
static BOOLEAN ctConfigure(PCT_EXT x, PKEVENT ev, PUCHAR buf)
{
    PURB urb;
    CT_RESULT r;
    ULONG size;
    PUSBD_INTERFACE_INFORMATION ii;

    urb = (PURB)ExAllocatePoolWithTag(NonPagedPool, sizeof(URB) + 256, CT_TAG);
    if (urb == NULL) {
        return TRUE;
    }
    RtlZeroMemory(urb, sizeof(URB) + 256);
    urb->UrbHeader.Length = sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST);
    urb->UrbHeader.Function = URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE;
    urb->UrbControlDescriptorRequest.TransferBufferLength = 18;
    urb->UrbControlDescriptorRequest.TransferBuffer = buf;
    urb->UrbControlDescriptorRequest.DescriptorType = USB_CONFIGURATION_DESCRIPTOR_TYPE;
    ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, &r);
    r.Usbd = (ULONG)urb->UrbHeader.Status;
    r.Count = urb->UrbControlDescriptorRequest.TransferBufferLength;
    ctText("CT CONFIGDESC");
    ctResult(&r);
    ctText("\r\n");
    if (r.Stuck) {
        return FALSE;
    }
    if (!NT_SUCCESS(r.Irp) || r.Count < 18) {
        ExFreePool(urb);
        return TRUE;
    }
    RtlZeroMemory(urb, sizeof(URB) + 256);
    /* No pipe: the stack walks the interfaces to the request's end, which
     * must be where the one interface ends. */
    size = sizeof(struct _URB_SELECT_CONFIGURATION) - sizeof(USBD_PIPE_INFORMATION);
    urb->UrbHeader.Length = (USHORT)size;
    urb->UrbHeader.Function = URB_FUNCTION_SELECT_CONFIGURATION;
    urb->UrbSelectConfiguration.ConfigurationDescriptor = (PUSB_CONFIGURATION_DESCRIPTOR)buf;
    ii = &urb->UrbSelectConfiguration.Interface;
    ii->Length = (USHORT)(sizeof(USBD_INTERFACE_INFORMATION) - sizeof(USBD_PIPE_INFORMATION));
    ii->NumberOfPipes = 0;
    ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, &r);
    r.Usbd = (ULONG)urb->UrbHeader.Status;
    r.Count = 0;
    ctText("CT SELECTCONFIG");
    ctResult(&r);
    ctText("\r\n");
    if (r.Stuck) {
        return FALSE;
    }
    ExFreePool(urb);
    return TRUE;
}

/* A 64-byte vendor IN after each case: whether the pipe still carries.
 * FALSE when it did not, or when the thread must stop. */
static BOOLEAN ctProbe(PCT_EXT x, PURB urb, PKEVENT ev, PUCHAR buf, PCT_RESULT r)
{
    ULONG i;
    RtlFillMemory(buf, 64, 0xEE);
    ctTransfer(x, urb, ev, 0, TRUE, REQ_IN, 0xF5, 0xFFFF, buf, 64, r);
    if (r->Stuck || !NT_SUCCESS(r->Irp) || r->Count != 64) {
        return FALSE;
    }
    for (i = 0; i < 64; i++) {
        if (buf[i] != ctPat(i, 0xF5)) {
            return FALSE;
        }
    }
    return TRUE;
}

/* ---- the cancel program (usb-ccid) ------------------------------------ */

#define CC_VID 0x08E6
#define CC_PID 0x4433
#define CC_PENDING_MS 2000      /* how long an IN is left before it is ended */
#define CC_END_MS 10000         /* how long its end is waited for */
#define CC_UNPLUG_MS 240000     /* how long the last IN waits for the unplug */
#define CC_PIPES 4

#ifndef USBD_DEFAULT_MAXIMUM_TRANSFER_SIZE
#define USBD_DEFAULT_MAXIMUM_TRANSFER_SIZE 4096
#endif

typedef struct _CC_PIPE {
    USBD_PIPE_HANDLE Handle;
    UCHAR Address;
    ULONG Type;
} CC_PIPE, *PCC_PIPE;

/* Any IRQL up to DISPATCH_LEVEL; no lock held or taken. Milliseconds
 * since `t0`, by the system clock (KeQuerySystemTime is in Windows 98's
 * WDM), up to about 429 s; in 32 bits, so that the image needs no 64-bit
 * division routine. */
static ULONG ccMs(PLARGE_INTEGER t0)
{
    LARGE_INTEGER t;
    KeQuerySystemTime(&t);
    return (ULONG)(t.QuadPart - t0->QuadPart) / 10000;
}

/* PASSIVE_LEVEL (the thread); no lock held. An IRP of this driver's own
 * with the URB, sent and not waited for; NULL when none could be made. The
 * caller waits on `ev` and frees the IRP. */
static PIRP ccSend(PCT_EXT x, PURB urb, PKEVENT ev)
{
    PIRP irp;
    PIO_STACK_LOCATION sp;

    irp = IoAllocateIrp(x->Lower->StackSize, FALSE);
    if (irp == NULL) {
        return NULL;
    }
    KeInitializeEvent(ev, NotificationEvent, FALSE);
    sp = IoGetNextIrpStackLocation(irp);
    sp->MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
    sp->Parameters.DeviceIoControl.IoControlCode = IOCTL_INTERNAL_USB_SUBMIT_URB;
    sp->Parameters.Others.Argument1 = urb;
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    IoSetCompletionRoutine(irp, ctDone, ev, TRUE, TRUE, TRUE);
    IoCallDriver(x->Lower, irp);
    return irp;
}

/* PASSIVE_LEVEL (a wait with a time-out); no lock held. TRUE when `ev`
 * was set within `ms`, at most CC_UNPLUG_MS; the product in 32 bits, as in
 * ccMs. */
static BOOLEAN ccWait(PKEVENT ev, ULONG ms)
{
    LARGE_INTEGER lim;
    lim.QuadPart = -(LONGLONG)(ms * 10000UL);
    return (BOOLEAN)(KeWaitForSingleObject(ev, Executive, KernelMode, FALSE, &lim) != STATUS_TIMEOUT);
}

/* Any IRQL up to DISPATCH_LEVEL; no lock held. A 64-byte IN on the pipe,
 * as a class driver's read. */
static VOID ccInUrb(PURB urb, PCC_PIPE p, PUCHAR buf)
{
    struct _URB_BULK_OR_INTERRUPT_TRANSFER *b = &urb->UrbBulkOrInterruptTransfer;

    RtlZeroMemory(urb, sizeof(*urb));
    b->Hdr.Length = sizeof(*b);
    b->Hdr.Function = URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER;
    b->PipeHandle = p->Handle;
    b->TransferFlags = USBD_TRANSFER_DIRECTION_IN | USBD_SHORT_TRANSFER_OK;
    b->TransferBufferLength = 64;
    b->TransferBuffer = buf;
}

/* PASSIVE_LEVEL; no lock held. A pipe request (abort or reset) on the
 * pipe, waited for as ctSubmit waits. */
static VOID ccPipeOp(PCT_EXT x, PURB urb, PKEVENT ev, PCC_PIPE p, USHORT fn, PCT_RESULT r)
{
    RtlZeroMemory(urb, sizeof(*urb));
    urb->UrbPipeRequest.Hdr.Length = sizeof(struct _URB_PIPE_REQUEST);
    urb->UrbPipeRequest.Hdr.Function = fn;
    urb->UrbPipeRequest.PipeHandle = p->Handle;
    ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, r);
    r->Usbd = (ULONG)urb->UrbHeader.Status;
    r->Count = 0;
}

/* PASSIVE_LEVEL (the thread); no lock held. One case: an IN on the pipe, left for CC_PENDING_MS (at most `tries`
 * times, for an endpoint that answers once at attach), then ended as `how`
 * says: 0 IoCancelIrp, 1 URB_FUNCTION_ABORT_PIPE, 2 the device's unplug
 * (waited for CC_UNPLUG_MS, the thread's stop ending the wait). Writes one
 * line. FALSE when the IN is stuck: then its IRP, URB, buffer and event
 * are left to it and the caller stops. */
static BOOLEAN ccCase(PCT_EXT x, const char *name, PCC_PIPE p, ULONG how, ULONG tries,
                      PURB urb, PURB urb2, PKEVENT ev, PKEVENT ev2, PUCHAR buf)
{
    PIRP irp;
    CT_RESULT op;
    LARGE_INTEGER t0, t1;
    ULONG early = 0, waited, i;
    BOOLEAN done;

    ctText("CT CANCEL ");
    ctText(name);
    ctHex(" pipe=", p->Address);
    for (;;) {
        RtlFillMemory(buf, 64, 0xEE);
        ccInUrb(urb, p, buf);
        KeQuerySystemTime(&t0);
        irp = ccSend(x, urb, ev);
        if (irp == NULL) {
            ctText(" NOIRP\r\n");
            return TRUE;
        }
        if (how == 2) {
            ctText(" waiting\r\n");
            done = FALSE;
            for (i = 0; i < CC_UNPLUG_MS / 1000 && !x->Stop; i++) {
                if (ccWait(ev, 1000)) {
                    done = TRUE;
                    break;
                }
            }
            if (!done && ccWait(ev, 0)) {
                done = TRUE;
            }
            waited = ccMs(&t0);
            ctText("CT CANCEL ");
            ctText(name);
            ctHex(" pipe=", p->Address);
            if (done) {
                ctDec(" ended-after=", waited);
                break;
            }
            ctText(x->Stop ? " NOTENDED-AT-REMOVE" : " NOUNPLUG");
            ctDec(" waited=", waited);
            /* Not ended by the unplug: cancelled, so that the remove can go on. */
            KeQuerySystemTime(&t1);
            IoCancelIrp(irp);
            if (!ccWait(ev, CC_END_MS)) {
                ctText(" STUCK\r\n");
                return FALSE;
            }
            ctDec(" cancel-ms=", ccMs(&t1));
            break;
        }
        if (ccWait(ev, CC_PENDING_MS)) {
            /* Answered before it was ended: said, and tried again. */
            early++;
            ctHex(" early-irp=", (ULONG)irp->IoStatus.Status);
            ctHex(" early-usbd=", (ULONG)urb->UrbHeader.Status);
            IoFreeIrp(irp);
            if (early >= tries) {
                ctText(" NOTPENDING\r\n");
                return TRUE;
            }
            continue;
        }
        KeQuerySystemTime(&t1);
        if (how == 0) {
            ctText(" by=IoCancelIrp");
            ctDec(" ret=", IoCancelIrp(irp) ? 1 : 0);
        } else {
            ctText(" by=ABORT_PIPE");
            ccPipeOp(x, urb2, ev2, p, URB_FUNCTION_ABORT_PIPE, &op);
            if (op.Stuck) {
                /* The abort's IRP still names urb2 and ev2, and the IN's
                 * its own: both are left to them, and nothing more is
                 * sent. */
                ctText(" abort-STUCK\r\n");
                return FALSE;
            }
            ctHex(" abort-irp=", (ULONG)op.Irp);
            ctHex(" abort-usbd=", op.Usbd);
            ctDec(" abort-ms=", ccMs(&t1));
        }
        if (!ccWait(ev, CC_END_MS)) {
            ctText(" STUCK\r\n");
            return FALSE;
        }
        ctDec(" ended-ms=", ccMs(&t1));
        break;
    }
    ctHex(" irp=", (ULONG)irp->IoStatus.Status);
    ctHex(" usbd=", (ULONG)urb->UrbHeader.Status);
    ctDec(" count=", urb->UrbBulkOrInterruptTransfer.TransferBufferLength);
    ctText("\r\n");
    IoFreeIrp(irp);
    return TRUE;
}

/* PASSIVE_LEVEL (the thread); no lock held. The configuration descriptor
 * read and configuration 1 selected with its
 * first interface and every endpoint of it; the pipes' handles into `pipes`.
 * Returns how many pipes, 0 on a refusal (said). *stuck when a request is
 * stuck (the caller then stops; see ctConfigure). */
static ULONG ccConfigure(PCT_EXT x, PKEVENT ev, PUCHAR desc, ULONG descMax, PCC_PIPE pipes,
                         BOOLEAN *stuck)
{
    PURB urb;
    CT_RESULT r;
    ULONG total, size, i, n = 0, off;
    PUSB_INTERFACE_DESCRIPTOR id = NULL;
    PUSBD_INTERFACE_INFORMATION ii;

    *stuck = FALSE;
    urb = (PURB)ExAllocatePoolWithTag(NonPagedPool, sizeof(URB) + CC_PIPES * sizeof(USBD_PIPE_INFORMATION), CT_TAG);
    if (urb == NULL) {
        return 0;
    }
    total = 9;
    for (i = 0; i < 2; i++) {
        RtlZeroMemory(urb, sizeof(URB));
        urb->UrbHeader.Length = sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST);
        urb->UrbHeader.Function = URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE;
        urb->UrbControlDescriptorRequest.TransferBufferLength = total;
        urb->UrbControlDescriptorRequest.TransferBuffer = desc;
        urb->UrbControlDescriptorRequest.DescriptorType = USB_CONFIGURATION_DESCRIPTOR_TYPE;
        ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, &r);
        if (r.Stuck) {
            *stuck = TRUE;
            return 0;
        }
        r.Usbd = (ULONG)urb->UrbHeader.Status;
        r.Count = urb->UrbControlDescriptorRequest.TransferBufferLength;
        if (!NT_SUCCESS(r.Irp) || r.Count < 9) {
            ctText("CT CANCEL CONFIGDESC");
            ctResult(&r);
            ctText("\r\n");
            ExFreePool(urb);
            return 0;
        }
        total = ((PUSB_CONFIGURATION_DESCRIPTOR)desc)->wTotalLength;
        if (total > descMax) {
            total = descMax;
        }
    }
    /* The first interface and its endpoints, as the descriptor lists them. */
    for (off = 0; off + 2 <= total && desc[off] >= 2; off += desc[off]) {
        if (desc[off + 1] == USB_INTERFACE_DESCRIPTOR_TYPE && id == NULL) {
            id = (PUSB_INTERFACE_DESCRIPTOR)(desc + off);
        }
    }
    if (id == NULL || id->bNumEndpoints == 0 || id->bNumEndpoints > CC_PIPES) {
        ctText("CT CANCEL NOINTERFACE\r\n");
        ExFreePool(urb);
        return 0;
    }
    n = id->bNumEndpoints;
    size = sizeof(struct _URB_SELECT_CONFIGURATION) + (n - 1) * sizeof(USBD_PIPE_INFORMATION);
    RtlZeroMemory(urb, size);
    urb->UrbHeader.Length = (USHORT)size;
    urb->UrbHeader.Function = URB_FUNCTION_SELECT_CONFIGURATION;
    urb->UrbSelectConfiguration.ConfigurationDescriptor = (PUSB_CONFIGURATION_DESCRIPTOR)desc;
    ii = &urb->UrbSelectConfiguration.Interface;
    ii->Length = (USHORT)(sizeof(USBD_INTERFACE_INFORMATION) + (n - 1) * sizeof(USBD_PIPE_INFORMATION));
    ii->InterfaceNumber = id->bInterfaceNumber;
    ii->AlternateSetting = id->bAlternateSetting;
    ii->NumberOfPipes = n;
    for (i = 0; i < n; i++) {
        ii->Pipes[i].MaximumTransferSize = USBD_DEFAULT_MAXIMUM_TRANSFER_SIZE;
    }
    ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, &r);
    if (r.Stuck) {
        *stuck = TRUE;
        return 0;
    }
    r.Usbd = (ULONG)urb->UrbHeader.Status;
    r.Count = ii->NumberOfPipes;
    ctText("CT CANCEL SELECTCONFIG");
    ctResult(&r);
    if (!NT_SUCCESS(r.Irp)) {
        ctText("\r\n");
        ExFreePool(urb);
        return 0;
    }
    if (ii->NumberOfPipes < n) {
        n = ii->NumberOfPipes;
    }
    for (i = 0; i < n; i++) {
        pipes[i].Handle = ii->Pipes[i].PipeHandle;
        pipes[i].Address = ii->Pipes[i].EndpointAddress;
        pipes[i].Type = (ULONG)ii->Pipes[i].PipeType;
        ctHex(" ep=", pipes[i].Address);
        ctDec("/", pipes[i].Type);
    }
    ctText("\r\n");
    ExFreePool(urb);
    return n;
}

/* PASSIVE_LEVEL (the thread); no lock held. The cancel program. FALSE
 * when a request is stuck. */
static BOOLEAN ccRun(PCT_EXT x, PUCHAR buf, PURB urb, PKEVENT ev)
{
    CC_PIPE pipes[CC_PIPES];
    PCC_PIPE bulk = NULL, intr = NULL;
    PURB urb2;
    PKEVENT ev2;
    CT_RESULT r;
    ULONG n, i;
    BOOLEAN stuck = FALSE;

    urb2 = (PURB)ExAllocatePoolWithTag(NonPagedPool, sizeof(URB), CT_TAG);
    ev2 = (PKEVENT)ExAllocatePoolWithTag(NonPagedPool, sizeof(KEVENT), CT_TAG);
    if (urb2 == NULL || ev2 == NULL) {
        ctText("CT CANCEL NOMEM\r\n");
        goto out;
    }
    RtlZeroMemory(pipes, sizeof(pipes));
    n = ccConfigure(x, ev, buf, 1024, pipes, &stuck);
    if (stuck) {
        goto out;
    }
    for (i = 0; i < n; i++) {
        if ((pipes[i].Address & 0x80) && pipes[i].Type == UsbdPipeTypeBulk && bulk == NULL) {
            bulk = &pipes[i];
        }
        if ((pipes[i].Address & 0x80) && pipes[i].Type == UsbdPipeTypeInterrupt && intr == NULL) {
            intr = &pipes[i];
        }
    }
    if (bulk == NULL) {
        ctText("CT CANCEL NOBULKIN\r\n");
        goto out;
    }
    if (!ccCase(x, "cancel-bulk", bulk, 0, 1, urb, urb2, ev, ev2, buf + 1024)) {
        stuck = TRUE;
        goto out;
    }
    if (!ccCase(x, "abort-bulk", bulk, 1, 1, urb, urb2, ev, ev2, buf + 1024)) {
        stuck = TRUE;
        goto out;
    }
    ccPipeOp(x, urb2, ev2, bulk, URB_FUNCTION_RESET_PIPE, &r);
    ctText("CT CANCEL reset-bulk");
    ctResult(&r);
    ctText("\r\n");
    if (r.Stuck) {
        stuck = TRUE;
        goto out;
    }
    if (!ccCase(x, "cancel-bulk-after-reset", bulk, 0, 1, urb, urb2, ev, ev2, buf + 1024)) {
        stuck = TRUE;
        goto out;
    }
    if (intr != NULL && !ccCase(x, "cancel-int", intr, 0, 3, urb, urb2, ev, ev2, buf + 1024)) {
        stuck = TRUE;
        goto out;
    }
    ctText("CT CANCEL READY-FOR-UNPLUG\r\n");
    if (!ccCase(x, "unplug-bulk", bulk, 2, 1, urb, urb2, ev, ev2, buf + 1024)) {
        stuck = TRUE;
        goto out;
    }
out:
    if (!stuck) {
        if (urb2 != NULL) {
            ExFreePool(urb2);
        }
        if (ev2 != NULL) {
            ExFreePool(ev2);
        }
    }
    return (BOOLEAN)!stuck;
}

/* PASSIVE_LEVEL (the thread); no lock held. The device descriptor's
 * vendor and product, (vid << 16) | pid; 0 when it could not be read.
 * *stuck as ctConfigure. */
static ULONG ctIds(PCT_EXT x, PURB urb, PKEVENT ev, PUCHAR buf, BOOLEAN *stuck)
{
    CT_RESULT r;
    PUSB_DEVICE_DESCRIPTOR d = (PUSB_DEVICE_DESCRIPTOR)buf;

    RtlZeroMemory(urb, sizeof(*urb));
    urb->UrbHeader.Length = sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST);
    urb->UrbHeader.Function = URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE;
    urb->UrbControlDescriptorRequest.TransferBufferLength = 18;
    urb->UrbControlDescriptorRequest.TransferBuffer = buf;
    urb->UrbControlDescriptorRequest.DescriptorType = USB_DEVICE_DESCRIPTOR_TYPE;
    ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, &r);
    *stuck = (BOOLEAN)r.Stuck;
    if (r.Stuck || !NT_SUCCESS(r.Irp) || urb->UrbControlDescriptorRequest.TransferBufferLength < 18) {
        return 0;
    }
    return ((ULONG)d->idVendor << 16) | d->idProduct;
}

/* PASSIVE_LEVEL; no lock held. Each fixture request sends one bulk packet
 * and asks the EHCI test flavour to apply the core's terminating ZLP rule.
 * The vendor IN reads the sink's application-level completion record. */
static BOOLEAN ctZlp(PCT_EXT x, PURB urb, PKEVENT ev, PUCHAR buf)
{
    static const ULONG lengths[] = { 512, 511 };
    CC_PIPE pipes[CC_PIPES];
    struct _URB_BULK_OR_INTERRUPT_TRANSFER *b;
    CT_RESULT r;
    ULONG i, j, n, len, checksum;
    BOOLEAN stuck = FALSE;

    n = ccConfigure(x, ev, buf, 1024, pipes, &stuck);
    if (stuck) return FALSE;
    if (n != 1 || pipes[0].Address != 1 || pipes[0].Type != UsbdPipeTypeBulk) {
        ctText("CT ZLP PIPEFAIL\r\n");
        return TRUE;
    }
    for (i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
        len = lengths[i];
        checksum = 0;
        for (j = 0; j < len; j++) {
            buf[j] = (UCHAR)(j * 7 + (j >> 8) * 13 + i);
            checksum += buf[j];
        }
        RtlZeroMemory(urb, sizeof(*urb));
        b = &urb->UrbBulkOrInterruptTransfer;
        b->Hdr.Length = sizeof(*b);
        b->Hdr.Function = URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER;
        b->PipeHandle = pipes[0].Handle;
        b->TransferFlags = 0x80000000UL; /* private EHCI QEMU-flavour flag */
        b->TransferBufferLength = len;
        b->TransferBuffer = buf;
        ctSubmit(x, urb, IOCTL_INTERNAL_USB_SUBMIT_URB, ev, &r);
        r.Usbd = (ULONG)urb->UrbHeader.Status;
        r.Count = b->TransferBufferLength;
        ctDec("CT ZLP OUT len=", len);
        ctResult(&r);
        ctText("\r\n");
        if (r.Stuck) return FALSE;
        if (r.Irp != STATUS_SUCCESS || r.Usbd || r.Count != len) return TRUE;

        RtlZeroMemory(buf, 16);
        ctTransfer(x, urb, ev, 0, TRUE, 0xD1, 0, 0, buf, 16, &r);
        if (r.Stuck) return FALSE;
        ctDec("CT ZLP SINK len=", len);
        ctResult(&r);
        ctDec(" transfers=", ((PULONG)buf)[0]);
        ctDec(" bytes=", ((PULONG)buf)[1]);
        ctDec(" sum=", ((PULONG)buf)[2]);
        ctDec(" packets=", ((PULONG)buf)[3]);
        ctText("\r\n");
        if (r.Irp != STATUS_SUCCESS || r.Usbd || r.Count != 16 ||
            ((PULONG)buf)[0] != i + 1 || ((PULONG)buf)[1] != len ||
            ((PULONG)buf)[2] != checksum || ((PULONG)buf)[3] != 2 - i) {
            return TRUE;
        }
    }
    ctText("CT ZLP PASS\r\n");
    return TRUE;
}

static VOID ctThread(PVOID ctx)
{
    PCT_EXT x = (PCT_EXT)ctx;
    PUCHAR buf, small;
    PURB urb;
    PKEVENT ev;
    CT_RESULT r, p;
    ULONG li, how, out, n = 0, i, resets = 0, mask = 0xFFFFFFFF;
    BOOLEAN stuck = FALSE;

    buf = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, CT_MAX + CT_GUARD, CT_TAG);
    small = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, 256, CT_TAG);
    urb = (PURB)ExAllocatePoolWithTag(NonPagedPool, sizeof(URB), CT_TAG);
    ev = (PKEVENT)ExAllocatePoolWithTag(NonPagedPool, sizeof(KEVENT), CT_TAG);
    if (buf == NULL || small == NULL || urb == NULL || ev == NULL) {
        ctText("CT NOMEM\r\n");
        goto out;
    }
    ctText("CT BEGIN\r\n");
    i = ctIds(x, urb, ev, small, &stuck);
    ctHex("CT IDS ", i);
    ctText("\r\n");
    if (!stuck && i == 0x46F45A50UL) {
        stuck = (BOOLEAN)!ctZlp(x, urb, ev, buf);
        ctText(stuck ? "CT STUCK\r\n" : "CT END\r\n");
        goto out;
    }
    if (!stuck && i == (((ULONG)CC_VID << 16) | CC_PID)) {
        stuck = (BOOLEAN)!ccRun(x, buf, urb, ev);
        ctText(stuck ? "CT STUCK\r\n" : "CT END\r\n");
        goto out;
    }
    if (stuck) {
        /* Nothing more is sent. */
    } else if (!ctConfigure(x, ev, small)) {
        stuck = TRUE;
    } else {
        ctTransfer(x, urb, ev, 0, TRUE, REQ_MASK, 0, 0, small, 4, &p);
        if (p.Stuck) {
            stuck = TRUE;
        } else if (NT_SUCCESS(p.Irp) && p.Count == 4) {
            mask = *(PULONG)small;
        }
    }
    ctHex("CT MASK", mask);
    ctText("\r\n");
    for (how = 0; how < 2 && !stuck; how++) {
        for (li = 0; li < CT_LENGTHS && !stuck; li++) {
            for (out = 0; out < 2 && !stuck; out++) {
                ULONG len = ctLengths[li];
                if (x->Stop) {
                    goto out;
                }
                if (!((mask >> li) & 1)) {
                    n++;
                    continue;
                }
                n++;
                if (out) {
                    for (i = 0; i < CT_MAX + CT_GUARD; i++) {
                        buf[i] = ctPat(i, n);
                    }
                } else {
                    for (i = 0; i < CT_MAX + CT_GUARD; i++) {
                        buf[i] = 0xEE;
                    }
                }
                ctDec("CT ", n);
                ctText(how == 0 ? " VENDOR" : " CONTROL");
                ctText(out ? " OUT" : " IN");
                ctDec(" len=", len);
                ctTransfer(x, urb, ev, how, (BOOLEAN)!out, (UCHAR)(out ? REQ_OUT : REQ_IN),
                           (USHORT)n, (USHORT)n, buf, len, &r);
                ctResult(&r);
                if (r.Stuck) {
                    stuck = TRUE;
                    ctText("\r\n");
                    break;
                }
                if (!out) {
                    ctInspect(buf, len, n);
                } else {
                    for (i = 0; i < len && buf[i] == ctPat(i, n); i++) {
                    }
                    if (i < len) {
                        ctDec(" BUFCHANGED@", i);
                    }
                    RtlFillMemory(small, 16, 0);
                    ctTransfer(x, urb, ev, 0, TRUE, REQ_CHECK, 0, 0xFFFE, small, 16, &p);
                    if (p.Stuck) {
                        stuck = TRUE;
                    } else if (NT_SUCCESS(p.Irp) && p.Count == 16) {
                        ctDec(" dev.seq=", ((PULONG)small)[0]);
                        ctDec(" dev.len=", ((PULONG)small)[1]);
                        ctDec(" dev.bad=", ((PULONG)small)[2]);
                    } else {
                        ctHex(" dev.check=", (ULONG)p.Irp);
                    }
                }
                if (!stuck && !ctProbe(x, urb, ev, small, &p)) {
                    ctText(" PROBEBAD");
                    ctResult(&p);
                    stuck = (BOOLEAN)p.Stuck;
                    if (!stuck && resets++ < 8) {
                        /* Once more, then the port reset. */
                        if (ctProbe(x, urb, ev, small, &p)) {
                            ctText(" AGAINOK");
                        } else if (p.Stuck) {
                            stuck = TRUE;
                        } else {
                            ctSubmit(x, NULL, IOCTL_INTERNAL_USB_RESET_PORT, ev, &p);
                            ctHex(" RESETPORT=", (ULONG)p.Irp);
                            stuck = (BOOLEAN)p.Stuck;
                            if (!stuck) {
                                ctText(ctProbe(x, urb, ev, small, &p) ? " OK" : " BAD");
                                stuck = (BOOLEAN)p.Stuck;
                            }
                        }
                    }
                }
                ctText("\r\n");
            }
        }
    }
    ctText(stuck ? "CT STUCK\r\n" : "CT END\r\n");
out:
    /* Stuck: the IRP still names ctDone, the event and the buffers; they are
     * left to it, and the image stays (DriverEntry). */
    if (!stuck) {
        if (buf != NULL) {
            ExFreePool(buf);
        }
        if (small != NULL) {
            ExFreePool(small);
        }
        if (urb != NULL) {
            ExFreePool(urb);
        }
        if (ev != NULL) {
            ExFreePool(ev);
        }
    }
    KeSetEvent(&x->ThreadDone, IO_NO_INCREMENT, FALSE);
    PsTerminateSystemThread(STATUS_SUCCESS);
}

static NTSTATUS ctPass(PDEVICE_OBJECT dev, PIRP irp)
{
    PCT_EXT x = (PCT_EXT)dev->DeviceExtension;
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

/* The stack is DO_POWER_PAGABLE: PASSIVE_LEVEL. */
static NTSTATUS ctPower(PDEVICE_OBJECT dev, PIRP irp)
{
    PCT_EXT x = (PCT_EXT)dev->DeviceExtension;
    PoStartNextPowerIrp(irp);
    IoSkipCurrentIrpStackLocation(irp);
    return PoCallDriver(x->Lower, irp);
}

static NTSTATUS ctPnp(PDEVICE_OBJECT dev, PIRP irp)
{
    PCT_EXT x = (PCT_EXT)dev->DeviceExtension;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS st;
    KEVENT ev;
    HANDLE h;

    switch (sp->MinorFunction) {
    case IRP_MN_START_DEVICE:
        KeInitializeEvent(&ev, NotificationEvent, FALSE);
        IoCopyCurrentIrpStackLocationToNext(irp);
        IoSetCompletionRoutine(irp, ctDone, &ev, TRUE, TRUE, TRUE);
        if (IoCallDriver(x->Lower, irp) == STATUS_PENDING) {
            KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
        }
        st = irp->IoStatus.Status;
        if (NT_SUCCESS(st) && !x->Started) {
            x->Started = 1;
            KeInitializeEvent(&x->ThreadDone, NotificationEvent, FALSE);
            if (NT_SUCCESS(PsCreateSystemThread(&h, 0, NULL, NULL, NULL, ctThread, x))) {
                x->ThreadMade = 1;
                /* 98 and ME (WDM 1.0 and 1.05): a wait on a system thread's
                 * object, or on its handle, faults there once the thread
                 * has ended (src/wdm/rdcu_hcd_ctl.c; read here on 98 SE). */
                if (IoIsWdmVersionAvailable(1, 0x10) &&
                    !NT_SUCCESS(ObReferenceObjectByHandle(h, SYNCHRONIZE, NULL, KernelMode, &x->Thread, NULL))) {
                    x->Thread = NULL;
                    ctText("CT NOREF\r\n");
                }
                ZwClose(h);
            } else {
                ctText("CT NOTHREAD\r\n");
            }
        }
        irp->IoStatus.Status = st;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        return st;
    case IRP_MN_REMOVE_DEVICE:
        x->Stop = 1;
        if (x->ThreadMade) {
            /* 2000 and later: the thread's own end. Elsewhere the event it
             * sets last, after which it runs only a few instructions of
             * this image, which is never unloaded (DriverEntry). */
            if (x->Thread != NULL) {
                KeWaitForSingleObject(x->Thread, Executive, KernelMode, FALSE, NULL);
                ObDereferenceObject(x->Thread);
                x->Thread = NULL;
            } else {
                KeWaitForSingleObject(&x->ThreadDone, Executive, KernelMode, FALSE, NULL);
            }
        }
        irp->IoStatus.Status = STATUS_SUCCESS;
        IoSkipCurrentIrpStackLocation(irp);
        st = IoCallDriver(x->Lower, irp);
        IoDetachDevice(x->Lower);
        IoDeleteDevice(dev);
        return st;
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
    case IRP_MN_STOP_DEVICE:
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    default:
        break;
    }
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

static NTSTATUS ctAddDevice(PDRIVER_OBJECT drv, PDEVICE_OBJECT pdo)
{
    PDEVICE_OBJECT dev;
    PCT_EXT x;
    NTSTATUS st;

    st = IoCreateDevice(drv, sizeof(CT_EXT), NULL, FILE_DEVICE_UNKNOWN, 0, FALSE, &dev);
    if (!NT_SUCCESS(st)) {
        return st;
    }
    x = (PCT_EXT)dev->DeviceExtension;
    RtlZeroMemory(x, sizeof(*x));
    x->Self = dev;
    x->Pdo = pdo;
    x->Lower = IoAttachDeviceToDeviceStack(dev, pdo);
    if (x->Lower == NULL) {
        IoDeleteDevice(dev);
        return STATUS_NO_SUCH_DEVICE;
    }
    dev->Flags |= DO_POWER_PAGABLE;
    dev->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}

/* The image is never unloaded: it has no unload routine and one device
 * object that is never deleted. A thread on 98 and ME can be joined only on
 * the event it sets before its last instructions here, and a stuck IRP names
 * ctDone for as long as it is out. The system's restart takes it. */
NTSTATUS DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    ULONG i;
    PDEVICE_OBJECT pin;
    NTSTATUS st;
    UNREFERENCED_PARAMETER(path);
    st = IoCreateDevice(drv, sizeof(CT_EXT), NULL, FILE_DEVICE_UNKNOWN, 0, FALSE, &pin);
    if (!NT_SUCCESS(st)) {
        return st;
    }
    RtlZeroMemory(pin->DeviceExtension, sizeof(CT_EXT));
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) {
        drv->MajorFunction[i] = ctPass;
    }
    drv->MajorFunction[IRP_MJ_PNP] = ctPnp;
    drv->MajorFunction[IRP_MJ_POWER] = ctPower;
    drv->DriverExtension->AddDevice = ctAddDevice;
    return STATUS_SUCCESS;
}
