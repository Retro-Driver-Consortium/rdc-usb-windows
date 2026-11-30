/*
 * rdcu_hlpr_entry.c - rdcuhlpr.sys, the x86 helper.
 *
 * Arrived from xHCI98 3.6.0.0 (https://github.com/yeokm1/xhci98), src/hlpr/hlpr_entry.c, with
 * the names of design record 0001, section 6, the class GUID below and the
 * include paths changed; see docs/legal-provenance.md and
 * src/wdm/hlpr/README.md.
 *
 * The one x86 rdcuxhci.sys also loads on Windows 98 and ME, so it may
 * import no routine those kernels lack: not IoConnectInterruptEx and
 * IoDisconnectInterruptEx, which Vista introduced, and not
 * ExSetTimerResolution or MmGetSystemRoutineAddress, which Windows 98's
 * kernel does not export. This driver, installed by the 32-bit Windows 2000
 * to 10 install paths of rdcuxhci.inf alone, finds them and hands
 * their addresses to rdcuxhci.sys through one internal device control on a
 * named device object (xhci_hlpr.h, channel version 2):
 *
 *   - the timer service, Windows 2000 and later: ExSetTimerResolution,
 *     imported statically - the value the loader wrote into this image's
 *     import address table from the running kernel's exports;
 *   - the MSI service, Vista and later: the IoConnectInterruptEx pair,
 *     asked of MmGetSystemRoutineAddress (the documented way to find a
 *     routine that may be absent), so the image still loads on 2000 and XP;
 *   - the routine service, channel minor 1: MmGetSystemRoutineAddress
 *     itself, imported statically, for a caller whose own x86 image loads
 *     on Windows 98 and ME too and so cannot import it: rdcuxhci.sys's
 *     look for ZwCreateKey (HcdMsgNtFindRoutine) and the connection
 *     manager's x86 image, which finds its NT-only routines through it.
 *
 * The routine service runs in this image, which stays loaded. It answers
 * ZwOpenKey and ZwClose from the imports and forwards other names to
 * MmGetSystemRoutineAddress. The timer and MSI addresses are the kernel's.
 *
 * It creates one device object, \Device\RdcuHelper, secured to the system
 * alone (IoCreateDeviceSecure, SDDL_DEVOBJ_SYS_ALL), answers a kernel-mode
 * create with no trailing name, a close and a cleanup, and the query; it
 * never pends an IRP, allocates no pool, touches no hardware and starts
 * nothing. It has no Unload routine, so it cannot be unloaded.
 *
 * Built with WDK 7.1 for x86, Windows XP target (setenv x86 WXP) at
 * subsystem 5.00, by scripts\build-wdm.ps1; the qemu flavour alone reads
 * RdcUsbQemuHlprInject from its service key's Parameters, to make the
 * channel's failures happen on an emulator.
 *
 * IRQL: DriverEntry and every dispatch routine at PASSIVE_LEVEL.
 */

#include <ntddk.h>
#include <wdmsec.h>
#include "xhci_hlpr.h"
#include "rdcu_version.h"
#include "rdcuplat.h"
#include "rdcuplatp.h"

#if defined(XHCI_FLAVOUR_QEMU)
#define XHCIHLPR_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_QEMU"
#elif defined(XHCI_FLAVOUR_RELEASE)
#define XHCIHLPR_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_RELEASE"
#else
#error "no build flavour was defined. src/hlpr/sources derives XHCI_FLAVOUR_RELEASE or _QEMU from BUILD_ALT_DIR (the debug flavour was retired with task 45.45); build through scripts\build-driver.cmd."
#endif

static volatile const char XhcihlprFlavourMarker[] = XHCIHLPR_FLAVOUR_NAME;
static volatile const char XhcihlprVersionString[] = "rdcuhlpr " XHCI_VER_STR;

/* The device's class for IoCreateDeviceSecure, this project's own, new with
 * the device's name, \Device\RdcuHelper, as xHCI98's was new with its own:
 * {58F40CAC-3CF6-438B-A844-8A8C3ABDE429}. It is not xHCI98's GUID, so a
 * class-key override left by an uninstalled xHCI98 never applies to this
 * device (design record 0001, section 6). */
static const GUID XhcihlprClassGuid = {
    0x58F40CAC, 0x3CF6, 0x438B,
    { 0xA8, 0x44, 0x8A, 0x8C, 0x3A, 0xBD, 0xE4, 0x29 }
};

/* The qemu flavour's injection (RdcUsbQemuHlprInject), which makes the load
 * or the answer fail in each of the ways the HCD must survive; 0 in every
 * other flavour. */
static ULONG XhcihlprInject;

/* The services, decided once at DriverEntry and answered the same way to
 * every query, so every controller's FDO is told the same. */
static PVOID XhcihlprConnectEx;
static PVOID XhcihlprDisconnectEx;
static PVOID XhcihlprSetTimer;
static PVOID XhcihlprFindRoutine;

/* Registry entry points are available through the loader even when a
 * kernel's optional routine lookup does not answer them. IRQL:
 * PASSIVE_LEVEL; no lock held. Keep all other names on the kernel lookup. */
static ULONG xhcihlprNameIs(PUNICODE_STRING name, PCWSTR wanted)
{
    ULONG i;

    for (i = 0; i < name->Length / sizeof(WCHAR); i++) {
        if (wanted[i] == 0 || name->Buffer[i] != wanted[i]) {
            return 0;
        }
    }
    return wanted[i] == 0 && (name->Length % sizeof(WCHAR)) == 0;
}

/* IRQL: PASSIVE_LEVEL; no lock held. The helper stays loaded. */
static PVOID NTAPI xhcihlprFindRoutine(PUNICODE_STRING name)
{
    if (xhcihlprNameIs(name, L"ZwOpenKey")) {
        return (PVOID)ZwOpenKey;
    }
    if (xhcihlprNameIs(name, L"ZwClose")) {
        return (PVOID)ZwClose;
    }
    return MmGetSystemRoutineAddress(name);
}

DRIVER_INITIALIZE DriverEntry;
__drv_dispatchType(IRP_MJ_CREATE) DRIVER_DISPATCH xhcihlprCreate;
__drv_dispatchType(IRP_MJ_CLOSE) DRIVER_DISPATCH xhcihlprClose;
__drv_dispatchType(IRP_MJ_INTERNAL_DEVICE_CONTROL) DRIVER_DISPATCH
    xhcihlprInternal;

/* Completes the IRP with the status and information given. Called by the
 * dispatch routines below. IRQL: PASSIVE_LEVEL; no lock held (the helper
 * has none). */
static NTSTATUS xhcihlprComplete(PIRP Irp, NTSTATUS status,
                                ULONG_PTR information)
{
    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = information;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return status;
}

/* A kernel-mode open of the device itself, nothing else: the security
 * descriptor (the system alone) is the first line, this the second. The
 * HCD's open is a kernel-mode create, which the access check does not
 * stop; anything else meets the descriptor first. IRP_MJ_CREATE.
 * IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS xhcihlprCreate(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack;

    UNREFERENCED_PARAMETER(DeviceObject);
    stack = IoGetCurrentIrpStackLocation(Irp);
    if (Irp->RequestorMode != KernelMode) {
        return xhcihlprComplete(Irp, STATUS_ACCESS_DENIED, 0);
    }
    if (stack->FileObject != NULL && stack->FileObject->FileName.Length != 0) {
        return xhcihlprComplete(Irp, STATUS_OBJECT_NAME_INVALID, 0);
    }
    return xhcihlprComplete(Irp, STATUS_SUCCESS, 0);
}

/* IRP_MJ_CLOSE and IRP_MJ_CLEANUP, both answered at once. IRQL:
 * PASSIVE_LEVEL; no lock held. */
NTSTATUS xhcihlprClose(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    return xhcihlprComplete(Irp, STATUS_SUCCESS, 0);
}

/* The query (xhci_hlpr.h, channel version 2), completed at once: the
 * validation and the fill are xhci_hlpr.c's XhciHlprAnswer, which reads
 * nothing of the block until its length is known to cover it.
 * IRP_MJ_INTERNAL_DEVICE_CONTROL, sent by rdcuxhci.sys's look at
 * PASSIVE_LEVEL. IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS xhcihlprInternal(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PIO_STACK_LOCATION stack;
    ULONG answer;
    ULONG information;
    NTSTATUS status;

    UNREFERENCED_PARAMETER(DeviceObject);
    stack = IoGetCurrentIrpStackLocation(Irp);
    if (stack->Parameters.DeviceIoControl.IoControlCode !=
            XHCI_HLPR_IOCTL_QUERY_V2 ||
        XhcihlprInject == 2) {
        return xhcihlprComplete(Irp, STATUS_INVALID_DEVICE_REQUEST, 0);
    }
    information = 0;
    answer = XhciHlprAnswer(
        stack->Parameters.DeviceIoControl.Type3InputBuffer,
        stack->Parameters.DeviceIoControl.InputBufferLength,
        stack->Parameters.DeviceIoControl.OutputBufferLength,
        XhcihlprConnectEx, XhcihlprDisconnectEx, XhcihlprSetTimer,
        XhcihlprFindRoutine != NULL ? (PVOID)xhcihlprFindRoutine : NULL,
        XhciHlprPackVersion(XHCI_VER_STR),
        (XhcihlprInject >= XHCI_HLPR_INJ_MAJOR) ? XhcihlprInject
                                                : XHCI_HLPR_INJ_NONE,
        &information);
    switch (answer) {
    case XHCI_HLPR_ANS_OK:
        status = STATUS_SUCCESS;
        break;
    case XHCI_HLPR_ANS_TOO_SMALL:
        status = STATUS_BUFFER_TOO_SMALL;
        break;
    case XHCI_HLPR_ANS_REVISION:
        status = STATUS_REVISION_MISMATCH;
        break;
    default:
        status = STATUS_INVALID_PARAMETER;
        break;
    }
    return xhcihlprComplete(Irp, status, information);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* A REG_DWORD of exactly four bytes, or a refusal: the value's type is
 * checked before anything is copied. RtlQueryRegistryValues's query
 * routine, called within xhcihlprReadInject's query. IRQL: PASSIVE_LEVEL;
 * no lock held. */
static NTSTATUS NTAPI xhcihlprTakeDword(PWSTR ValueName, ULONG ValueType,
                                       PVOID ValueData, ULONG ValueLength,
                                       PVOID Context, PVOID EntryContext)
{
    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(Context);
    if (ValueType != REG_DWORD || ValueLength != sizeof(ULONG) ||
        ValueData == NULL) {
        return STATUS_OBJECT_TYPE_MISMATCH;
    }
    *(PULONG)EntryContext = *(PULONG)ValueData;
    return STATUS_SUCCESS;
}

/* RdcUsbQemuHlprInject from the service key's Parameters subkey; 0 when
 * absent, of the wrong type, or outside 1 to XHCI_HLPR_INJ_LAST. Called by
 * DriverEntry. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID xhcihlprReadInject(PUNICODE_STRING RegistryPath)
{
    RTL_QUERY_REGISTRY_TABLE table[3];
    WCHAR path[256];
    ULONG value;
    ULONG i;
    ULONG n;

    XhcihlprInject = 0;
    n = RegistryPath->Length / sizeof(WCHAR);
    if (RegistryPath->Buffer == NULL || n >= 256) {
        return;
    }
    for (i = 0; i < n; i++) {
        path[i] = RegistryPath->Buffer[i];
    }
    path[n] = 0;
    for (i = 0; i < sizeof(table); i++) {
        ((PUCHAR)table)[i] = 0;
    }
    value = 0;
    table[0].Flags = RTL_QUERY_REGISTRY_SUBKEY;
    table[0].Name = L"Parameters";
    table[1].QueryRoutine = xhcihlprTakeDword;
    table[1].Flags = RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
    table[1].Name = L"RdcUsbQemuHlprInject";
    table[1].EntryContext = &value;
    if (NT_SUCCESS(RtlQueryRegistryValues(RTL_REGISTRY_ABSOLUTE, path, table,
                                          NULL, NULL)) &&
        value >= 1 && value <= XHCI_HLPR_INJ_LAST) {
        XhcihlprInject = value;
    }
}
#endif

/* The helper's load, at boot (a boot-start service): the services decided,
 * the device created, the dispatch routines set. IRQL: PASSIVE_LEVEL, in
 * the system thread that loads drivers; no lock held. */
NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNICODE_STRING name;
    PDEVICE_OBJECT device;
    PVOID connect;
    PVOID disconnect;
    NTSTATUS status;

    /* The platform's facts first, with no path too (0 and 0; design record
       0025, section 9.2). */
    RDCU_PLAT_INIT_PATH(RegistryPath);
    /* Read once, so the linker keeps both strings in the image. */
    if (XhcihlprFlavourMarker[0] == 0 || XhcihlprVersionString[0] == 0) {
        return STATUS_UNSUCCESSFUL;
    }
    /* The helper loads on the NT kernel alone, 2000 to 10 x86 (the INF
       installs it on no other system). An answer that is not surely NT,
       or none read, is refused. */
    if (!RdcuPlatIsNt()) {
        return STATUS_NOT_SUPPORTED;
    }
#if defined(XHCI_FLAVOUR_QEMU)
    xhcihlprReadInject(RegistryPath);
    if (XhcihlprInject == 1) {
        return STATUS_UNSUCCESSFUL;
    }
#endif

    /* Step 2, the MSI service, Vista and later: the pair kept only when
       both are found and differ. Asked of the lookup on every NT kernel,
       so the pair's absence below Vista is the lookup's own answer, not a
       version test. */
    RtlInitUnicodeString(&name, L"IoConnectInterruptEx");
    connect = MmGetSystemRoutineAddress(&name);
    RtlInitUnicodeString(&name, L"IoDisconnectInterruptEx");
    disconnect = MmGetSystemRoutineAddress(&name);
    if (connect != NULL && disconnect != NULL && connect != disconnect) {
        XhcihlprConnectEx = connect;
        XhcihlprDisconnectEx = disconnect;
    }
    /* Step 3, the timer service, Windows 2000 and later: the address the
     * loader resolved from the running kernel; this image never calls it. */
    XhcihlprSetTimer = (PVOID)ExSetTimerResolution;
    /* Step 4, the routine service (minor 1), Windows 2000 and later: the
     * loader's address of the lookup routine this image already imports. */
    XhcihlprFindRoutine = (PVOID)MmGetSystemRoutineAddress;

    RtlInitUnicodeString(&name, XHCI_HLPR_DEVICE_NAME);
    status = IoCreateDeviceSecure(DriverObject, 0, &name, FILE_DEVICE_UNKNOWN,
                                  FILE_DEVICE_SECURE_OPEN, FALSE,
                                  &SDDL_DEVOBJ_SYS_ALL, &XhcihlprClassGuid,
                                  &device);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    DriverObject->MajorFunction[IRP_MJ_CREATE] = xhcihlprCreate;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = xhcihlprClose;
    DriverObject->MajorFunction[IRP_MJ_CLEANUP] = xhcihlprClose;
    DriverObject->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL] =
        xhcihlprInternal;
    /* No DriverUnload: the helper stays for the life of the boot. The
     * routines it hands out are the kernel's and need no helper, but a
     * helper that stays makes "the helper answered once" mean "its device
     * is there for the next query" on the same FDO. */
    device->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}
