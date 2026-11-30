/*
 * urb32f.c - a test-only WDM lower filter (tests/guests/urb32/README.md):
 * installed as a class lower filter of the USB and HIDClass setup classes,
 * it sits between a USB device's function driver and the device's PDO and
 * watches the URBs going down. For every URB_FUNCTION_CONTROL_TRANSFER_EX
 * (0x32) it writes one line to I/O port 0xE9 (QEMU's isa-debugcon) when
 * the URB completes: the device's first hardware id, the driver directly
 * above the filter, the SETUP packet, Timeout, TransferFlags, the header's
 * Length, whether the pipe handle is NULL, the IRP's and the URB's status,
 * the bytes and the time from the call to the completion. Every IRP passes
 * through unchanged. Test scaffolding: no part of any driver this
 * repository ships; it runs only in a QEMU guest, where port 0xE9 is the
 * debug console.
 *
 * IRQL: the dispatch routines run at the IRQL their callers use (internal
 * device control at or below DISPATCH_LEVEL); the completion routine at or
 * below DISPATCH_LEVEL; AddDevice at PASSIVE_LEVEL. No lock is held.
 */

#include <wdm.h>
#include <usb.h>
#include <usbioctl.h>

#define F_TAG 'F23U'

typedef struct _F_EXT {
    PDEVICE_OBJECT Lower;
    PDEVICE_OBJECT Pdo;
    char HwId[48];
} F_EXT, *PF_EXT;

typedef struct _F_CTX {
    PF_EXT X;
    PURB Urb;
    LARGE_INTEGER T0;
    char Above[32];
    UCHAR Setup[8];
    ULONG Timeout;
    ULONG Flags;
    ULONG Length;
    ULONG BufLen;
    ULONG PipeNull;
} F_CTX, *PF_CTX;

DRIVER_INITIALIZE DriverEntry;
static DRIVER_ADD_DEVICE fAddDevice;
static DRIVER_UNLOAD fUnload;
static DRIVER_DISPATCH fPass;
static DRIVER_DISPATCH fPnp;
static DRIVER_DISPATCH fPower;
static DRIVER_DISPATCH fInternal;
static IO_COMPLETION_ROUTINE fDone;

static void fOut(const char *s)
{
    while (*s) {
        WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)0xE9, (UCHAR)*s);
        s++;
    }
}

static char *fHex(char *p, ULONG v, int digits)
{
    static const char h[] = "0123456789ABCDEF";
    int i;
    for (i = digits - 1; i >= 0; i--) {
        *p++ = h[(v >> (i * 4)) & 0xF];
    }
    return p;
}

static char *fStr(char *p, const char *s)
{
    while (*s) {
        *p++ = *s++;
    }
    return p;
}

static char *fDec(char *p, ULONG v)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v != 0);
    while (n > 0) {
        *p++ = t[--n];
    }
    return p;
}

/* Up to DISPATCH_LEVEL. */
static NTSTATUS fDone(PDEVICE_OBJECT dev, PIRP irp, PVOID c)
{
    PF_CTX ctx = (PF_CTX)c;
    LARGE_INTEGER t1, freq;
    char line[256];
    char *p = line;
    ULONG i, us;

    UNREFERENCED_PARAMETER(dev);
    t1 = KeQueryPerformanceCounter(&freq);
    us = (ULONG)(((t1.QuadPart - ctx->T0.QuadPart) * 1000000LL) / freq.QuadPart);
    p = fStr(p, "urb32f: 0x32 dev=");
    p = fStr(p, ctx->X->HwId);
    p = fStr(p, " above=");
    p = fStr(p, ctx->Above);
    p = fStr(p, " setup=");
    for (i = 0; i < 8; i++) {
        p = fHex(p, ctx->Setup[i], 2);
    }
    p = fStr(p, " to=");
    p = fDec(p, ctx->Timeout);
    p = fStr(p, " flags=");
    p = fHex(p, ctx->Flags, 8);
    p = fStr(p, " len=");
    p = fDec(p, ctx->Length);
    p = fStr(p, " buf=");
    p = fDec(p, ctx->BufLen);
    p = fStr(p, ctx->PipeNull ? " pipe=null" : " pipe=set");
    p = fStr(p, " nt=");
    p = fHex(p, (ULONG)irp->IoStatus.Status, 8);
    p = fStr(p, " usbd=");
    p = fHex(p, (ULONG)ctx->Urb->UrbHeader.Status, 8);
    p = fStr(p, " bytes=");
    p = fDec(p, ctx->Urb->UrbControlTransferEx.TransferBufferLength);
    p = fStr(p, " us=");
    p = fDec(p, us);
    p = fStr(p, "\n");
    *p = 0;
    fOut(line);
    ExFreePoolWithTag(ctx, F_TAG);
    if (irp->PendingReturned) {
        IoMarkIrpPending(irp);
    }
    return STATUS_CONTINUE_COMPLETION;
}

static NTSTATUS fInternal(PDEVICE_OBJECT dev, PIRP irp)
{
    PF_EXT x = (PF_EXT)dev->DeviceExtension;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    PURB urb;
    PF_CTX ctx;
    PDEVICE_OBJECT above;
    PUNICODE_STRING n;
    ULONG i, k;

    if (sp->Parameters.DeviceIoControl.IoControlCode == IOCTL_INTERNAL_USB_SUBMIT_URB) {
        urb = (PURB)sp->Parameters.Others.Argument1;
        if (urb != NULL && urb->UrbHeader.Function == URB_FUNCTION_CONTROL_TRANSFER_EX) {
            ctx = (PF_CTX)ExAllocatePoolWithTag(NonPagedPool, sizeof(F_CTX), F_TAG);
            if (ctx != NULL) {
                RtlZeroMemory(ctx, sizeof(*ctx));
                ctx->X = x;
                ctx->Urb = urb;
                for (i = 0; i < 8; i++) {
                    ctx->Setup[i] = urb->UrbControlTransferEx.SetupPacket[i];
                }
                ctx->Timeout = urb->UrbControlTransferEx.Timeout;
                ctx->Flags = urb->UrbControlTransferEx.TransferFlags;
                ctx->Length = urb->UrbHeader.Length;
                ctx->BufLen = urb->UrbControlTransferEx.TransferBufferLength;
                ctx->PipeNull = urb->UrbControlTransferEx.PipeHandle == NULL;
                /* The driver directly above this filter: the caller. */
                above = dev->AttachedDevice;
                k = 0;
                if (above != NULL && above->DriverObject != NULL) {
                    n = &above->DriverObject->DriverName;
                    for (i = 0; i < n->Length / sizeof(WCHAR) && k < sizeof(ctx->Above) - 1; i++) {
                        ctx->Above[k++] = (char)n->Buffer[i];
                    }
                }
                ctx->Above[k] = 0;
                IoCopyCurrentIrpStackLocationToNext(irp);
                IoSetCompletionRoutine(irp, fDone, ctx, TRUE, TRUE, TRUE);
                ctx->T0 = KeQueryPerformanceCounter(NULL);
                return IoCallDriver(x->Lower, irp);
            }
        }
    }
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

static NTSTATUS fPass(PDEVICE_OBJECT dev, PIRP irp)
{
    PF_EXT x = (PF_EXT)dev->DeviceExtension;
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

static NTSTATUS fPower(PDEVICE_OBJECT dev, PIRP irp)
{
    PF_EXT x = (PF_EXT)dev->DeviceExtension;
    PoStartNextPowerIrp(irp);
    IoSkipCurrentIrpStackLocation(irp);
    return PoCallDriver(x->Lower, irp);
}

static NTSTATUS fPnp(PDEVICE_OBJECT dev, PIRP irp)
{
    PF_EXT x = (PF_EXT)dev->DeviceExtension;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS st;

    if (sp->MinorFunction == IRP_MN_REMOVE_DEVICE) {
        IoSkipCurrentIrpStackLocation(irp);
        st = IoCallDriver(x->Lower, irp);
        IoDetachDevice(x->Lower);
        IoDeleteDevice(dev);
        return st;
    }
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

static NTSTATUS fAddDevice(PDRIVER_OBJECT drv, PDEVICE_OBJECT pdo)
{
    PDEVICE_OBJECT dev;
    PF_EXT x;
    NTSTATUS st;
    WCHAR id[64];
    ULONG got = 0, i;

    st = IoCreateDevice(drv, sizeof(F_EXT), NULL, FILE_DEVICE_UNKNOWN, FILE_AUTOGENERATED_DEVICE_NAME,
                        FALSE, &dev);
    if (!NT_SUCCESS(st)) {
        return st;
    }
    x = (PF_EXT)dev->DeviceExtension;
    RtlZeroMemory(x, sizeof(*x));
    x->Pdo = pdo;
    RtlZeroMemory(id, sizeof(id));
    if (NT_SUCCESS(IoGetDeviceProperty(pdo, DevicePropertyHardwareID, sizeof(id) - sizeof(WCHAR), id, &got))) {
        for (i = 0; i < sizeof(x->HwId) - 1 && id[i] != 0; i++) {
            x->HwId[i] = (char)id[i];
        }
    } else {
        x->HwId[0] = '?';
    }
    x->Lower = IoAttachDeviceToDeviceStack(dev, pdo);
    if (x->Lower == NULL) {
        IoDeleteDevice(dev);
        return STATUS_NO_SUCH_DEVICE;
    }
    dev->Flags |= x->Lower->Flags & (DO_BUFFERED_IO | DO_DIRECT_IO | DO_POWER_PAGABLE);
    dev->DeviceType = x->Lower->DeviceType;
    dev->Characteristics = x->Lower->Characteristics;
    dev->Flags &= ~DO_DEVICE_INITIALIZING;
    fOut("urb32f: attached dev=");
    fOut(x->HwId);
    fOut("\n");
    return STATUS_SUCCESS;
}

static VOID fUnload(PDRIVER_OBJECT drv)
{
    UNREFERENCED_PARAMETER(drv);
}

NTSTATUS DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    ULONG i;
    UNREFERENCED_PARAMETER(path);
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) {
        drv->MajorFunction[i] = fPass;
    }
    drv->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL] = fInternal;
    drv->MajorFunction[IRP_MJ_PNP] = fPnp;
    drv->MajorFunction[IRP_MJ_POWER] = fPower;
    drv->DriverExtension->AddDevice = fAddDevice;
    drv->DriverUnload = fUnload;
    return STATUS_SUCCESS;
}
