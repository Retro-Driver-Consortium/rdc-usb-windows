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
