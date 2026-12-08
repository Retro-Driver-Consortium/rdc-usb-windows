/*
 * rdcu_usbd_drv.c - this project's usbd.sys as a driver: the pool its
 * routines take, and the entry point (design record 0024, section 6).
 *
 * rdc-winwdm maps the file as a dependency and does not call DriverEntry; it
 * is for NT's own loader, where the file is started as a service.
 */

#include <ntddk.h>
#include "rdcu_usbd.h"

/* The kit's name may be a macro for the tagged form, which NT 3.1 lacks. */
#undef ExAllocatePool
__declspec(dllimport) PVOID NTAPI ExAllocatePool(POOL_TYPE PoolType,
                                                 ULONG NumberOfBytes);

/* wdm.h's, which the NT 4.0 DDK's ntddk.h does not declare; its import
 * comes from the Windows 2000 DDK's ntoskrnl.lib (scripts\build-usbd.ps1). */
#ifndef PLUGPLAY_REGKEY_DRIVER
#define PLUGPLAY_REGKEY_DRIVER 2
#endif
__declspec(dllimport) NTSTATUS NTAPI IoOpenDeviceRegistryKey(
    PDEVICE_OBJECT DeviceObject, ULONG DevInstKeyType,
    ACCESS_MASK DesiredAccess, PHANDLE DevInstRegKey);

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath);

/* IRQL: <= DISPATCH_LEVEL; no lock needed, the caller may hold one. */
void *RdcuUsbdAlloc(RU_U32 bytes)
{
    return ExAllocatePool(NonPagedPool, bytes);
}

/* IRQL: <= DISPATCH_LEVEL; no lock needed, the caller may hold one. */
void RdcuUsbdFree(void *p)
{
    ExFreePool(p);
}

/* IRQL: <= APC_LEVEL; no lock needed. */
void *RdcuUsbdAllocPaged(RU_U32 bytes)
{
    return ExAllocatePool(PagedPool, bytes);
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
RU_U32 RdcuUsbdQueryFull(void *Handle, RU_U16 *Name, void *Buffer,
                         RU_U32 Length, RU_U32 *ResultLength)
{
    UNICODE_STRING name;
    ULONG got = 0;
    NTSTATUS status;

    RtlInitUnicodeString(&name, (PCWSTR)Name);
    status = ZwQueryValueKey((HANDLE)Handle, &name, KeyValueFullInformation,
                             Buffer, Length, &got);
    *ResultLength = got;
    return (RU_U32)status;
}

/* NT 3.1 to 4.0 export no IoOpenDeviceRegistryKey; rdc-winwdm's hosts
 * answer it (design record 0024, section 6). IRQL: PASSIVE_LEVEL; no lock
 * held. */
RU_U32 RdcuUsbdOpenDriverKey(void *Pdo, void **Handle)
{
    HANDLE key = NULL;
    NTSTATUS status = IoOpenDeviceRegistryKey((PDEVICE_OBJECT)Pdo,
                                              PLUGPLAY_REGKEY_DRIVER,
                                              STANDARD_RIGHTS_ALL, &key);
    *Handle = (void *)key;
    return (RU_U32)status;
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
void RdcuUsbdCloseKey(void *Handle)
{
    ZwClose((HANDLE)Handle);
}

/* Nothing to undo. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID RdcuUsbdUnload(PDRIVER_OBJECT DriverObject)
{
    UNREFERENCED_PARAMETER(DriverObject);
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNREFERENCED_PARAMETER(RegistryPath);
    DriverObject->DriverUnload = RdcuUsbdUnload;
    return STATUS_SUCCESS;
}
