/*
 * rdcuusbt.sys and rdcuabst.sys - the test drivers of the usbd.sys rig
 * (tests/guests/winwdm-usbd/README.md). Test code only; nothing of it is
 * shipped.
 *
 * No driver of this repository imports usbd.sys (docs/design/0024, section
 * 1: rdcuxhci.sys, rdcuehci.sys and rdcucm.sys do not), so a guest reading
 * of how rdc-winwdm finds usbd.sys needs a driver that does. This one is a
 * WDM function driver with nothing to drive: it takes a PCI function the
 * rig gives it (QEMU's pci-testdev), passes every request down and, in
 * DriverEntry, calls two routines of usbd.sys:
 *
 *   USBD_ParseConfigurationDescriptorEx  on a configuration descriptor of
 *                                        its own (one interface, class 3),
 *                                        a routine the driver host's own
 *                                        table also gives on NT
 *   USBD_CalculateUsbBandwidth           for an 8-byte full-speed interrupt
 *                                        endpoint, a routine that table
 *                                        does not give
 *
 * so that the host's table alone cannot link it (design record 0024 of
 * rdc-winwdm, sections 3.1 and 5). Built with RDCU_UT_ABSENT it is
 * rdcuabst.sys and imports RdcuAbsent of absent.sys as well, a module no
 * system has, for the log of a dependency not found. Built with RDCU_UT_FOUR
 * it is rdcuusb4.sys and also calls Windows 7's four (design record 0024,
 * section 3.4): USBD_QueryBusTime, USBD_ValidateConfigurationDescriptor
 * (a good descriptor, a short one, an endpoint address twice) and
 * USBD_GetRegistryKeyValue in DriverEntry, over a value it writes under its
 * own service key, and USBD_GetPdoRegistryParameter in AddDevice, over a
 * value it writes under the device's driver key, each answer held to what
 * Windows 7's usbd.sys answers. NT only: the service key it writes is
 * NT's registry path.
 *
 * Each line it writes goes to I/O port 0xE9, QEMU's isa-debugcon, where
 * rdc-winwdm writes its own log; the rig reads them from there. On a
 * machine with no device at that port the writes go nowhere; the driver is
 * for guests only.
 *
 * Built with MSVC 6.0 and the Windows 2000 DDK (build-rdcuusbt.cmd), as
 * this project's Windows 98 drivers are.
 *
 * Every function's IRQL and lock state is stated at the function
 * (AGENTS.md).
 *
 * Copyright (c) 2026 Retro Driver Consortium
 */

#include <wdm.h>
#include <usbdi.h>
#include <usbdlib.h>

#ifdef RDCU_UT_ABSENT
#define UT_NAME "rdcuabst"
DECLSPEC_IMPORT ULONG __cdecl RdcuAbsent(VOID);
#elif defined(RDCU_UT_FOUR)
#define UT_NAME "rdcuusb4"
/* Not declared by the Windows 2000 DDK's usbdlib.h; WDK 7.1's usbd.lib has
 * them as _USBD_ValidateConfigurationDescriptor@20 and
 * _USBD_GetRegistryKeyValue@20 (the latter in no kit header). */
DECLSPEC_IMPORT NTSTATUS USBD_ValidateConfigurationDescriptor(PUSB_CONFIGURATION_DESCRIPTOR ConfigDesc,
    ULONG BufferLength, USHORT Level, PUCHAR *Offset, ULONG Tag);
DECLSPEC_IMPORT NTSTATUS USBD_GetRegistryKeyValue(HANDLE Handle, PWSTR KeyNameString, ULONG KeyNameStringLength,
    PVOID Data, ULONG DataLength);
static WCHAR utProbe[] = L"RdcuProbe";
#else
#define UT_NAME "rdcuusbt"
#endif

/* Not declared by the Windows 2000 DDK's usbdlib.h; its usbd.lib has it as
 * _USBD_CalculateUsbBandwidth@12. */
DECLSPEC_IMPORT ULONG USBD_CalculateUsbBandwidth(ULONG MaxPacketSize, UCHAR EndpointType, BOOLEAN LowSpeed);

typedef struct {
    PDEVICE_OBJECT Lower;
} UT_EXTENSION;

/* A configuration descriptor with one interface (class 3, subclass 1,
 * protocol 1) and one interrupt IN endpoint of 8 bytes. */
static const UCHAR utConfiguration[] = {
    9, 2, 25, 0, 1, 1, 0, 0xA0, 50,
    9, 4, 0, 0, 1, 3, 1, 1, 0,
    7, 5, 0x81, 3, 8, 0, 10
};

#ifdef RDCU_UT_FOUR
/* The same configuration with a second endpoint of address 0x81: Windows 7's
 * usbd.sys answers USBD_STATUS_BAD_ENDPOINT_ADDRESS at the second address,
 * byte 27. */
static const UCHAR utTwice[] = {
    9, 2, 32, 0, 1, 1, 0, 0xA0, 50,
    9, 4, 0, 0, 2, 3, 1, 1, 0,
    7, 5, 0x81, 3, 8, 0, 10,
    7, 5, 0x81, 3, 8, 0, 10
};
#endif

/* Writes text to port 0xE9. Any IRQL; no lock. */
static VOID UtPut(const char *text)
{
    while (*text) WRITE_PORT_UCHAR((PUCHAR)0xE9, (UCHAR)*text++);
}

/* Writes value in hexadecimal, eight digits. Any IRQL; no lock. */
static VOID UtHex(ULONG value)
{
    static const char digits[] = "0123456789abcdef";
    char text[9];
    int i;
    for (i = 7; i >= 0; --i) {
        text[i] = digits[value & 15];
        value >>= 4;
    }
    text[8] = 0;
    UtPut(text);
}

/* One line: the driver's name, what, a value in hexadecimal. Any IRQL; no
 * lock. */
static VOID UtLine(const char *what, ULONG value)
{
    UtPut(UT_NAME ": ");
    UtPut(what);
    UtPut(" ");
    UtHex(value);
    UtPut("\r\n");
}

#ifdef RDCU_UT_FOUR
/* One line PASS or FAIL for what, with value. Any IRQL; no lock. */
static VOID UtCheck(const char *what, int pass, ULONG value)
{
    UtPut(UT_NAME ": ");
    UtPut(what);
    UtPut(pass ? " PASS " : " FAIL ");
    UtHex(value);
    UtPut("\r\n");
}

/* Writes RdcuProbe = value under key. PASSIVE_LEVEL; no lock. */
static NTSTATUS UtSetProbe(HANDLE key, ULONG value)
{
    UNICODE_STRING name;
    RtlInitUnicodeString(&name, utProbe);
    return ZwSetValueKey(key, &name, 0, REG_DWORD, &value, sizeof(value));
}

/* Windows 7's three that need no device. PASSIVE_LEVEL; no lock. */
static VOID UtFour(PUNICODE_STRING path)
{
    ULONG frame = 0x5A5A5A5A, value = 0;
    PUCHAR offset = (PUCHAR)&frame;
    NTSTATUS status;
    OBJECT_ATTRIBUTES attributes;
    HANDLE key;

    status = USBD_QueryBusTime(NULL, &frame);
    UtCheck("QueryBusTime", status == (NTSTATUS)0xC00000BBL && frame == 0x5A5A5A5A, (ULONG)status);
    status = USBD_ValidateConfigurationDescriptor((PUSB_CONFIGURATION_DESCRIPTOR)utConfiguration,
                                                  sizeof(utConfiguration), 3, &offset, 0);
    UtCheck("ValidateConfigurationDescriptor good", status == 0 && offset == NULL, (ULONG)status);
    offset = (PUCHAR)&frame;
    status = USBD_ValidateConfigurationDescriptor((PUSB_CONFIGURATION_DESCRIPTOR)utConfiguration, 8, 3, &offset, 0);
    UtCheck("ValidateConfigurationDescriptor short", status == (NTSTATUS)0xC0003000L && offset == (PUCHAR)&frame,
            (ULONG)status);
    offset = NULL;
    status = USBD_ValidateConfigurationDescriptor((PUSB_CONFIGURATION_DESCRIPTOR)utTwice, sizeof(utTwice), 2,
                                                  &offset, 0);
    UtCheck("ValidateConfigurationDescriptor twice", status == (NTSTATUS)0xC0100009L && offset == utTwice + 27,
            (ULONG)status);
    InitializeObjectAttributes(&attributes, path, OBJ_CASE_INSENSITIVE, NULL, NULL);
    status = ZwOpenKey(&key, KEY_ALL_ACCESS, &attributes);
    if (NT_SUCCESS(status)) {
        status = UtSetProbe(key, 0x12345678);
        if (NT_SUCCESS(status)) {
            status = USBD_GetRegistryKeyValue(key, utProbe, sizeof(utProbe), &value, sizeof(value));
        }
        ZwClose(key);
    }
    UtCheck("GetRegistryKeyValue", status == 0 && value == 0x12345678, (ULONG)status);
}

/* Windows 7's fourth, over the device's driver key. PASSIVE_LEVEL; no lock. */
static VOID UtPdo(PDEVICE_OBJECT pdo)
{
    ULONG value = 0;
    HANDLE key;
    NTSTATUS status = IoOpenDeviceRegistryKey(pdo, PLUGPLAY_REGKEY_DRIVER, KEY_ALL_ACCESS, &key);
    if (NT_SUCCESS(status)) {
        status = UtSetProbe(key, 0x0B0C0D0E);
        ZwClose(key);
    }
    UtLine("driver key written", (ULONG)status);
    status = USBD_GetPdoRegistryParameter(pdo, &value, sizeof(value), utProbe, sizeof(utProbe));
    UtCheck("GetPdoRegistryParameter", status == 0 && value == 0x0B0C0D0E, (ULONG)status);
}
#endif

/* Completion of a request sent down synchronously: the waiter is woken and
 * the request kept. Called at DISPATCH_LEVEL or below; no lock. */
static NTSTATUS UtDone(PDEVICE_OBJECT device, PIRP irp, PVOID context)
{
    UNREFERENCED_PARAMETER(device);
    UNREFERENCED_PARAMETER(irp);
    KeSetEvent((PKEVENT)context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* Sends irp to the lower device and waits for it. PASSIVE_LEVEL; no lock. */
static NTSTATUS UtSendDown(UT_EXTENSION *x, PIRP irp)
{
    KEVENT done;
    NTSTATUS status;
    KeInitializeEvent(&done, NotificationEvent, FALSE);
    IoCopyCurrentIrpStackLocationToNext(irp);
    IoSetCompletionRoutine(irp, UtDone, &done, TRUE, TRUE, TRUE);
    status = IoCallDriver(x->Lower, irp);
    if (status == STATUS_PENDING) {
        KeWaitForSingleObject(&done, Executive, KernelMode, FALSE, NULL);
        status = irp->IoStatus.Status;
    }
    return status;
}

/* IRP_MJ_PNP. PASSIVE_LEVEL; no lock. */
static NTSTATUS UtPnp(PDEVICE_OBJECT device, PIRP irp)
{
    UT_EXTENSION *x = (UT_EXTENSION *)device->DeviceExtension;
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS status;
    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
        status = UtSendDown(x, irp);
        UtLine("START_DEVICE", (ULONG)status);
        irp->IoStatus.Status = status;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        return status;
    case IRP_MN_REMOVE_DEVICE:
        UtLine("REMOVE_DEVICE", 0);
        irp->IoStatus.Status = STATUS_SUCCESS;
        IoSkipCurrentIrpStackLocation(irp);
        status = IoCallDriver(x->Lower, irp);
        IoDetachDevice(x->Lower);
        IoDeleteDevice(device);
        return status;
    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_STOP_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    default:
        break;
    }
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

/* IRP_MJ_POWER: passed down as WDM 1.0 has it. PASSIVE_LEVEL or
 * DISPATCH_LEVEL; no lock. */
static NTSTATUS UtPower(PDEVICE_OBJECT device, PIRP irp)
{
    UT_EXTENSION *x = (UT_EXTENSION *)device->DeviceExtension;
    PoStartNextPowerIrp(irp);
    IoSkipCurrentIrpStackLocation(irp);
    return PoCallDriver(x->Lower, irp);
}

/* Every other major function: passed down. IRQL <= DISPATCH_LEVEL (an
 * internal device control may come at DISPATCH_LEVEL); no lock taken or
 * held. */
static NTSTATUS UtPass(PDEVICE_OBJECT device, PIRP irp)
{
    UT_EXTENSION *x = (UT_EXTENSION *)device->DeviceExtension;
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

/* AddDevice: a function device object above pdo. PASSIVE_LEVEL; no lock. */
static NTSTATUS UtAddDevice(PDRIVER_OBJECT driver, PDEVICE_OBJECT pdo)
{
    PDEVICE_OBJECT device;
    UT_EXTENSION *x;
    NTSTATUS status = IoCreateDevice(driver, sizeof(UT_EXTENSION), NULL, FILE_DEVICE_UNKNOWN, 0, FALSE, &device);
    UtLine("AddDevice", (ULONG)status);
#ifdef RDCU_UT_FOUR
    UtPdo(pdo);
#endif
    if (!NT_SUCCESS(status)) return status;
    x = (UT_EXTENSION *)device->DeviceExtension;
    x->Lower = IoAttachDeviceToDeviceStack(device, pdo);
    if (!x->Lower) {
        IoDeleteDevice(device);
        return STATUS_NO_SUCH_DEVICE;
    }
    device->Flags |= DO_POWER_PAGABLE;
    device->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}

/* Unload: nothing is kept. PASSIVE_LEVEL; no lock. */
static VOID UtUnload(PDRIVER_OBJECT driver)
{
    UNREFERENCED_PARAMETER(driver);
    UtLine("Unload", 0);
}

/* DriverEntry: the two usbd.sys routines called and their answers checked,
 * then the dispatch routines. PASSIVE_LEVEL; no lock. */
NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path)
{
    PUSB_CONFIGURATION_DESCRIPTOR c = (PUSB_CONFIGURATION_DESCRIPTOR)utConfiguration;
    PUSB_INTERFACE_DESCRIPTOR i;
    ULONG bits, m;
#ifndef RDCU_UT_FOUR
    UNREFERENCED_PARAMETER(path);
#endif
    UtLine("DriverEntry", 0);
    i = USBD_ParseConfigurationDescriptorEx(c, c, -1, -1, 3, -1, -1);
    UtLine(i == (PUSB_INTERFACE_DESCRIPTOR)(utConfiguration + 9) ? "ParseConfigurationDescriptorEx PASS" : "ParseConfigurationDescriptorEx FAIL",
           (ULONG)((PUCHAR)i - utConfiguration));
    bits = USBD_CalculateUsbBandwidth(8, USB_ENDPOINT_TYPE_INTERRUPT, FALSE);
    UtLine(bits ? "CalculateUsbBandwidth PASS" : "CalculateUsbBandwidth FAIL", bits);
#ifdef RDCU_UT_ABSENT
    UtLine("RdcuAbsent", RdcuAbsent());
#endif
#ifdef RDCU_UT_FOUR
    UtFour(path);
#endif
    for (m = 0; m <= IRP_MJ_MAXIMUM_FUNCTION; ++m) driver->MajorFunction[m] = UtPass;
    driver->MajorFunction[IRP_MJ_PNP] = UtPnp;
    driver->MajorFunction[IRP_MJ_POWER] = UtPower;
    driver->DriverExtension->AddDevice = UtAddDevice;
    driver->DriverUnload = UtUnload;
    return STATUS_SUCCESS;
}
