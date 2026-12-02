/* Drive the CM's network PDO lifecycle with WDM object and IRP fixtures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_harness.h"

typedef long LONG, NTSTATUS;
typedef unsigned long ULONG;
typedef unsigned short USHORT, WCHAR, *PWCHAR;
typedef struct {
    USHORT Length, MaximumLength;
    PWCHAR Buffer;
} UNICODE_STRING;
typedef struct {
    int MinorFunction;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
typedef size_t ULONG_PTR;
typedef int BOOLEAN, KIRQL;
typedef void VOID;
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
    LONG DeleteClaim;
    BOOLEAN FinalRemove;
} CM_NETPDO, *PCM_NETPDO;
typedef struct {
    PDEVICE_OBJECT Pdo, Retired;
    ULONG Report;
    KIRQL PdoLock;
    LONG PdoCalls;
    BOOLEAN FinalRemove;
} CM_NET, *PCM_NET;
struct _CM_NHI {
    CM_COMMON Common;
    CM_NET Net;
};

#define TRUE 1
#define FALSE 0
#define BusRelations 0
#define IRP_MN_START_DEVICE 0
#define IRP_MN_REMOVE_DEVICE 2
#define IRP_MN_CANCEL_STOP_DEVICE 6
#define IRP_MN_SURPRISE_REMOVAL 23
#define FILE_DEVICE_BUS_EXTENDER 0x2a
#define CM_KIND_NETPDO 1
#define DO_POWER_PAGABLE 0x2000
#define DO_DEVICE_INITIALIZING 0x80
#define STATUS_SUCCESS 0L
#define STATUS_UNSUCCESSFUL (-1L)
#define STATUS_INSUFFICIENT_RESOURCES (-2L)
#define STATUS_NOT_SUPPORTED (-3L)
#define NT_SUCCESS(s) ((s) >= 0)

static struct _DEVICE ParentDevice, ChildDevice;
static CM_NHI Parent;
static CM_NETPDO Child;
enum platform { Win98Me, NativeNt, WinwdmNt4, UnknownNt };

static enum platform Platform;
static int LockDepth, Deletes, Invalidates, VersionReads, RemoveDuringForward;
static int ReplaceRelations, ReturnChild, LastRemoveCompleted, StartDuringRemove;
static int LowerPreservesStatus, FailAllocation, StartDuringForward;
static NTSTATUS ForwardStatus;
static int ForwardCalls, SyncForwardCalls, EnsureCalls, RefsAtLateRemove;
static ULONG ClockMs, DropRefAt;
static int StartAtReap, EnterAtReap, ReapProbeSeen;
static void start_child(void);
static PCM_NHI cmNetEnter(PCM_NETPDO pdo);
static int RefsBeforeReap, ProbeReapSyncForward, ProbeReapAllocationFailure;
static int ReapAllocationChecks;
static int RemoveCompleteOnEntry;
static LONG cmNetSerial; /* Used by the extracted cmNetName. */
static void *CmDriverObject;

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
          (LockDepth == 1 && lock == &Child.Lock && Parent.Net.PdoLock == 1)),
          "take the parent PDO lock before the child lock");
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
#define CmLogNote(nhi, action, value) ((void)(nhi), (void)(action), (void)(value))
#define RdcuPlatIsNt() (Platform != Win98Me)
#define KeInitializeSpinLock(lock) ((void)0)
#define KeInitializeEvent(event, kind, value) ((void)0)
#define KeInitializeDpc(dpc, routine, context) ((void)0)
#define KeInitializeTimer(timer) ((void)0)
static BOOLEAN cmNetPdoEnsure(PCM_NHI nhi)
{
    CHECK(nhi == &Parent && !LockDepth, "request a replacement outside spin locks");
    EnsureCalls++;
    return TRUE;
}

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

static NTSTATUS IoCreateDevice(void *driver, size_t size, UNICODE_STRING *name,
                               ULONG type, ULONG flags, BOOLEAN exclusive,
                               PDEVICE_OBJECT *obj)
{
    CHECK(driver == CmDriverObject && size == sizeof(Child) && name->Length != 0 &&
          type == FILE_DEVICE_BUS_EXTENDER && !flags && !exclusive && !LockDepth,
          "create the network PDO outside spin locks");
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
    if (Parent.Net.FinalRemove) {
        CHECK(Parent.Net.PdoCalls == 1 && !Parent.Net.Retired,
              "native replacement asks with an NHI hold and the slot clear");
    } else {
        CHECK(!Parent.Net.PdoCalls, "later-answer invalidation follows release of the REMOVE hold");
    }
    CHECK(!Child.RemoveComplete || LastRemoveCompleted, "invalidate after completing REMOVE");
    Invalidates++;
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
}

#include "test_cm_pdo_lifetime.inc"

static void reset_pdo(enum platform platform)
{
    memset(&Parent, 0, sizeof(Parent));
    memset(&Child, 0, sizeof(Child));
    Parent.Common.Pdo = &ParentDevice;
    Parent.Net.Report = 1;
    Platform = platform;
    LockDepth = Deletes = Invalidates = VersionReads = 0;
    ForwardCalls = SyncForwardCalls = EnsureCalls = RefsAtLateRemove = 0;
    ReplaceRelations = ReturnChild = RemoveDuringForward = LastRemoveCompleted = StartDuringRemove = 0;
    RefsBeforeReap = ProbeReapSyncForward = ProbeReapAllocationFailure = 0;
    ReapAllocationChecks = 0;
    ClockMs = DropRefAt = 0;
    StartAtReap = EnterAtReap = ReapProbeSeen = 0;
    CmNetInit(&Parent);
    Parent.Net.Pdo = cmNetPdoCreate(&Parent);
    CHECK(Parent.Net.Pdo == &ChildDevice && Child.FinalRemove == (platform == NativeNt),
          "creation propagates the selected final-REMOVE rule");
    Child.Reported = 1;
    LowerPreservesStatus = FailAllocation = StartDuringForward = 0;
    ForwardStatus = STATUS_SUCCESS;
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
          !Parent.Net.Pdo && !EnsureCalls && Invalidates == 1,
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

    printf("test_cm_pdo_lifetime: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
