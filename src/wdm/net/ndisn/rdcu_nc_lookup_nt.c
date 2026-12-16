/*
 * Native NT table discovery (record 0267 section 4.1).
 * Named open and file-object hold adapted from rdc-winwdm
 * src/ndis/wkntrnt.c (905ac1928). The internal IRP follows netCmIfAsk
 * in this repository's src/wdm/net/rdcu_net_cmif.c.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <ntddk.h>
#include "rdcu_nc_lookup.h"

/* Preserve the NT 3.1 entry points when compiling with a later DDK. */
#undef IoCallDriver
#undef ObDereferenceObject
#undef KeAcquireSpinLock
#undef KeReleaseSpinLock
#undef KeQueryTickCount
#undef RtlZeroMemory
#undef ExAllocatePool
NTKERNELAPI NTSTATUS NTAPI IoCallDriver(PDEVICE_OBJECT device, PIRP irp);
NTKERNELAPI VOID NTAPI ObDereferenceObject(PVOID object);
DECLSPEC_IMPORT VOID NTAPI KeAcquireSpinLock(PKSPIN_LOCK lock, PKIRQL oldIrql);
DECLSPEC_IMPORT VOID NTAPI KeReleaseSpinLock(PKSPIN_LOCK lock, KIRQL oldIrql);
NTKERNELAPI VOID NTAPI KeQueryTickCount(PLARGE_INTEGER ticks);
NTKERNELAPI VOID NTAPI RtlZeroMemory(PVOID memory, SIZE_T bytes);

enum {
    LkServiceIdle,
    LkServiceOpening,
    LkServiceDone,
    LkServiceClosing
};

struct _RDCU_LK {
    KSPIN_LOCK Lock;
    KIRQL OldIrql;
    WORK_QUEUE_ITEM Work;
    KTIMER Timer;
    KDPC Dpc;
    KEVENT Stopped;
    ULONG Ordinal;
    ULONG WaitMs;
    ULONG SearchStart;
    BOOLEAN Stopping;
    BOOLEAN Idle;
    BOOLEAN Abandoned;
    /* Initialize's wait: the work runs on the critical queue meanwhile. */
    BOOLEAN Critical;

    /* The worker alone owns the reference and invokes the table. The
     * lock publishes the snapshot and protects the service request. */
    PFILE_OBJECT File;
    XHCI_CM_NET_INTERFACE Table;
    BOOLEAN Ready;
    BOOLEAN Gone;
    BOOLEAN Borrowed;
    BOOLEAN ServiceOpened;
    UCHAR Service;
    LONG Result;
#if defined(XHCI_FLAVOUR_QEMU)
    LONG LastOpen;
#endif
    XHCI_CM_NET_CALLBACKS Callbacks;
    XHCI_CM_NET_CONFIG Config;
    PVOID Client;
};

/* <= DISPATCH_LEVEL. Caller does not hold the lookup lock. */
static void lkLock(RDCU_LK *lk)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&lk->Lock, &oldIrql);
    lk->OldIrql = oldIrql;
}

/* DISPATCH_LEVEL. Caller holds the lookup lock. */
static void lkUnlock(RDCU_LK *lk)
{
    KeReleaseSpinLock(&lk->Lock, lk->OldIrql);
}

/* Any IRQL. Takes no lock. */
static ULONG lkNowMs(void)
{
    LARGE_INTEGER ticks;
    LARGE_INTEGER time;

    KeQueryTickCount(&ticks);
    time = RtlExtendedIntegerMultiply(ticks, KeQueryTimeIncrement());
    time = RtlExtendedLargeIntegerDivide(time, 10000, NULL);
    return time.LowPart;
}

/* <= DISPATCH_LEVEL. Caller holds no lookup lock. */
static NTSTATUS NTAPI lkIrpDone(PDEVICE_OBJECT device, PIRP irp, PVOID context)
{
    (void)device;
    (void)irp;
    KeSetEvent((PKEVENT)context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* PASSIVE_LEVEL. Caller holds no lock. */
static NTSTATUS lkAsk(PDEVICE_OBJECT device, PFILE_OBJECT file,
                      XHCI_CM_NET_INTERFACE *table)
{
    PIRP irp;
    PIO_STACK_LOCATION next;
    KEVENT done;
    NTSTATUS status;

    RtlZeroMemory(table, sizeof(*table));
    table->Header.Size = sizeof(*table);
    table->Header.Version = XHCI_CM_NET_VERSION;
    irp = IoAllocateIrp(device->StackSize, FALSE);
    if (irp == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    KeInitializeEvent(&done, NotificationEvent, FALSE);
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    irp->IoStatus.Information = 0;
    irp->RequestorMode = KernelMode;
    next = IoGetNextIrpStackLocation(irp);
    next->MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
    next->FileObject = file;
    next->Parameters.DeviceIoControl.IoControlCode = XHCI_CM_NET_IOCTL_INTERFACE;
    /* The METHOD_NEITHER buffer field is Argument4; this IOCTL reads
     * Argument1. Use the same stack slots as the original WDM glue. */
    next->Parameters.Others.Argument1 = table;
    next->CompletionRoutine = lkIrpDone;
    next->Context = &done;
    next->Control = SL_INVOKE_ON_SUCCESS | SL_INVOKE_ON_ERROR | SL_INVOKE_ON_CANCEL;
    status = IoCallDriver(device, irp);
    if (status == STATUS_PENDING) {
        (void)KeWaitForSingleObject(&done, Executive, KernelMode, FALSE, NULL);
    }
    status = irp->IoStatus.Status;
    IoFreeIrp(irp);
    return status;
}

/* PASSIVE_LEVEL. Caller holds no lock. */
static NTSTATUS lkFind(ULONG ordinal, PFILE_OBJECT *file,
                       XHCI_CM_NET_INTERFACE *table)
{
    static const WCHAR prefix[] = L"\\DosDevices\\RdcuCmNet";
    WCHAR nameBuffer[sizeof(prefix) / sizeof(prefix[0]) + 10];
    WCHAR digits[10];
    ULONG length = sizeof(prefix) / sizeof(prefix[0]) - 1;
    ULONG count = 0;
    UNICODE_STRING name;
    PDEVICE_OBJECT device;
    NTSTATUS status;
    ULONG i;

    for (i = 0; i < length; ++i) {
        nameBuffer[i] = prefix[i];
    }
    do {
        digits[count++] = (WCHAR)(L'0' + ordinal % 10);
        ordinal /= 10;
    } while (ordinal != 0);
    while (count != 0) {
        nameBuffer[length++] = digits[--count];
    }
    nameBuffer[length] = 0;
    name.Buffer = nameBuffer;
    name.Length = (USHORT)(length * sizeof(WCHAR));
    name.MaximumLength = name.Length + sizeof(WCHAR);

    status = IoGetDeviceObjectPointer(&name, FILE_READ_DATA, file, &device);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    status = lkAsk(device, *file, table);
    if (!NT_SUCCESS(status) || table->Header.InterfaceDereference == NULL ||
        table->Header.Version != XHCI_CM_NET_VERSION ||
        table->Header.Size < sizeof(*table) ||
        table->Open == NULL || table->Close == NULL || table->QueryInfo == NULL ||
        table->TxReserve == NULL || table->TxCommit == NULL ||
        table->TxAbort == NULL || table->Log == NULL) {
        if (NT_SUCCESS(status) && table->Header.InterfaceDereference != NULL) {
            table->Header.InterfaceDereference(table->Header.Context);
        }
        ObDereferenceObject(*file);
        *file = NULL;
        return STATUS_NOT_SUPPORTED;
    }
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL. Caller holds no lock. Worker only; snapshot withdrawn. */
static void lkRelease(RDCU_LK *lk)
{
    if (lk->File != NULL) {
        lk->Table.Header.InterfaceDereference(lk->Table.Header.Context);
        ObDereferenceObject(lk->File);
        lk->File = NULL;
    }
}

/* PASSIVE_LEVEL. Caller holds no lock. Worker only. */
static void lkCloseService(RDCU_LK *lk)
{
    if (lk->ServiceOpened) {
        lk->Table.Close(lk->Table.Header.Context);
        lk->ServiceOpened = FALSE;
    }
}

/* PASSIVE_LEVEL. Caller holds no lock. Worker only. */
static void lkProcessService(RDCU_LK *lk)
{
    UCHAR request;
    BOOLEAN ready;
    LONG result;

    lkLock(lk);
    request = lk->Service;
    ready = lk->Ready;
    lkUnlock(lk);
    if (request == LkServiceClosing) {
        lkCloseService(lk);
        lkLock(lk);
        lk->Result = XHCI_CM_NET_OK;
        lk->Service = LkServiceDone;
        lkUnlock(lk);
    } else if (request == LkServiceOpening) {
        result = ready ? lk->Table.Open(lk->Table.Header.Context, &lk->Callbacks,
                                        lk->Client, &lk->Config)
                       : XHCI_CM_NET_E_STATE;
        lk->ServiceOpened = (BOOLEAN)(result == XHCI_CM_NET_OK);
        lkLock(lk);
        if (lk->Service == LkServiceOpening) {
            lk->Result = result;
#if defined(XHCI_FLAVOUR_QEMU)
            lk->LastOpen = result;
#endif
            lk->Service = LkServiceDone;
        }
        if (result == XHCI_CM_NET_E_STATE) {
            lk->Ready = FALSE;
            lk->Gone = TRUE;
        }
        lkUnlock(lk);
    }
}

/* PASSIVE_LEVEL. Caller holds no lock. Worker only. */
static void lkPollTable(RDCU_LK *lk)
{
    XHCI_CM_NET_INFO info;
    BOOLEAN release;

    lkProcessService(lk);
    info.Size = sizeof(info);
    if (lk->Table.QueryInfo(lk->Table.Header.Context, &info) ==
        XHCI_CM_NET_E_STATE) {
        lkLock(lk);
        lk->Ready = FALSE;
        lk->Gone = TRUE;
        lkUnlock(lk);
    }

    lkLock(lk);
    /* Ready may have handed the table to AttachStep before Open was posted.
     * Keep its reference through detach, including a pre-Open revocation. */
    release = lk->Gone && !lk->Borrowed && !lk->ServiceOpened &&
              lk->Service != LkServiceOpening && lk->Service != LkServiceClosing;
    lkUnlock(lk);
    if (release) {
        lkRelease(lk);
        lk->SearchStart = lkNowMs();
    }
}

/* <= DISPATCH_LEVEL. No locks held at entry. Called only after DetachStep. */
void RdcuNtLookupDetached(RDCU_LK *lk)
{
    lkLock(lk);
    lk->Borrowed = FALSE;
    lkUnlock(lk);
}

/* PASSIVE_LEVEL. Caller holds no lock. Worker only. */
static void lkDiscover(RDCU_LK *lk)
{
    XHCI_CM_NET_INFO info;

    if (!NT_SUCCESS(lkFind(lk->Ordinal, &lk->File, &lk->Table))) {
        return;
    }
    info.Size = sizeof(info);
    if (lk->Table.QueryInfo(lk->Table.Header.Context, &info) != XHCI_CM_NET_OK) {
        lkRelease(lk);
        return;
    }

    lkLock(lk);
    if (!lk->Stopping) {
        lk->Gone = FALSE;
        lk->Ready = TRUE;
    }
    lkUnlock(lk);
}

/* DISPATCH_LEVEL. Caller holds no lock. This timer never touches the table. */
static VOID lkTimer(PKDPC dpc, PVOID context, PVOID arg1, PVOID arg2)
{
    RDCU_LK *lk = context;

    (void)dpc;
    (void)arg1;
    (void)arg2;
    ExQueueWorkItem(&lk->Work, lk->Critical ? CriticalWorkQueue : DelayedWorkQueue);
}

/* PASSIVE_LEVEL. Caller holds no lock. Worker only. */
static void lkFinish(RDCU_LK *lk, BOOLEAN expired)
{
    LARGE_INTEGER due;
    BOOLEAN abandoned;

    lkLock(lk);
    if (!lk->Stopping) {
        if (expired) {
            lk->Idle = TRUE;
        } else {
            /* A one-shot timer leaves system workers free between polls. */
            due.QuadPart = -10000000L;
            KeSetTimer(&lk->Timer, due, &lk->Dpc);
        }
        lkUnlock(lk);
        return;
    }
    lkUnlock(lk);

    lkCloseService(lk);
    lkRelease(lk);
    lkLock(lk);
    abandoned = lk->Abandoned;
    lk->Idle = TRUE;
    if (!abandoned) {
        KeSetEvent(&lk->Stopped, IO_NO_INCREMENT, FALSE);
    }
    lkUnlock(lk);
    if (abandoned) {
        ExFreePool(lk);
    }
}

/* PASSIVE_LEVEL. Caller holds no lock. */
static VOID lkPoll(PVOID context)
{
    RDCU_LK *lk = context;
    BOOLEAN stopping;
    BOOLEAN expired = FALSE;

    lkLock(lk);
    stopping = lk->Stopping;
    lkUnlock(lk);
    if (!stopping) {
        if (lk->File != NULL) {
            lkPollTable(lk);
        } else {
            lkProcessService(lk);
            expired = lk->WaitMs != 0 &&
                      lkNowMs() - lk->SearchStart >= lk->WaitMs;
            if (expired) {
                DbgPrint("rdcunet: no network table for adapter %lu\n", lk->Ordinal);
            } else {
                lkDiscover(lk);
            }
        }
    }
    lkFinish(lk, expired);
}

/* PASSIVE_LEVEL. Caller holds no lock. critical selects the work queue of
 * the lookup's work item for its lifetime. */
RDCU_U32 RdcuNtLookupOpen(RDCU_U32 ordinal, RDCU_U32 waitSeconds,
                          BOOLEAN critical, RDCU_LK **out)
{
    RDCU_LK *lk = ExAllocatePool(NonPagedPool, sizeof(*lk));

    *out = NULL;
    if (lk == NULL) {
        return RDCU_NC_RESOURCES;
    }
    RtlZeroMemory(lk, sizeof(*lk));
    lk->Ordinal = ordinal;
    lk->Critical = critical;
    lk->WaitMs = (waitSeconds > 3600 ? 3600 : waitSeconds) * 1000;
    lk->SearchStart = lkNowMs();
    KeInitializeSpinLock(&lk->Lock);
    KeInitializeEvent(&lk->Stopped, NotificationEvent, FALSE);
    KeInitializeTimer(&lk->Timer);
    KeInitializeDpc(&lk->Dpc, lkTimer, lk);
    ExInitializeWorkItem(&lk->Work, lkPoll, lk);
    *out = lk;
    ExQueueWorkItem(&lk->Work, critical ? CriticalWorkQueue : DelayedWorkQueue);
    return RDCU_NC_OK;
}

/* PASSIVE_LEVEL. Caller holds no lock. */
RDCU_U32 RdcuLkOpen(RDCU_U32 ordinal, RDCU_U32 waitSeconds, RDCU_LK **out)
{
    return RdcuNtLookupOpen(ordinal, waitSeconds, FALSE, out);
}

/* <= DISPATCH_LEVEL. Caller holds no lookup lock. */
RDCU_U32 RdcuLkReady(const RDCU_LK *lk, XHCI_CM_NET_INTERFACE *table)
{
    RDCU_LK *state = (RDCU_LK *)lk;
    BOOLEAN ready;

    lkLock(state);
    ready = state->Ready;
    if (ready) {
        *table = state->Table;
        state->Borrowed = TRUE;
    }
    lkUnlock(state);
    return ready;
}

/* <= DISPATCH_LEVEL. Caller holds no lookup lock. */
RDCU_U32 RdcuLkGone(const RDCU_LK *lk)
{
    RDCU_LK *state = (RDCU_LK *)lk;
    BOOLEAN gone;

    lkLock(state);
    gone = lk->Gone;
    lkUnlock(state);
    return gone;
}

/* <= DISPATCH_LEVEL. Caller holds no lookup lock. The worker invokes Open. */
RDCU_U32 RdcuLkServiceOpen(RDCU_LK *lk, const XHCI_CM_NET_CALLBACKS *cb,
                           void *ctx, const XHCI_CM_NET_CONFIG *cfg)
{
    lkLock(lk);
    lk->Callbacks = *cb;
    lk->Config = *cfg;
    lk->Client = ctx;
    lk->Service = LkServiceOpening;
    lkUnlock(lk);
    return RDCU_NC_PENDING;
}

/* <= DISPATCH_LEVEL. Caller holds no lookup lock. */
RDCU_U32 RdcuLkServiceClose(RDCU_LK *lk)
{
    lkLock(lk);
    lk->Service = LkServiceClosing;
    lkUnlock(lk);
    return RDCU_NC_PENDING;
}

/* <= DISPATCH_LEVEL. Caller holds no lookup lock. */
RDCU_U32 RdcuLkServiceDone(RDCU_LK *lk, long *status)
{
    BOOLEAN done;

    lkLock(lk);
    done = (BOOLEAN)(lk->Service == LkServiceDone);
    if (done) {
        *status = lk->Result;
    }
    lkUnlock(lk);
    return done;
}

#if defined(XHCI_FLAVOUR_QEMU)
/* <= DISPATCH_LEVEL. Caller holds no lookup lock. Keep the Open result
 * separately because revocation can lead to Close before the next poll. */
long RdcuNtLookupLastOpen(RDCU_LK *lk)
{
    LONG result;

    lkLock(lk);
    result = lk->LastOpen;
    lkUnlock(lk);
    return result;
}
#endif

/* PASSIVE_LEVEL after service rundown. No locks held across the wait.
 * Only the NT 3.1 MAC can leave a worker running in its resident copy. */
static void lkStop(RDCU_LK *lk, BOOLEAN residentImage)
{
    BOOLEAN idle;
    LARGE_INTEGER due;

    lkLock(lk);
    lk->Stopping = TRUE;
    lk->Ready = FALSE;
    idle = lk->Idle;
    lkUnlock(lk);
    if (!idle) {
        /* Let the armed one-shot dispatch its last worker. This also
         * covers a DPC that has already been removed from the timer queue. */
        due.QuadPart = -20000000L;
        (void)KeWaitForSingleObject(&lk->Stopped, Executive, KernelMode, FALSE, &due);

        lkLock(lk);
        idle = lk->Idle;
        if (!idle && residentImage) {
            lk->Abandoned = TRUE;
        }
        lkUnlock(lk);
        if (!idle && !residentImage) {
            DbgPrint("rdcunet: lookup rundown timed out; waiting for worker\n");
            (void)KeWaitForSingleObject(&lk->Stopped, Executive, KernelMode, FALSE, NULL);
            /* Stopped is signaled under Lock. Join that final unlock before
             * freeing the event and spin lock in the lookup allocation. */
            lkLock(lk);
            lkUnlock(lk);
            idle = TRUE;
        }
    }
    if (idle) {
        ExFreePool(lk);
    }
}

/* PASSIVE_LEVEL after service rundown. No locks held. The NT 3.1 MAC keeps
 * its relocated image resident when an adapter or lookup has retired. */
void RdcuLkClose(RDCU_LK *lk)
{
    lkStop(lk, TRUE);
}

/* PASSIVE_LEVEL after service rundown. No locks held. NDIS may unload the
 * complete teardown after Halt or failed Initialize. The join protects
 * lookup storage. The miniport's driver reference protects the image
 * through the worker's return. */
void RdcuNtLookupJoin(RDCU_LK *lk)
{
    lkStop(lk, FALSE);
}
