/*
 * urb32t.c - a test-only WDM function driver for QEMU's usb-storage device
 * (tests/guests/urb32/README.md). It exists to put one URB at a time on a
 * real device stack, from a kernel driver in that stack as any client
 * driver would: URB_FUNCTION_CONTROL_TRANSFER_EX (0x32), or
 * URB_FUNCTION_CONTROL_TRANSFER (0x08) for comparison, built from the
 * fields the console tool U32CLI.EXE sends in IOCTL_URB32_RUN, and the
 * URB's status, the IRP's status, the bytes moved and the time taken given
 * back. Test scaffolding: no part of any driver this repository ships; it
 * is built and signed only for a guest reading.
 *
 * Every routine here runs at PASSIVE_LEVEL unless its comment says
 * otherwise, and none is called with a lock held.
 */

#include <wdm.h>
#include <usb.h>
#include <usbdlib.h>
#include <usbioctl.h>
#include "urb32io.h"

#ifndef URB_FUNCTION_CONTROL_TRANSFER_EX
/* The Windows 2000 build environment's usb.h declares neither the function
 * nor its URB (WDK 7.1's declares both for _WIN32_WINNT 0x0600 and later):
 * the function number and the field layout as WDK 7.1 inc\api\usb.h gives
 * them, so that the x86 image also loads on Windows 2000. */
#define URB_FUNCTION_CONTROL_TRANSFER_EX 0x0032
struct _URB_CONTROL_TRANSFER_EX {
    struct _URB_HEADER Hdr;
    USBD_PIPE_HANDLE PipeHandle;
    ULONG TransferFlags;
    ULONG TransferBufferLength;
    PVOID TransferBuffer;
    PMDL TransferBufferMDL;
    ULONG Timeout;
#ifdef _WIN64
    ULONG Pad;
#endif
    struct _URB_HCD_AREA hca;
    UCHAR SetupPacket[8];
};
#endif

#define U32_TAG 'T23U'

typedef struct _U32_EXT {
    PDEVICE_OBJECT Self;
    PDEVICE_OBJECT Lower;
    PDEVICE_OBJECT Pdo;
    UNICODE_STRING Link;
    BOOLEAN LinkMade;
    ULONG Configured;
    USBD_PIPE_HANDLE FirstPipe;
    FAST_MUTEX RunLock;
} U32_EXT, *PU32_EXT;

DRIVER_INITIALIZE DriverEntry;
static DRIVER_ADD_DEVICE u32AddDevice;
static DRIVER_UNLOAD u32Unload;
static DRIVER_DISPATCH u32Pnp;
static DRIVER_DISPATCH u32Power;
static DRIVER_DISPATCH u32Pass;
static DRIVER_DISPATCH u32CreateClose;
static DRIVER_DISPATCH u32Ioctl;
static IO_COMPLETION_ROUTINE u32Done;

/* Any IRQL up to DISPATCH_LEVEL: a completion routine. Keeps the IRP for
 * the submitter, which frees it. */
static NTSTATUS u32Done(PDEVICE_OBJECT dev, PIRP irp, PVOID ctx)
{
    UNREFERENCED_PARAMETER(dev);
    UNREFERENCED_PARAMETER(irp);
    KeSetEvent((PKEVENT)ctx, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* Submits one URB down the stack and waits for it, at most waitMs
 * milliseconds before the IRP is cancelled (0: no limit). */
static NTSTATUS u32Submit(PU32_EXT x, PURB urb, ULONG waitMs, PLONG callStatus,
                          PULONG micros, PULONG cancelled)
{
    KEVENT ev;
    PIRP irp;
    PIO_STACK_LOCATION sp;
    NTSTATUS st;
    LARGE_INTEGER t0, t1, freq, lim;

    irp = IoAllocateIrp(x->Lower->StackSize, FALSE);
    if (irp == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    KeInitializeEvent(&ev, NotificationEvent, FALSE);
    sp = IoGetNextIrpStackLocation(irp);
    sp->MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
    sp->Parameters.DeviceIoControl.IoControlCode = IOCTL_INTERNAL_USB_SUBMIT_URB;
    sp->Parameters.Others.Argument1 = urb;
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    IoSetCompletionRoutine(irp, u32Done, &ev, TRUE, TRUE, TRUE);
    if (cancelled != NULL) {
        *cancelled = 0;
    }
    t0 = KeQueryPerformanceCounter(&freq);
    st = IoCallDriver(x->Lower, irp);
    if (callStatus != NULL) {
        *callStatus = st;
    }
    if (waitMs != 0) {
        lim.QuadPart = -10000LL * (LONGLONG)waitMs;
        if (KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, &lim) == STATUS_TIMEOUT) {
            IoCancelIrp(irp);
            if (cancelled != NULL) {
                *cancelled = 1;
            }
            KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
        }
    } else {
        KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
    }
    t1 = KeQueryPerformanceCounter(NULL);
    if (micros != NULL) {
        *micros = (ULONG)(((t1.QuadPart - t0.QuadPart) * 1000000LL) / freq.QuadPart);
    }
    st = irp->IoStatus.Status;
    IoFreeIrp(irp);
    return st;
}

/* The start's configuration: the first, its first interface, so that the
 * test has a pipe handle to pass. A failure leaves Configured at 0. */
static VOID u32Configure(PU32_EXT x)
{
    PURB urb;
    PUSB_CONFIGURATION_DESCRIPTOR cd;
    PUSB_INTERFACE_DESCRIPTOR id;
    USBD_INTERFACE_LIST_ENTRY list[2];
    PURB sel = NULL;
    ULONG total;
    NTSTATUS st;

    urb = (PURB)ExAllocatePoolWithTag(NonPagedPool, sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST), U32_TAG);
    cd = (PUSB_CONFIGURATION_DESCRIPTOR)ExAllocatePoolWithTag(NonPagedPool, 512, U32_TAG);
    if (urb == NULL || cd == NULL) {
        goto out;
    }
    RtlZeroMemory(cd, 512);
    UsbBuildGetDescriptorRequest(urb, (USHORT)sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST),
                                 USB_CONFIGURATION_DESCRIPTOR_TYPE, 0, 0, cd, NULL, 512, NULL);
    st = u32Submit(x, urb, 10000, NULL, NULL, NULL);
    if (!NT_SUCCESS(st) || !USBD_SUCCESS(urb->UrbHeader.Status)) {
        goto out;
    }
    total = cd->wTotalLength;
    if (total > 512 || total < sizeof(*cd)) {
        goto out;
    }
    id = USBD_ParseConfigurationDescriptorEx(cd, cd, -1, -1, -1, -1, -1);
    if (id == NULL) {
        goto out;
    }
    list[0].InterfaceDescriptor = id;
    list[0].Interface = NULL;
    list[1].InterfaceDescriptor = NULL;
    list[1].Interface = NULL;
    sel = USBD_CreateConfigurationRequestEx(cd, list);
    if (sel == NULL) {
        goto out;
    }
    st = u32Submit(x, sel, 10000, NULL, NULL, NULL);
    if (NT_SUCCESS(st) && USBD_SUCCESS(sel->UrbHeader.Status) &&
        list[0].Interface != NULL && list[0].Interface->NumberOfPipes > 0) {
        x->FirstPipe = list[0].Interface->Pipes[0].PipeHandle;
        x->Configured = 1;
    }
out:
    if (sel != NULL) {
        ExFreePool(sel);
    }
    if (cd != NULL) {
        ExFreePool(cd);
    }
    if (urb != NULL) {
        ExFreePool(urb);
    }
}

/* One case: the URB built from the request, submitted, read back. */
static VOID u32Run(PU32_EXT x, PURB32_IN in, PURB32_OUT out)
{
    struct _URB_CONTROL_TRANSFER_EX *c;
    PUCHAR buf = NULL;
    ULONG alloc, len, n;
    LONG callStatus = 0;

    RtlZeroMemory(out, sizeof(*out));
    out->StructSize = sizeof(struct _URB_CONTROL_TRANSFER_EX);
    out->TimeoutOffset = FIELD_OFFSET(struct _URB_CONTROL_TRANSFER_EX, Timeout);
    out->Configured = x->Configured;
    alloc = sizeof(struct _URB_CONTROL_TRANSFER_EX) + 64;
    c = (struct _URB_CONTROL_TRANSFER_EX *)ExAllocatePoolWithTag(NonPagedPool, alloc, U32_TAG);
    if (in->BufferLength != 0) {
        buf = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, 256, U32_TAG);
    }
    if (c == NULL || (in->BufferLength != 0 && buf == NULL) || in->BufferLength > 256) {
        out->NtStatus = STATUS_INSUFFICIENT_RESOURCES;
        goto done;
    }
    RtlZeroMemory(c, alloc);
    if (buf != NULL) {
        RtlFillMemory(buf, 256, 0xCC);
        RtlCopyMemory(buf, in->OutData, sizeof(in->OutData));
    }
    len = (ULONG)((LONG)sizeof(struct _URB_CONTROL_TRANSFER_EX) + in->LengthDelta);
    c->Hdr.Length = (USHORT)len;
    c->Hdr.Function = (USHORT)in->Function;
    c->TransferFlags = in->TransferFlags;
    if (in->PipeSel == URB32_PIPE_DEFAULT_FLAG) {
        c->TransferFlags |= USBD_DEFAULT_PIPE_TRANSFER;
    } else if (in->PipeSel == URB32_PIPE_FIRST) {
        c->PipeHandle = x->FirstPipe;
    }
    c->TransferBufferLength = in->BufferLength;
    c->TransferBuffer = buf;
    /* For 0x08 this word is _URB_CONTROL_TRANSFER's UrbLink, which must be
     * NULL: left zero. */
    if (in->Function == URB_FUNCTION_CONTROL_TRANSFER_EX) {
        c->Timeout = in->Timeout;
    }
    RtlCopyMemory(c->SetupPacket, in->Setup, 8);
    out->HeaderLength = c->Hdr.Length;
    out->PipeHandleLow = (ULONG)(ULONG_PTR)c->PipeHandle;
    out->NtStatus = u32Submit(x, (PURB)c, in->WaitLimitMs, &callStatus,
                              &out->Microseconds, &out->CancelledByTest);
    out->CallStatus = callStatus;
    out->UsbdStatus = (ULONG)c->Hdr.Status;
    out->Bytes = c->TransferBufferLength;
    if (buf != NULL) {
        n = in->BufferLength < sizeof(out->Data) ? in->BufferLength : sizeof(out->Data);
        RtlCopyMemory(out->Data, buf, n);
    }
done:
    if (buf != NULL) {
        ExFreePool(buf);
    }
    if (c != NULL) {
        ExFreePool(c);
    }
}

static NTSTATUS u32Ioctl(PDEVICE_OBJECT dev, PIRP irp)
{
    PU32_EXT x = (PU32_EXT)dev->DeviceExtension;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS st = STATUS_INVALID_DEVICE_REQUEST;
    ULONG info = 0;
    URB32_IN in;

    if (sp->Parameters.DeviceIoControl.IoControlCode == IOCTL_URB32_RUN) {
        if (sp->Parameters.DeviceIoControl.InputBufferLength < sizeof(URB32_IN) ||
            sp->Parameters.DeviceIoControl.OutputBufferLength < sizeof(URB32_OUT)) {
            st = STATUS_BUFFER_TOO_SMALL;
        } else {
            RtlCopyMemory(&in, irp->AssociatedIrp.SystemBuffer, sizeof(in));
            ExAcquireFastMutex(&x->RunLock);
            u32Run(x, &in, (PURB32_OUT)irp->AssociatedIrp.SystemBuffer);
            ExReleaseFastMutex(&x->RunLock);
            st = STATUS_SUCCESS;
            info = sizeof(URB32_OUT);
        }
    }
    irp->IoStatus.Status = st;
    irp->IoStatus.Information = info;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}

static NTSTATUS u32CreateClose(PDEVICE_OBJECT dev, PIRP irp)
{
    UNREFERENCED_PARAMETER(dev);
    irp->IoStatus.Status = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static NTSTATUS u32Pass(PDEVICE_OBJECT dev, PIRP irp)
{
    PU32_EXT x = (PU32_EXT)dev->DeviceExtension;
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

/* Any IRQL up to DISPATCH_LEVEL for a non-pageable stack; this one is
 * DO_POWER_PAGABLE, so PASSIVE_LEVEL. */
static NTSTATUS u32Power(PDEVICE_OBJECT dev, PIRP irp)
{
    PU32_EXT x = (PU32_EXT)dev->DeviceExtension;
    PoStartNextPowerIrp(irp);
    IoSkipCurrentIrpStackLocation(irp);
    return PoCallDriver(x->Lower, irp);
}

static NTSTATUS u32Pnp(PDEVICE_OBJECT dev, PIRP irp)
{
    PU32_EXT x = (PU32_EXT)dev->DeviceExtension;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS st;

    switch (sp->MinorFunction) {
    case IRP_MN_START_DEVICE:
        /* Sent down and waited for by hand: Windows 2000 has no
         * IoForwardIrpSynchronously. */
        {
            KEVENT ev;
            KeInitializeEvent(&ev, NotificationEvent, FALSE);
            IoCopyCurrentIrpStackLocationToNext(irp);
            IoSetCompletionRoutine(irp, u32Done, &ev, TRUE, TRUE, TRUE);
            if (IoCallDriver(x->Lower, irp) == STATUS_PENDING) {
                KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
            }
            st = irp->IoStatus.Status;
        }
        if (NT_SUCCESS(st)) {
            u32Configure(x);
        }
        irp->IoStatus.Status = st;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        return st;
    case IRP_MN_REMOVE_DEVICE:
        irp->IoStatus.Status = STATUS_SUCCESS;
        IoSkipCurrentIrpStackLocation(irp);
        st = IoCallDriver(x->Lower, irp);
        if (x->LinkMade) {
            IoDeleteSymbolicLink(&x->Link);
        }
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

static NTSTATUS u32AddDevice(PDRIVER_OBJECT drv, PDEVICE_OBJECT pdo)
{
    UNICODE_STRING name;
    PDEVICE_OBJECT dev;
    PU32_EXT x;
    NTSTATUS st;

    RtlInitUnicodeString(&name, URB32_DEVICE_NAME);
    st = IoCreateDevice(drv, sizeof(U32_EXT), &name, FILE_DEVICE_UNKNOWN, 0, FALSE, &dev);
    if (!NT_SUCCESS(st)) {
        return st;
    }
    x = (PU32_EXT)dev->DeviceExtension;
    RtlZeroMemory(x, sizeof(*x));
    x->Self = dev;
    x->Pdo = pdo;
    ExInitializeFastMutex(&x->RunLock);
    RtlInitUnicodeString(&x->Link, URB32_LINK_NAME);
    x->LinkMade = NT_SUCCESS(IoCreateSymbolicLink(&x->Link, &name));
    x->Lower = IoAttachDeviceToDeviceStack(dev, pdo);
    if (x->Lower == NULL) {
        if (x->LinkMade) {
            IoDeleteSymbolicLink(&x->Link);
        }
        IoDeleteDevice(dev);
        return STATUS_NO_SUCH_DEVICE;
    }
    dev->Flags |= DO_BUFFERED_IO | DO_POWER_PAGABLE;
    dev->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}

static VOID u32Unload(PDRIVER_OBJECT drv)
{
    UNREFERENCED_PARAMETER(drv);
}

NTSTATUS DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    ULONG i;
    UNREFERENCED_PARAMETER(path);
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) {
        drv->MajorFunction[i] = u32Pass;
    }
    drv->MajorFunction[IRP_MJ_CREATE] = u32CreateClose;
    drv->MajorFunction[IRP_MJ_CLOSE] = u32CreateClose;
    drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = u32Ioctl;
    drv->MajorFunction[IRP_MJ_PNP] = u32Pnp;
    drv->MajorFunction[IRP_MJ_POWER] = u32Power;
    drv->DriverExtension->AddDevice = u32AddDevice;
    drv->DriverUnload = u32Unload;
    return STATUS_SUCCESS;
}
