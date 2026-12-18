/* Drive the CM's network PDO lifecycle with WDM object and IRP fixtures. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_harness.h"

#include "xhci_types.h"
typedef struct {
    USHORT Size, Version;
    PVOID Context;
    VOID (*InterfaceReference)(PVOID);
    VOID (*InterfaceDereference)(PVOID);
} INTERFACE;
#undef XHCI_HOST_TEST
#if !defined(_WIN64)
#include "../wdm/net/ndisn/rdcu_nc_mbox.h"
#else
#include "../wdm/rdcu_cmnet.h"
#endif

typedef LONG NTSTATUS;
typedef WCHAR *PWCHAR;
typedef unsigned __int64 ULONGLONG;
typedef struct { ULONG LowPart; LONG HighPart; } LARGE_INTEGER;

typedef struct {
    USHORT Version, Size;
    ULONG DeviceD1, DeviceD2, LockSupported, EjectSupported, Removable, DockDevice;
    ULONG UniqueID, SilentInstall, RawDeviceOK, SurpriseRemovalOK, Address, UINumber;
    ULONG DeviceState[7], SystemWake, DeviceWake, D1Latency;
} DEVICE_CAPABILITIES, *PDEVICE_CAPABILITIES;

#define PowerSystemWorking 1
#define PowerSystemSleeping1 2
#define PowerSystemMaximum 7
#define PowerDeviceD0 1
#define PowerDeviceD3 4
#define PowerSystemUnspecified 0
#define PowerDeviceUnspecified 0
#define FIELD_OFFSET offsetof
typedef struct {
    USHORT Length, MaximumLength;
    PWCHAR Buffer;
} UNICODE_STRING, *PUNICODE_STRING;
typedef struct {
    ULONG Data1;
    USHORT Data2, Data3;
    UCHAR Data4[8];
} GUID;
typedef struct {
    UCHAR MajorFunction, MinorFunction;
    struct {
        struct { PDEVICE_CAPABILITIES Capabilities; } DeviceCapabilities;
        struct { ULONG IoControlCode; } DeviceIoControl;
        struct { PVOID Argument1; } Others;
        struct {
            const GUID *InterfaceType;
            USHORT Size, Version;
            INTERFACE *Interface;
            PVOID InterfaceSpecificData;
        } QueryInterface;
    } Parameters;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
typedef int KIRQL;
typedef int KEVENT, *PKEVENT;
#define IO_NO_INCREMENT 0
typedef struct _DEVICE {
    void *DeviceExtension;
    int Refs;
    ULONG Flags;
} *PDEVICE_OBJECT;
typedef struct _IRP {
    struct { NTSTATUS Status; ULONG_PTR Information; } IoStatus;
    IO_STACK_LOCATION Stack;
    int Completed;
} *PIRP;
typedef struct {
    ULONG Count;
    PDEVICE_OBJECT Objects[1];
} DEVICE_RELATIONS, *PDEVICE_RELATIONS;
typedef struct {
    PDEVICE_OBJECT Self, Pdo, Lower;
    int Kind;
} CM_COMMON;
typedef struct _CM_NHI CM_NHI, *PCM_NHI;
typedef struct {
    PCM_NHI Nhi;
    unsigned int Users;
} CM_GATE;
typedef struct {
    CM_COMMON Common;
    CM_GATE Gate;
    KIRQL Lock;
    ULONG Refs, Started, RemoveReceived, RemoveComplete, Reported, Retired, Deleted;
    ULONG RemoveEpoch;
    BOOLEAN Stopped, SurpriseRemoved, InterfaceOpen;
    LONG DeleteClaim, LinkLive;
    ULONG LinkIndex;
    BOOLEAN FinalRemove, ReportAck;
} CM_NETPDO, *PCM_NETPDO;
typedef struct {
    PDEVICE_OBJECT Pdo, Retired;
    ULONG Report, PdoMaking, Ordinal, Fw, Pinned;
    struct _RDCU_MBOX_SLOT *Mailbox, *MailboxWait, *MailboxSlot;
    BOOLEAN MailboxLookedUp, MailboxLookupPending, MailboxAllocLogged, MailboxBusyLogged;
    ULONG MailboxLookupTick, MailboxReportTick, MailboxReportAttempts;
    PCM_NHI OrdinalNext;
    KIRQL Lock;
    ULONG Opened, MaxFrame, WantedStns, Wanted, Up, RingsOn, Closing;
    PCM_NETPDO SessionPdo;
    ULONG SessionGeneration, CloseOwner, CloseUsers;
    BOOLEAN Opening, ApplyingOpen;
    ULONG Applied, AppliedStns, ApplyRequest, ApplyDone;
    KEVENT Ack;
    ULONG Generation, RxTaken, BadPdfLogged, Ring, TxDonePending;
    ULONG MacValid, PeerStns, LinkMbps, Lanes;
    UCHAR Mac[6], PeerMac[6];
    LONG CbActive;
    XHCI_CM_NET_CALLBACKS Cb;
    PVOID ClientContext, TxBufVa[4], RxBufVa[4];
    struct { ULONG Head, Size; } Rx;
    struct { ULONG Head, Size, Completed; } Tx;
    ULONG Res;
    struct {
        ULONG Opens, Closes, TxReaped, TxRefused, TxFrames, TxStale;
        ULONG Passes, RxBadPdf, RxUnheld, RxFrames, RxErrors;
    } Counters;
    KIRQL PdoLock;
    LONG PdoCalls;
    BOOLEAN FinalRemove;
} CM_NET, *PCM_NET;
typedef struct { int unused; } TEST_U4;
typedef struct { BOOLEAN Bound, Failed; } TEST_ICM;
typedef struct { TEST_U4 U4; TEST_ICM Icm; } TEST_BIG;
typedef struct {
    PVOID Context;
    LONG (*RingsUp)(PVOID, ULONG, ULONG, BOOLEAN);
    VOID (*RingsDown)(PVOID, ULONG, BOOLEAN);
    VOID (*Link)(PVOID, ULONG, BOOLEAN, const UCHAR *);
} TBT_ICM_NET, TBT_U4_NET;

struct _CM_NHI {
    CM_COMMON Common;
    CM_NET Net;
    PDEVICE_OBJECT QueryDev;
    ULONG U4On, Stage, PnpStopPending, DevicePower;
    ULONG LiveIds;
    BOOLEAN Suspended;
    TEST_BIG *Big;
    struct { ULONG Value[1]; } Values;
};

#define TRUE 1
#define FALSE 0
#define CM_VAL_NET 0
#define CM_STAGE_ACTIVE 2
#define CM_WORK_NET 512
#define BusRelations 0
#define IRP_MJ_CREATE 0
#define IRP_MJ_CLOSE 2
#define IRP_MJ_INTERNAL_DEVICE_CONTROL 15
#define IRP_MJ_CLEANUP 18
#define IRP_MJ_SYSTEM_CONTROL 23
#define CM_NET_IOCTL_INTERFACE XHCI_CM_NET_IOCTL_INTERFACE
#define STATUS_INVALID_DEVICE_REQUEST (-5L)
#define IRP_MN_START_DEVICE 0
#define IRP_MN_QUERY_REMOVE_DEVICE 1
#define IRP_MN_REMOVE_DEVICE 2
#define IRP_MN_CANCEL_REMOVE_DEVICE 3
#define IRP_MN_STOP_DEVICE 4
#define IRP_MN_QUERY_STOP_DEVICE 5
#define IRP_MN_CANCEL_STOP_DEVICE 6
#define IRP_MN_QUERY_INTERFACE 8
#define IRP_MN_QUERY_CAPABILITIES 9
#define IRP_MN_SURPRISE_REMOVAL 23
#define FILE_DEVICE_BUS_EXTENDER 0x2a
#define CM_KIND_NETPDO 1
#define DO_POWER_PAGABLE 0x2000
#define DO_DEVICE_INITIALIZING 0x80
#define STATUS_SUCCESS 0L
#define STATUS_UNSUCCESSFUL (-1L)
#define STATUS_INSUFFICIENT_RESOURCES (-2L)
#define STATUS_NOT_SUPPORTED (-3L)
#define STATUS_NO_SUCH_DEVICE (-4L)
#define STATUS_RETRY (-5L)
#define NT_SUCCESS(s) ((s) >= 0)

static struct _DEVICE ParentDevice, ChildDevice;
static CM_NHI Parent;
static CM_NETPDO Child;
enum platform { Win95, Win98Fe, Win98Me, NativeNt, WinwdmNt4, UnknownNt, Unclassified, Winwdm98 };

static enum platform Platform;
static ULONG CmHostedNt;
static BOOLEAN CmVmmHosted, CmWin98Fe;
static TEST_BIG Big;
static BOOLEAN QueueNetWorker, RunNetWorker;
static ULONG ActiveWanted, EngineCloses;
static void (*OnApplyWait)(void);
static void (*OnEngineClose)(void);
static void (*OnTxDone)(void);
static int NamedCreates, RaceMinor, QueryCreateAttempts;
static BOOLEAN SkipQueryInterface;
static ULONG AcquireQueries, AcquireIoctls;
static int LinkPresent, LinkCreates, LinkDeletes, TxKicks;
static const WCHAR *LinkTarget;
static ULONG TxNotified;
static int LockDepth, Deletes, Invalidates, VersionReads, RemoveDuringForward;
static int ReplaceRelations, ReturnChild, LastRemoveCompleted, StartDuringRemove;
static int LowerPreservesStatus, FailAllocation, StartDuringForward;
static NTSTATUS ForwardStatus;
static int ForwardCalls, SyncForwardCalls, CreateCalls, RefsAtLateRemove;
static ULONG ClockMs, DropRefAt;
#if !defined(_WIN64)
static ULONG AbandonAt, DrainCallbackAt;
static RDCU_MBOX_SLOT *HandoverSlot;
#endif
static int StartAtReap, EnterAtReap, ReapProbeSeen;
static void start_child(void);
static PCM_NHI cmNetEnter(PCM_NETPDO pdo);
#if !defined(_WIN64)
static BOOLEAN cmNetCbEnter(PCM_NET net, XHCI_CM_NET_CALLBACKS *cb, PVOID *context);
static VOID cmNetCbLeave(PCM_NET net);
#endif
static int RefsBeforeReap, ProbeReapSyncForward, ProbeReapAllocationFailure;
static int ReapAllocationChecks;
static int RemoveCompleteOnEntry;
static KIRQL cmNetOrdinalLock;
static PCM_NHI cmNetOrdinals;
static LONG cmNetSerial; /* Used by the extracted cmNetName. */
static struct _DEVICE DriverDevice;
#define CmDriverObject (&DriverDevice)
static ULONG QueuedWork;
static void (*OnInvalidate)(void);
static void (*OnUnlink)(void);

static void KeAcquireSpinLock(KIRQL *lock, KIRQL *old)
{
    /* Model dispatch or gate entry after the probe and before the lock. */
    if (ReapProbeSeen && StartAtReap && lock == &Parent.Net.PdoLock) {
        StartAtReap = 0;
        start_child();
    }
    if (ReapProbeSeen && EnterAtReap) {
        EnterAtReap = 0;
        CHECK(cmNetEnter(&Child) == &Parent, "a new user can enter before final rundown");
    }
    CHECK(*lock == 0 && (LockDepth == 0 ||
          (LockDepth == 1 && Parent.Net.PdoLock == 1 &&
           (lock == &Parent.Net.Lock || lock == &Child.Lock || (Parent.Net.Pdo != NULL &&
            lock == &((PCM_NETPDO)Parent.Net.Pdo->DeviceExtension)->Lock))) ||
          (LockDepth == 2 && Parent.Net.PdoLock == 1 && lock == &Parent.Net.Lock)),
          "take the parent PDO lock, child lock and session lock in order");
    *old = LockDepth;
    *lock = ++LockDepth;
}

static void KeReleaseSpinLock(KIRQL *lock, KIRQL old)
{
    CHECK(*lock == LockDepth && old == LockDepth - 1, "release the acquired lock");
    *lock = 0;
    LockDepth--;
}

#define InterlockedIncrement(p) (++*(p))
#define InterlockedDecrement(p) (--*(p))
#define ObReferenceObject(dev) ((void)++(dev)->Refs)
#define ObDereferenceObject(dev) ((void)--(dev)->Refs)
#define IoSkipCurrentIrpStackLocation(irp) ((void)(irp))
static NTSTATUS IoCallDriver(PDEVICE_OBJECT lower, PIRP irp)
{
    (void)lower;
    ForwardCalls++;
    if (ProbeReapAllocationFailure) {
        CHECK(ChildDevice.Refs == RefsBeforeReap,
              "allocation failure drops the reap reference before IoCallDriver");
    }
    return irp->IoStatus.Status;
}

static void *CmAlloc(size_t bytes)
{
    if (ProbeReapAllocationFailure) {
        CHECK(ChildDevice.Refs == RefsBeforeReap + 1,
              "allocation failure sees the held reap reference");
        ReapAllocationChecks++;
    }
    return FailAllocation ? NULL : malloc(bytes);
}
#define CmFree free
#define CmZero(ptr, size) memset(ptr, 0, size)
#define IoGetCurrentIrpStackLocation(irp) (&(irp)->Stack)
static unsigned MailboxMissingLogs, MailboxBusyLogs, MailboxAllocLogs;
static unsigned MailboxWhyLogs;
static ULONG MailboxWhy;
static const char *SerialLog;
static ULONG SerialLogHigh;

static void CmLogNote(PCM_NHI nhi, const char *action, ULONG value)
{
    if (!strcmp(action, "cm.net.close.busy")) {
        CHECK(FALSE, "callback drain did not finish");
        exit(1);
    } else if (!strcmp(action, "cm.net.mbox.none")) {
        ++MailboxMissingLogs;
        CHECK(value == nhi->Net.Ordinal, "missing mailbox log retains the ordinal");
    } else if (!strcmp(action, "cm.net.mbox.why")) {
        ++MailboxWhyLogs;
        MailboxWhy = value;
        CHECK(MailboxWhyLogs == MailboxMissingLogs, "reason follows the missing mailbox log");
    } else if (!strcmp(action, "cm.net.mbox.busy")) {
        ++MailboxBusyLogs;
    } else if (!strcmp(action, "cm.net.mbox.alloc")) {
        ++MailboxAllocLogs;
    } else if (!strncmp(action, "cm.net.dsn", sizeof("cm.net.dsn") - 1)) {
        SerialLog = action;
        SerialLogHigh = value;
    }
}
#define RdcuPlatIsVmm() (Platform == Win95 || Platform == Win98Fe || \
                         Platform == Win98Me || Platform == Winwdm98)
#define RdcuPlatIsNt() (!RdcuPlatIsVmm() && Platform != Unclassified)
#define KeInitializeSpinLock(lock) ((void)0)
#define KeInitializeEvent(event, kind, value) ((void)0)
#define KeInitializeDpc(dpc, routine, context) ((void)0)
#define KeInitializeTimer(timer) ((void)0)
static BOOLEAN RdcuCoexNtMajor(ULONG *major)
{
    CHECK(!LockDepth, "read NT major outside spin locks");
    VersionReads++;
    if (Platform == UnknownNt) {
        return FALSE;
    }
    *major = Platform == NativeNt ? 5 : 4;
    return TRUE;
}

static void remove_child(void);

static int name_is(const UNICODE_STRING *name, const WCHAR *expected)
{
    size_t i;

    for (i = 0; expected[i] != 0 && name->Buffer[i] == expected[i]; i++) {
    }
    return !expected[i] && !name->Buffer[i] && name->Length == i * sizeof(WCHAR);
}

static NTSTATUS IoDeleteSymbolicLink(UNICODE_STRING *name)
{
    CHECK(!LockDepth && name_is(name, L"\\DosDevices\\RdcuCmNet12"),
          "delete the stable ordinal alias outside spin locks");
    LinkPresent = 0;
    LinkDeletes++;
    if (OnUnlink != NULL) {
        OnUnlink();
    }
    return STATUS_SUCCESS;
}

static NTSTATUS IoCreateSymbolicLink(UNICODE_STRING *name, UNICODE_STRING *target)
{
    CHECK(!LockDepth && !LinkPresent &&
          name_is(name, L"\\DosDevices\\RdcuCmNet12") &&
          name_is(target, LinkTarget),
          "replace an existing ordinal alias with the current PDO target");
    LinkCreates++;
    LinkPresent = 1;
    return STATUS_SUCCESS;
}

static NTSTATUS IoCreateDevice(void *driver, size_t size, UNICODE_STRING *name,
                               ULONG type, ULONG flags, BOOLEAN exclusive,
                               PDEVICE_OBJECT *obj)
{
    CHECK(driver == CmDriverObject && size == sizeof(Child) && (name == NULL || name->Length != 0) &&
          type == FILE_DEVICE_BUS_EXTENDER && !flags && !exclusive && !LockDepth,
          "create the network PDO outside spin locks");
    CreateCalls++;
    if (name != NULL) {
        NamedCreates++;
        if (Platform == Win95) {
            return STATUS_NOT_SUPPORTED;
        }
    }
    ChildDevice.DeviceExtension = &Child;
    ChildDevice.Flags = DO_DEVICE_INITIALIZING;
    ChildDevice.Refs = 1;
    *obj = &ChildDevice;
    return STATUS_SUCCESS;
}

static void IoDeleteDevice(PDEVICE_OBJECT obj)
{
    CHECK(obj == &ChildDevice && obj->Refs > 0 && !LockDepth, "delete held object outside spin locks");
    CHECK(Child.Deleted && Child.DeleteClaim == 1, "delete through a single claim");
    CHECK(Parent.Net.Pdo != obj && Parent.Net.Retired != obj, "unlink the PDO before IoDeleteDevice");
    Deletes++;
}

static void IoInvalidateDeviceRelations(PDEVICE_OBJECT obj, int kind)
{
    CHECK(obj == &ParentDevice && kind == BusRelations && !LockDepth, "ask the parent outside spin locks");
    CHECK(!Child.Gate.Users, "invalidate after leaving the PDO gate");
    if (Parent.Net.FinalRemove || Parent.Net.PdoCalls != 0) {
        CHECK(Parent.Net.PdoCalls == 1 && !Parent.Net.Retired && !Parent.Net.PdoMaking,
              "remove-path replacement asks with an NHI hold and the slot clear");
    } else {
        CHECK(!Parent.Net.PdoCalls, "later-answer invalidation follows release of the REMOVE hold");
    }
    CHECK(!Child.RemoveComplete || LastRemoveCompleted, "invalidate after completing REMOVE");
    Invalidates++;
    if (OnInvalidate != NULL) {
        OnInvalidate();
    }
}

static NTSTATUS CmForwardSync(CM_COMMON *common, PIRP irp)
{
    CHECK(common == &Parent.Common && !LockDepth && !irp->Completed, "finish forwarding before retiring");
    ForwardCalls++;
    SyncForwardCalls++;
    if (ProbeReapSyncForward) {
        CHECK(ChildDevice.Refs == RefsBeforeReap + 1,
              "lower relations answer sees the held reap reference");
    }
    if (RemoveDuringForward) {
        RemoveDuringForward = 0;
        remove_child();
        CHECK(!Deletes, "REMOVE during the lower answer keeps the PDO");
    }
    if (StartDuringForward) {
        StartDuringForward = 0;
        start_child();
        remove_child();
    }
    if (ReplaceRelations) {
        PDEVICE_RELATIONS rel;

        free((void *)irp->IoStatus.Information);
        rel = (PDEVICE_RELATIONS)malloc(sizeof(*rel));
        if (rel == NULL) {
            exit(2);
        }
        rel->Count = (ULONG)ReturnChild;
        rel->Objects[0] = &ChildDevice;
        irp->IoStatus.Information = (ULONG_PTR)rel;
    }
    return LowerPreservesStatus ? irp->IoStatus.Status : ForwardStatus;
}

static NTSTATUS CmCompleteIrp(PIRP irp, NTSTATUS status, ULONG_PTR info)
{
    CHECK(!LockDepth && !irp->Completed, "complete once outside spin locks");
    if (irp->Stack.MinorFunction == IRP_MN_REMOVE_DEVICE) {
        if (RefsAtLateRemove != 0) {
            CHECK(ChildDevice.Refs == RefsAtLateRemove,
                  "a late REMOVE on a referenced deleted PDO takes no removal hold");
        }
        CHECK(Child.RemoveComplete == (ULONG)RemoveCompleteOnEntry,
              "publish REMOVE only after completing this IRP");
        LastRemoveCompleted = 1;
        if (StartDuringRemove) {
            StartDuringRemove = 0;
            start_child();
        }
    }
    irp->Completed = 1;
    irp->IoStatus.Status = status;
    irp->IoStatus.Information = info;
    return status;
}

static PCM_NHI cmNetEnter(PCM_NETPDO pdo)
{
    PCM_NHI nhi;
    KIRQL irql;

    KeAcquireSpinLock(&pdo->Lock, &irql);
    nhi = pdo->Gate.Nhi;
    if (nhi != NULL) {
        pdo->Gate.Users++;
    }
    KeReleaseSpinLock(&pdo->Lock, irql);
    return nhi;
}

static void cmNetLeave(PCM_NETPDO pdo)
{
    KIRQL irql;

    KeAcquireSpinLock(&pdo->Lock, &irql);
    CHECK(pdo->Gate.Users != 0, "leave a held gate reference");
    pdo->Gate.Users--;
    KeReleaseSpinLock(&pdo->Lock, irql);
}

static void CmNetrGateClose(CM_GATE *gate, BOOLEAN own)
{
    gate->Nhi = NULL;
    if (own) {
        CHECK(gate->Users != 0, "close with a held gate reference");
        gate->Users--;
    }
}

static BOOLEAN CmNetrGateIdle(const CM_GATE *gate)
{
    if (StartAtReap || EnterAtReap) {
        ReapProbeSeen = 1;
    }
    return gate->Users == 0;
}
#define cmNetTick() ClockMs
#define cmNetSinceMs(start) (ClockMs - (start))

static void cmNetSleepMs(ULONG ms)
{
    if (LockDepth || ms != 1) {
        CHECK(FALSE, "rundown sleeps one millisecond outside spin locks");
    }
    ClockMs += ms;
    if (ClockMs == DropRefAt) {
        Child.Refs = 0;
    }
#if !defined(_WIN64)
    if (ClockMs == AbandonAt) {
        RDCU_MBOX_SLOT *slot = Parent.Net.Mailbox;

        /* Withdraw has unpublished the pointer but still has the slot. */
        CHECK(slot == NULL && HandoverSlot->State == RDCU_MBOX_REVOKED,
              "handover arrives during the revoke wait");
        HandoverSlot->Owner = 0xFFFFFFFFUL;
        HandoverSlot = NULL;
    }
    if (ClockMs == DrainCallbackAt) {
        CHECK(Parent.Net.Mailbox->State == RDCU_MBOX_CLAIMED &&
              Parent.Net.Mailbox->OpenDoneSeq != Parent.Net.Mailbox->OpenReqSeq &&
              Child.Refs == 2, "publisher drains the racing Open before taking a new table reference");
        cmNetCbLeave(&Parent.Net);
    }
#endif
}

static ULONG cmNetStns(PCM_NHI nhi, ULONG maxFrame)
{
    (void)nhi;
    return maxFrame;
}

NTSTATUS CmNetPdoPnp(PCM_NETPDO pdo, PIRP irp);
NTSTATUS CmNetPdoOther(PCM_NETPDO pdo, PIRP irp);

VOID CmNhiNetWork(PCM_NHI nhi);

static BOOLEAN CmThrQueue(PCM_NHI nhi, ULONG work, PIRP irp)
{
    CHECK(nhi == &Parent && !LockDepth && work == CM_WORK_NET && irp == NULL,
          "queue NET work without a lock or an IRP");
    if (QueueNetWorker) {
        QueuedWork |= work;
    }
    return QueueNetWorker;
}

static void KeClearEvent(PKEVENT event)
{
    CHECK(LockDepth && event == &Parent.Net.Ack, "clear the event under the net lock");
    *event = 0;
}

static void KeSetEvent(PKEVENT event, int increment, BOOLEAN wait)
{
    CHECK(LockDepth && event == &Parent.Net.Ack && !increment && !wait,
          "signal the event under the net lock");
    *event = 1;
}

static BOOLEAN CmWaitEventMs(PKEVENT event, ULONG ms)
{
    CHECK(!LockDepth && event == &Parent.Net.Ack && ms == 50,
          "wait for the worker outside spin locks");
    if (OnApplyWait) {
        void (*hook)(void) = OnApplyWait;
        OnApplyWait = NULL;
        hook();
    }
    if (RunNetWorker) {
        CmNhiNetWork(&Parent);
    } else {
        ClockMs += ms;
    }
    return (BOOLEAN)*event;
}

static BOOLEAN cmU4Contained(PCM_NHI nhi)
{
    CHECK(nhi == &Parent && !LockDepth, "read containment outside spin locks");
    return FALSE;
}

static BOOLEAN TbtU4NetIdentity(TEST_U4 *u4, UCHAR *mac)
{
    (void)u4;
    (void)mac;
    return FALSE;
}

static BOOLEAN TbtIcmNetIdentity(TEST_ICM *icm, UCHAR *mac)
{
    (void)icm;
    (void)mac;
    return FALSE;
}

static VOID TbtU4NetWanted(TEST_U4 *u4, BOOLEAN wanted, ULONG stns)
{
    CHECK(u4 == &Big.U4 && !LockDepth && (wanted || !stns),
          "apply the request at the engine outside spin locks");
    if (!wanted) {
        ++EngineCloses;
        if (OnEngineClose) {
            OnEngineClose();
        }
    }
    ActiveWanted = wanted;
#if !defined(_WIN64)
    if (wanted && HandoverSlot != NULL && !AbandonAt) {
        XHCI_CM_NET_CALLBACKS callbacks;
        PVOID context;
        KIRQL irql;

        HandoverSlot->CloseReqSeq++;
        HandoverSlot->Owner = 0xFFFFFFFFUL;
        HandoverSlot = NULL;
        KeAcquireSpinLock(&Parent.Net.Lock, &irql);
        CHECK(cmNetCbEnter(&Parent.Net, &callbacks, &context),
              "the selected Open lets the callback take a reference before handover");
        KeReleaseSpinLock(&Parent.Net.Lock, irql);
    }
#endif
}

static VOID TbtIcmNetWanted(TEST_ICM *icm, BOOLEAN wanted, ULONG stns)
{
    CHECK(icm == &Big.Icm, "apply to the bound firmware engine");
    TbtU4NetWanted(&Big.U4, wanted, stns);
}
#define CM_NETR_RX_NONE 0
#define CM_NETR_RX_BAD_PDF 1
#define TBT_RX_RING(ring) (ring)
#define TBT_TX_RING(ring) (ring)
#define TBT_RING_PROD_SHIFT 16
#define CM_NETR_REL_POST 1
#define TBT_RING_INDEX 0
#define CmNetrRxRepost(rx, slot, valid) ((void)(rx), (void)(slot), (void)(valid))
#define CmNetrRxConsumer(rx) ((rx)->Head)
#define cmNetWr(nhi, index, val) ((void)(nhi), (void)(index), (void)(val))

static ULONG CmNetrRxTake(void *ring, ULONG slot, ULONG *len, ULONG *flags)
{
    (void)ring;
    (void)slot;
    *len = *flags = 0;
    return CM_NETR_RX_NONE;
}

static ULONG CmNetrTxReap(void *ring)
{
    ULONG count = Parent.Net.Tx.Completed;
    CHECK(ring == &Parent.Net.Tx && LockDepth, "reap TX under the net lock");
    Parent.Net.Tx.Completed = 0;
    return count;
}

static ULONG CmNetrReserve(void *ring, ULONG *res, ULONG gen, ULONG count, ULONG *first)
{
    CHECK(ring == &Parent.Net.Tx && res == &Parent.Net.Res && gen == Parent.Net.Generation,
          "reserve the current ring");
    *first = Parent.Net.Tx.Head;
    *res = count;
    return count;
}

static ULONG CmNetrRelease(ULONG *res, ULONG gen, ULONG tokenGen, ULONG first,
                           ULONG count)
{
    CHECK(res == &Parent.Net.Res && LockDepth, "release TX under the net lock");
    if (gen == tokenGen && first == Parent.Net.Tx.Head && count == *res) {
        *res = 0;
        return CM_NETR_REL_POST;
    }
    return 0;
}

static VOID CmNetrTxPost(void *ring, ULONG slot, ULONG length)
{
    CHECK(ring == &Parent.Net.Tx && LockDepth && slot < Parent.Net.Tx.Size &&
          length >= XHCI_CM_NET_FRAME_MIN, "post a valid frame under the net lock");
}

static VOID cmNetKick(PCM_NET net)
{
    CHECK(net == &Parent.Net && LockDepth, "queue the DPC under the net lock");
    TxKicks++;
}

#define CM_NET_CB_WAIT_MS 5000UL
typedef UCHAR *PUCHAR;
typedef ULONG *PULONG;

static void cmNetResWait(PCM_NHI nhi)
{
    CHECK(nhi == &Parent && !LockDepth, "run down reservations without a lock");
}

#if !defined(_WIN64)
#define RtlCopyMemory(dest, src, bytes) memcpy(dest, src, bytes)
static RDCU_MBOX FakeMailbox;
static unsigned MailboxLookups;
static BOOLEAN MailboxMissing, MailboxDdbMissing;

static RDCU_MBOX *cmNetMboxGetBox(UCHAR *thunk, BOOLEAN *ddbFound)
{
    CHECK(!LockDepth && thunk[0] == 0xCD, "run the allocated thunk outside the PDO lock");
    ++MailboxLookups;
    *ddbFound = (BOOLEAN)!MailboxDdbMissing;
    return MailboxMissing ? NULL : &FakeMailbox;
}

static RDCU_U32 cmMboxRead(volatile RDCU_U32 *field)
{
    return *field;
}

static RDCU_U32 cmMboxWrite(volatile RDCU_U32 *field, RDCU_U32 value)
{
    RDCU_U32 prior = *field;

    *field = value;
    return prior;
}

#include "../wdm/cm/rdcu_cm_mbox.h"
#endif

static VOID NTAPI cmNetTxAbort(PVOID context, const XHCI_CM_NET_TOKEN *token)
{
    (void)context;
    (void)token;
    CHECK(0, "no direct abort in the lifetime fixture");
}

static VOID NTAPI cmNetLog(PVOID context, const char *label, ULONG value)
{
    (void)context;
    (void)label;
    (void)value;
}

static NTSTATUS netCmIfAsk(PDEVICE_OBJECT lower, BOOLEAN ioctl,
                           PXHCI_CM_NET_INTERFACE table);

static LARGE_INTEGER SystemTime;
static const ULONG TickLow = 1234;
static unsigned SystemTimeReads, TickReads, SerialWrites;
static BOOLEAN DsnReadable;
static ULONG SerialLow, SerialHigh;

static VOID KeQuerySystemTime(LARGE_INTEGER *time)
{
    CHECK(!LockDepth, "read system time outside the net lock");
    *time = SystemTime;
    ++SystemTimeReads;
}

static VOID KeQueryTickCount(LARGE_INTEGER *ticks)
{
    ticks->LowPart = TickLow;
    ticks->HighPart = 0;
    ++TickReads;
}

static ULONG CmCfgRead32(PCM_NHI nhi, ULONG offset)
{
    CHECK(!LockDepth, "read PCI configuration outside the net lock");
    switch (offset) {
    case 0: return nhi->LiveIds;
    case 0x100: return DsnReadable ? 0x00010003UL : 0xFFFFFFFFUL;
    case 0x104: return 0x01234567UL;
    case 0x108: return 0x89ABCDEFUL;
    default: CHECK(FALSE, "unexpected PCI configuration offset"); return 0;
    }
}

static LONG cmNetRingsUp(PVOID context, ULONG port, ULONG ring, BOOLEAN e2e)
{
    (void)context;
    (void)port;
    (void)ring;
    (void)e2e;
    return 0;
}

static VOID cmNetRingsDown(PVOID context, ULONG port, BOOLEAN lost)
{
    (void)context;
    (void)port;
    (void)lost;
}

static VOID cmNetLink(PVOID context, ULONG port, BOOLEAN up, const UCHAR *mac)
{
    (void)context;
    (void)port;
    (void)up;
    (void)mac;
}

static VOID TbtIcmSetNet(TEST_ICM *icm, const TBT_ICM_NET *ops)
{
    CHECK(icm == &Big.Icm && ops && ops->Context == &Parent && !LockDepth,
          "bind network operations to the firmware connection manager");
}

static VOID TbtU4SetNet(TEST_U4 *u4, const TBT_U4_NET *ops)
{
    (void)u4;
    (void)ops;
    CHECK(FALSE, "the firmware binding does not configure the software engine");
}

static VOID TbtIcmSetNetSerial(TEST_ICM *icm, ULONG lo, ULONG hi)
{
    CHECK(icm == &Big.Icm && !LockDepth, "set the firmware serial outside the net lock");
    SerialLow = lo;
    SerialHigh = hi;
    ++SerialWrites;
}

#include "test_cm_pdo_lifetime.inc"

static NTSTATUS netCmIfAsk(PDEVICE_OBJECT lower, BOOLEAN ioctl,
                           PXHCI_CM_NET_INTERFACE table)
{
    struct _IRP irp;

    CHECK(lower == &ChildDevice, "both acquisition routes address the same child");
    memset(&irp, 0, sizeof(irp));
    memset(table, 0, sizeof(*table));
    if (ioctl) {
        AcquireIoctls++;
        table->Header.Size = sizeof(*table);
        table->Header.Version = XHCI_CM_NET_VERSION;
        irp.Stack.MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
        irp.Stack.Parameters.DeviceIoControl.IoControlCode = XHCI_CM_NET_IOCTL_INTERFACE;
        irp.Stack.Parameters.Others.Argument1 = table;
        return CmNetPdoOther(&Child, &irp);
    }
    AcquireQueries++;
    if (SkipQueryInterface) {
        return STATUS_NOT_SUPPORTED;
    }
    irp.Stack.MinorFunction = IRP_MN_QUERY_INTERFACE;
    irp.Stack.Parameters.QueryInterface.InterfaceType = &cmNetGuid;
    irp.Stack.Parameters.QueryInterface.Version = XHCI_CM_NET_VERSION;
    irp.Stack.Parameters.QueryInterface.Size = sizeof(*table);
    irp.Stack.Parameters.QueryInterface.Interface = &table->Header;
    return CmNetPdoPnp(&Child, &irp);
}

static void reset_parent(enum platform platform)
{
    memset(&Parent, 0, sizeof(Parent));
    memset(&Child, 0, sizeof(Child));
    memset(&ChildDevice, 0, sizeof(ChildDevice));
    Parent.Common.Pdo = &ParentDevice;
    Platform = platform;
    CmVmmHosted = platform == Win95;
    CmWin98Fe = platform == Win98Fe;
    memset(&Big, 0, sizeof(Big));
    Parent.Big = &Big;
    Parent.DevicePower = PowerDeviceD0;
    ActiveWanted = EngineCloses = 0;
    TxNotified = 0;
    TxKicks = 0;
    QueueNetWorker = RunNetWorker = TRUE;
    OnApplyWait = OnEngineClose = OnTxDone = NULL;
    NamedCreates = RaceMinor = QueryCreateAttempts = 0;
    SkipQueryInterface = FALSE;
    AcquireQueries = AcquireIoctls = 0;
    CmHostedNt = platform == WinwdmNt4;
    Parent.Net.Ordinal = 12;
    LinkPresent = 1;
    LinkCreates = LinkDeletes = 0;
    LinkTarget = L"\\Device\\RdcuCmNet1";
    cmNetSerial = 0;
    LockDepth = Deletes = Invalidates = VersionReads = 0;
    ForwardCalls = SyncForwardCalls = CreateCalls = RefsAtLateRemove = 0;
    ReplaceRelations = ReturnChild = RemoveDuringForward = LastRemoveCompleted = StartDuringRemove = 0;
    RefsBeforeReap = ProbeReapSyncForward = ProbeReapAllocationFailure = 0;
    ReapAllocationChecks = 0;
    ClockMs = DropRefAt = 0;
#if !defined(_WIN64)
    AbandonAt = DrainCallbackAt = 0;
    HandoverSlot = NULL;
#endif
    StartAtReap = EnterAtReap = ReapProbeSeen = 0;
    QueuedWork = 0;
    OnInvalidate = OnUnlink = NULL;
    DriverDevice.Refs = 0;
    LowerPreservesStatus = FailAllocation = StartDuringForward = 0;
    ForwardStatus = STATUS_SUCCESS;
    CmNetInit(&Parent);
}

static void reset_pdo(enum platform platform)
{
    reset_parent(platform);
    Parent.Net.Report = 1;
    Parent.Net.Pdo = cmNetPdoCreate(&Parent);
    CHECK(Parent.Net.Pdo == &ChildDevice && Child.FinalRemove == (platform == NativeNt),
          "creation propagates the selected final-REMOVE rule");
    CreateCalls = 0;
    Child.Reported = 1;
}

static void start_child(void)
{
    struct _IRP irp;

    memset(&irp, 0, sizeof(irp));
    irp.Stack.MinorFunction = IRP_MN_START_DEVICE;
    CHECK(CmNetPdoPnp(&Child, &irp) == STATUS_SUCCESS && irp.Completed &&
          Child.Started && !Child.RemoveReceived, "START succeeds");
}

static void remove_child(void)
{
    struct _IRP irp;

    memset(&irp, 0, sizeof(irp));
    irp.Stack.MinorFunction = IRP_MN_REMOVE_DEVICE;
    LastRemoveCompleted = 0;
    RemoveCompleteOnEntry = Child.RemoveComplete;
    CHECK(CmNetPdoPnp(&Child, &irp) == STATUS_SUCCESS && irp.Completed, "REMOVE succeeds");
    CHECK(Parent.Net.PdoCalls == 0 && Child.Gate.Users == 0, "REMOVE releases all temporary holds");
}

static NTSTATUS query_relations(NTSTATUS status, int incomingChild)
{
    struct _IRP irp;
    NTSTATUS result;

    memset(&irp, 0, sizeof(irp));
    if (incomingChild) {
        PDEVICE_RELATIONS rel = (PDEVICE_RELATIONS)malloc(sizeof(*rel));

        if (rel == NULL) {
            exit(2);
        }
        rel->Count = 1;
        rel->Objects[0] = &ChildDevice;
        irp.IoStatus.Information = (ULONG_PTR)rel;
    }
    irp.Stack.MinorFunction = -1;
    irp.IoStatus.Status = LowerPreservesStatus ? STATUS_NOT_SUPPORTED : status;
    ForwardStatus = status;
    result = CmNetBusRelations(&Parent, &irp);
    free((void *)irp.IoStatus.Information);
    return result;
}

static void relations(NTSTATUS status)
{
    CHECK(query_relations(status, FALSE) == status, "read the parent's relations status");
}

static void expect_network_relation(int present)
{
    struct _IRP irp;
    PDEVICE_RELATIONS rel;

    memset(&irp, 0, sizeof(irp));
    irp.Stack.MinorFunction = -1;
    CHECK(CmNetBusRelations(&Parent, &irp) == STATUS_SUCCESS,
          "the BusRelations request succeeds");
    rel = (PDEVICE_RELATIONS)irp.IoStatus.Information;
    if (present) {
        CHECK(irp.Completed && rel != NULL && rel->Count == 1 &&
              rel->Objects[0] == &ChildDevice && Child.Reported && ChildDevice.Refs == 2,
              "BusRelations publishes exactly one referenced network PDO");
        if (rel != NULL && rel->Count == 1 && rel->Objects[0] == &ChildDevice) {
            ObDereferenceObject(&ChildDevice);
        }
    } else {
        CHECK(rel == NULL || rel->Count == 0, "BusRelations returns no network PDO");
    }
    free(rel);
}

/* Model the registry snapshot taken in cmNhiStart before its PnP half
 * calls CmNetStarted. The fake kernel does not run the NHI worker. */
static void start_network_parent(ULONG registryNet)
{
    Parent.Values.Value[CM_VAL_NET] = registryNet;
    Parent.Stage = CM_STAGE_ACTIVE;
    CmNetStarted(&Parent);
}

static void check_network_start(void)
{
    CHECK(CreateCalls == 1 && Parent.Net.Pdo == &ChildDevice && Parent.Net.Report == 1 &&
          !Child.Reported && !(ChildDevice.Flags & DO_DEVICE_INITIALIZING),
          "mode one creates a ready PDO and marks it for reporting");
    CHECK(Invalidates == 1, "start invalidates the parent's BusRelations once");
    expect_network_relation(TRUE);
    CHECK(CreateCalls == 1 && Invalidates == 1,
          "BusRelations keeps the same PDO and sends no further invalidation");
}

static void network_report_cases(enum platform platform)
{
    ULONG registryNet;

    reset_parent(platform);
    Parent.U4On = TRUE;
    start_network_parent(1);
    check_network_start();

    reset_parent(platform);
    Parent.Net.Fw = TRUE;
    start_network_parent(1);
    check_network_start();

    reset_parent(platform);
    Parent.U4On = TRUE;
    registryNet = 0;
    start_network_parent(registryNet);
    CHECK(!CreateCalls && !Parent.Net.Pdo && !Parent.Net.Report && !Invalidates,
          "mode zero starts without a PDO or an invalidation");
    expect_network_relation(FALSE);

    registryNet = 1;
    CHECK(Parent.Values.Value[CM_VAL_NET] == 0,
          "a registry edit leaves the running NHI's start snapshot at zero");
    expect_network_relation(FALSE);
    CHECK(!CreateCalls && !Parent.Net.Pdo && !Parent.Net.Report && !Invalidates,
          "BusRelations with the old snapshot neither creates nor invalidates");

    /* Model stop followed by a new start with a fresh snapshot. */
    Parent.Stage = 0;
    expect_network_relation(FALSE);
    start_network_parent(registryNet);
    check_network_start();
}

static void remove_then_omit(enum platform platform, const char *endCheck)
{
    int retiredOnOmission;

    reset_pdo(platform);
    Parent.Net.Report = 0;
    remove_child();
    CHECK(Deletes == 0 && Parent.Net.Pdo == &ChildDevice && !Child.Retired,
          "REMOVE before successful omission keeps the reported PDO");
    relations(STATUS_UNSUCCESSFUL);
    CHECK(Parent.Net.Pdo == &ChildDevice && !Child.Retired, "failed answer leaves the current PDO");
    relations(STATUS_SUCCESS);
    retiredOnOmission = Deletes == 0 && Parent.Net.Retired == &ChildDevice && Child.Retired;
    CHECK(retiredOnOmission, "successful omission moves the PDO to retired");

    if (platform == NativeNt) {
        relations(STATUS_SUCCESS);
        CHECK(Deletes == 0, "native NT retired PDO still waits for final REMOVE");
        Parent.Net.Report = 1;
        remove_child();
        CHECK(Invalidates == 1, "native final REMOVE asks for a replacement");
    } else {
        CHECK(Child.RemoveComplete && Invalidates == 1, "omission asks for a later answer");
        Child.Refs = 1;
        relations(STATUS_SUCCESS);
        CHECK_EQ(ClockMs, CM_NET_REF_WAIT_MS, "a held reference runs down to the production timeout");
        CHECK(Deletes == 0 && Parent.Net.Retired == &ChildDevice && Child.Gate.Nhi == &Parent,
              "rundown timeout keeps the retired PDO and its gate open");
        CHECK(Invalidates == 1, "rundown timeout sends no extra invalidation");
        DropRefAt = ClockMs + 2;
        relations(STATUS_SUCCESS);
        CHECK_EQ(ClockMs, DropRefAt, "a later query reaps when the reference drains");
    }
    CHECK(retiredOnOmission && Deletes == 1 && !Parent.Net.Pdo && !Parent.Net.Retired, endCheck);
    remove_child();
    CHECK(Deletes == 1, "late REMOVE cannot delete the old PDO again");
    CHECK(VersionReads == (platform != Win98Me), "read NT major once and skip the probe on 98/ME");
}

static void parent_remove(enum platform platform, int retired, int removed,
                          int reported, const char *endCheck)
{
    int deletedAtTeardown = removed || !reported;
    int refs;

    reset_pdo(platform);
    Child.Reported = (ULONG)reported;
    if (removed) {
        remove_child();
    }
    if (retired) {
        Parent.Net.Report = 0;
        relations(STATUS_SUCCESS);
        CHECK(!Deletes && Parent.Net.Retired == &ChildDevice,
              "parent teardown starts with a retired PDO");
    }
    refs = ChildDevice.Refs;
    CmNetRemove(&Parent);
    CHECK(!Parent.Net.Pdo && !Parent.Net.Retired && !Parent.Net.Report &&
          !Child.Gate.Nhi && ChildDevice.Refs == refs &&
          Deletes == deletedAtTeardown && Child.Deleted == (ULONG)deletedAtTeardown,
          endCheck);
    remove_child();
    remove_child();
    CHECK(Deletes == (deletedAtTeardown || platform == NativeNt) &&
          Child.RemoveReceived == (ULONG)(reported || removed) &&
          Child.DeleteClaim == Deletes && ChildDevice.Refs == refs,
          "subsequent REMOVEs delete only a native orphan and never delete twice");
}

static VOID NTAPI link_change(PVOID context, BOOLEAN up)
{
    (void)context;
    (void)up;
}

static VOID NTAPI rx(PVOID context, const VOID *buf, ULONG bytes, ULONG flags)
{
    (void)context;
    (void)buf;
    (void)bytes;
    (void)flags;
}

static VOID NTAPI tx_done(PVOID context, ULONG count)
{
    CHECK(context == &Parent && !LockDepth, "TX completion outside locks");
    TxNotified += count;
    if (OnTxDone) {
        OnTxDone();
    }
}

static void ordinal_cases(void)
{
    CM_NHI first, second, third;

    Platform = WinwdmNt4;
    CmHostedNt = 1;
    CmNetOrdinalInit();
    CmNetOrdinalTake(&first);
    CmNetOrdinalTake(&second);
    CHECK(first.Net.Ordinal == 0 && second.Net.Ordinal == 1,
          "the ordinals start at zero and each live NHI has its own");
    CmNetOrdinalRelease(&first);
    CmNetOrdinalTake(&third);
    CHECK(third.Net.Ordinal == 0 && second.Net.Ordinal == 1,
          "a new NHI fills the gap without renumbering a live NHI");
    CmNetOrdinalRelease(&second);
    CmNetOrdinalRelease(&third);
    CHECK(cmNetOrdinals == NULL && LockDepth == 0, "ordinal release leaves no NHI hold");
}

static LONG open_pnp_interface(const XHCI_CM_NET_INTERFACE *table)
{
    XHCI_CM_NET_CALLBACKS callbacks;
    XHCI_CM_NET_CONFIG config;

    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.Size = sizeof(callbacks);
    callbacks.LinkChange = link_change;
    callbacks.Receive = rx;
    callbacks.TxDone = tx_done;
    config.Size = sizeof(config);
    config.MaxFrame = 1514;
    return table->Open(table->Header.Context, &callbacks, &Parent, &config);
}

static void revoke_child(UCHAR minor)
{
    struct _IRP irp;

    memset(&irp, 0, sizeof(irp));
    irp.Stack.MinorFunction = minor;
    CHECK(CmNetPdoPnp(&Child, &irp) == STATUS_SUCCESS && irp.Completed,
          "child PnP completes after revoke and drain");
}

static void revoke_while_open_waits(void)
{
    CHECK(Parent.Net.Opening && Parent.Net.Opened && Parent.Net.Wanted,
          "Open has published before the worker runs");
    CmNhiNetWork(&Parent);
    CHECK(ActiveWanted && Parent.Net.Applied, "the worker can apply Open before revoke");
    revoke_child((UCHAR)RaceMinor);
    CHECK(!Parent.Net.CbActive && !Parent.Net.Wanted && !Parent.Net.Cb.LinkChange &&
          !Parent.Net.SessionPdo && !Child.InterfaceOpen && Parent.Net.Counters.Closes == 1,
          "PnP drains the in-progress Open without leaving a Close claim");
    if (RaceMinor == IRP_MN_STOP_DEVICE) {
        XHCI_CM_NET_INTERFACE next;
        ULONG route;

        start_child();
        CHECK(NetCmIfAcquire(&ChildDevice, &next, &route) == STATUS_SUCCESS &&
              open_pnp_interface(&next) == XHCI_CM_NET_E_STATE,
              "START cannot let a second Open replace the one still returning");
        next.Header.InterfaceDereference(next.Header.Context);
        revoke_child(IRP_MN_STOP_DEVICE);
    }
    RaceMinor = 0;
}

static void link_change_while_open_waits(void)
{
    KIRQL irql;

    CmNhiNetWork(&Parent);
    KeAcquireSpinLock(&Parent.Net.Lock, &irql);
    Parent.Net.Generation++;
    KeReleaseSpinLock(&Parent.Net.Lock, irql);
}

static void fe_ordering(void)
{
    static const int stops[] = {
        IRP_MN_STOP_DEVICE, IRP_MN_SURPRISE_REMOVAL, IRP_MN_REMOVE_DEVICE
    };
    static const enum platform guarded[] = { Win95, Win98Me, NativeNt, Winwdm98 };
    XHCI_CM_NET_INTERFACE table;
    ULONG route;
    unsigned int i;

    for (i = 0; i < sizeof(guarded) / sizeof(guarded[0]); i++) {
        reset_pdo(guarded[i]);
        CHECK(NamedCreates == (guarded[i] != Win95),
              "the Windows 95 host uses an unnamed network PDO");
        CmQueryOpen(&Parent);
        CHECK(QueryCreateAttempts == (guarded[i] != Win95),
              "the Windows 95 host skips the named diagnostic endpoint");
        Parent.Stage = CM_STAGE_ACTIVE;
        Parent.Values.Value[CM_VAL_NET] = guarded[i] == Win95 ? 2 : 1;
        CHECK(NetCmIfAcquire(&ChildDevice, &table, &route) == STATUS_SUCCESS &&
              open_pnp_interface(&table) == XHCI_CM_NET_E_STATE,
              "interface Open before START is guarded outside FE");
        table.Header.InterfaceDereference(table.Header.Context);
    }

    reset_pdo(Win98Fe);
    CmQueryOpen(&Parent);
    CHECK(NamedCreates == 1 && QueryCreateAttempts == 1, "98 FE retains both named devices");
    Parent.Values.Value[CM_VAL_NET] = 1;
    Child.Reported = 0;
    CHECK(NetCmIfAcquire(&ChildDevice, &table, &route) == STATUS_SUCCESS && route == 1 &&
          open_pnp_interface(&table) == XHCI_CM_NET_E_STATE,
          "acquire the table before reporting and NHI activation");
    Parent.Stage = CM_STAGE_ACTIVE;
    CHECK(open_pnp_interface(&table) == XHCI_CM_NET_E_STATE, "wait for reporting");
    Child.Reported = 1;
    Parent.PnpStopPending = 1;
    CHECK(open_pnp_interface(&table) == XHCI_CM_NET_E_STATE, "wait for the active NHI");
    Parent.PnpStopPending = 0;
    Parent.U4On = 1;
    OnApplyWait = link_change_while_open_waits;
    CHECK(open_pnp_interface(&table) == XHCI_CM_NET_OK && !Child.Started &&
          Parent.Net.Generation == 1 && AcquireQueries == 1,
          "a link change during apply still allows early Open on the same table");
    start_child();
    CHECK(open_pnp_interface(&table) == XHCI_CM_NET_E_BUSY &&
          Parent.Net.Counters.Opens == 1, "late START leaves the existing session open");
    revoke_child(IRP_MN_STOP_DEVICE);
    start_child();
    CHECK(!Parent.Net.Applied && !Parent.Net.SessionPdo && Child.InterfaceOpen &&
          open_pnp_interface(&table) == XHCI_CM_NET_E_STATE,
          "after engine Close, START still waits for the old client's Close");
    table.Close(table.Header.Context);
    CHECK(open_pnp_interface(&table) == XHCI_CM_NET_OK &&
          Parent.Net.Counters.Opens == 2, "the old Close leaves a fresh Open safe");
    table.Close(table.Header.Context);
    table.Header.InterfaceDereference(table.Header.Context);

    for (i = 0; i < sizeof(stops) / sizeof(stops[0]); i++) {
        reset_pdo(Win98Fe);
        Parent.Stage = CM_STAGE_ACTIVE;
        Parent.Values.Value[CM_VAL_NET] = 1;
        CHECK(NetCmIfAcquire(&ChildDevice, &table, &route) == STATUS_SUCCESS,
              "acquire once before the early Open race");
        Parent.U4On = 1;
        RaceMinor = stops[i];
        OnApplyWait = revoke_while_open_waits;
        CHECK(open_pnp_interface(&table) == XHCI_CM_NET_E_STATE && !RaceMinor &&
              !ActiveWanted && !Parent.Net.Opened && !Parent.Net.Opening &&
              Parent.Net.SessionGeneration == 1,
              "Open revoked during apply returns a retryable failure");
        CHECK(open_pnp_interface(&table) == XHCI_CM_NET_E_STATE,
              "retained table cannot Open again before a real START");
        if (stops[i] != IRP_MN_SURPRISE_REMOVAL) {
            start_child();
            CHECK(open_pnp_interface(&table) == XHCI_CM_NET_OK &&
                  Parent.Net.Counters.Opens == 2, "START establishes a fresh session");
            table.Close(table.Header.Context);
        }
        table.Header.InterfaceDereference(table.Header.Context);
    }
}

static void revoke_taken_tx_done(void)
{
    KIRQL irql;

    KeAcquireSpinLock(&Parent.Net.Lock, &irql);
    CHECK(!Parent.Net.TxDonePending && Parent.Net.CbActive == 2 &&
          cmNetBeginClose(&Parent.Net, &Child, 0) && Parent.Net.CbActive == 2,
          "revoke leaves the callback holds already taken by the DPC");
    KeReleaseSpinLock(&Parent.Net.Lock, irql);
}

static void tx_done_revoke_cases(void)
{
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_TOKEN token;
    PVOID buffer;
    ULONG route;
    unsigned int i;

    for (i = 0; i < 3; i++) {
        reset_pdo(Win98Fe);
        Parent.Values.Value[CM_VAL_NET] = 1;
        Parent.Stage = CM_STAGE_ACTIVE;
        Parent.U4On = 1;
        CHECK(NetCmIfAcquire(&ChildDevice, &table, &route) == STATUS_SUCCESS &&
              open_pnp_interface(&table) == XHCI_CM_NET_OK, "open before reaping TX");
        Parent.Net.Up = Parent.Net.RingsOn = 1;
        Parent.Net.Rx.Size = Parent.Net.Tx.Size = 4;
        Parent.Net.TxBufVa[0] = &Parent;
        Parent.Net.Tx.Completed = 3;
        CHECK(table.TxReserve(table.Header.Context, 1, &buffer, &token) == 1 &&
              Parent.Net.TxDonePending == 3 && Parent.Net.CbActive == 1 && !TxNotified,
              "TxReserve queues reaped descriptors and one callback hold for the DPC");
        if (i == 0) {
            revoke_child(IRP_MN_STOP_DEVICE);
        } else if (i == 1) {
            table.Close(table.Header.Context);
        } else {
            OnTxDone = revoke_taken_tx_done;
            cmNetServicePass(&Parent);
            CHECK(TxNotified == 3 && !Parent.Net.CbActive,
                  "DPC delivers the reaps once and releases its own holds");
            cmNetDrainClose(&Parent, FALSE);
        }
        cmNetServicePass(&Parent);
        CHECK(!Parent.Net.CbActive && !Parent.Net.TxDonePending &&
              !Parent.Net.SessionPdo && !Parent.Net.Cb.TxDone &&
              Parent.Net.Counters.Closes == 1 && TxNotified == (i == 2 ? 3UL : 0UL),
              "the completed close leaves no queued TX callback or reference");
        table.Close(table.Header.Context);
        table.Header.InterfaceDereference(table.Header.Context);
    }
}

static const XHCI_CM_NET_INTERFACE *RetryTable;

static void retry_during_engine_close(void)
{
    CHECK(ActiveWanted && Parent.Net.Applied &&
          open_pnp_interface(RetryTable) == XHCI_CM_NET_E_STATE,
          "Open cannot replace Wanted=0 while the engine is applying it");
}

static void delayed_close_cases(void)
{
    XHCI_CM_NET_INTERFACE table, next;
    ULONG route;
    unsigned int i;

    for (i = 0; i < 3; i++) {
        reset_pdo(Win98Fe);
        Parent.Values.Value[CM_VAL_NET] = 1;
        Parent.Stage = CM_STAGE_ACTIVE;
        Parent.U4On = 1;
        CHECK(NetCmIfAcquire(&ChildDevice, &table, &route) == STATUS_SUCCESS &&
              open_pnp_interface(&table) == XHCI_CM_NET_OK &&
              Parent.Net.Applied && ActiveWanted, "the worker has applied the original Open");
        if (i == 0) {
            RunNetWorker = FALSE;
        } else if (i == 1) {
            Parent.DevicePower = PowerDeviceD3;
        } else {
            QueueNetWorker = FALSE;
        }
        revoke_child(IRP_MN_STOP_DEVICE);
        CHECK(!Parent.Net.SessionPdo && !Parent.Net.Wanted && Parent.Net.Applied &&
              ActiveWanted && !EngineCloses && Child.InterfaceOpen,
              "PnP drains the client while the engine's Close is still owed");
        CHECK(ClockMs == (i == 0 ? CM_NET_ACK_MS : 0) &&
              (Parent.Net.ApplyRequest == Parent.Net.ApplyDone) == (i == 1),
              "cover a timed out pass, a skipped but acknowledged pass, and no worker");
        start_child();
        CHECK(NetCmIfAcquire(&ChildDevice, &next, &route) == STATUS_SUCCESS &&
              open_pnp_interface(&next) == XHCI_CM_NET_E_STATE,
              "START keeps admission closed while a revoked session retires");
        table.Close(table.Header.Context);
        CHECK(!Child.InterfaceOpen && Parent.Net.Counters.Closes == 1 &&
              open_pnp_interface(&next) == XHCI_CM_NET_E_STATE && !Parent.Net.Wanted,
              "the old Close retires its claim while the engine's Close is still owed");
        Parent.DevicePower = PowerDeviceD0;
        RunNetWorker = QueueNetWorker = TRUE;
        RetryTable = &next;
        OnEngineClose = retry_during_engine_close;
        CmNhiNetWork(&Parent);
        OnEngineClose = NULL;
        RetryTable = NULL;
        CHECK(!Parent.Net.Applied && !ActiveWanted && EngineCloses == 1 &&
              open_pnp_interface(&next) == XHCI_CM_NET_OK && ActiveWanted,
              "a completed engine Close makes the same PDO available for Open");
        next.Close(next.Header.Context);
        next.Header.InterfaceDereference(next.Header.Context);
        table.Header.InterfaceDereference(table.Header.Context);
    }
}

static void native_cases(void)
{
    XHCI_CM_NET_CALLBACKS cb;
    XHCI_CM_NET_CONFIG config;
    XHCI_CM_NET_TOKEN token;
    PVOID buffer;
    DEVICE_CAPABILITIES caps;
    struct _IRP irp;
    int host;

    for (host = Win98Me; host <= UnknownNt; host++) {
        reset_pdo((enum platform)host);
        memset(&irp, 0, sizeof(irp));
        memset(&caps, 0, sizeof(caps));
        irp.Stack.MinorFunction = -1;
        irp.Stack.Parameters.DeviceCapabilities.Capabilities = &caps;
        CHECK(cmNetCapabilities(&irp) == STATUS_SUCCESS &&
              caps.RawDeviceOK == (ULONG)(host == WinwdmNt4), "RawDeviceOK by host");
        CHECK(LinkCreates == (host == WinwdmNt4), "stable alias only on hosted NT");
        if (host == WinwdmNt4) {
            Parent.Net.Report = 0;
            relations(STATUS_SUCCESS);
            CHECK(!LinkPresent && LinkDeletes == 2 && Deletes == 0,
                  "retirement removes the alias before PDO deletion");
            remove_child();
            relations(STATUS_SUCCESS);
            CHECK(Deletes == 1 && LinkDeletes == 2, "PDO deletion does not delete the alias twice");
        }
    }

    reset_pdo(WinwdmNt4);
    Child.Reported = 0;
    CmNetRemove(&Parent);
    CHECK(Deletes == 1 && !LinkPresent && LinkDeletes == 2,
          "orphan path removes the unreported PDO and its alias");

    reset_pdo(Win98Me);
    Parent.Net.Pdo = NULL;
    Parent.Net.Report = 0;
    Parent.Stage = CM_STAGE_ACTIVE;
    Parent.U4On = 1;
    CmNetStarted(&Parent);
    CHECK(!CreateCalls && Parent.Net.Pdo == NULL, "mode zero creates no PDO");
    Parent.Net.PdoMaking = 1;
    Parent.Values.Value[CM_VAL_NET] = 1;
    CHECK(cmNetPdoEnsure(&Parent) == STATUS_RETRY,
          "an in-progress PDO change asks Ensure to retry");
    CmNetStarted(&Parent);
    CHECK(!CreateCalls && Parent.Net.Report && !Invalidates,
          "START preserves report intent while the slot is reserved");
    Parent.Net.PdoMaking = 0;
    Parent.Net.Pdo = &ChildDevice;
    memset(&cb, 0, sizeof(cb));
    cb.Size = sizeof(cb);
    cb.LinkChange = link_change;
    cb.Receive = rx;
    cb.TxDone = tx_done;
    memset(&config, 0, sizeof(config));
    config.Size = sizeof(config);
    config.MaxFrame = 1514;
    CHECK(cmNetOpenImpl(&Child, &cb, &Parent, &config, FALSE) == XHCI_CM_NET_E_STATE,
          "mode one rejects an unstarted PDO");
    Parent.Values.Value[CM_VAL_NET] = 2;
    Parent.Stage = 0;
    CHECK(cmNetOpenImpl(&Child, &cb, &Parent, &config, TRUE) == XHCI_CM_NET_E_STATE,
          "native mode requires an active NHI");
    Parent.Stage = CM_STAGE_ACTIVE;
    Child.Deleted = 1;
    CHECK(cmNetOpenImpl(&Child, &cb, &Parent, &config, TRUE) == XHCI_CM_NET_E_STATE,
          "native mode rejects a deleted PDO");
    Child.Deleted = 0;
    CHECK(cmNetOpenImpl(&Child, &cb, &Parent, &config, TRUE) == XHCI_CM_NET_OK,
          "native mode opens an active unstarted PDO");

    Parent.Net.Up = Parent.Net.RingsOn = 1;
    Parent.Net.Rx.Size = Parent.Net.Tx.Size = 4;
    Parent.Net.Tx.Completed = 2;
    Parent.Net.TxBufVa[0] = &Parent;
    TxNotified = 0;
    TxKicks = 0;
    CHECK(cmNetTxReserve(&Child, 1, &buffer, &token) == 1 && buffer == &Parent,
          "reserve can use the space just reaped");
    CHECK(!TxNotified && TxKicks == 1 && Parent.Net.CbActive == 1,
          "reservation queues its completion instead of calling the client inline");
    Parent.Net.Tx.Completed = 1;
    cmNetServicePass(&Parent);
    cmNetServicePass(&Parent);
    CHECK(TxNotified == 3 && Parent.Net.Counters.TxReaped == 3 && !Parent.Net.CbActive,
          "DPC notifies once for reserve and service reaps");
    Parent.Net.Up = 0;
    Parent.Net.Tx.Completed = 1;
    cmNetServicePass(&Parent);
    CHECK(TxNotified == 4, "completed descriptors are reported during link drain");
}

#if !defined(_WIN64)
static void mailbox_pass(void)
{
    QueuedWork = 0;
    CmNetMboxWork(&Parent);
}

static void mailbox_claim(RDCU_MBOX_SLOT *slot)
{
    CHECK(slot->State == RDCU_MBOX_PUBLISHED, "claim a live publication");
    slot->State = RDCU_MBOX_CLAIMED;
    slot->Owner = 1;
    slot->Table.Header.InterfaceReference(slot->Table.Header.Context);
}

static void mailbox_release(RDCU_MBOX_SLOT *slot)
{
    CHECK(slot->State == RDCU_MBOX_REVOKED, "release a revoked claim");
    slot->Table.Header.InterfaceDereference(slot->Table.Header.Context);
    slot->Released = 1;
}

static void mailbox_open_and_close(RDCU_MBOX_SLOT *slot, LONG expected)
{
    slot->OpenReqSeq++;
    slot->CloseReqSeq++;
    mailbox_pass();
    CHECK(slot->OpenDoneSeq == slot->OpenReqSeq && slot->OpenStatus == expected &&
          slot->CloseDoneSeq == slot->CloseReqSeq, "service Open and its pending Close");
}

static RDCU_MBOX_SLOT *reset_mailbox(void)
{
    reset_pdo(Win98Me);
    Parent.Values.Value[CM_VAL_NET] = 2;
    Parent.Stage = CM_STAGE_ACTIVE;
    Parent.Net.Ordinal = 0;
    Parent.U4On = 1;
    Parent.Net.MacValid = 1;
    Parent.Net.Mac[0] = 2;
    Parent.Net.Mac[5] = 42;
    MailboxLookups = 0;
    MailboxMissingLogs = 0;
    MailboxWhyLogs = 0;
    MailboxWhy = 0;
    MailboxDdbMissing = FALSE;
    MailboxBusyLogs = 0;
    MailboxAllocLogs = 0;
    MailboxMissing = FALSE;
    memset(&FakeMailbox, 0, sizeof(FakeMailbox));
    FakeMailbox.Magic = RDCU_MBOX_MAGIC;
    FakeMailbox.Version = RDCU_MBOX_VERSION;
    FakeMailbox.Size = sizeof(FakeMailbox);
    FakeMailbox.Slots = RDCU_MBOX_SLOTS;
    return &FakeMailbox.Slot[0];
}

static void mailbox_read_station(void)
{
    RDCU_MBOX_SLOT *slot = &FakeMailbox.Slot[0];
    XHCI_CM_NET_INFO info;

    CHECK(Parent.Net.Mailbox == slot && slot->Table.Header.Context == &Child,
          "the new PDO's table is visible before the devnode starts");
    mailbox_claim(slot);
    memset(&info, 0, sizeof(info));
    info.Size = sizeof(info);
    CHECK(slot->Table.QueryInfo(slot->Table.Header.Context, &info) == XHCI_CM_NET_OK &&
          memcmp(info.Mac, Parent.Net.Mac, sizeof(info.Mac)) == 0 &&
          info.Mac[0] == 2 && info.Mac[5] == 42 && !info.LinkUp,
          "one query returns the local address before the publisher resumes or a peer attaches");
    slot->Table.Header.InterfaceDereference(slot->Table.Header.Context);
    slot->Owner = 0;
    slot->State = RDCU_MBOX_PUBLISHED;
}

/* Model NDIS start with or without reentry from the invalidation. */
static void start_native_child(void)
{
    OnInvalidate = NULL;
    expect_network_relation(TRUE);
    start_child();
    mailbox_read_station();
}

static void test_mailbox_start(int lateMac, int inlineStart)
{
    RDCU_MBOX_SLOT *slot = reset_mailbox();

    Parent.Net.Report = 0;
    Child.Reported = 0;
    Parent.U4On = 1;
    Parent.Net.MacValid = !lateMac;
    if (inlineStart) {
        OnInvalidate = start_native_child;
    }
    start_network_parent(2);
    CHECK(QueuedWork == CM_WORK_NET && !Invalidates,
          "START wakes the publisher without reporting the devnode");
    expect_network_relation(FALSE);
    mailbox_pass();
    if (lateMac) {
        CHECK(!Invalidates && !QueuedWork && slot->State == RDCU_MBOX_EMPTY,
              "an unavailable MAC blocks publication and invalidation");
        expect_network_relation(FALSE);
        Parent.Net.MacValid = 1;
        mailbox_pass();
    }
    CHECK(Invalidates == 1 && OnInvalidate == NULL && Child.Reported == (ULONG)inlineStart,
          "publication allows inline enumeration or enumeration after the pass");
    if (!inlineStart) {
        start_native_child();
    }
    expect_network_relation(TRUE);
    ClockMs += CM_NET_MBOX_RETRY_MS;
    mailbox_pass();
    CHECK(Invalidates == 1, "START acknowledges the child and suppresses retries");
    CmNetMboxStop(&Parent);
    CHECK(slot->State == RDCU_MBOX_EMPTY && !Child.Refs,
          "withdraw the table after the startup test");
}

static void test_mailbox_higher_ordinal(void)
{
    RDCU_MBOX_SLOT *slot = reset_mailbox();

    Parent.Net.Ordinal = 1;
    Parent.Net.Report = 0;
    Child.Reported = 0;
    Parent.U4On = 1;
    start_network_parent(2);
    mailbox_pass();
    expect_network_relation(FALSE);
    CHECK(!Invalidates && !MailboxLookups && !Child.Refs &&
          slot->State == RDCU_MBOX_EMPTY && FakeMailbox.Slot[1].State == RDCU_MBOX_EMPTY,
          "the higher ordinal can neither advertise a PDO nor take the miniport's slot");

    test_mailbox_start(FALSE, FALSE);
}

static void test_mailbox_unavailable(void)
{
    RDCU_MBOX_SLOT *slot = reset_mailbox();

    Child.Reported = 0;
    MailboxMissing = TRUE;
    mailbox_pass();
    mailbox_pass();
    CHECK(MailboxLookups == 1 && MailboxMissingLogs == 1 && !MailboxBusyLogs &&
          MailboxWhyLogs == 1 && MailboxWhy == 2 &&
          !Invalidates && !Child.Refs && slot->State == RDCU_MBOX_EMPTY,
          "missing reference data is looked up and logged once");
    expect_network_relation(FALSE);

    slot = reset_mailbox();
    Child.Reported = 0;
    MailboxMissing = TRUE;
    MailboxDdbMissing = TRUE;
    mailbox_pass();
    mailbox_pass();
    CHECK(MailboxLookups == 1 && MailboxMissingLogs == 1 &&
          MailboxWhyLogs == 1 && MailboxWhy == 1 && !Invalidates,
          "an absent device block has a distinct reason");
    expect_network_relation(FALSE);

    slot = reset_mailbox();
    Child.Reported = 0;
    slot->State = RDCU_MBOX_PUBLISHED;
    mailbox_pass();
    mailbox_pass();
    CHECK(MailboxLookups == 1 && MailboxBusyLogs == 1 && !MailboxMissingLogs &&
          !Invalidates && !Child.Refs && slot->State == RDCU_MBOX_PUBLISHED,
          "a busy slot is logged once and takes no PDO references");
    expect_network_relation(FALSE);
    slot->State = RDCU_MBOX_EMPTY;
    mailbox_pass();
    CHECK(MailboxLookups == 1 && MailboxBusyLogs == 1 && Invalidates == 1,
          "the publisher recovers using the cached slot");
    start_native_child();
    CmNetMboxStop(&Parent);
}

static void test_mailbox_lookup_retry(void)
{
    RDCU_MBOX_SLOT *slot = reset_mailbox();

    Child.Reported = 0;
    FailAllocation = 1;
    mailbox_pass();
    CHECK(!Parent.Net.MailboxLookedUp && Parent.Net.MailboxLookupPending &&
          MailboxAllocLogs == 1 && !MailboxMissingLogs && !MailboxLookups && !Invalidates &&
          slot->State == RDCU_MBOX_EMPTY && cmThrMboxWait(&Parent, 1000) == CM_NET_MBOX_RETRY_MS,
          "thunk allocation failure leaves a timed retry pending");
    FailAllocation = 0;
    ClockMs = CM_NET_MBOX_RETRY_MS - 1;
    mailbox_pass();
    CHECK(!MailboxLookups && !Invalidates, "a work wake cannot accelerate the retry");
    ClockMs++;
    FailAllocation = 1;
    mailbox_pass();
    CHECK(MailboxAllocLogs == 1 && !MailboxMissingLogs && !Parent.Net.MailboxLookedUp,
          "repeated allocation failure leaves the one-shot diagnostic alone");
    FailAllocation = 0;
    ClockMs += CM_NET_MBOX_RETRY_MS;
    mailbox_pass();
    CHECK(Parent.Net.MailboxLookedUp && !Parent.Net.MailboxLookupPending &&
          MailboxLookups == 1 && slot->State == RDCU_MBOX_PUBLISHED && Invalidates == 1,
          "a later pass allocates the thunk and publishes the table");
    start_native_child();
    CmNetMboxStop(&Parent);
}

/* Release the returned reference without sending any PDO IRP, as
 * rdc-winwdm does when its newChild allocation fails. */
static void drop_native_child(void)
{
    OnInvalidate = NULL;
    expect_network_relation(TRUE);
}

static void register_native_child(void)
{
    struct _IRP irp;
    DEVICE_CAPABILITIES caps;

    OnInvalidate = NULL;
    expect_network_relation(TRUE);
    memset(&irp, 0, sizeof(irp));
    memset(&caps, 0, sizeof(caps));
    irp.Stack.MinorFunction = IRP_MN_QUERY_CAPABILITIES;
    irp.Stack.Parameters.DeviceCapabilities.Capabilities = &caps;
    CHECK(CmNetPdoPnp(&Child, &irp) == STATUS_SUCCESS && irp.Completed &&
          !Child.Started, "the registered child answers a query before START");
}

static void test_mailbox_report_retry(void)
{
    RDCU_MBOX_SLOT *slot = reset_mailbox();

    Child.Reported = 0;
    mailbox_pass();
    CHECK(Invalidates == 1 && !Child.Reported && slot->State == RDCU_MBOX_PUBLISHED,
          "the first invalidation was dropped before BusRelations");
    ClockMs = CM_NET_MBOX_RETRY_MS - 1;
    mailbox_pass();
    CHECK(Invalidates == 1, "first-report retry is throttled");
    ClockMs++;
    Parent.PnpStopPending = 1;
    mailbox_pass();
    CHECK(Invalidates == 1, "a pending stop suppresses the retry");
    Parent.PnpStopPending = 0;
    OnInvalidate = drop_native_child;
    mailbox_pass();
    CHECK(Invalidates == 2 && Child.Reported && !Child.ReportAck && OnInvalidate == NULL,
          "BusRelations succeeded but the allocation failure dropped the child");

    OnInvalidate = register_native_child;
    ClockMs += CM_NET_MBOX_RETRY_MS - 1;
    mailbox_pass();
    CHECK(Invalidates == 2, "a dropped child still observes the retry interval");
    ClockMs++;
    mailbox_pass();
    CHECK(Invalidates == 3 && Child.ReportAck && OnInvalidate == NULL,
          "the next invalidation discovers the child after allocation recovers");
    ClockMs += CM_NET_MBOX_RETRY_MS;
    mailbox_pass();
    CHECK(Invalidates == 3, "the child's query ends retries before START");
    start_child();
    mailbox_read_station();
    CmNetMboxStop(&Parent);
}

static void test_mailbox_report_retry_limit(void)
{
    ULONG attempt;

    reset_mailbox();
    Child.Reported = 0;
    for (attempt = 0; attempt < CM_NET_MBOX_REPORT_LIMIT; attempt++) {
        OnInvalidate = drop_native_child;
        mailbox_pass();
        CHECK((ULONG)Invalidates == attempt + 1 && OnInvalidate == NULL,
              "a dropped child is retried within the budget");
        ClockMs += CM_NET_MBOX_RETRY_MS;
    }
    OnInvalidate = register_native_child;
    mailbox_pass();
    CHECK((ULONG)Invalidates == CM_NET_MBOX_REPORT_LIMIT &&
          OnInvalidate == register_native_child && !Child.ReportAck,
          "persistent allocation failure exhausts the retry budget");
    register_native_child();
    start_child();
    mailbox_read_station();
    CmNetMboxStop(&Parent);
}

static void mailbox_open_config(RDCU_MBOX_SLOT *slot)
{
    slot->OpenCallbacks.Size = sizeof(slot->OpenCallbacks);
    slot->OpenCallbacks.LinkChange = link_change;
    slot->OpenCallbacks.Receive = rx;
    slot->OpenCallbacks.TxDone = tx_done;
    slot->OpenConfig.Size = sizeof(slot->OpenConfig);
    slot->OpenConfig.MaxFrame = 1514;
}

static void test_mailbox_child_restart(void)
{
    RDCU_MBOX_SLOT *slot = reset_mailbox();
    XHCI_CM_NET_TOKEN token;
    PVOID buffer;
    ULONG length = 128;
    ULONG generation;

    start_child();
    mailbox_pass();
    mailbox_claim(slot);
    mailbox_open_config(slot);
    slot->OpenReqSeq++;
    mailbox_pass();
    CHECK(slot->OpenDoneSeq == slot->OpenReqSeq &&
          slot->OpenStatus == XHCI_CM_NET_OK && Parent.Net.Opened == CM_NET_OPEN_MAILBOX,
          "the mode 2 claim opens before the child stops");
    generation = slot->Generation;
    revoke_child(IRP_MN_STOP_DEVICE);
    start_child();
    CHECK(slot->State == RDCU_MBOX_CLAIMED && slot->Generation == generation &&
          Parent.Net.Opened == CM_NET_OPEN_MAILBOX && Parent.Net.SessionPdo == &Child &&
          !Parent.Net.Counters.Closes && !QueuedWork,
          "child STOP and START preserve the claim and its mailbox session");
    Parent.Net.Up = Parent.Net.RingsOn = 1;
    Parent.Net.Rx.Size = Parent.Net.Tx.Size = 4;
    Parent.Net.TxBufVa[0] = &Parent;
    CHECK(slot->Table.TxReserve(slot->Table.Header.Context, 1, &buffer, &token) == 1 &&
          slot->Table.TxCommit(slot->Table.Header.Context, &token, 1, &length) == XHCI_CM_NET_OK &&
          Parent.Net.Counters.TxFrames == 1, "transmit succeeds after the child restarts");

    slot->CloseReqSeq++;
    slot->Owner = 0xFFFFFFFFUL;
    mailbox_pass();
    CHECK(slot->CloseDoneSeq == slot->CloseReqSeq && slot->State == RDCU_MBOX_PUBLISHED &&
          !Parent.Net.Opened, "the mailbox worker closes and retires the claim");
    CmNetMboxStop(&Parent);
}

static void test_mailbox(void)
{
    CM_NETPDO replacement;
    struct _DEVICE replacementDevice;
    RDCU_MBOX_SLOT *slot;
    ULONG generation;

    slot = reset_mailbox();
    Parent.Net.Report = 0;
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_EMPTY && cmThrMboxWait(&Parent, 250) == 0xFFFFFFFFUL,
          "a PDO awaiting removal is not published");
    Parent.Net.Report = 1;
    QueuedWork = CM_WORK_NET;
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_PUBLISHED && Child.Refs == 1 &&
          DriverDevice.Refs == 1 && cmThrMboxWait(&Parent, 250) == 250,
          "NET work publishes and pins once, with an idle wait before claim");
    generation = slot->Generation;

    remove_child();
    CHECK(QueuedWork == CM_WORK_NET && Child.RemoveReceived, "REMOVE wakes the publisher");
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_PUBLISHED && slot->Generation == generation &&
          Child.Refs == 1 && Parent.Net.Pdo == &ChildDevice,
          "kept REMOVE preserves the same publication");
    start_child();
    CHECK(QueuedWork == CM_WORK_NET, "START after kept REMOVE wakes the publisher");
    mailbox_read_station();
    CHECK(slot->Generation == generation && DriverDevice.Refs == 1,
          "Initialize reads the same publication before another mailbox pass");

    mailbox_claim(slot);
    mailbox_open_config(slot);
    slot->OpenReqSeq++;
    mailbox_pass();
    CHECK(Parent.Net.Opened == CM_NET_OPEN_MAILBOX, "the binding is live before Halt");
    slot->CloseReqSeq++;
    slot->Owner = 0xFFFFFFFFUL;
    remove_child();
    start_child();
    CHECK(slot->State == RDCU_MBOX_CLAIMED && slot->CloseReqSeq != slot->CloseDoneSeq &&
          slot->Table.Header.Context == &Child && Child.Started,
          "REMOVE and immediate START preserve the table with Close still pending");
    mailbox_pass();
    CHECK(!Parent.Net.Opened && Parent.Net.Counters.Closes == 1 &&
          slot->CloseReqSeq == slot->CloseDoneSeq && Child.Refs == 1 && !slot->Owner,
          "the publisher drains abandoned Close and releases the transferred claim");
    mailbox_read_station();
    CHECK(slot->Generation == generation && DriverDevice.Refs == 1,
          "re-enable can claim and query the same table after Close");
    Parent.Net.Counters.Closes = 0;

    memset(&replacement, 0, sizeof(replacement));
    memset(&replacementDevice, 0, sizeof(replacementDevice));
    replacement.Gate.Nhi = &Parent;
    replacement.Started = 1;
    replacement.Common.Self = &replacementDevice;
    replacementDevice.DeviceExtension = &replacement;
    Parent.Net.Pdo = &replacementDevice;
    generation = slot->Generation;
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_PUBLISHED && slot->Generation == generation + 2 &&
          slot->Table.Header.Context == &replacement && !Child.Refs &&
          replacement.Refs == 1, "a PDO change withdraws the old table and publishes the new one");

    mailbox_claim(slot);
    CHECK(cmThrMboxWait(&Parent, 250) == 10, "a claim shortens the service wait");
    mailbox_open_config(slot);
    CHECK(cmNetOpenImpl(&replacement, &slot->OpenCallbacks, NULL,
                        &slot->OpenConfig, FALSE) == XHCI_CM_NET_OK,
          "an interface client already owns the session");
    mailbox_open_and_close(slot, XHCI_CM_NET_E_BUSY);
    CHECK(Parent.Net.Opened == CM_NET_OPEN_INTERFACE && !Parent.Net.Counters.Closes,
          "a failed mailbox Open and pending Close preserve the interface client");
    cmNetClose(&replacement);
    mailbox_open_and_close(slot, XHCI_CM_NET_OK);
    CHECK(!Parent.Net.Opened && Parent.Net.Counters.Closes == 2,
          "a successful mailbox Open owns exactly one Close");

    slot->OpenReqSeq++;
    mailbox_pass();
    CHECK(Parent.Net.Opened == CM_NET_OPEN_MAILBOX, "mailbox opens after closing");
    Parent.Net.Pdo = &ChildDevice;
    generation = slot->Generation;
    mailbox_pass();
    CHECK(ClockMs == CM_NET_REF_WAIT_MS && !Parent.Net.Opened &&
          Parent.Net.Counters.Closes == 3 && replacement.Refs == 2 &&
          slot->State == RDCU_MBOX_REVOKED && slot->Generation == generation + 1 &&
          Parent.Net.Mailbox == NULL && Parent.Net.MailboxWait == slot && !Child.Refs,
          "withdraw closes and times out with the revoked table still referenced");
    CHECK(CmNetMboxActive(&Parent) && cmThrMboxWait(&Parent, 250) == 250 && !QueuedWork,
          "an otherwise idle thread keeps a timed wait after withdraw times out");
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_REVOKED && replacement.Refs == 2,
          "a timed wake before release leaves the old table intact");
    mailbox_release(slot);
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_PUBLISHED && slot->Generation == generation + 2 &&
          slot->Table.Header.Context == &Child && !replacement.Refs && Child.Refs == 1 &&
          !Parent.Net.MailboxWait && !slot->Released,
          "a timed wake empties and republishes without CM_WORK_NET");

    mailbox_claim(slot);
    CmNetMboxStop(&Parent);
    CHECK(!Parent.Net.Mailbox && Parent.Net.MailboxWait == slot && Child.Refs == 2,
          "stop preserves a timed-out publication");
    CmNetMboxStop(&Parent);
    CHECK(Parent.Net.MailboxWait == slot && Child.Refs == 2,
          "stop cannot empty an unreleased MailboxWait");
    mailbox_release(slot);
    CmNetMboxStop(&Parent);
    CHECK(slot->State == RDCU_MBOX_EMPTY && !Parent.Net.MailboxWait && !Child.Refs,
          "stop empties a released MailboxWait");

    QueuedWork = CM_WORK_NET;
    mailbox_pass();
    mailbox_claim(slot);
    start_child();
    CHECK(cmNetOpenImpl(&Child, &slot->OpenCallbacks, NULL,
                        &slot->OpenConfig, FALSE) == XHCI_CM_NET_OK,
          "interface client can open during a mailbox claim");
    CmNetMboxStop(&Parent);
    CHECK(Parent.Net.MailboxWait == slot && Child.Refs == 2 &&
          Parent.Net.Opened == CM_NET_OPEN_INTERFACE,
          "withdrawing a claim without a successful mailbox Open preserves the interface client");
    cmNetClose(&Child);
    /* A new extension takes the same ordinal before the old claim releases. */
    memset(&Parent.Net, 0, sizeof(Parent.Net));
    Parent.Net.Pdo = &replacementDevice;
    Parent.Net.Report = 1;
    Parent.Net.MacValid = 1;
    QueuedWork = CM_WORK_NET;
    mailbox_pass();
    CHECK(Parent.Net.MailboxWait == slot && !replacement.Refs && Child.Refs == 2,
          "new NHI adopts a revoked slot without taking its table");
    mailbox_release(slot);
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_PUBLISHED && slot->Table.Header.Context == &replacement &&
          !Child.Refs && replacement.Refs == 1 && DriverDevice.Refs == 2,
          "new NHI empties the old table, then pins and publishes its own");
    mailbox_claim(slot);
    CmNetMboxStop(&Parent);
    mailbox_release(slot);
    memset(&Parent.Net, 0, sizeof(Parent.Net));
    Parent.Net.Pdo = &ChildDevice;
    Parent.Net.Report = 1;
    Parent.Net.MacValid = 1;
    generation = slot->Generation;
    QueuedWork = CM_WORK_NET;
    mailbox_pass();
    CHECK(slot->State == RDCU_MBOX_PUBLISHED && slot->Generation == generation + 1 &&
          slot->Table.Header.Context == &Child && !replacement.Refs && Child.Refs == 1,
          "a released REVOKED slot is emptied during the new NHI's first publish");
    CmNetMboxStop(&Parent);
    CHECK(slot->State == RDCU_MBOX_EMPTY && !Child.Refs && !CmNetMboxActive(&Parent),
          "final stop drops the last table reference");
}

static void test_mailbox_abandon(void)
{
    RDCU_MBOX_SLOT *slot;
    ULONG generation;
    int scenario;

    for (scenario = 0; scenario < 4; scenario++) {
        slot = reset_mailbox();
        slot->Owner = 0xFFFFFFFFUL;
        QueuedWork = CM_WORK_NET;
        mailbox_pass();
        CHECK(slot->State == RDCU_MBOX_PUBLISHED && !slot->Owner,
              "publish clears a stale owner before a new claim");
        generation = slot->Generation;
        mailbox_claim(slot);
        mailbox_open_config(slot);
        slot->OpenReqSeq++;

        switch (scenario) {
        case 0:
            slot->CloseReqSeq++;
            slot->Owner = 0xFFFFFFFFUL;
            mailbox_pass();
            CHECK(slot->State == RDCU_MBOX_PUBLISHED && slot->Generation == generation &&
                  Child.Refs == 1 && !Parent.Net.Counters.Opens &&
                  slot->OpenStatus == XHCI_CM_NET_E_STATE,
                  "work skips abandoned requests and republishes with only its own reference");
            break;
        case 1:
            HandoverSlot = slot;
            mailbox_pass();
            CHECK(Parent.Net.Opened == CM_NET_OPEN_MAILBOX &&
                  slot->OpenDoneSeq != slot->OpenReqSeq,
                  "an Open already selected leaves its sequence for retirement after handover");
            DrainCallbackAt = 2;
            mailbox_pass();
            CHECK(ClockMs == DrainCallbackAt && slot->Generation == generation &&
                  slot->State == RDCU_MBOX_PUBLISHED && Child.Refs == 1 &&
                  !Parent.Net.Opened && !Parent.Net.Cb.LinkChange &&
                  Parent.Net.Counters.Closes == 1 && slot->OpenStatus == XHCI_CM_NET_E_STATE,
                  "work drains the selected Open's callbacks before reusing the slot");
            break;
        case 2:
            slot->CloseReqSeq++;
            AbandonAt = 2;
            HandoverSlot = slot;
            CmNetMboxStop(&Parent);
            CHECK(ClockMs == AbandonAt && Child.Refs == 0 &&
                  slot->State == RDCU_MBOX_EMPTY && !CmNetMboxActive(&Parent) &&
                  slot->Generation == generation + 1 && slot->OpenStatus == XHCI_CM_NET_E_STATE,
                  "withdraw consumes handover in the wait without a Released signal");
            break;
        case 3:
            slot->CloseReqSeq++;
            CmNetMboxStop(&Parent);
            CHECK(ClockMs == CM_NET_REF_WAIT_MS && slot->State == RDCU_MBOX_REVOKED &&
                  Parent.Net.MailboxWait == slot && Child.Refs == 2,
                  "withdraw timeout retains both references");
            mailbox_pass();
            CHECK(slot->State == RDCU_MBOX_REVOKED && Child.Refs == 2,
                  "the timed retry still needs a release or transfer");
            slot->Owner = 0xFFFFFFFFUL;
            CHECK(CmNetMboxActive(&Parent) && cmThrMboxWait(&Parent, 250) == 1 && !QueuedWork,
                  "a late owner transfer wakes the idle publisher without explicit work");
            mailbox_pass();
            CHECK(slot->State == RDCU_MBOX_PUBLISHED && Child.Refs == 1 &&
                  slot->Generation == generation + 2 && !Parent.Net.MailboxWait &&
                  ClockMs == CM_NET_REF_WAIT_MS && slot->OpenStatus == XHCI_CM_NET_E_STATE,
                  "retry consumes the transfer without another revoke wait");
            break;
        }
        CHECK(!slot->Owner && !slot->Released && slot->OpenDoneSeq == slot->OpenReqSeq &&
              slot->CloseDoneSeq == slot->CloseReqSeq, "retirement clears ownership and catches up both sequences");
        CmNetMboxStop(&Parent);
        CHECK(!Child.Refs && slot->State == RDCU_MBOX_EMPTY && !CmNetMboxActive(&Parent),
              "stop after handover leaves no publication or claimant reference");
    }
}
#endif

#include "test_cm_pdo_restart.h"

static void firmware_serial_cases(void)
{
    ULONGLONG address;
    UCHAR clockMac[3][6], mac[6];
    unsigned i;

    reset_pdo(Win98Fe);
    Parent.Big = &Big;
    Parent.Values.Value[CM_VAL_NET] = 1;
    Parent.LiveIds = 0x15758086UL;
    for (i = 0; i < 3; ++i) {
        SystemTime.LowPart = 0x01000000UL + (i == 1);
        SystemTime.HighPart = 0x01DC0000L + (i == 2);
        SerialLog = NULL;
        CmNetBindOps(&Parent, TRUE);
        CHECK(SerialWrites == i + 1 && SystemTimeReads == i + 1 && TickReads == i + 1,
              "an unreadable DSN gets a serial from fresh clock readings");
        CHECK((SerialLow != 0 || SerialHigh != 0) &&
              (SerialLow != 0xFFFFFFFFUL || SerialHigh != 0xFFFFFFFFUL),
              "the generated serial avoids both reserved values");
        TbtNetMacFromUuid(SerialLow, SerialHigh, 0, 0, clockMac[i]);
        CHECK((clockMac[i][0] & 3) == 2, "the fallback MAC is locally administered unicast");
        CHECK(SerialLog && !strcmp(SerialLog, "cm.net.dsn.time") && SerialLogHigh == SerialHigh,
              "the fallback logs its serial high word");
    }
    CHECK(memcmp(clockMac[0], clockMac[1], sizeof(clockMac[0])) != 0,
          "changing the low word of system time changes the MAC");
    CHECK(memcmp(clockMac[0], clockMac[2], sizeof(clockMac[0])) != 0,
          "changing the high word of system time changes the MAC");
    CHECK(memcmp(clockMac[1], clockMac[2], sizeof(clockMac[1])) != 0,
          "the two clock variations produce distinct MACs");

    DsnReadable = TRUE;
    SerialLog = NULL;
    CmNetBindOps(&Parent, TRUE);
    CHECK(SerialWrites == 4 && SerialLow == 0x01234567UL && SerialHigh == 0x89ABCDEFUL &&
          SystemTimeReads == 3 && TickReads == 3,
          "a readable DSN supplies both words without using the fallback clocks");
    CHECK(SerialLog && !strcmp(SerialLog, "cm.net.dsn") && SerialLogHigh == SerialHigh,
          "the readable DSN retains its original log");
    TbtNetMacFromUuid(SerialLow, SerialHigh, 0, 0, mac);
    CHECK((mac[0] & 3) == 2, "the DSN MAC is locally administered unicast");

    /* Cancel the non-time inputs in both words so the mixer receives zeros. */
    DsnReadable = FALSE;
    address = (ULONG_PTR)&Parent;
    SystemTime.LowPart = TickLow ^ (ULONG)address;
    SystemTime.HighPart = (LONG)(Parent.LiveIds ^ (ULONG)(address >> 32));
    CmNetBindOps(&Parent, TRUE);
    CHECK(SerialWrites == 5 && SystemTimeReads == 4 && TickReads == 4 &&
          SerialLow == 1 && SerialHigh == 0,
          "the fallback corrects an all-zero mixed serial");
    TbtNetMacFromUuid(SerialLow, SerialHigh, 0, 0, mac);
    CHECK((mac[0] & 3) == 2, "the corrected serial gives a locally administered unicast MAC");
}

int main(void)
{
    int forwards, syncForwards, refs;

    remove_then_omit(NativeNt, "native NT deletes once on final REMOVE");
    remove_then_omit(Win98Me, "98/ME deletes once on a later answer without a second REMOVE");
    remove_then_omit(WinwdmNt4, "NT4 under rdc-winwdm deletes once without a second REMOVE");
    remove_then_omit(UnknownNt, "unreadable NT version deletes once without a second REMOVE");
    CHECK(VersionReads == 1 && !Parent.Net.FinalRemove && !Child.FinalRemove,
          "CmNetInit selects the later answer when an NT version read fails");

    reset_pdo(Win98Me);
    Parent.Net.Report = 0;
    relations(STATUS_SUCCESS);
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 0 && !Child.RemoveComplete, "98/ME cannot reap before REMOVE completes");
    remove_child();
    CHECK(Deletes == 0 && Invalidates == 1, "retired REMOVE requests a later answer without deleting");
    refs = RefsBeforeReap = ChildDevice.Refs;
    syncForwards = SyncForwardCalls;
    ProbeReapSyncForward = 1;
    relations(STATUS_UNSUCCESSFUL);
    CHECK(SyncForwardCalls == syncForwards + 1, "observe the failed lower answer with the reap reference");
    CHECK(Deletes == 0 && Parent.Net.Retired == &ChildDevice, "a failed later answer cannot reap the PDO");
    CHECK(ChildDevice.Refs == refs, "a failed later answer releases the reap reference");
    ReplaceRelations = ReturnChild = 1;
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 0 && Parent.Net.Retired == &ChildDevice, "a later answer still listing the PDO cannot reap it");
    CHECK(ChildDevice.Refs == refs && SyncForwardCalls == syncForwards + 2,
          "observe the still-listing lower answer and release its reap reference");
    ProbeReapSyncForward = 0;
    ReplaceRelations = 0;
    forwards = ForwardCalls;
    syncForwards = SyncForwardCalls;
    ProbeReapAllocationFailure = FailAllocation = 1;
    CHECK(query_relations(STATUS_SUCCESS, FALSE) == STATUS_SUCCESS &&
          !Deletes && Parent.Net.Retired == &ChildDevice,
          "allocation failure preserves the status and keeps the retired PDO");
    CHECK(ForwardCalls == forwards + 1 && SyncForwardCalls == syncForwards,
          "allocation failure forwards the later query once through IoCallDriver");
    CHECK(ChildDevice.Refs == refs && ReapAllocationChecks == 1,
          "allocation failure leaves the reference count at baseline");
    ProbeReapAllocationFailure = FailAllocation = 0;
    Parent.Net.Report = 1;
    LowerPreservesStatus = 1;
    CHECK(query_relations(STATUS_SUCCESS, FALSE) == STATUS_SUCCESS,
          "the later answer supplies success when the lower stack preserves status");
    CHECK(Deletes == 1 && !Parent.Net.Retired, "later omitting answer reaps the 98/ME PDO");
    CHECK(Invalidates == 2, "reaping requests a replacement when policy wants one");

    reset_pdo(Win98Me);
    Parent.Net.Report = 0;
    relations(STATUS_SUCCESS);
    remove_child();
    Child.Refs = 1;
    relations(STATUS_SUCCESS);
    CHECK(ClockMs == CM_NET_REF_WAIT_MS, "the idle scenario reaches the rundown timeout");
    DropRefAt = ClockMs + 1;
    cmNetSleepMs(1);
    CHECK(!Child.Refs && !Deletes && Invalidates == 1 &&
          Parent.Net.Retired == &ChildDevice && Child.Gate.Nhi == &Parent,
          "timeout then idle retains the PDO after the last hold drains");

    reset_pdo(Win98Me);
    Parent.Net.Report = 0;
    relations(STATUS_SUCCESS);
    remove_child();
    ReplaceRelations = ReturnChild = 1;
    relations(STATUS_SUCCESS);
    CHECK(!Deletes && Child.RemoveComplete && Parent.Net.Retired == &ChildDevice,
          "the lower answer can continue listing the retired PDO after REMOVE");
    start_child();
    CHECK(!Child.RemoveComplete, "START clears completed REMOVE on the retired PDO");
    ReplaceRelations = 0;
    Parent.Net.Report = 1;
    relations(STATUS_SUCCESS);
    CHECK(!Deletes && Child.Started && Parent.Net.Retired == &ChildDevice &&
          !Parent.Net.Pdo && !CreateCalls && Invalidates == 1,
          "omission after START keeps the retired PDO and blocks replacement");
    remove_child();
    CHECK(!Deletes && Child.RemoveComplete && Invalidates == 2,
          "the restarted PDO needs a second REMOVE and follow-up");
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 1 && !Parent.Net.Retired && !Parent.Net.Pdo &&
          !Child.Gate.Nhi && Invalidates == 3,
          "a fresh REMOVE lets a later answer reap the restarted PDO once");

    Parent.Net.Report = 0;
    syncForwards = SyncForwardCalls;
    refs = ChildDevice.Refs;
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 1 && !Parent.Net.Retired && SyncForwardCalls == syncForwards &&
          ChildDevice.Refs == refs && Invalidates == 3,
          "another omission does not retry a completed reap");

    /* Model an IRP that already owns a device reference. The fixture
     * cannot model a dispatch to a freed allocation. */
    ObReferenceObject(&ChildDevice);
    RefsAtLateRemove = ChildDevice.Refs;
    remove_child();
    CHECK(Deletes == 1 && Child.DeleteClaim == 1 &&
          ChildDevice.Refs == RefsAtLateRemove && !Child.Gate.Nhi,
          "late REMOVE on a referenced PDO cannot claim deletion again");
    ObDereferenceObject(&ChildDevice);

    reset_pdo(Win98Me);
    Parent.Net.Report = 0;
    relations(STATUS_SUCCESS);
    remove_child();
    StartDuringForward = 1;
    relations(STATUS_SUCCESS);
    CHECK(!Deletes && Child.RemoveComplete && Child.Gate.Nhi == &Parent,
          "a query already in flight cannot reap a REMOVE from a newer epoch");
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 1, "a new query can reap a REMOVE from the new epoch");

    reset_pdo(Win98Me);
    Parent.Net.Report = 0;
    relations(STATUS_SUCCESS);
    remove_child();
    StartAtReap = 1;
    relations(STATUS_SUCCESS);
    CHECK(!StartAtReap && !Deletes && Child.Started && !Child.RemoveComplete &&
          Parent.Net.Retired == &ChildDevice && Child.Gate.Nhi == &Parent,
          "START at the final reap lock prevents unlink and deletion");
    relations(STATUS_SUCCESS);
    CHECK(!Deletes, "the next query still needs a REMOVE after that START");

    reset_pdo(Win98Me);
    Parent.Net.Report = 0;
    relations(STATUS_SUCCESS);
    remove_child();
    EnterAtReap = 1;
    relations(STATUS_SUCCESS);
    CHECK(!EnterAtReap && Child.Gate.Users == 1 && Child.Gate.Nhi == &Parent &&
          !Deletes && Parent.Net.Retired == &ChildDevice,
          "a user that enters after the probe keeps the retired PDO and gate open");
    cmNetLeave(&Child);
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 1, "a later query reaps after the late user leaves");

    reset_pdo(NativeNt);
    Parent.Net.Report = 0;
    ReplaceRelations = ReturnChild = 1;
    relations(STATUS_SUCCESS);
    CHECK(Parent.Net.Pdo == &ChildDevice && !Child.Retired, "a child added in the lower answer stays current");
    reset_pdo(NativeNt);
    Parent.Net.Report = 0;
    ReplaceRelations = 1;
    CHECK(query_relations(STATUS_SUCCESS, TRUE) == STATUS_SUCCESS, "lower answer succeeds");
    CHECK(Parent.Net.Retired == &ChildDevice, "a child stripped from the incoming list retires");

    reset_pdo(WinwdmNt4);
    Parent.Net.Report = 0;
    RemoveDuringForward = 1;
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 0 && Parent.Net.Retired == &ChildDevice && Invalidates == 1,
          "REMOVE completed during omission requests a separate later query");
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 1, "later answer reaps after REMOVE during omission");

    reset_pdo(Win98Me);
    StartDuringRemove = 1;
    remove_child();
    CHECK(!Child.RemoveComplete, "START during completion invalidates the older REMOVE");
    Parent.Net.Report = 0;
    relations(STATUS_SUCCESS);
    relations(STATUS_SUCCESS);
    CHECK(!Deletes && Child.Retired && !Child.RemoveComplete &&
          Parent.Net.Retired == &ChildDevice && Child.Gate.Nhi == &Parent,
          "the later answer cannot reuse a REMOVE from before START");
    remove_child();
    CHECK(!Deletes && Child.RemoveComplete && Parent.Net.Retired == &ChildDevice,
          "a fresh REMOVE completes on the retired PDO after a stale REMOVE");
    relations(STATUS_SUCCESS);
    CHECK(Deletes == 1 && !Parent.Net.Retired && !Child.Gate.Nhi,
          "a new answer can reap the retired PDO after the fresh REMOVE");

    parent_remove(NativeNt, 0, 1, 1, "native parent deletes its already-removed current child");
    parent_remove(NativeNt, 0, 0, 1, "native parent orphans its reported current child");
    parent_remove(Win98Me, 0, 0, 1, "98/ME parent orphans its reported current child");
    parent_remove(Win98Me, 0, 1, 1, "98/ME parent deletes its already-removed current child");
    parent_remove(Win98Me, 0, 0, 0, "98/ME parent deletes its never-reported current child");
    parent_remove(WinwdmNt4, 1, 1, 1, "NT4 parent deletes its already-removed retired child");
    parent_remove(UnknownNt, 1, 0, 1, "unknown NT parent orphans its reported retired child");

    ordinal_cases();
    native_cases();
    fe_ordering();
    fe_reenable();
    surprise_only_acquisition();
    start_during_child_unlink();
#if !defined(_WIN64)
    vmm_host_detection();
#endif
    tx_done_revoke_cases();
    delayed_close_cases();
    firmware_serial_cases();
    network_report_cases(Win98Me);
    network_report_cases(Unclassified);

#if !defined(_WIN64)
    test_mailbox_higher_ordinal();
    test_mailbox_unavailable();
    test_mailbox_lookup_retry();
    test_mailbox_report_retry();
    test_mailbox_report_retry_limit();
    test_mailbox_start(FALSE, TRUE);
    test_mailbox_start(TRUE, TRUE);
    test_mailbox_child_restart();
    test_mailbox();
    test_mailbox_abandon();
#endif
    printf("test_cm_pdo_lifetime: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
