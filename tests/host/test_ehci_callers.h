/*
 * EHCI request and worker entry points driven against an occupied gate.
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

typedef unsigned char UCHAR;
typedef unsigned short *PWCHAR;
typedef union { int DeviceState; } POWER_STATE;
typedef struct _CASE_DEV {
    void *DeviceExtension;
} *PDEVICE_OBJECT;
typedef struct _CASE_STACK {
    UCHAR MinorFunction;
    union {
        struct { ULONG IoControlCode, InputBufferLength, OutputBufferLength; } DeviceIoControl;
        struct { int Type; } QueryDeviceRelations;
        struct { int IdType; } QueryId;
        struct { int DeviceTextType; } QueryDeviceText;
        struct { int Type; POWER_STATE State; } Power;
    } Parameters;
} *PIO_STACK_LOCATION;

typedef struct _CASE_IRP {
    struct { NTSTATUS Status; ULONG_PTR Information; } IoStatus;
    struct { void *SystemBuffer; } AssociatedIrp;
    unsigned int Completed, Passed, Next, Skipped;
} *PCASE_IRP;

struct _UD_FUNC {
    LONG Pending;
};
typedef struct _CASE_URB {
    struct { ULONG Status; } UrbHeader;
} *PCASE_URB;
typedef struct {
    struct _UD_FUNC *F;
    PCASE_IRP Irp;
    PCASE_URB Urb;
    ULONG Code;
    NTSTATUS St;
} UD_JOB;

typedef struct _CASE_EXT {
    RDCU_EHCI_GATE Gate;
    int DoorLock, DoorIdle, PowerIdle;
    struct RdcuHost *Host;
    RDCU_CTL *IntCtl;
    int *Interrupt;
    volatile LONG IntArmed, IntClaims, IntPolled;
    ULONG IntLookMs, IntSampleMs, IntSampleClaims, IntContainmentMs;
    ULONG HcType, PciBus, PciDev, PciFn;
    ULONG WinKind, StartBar0, StartCmd;
    ULONG PciId, PmCap, PciClass, PciRev, MmioLen, FirstCmd;
    struct { ULONG LowPart; } MmioTranslated;
    BOOLEAN FirstCmdValid;
    BOOLEAN PciKnown, StartHeaderValid, ShutStopped, PowerFailed;
    ULONG IrqPreference, IntVector, IntIrql, IntMode, IntAffinity;
    NTSTATUS IntConnectFailure;
    BOOLEAN IntLineRequired;
    BOOLEAN IntGranted, IntMessage, IntShared, IntDxDropped, IntLineRefused;
    BOOLEAN IntSilent, IntPowerBusy, IntRestoreOwed;
    BOOLEAN IntSnapshotFailed, IntContainmentDeferred;
    RDCU_EHCI_IRQ_STALE IntStale;
    LONG PowerRefs;
    ULONG Kind, DevStage, DevTarget, DState, SysStage, SuspendFlags, PnpBusy;
    BOOLEAN Suspended, SleepStopped, Present, PnpStarted, RemoveReceived, Reported;
    BOOLEAN Missing, Deleted, FinalRemove, DeferDelete, DeleteAfterPnp, PnpStopped, Dormant;
    PDEVICE_OBJECT Self, Lower, Pdo, Parent;
    struct _CASE_EXT *NextNode;
    struct _UD_FUNC *Func;
    PCASE_IRP SysIrp;
    NTSTATUS SysStatus;
} *PCASE_EXT;

typedef struct {
    ULONG Count;
    PDEVICE_OBJECT Objects[1];
} DEVICE_RELATIONS, *PDEVICE_RELATIONS;

#define PIRP PCASE_IRP
#define PRDCU_EHCI_EXT PCASE_EXT
#define DoorLeave CaseDoorLeave
#define DoorComplete Complete
#define VOID void
#define PagedPool 1
#define STATUS_IO_TIMEOUT ((NTSTATUS)0xC00000B5UL)
#define STATUS_NOT_SUPPORTED ((NTSTATUS)0xC00000BBUL)
#define STATUS_INVALID_DEVICE_REQUEST ((NTSTATUS)RDCU_EHCI_ST_INVALID_REQUEST)
#define STATUS_BUFFER_TOO_SMALL ((NTSTATUS)RDCU_EHCI_ST_BUFFER_TOO_SMALL)
#define USBD_STATUS_XACT_ERROR 0xC0000011UL
#define IRP_MN_START_DEVICE 0
#define IRP_MN_STOP_DEVICE 2
#define IRP_MN_CANCEL_STOP_DEVICE 4
#define IRP_MN_REMOVE_DEVICE 5
#define IRP_MN_CANCEL_REMOVE_DEVICE 6
#define IRP_MN_SURPRISE_REMOVAL 7
#define IRP_MN_QUERY_STOP_DEVICE 8
#define IRP_MN_QUERY_REMOVE_DEVICE 9
#define IRP_MN_QUERY_ID 10
#define IRP_MN_QUERY_DEVICE_TEXT 11
#define IRP_MN_QUERY_CAPABILITIES 12
#define IRP_MN_QUERY_DEVICE_RELATIONS 13
#define IRP_MN_SET_POWER 0
#define IRP_MN_QUERY_POWER 1
#define IRP_MN_WAIT_WAKE 2

enum { BusRelations, DEV_SUSPEND, DEV_SHUT, SYS_PASS, SYS_QUERY_DONE, SYS_SLEEP_STOP,
       SYS_SHUT, SYS_WAKE_NOD0, SYS_WAKE_DONE, UD_JOB_POWER, PowerDeviceD0 = RDCU_EHCI_D0,
       DevicePowerState = 1, RDCU_EHCI_KIND_FDO = 1, RDCU_EHCI_KIND_DEV_PDO,
       RDCU_EHCI_KIND_HUB_PDO, RDCU_EHCI_KIND_COMP_PDO, TargetDeviceRelation, DeviceTextDescription };
typedef int DEVICE_POWER_STATE;
typedef struct { int Kind; } DOOR_FWDREQ;

static struct _CASE_EXT CaseExt, *Nodes, *Fdos[1];
static struct _CASE_DEV CaseDevice, PdoParent, PdoOtherParent, PdoDevice;
static PIRP CasePowerIrp;
static unsigned int CaseWork, PowerReports, WorkerWaits, PdoDeletes, PdoInvalidates, PdoFrees;
static ULONG NodeCount;
static unsigned int PdoKicks;
static int FailRelations, OmitDuringRemove, DropDuringPnp;
static int Stopping, OnNt = 1;
static LONG PnpVersion;
static ULONG NtMajor, NtVersionReads;
static ULONG WorkerPassMs;
static volatile LONG QuietDeferral;
static volatile ULONG VmmInitState;
static ULONG WorkerInitReads;
static BOOLEAN WorkerBootstrap, WorkerUnloadQuiet;
static int PollTimer, PollTimerDpc;
static LONGLONG PollDue;

static ULONG RdcuEhciOsInitState(void)
{
    CHECK(!OnNt && !CoreState.Held && QuietDeferral != 0, "only the quiet VMM worker reads init state");
    return ++WorkerInitReads == 1 ? 0x4FFFFFFFUL : 0x50000000UL;
}

static void KeSetTimer(int *timer, LARGE_INTEGER due, int *dpc)
{
    CHECK(timer == &PollTimer && dpc == &PollTimerDpc, "poll timer is armed with its DPC");
    PollDue = due.QuadPart;
}
static NTSTATUS WorkerWaitResult = STATUS_TIMEOUT;
static unsigned int WorkerDelays, WorkerLooks;
static BOOLEAN WorkerLine;
static BOOLEAN (*WorkerWatch)(void);
static LONG RdcuEhciJobs;

static void CaseLog(int level, const char *format, ...)
{
    (void)level;
    (void)format;
}
#undef UsbLog
#define UsbLog CaseLog

static void IoCompleteRequest(PIRP irp, int boost)
{
    (void)boost;
    CHECK(!GateLocked && !CaseExt.DoorLock, "a gate-limit IRP completes outside the spin locks");
    irp->Completed++;
}

static void PoStartNextPowerIrp(PIRP irp)
{
    CHECK(irp->Completed == 0 && irp->Passed == 0, "start the next power IRP before disposition");
    irp->Next++;
}

static void IoSkipCurrentIrpStackLocation(PIRP irp)
{
    irp->Skipped++;
}

static void (*CaseLowerPower)(void);

static NTSTATUS PoCallDriver(PDEVICE_OBJECT lower, PIRP irp)
{
    CHECK(lower == CaseExt.Lower && irp->Next == 1 && irp->Skipped == 1,
          "pass the power IRP after starting the next one and skipping the stack slot");
    CHECK(!CoreState.Held && CaseWork != 0, "forward only after gated work and gate release");
    irp->Passed++;
    if (CaseLowerPower != NULL) {
        CaseLowerPower();
    }
    IoCompleteRequest(irp, 0);  /* the fake lower driver owns completion */
    return irp->IoStatus.Status;
}

static POWER_STATE PoSetPowerState(PDEVICE_OBJECT dev, int type, POWER_STATE state)
{
    CHECK(dev == CaseExt.Self && type == DevicePowerState &&
          (ULONG)state.DeviceState == CaseExt.DState, "report the recorded device power state");
    PowerReports++;
    return state;
}

static LONG InterlockedDecrement(LONG *count)
{
    return --*count;
}

static int CaseWait(int *event, int reason, int mode, int alertable, const LARGE_INTEGER *due)
{
    static const LONGLONG bootDue[] = { -10000000L, -9000000L, -100000L, -100000L };

    CHECK(event == &RdcuEhciWorkerEvent && reason == Executive && mode == KernelMode &&
          !alertable, "worker waits on its event");
    WorkerWaits++;
    if (WorkerUnloadQuiet) {
        CHECK(due->QuadPart == -10000000L && CaseWork == 0, "unload wakes the quiet wait");
        Stopping = TRUE;
        return STATUS_SUCCESS;
    }
    if (WorkerBootstrap) {
        CHECK(WorkerWaits <= 4 && due->QuadPart == bootDue[WorkerWaits - 1],
              "quiet worker waits one second in total and resumes 10 ms slices");
        if (WorkerWaits <= 2) {
            CHECK(QuietDeferral && WorkerInitReads == 1 && CaseWork == 0 && !CoreState.Held,
                  "quiet worker skips the pass and keeps the gate free");
            if (WorkerWaits == 1) {
                EventMs += 100;
                return STATUS_SUCCESS;
            }
        } else {
            CHECK(!QuietDeferral && WorkerInitReads == 2, "worker clears quiet deferral at the boundary");
            Stopping = WorkerWaits >= 4;
        }
        return STATUS_TIMEOUT;
    }
    CHECK(due->QuadPart == -100000L, "ordinary worker slice is 10 ms");
    Stopping = WorkerWaits == 2;
    if (*event) {
        *event = 0;
        return STATUS_SUCCESS;
    }
    return WorkerWaitResult;
}

static int CaseWorkerDelay(int mode, int alertable, const LARGE_INTEGER *due)
{
    CHECK(mode == KernelMode && !alertable && due->QuadPart == -100000L,
          "worker gives up a full slice");
    CHECK(!CoreState.Held && CoreOwner == NULL, "worker delays with the DPC gate free");
    WorkerDelays++;
    Stopping = TRUE;
    return STATUS_SUCCESS;
}

static BOOLEAN WorkerWatchLines(void)
{
    CHECK(CoreState.Held && CoreOwner == KeGetCurrentThread(), "worker checks lines under the gate");
    WorkerLooks++;
    return WorkerWatch != NULL ? WorkerWatch() : WorkerLine;
}

static void PsTerminateSystemThread(NTSTATUS st)
{
    CHECK(st == STATUS_SUCCESS && Stopping, "worker exits after the second wake");
}

static void CaseWorkRan(void) { CaseWork++; }

static void CasePowerWork(PIRP irp)
{
    CHECK(CoreState.Held && CoreOwner == KeGetCurrentThread() &&
          irp->Passed == 0 && irp->Completed == 0,
          "power controller work owns the gate and still holds the request");
    CaseWorkRan();
}

static ULONG (*CaseReturnLine)(PRDCU_EHCI_EXT);
static void (*CaseDropLine)(PRDCU_EHCI_EXT);
static int (*CaseSuspendHost)(PRDCU_EHCI_EXT);
static BOOLEAN (*CaseWakeHost)(PRDCU_EHCI_EXT, int);
static void (*CaseRunPowerSteps)(PRDCU_EHCI_EXT, const UCHAR *, int, ULONG, const char *, int);
static unsigned int CaseWakeGone, CaseWakeStop, PowerInvalidates;

#define IntReturnFromDx(ext) (CaseReturnLine == NULL ? EHCI_HEADER_GOOD : CaseReturnLine(ext))

static BOOLEAN CaseWake(PRDCU_EHCI_EXT ext, int gate)
{
    CHECK(CoreState.Held && CoreOwner == KeGetCurrentThread(), "wake owns the gate");
    if (CaseWakeHost != NULL) {
        return CaseWakeHost(ext, gate);
    }
    if (gate == RDCU_EHCI_WAKE_GONE) {
        CaseWakeGone++;
    } else if (gate == RDCU_EHCI_WAKE_STOP) {
        CaseWakeStop++;
    }
    ext->SleepStopped = ext->Suspended = FALSE;
    CaseWorkRan();
    return gate == RDCU_EHCI_WAKE_GONE || gate == RDCU_EHCI_WAKE_STOP;
}
static void CaseCoreLeave(void)
{
    CHECK(CoreOwner == KeGetCurrentThread() && CoreState.Held, "release the owned core gate");
    CoreOwner = NULL;
    (void)RdcuEhciCoreGateLeave(&CoreState);
    CaseWorkRan();
}
#define CoreLeave() CaseCoreLeave()
#define RdcuEhciCoreLeave() CaseCoreLeave()
#define RdcuEhciCoreEnterRundown() ((void)CoreEnter(CoreRundown))
#define TakeOverStarts() CaseWorkRan()
#define RdcuEhciPollAll() CaseWorkRan()
static void WorkAll(void);
#define UsbdiService() (CaseWorkRan(), 0)
#define RdcuEhciTreeService() CaseWorkRan()
#define RdcuEhciDoorService(ext) ((void)(ext), CaseWorkRan())
#define WorkerEnd9x() CaseWorkRan()
#define RDCU_EHCI_HC_MAX 1
#define ShutStop(ext) ((void)(ext), CasePowerWork(CasePowerIrp))
#define SleepStop(ext) ((void)(ext), CasePowerWork(CasePowerIrp))
#define WakeHandle(ext, gate) CaseWake(ext, gate)
#define HcSuspend(ext) (CasePowerWork(Irp), CaseSuspendHost != NULL ? CaseSuspendHost(ext) : \
                        CaseDropLine == NULL ? USB_OK : RDCU_EHCI_R_NOT_SUPPLIED)

static void CasePowerSteps(PRDCU_EHCI_EXT ext, const UCHAR *steps, int n)
{
    int i;

    CaseWorkRan();
    for (i = 0; i < n; i++) {
        if (steps[i] == RDCU_EHCI_STEP_DROP_LINE && CaseDropLine != NULL) {
            CaseDropLine(ext);
        }
    }
}

#define RunSteps(ext, steps, n, flags, msg, r) \
    (CaseRunPowerSteps != NULL ? CaseRunPowerSteps(ext, steps, n, flags, msg, r) : \
     CasePowerSteps(ext, steps, n))
#define PmState(ext) ((void)(ext), 0)
#define IoInvalidateDeviceState(dev) ((void)(dev), PowerInvalidates++, CaseWorkRan())
#define DoorIsPdo(ext) ((void)(ext), FALSE)
#define DoorIsHubFdo(ext) ((void)(ext), TRUE)
#define DoorCtrlLogx(ext, buf, in, out, info) \
    ((void)(ext), (void)(buf), (void)(in), (void)(out), (void)(info), CaseWorkRan(), STATUS_SUCCESS)
#define DoorCtrlRequest(ext, what, buf, out, info) DoorCtrlLogx(ext, buf, what, out, info)
#define DoorController(ext) (CaseWorkRan(), (ext))
#define DoorHubRequest(ext, ctrl, what, buf, in, out, info, fwd) \
    ((void)(ctrl), (void)(what), (void)(fwd), DoorCtrlLogx(ext, buf, in, out, info))
#define DoorForward(ext, ctrl, irp, fwd) \
    ((void)(ext), (void)(ctrl), (void)(irp), (void)(fwd), CaseWorkRan(), STATUS_SUCCESS)
#define ObReferenceObject(dev) ((void)(dev), CaseWorkRan())
#define DormantWait(ext) ((void)(ext), CaseWorkRan())
static void IoDeleteDevice(PDEVICE_OBJECT dev)
{
    CHECK(dev->DeviceExtension == &CaseExt && CaseExt.Deleted, "claim the delete first");
    PdoDeletes++;
}
static void IoInvalidateDeviceRelations(PDEVICE_OBJECT pdo, int type)
{
    CHECK(pdo == &PdoParent && type == BusRelations, "invalidate the node's actual parent");
    PdoInvalidates++;
}
static void UsbdiFreeFunc(struct _UD_FUNC *func)
{
    CHECK(func == CaseExt.Func && CaseExt.Deleted, "release function at PDO delete");
    PdoFrees++;
}
#define RdcuPlatIsNt() OnNt
static LONG InterlockedCompareExchange(volatile LONG *value, LONG newValue, LONG expected)
{
    LONG old = *value;

    if (old == expected) *value = newValue;
    return old;
}
static unsigned int RdcuCoexNtMajor(unsigned long *major)
{
    NtVersionReads++;
    *major = NtMajor;
    return NtMajor != 0;
}
#define RdcuEhciDoorDevStop(ext, gone) ((void)(ext), (void)(gone), CaseWorkRan())
#define RdcuEhciDoorDevStart(ext) ((void)(ext), CaseWorkRan())
#define RdcuEhciTreeKick() (PdoKicks++, CaseWorkRan())
static NTSTATUS Complete(PIRP irp, NTSTATUS status, ULONG_PTR info);
NTSTATUS RdcuEhciTreeRelations(PDEVICE_OBJECT parent, PIRP irp);
void RdcuEhciTreeDropChildren(PDEVICE_OBJECT parent);
static NTSTATUS UsbdiPnp(struct _UD_FUNC *func, PIRP irp)
{
    CHECK(func == CaseExt.Func && CaseExt.PnpBusy != 0, "function remains pinned during PnP");
    if (OmitDuringRemove) {
        struct _CASE_IRP relations;
        memset(&relations, 0, sizeof(relations));
        CHECK(RdcuEhciTreeRelations(&PdoParent, &relations) == STATUS_SUCCESS,
              "a concurrent omitting answer succeeds");
        free((void *)relations.IoStatus.Information);
        CHECK(CaseExt.Missing && PdoDeletes == 0, "omission while REMOVE owns the PDO");
    }
    if (DropDuringPnp) {
        RdcuEhciTreeDropChildren(&PdoParent);
        CHECK(PdoDeletes == 0 && CaseExt.DeleteAfterPnp, "parent drop leaves a busy PDO pinned");
    }
    return Complete(irp, STATUS_SUCCESS, 0);
}
static NTSTATUS NodeQueryId(PRDCU_EHCI_EXT ext, PIRP irp, int type)
{
    (void)type;
    CHECK(ext == &CaseExt && ext->PnpBusy != 0, "PDO remains pinned for QUERY_ID");
    return Complete(irp, irp->IoStatus.Status, irp->IoStatus.Information);
}
#define NodeCapabilities(ext, irp) NodeQueryId(ext, irp, 0)
#define CopyText(text) ((PWCHAR)0)
static NTSTATUS UsbdiPower(struct _UD_FUNC *func, PIRP irp)
{
    (void)func;
    CHECK(0, "no function call on a deleted PDO");
    return Complete(irp, STATUS_SUCCESS, 0);
}
#undef ExAllocatePoolWithTag
#define ExAllocatePoolWithTag(pool, size, tag) (FailRelations ? NULL : malloc(size))
#define PassDown(ext, irp) ((void)(ext), (void)(irp), CaseWorkRan(), STATUS_SUCCESS)

static void JobW(void *ctx)
{
    (void)ctx;
    CaseWorkRan();
}

static struct _CASE_STACK CaseStack;
#define IoGetCurrentIrpStackLocation(irp) ((void)(irp), &CaseStack)
#define KeWaitForSingleObject CaseWait
#define KeDelayExecutionThread CaseWorkerDelay
#define KeAcquireSpinLock HubLock
#define KeReleaseSpinLock HubUnlock
#define IntWatchAll WorkerWatchLines
#include "test_ehci_callers.inc"
#undef IntWatchAll
#undef KeWaitForSingleObject
#undef KeDelayExecutionThread
#undef KeAcquireSpinLock
#undef KeReleaseSpinLock

static void test_quiet_callers(void)
{
    memset(&CoreState, 0, sizeof(CoreState));
    CoreOwner = NULL;
    Fdos[0] = NULL;
    WorkerLine = FALSE;
    WorkerWaitResult = STATUS_TIMEOUT;
    OnNt = FALSE;
    QuietDeferral = 1;
    Stopping = WorkerWaits = WorkerInitReads = CaseWork = 0;
    WorkerBootstrap = TRUE;
    PollTimerArm(FALSE);
    CHECK(PollDue == -10000000L, "VMM timer arms for one second during bootstrap");
    PollTimerArm(TRUE);
    CHECK(PollDue == -(LONGLONG)POLL_PERIOD_MS * 10000, "but keeps its pace while a thread waits for the gate");
    WorkerThread(NULL);
    WorkerBootstrap = FALSE;
    CHECK(WorkerWaits == 4 && WorkerInitReads == 2 && CaseWork > 1,
          "VMM worker resumes service and stops reading the init state");
    PollTimerArm(FALSE);
    CHECK(PollDue == -(LONGLONG)POLL_PERIOD_MS * 10000, "VMM timer returns to its normal period");

    QuietDeferral = 1;
    Stopping = WorkerWaits = WorkerInitReads = CaseWork = 0;
    WorkerUnloadQuiet = TRUE;
    WorkerThread(NULL);
    WorkerUnloadQuiet = FALSE;
    CHECK(WorkerWaits == 1 && WorkerInitReads == 1 && CaseWork == 1 && QuietDeferral,
          "unload ends quiet deferral promptly without doing a work pass");

    OnNt = TRUE;
    QuietDeferral = 0;
    Stopping = WorkerWaits = WorkerInitReads = CaseWork = 0;
    PollTimerArm(FALSE);
    CHECK(PollDue == -(LONGLONG)POLL_PERIOD_MS * 10000, "NT timer starts at its normal period");
    WorkerThread(NULL);
    CHECK(WorkerWaits == 2 && WorkerInitReads == 0 && CaseWork != 0,
          "NT worker starts with ordinary pacing and never reads VMM state");
}

static void reset_gate_caller(PIRP irp, unsigned int limit)
{
    memset(irp, 0, sizeof(*irp));
    CasePowerIrp = irp;
    memset(&CaseStack, 0, sizeof(CaseStack));
    memset(&CaseExt, 0, sizeof(CaseExt));
    CaseDevice.DeviceExtension = &CaseExt;
    CaseExt.Lower = CaseExt.Self = &CaseDevice;
    CaseExt.PowerRefs = 1;  /* removing FDO: only the work item's reference is left */
    irp->IoStatus.Status = STATUS_UNSUCCESSFUL;
    irp->IoStatus.Information = 19;
    memset(&CoreState, 0, sizeof(CoreState));
    memset(&GateOtherWaiter, 0, sizeof(GateOtherWaiter));
    (void)RdcuEhciCoreGateEnter(&CoreState, &GateOtherWaiter);
    CoreOwner = &GateOtherThread;
    CoreHoldLogged = TRUE;  /* this episode has already been logged */
    GateWaitAnswers = NULL;
    GateWaits = GateDelays = GateSuccesses = GateSuccessAt = 0;
    GateWaitCount = limit + 1;       /* Let an unbounded variant finish. */
    GateReleaseDelay = limit + 2;
    GateLimit = limit;
    CaseWork = PowerReports = CaseWakeGone = CaseWakeStop = PowerInvalidates = 0;
    CaseReturnLine = NULL;
    CaseDropLine = NULL;
    CaseSuspendHost = NULL;
    CaseWakeHost = NULL;
    CaseRunPowerSteps = NULL;
}

static void check_gate_caller(void)
{
    CHECK(GateWaits == GateLimit && GateDelays == GateLimit,
          "the caller reached its real gate limit");
    CHECK(CoreState.Held && CoreOwner == &GateOtherThread && !GateLocked && CaseWork == 0,
          "the other owner retains the gate and no gated work runs");
}

static void check_power_caller(PIRP irp, NTSTATUS status, unsigned int passed)
{
    CHECK(irp->IoStatus.Status == status && irp->Completed == 1 &&
          irp->Passed == passed && irp->Next == 1, "set-power is disposed of once with the lower status");
    CHECK(CaseExt.PowerRefs == 0 && CaseExt.PowerIdle && RdcuEhciJobs == 0,
          "power rundown and queued job count are released");
    CHECK(GateDelays == GateReleaseDelay && !CoreState.Held && CoreOwner == NULL && CaseWork >= 2,
          "power waits beyond the ordinary request limit, serves the controller and releases the gate");
}

static void test_gate_callers(void)
{
    struct _CASE_IRP irp;
    struct _UD_FUNC func;
    struct _CASE_URB urb;
    UD_JOB *job;
    unsigned int i;
    static const UCHAR cancel[] = { IRP_MN_CANCEL_STOP_DEVICE, IRP_MN_CANCEL_REMOVE_DEVICE };
    static const ULONG sysStages[] = { SYS_SLEEP_STOP, SYS_SHUT, SYS_WAKE_NOD0, SYS_WAKE_NOD0 };
    static const LONG sysPaths[] = { RDCU_EHCI_PATH_S14_NOREQ, RDCU_EHCI_PATH_S5_NOREQ,
                                    RDCU_EHCI_PATH_S0_NOD0, RDCU_EHCI_PATH_S0_NOD0 };

    reset_gate_caller(&irp, 100);
    Stopping = WorkerWaits = WorkerPassMs = 0;
    WorkerThread(NULL);
    CHECK(WorkerWaits == 2 && WorkerPassMs == 0, "skipped worker returns to its wait without publishing a pass");
    check_gate_caller();

    memset(&CoreState, 0, sizeof(CoreState));
    CoreOwner = NULL;
    Stopping = WorkerWaits = WorkerDelays = WorkerLooks = 0;
    WorkerLine = TRUE;
    WorkerWaitResult = STATUS_SUCCESS;
    WorkerThread(NULL);
    CHECK(WorkerWaits == 1 && WorkerDelays == 1 && WorkerLooks == 2,
          "live worker yields after one pass even if its next event would be signalled");

    Stopping = WorkerWaits = WorkerDelays = WorkerLooks = 0;
    WorkerLine = FALSE;
    WorkerWaitResult = STATUS_UNSUCCESSFUL;
    WorkerThread(NULL);
    CHECK(WorkerWaits == 1 && WorkerDelays == 1 && WorkerLooks == 0,
          "unsatisfied wait gives up a slice before trying the gate");
    WorkerWaitResult = STATUS_TIMEOUT;

    reset_gate_caller(&irp, 600000);
    RdcuEhciGateOpen(&CaseExt.Gate);
    irp.AssociatedIrp.SystemBuffer = &func;
    CaseStack.Parameters.DeviceIoControl.IoControlCode = 0x220408; /* hub node information */
    CHECK(RdcuEhciDoorControl(&CaseDevice, &irp) == STATUS_IO_TIMEOUT &&
          irp.Completed == 1 && irp.IoStatus.Information == 0 && CaseExt.Gate.Count == 0,
          "hub query times out once and drops its receiver count");
    check_gate_caller();

    reset_gate_caller(&irp, 600000);
    {
        DEVICE_RELATIONS old;
        old.Count = 0;
        irp.IoStatus.Information = (ULONG_PTR)&old;
        CaseStack.Parameters.QueryDeviceRelations.Type = BusRelations;
        CHECK(HubRelations(&CaseExt, &irp) == STATUS_IO_TIMEOUT &&
              irp.Completed == 1 && irp.IoStatus.Information == 0 && irp.Passed == 0,
              "BusRelations failure completes once in the root hub");
    }
    check_gate_caller();

    reset_gate_caller(&irp, 600000);
    func.Pending = RdcuEhciJobs = 1;
    urb.UrbHeader.Status = 0;
    job = malloc(sizeof(*job));
    if (job == NULL) exit(1);
    job->F = &func;
    job->Irp = &irp;
    job->Urb = &urb;
    job->Code = 0;
    JobWork(job);
    CHECK(irp.IoStatus.Status == STATUS_IO_TIMEOUT && irp.Completed == 1 &&
          urb.UrbHeader.Status == USBD_STATUS_XACT_ERROR && func.Pending == 0 && RdcuEhciJobs == 0,
          "USB job times out once and releases function and unload references");
    check_gate_caller();

    for (i = 0; i < sizeof(cancel) / sizeof(cancel[0]); i++) {
        reset_gate_caller(&irp, 600000);
        CaseStack.MinorFunction = cancel[i];
        CaseExt.Func = &func;
        CaseExt.Kind = RDCU_EHCI_KIND_DEV_PDO;
        CHECK(RdcuEhciTreePdoPnp(&CaseExt, &irp) == STATUS_SUCCESS && irp.IoStatus.Status == STATUS_SUCCESS &&
              irp.Completed == 1 && !CaseExt.PnpBusy && CaseExt.Func == &func,
              "PnP cancellation succeeds once without taking the device busy");
        check_gate_caller();
    }

    for (i = 0; i < 2; i++) {
        reset_gate_caller(&irp, 600000);
        CaseExt.DevStage = i == 0 ? DEV_SUSPEND : DEV_SHUT;
        CaseExt.DevTarget = PowerDeviceD0 + 3;
        CaseExt.DState = PowerDeviceD0;
        irp.IoStatus.Status = STATUS_SUCCESS;
        PowerSuspend(&CaseExt, &irp);
        check_power_caller(&irp, STATUS_SUCCESS, 1);
        CHECK(PowerReports == 1 && CaseExt.DState == CaseExt.DevTarget &&
              CaseExt.Suspended == (i == 0),
              "Dx reports its state after suspend or S5 stop");
    }

    for (i = 0; i < 2; i++) {
        NTSTATUS lower = i == 0 ? STATUS_SUCCESS : STATUS_DEVICE_NOT_CONNECTED;
        reset_gate_caller(&irp, 600000);
        CaseExt.DState = PowerDeviceD0 + 3;
        CaseExt.Suspended = TRUE;
        irp.IoStatus.Status = lower;
        StartNextAt(&irp, RDCU_EHCI_PATH_RESUME, RDCU_EHCI_AT_DCOMPLETION);
        PowerResume(&CaseExt, &irp);
        check_power_caller(&irp, lower, 0);
        CHECK(PowerReports == (i == 0 ? 1U : 0U) && !CaseExt.Suspended &&
              CaseExt.DState == (ULONG)(PowerDeviceD0 + (i == 0 ? 0 : 3)),
              "D0 serves the suspended core and records only a successful device transition");
    }

    for (i = 0; i < sizeof(sysStages) / sizeof(sysStages[0]); i++) {
        NTSTATUS lower = i == 3 ? STATUS_DEVICE_NOT_CONNECTED : STATUS_SUCCESS;
        reset_gate_caller(&irp, 600000);
        RdcuEhciJobs = 1;
        irp.IoStatus.Status = CaseExt.SysStatus = lower;
        CaseExt.SysIrp = &irp;
        CaseExt.SysStage = sysStages[i];
        CaseExt.SleepStopped = i >= 2;
        StartNextAt(&irp, sysPaths[i], i < 2 ? RDCU_EHCI_AT_DISPATCH_FAIL : RDCU_EHCI_AT_SCOMPLETION);
        SysWork(&CaseExt);
        check_power_caller(&irp, lower, i < 2 ? 1 : 0);
        CHECK(CaseExt.SysIrp == NULL && CaseExt.SleepStopped == (i == 0),
              "system work clears the IRP slot and records or serves the stopped state");
    }
}


/* The staged tree owns PnP ordering, relations, deletion and dispatch.
   The fixtures model a held object reference and the lower PnP replies. */
static void reset_tree_pdo(ULONG kind, int nt)
{
    static struct _UD_FUNC func;
    static struct _CASE_EXT parent;

    memset(&CaseExt, 0, sizeof(CaseExt));
    memset(&CoreState, 0, sizeof(CoreState));
    CoreOwner = NULL;
    parent.Reported = TRUE;
    PdoParent.DeviceExtension = &parent;
    PdoDevice.DeviceExtension = &CaseExt;
    CaseExt.Kind = kind;
    CaseExt.Present = CaseExt.Reported = TRUE;
    CaseExt.Parent = &PdoParent;
    CaseExt.Self = &PdoDevice;
    CaseExt.Func = kind == RDCU_EHCI_KIND_DEV_PDO ? &func : NULL;
    Nodes = &CaseExt;
    NodeCount = 1;
    OnNt = nt;
    NtMajor = nt ? 5 : 0;
    NtVersionReads = 0;
    PnpVersion = PnpVersionUnread;
    PdoDeletes = PdoInvalidates = PdoFrees = PdoKicks = CaseWork = 0;
    FailRelations = OmitDuringRemove = DropDuringPnp = 0;
}

static void tree_pdo_pnp(UCHAR minor, NTSTATUS expected, ULONG_PTR expectedInfo)
{
    struct _CASE_IRP irp;
    memset(&irp, 0, sizeof(irp));
    irp.IoStatus.Status = STATUS_UNSUCCESSFUL;
    irp.IoStatus.Information = 19;
    CaseStack.MinorFunction = minor;
    CHECK(RdcuEhciTreePdoPnp(&CaseExt, &irp) == expected && irp.IoStatus.Status == expected &&
          irp.IoStatus.Information == expectedInfo && irp.Completed == 1,
          "PnP IRP completed once with its expected status");
}

static void tree_pdo_remove(void)
{
    tree_pdo_pnp(IRP_MN_REMOVE_DEVICE, STATUS_SUCCESS, 0);
}

static void tree_pdo_pass(void)
{
    RdcuEhciCoreEnterRundown();
    PassDeleteDue(NULL);
    RdcuEhciCoreLeave();
}

static void tree_pdo_answer(PDEVICE_OBJECT parent, NTSTATUS expected)
{
    struct _CASE_IRP irp;
    memset(&irp, 0, sizeof(irp));
    CHECK(RdcuEhciTreeRelations(parent, &irp) == expected, "relations returns the expected status");
    if (expected == STATUS_SUCCESS) {
        PDEVICE_RELATIONS rel = (PDEVICE_RELATIONS)irp.IoStatus.Information;

        CHECK(rel != NULL && rel->Count == 0, "the relations answer omits the PDO");
        free(rel);
    }
}

static void tree_pdo_carried_answer(void)
{
    struct _CASE_IRP irp;
    PDEVICE_RELATIONS old = malloc(sizeof(*old));
    PDEVICE_RELATIONS rel;

    if (old == NULL) exit(1);
    old->Count = 1;
    old->Objects[0] = &PdoDevice;
    memset(&irp, 0, sizeof(irp));
    irp.IoStatus.Information = (ULONG_PTR)old;
    CHECK(RdcuEhciTreeRelations(&PdoParent, &irp) == STATUS_SUCCESS, "incoming relations preserved");
    rel = (PDEVICE_RELATIONS)irp.IoStatus.Information;
    CHECK(rel->Count == 1 && rel->Objects[0] == &PdoDevice && !CaseExt.Missing,
          "a PDO carried by an incoming answer has not yet been omitted");
    free(rel);
}

static void tree_pdo_final_delete(void)
{
    unsigned int work = CaseWork;
    struct _CASE_IRP irp;

    CHECK(PdoDeletes == 1 && CaseExt.Deleted && NodeCount == 0 && Nodes == NULL,
          "the PDO has been unlinked and deleted once");
    CHECK(CaseExt.Func == NULL, "deletion releases the USB function");
    tree_pdo_remove();
    tree_pdo_pnp(IRP_MN_SURPRISE_REMOVAL, STATUS_SUCCESS, 0);
    tree_pdo_pnp(IRP_MN_CANCEL_REMOVE_DEVICE, STATUS_UNSUCCESSFUL, 19);
    memset(&irp, 0, sizeof(irp));
    irp.IoStatus.Status = STATUS_UNSUCCESSFUL;
    irp.IoStatus.Information = 19;
    CaseStack.MinorFunction = IRP_MN_SET_POWER;
    CaseStack.Parameters.Power.Type = DevicePowerState;
    CHECK(RdcuEhciTreePdoPower(&CaseExt, &irp) == STATUS_UNSUCCESSFUL &&
          irp.Completed == 1 && irp.Next == 1 && irp.IoStatus.Information == 19,
          "deleted PDO preserves power status and starts the next power IRP");
    CHECK(PdoDeletes == 1 && work == CaseWork && !CoreState.Held,
          "late IRPs touch neither the tree, the USB function nor the core");
}

static void test_winwdm_nt_pdo(ULONG kind)
{
    unsigned int kicks;

    reset_tree_pdo(kind, 1);
    NtMajor = 4;
    tree_pdo_remove();
    CHECK(OnNt && !CaseExt.FinalRemove && NtVersionReads == 1,
          "NT 4.0 uses the later-answer rule");
    CHECK(PdoDeletes == 0 && CaseExt.RemoveReceived, "rdc-winwdm removes the still-listed PDO");
    CaseExt.Present = FALSE;
    tree_pdo_pass();
    CHECK(PdoDeletes == 0 && !CaseExt.Missing, "unplug waits for the first relations answer");
    tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
    tree_pdo_pass();
    CHECK(PdoDeletes == 0 && CaseExt.Missing && PdoInvalidates != 0,
          "omission requests the follow-up without a second REMOVE");
    tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
    kicks = PdoKicks;
    tree_pdo_pass();
    CHECK(PdoDeletes == 1 && Nodes == NULL && CaseExt.Func == NULL &&
          PdoFrees == (unsigned int)(kind == RDCU_EHCI_KIND_DEV_PDO) && PdoKicks == kicks + 1,
          "the old instance releases its node and function and the worker can retry replug");
}

static void test_tree_pdo_callers(void)
{
    static const ULONG kinds[] = { RDCU_EHCI_KIND_DEV_PDO, RDCU_EHCI_KIND_HUB_PDO, RDCU_EHCI_KIND_COMP_PDO };
    static const ULONG majors[] = { 0, 4, 5 };
    unsigned int i, version;
    int nt, goneFirst;

    reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, 0);
    tree_pdo_remove();
    CHECK(!CaseExt.FinalRemove && NtVersionReads == 0, "VMM never reads the NT version");

    reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, 1);
    NtMajor = 0;
    tree_pdo_remove();
    CHECK(!CaseExt.FinalRemove && NtVersionReads == 1, "REMOVE can arrive before the version is readable");
    CaseExt.Present = FALSE;
    tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
    NtMajor = 5;
    tree_pdo_remove();
    CHECK(!CaseExt.FinalRemove && PnpVersion == PnpVersionFinalRemove && NtVersionReads == 2,
          "the discovered NT version leaves the first PDO on its deferred path");
    tree_pdo_pass();
    CHECK(PdoDeletes == 0, "a later REMOVE cannot bypass the first PDO's deferral");
    tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
    tree_pdo_pass();
    CHECK(PdoDeletes == 1, "the worker releases a PDO removed before the version was readable");

    reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, 1);
    PnpVersion = PnpVersionFinalRemove;
    tree_pdo_remove();
    CHECK(CaseExt.FinalRemove && NtVersionReads == 0, "a later PDO uses the cached NT 5+ answer");
    CaseExt.Present = FALSE;
    tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
    tree_pdo_remove();
    CHECK(PdoDeletes == 1, "the native NT 5+ PDO is released by the final REMOVE");

    reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, 1);
    RdcuEhciCoreEnterRundown();
    NodeDelete(&CaseExt);
    NodeDelete(&CaseExt);
    RdcuEhciCoreLeave();
    CHECK(PdoDeletes == 1 && PdoFrees == 1, "NodeDelete itself guards repeated deletion");

    for (i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
        static const UCHAR queries[] = { IRP_MN_QUERY_ID, IRP_MN_QUERY_CAPABILITIES,
                                        IRP_MN_QUERY_DEVICE_RELATIONS, IRP_MN_CANCEL_STOP_DEVICE,
                                        IRP_MN_CANCEL_REMOVE_DEVICE };
        unsigned int j;

        test_winwdm_nt_pdo(kinds[i]);
        for (j = 0; j < sizeof(queries) / sizeof(queries[0]); j++) {
            struct _CASE_IRP irp;
            int cancel = j >= 3;

            reset_gate_caller(&irp, 600000);
            CaseExt.Kind = kinds[i];
            tree_pdo_pnp(queries[j], cancel ? STATUS_SUCCESS : STATUS_IO_TIMEOUT, cancel ? 19 : 0);
            check_gate_caller();
        }
    }

    for (i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
        for (version = 0; version < sizeof(majors) / sizeof(majors[0]); version++) {
            for (goneFirst = 0; goneFirst <= 1; goneFirst++) {
                int finalRemove = majors[version] >= 5;

                reset_tree_pdo(kinds[i], majors[version] != 0);
                NtMajor = majors[version];
                CaseExt.Present = !goneFirst;
                tree_pdo_remove();
                CHECK(PdoDeletes == 0 && CaseExt.RemoveReceived, "early REMOVE keeps the reported PDO");
                CHECK(CaseExt.FinalRemove == finalRemove, "first REMOVE selects the platform's removal policy");
                CaseExt.Present = FALSE;
                tree_pdo_pass();
                CHECK(PdoDeletes == 0, "unplug and worker pass before omission keep the PDO");
                tree_pdo_answer(&PdoOtherParent, STATUS_SUCCESS);
                CHECK(!CaseExt.Missing, "another parent's answer does not mark the node missing");
                FailRelations = 1;
                tree_pdo_answer(&PdoParent, STATUS_INSUFFICIENT_RESOURCES);
                CHECK(!CaseExt.Missing, "a failed relations answer does not mark the node missing");
                FailRelations = 0;
                tree_pdo_carried_answer();
                tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
                CHECK(CaseExt.Missing, "the omitting answer marks the node missing");
                tree_pdo_pass();
                CHECK(PdoDeletes == 0, "the omitting answer keeps the PDO");
                if (finalRemove) {
                    tree_pdo_remove();
                } else {
                    CHECK(CaseExt.DeferDelete && PdoInvalidates != 0,
                          "the omitting answer defers deletion and requests another query");
                    tree_pdo_answer(&PdoOtherParent, STATUS_SUCCESS);
                    tree_pdo_pass();
                    CHECK(PdoDeletes == 0 && CaseExt.DeferDelete,
                          "a sibling answer leaves deletion deferred");
                    tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
                    CHECK(!CaseExt.DeferDelete, "the later parent answer clears the deletion deferral");
                    tree_pdo_pass();
                }
                tree_pdo_final_delete();
                CHECK(PdoFrees == (unsigned int)(i == 0), "release the old instance's function once");
            }
        }
    }

    for (nt = 0; nt <= 1; nt++) {
        reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, nt);
        CaseExt.Present = FALSE;
        tree_pdo_pass();
        CHECK(PdoDeletes == 0, "plain unplug keeps the PDO before omission");
        tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
        tree_pdo_pass();
        CHECK(PdoDeletes == 0, "plain unplug still waits for REMOVE");
        tree_pdo_remove();
        if (!nt) {
            tree_pdo_pass();
            CHECK(PdoDeletes == 0 && PdoInvalidates != 0, "98/ME REMOVE waits for the next answer");
            tree_pdo_pnp(IRP_MN_QUERY_ID, STATUS_SUCCESS, 0);
            CHECK(PdoDeletes == 0, "98/ME can query a PDO after REMOVE in the same pass");
            tree_pdo_answer(&PdoParent, STATUS_SUCCESS);
            tree_pdo_pass();
        }
        tree_pdo_final_delete();

        reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, nt);
        CaseExt.Present = CaseExt.Reported = FALSE;
        CaseExt.PnpBusy = 1;
        tree_pdo_pass();
        CHECK(PdoDeletes == 0, "worker keeps a busy never-reported PDO");
        CaseExt.PnpBusy = 0;
        tree_pdo_pass();
        tree_pdo_final_delete();

        reset_tree_pdo(RDCU_EHCI_KIND_HUB_PDO, nt);
        CaseExt.Reported = FALSE;
        RdcuEhciTreeDropChildren(&PdoParent);
        tree_pdo_final_delete();

        reset_tree_pdo(RDCU_EHCI_KIND_COMP_PDO, nt);
        tree_pdo_remove();
        RdcuEhciTreeDropChildren(&PdoParent);
        tree_pdo_final_delete();

        reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, nt);
        CaseExt.Func = NULL;
        RdcuEhciTreeDropChildren(&PdoParent);
        CHECK(CaseExt.Parent == NULL && CaseExt.Missing && PdoDeletes == 0,
              "parent removal leaves a reported orphan for its own REMOVE");
        tree_pdo_pass();
        CHECK(PdoDeletes == 0, "worker keeps an orphan until it receives REMOVE");
        tree_pdo_remove();
        if (!nt) {
            tree_pdo_pass();
            CHECK(PdoDeletes == 0, "98/ME orphan REMOVE keeps the PDO for later relations");
            tree_pdo_answer(&PdoOtherParent, STATUS_SUCCESS);
            tree_pdo_pass();
        }
        tree_pdo_final_delete();
    }

    reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, 1);
    CaseExt.Present = FALSE;
    OmitDuringRemove = 1;
    tree_pdo_remove();
    OmitDuringRemove = 0;
    CHECK(PdoDeletes == 0, "NT REMOVE begun before omission cannot delete when it completes");
    tree_pdo_remove();
    tree_pdo_final_delete();

    for (nt = 0; nt <= 1; nt++) {
        reset_tree_pdo(RDCU_EHCI_KIND_DEV_PDO, nt);
        tree_pdo_remove();
        DropDuringPnp = 1;
        tree_pdo_pnp(IRP_MN_QUERY_ID, STATUS_SUCCESS, 0);
        RdcuEhciTreeDropChildren(&PdoParent);
        CHECK(PdoFrees == 1, "a second parent drop cannot free the function again");
        tree_pdo_final_delete();
    }
    OnNt = 1;
}

#undef IntReturnFromDx
#include "test_ehci_power.h"
