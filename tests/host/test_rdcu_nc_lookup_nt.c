/* Host regression test for the real NT lookup worker and its close handshake.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Build under WSL, from the worktree root, with CORE the rdc-usb-core checkout
 * and OUT a scratch folder:
 * gcc -m32 -std=c89 -fshort-wchar -D__stdcall= -fsanitize=address,undefined
 *     -fno-pie -no-pie -Wall -Wextra -Werror -I tests/host/fakentddk
 *     -I src/wdm/net/ndisn -I $CORE/src/xhci -I $CORE/src/include
 *     tests/host/test_rdcu_nc_lookup_nt.c src/wdm/net/ndisn/rdcu_nc_lookup_nt.c
 *     -o $OUT/test_rdcu_nc_lookup_nt
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ntddk.h>
#include "rdcu_nc_lookup.h"

/* Built twice: as it is for the NT 3.1 full MAC's work item, and with
 * NDIS30_MINIPORT (the suite's _mini run) for the miniport's own thread, which
 * is a Win32 fiber here: it runs until it waits. */
#if defined(NDIS30_MINIPORT)
__declspec(dllimport) PVOID NTAPI CreateFiber(ULONG stack, VOID (NTAPI *start)(PVOID),
                                              PVOID context);
__declspec(dllimport) PVOID NTAPI ConvertThreadToFiber(PVOID context);
__declspec(dllimport) VOID NTAPI SwitchToFiber(PVOID fiber);
__declspec(dllimport) VOID NTAPI DeleteFiber(PVOID fiber);
#endif

static unsigned checks;
#define CHECK(condition) do { ++checks; assert(condition); } while (0)

void RdcuNtLookupDetached(RDCU_LK *lk);
#if defined(NDIS30_MINIPORT)
/* The miniport's private lookup entry points, declared in rdcu_nt.h. */
RDCU_U32 RdcuNtLookupStart(RDCU_U32 ordinal, RDCU_LK **out);
BOOLEAN RdcuNtLookupJoin(RDCU_LK *lk);

/* PASSIVE_LEVEL. The image can go after every close the cases below make. */
static void joinLookup(RDCU_LK *lk);
#define RdcuLkClose joinLookup
#endif

typedef enum {
    AskValid,
    AskBadVersion,
    AskShortSize,
    AskNoOpen,
    AskNoClose,
    AskNoQueryInfo,
    AskNoTxReserve,
    AskNoTxCommit,
    AskNoTxAbort,
    AskNoLog,
    AskNoDereference,
    AskFailed
} ASK_REPLY;

/* One lookup and one worker at a time, with a scripted thread handoff. */
static struct {
    ULONG NowMs;
    KIRQL Irql;
    PKSPIN_LOCK HeldLock;
    KTIMER *Timer;
    WORK_QUEUE_ITEM *Work;
    int Queue;
    BOOLEAN DelayedWorkersBusy;
    BOOLEAN WorkerRunning;
    PVOID Allocation;
    unsigned LiveAllocations;
    unsigned Frees;
    PIRP Irp;
    BOOLEAN PendIrp;
    unsigned IrpWaits;
    unsigned CloseWaits;
    unsigned JoinWaits;
    unsigned CloseTimeouts;
    unsigned StopSignals;
    unsigned ExpiryMessages;
    unsigned FindCalls;
    unsigned AskCalls;
    ASK_REPLY AskReply;
    unsigned QueryCalls;
    BOOLEAN FailNextQuery;
    unsigned OpenCalls;
    BOOLEAN OpenReturnsState;
    FILE_OBJECT Files[2];
    PFILE_OBJECT Available;
    PFILE_OBJECT Revoked;
    RDCU_LK *CloseInQuery;
#if defined(NDIS30_MINIPORT)
    PVOID Fiber;
    VOID (*Start)(PVOID);
    PVOID Context;
    PKEVENT Wake;
    BOOLEAN ThreadEnded;
    BOOLEAN FailCreate;
    unsigned FailReference;
    BOOLEAN DelayThread;
    BOOLEAN ImageStays;
    unsigned FailProcessor;
    unsigned ThreadReferences;
    unsigned HandleCloses;
    unsigned Delays;
    unsigned Processors;
#endif
} sim;

static DEVICE_OBJECT pdo = { 2 };
static const WCHAR deviceName[] = L"\\DosDevices\\RdcuCmNet123";

/* PASSIVE_LEVEL. No lock held. */
static void checkPassive(void)
{
    CHECK(sim.Irql == PASSIVE_LEVEL);
    CHECK(sim.HeldLock == NULL);
}

/* PASSIVE_LEVEL. No lock held. */
static void checkWorker(void)
{
    checkPassive();
    CHECK(sim.WorkerRunning);
}

#if defined(NDIS30_MINIPORT)
#define THREAD_HANDLE ((HANDLE)0x44)
static signed char processors = 3;
signed char *KeNumberProcessors = &processors;
static PVOID mainFiber;
static int threadObject;

/* PASSIVE_LEVEL. No lock held. The thread runs up to its next wait or end. */
static void runWork(void)
{
    checkPassive();
    CHECK(!sim.WorkerRunning && sim.Fiber != NULL && !sim.ThreadEnded);
    sim.WorkerRunning = TRUE;
    SwitchToFiber(sim.Fiber);
    sim.WorkerRunning = FALSE;
    if (sim.ThreadEnded) {
        DeleteFiber(sim.Fiber);
        sim.Fiber = NULL;
    }
}

/* PASSIVE_LEVEL. No lock held. */
static void pollAgain(void)
{
    sim.NowMs += 1000;
    runWork();
}

/* The thread's first instruction. */
static VOID NTAPI fiberStart(PVOID context)
{
    (void)context;
    sim.Start(sim.Context);
    CHECK(!"the thread returned");
}

/* PASSIVE_LEVEL. No lock held. */
NTSTATUS PsCreateSystemThread(HANDLE *thread, ULONG access, PVOID attributes,
                              HANDLE process, PVOID client, VOID (*start)(PVOID),
                              PVOID context)
{
    checkPassive();
    CHECK(access == SYNCHRONIZE && !attributes && !process && !client && !sim.Fiber);
    if (sim.FailCreate) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    sim.Start = start;
    sim.Context = context;
    sim.Fiber = CreateFiber(0, fiberStart, NULL);
    CHECK(sim.Fiber != NULL);
    *thread = THREAD_HANDLE;
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL. No lock held. */
NTSTATUS PsTerminateSystemThread(NTSTATUS status)
{
    checkWorker();
    CHECK(status == STATUS_SUCCESS);
    CHECK(sim.Processors == (sim.FailProcessor ? sim.FailProcessor : (unsigned)processors));
    sim.ThreadEnded = TRUE;
    SwitchToFiber(mainFiber);
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL. No lock held. */
NTSTATUS ObReferenceObjectByHandle(HANDLE handle, ULONG access, PVOID type,
                                   int mode, PVOID *object, PVOID information)
{
    checkPassive();
    CHECK(handle == THREAD_HANDLE && access == SYNCHRONIZE && !type &&
          mode == KernelMode && !information && !sim.HandleCloses);
    if (sim.FailReference) {
        --sim.FailReference;
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    ++sim.ThreadReferences;
    *object = &threadObject;
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL. No lock held. */
NTSTATUS ZwClose(HANDLE handle)
{
    checkPassive();
    CHECK(handle == THREAD_HANDLE && !sim.HandleCloses);
    ++sim.HandleCloses;
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL. No lock held. Between two tries for the thread's object; the
 * thread can run meanwhile. */
NTSTATUS KeDelayExecutionThread(int mode, BOOLEAN alertable, PLARGE_INTEGER due)
{
    checkPassive();
    CHECK(mode == KernelMode && !alertable && due->QuadPart == -100000L);
    CHECK(!sim.ThreadReferences && !sim.HandleCloses);
    ++sim.Delays;
    if (sim.Delays == 1) {
        runWork();
    }
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL. No lock held. Worker only. The processors are visited after
 * the table was given back. */
NTSTATUS ZwSetInformationThread(HANDLE thread, int kind, PVOID data, ULONG size)
{
    unsigned i;

    checkWorker();
    CHECK(thread == NtCurrentThread() && kind == ThreadAffinityMask &&
          size == sizeof(KAFFINITY));
    CHECK(*(KAFFINITY *)data == 1UL << sim.Processors);
    for (i = 0; i < sizeof(sim.Files) / sizeof(sim.Files[0]); ++i) {
        CHECK(sim.Files[i].Opens == sim.Files[i].Dereferences && !sim.Files[i].ServiceOpen);
    }
    ++sim.Processors;
    return sim.Processors == sim.FailProcessor ? STATUS_NOT_SUPPORTED : STATUS_SUCCESS;
}
#else
/* PASSIVE_LEVEL. No lock held. */
static void runWork(void)
{
    WORK_QUEUE_ITEM item;

    checkPassive();
    CHECK(!sim.WorkerRunning && sim.Work != NULL);
    item = *sim.Work;
    sim.Work = NULL;
    sim.WorkerRunning = TRUE;
    item.Routine(item.Context);
    sim.WorkerRunning = FALSE;
}

/* PASSIVE_LEVEL. No lock held. The callback runs at DISPATCH_LEVEL. */
static void fireTimer(void)
{
    PKDPC dpc;

    checkPassive();
    CHECK(sim.Timer != NULL && sim.NowMs >= sim.Timer->DueMs);
    dpc = sim.Timer->Dpc;
    sim.Timer = NULL;
    sim.Irql = DISPATCH_LEVEL;
    dpc->Routine(dpc, dpc->Context, NULL, NULL);
    CHECK(sim.HeldLock == NULL && sim.Irql == DISPATCH_LEVEL);
    sim.Irql = PASSIVE_LEVEL;
}

/* PASSIVE_LEVEL. No lock held. */
static void pollAgain(void)
{
    checkPassive();
    sim.NowMs += 1000;
    fireTimer();
    runWork();
}
#endif

/* PASSIVE_LEVEL. No lock held. */
VOID KeInitializeSpinLock(PKSPIN_LOCK lock)
{
    checkPassive();
    *lock = 0;
}

/* <= DISPATCH_LEVEL. No lock held. */
VOID NTAPI KeAcquireSpinLock(PKSPIN_LOCK lock, PKIRQL oldIrql)
{
    CHECK(sim.Irql <= DISPATCH_LEVEL);
    CHECK(sim.HeldLock == NULL && !*lock);
    *oldIrql = sim.Irql;
    sim.Irql = DISPATCH_LEVEL;
    sim.HeldLock = lock;
    *lock = 1;
}

/* DISPATCH_LEVEL. Caller holds lock. */
VOID NTAPI KeReleaseSpinLock(PKSPIN_LOCK lock, KIRQL oldIrql)
{
    CHECK(sim.Irql == DISPATCH_LEVEL && sim.HeldLock == lock && *lock);
    *lock = 0;
    sim.HeldLock = NULL;
    sim.Irql = oldIrql;
}

/* PASSIVE_LEVEL. No lock held. */
VOID KeInitializeTimer(KTIMER *timer)
{
    checkPassive();
    timer->Dpc = NULL;
    timer->DueMs = 0;
}

/* DISPATCH_LEVEL. Caller holds the lookup lock. */
BOOLEAN KeSetTimer(KTIMER *timer, LARGE_INTEGER due, PKDPC dpc)
{
    CHECK(sim.Irql == DISPATCH_LEVEL && sim.HeldLock != NULL);
    CHECK(sim.Timer == NULL && due.QuadPart == -10000000L);
    timer->DueMs = sim.NowMs + 1000;
    timer->Dpc = dpc;
    sim.Timer = timer;
    return FALSE;
}

/* PASSIVE_LEVEL. No lock held. */
VOID KeInitializeDpc(PKDPC dpc, VOID (*routine)(PKDPC, PVOID, PVOID, PVOID),
                     PVOID context)
{
    checkPassive();
    dpc->Routine = routine;
    dpc->Context = context;
}

/* PASSIVE_LEVEL. No lock held. */
VOID ExInitializeWorkItem(WORK_QUEUE_ITEM *item, VOID (*routine)(PVOID), PVOID context)
{
    checkPassive();
    item->Routine = routine;
    item->Context = context;
}

/* <= DISPATCH_LEVEL. No lock held. */
VOID ExQueueWorkItem(WORK_QUEUE_ITEM *item, int queue)
{
    CHECK(sim.Irql <= DISPATCH_LEVEL && sim.HeldLock == NULL);
    CHECK(sim.Work == NULL &&
          (queue == DelayedWorkQueue || queue == CriticalWorkQueue));
    sim.Queue = queue;
    sim.Work = item;
}

/* PASSIVE_LEVEL. No lock held. */
VOID KeInitializeEvent(PKEVENT event, int type, BOOLEAN initial)
{
    checkPassive();
#if defined(NDIS30_MINIPORT)
    if (type == SynchronizationEvent) {
        CHECK(!sim.Wake);
        sim.Wake = event;
        type = NotificationEvent;
    }
#endif
    CHECK(type == NotificationEvent);
    event->Signaled = initial;
}

/* <= DISPATCH_LEVEL. The stop signal holds the lookup lock. */
LONG KeSetEvent(PKEVENT event, int increment, BOOLEAN wait)
{
    BOOLEAN previous = event->Signaled;

    CHECK(sim.Irql <= DISPATCH_LEVEL && increment == IO_NO_INCREMENT && !wait);
    if (sim.HeldLock != NULL) {
        CHECK(sim.Irql == DISPATCH_LEVEL);
        ++sim.StopSignals;
    }
    event->Signaled = TRUE;
    return previous;
}

/* PASSIVE_LEVEL. No lock held. */
NTSTATUS KeWaitForSingleObject(PVOID object, int reason, int mode,
                               BOOLEAN alertable, PLARGE_INTEGER timeout)
{
    PKEVENT event = object;
#if !defined(NDIS30_MINIPORT)
    ULONG deadline;
#endif

    checkPassive();
    CHECK(reason == Executive && mode == KernelMode && !alertable);
#if defined(NDIS30_MINIPORT)
    if (event == sim.Wake) {
        checkWorker();
        CHECK(timeout != NULL && timeout->QuadPart == -10000000L);
        if (!event->Signaled) {
            SwitchToFiber(mainFiber);
        }
        if (event->Signaled) {
            event->Signaled = FALSE;
            return STATUS_SUCCESS;
        }
        return STATUS_TIMEOUT;
    }
    if (object == &threadObject) {
        CHECK(!sim.WorkerRunning && sim.ThreadReferences == 1 && sim.LiveAllocations == 1);
        if (timeout != NULL) {
            CHECK(timeout->QuadPart == -20000000L && !sim.CloseWaits);
            ++sim.CloseWaits;
            if (sim.DelayThread) {
                sim.NowMs += 2000;
                return STATUS_TIMEOUT;
            }
        } else {
            CHECK(sim.CloseTimeouts == 1);
            ++sim.JoinWaits;
        }
        /* The wake lets the thread end without another second's wait. */
        CHECK(sim.Wake->Signaled);
        runWork();
        CHECK(sim.ThreadEnded);
        return STATUS_SUCCESS;
    }
#endif
    if (timeout == NULL) {
        PIO_STACK_LOCATION stack;

        checkWorker();
        CHECK(sim.Irp != NULL && !event->Signaled);
        stack = &sim.Irp->Stack;
        CHECK(stack->Context == event);
        ++sim.IrpWaits;
        CHECK(stack->CompletionRoutine(&pdo, sim.Irp, event) ==
               STATUS_MORE_PROCESSING_REQUIRED);
        CHECK(event->Signaled);
        return STATUS_SUCCESS;
    }

#if defined(NDIS30_MINIPORT)
    CHECK(!"no other timed wait");
    return STATUS_TIMEOUT;
#else
    CHECK(timeout->QuadPart == -20000000L);
    ++sim.CloseWaits;
    deadline = sim.NowMs + 2000;
    /* If QueryInfo gave control to Close, that worker resumes only after
     * Close returns. Otherwise dispatch the scheduled work during the wait. */
    if (!sim.WorkerRunning && !event->Signaled) {
        if (sim.Timer != NULL && sim.Timer->DueMs <= deadline) {
            sim.NowMs = sim.Timer->DueMs;
            fireTimer();
        }
        if (sim.Work != NULL && (!sim.DelayedWorkersBusy || sim.Queue == CriticalWorkQueue)) {
            runWork();
        }
    }
    if (event->Signaled) {
        return STATUS_SUCCESS;
    }
    sim.NowMs = deadline;
    return STATUS_TIMEOUT;
#endif
}

/* Any IRQL. No lock required. */
VOID NTAPI KeQueryTickCount(PLARGE_INTEGER ticks)
{
    ticks->QuadPart = sim.NowMs;
    ticks->LowPart = sim.NowMs;
}

/* Any IRQL. No lock required. */
ULONG KeQueryTimeIncrement(void)
{
    return 10000;
}

/* Any IRQL. No lock required. */
LARGE_INTEGER RtlExtendedIntegerMultiply(LARGE_INTEGER value, LONG multiplier)
{
    value.QuadPart *= multiplier;
    value.LowPart = (ULONG)value.QuadPart;
    return value;
}

/* Any IRQL. No lock required. */
LARGE_INTEGER RtlExtendedLargeIntegerDivide(LARGE_INTEGER value, ULONG divisor,
                                           ULONG *remainder)
{
    CHECK(remainder == NULL);
    value.QuadPart /= divisor;
    value.LowPart = (ULONG)value.QuadPart;
    return value;
}

/* PASSIVE_LEVEL. No lock held. */
VOID NTAPI RtlZeroMemory(PVOID memory, SIZE_T bytes)
{
    checkPassive();
    memset(memory, 0, bytes);
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
NTSTATUS IoGetDeviceObjectPointer(UNICODE_STRING *name, ULONG access,
                                  PFILE_OBJECT *file, PDEVICE_OBJECT *device)
{
    checkWorker();
    CHECK(access == FILE_READ_DATA);
    CHECK(name->Length == sizeof(deviceName) - sizeof(WCHAR));
    CHECK(name->MaximumLength == sizeof(deviceName));
    CHECK(memcmp(name->Buffer, deviceName, sizeof(deviceName)) == 0);
    ++sim.FindCalls;
    if (sim.Available == NULL) {
        return STATUS_NOT_SUPPORTED;
    }
    *file = sim.Available;
    *device = &pdo;
    CHECK((*file)->Opens == 0);
    ++(*file)->Opens;
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
PIRP IoAllocateIrp(int stackSize, BOOLEAN chargeQuota)
{
    checkWorker();
    CHECK(stackSize == pdo.StackSize && !chargeQuota && sim.Irp == NULL);
    sim.Irp = calloc(1, sizeof(*sim.Irp));
    CHECK(sim.Irp != NULL);
    return sim.Irp;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
PIO_STACK_LOCATION IoGetNextIrpStackLocation(PIRP irp)
{
    checkWorker();
    CHECK(irp != NULL && irp == sim.Irp);
    return &irp->Stack;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
VOID IoFreeIrp(PIRP irp)
{
    checkWorker();
    CHECK(irp != NULL && irp == sim.Irp);
    free(irp);
    sim.Irp = NULL;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
static void NTAPI dereferenceTable(PVOID context)
{
    PFILE_OBJECT file = context;

    checkWorker();
    CHECK(file->Opens == 1 && file->Dereferences == 0);
    CHECK(file->TableReferences == 1 && file->TableDereferences == 0);
    CHECK(!file->ServiceOpen);
    ++file->TableDereferences;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
VOID NTAPI ObDereferenceObject(PVOID object)
{
    PFILE_OBJECT file = object;

#if defined(NDIS30_MINIPORT)
    if (object == &threadObject) {
        checkPassive();
        CHECK(!sim.WorkerRunning && sim.ThreadEnded && sim.ThreadReferences == 1);
        --sim.ThreadReferences;
        return;
    }
#endif
    checkWorker();
    CHECK(file == &sim.Files[0] || file == &sim.Files[1]);
    CHECK(file->Opens == 1 && file->Dereferences == 0);
    CHECK(file->TableReferences == file->TableDereferences);
    ++file->Dereferences;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
static LONG NTAPI openService(PVOID context, const XHCI_CM_NET_CALLBACKS *callbacks,
                             PVOID client, const XHCI_CM_NET_CONFIG *config)
{
    PFILE_OBJECT file = context;

    checkWorker();
    CHECK(callbacks->Size == sizeof(*callbacks) && config->Size == sizeof(*config));
    CHECK(client == file && !file->ServiceOpen);
    ++sim.OpenCalls;
    if (sim.OpenReturnsState) {
        return XHCI_CM_NET_E_STATE;
    }
    file->ServiceOpen = TRUE;
    return XHCI_CM_NET_OK;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
static VOID NTAPI closeService(PVOID context)
{
    PFILE_OBJECT file = context;

    checkWorker();
    CHECK(file->ServiceOpen);
    file->ServiceOpen = FALSE;
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
static LONG NTAPI queryTable(PVOID context, PXHCI_CM_NET_INFO info)
{
    PFILE_OBJECT file = context;

    checkWorker();
    CHECK(file->Opens == 1 && file->Dereferences == 0);
    CHECK(file->TableReferences == 1 && file->TableDereferences == 0);
    CHECK(info->Size == sizeof(*info));
    ++sim.QueryCalls;
    if (sim.FailNextQuery) {
        sim.FailNextQuery = FALSE;
        return XHCI_CM_NET_E_STATE;
    }
    if (sim.CloseInQuery != NULL) {
        RDCU_LK *lk = sim.CloseInQuery;
        ULONG start = sim.NowMs;

        /* Suspend the worker here and let the simulated Halt thread wait. */
        sim.CloseInQuery = NULL;
        RdcuLkClose(lk);
        CHECK(sim.NowMs == start + 2000);
        CHECK(sim.CloseWaits == 1 && sim.StopSignals == 0);
        CHECK(sim.LiveAllocations == 1 && sim.Frees == 0);
        CHECK(file->Dereferences == 0 && file->TableDereferences == 0);
    }
    return sim.Revoked == file ? XHCI_CM_NET_E_STATE : XHCI_CM_NET_OK;
}

/* <= DISPATCH_LEVEL. No lock held. Lookup must never call this. */
static ULONG NTAPI reserveTx(PVOID context, ULONG count, PVOID *buffers,
                             PXHCI_CM_NET_TOKEN token)
{
    (void)context;
    (void)count;
    (void)buffers;
    (void)token;
    CHECK(!"lookup called TxReserve");
    return 0;
}

/* <= DISPATCH_LEVEL. No lock held. Lookup must never call this. */
static LONG NTAPI commitTx(PVOID context, const XHCI_CM_NET_TOKEN *token,
                           ULONG count, const ULONG *lengths)
{
    (void)context;
    (void)token;
    (void)count;
    (void)lengths;
    CHECK(!"lookup called TxCommit");
    return XHCI_CM_NET_E_STATE;
}

/* <= DISPATCH_LEVEL. No lock held. Lookup must never call this. */
static VOID NTAPI abortTx(PVOID context, const XHCI_CM_NET_TOKEN *token)
{
    (void)context;
    (void)token;
    CHECK(!"lookup called TxAbort");
}

/* <= DISPATCH_LEVEL. No lock held. Lookup must never call this. */
static VOID NTAPI logTable(PVOID context, const char *label, ULONG value)
{
    (void)context;
    (void)label;
    (void)value;
    CHECK(!"lookup called Log");
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
NTSTATUS NTAPI IoCallDriver(PDEVICE_OBJECT device, PIRP irp)
{
    PIO_STACK_LOCATION stack = &irp->Stack;
    XHCI_CM_NET_INTERFACE *table = stack->Parameters.Others.Argument1;

    checkWorker();
    CHECK(device == &pdo && irp == sim.Irp && irp->RequestorMode == KernelMode);
    CHECK(stack->MajorFunction == IRP_MJ_INTERNAL_DEVICE_CONTROL);
    CHECK(stack->Parameters.DeviceIoControl.IoControlCode == XHCI_CM_NET_IOCTL_INTERFACE);
    CHECK(stack->FileObject == sim.Available && sim.Available->Opens == 1);
    CHECK(stack->Control == (SL_INVOKE_ON_SUCCESS | SL_INVOKE_ON_ERROR |
                              SL_INVOKE_ON_CANCEL));
    CHECK(table->Header.Size == sizeof(*table));
    CHECK(table->Header.Version == XHCI_CM_NET_VERSION);
    ++sim.AskCalls;
    table->Header.Context = stack->FileObject;
    table->Header.InterfaceDereference = dereferenceTable;
    table->Open = openService;
    table->Close = closeService;
    table->QueryInfo = queryTable;
    table->TxReserve = reserveTx;
    table->TxCommit = commitTx;
    table->TxAbort = abortTx;
    table->Log = logTable;
    irp->IoStatus.Status = STATUS_SUCCESS;
    switch (sim.AskReply) {
    case AskValid:
        break;
    case AskBadVersion:
        ++table->Header.Version;
        break;
    case AskShortSize:
        --table->Header.Size;
        break;
    case AskNoOpen:
        table->Open = NULL;
        break;
    case AskNoClose:
        table->Close = NULL;
        break;
    case AskNoQueryInfo:
        table->QueryInfo = NULL;
        break;
    case AskNoTxReserve:
        table->TxReserve = NULL;
        break;
    case AskNoTxCommit:
        table->TxCommit = NULL;
        break;
    case AskNoTxAbort:
        table->TxAbort = NULL;
        break;
    case AskNoLog:
        table->Log = NULL;
        break;
    case AskNoDereference:
        table->Header.InterfaceDereference = NULL;
        break;
    case AskFailed:
        irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
        break;
    }
    /* The failed reply leaves a callback in the buffer without granting a
     * reference. The reply with no release callback grants none either. */
    if (NT_SUCCESS(irp->IoStatus.Status) && table->Header.InterfaceDereference != NULL) {
        ++stack->FileObject->TableReferences;
    }
    if (sim.PendIrp) {
        return STATUS_PENDING;
    }
    CHECK(stack->CompletionRoutine(device, irp, stack->Context) ==
           STATUS_MORE_PROCESSING_REQUIRED);
    return irp->IoStatus.Status;
}

/* PASSIVE_LEVEL. No lock held. */
PVOID ExAllocatePool(int pool, SIZE_T bytes)
{
    checkPassive();
    CHECK(pool == NonPagedPool && sim.LiveAllocations == 0 && sim.Frees == 0);
    sim.Allocation = malloc(bytes);
    CHECK(sim.Allocation != NULL);
    ++sim.LiveAllocations;
    return sim.Allocation;
}

/* PASSIVE_LEVEL. No lock held. */
VOID ExFreePool(PVOID memory)
{
    checkPassive();
    CHECK(sim.LiveAllocations == 1 && sim.Frees == 0);
    CHECK(memory == sim.Allocation);
#if defined(NDIS30_MINIPORT)
    /* The thread has ended, so NDIS may take the image away next. */
    CHECK((sim.ThreadEnded || sim.FailCreate) && !sim.Fiber && !sim.ThreadReferences);
    CHECK(sim.HandleCloses == (sim.FailCreate ? 0U : 1U));
#endif
    CHECK(sim.Timer == NULL && sim.Work == NULL && sim.Irp == NULL);
    ++sim.Frees;
    --sim.LiveAllocations;
    sim.Allocation = NULL;
    free(memory);
}

/* PASSIVE_LEVEL. No lock held. Worker only. */
ULONG DbgPrint(const char *format, ...)
{
    if (strcmp(format, "rdcunet: lookup rundown timed out; waiting for worker\n") == 0) {
        checkPassive();
        ++sim.CloseTimeouts;
    } else {
        checkWorker();
        CHECK(strcmp(format, "rdcunet: no network table for adapter %lu\n") == 0);
        ++sim.ExpiryMessages;
    }
    return 0;
}

/* PASSIVE_LEVEL. No lock held. */
static RDCU_LK *startLookup(RDCU_U32 seconds, BOOLEAN available)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;

    checkPassive();
    CHECK(sim.LiveAllocations == 0);
    memset(&sim, 0, sizeof(sim));
    sim.NowMs = 5000;
    if (available) {
        sim.Available = &sim.Files[0];
    }
#if defined(NDIS30_MINIPORT)
    (void)seconds;
    CHECK(RdcuNtLookupStart(123, &lk) == RDCU_NC_OK && lk != NULL);
    CHECK(sim.ThreadReferences == 1 && sim.HandleCloses == 1);
#else
    CHECK(RdcuLkOpen(123, seconds, &lk) == RDCU_NC_OK && lk != NULL);
    CHECK(sim.Work != NULL);
#endif
    CHECK(!RdcuLkReady(lk, &table) && !RdcuLkGone(lk));
    CHECK(sim.FindCalls == 0 && sim.Timer == NULL);
    return lk;
}

/* PASSIVE_LEVEL. No lock held. The fake PDO must have no outstanding holds. */
static void checkClosed(unsigned openedFiles, unsigned referencedTables)
{
    unsigned i;

    checkPassive();
    CHECK(sim.CloseInQuery == NULL && !sim.WorkerRunning);
    CHECK(sim.LiveAllocations == 0 && sim.Frees == 1);
    CHECK(sim.Work == NULL && sim.Timer == NULL && sim.Irp == NULL);
    for (i = 0; i < sizeof(sim.Files) / sizeof(sim.Files[0]); ++i) {
        const FILE_OBJECT *file = &sim.Files[i];

        CHECK(file->Opens == (i < openedFiles ? 1 : 0));
        CHECK(file->Dereferences == file->Opens);
        CHECK(file->TableReferences == (i < referencedTables ? 1 : 0));
        CHECK(file->TableDereferences == file->TableReferences);
        CHECK(!file->ServiceOpen);
    }
}

/* PASSIVE_LEVEL. No lock held. */
static void testRevocationAndRediscovery(void)
{
    RDCU_LK *lk = startLookup(2, TRUE);
    XHCI_CM_NET_INTERFACE table;

    runWork();
    pollAgain();
    CHECK(sim.Files[0].Dereferences == 0);
    CHECK(RdcuLkReady(lk, &table) && table.Header.Context == &sim.Files[0]);
    CHECK(!RdcuLkGone(lk) && sim.FindCalls == 1);
    sim.Revoked = &sim.Files[0];
    pollAgain();
    CHECK(RdcuLkGone(lk) && !RdcuLkReady(lk, &table));
    pollAgain();
    CHECK(sim.Files[0].Dereferences == 0 && sim.Files[0].TableDereferences == 0);
    CHECK(sim.FindCalls == 1);

    RdcuNtLookupDetached(lk);
    pollAgain();
    CHECK(sim.Files[0].Dereferences == 1 && sim.Files[0].TableDereferences == 1);
    CHECK(RdcuLkGone(lk) && !RdcuLkReady(lk, &table));

    /* The original search window elapsed. Release starts a fresh window. */
    sim.Available = &sim.Files[1];
    sim.PendIrp = TRUE;
#if defined(NDIS30_MINIPORT)
    /* Another thread can still be inside the completion routine. */
    sim.ImageStays = TRUE;
#endif
    pollAgain();
    CHECK(RdcuLkReady(lk, &table) && table.Header.Context == &sim.Files[1]);
    CHECK(!RdcuLkGone(lk) && sim.FindCalls == 2 && sim.IrpWaits == 1);
    RdcuNtLookupDetached(lk);
    RdcuLkClose(lk);
    checkClosed(2, 2);
}

#if !defined(NDIS30_MINIPORT)
/* The full MAC's private lookup entry point, declared in rdcu_31_nt.h. */
RDCU_U32 RdcuNtLookupOpen(RDCU_U32 ordinal, RDCU_U32 waitSeconds,
                          BOOLEAN critical, RDCU_LK **out);
/* PASSIVE_LEVEL. No lock held. Model Halt with all delayed workers busy. */
static void testCriticalQueue(void)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;

    checkPassive();
    CHECK(sim.LiveAllocations == 0);
    memset(&sim, 0, sizeof(sim));
    sim.NowMs = 5000;
    sim.Available = &sim.Files[0];
    CHECK(RdcuNtLookupOpen(123, 0, TRUE, &lk) == RDCU_NC_OK && lk != NULL);
    CHECK(sim.Queue == CriticalWorkQueue);
    runWork();
    pollAgain();
    CHECK(sim.Queue == CriticalWorkQueue && RdcuLkReady(lk, &table));
    RdcuNtLookupDetached(lk);
    sim.NowMs += 1000;
    fireTimer();
    CHECK(sim.Work != NULL && sim.Queue == CriticalWorkQueue);
    sim.DelayedWorkersBusy = TRUE;
    RdcuLkClose(lk);
    CHECK(sim.NowMs == 7000 && sim.CloseWaits == 1 && sim.Work == NULL);
    checkClosed(1, 1);
    /* The plain open uses the delayed queue from the start. */
    lk = startLookup(2, TRUE);
    CHECK(sim.Queue == DelayedWorkQueue);
    runWork();
    RdcuLkClose(lk);
    checkClosed(1, 1);
}
#endif

/* PASSIVE_LEVEL. No lock held. */
static void testRevocationWithOpenService(void)
{
    RDCU_LK *lk = startLookup(0, TRUE);
    XHCI_CM_NET_CALLBACKS callbacks;
    XHCI_CM_NET_CONFIG config;
    long status;

    memset(&callbacks, 0, sizeof(callbacks));
    memset(&config, 0, sizeof(config));
    callbacks.Size = sizeof(callbacks);
    config.Size = sizeof(config);
    runWork();

    /* Exercise the service hold independently of the borrowed snapshot. */
    CHECK(RdcuLkServiceOpen(lk, &callbacks, &sim.Files[0], &config) == RDCU_NC_PENDING);
    pollAgain();
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(sim.Files[0].ServiceOpen);
    sim.Revoked = &sim.Files[0];
    pollAgain();
    CHECK(RdcuLkGone(lk) && sim.Files[0].Dereferences == 0);
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_PENDING);
    pollAgain();
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(sim.Files[0].Dereferences == 1 && sim.Files[0].TableDereferences == 1);
    RdcuLkClose(lk);
    checkClosed(1, 1);
}

/* PASSIVE_LEVEL. No lock held. */
static void testRejectedTable(ASK_REPLY reply, int expectedTableDereferences)
{
    RDCU_LK *lk = startLookup(0, TRUE);
    const FILE_OBJECT *file = &sim.Files[0];
    XHCI_CM_NET_INTERFACE table;

    sim.AskReply = reply;
    runWork();
    CHECK(sim.FindCalls == 1 && sim.AskCalls == 1 && sim.Irp == NULL);
    CHECK(!RdcuLkReady(lk, &table));
    CHECK(file->Opens == 1 && file->Dereferences == 1);
    CHECK(file->TableDereferences == expectedTableDereferences);
    CHECK(file->TableReferences == file->TableDereferences);

    RdcuLkClose(lk);
    checkClosed(1, expectedTableDereferences);
}

/* PASSIVE_LEVEL. No lock held. */
static void testMissingTableEntries(void)
{
    static const ASK_REPLY missingEntries[] = {
        AskNoOpen, AskNoClose, AskNoQueryInfo, AskNoTxReserve,
        AskNoTxCommit, AskNoTxAbort, AskNoLog
    };
    unsigned i;

    for (i = 0; i < sizeof(missingEntries) / sizeof(missingEntries[0]); ++i) {
        testRejectedTable(missingEntries[i], 1);
    }
}

/* PASSIVE_LEVEL. No lock held. */
static void testDiscoveryQueryFails(void)
{
    RDCU_LK *lk = startLookup(0, TRUE);
    const FILE_OBJECT *firstFile = &sim.Files[0];
    XHCI_CM_NET_INTERFACE table;

    sim.FailNextQuery = TRUE;
    runWork();
    CHECK(sim.FindCalls == 1 && sim.AskCalls == 1 && sim.QueryCalls == 1);
    CHECK(!RdcuLkReady(lk, &table));
    CHECK(firstFile->Opens == 1 && firstFile->Dereferences == 1);
    CHECK(firstFile->TableReferences == 1 && firstFile->TableDereferences == 1);

    /* Use a fresh file object for the next open of the same named PDO. */
    sim.Available = &sim.Files[1];
    pollAgain();
    CHECK(sim.FindCalls == 2 && sim.AskCalls == 2 && sim.QueryCalls == 2);
    CHECK(RdcuLkReady(lk, &table) && table.Header.Context == sim.Available);
    RdcuNtLookupDetached(lk);
    RdcuLkClose(lk);
    checkClosed(2, 2);
}

/* PASSIVE_LEVEL. No lock held. */
static void testOpenReturnsState(void)
{
    RDCU_LK *lk = startLookup(0, TRUE);
    XHCI_CM_NET_CALLBACKS callbacks;
    XHCI_CM_NET_CONFIG config;
    XHCI_CM_NET_INTERFACE table;
    long status;

    memset(&callbacks, 0, sizeof(callbacks));
    memset(&config, 0, sizeof(config));
    callbacks.Size = sizeof(callbacks);
    config.Size = sizeof(config);
    runWork();
    CHECK(RdcuLkReady(lk, &table) && !RdcuLkGone(lk));

    sim.OpenReturnsState = TRUE;
    CHECK(RdcuLkServiceOpen(lk, &callbacks, &sim.Files[0], &config) == RDCU_NC_PENDING);
    /* This timer dispatches Open. QueryInfo stays successful throughout. */
    pollAgain();
    CHECK(sim.OpenCalls == 1);
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_STATE);
    CHECK(RdcuLkGone(lk) && !RdcuLkReady(lk, &table));
    CHECK(!sim.Files[0].ServiceOpen);

    RdcuNtLookupDetached(lk);
    RdcuLkClose(lk);
    checkClosed(1, 1);
}

#if defined(NDIS30_MINIPORT)
/* PASSIVE_LEVEL. No lock held. */
static void joinLookup(RDCU_LK *lk)
{
    BOOLEAN stays = sim.ImageStays;

    CHECK(RdcuNtLookupJoin(lk) == !stays);
}

/* PASSIVE_LEVEL. No lock held. */
static void testImageStays(void)
{
    RDCU_LK *lk = startLookup(0, TRUE);

    /* A processor that could not be visited. */
    runWork();
    sim.FailProcessor = 2;
    CHECK(!RdcuNtLookupJoin(lk));
    checkClosed(1, 1);
}

/* PASSIVE_LEVEL. No lock held. Halt wakes the thread before its next look. */
static void testJoin(void)
{
    RDCU_LK *lk = startLookup(0, TRUE);
    XHCI_CM_NET_INTERFACE table;

    runWork();
    CHECK(RdcuLkReady(lk, &table));
    RdcuNtLookupDetached(lk);
    joinLookup(lk);
    CHECK(sim.NowMs == 5000 && sim.CloseWaits == 1 && !sim.JoinWaits && !sim.CloseTimeouts);
    CHECK(sim.FindCalls == 1 && sim.QueryCalls == 1);
    checkClosed(1, 1);

    /* Before the thread's first instruction: it looks for nothing. */
    lk = startLookup(0, TRUE);
    joinLookup(lk);
    CHECK(sim.FindCalls == 0);
    checkClosed(0, 0);
}

/* PASSIVE_LEVEL. No lock held. A thread that is late is waited for. */
static void testJoinAfterDeadline(void)
{
    RDCU_LK *lk = startLookup(0, TRUE);

    runWork();
    sim.DelayThread = TRUE;
    joinLookup(lk);
    CHECK(sim.NowMs == 7000 && sim.CloseWaits == 1);
    CHECK(sim.CloseTimeouts == 1 && sim.JoinWaits == 1);
    checkClosed(1, 1);
}

/* PASSIVE_LEVEL. No lock held. */
static void testStartFails(void)
{
    RDCU_LK *lk;

    memset(&sim, 0, sizeof(sim));
    sim.FailCreate = TRUE;
    CHECK(RdcuNtLookupStart(123, &lk) == RDCU_NC_RESOURCES && lk == NULL);
    checkClosed(0, 0);

    /* The object refused twice, while the thread already looks. */
    memset(&sim, 0, sizeof(sim));
    sim.FailReference = 2;
    sim.Available = &sim.Files[0];
    CHECK(RdcuNtLookupStart(123, &lk) == RDCU_NC_OK && lk != NULL);
    CHECK(sim.Delays == 2 && sim.HandleCloses == 1 && sim.FindCalls == 1);
    joinLookup(lk);
    checkClosed(1, 1);
}
#else
/* PASSIVE_LEVEL. No lock held. */
static void testExpiry(void)
{
    RDCU_LK *lk = startLookup(2, FALSE);
    XHCI_CM_NET_INTERFACE table;

    runWork();
    CHECK(sim.FindCalls == 1 && sim.ExpiryMessages == 0);
    pollAgain();
    CHECK(sim.FindCalls == 2 && sim.ExpiryMessages == 0);
    pollAgain();
    CHECK(sim.FindCalls == 2 && sim.ExpiryMessages == 1);
    CHECK(sim.Timer == NULL && sim.Work == NULL);
    CHECK(!RdcuLkReady(lk, &table) && !RdcuLkGone(lk));
    CHECK(sim.LiveAllocations == 1 && sim.Frees == 0);
    RdcuLkClose(lk);
    CHECK(sim.CloseWaits == 0 && sim.StopSignals == 0 && sim.NowMs == 7000);
    checkClosed(0, 0);
}

/* PASSIVE_LEVEL. No lock held. */
static void testCloseBeforeDeadline(void)
{
    RDCU_LK *lk = startLookup(0, FALSE);
    XHCI_CM_NET_INTERFACE table;

    runWork();
    CHECK(sim.FindCalls == 1 && sim.Timer != NULL);
    sim.Available = &sim.Files[0];
    pollAgain();
    CHECK(RdcuLkReady(lk, &table));
    RdcuNtLookupDetached(lk);

    RdcuLkClose(lk);
    CHECK(sim.NowMs == 7000 && sim.CloseWaits == 1 && sim.StopSignals == 1);
    CHECK(sim.FindCalls == 2);
    checkClosed(1, 1);
}

/* PASSIVE_LEVEL. No lock held. */
static void testCloseAfterDeadline(void)
{
    RDCU_LK *lk = startLookup(0, TRUE);
    XHCI_CM_NET_INTERFACE table;

    runWork();
    CHECK(RdcuLkReady(lk, &table));
    RdcuNtLookupDetached(lk);

    sim.CloseInQuery = lk;
    pollAgain();
    CHECK(sim.NowMs == 8000 && sim.CloseWaits == 1 && sim.StopSignals == 0);
    checkClosed(1, 1);
}
#endif

/* PASSIVE_LEVEL. No lock held. */
int main(void)
{
#if defined(NDIS30_MINIPORT)
    mainFiber = ConvertThreadToFiber(NULL);
    CHECK(mainFiber != NULL);
#endif
    testRevocationAndRediscovery();
    testRevocationWithOpenService();
    testRejectedTable(AskBadVersion, 1);
    testRejectedTable(AskShortSize, 1);
    testMissingTableEntries();
    testRejectedTable(AskNoDereference, 0);
    testRejectedTable(AskFailed, 0);
    testDiscoveryQueryFails();
    testOpenReturnsState();
#if defined(NDIS30_MINIPORT)
    testJoin();
    testImageStays();
    testJoinAfterDeadline();
    testStartFails();
#else
    testCriticalQueue();
    testExpiry();
    testCloseBeforeDeadline();
    testCloseAfterDeadline();
#endif
    printf("test_rdcu_nc_lookup_nt: %u checks, 0 failures\n", checks);
    return 0;
}
