/* Exercise the kept-child final release with fake WDM work queues.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <wchar.h>
#include "../include/cm/cm_ports.h"
#include "test_harness.h"

/* As in test_trreg.c, declare the host page APIs so x86 can use /Za. */
__declspec(dllimport) PVOID __stdcall VirtualAlloc(PVOID, size_t, ULONG, ULONG);
__declspec(dllimport) int __stdcall VirtualFree(PVOID, size_t, ULONG);
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define MEM_DECOMMIT 0x4000UL
#define MEM_RELEASE 0x8000UL
#define PAGE_READWRITE 0x04UL

#define PASSIVE_LEVEL 0UL
#define DISPATCH_LEVEL 2UL
#define DelayedWorkQueue 1UL

typedef struct _DEVICE_OBJECT {
    struct _DEVICE_OBJECT *AttachedDevice;
    PVOID DriverObject, DeviceExtension;
    ULONG DeviceType, Characteristics, Flags;
} DEVICE_OBJECT, *PDEVICE_OBJECT;
#if defined(_M_AMD64)
typedef VOID (*WORK_ROUTINE)(PDEVICE_OBJECT, PVOID);
typedef struct { int live; } IO_WORKITEM, *PIO_WORKITEM;
#else
typedef VOID (*WORK_ROUTINE)(PVOID);
typedef struct {
    WORK_ROUTINE Routine;
    PVOID Context;
} WORK_QUEUE_ITEM;
#endif

typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink;
} LIST_ENTRY, *PLIST_ENTRY;
typedef struct _CM_FILTER {
    struct { PDEVICE_OBJECT Self, Pdo, Lower; ULONG Kind; } Common;
    struct _CM_FILTER *Parent, *Bridge;
    ULONG SnapTruncated, Outstanding, Depth, Lock, Drained, Active;
    LIST_ENTRY AttLink;
    ULONG Kept, KeptState, KeptRemoves;
    BOOLEAN QueryRemoved, SurpriseRemoved;
#if defined(_M_AMD64)
    PIO_WORKITEM KeptWork;
#else
    WORK_QUEUE_ITEM KeptWork;
#endif
} CM_FILTER, *PCM_FILTER;

static DEVICE_OBJECT Device;
static PCM_FILTER Filter;
static WORK_ROUTINE QueuedRoutine;
static PVOID QueuedContext;
static ULONG Irql, ReleaseIrql;
static int RunOnQueue, Deleted;
#if defined(_M_AMD64) && defined(XHCI_FLAVOUR_QEMU)
static ULONG CmQemuForceQueuedRelease;
static ULONG cmQemuFailWorkItemAlloc;
static int Creating;
#endif
static const char *Trace[8];
static size_t TraceCount;

static void Record(const char *event)
{
    CHECK(!Deleted, "no driver operations after deletion");
    if (TraceCount < sizeof(Trace) / sizeof(Trace[0])) {
        Trace[TraceCount] = event;
    }
    TraceCount++;
}

static void ExpectTrace(const char *const *expected, size_t count)
{
    size_t i;

    CHECK_EQ(TraceCount, count, "exact event count");
    for (i = 0; i < count && i < TraceCount; i++) {
        CHECK(strcmp(Trace[i], expected[i]) == 0, expected[i]);
    }
}

static void RunQueued(void)
{
    WORK_ROUTINE routine = QueuedRoutine;
    PVOID context = QueuedContext;
    ULONG savedIrql = Irql;

    CHECK(routine != NULL, "work item was queued");
    if (routine == NULL) return;
    QueuedRoutine = NULL;
    QueuedContext = NULL;
    Irql = PASSIVE_LEVEL;
#if defined(_M_AMD64)
    routine(&Device, context);
#else
    routine(context);
#endif
    Irql = savedIrql;
}

static void QueueWork(WORK_ROUTINE routine, ULONG queue, PVOID context)
{
    CHECK(Irql == ReleaseIrql && queue == DelayedWorkQueue, "queue at the release IRQL");
    CHECK(context == Filter && QueuedRoutine == NULL, "queue the kept child once");
    CHECK(TraceCount == 1 && strcmp(Trace[0], "cm.kept.queued") == 0,
          "cm.kept.queued precedes queue submission");
    Record("queue work item");
    QueuedRoutine = routine;
    QueuedContext = context;
    if (RunOnQueue) RunQueued();
}

#if defined(_M_AMD64)
static IO_WORKITEM WorkItem;
static ULONG Allocations;

static PIO_WORKITEM IoAllocateWorkItem(PDEVICE_OBJECT device)
{
    CHECK(device == &Device && !WorkItem.live, "prepare one work item at creation");
#if defined(XHCI_FLAVOUR_QEMU)
    if (Creating) {
        Record("allocate work item");
    }
#endif
    WorkItem.live = 1;
    Allocations++;
    return &WorkItem;
}

static void IoQueueWorkItem(PIO_WORKITEM item, WORK_ROUTINE routine,
                            ULONG queue, PVOID context)
{
    CHECK(item == &WorkItem && WorkItem.live, "queue the prepared work item");
    QueueWork(routine, queue, context);
}

static void IoFreeWorkItem(PIO_WORKITEM item)
{
    CHECK(item == &WorkItem && WorkItem.live && QueuedRoutine == NULL,
          "free the prepared item after any dequeue");
    Record("free work item");
    WorkItem.live = 0;
}
#else
static void ExInitializeWorkItem(WORK_QUEUE_ITEM *item, WORK_ROUTINE routine,
                                 PVOID context)
{
    item->Routine = routine;
    item->Context = context;
}

static void ExQueueWorkItem(WORK_QUEUE_ITEM *item, ULONG queue)
{
    CHECK(item == &Filter->KeptWork, "queue the embedded work item");
    QueueWork(item->Routine, queue, item->Context);
}
#endif

static ULONG KeGetCurrentIrql(void)
{
    CHECK(!Deleted, "no IRQL query after deletion");
    return Irql;
}

static void CmRegKeptNote(PCM_FILTER filter, const char *label, ULONG event)
{
    ULONG expectedEvent = 0xBUL;

    if (strcmp(label, "cm.kept.made") == 0 || strcmp(label, "cm.kept.allocfail") == 0) {
        expectedEvent = 0;
    } else if (strcmp(label, "cm.kept.zero") == 0) {
        expectedEvent = CM_KEPT_ATTACHED;
    }
    CHECK(filter == Filter && event == expectedEvent, "kept note carries the expected value");
    CHECK(Irql == (strcmp(label, "cm.kept.queued") == 0 ? ReleaseIrql : PASSIVE_LEVEL),
          "note runs at the corresponding IRQL");
    Record(label);
}

static void CmPrReset(PCM_FILTER filter, BOOLEAN freeList)
{
    CHECK(filter == Filter && freeList && Irql == PASSIVE_LEVEL, "free kept clearing list");
    Record("reset kept clearing list");
}

static void CmRegAttRemoved(PCM_FILTER filter, BOOLEAN afterQr)
{
    CHECK(filter == Filter && afterQr && Irql == PASSIVE_LEVEL, "record departure");
    Record("record departure");
}

static void IoDeleteDevice(PDEVICE_OBJECT device)
{
    CHECK(device == &Device && Irql == PASSIVE_LEVEL, "delete kept device at PASSIVE_LEVEL");
    Record("delete device");
    Deleted = 1;
    /* Any later access to the filter, including from cmKeptLast, faults. */
    CHECK(VirtualFree(Filter, sizeof(*Filter), MEM_DECOMMIT), "invalidate deleted filter storage");
}

#if defined(_M_AMD64) && defined(XHCI_FLAVOUR_QEMU)
typedef long NTSTATUS;
typedef ULONG KIRQL;
typedef ULONG *PULONG;
typedef size_t ULONG_PTR;
typedef void *PCM_NHI;

#define STATUS_SUCCESS 0L
#define STATUS_NOT_FOUND (-1L)
#define STATUS_DEVICE_BUSY (-2L)
#define STATUS_INSUFFICIENT_RESOURCES (-3L)
#define STATUS_NO_SUCH_DEVICE (-4L)
#define NT_SUCCESS(s) ((s) >= 0)
#define CM_KIND_CHILD 1UL
#define FILE_DEVICE_UNKNOWN 0x22UL
#define NotificationEvent 0
#define DO_BUFFERED_IO 0x04UL
#define DO_DIRECT_IO 0x10UL
#define DO_DEVICE_INITIALIZING 0x80UL
#define DO_POWER_PAGABLE 0x2000UL
#define DO_POWER_INRUSH 0x4000UL
#define CONTAINING_RECORD(p, type, field) ((type *)((char *)(p) - offsetof(type, field)))

static ULONG CmKeptOn = 1;
static ULONG cmRegLock;
static LIST_ENTRY cmRegAtts = { &cmRegAtts };
static PVOID CmDriverObject = &Device;
static ULONG SetForceQueuedRelease, SetFailWorkItemAlloc;
static ULONG RegistryReads;
static ULONG ExpectedSwitches;
static int HasLogDomain;

static ULONG CmRegQemuDword(const wchar_t *name)
{
    CHECK(Irql == PASSIVE_LEVEL, "read test settings at PASSIVE_LEVEL");
    RegistryReads++;
    if (wcscmp(name, L"RdcUsbCmQemuForceQueuedRelease") == 0) {
        return SetForceQueuedRelease;
    }
    CHECK(wcscmp(name, L"RdcUsbCmQemuFailWorkItemAlloc") == 0, "read the allocation switch");
    return SetFailWorkItemAlloc;
}

static void KeAcquireSpinLock(PULONG lock, KIRQL *previous)
{
    CHECK(!*lock && Irql == PASSIVE_LEVEL, "take the registration lock at PASSIVE_LEVEL");
    *lock = 1;
    *previous = Irql;
    Irql = DISPATCH_LEVEL;
}

static void KeReleaseSpinLock(PULONG lock, KIRQL previous)
{
    CHECK(*lock && Irql == DISPATCH_LEVEL, "release the held registration lock");
    *lock = 0;
    Irql = previous;
}

static NTSTATUS IoCreateDevice(PVOID driver, ULONG size, PVOID name, ULONG type,
                               ULONG characteristics, BOOLEAN exclusive,
                               PDEVICE_OBJECT *self)
{
    CHECK(driver == CmDriverObject && size == sizeof(*Filter) && name == NULL &&
          type == FILE_DEVICE_UNKNOWN && characteristics == 0 && !exclusive &&
          Irql == PASSIVE_LEVEL, "create the child at PASSIVE_LEVEL");
    Device.DeviceExtension = Filter;
    *self = &Device;
    return STATUS_SUCCESS;
}

static PDEVICE_OBJECT IoAttachDeviceToDeviceStack(PDEVICE_OBJECT self, PDEVICE_OBJECT pdo)
{
    CHECK(self == &Device && Filter->Kept && WorkItem.live, "attach the prepared child");
    Record("attach device");
    return pdo;
}

static void CmRegAttLink(PCM_FILTER child)
{
    CHECK(child == Filter && child->Common.Lower != NULL, "publish the attached child");
    Record("publish child");
}

static PCM_FILTER cmTopOf(PCM_FILTER parent) { return parent; }
static ULONG cmNameChars(PVOID driver, ULONG start) { (void)driver; return start; }
static PCM_NHI cmLogDom(PCM_FILTER top)
{
    (void)top;
    CHECK(cmRegLock && Irql == DISPATCH_LEVEL, "log domain lookup holds the registration lock");
    return HasLogDomain ? &Device : NULL;
}

static void CmLogNote(PCM_NHI dom, const char *name, ULONG data)
{
    CHECK(dom == &Device && cmRegLock && Irql == DISPATCH_LEVEL,
          "domain log is written with the registration lock held");
    if (strcmp(name, "cm.kept.switch") == 0) {
        CHECK_EQ(data, ExpectedSwitches, "switch note carries the pre-attempt count and flag");
        Record(name);
    }
}

static void CmLogImageNote(const char *name, ULONG data)
{
    CHECK(!HasLogDomain && !cmRegLock && Irql == PASSIVE_LEVEL,
          "without a domain, write the image note at PASSIVE_LEVEL");
    CHECK(strcmp(name, "cm.kept.switch") == 0, "image note uses the same label");
    CHECK_EQ(data, ExpectedSwitches, "image note carries the pre-attempt count and flag");
    Record(name);
}
#define CmLogNoteAddress CmLogNote
static ULONG cmFiltBdf(PCM_FILTER parent) { (void)parent; return 0; }
#define CmZero(p, n) memset(p, 0, n)
#define CmCommonInit(p) ((void)(p))
#define KeInitializeSpinLock(p) (*(p) = 0)
#define KeInitializeEvent(p, t, s) (*(p) = (s))
#define CmWpuChildInit(p) ((void)(p))
#define CmRegFilterInit(p) ((void)(p))
#endif

#include "test_cm_kept_work.inc"

static void TestLastRelease(ULONG irql, int runOnQueue, int forceQueue)
{
    static const char *const queued[] = { "cm.kept.queued", "queue work item" };
    static const char *const completed[] = {
        "cm.kept.queued", "queue work item", "cm.kept.work",
        "reset kept clearing list", "record departure", "cm.kept.final",
#if defined(_M_AMD64)
        "free work item",
#endif
        "delete device"
    };
    size_t count = sizeof(completed) / sizeof(completed[0]);

    Filter = VirtualAlloc(NULL, sizeof(*Filter), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(Filter != NULL, "allocate guarded filter storage");
    if (Filter == NULL) return;

    TraceCount = 0;
    Deleted = 0;
    RunOnQueue = runOnQueue;
    Filter->Common.Self = &Device;
    Filter->KeptRemoves = 0x2BUL;
    Filter->QueryRemoved = TRUE;
#if defined(_M_AMD64)
    Filter->KeptWork = IoAllocateWorkItem(&Device);
#endif
    CmKeptInit(Filter);
    CHECK(Filter->Kept && Filter->KeptState == CM_KEPT_ATTACHED,
          "initialize the kept child before its last release");
    Filter->KeptState = CM_KEPT_DETACHED;
    Irql = PASSIVE_LEVEL;
#if defined(_M_AMD64) && defined(XHCI_FLAVOUR_QEMU)
    SetForceQueuedRelease = (ULONG)forceQueue;
    CmKeptQemuInit();
#endif
    Irql = ReleaseIrql = irql;
    cmKeptLast(Filter);

    if (irql == PASSIVE_LEVEL && !forceQueue) {
        ExpectTrace(completed + 3, count - 3);
    } else {
        if (!runOnQueue) {
            ExpectTrace(queued, sizeof(queued) / sizeof(queued[0]));
            CHECK(!Deleted, "device remains live until the worker runs");
            RunQueued();
        }
        ExpectTrace(completed, count);
    }
    CHECK(Deleted && QueuedRoutine == NULL, "child deleted and no work pending");
    CHECK(VirtualFree(Filter, 0, MEM_RELEASE), "release filter reservation");
}

#if defined(_M_AMD64) && defined(XHCI_FLAVOUR_QEMU)
static void TestAttachedRelease(void)
{
    static const char *const zero[] = { "cm.kept.zero" };
    CM_FILTER attached = { 0 };

    Filter = &attached;
    TraceCount = 0;
    Deleted = 0;
    Irql = PASSIVE_LEVEL;
    SetForceQueuedRelease = 1;
    CmKeptQemuInit();
    CmKeptInit(Filter);
    cmKeptLast(Filter);
    ExpectTrace(zero, sizeof(zero) / sizeof(zero[0]));
    CHECK(!Deleted && QueuedRoutine == NULL, "an attached child still has no final-release action");
}

static void TestCreate(ULONG failCount, ULONG forceQueue)
{
    static const char *const refused[] = {
        "cm.kept.switch", "cm.kept.allocfail", "delete device"
    };
    static const char *const attached[] = {
        "cm.kept.switch", "allocate work item", "cm.kept.made", "attach device", "publish child"
    };
    static const struct {
        ULONG Active, New, Stacked, Domain;
    } cases[] = {
        { 0, 1, 0, 0 }, /* Initial enumeration before the log domain. */
        { 1, 1, 1, 0 }, /* An active parent still without a log domain. */
        { 0, 1, 1, 1 }, /* First child with a domain, under an inactive parent. */
        { 1, 0, 0, 1 }, /* Next child with a domain, a known PDO. */
        { 1, 1, 0, 1 }  /* Third child with a domain. */
    };
    CM_FILTER parents[2] = { { 0 }, { 0 } };
    DEVICE_OBJECT pdo = { 0 };
    DEVICE_OBJECT lowerFilter = { 0 };
    ULONG remaining, attempt, over, again, beforeAllocation;
    PCM_FILTER parent;
    NTSTATUS result;
    int reject;

    SetForceQueuedRelease = forceQueue;
    SetFailWorkItemAlloc = failCount;
    RegistryReads = 0;
    CmKeptQemuInit();
    CHECK_EQ(RegistryReads, 2, "read both settings at startup");
    SetFailWorkItemAlloc = 0;
    SetForceQueuedRelease = 0;
    remaining = failCount;
    lowerFilter.DriverObject = &lowerFilter;

    for (attempt = 0; attempt < sizeof(cases) / sizeof(cases[0]); attempt++) {
        Filter = VirtualAlloc(NULL, sizeof(*Filter), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        CHECK(Filter != NULL, "allocate guarded child storage");
        if (Filter == NULL) return;
        TraceCount = 0;
        Deleted = 0;
        Irql = PASSIVE_LEVEL;
        beforeAllocation = Allocations;
        parent = &parents[attempt % 2];
        parent->Active = cases[attempt].Active;
        pdo.AttachedDevice = cases[attempt].Stacked ? &lowerFilter : NULL;
        HasLogDomain = cases[attempt].Domain != 0;

        ExpectedSwitches = (forceQueue ? 0x80000000UL : 0UL) | (remaining & 0xFFFFUL);
        reject = HasLogDomain && remaining != 0;
        if (reject) remaining--;

        Creating = 1;
        result = cmChildCreate(parent, &pdo, cases[attempt].New, &over, &again);
        Creating = 0;
        CHECK_EQ(cmQemuFailWorkItemAlloc, remaining, "only a refusal spends the count");
        if (reject) {
            CHECK_EQ(result, STATUS_INSUFFICIENT_RESOURCES, "injected allocation refusal");
            ExpectTrace(refused, sizeof(refused) / sizeof(refused[0]));
            CHECK_EQ(Allocations, beforeAllocation, "refusal skips IoAllocateWorkItem");
            CHECK(Deleted && !WorkItem.live, "refusal deletes the unattached child without a work item");
        } else {
            CHECK_EQ(result, STATUS_SUCCESS, "allocate and attach when no refusal is due");
            ExpectTrace(attached, sizeof(attached) / sizeof(attached[0]));
            CHECK_EQ(Allocations, beforeAllocation + 1, "success calls IoAllocateWorkItem once");
            CHECK(!Deleted && WorkItem.live, "successful child owns the prepared work item");
            CHECK_EQ(over, cases[attempt].Stacked, "reports attachment over a lower filter");
            CHECK_EQ(again, cases[attempt].New == 0, "reports attachment of a known PDO");
            if (!Deleted) {
                IoFreeWorkItem(Filter->KeptWork);
                IoDeleteDevice(&Device);
            }
        }
        CHECK(VirtualFree(Filter, 0, MEM_RELEASE), "release filter reservation");
    }
    CHECK_EQ(RegistryReads, 2, "child creation does not reread the settings");
}
#endif

int main(void)
{
    RdcuHostNoDialogs();
    TestLastRelease(PASSIVE_LEVEL, 0, 0);
    TestLastRelease(DISPATCH_LEVEL, 0, 0);
    TestLastRelease(DISPATCH_LEVEL, 1, 0);
#if defined(_M_AMD64) && defined(XHCI_FLAVOUR_QEMU)
    TestLastRelease(PASSIVE_LEVEL, 0, 1);
    TestLastRelease(PASSIVE_LEVEL, 1, 1);
    TestLastRelease(DISPATCH_LEVEL, 0, 1);
    TestAttachedRelease();
    TestCreate(2, 0);
    TestCreate(0, 0);
    TestCreate(0x10002UL, 2);
#endif
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
