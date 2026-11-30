/*
 * ldtest.sys: a minimal legacy kernel driver for Windows NT 3.1 to 4.0, test
 * code only, not a driver of this project. It is built with MSVC 6.0 against
 * the NT 4.0 DDK's headers and libraries, to read whether such a build loads
 * on NT 3.1 (docs/testing/nt31-msvc6-nt4ddk-load.md).
 *
 * It creates \Device\LdTest and \DosDevices\LdTest, completes create and
 * close, and answers one buffered IOCTL with a fixed value.
 *
 * What NT 3.1 does not export, and how it is kept out of the imports:
 * - The NT 4.0 DDK's ntddk.h turns IoCompleteRequest into a macro for the
 *   fastcall IofCompleteRequest, which NT 3.1's ntoskrnl.exe does not export
 *   (docs/gap-analysis/calls.csv). The macro is undone below and the stdcall
 *   IoCompleteRequest, which NT 3.1 exports and the DDK's ntoskrnl.lib still
 *   names, is declared instead.
 * - No structured exception handling (__try), so the compiler emits no call
 *   to _except_handler3, which NT 3.1 to 4.0 do not export.
 * - No call that the DDK turns into a Kf name of hal.dll (KeRaiseIrql,
 *   KeLowerIrql, KeAcquireSpinLock): NT 3.1's hal.dll has none of them.
 */

#include <ntddk.h>

#undef IoCompleteRequest
NTKERNELAPI VOID NTAPI IoCompleteRequest(IN PIRP Irp, IN CCHAR PriorityBoost);

#define LDTEST_DEVICE_TYPE  0x8000
#define IOCTL_LDTEST_GET    CTL_CODE(LDTEST_DEVICE_TYPE, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define LDTEST_VALUE        0x4C445431UL    /* "LDT1" */

static WCHAR DeviceNameText[] = L"\\Device\\LdTest";
static WCHAR LinkNameText[] = L"\\DosDevices\\LdTest";

NTSTATUS DriverEntry(IN PDRIVER_OBJECT DriverObject, IN PUNICODE_STRING RegistryPath);

/*
 * IRQL: PASSIVE_LEVEL, in the context of the caller of CreateFile or
 * CloseHandle. No lock is held.
 */
static NTSTATUS LdTestCreateClose(IN PDEVICE_OBJECT DeviceObject, IN PIRP Irp)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

/*
 * IRQL: PASSIVE_LEVEL, in the context of the caller of DeviceIoControl.
 * No lock is held.
 */
static NTSTATUS LdTestDeviceControl(IN PDEVICE_OBJECT DeviceObject, IN PIRP Irp)
{
    PIO_STACK_LOCATION stack;
    NTSTATUS status;
    ULONG info;

    UNREFERENCED_PARAMETER(DeviceObject);
    stack = IoGetCurrentIrpStackLocation(Irp);
    info = 0;
    if (stack->Parameters.DeviceIoControl.IoControlCode != IOCTL_LDTEST_GET) {
        status = STATUS_INVALID_DEVICE_REQUEST;
    } else if (stack->Parameters.DeviceIoControl.OutputBufferLength < sizeof(ULONG)) {
        status = STATUS_BUFFER_TOO_SMALL;
    } else {
        *(PULONG)Irp->AssociatedIrp.SystemBuffer = LDTEST_VALUE;
        info = sizeof(ULONG);
        status = STATUS_SUCCESS;
    }
    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = info;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return status;
}

/*
 * IRQL: PASSIVE_LEVEL, in the system process, when the service is stopped.
 * No lock is held.
 */
static VOID LdTestUnload(IN PDRIVER_OBJECT DriverObject)
{
    UNICODE_STRING link;

    DbgPrint("LDTEST: DriverUnload\n");
    RtlInitUnicodeString(&link, LinkNameText);
    IoDeleteSymbolicLink(&link);
    if (DriverObject->DeviceObject != NULL) {
        IoDeleteDevice(DriverObject->DeviceObject);
    }
}

/*
 * IRQL: PASSIVE_LEVEL, in the system process, when the service is started.
 * No lock is held.
 */
NTSTATUS DriverEntry(IN PDRIVER_OBJECT DriverObject, IN PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING name;
    UNICODE_STRING link;
    PDEVICE_OBJECT device;
    NTSTATUS status;

    UNREFERENCED_PARAMETER(RegistryPath);
    DbgPrint("LDTEST: DriverEntry\n");

    RtlInitUnicodeString(&name, DeviceNameText);
    status = IoCreateDevice(DriverObject, 0, &name, LDTEST_DEVICE_TYPE, 0, FALSE, &device);
    if (!NT_SUCCESS(status)) {
        DbgPrint("LDTEST: IoCreateDevice %08lx\n", status);
        return status;
    }
    device->Flags |= DO_BUFFERED_IO;

    RtlInitUnicodeString(&link, LinkNameText);
    status = IoCreateSymbolicLink(&link, &name);
    if (!NT_SUCCESS(status)) {
        DbgPrint("LDTEST: IoCreateSymbolicLink %08lx\n", status);
        IoDeleteDevice(device);
        return status;
    }

    DriverObject->MajorFunction[IRP_MJ_CREATE] = LdTestCreateClose;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = LdTestCreateClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = LdTestDeviceControl;
    DriverObject->DriverUnload = LdTestUnload;
    return STATUS_SUCCESS;
}
