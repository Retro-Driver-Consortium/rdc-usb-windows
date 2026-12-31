/*
 * test_s5dev.c - the shutdown's device request (issue 0129), the drivers' own
 * functions run on a fake power manager: rdcuxhci.sys's completion of the
 * system request and its direct transition, rdcuehci.sys's power dispatch and
 * its system work item (stage_s5dev.py). On Windows 95, 98 and ME no device
 * D3 is asked for at S5, and an xHCI whose halt is not proved has its bus
 * mastering ended instead; on the NT family it is asked for as before.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>
#include "../wdm/rdcu_s5hb.h"
#include "../ehci/rdcu_ehci_pure.h"
#include "test_harness.h"

typedef long NTSTATUS;
typedef NTSTATUS *PNTSTATUS;
#define DEVICE_POWER_STATE int
typedef union { ULONG SystemState; int DeviceState; } POWER_STATE;
typedef struct { int Unused; } *PDEVICE_OBJECT;
typedef struct { NTSTATUS Status; } IO_STATUS_BLOCK, *PIO_STATUS_BLOCK;
typedef struct {
    UCHAR MinorFunction;
    struct { struct { int Type; POWER_STATE State; } Power; } Parameters;
} *PIO_STACK_LOCATION, CASE_STACK;
typedef struct { IO_STATUS_BLOCK IoStatus; CASE_STACK Stack; } *PIRP, CASE_IRP;

#define STATUS_UNSUCCESSFUL ((NTSTATUS)0xC0000001UL)
#define STATUS_MORE_PROCESSING_REQUIRED ((NTSTATUS)0xC0000016UL)
#define STATUS_SUCCESS 0L
#define STATUS_PENDING 0x103L
#define NT_SUCCESS(s) ((NTSTATUS)(s) >= 0)
#define IRP_MN_SET_POWER 2
#define IRP_MN_QUERY_POWER 3
#define IO_NO_INCREMENT 0
#define SystemPowerState 0
#define DevicePowerState 1
#define PowerSystemWorking 1
#define PowerSystemSleeping3 4
#define PowerSystemShutdown 6
#define PowerDeviceD0 1
#define PowerDeviceD3 4

/* What the fake power manager and the drivers' own helpers were asked. */
static int Vmm;
static NTSTATUS RequestAnswer;
static int Asked, AskedState, Deferred, DeferredKind, Finished, HandedOver;
static int Stops, Passed, Queued, QueuedSystem, Suspends, HaltProven, MasterOff;

#define RdcuPlatIsVmm() (Vmm)
#define IoGetCurrentIrpStackLocation(irp) (&(irp)->Stack)
#define IoMarkIrpPending(irp) ((void)(irp))
#define IoSkipCurrentIrpStackLocation(irp) ((void)(irp))
#define IoCopyCurrentIrpStackLocationToNext(irp) ((void)(irp))
#define IoSetCompletionRoutine(irp, f, c, a, b, d) ((void)(irp))
#define IoCompleteRequest(irp, boost) ((void)(irp), Finished++)
#define IoInvalidateDeviceState(pdo) ((void)0)
#define PoStartNextPowerIrp(irp) ((void)(irp))
#define PoSetPowerState(dev, type, state) (state)
#define PoCallDriver(dev, irp) ((void)(irp), Passed++, STATUS_PENDING)
#define PoRequestPowerIrp(pdo, minor, state, done, ctx, irp) \
    (Asked++, AskedState = (state).DeviceState, RequestAnswer)

/* ---- rdcuxhci.sys ---- */

typedef struct {
    struct { ULONG SystemPower; int DevicePower; } Common;
    struct { int Hc; } *Core;
    void *Ctl;
    PDEVICE_OBJECT Pdo;
    PIRP PendingSystemIrp;
    int ControllerStarted, SuspendedInD0, PowerDirectWant;
    ULONG PowerRequestFailures, SuspendHaltProven, WakesWithoutPower;
} *PHCD_CONTROLLER, CASE_HC;

#define HCD_POWER_WORK_DIRECT 3UL
#define HCD_POWER_WORK_SHUT 4UL
#define HCD_LEAVE_DIRECT 1
#define HCD_SHUT_DIRECT 2UL
#define XhciTolShutLatch(s) ((s) == PowerSystemShutdown)
#define hcdPowerDefer(hc, irp, kind) (Deferred++, DeferredKind = (int)(kind))
#define hcdSystemDeviceDone 0
#define HcdIoLeave(hc) ((void)(hc))
#define HcdPowerGateEnter(hc) ((void)(hc))
#define HcdPowerGateLeave(hc) ((void)(hc))
#define HcdEnumLeaveRaise(core, bit) ((void)0)
#define HcdEnumLeaveClear(core, bit) ((void)0)
#define hcdResumeKeepWait(hc) ((void)(hc))
#define HcdQuirkShutdownFlush(hc) ((void)(hc))
#define RdcuXhciTickBar(ctl) ((void)(ctl))
#define hcdSuspendSettled(hc) (Suspends++, (hc)->SuspendHaltProven = (ULONG)HaltProven)
#define XhciLogNote(ext, what, value) ((void)0)
#define HcdMsg4ClearBusMaster(core) ((void)(core), MasterOff++)
#define hcdShutFlush(hc) ((void)(hc))
#define HcdPswRelease(hc) ((void)(hc))
#define HcdQuirkShutdown(hc) (0UL)
#define hcdShutWhy(hc) (Vmm ? 1UL : 0UL)
#define hcdShutThreadStart(hc, irp, kind) (HandedOver++, 1UL)
#define hcdShutClear(hc) ((void)(hc))
#define hcdResumeOnContract(hc) (STATUS_SUCCESS)

static ULONG hcdDirectTransitionGated(PHCD_CONTROLLER hc, PULONG handBack,
                                      PNTSTATUS resumeStatus);
#include "s5dev_xhci.inc"

static CASE_HC Hc;
static CASE_IRP Irp;

static void zero(void)
{
    Asked = AskedState = Deferred = DeferredKind = Finished = 0;
    HandedOver = Stops = Passed = Queued = QueuedSystem = Suspends = 0;
    MasterOff = 0;
    RequestAnswer = STATUS_PENDING;
    HaltProven = 1;
    memset(&Irp, 0, sizeof(Irp));
}

/* The system request back from below, on a controller in D0. */
static void xhci_system(int vmm, ULONG system, int inD0)
{
    zero();
    Vmm = vmm;
    memset(&Hc, 0, sizeof(Hc));
    Hc.Common.SystemPower = PowerSystemWorking;
    Hc.Common.DevicePower = PowerDeviceD0;
    Hc.ControllerStarted = 1;
    Hc.SuspendedInD0 = inD0;
    Irp.Stack.Parameters.Power.State.SystemState = system;
    CHECK(hcdSystemDone(NULL, &Irp, &Hc) == STATUS_MORE_PROCESSING_REQUIRED,
          "the system request is kept until the transition is made");
}

static void test_xhci(void)
{
    xhci_system(1, PowerSystemShutdown, 0);
    CHECK(Asked == 0 && Deferred == 1 && DeferredKind == HCD_POWER_WORK_DIRECT,
          "xHCI, VMM, S5: no device request, the work item makes the stop");
    CHECK_EQ(hcdDirectTransition(&Hc, &Irp), 1UL,
             "the shutdown's thread completes the system request");
    CHECK(Asked == 0 && HandedOver == 1 && Suspends == 1 && MasterOff == 0,
          "a proved halt: suspended, handed over, still no device request");

    xhci_system(1, PowerSystemShutdown, 0);
    HaltProven = 0;
    CHECK_EQ(hcdDirectTransition(&Hc, &Irp), 1UL,
             "halt not proved: the thread completes the system request too");
    CHECK(Asked == 0 && HandedOver == 1 && MasterOff == 1,
          "xHCI, VMM, S5, halt not proved: bus mastering ended, no request");

    xhci_system(1, PowerSystemShutdown, 1);
    CHECK(Asked == 0 && Deferred == 1 && DeferredKind == HCD_POWER_WORK_DIRECT,
          "suspended in D0 by an earlier refused request: the work item too");
    (void)hcdDirectTransition(&Hc, &Irp);
    CHECK(Asked == 0 && Suspends == 0 && MasterOff == 1 && HandedOver == 1,
          "not suspended again, its unproved halt answered the same way");

    xhci_system(0, PowerSystemShutdown, 0);
    HaltProven = 0;
    RequestAnswer = STATUS_UNSUCCESSFUL;
    (void)hcdSystemDone(NULL, &Irp, &Hc);
    CHECK(Asked == 2 && Deferred == 1 && DeferredKind == HCD_POWER_WORK_DIRECT,
          "NT, the request refused: the work item makes the transition");
    CHECK_EQ(hcdDirectTransition(&Hc, &Irp), 0UL, "NT: the caller completes it");
    CHECK(MasterOff == 0 && Asked == 2, "NT, a refused request: as before");
    xhci_system(1, PowerSystemSleeping3, 0);
    CHECK(Asked == 1 && AskedState == PowerDeviceD3 && Deferred == 0,
          "xHCI, VMM, S3: asked for as before");
    xhci_system(0, PowerSystemShutdown, 0);
    CHECK(Asked == 1 && AskedState == PowerDeviceD3 && Deferred == 0,
          "xHCI, NT, S5: asked for as before");
    xhci_system(0, PowerSystemSleeping3, 0);
    CHECK(Asked == 1 && AskedState == PowerDeviceD3 && Deferred == 0,
          "xHCI, NT, S3: asked for as before");
}

/* ---- rdcuehci.sys ---- */

typedef struct {
    PDEVICE_OBJECT Self, Lower, Pdo;
    PIRP SysIrp, DevIrp;
    ULONG SysState, SysPath, SysStage, DevTarget, DevPath, DevStage, DState;
    ULONG SuspendFlags;
    NTSTATUS SysStatus;
    PVOID Host;
    ULONG MmioRaw;
    RDCU_EHCI_U32 DevState[8];
    BOOLEAN Started, ShutStopped, Suspended, SleepStopped;
    LONG TakeOverPending;
} *PRDCU_EHCI_EXT, CASE_EHCI;

#define SYS_PASS 1
#define SYS_SLEEP_STOP 2
#define SYS_SHUT 3
#define SYS_WAKE_DONE 4
#define SYS_WAKE_NOD0 5
#define SYS_QUERY_DONE 6
#define DEV_SUSPEND 1
#define DEV_SHUT 3
#define LOG_INFO 0
#define LOG_ERR 0
static int RdcuEhciWorkerEvent, RdcuEhciJobs, HandBacks, Kept;
static void UsbLog(int level, const char *format, ...)
{
    (void)level;
    (void)format;
}
#undef InterlockedCompareExchange
#undef InterlockedDecrement
#define InterlockedCompareExchange(p, to, from) (*(p) == (from) ? (*(p) = (to), (from)) : *(p))
#define InterlockedDecrement(p) (--*(p))
#define KeSetEvent(e, a, b) ((void)(e))
#define KeGetCurrentIrql() 0
#define PowerHold(ext) ((void)(ext))
#define PowerDone(ext) ((void)(ext))
#define PowerQueue(ext, system) (Queued++, QueuedSystem = (system))
#define StartNextAt(irp, path, at) ((void)(irp))
#define PmState(ext) 0UL
#define RdcuEhciCoreEnterRundown() ((void)0)
#define CoreLeave() ((void)0)
#define CoreKeepIf(ext, what, r) ((void)(r))
#define HcStop(ext, gone) (Stops++, 0)
#define HcRelease(ext) (0)
#define HandBack(ext, point, gone, what) (HandBacks++)
#define RdcuEhciDmaKeepForever() (Kept++)
#define SleepStop(ext) ((void)(ext))
#define SysPassDown(ext, irp) ((void)(irp), Passed++)
#define WakeHandle(ext, gate) ((void)(gate), (BOOLEAN)FALSE)
#include "s5dev_ehci.inc"

static CASE_EHCI Ext;

static void ehci_power(int type, ULONG state)
{
    Irp.Stack.MinorFunction = IRP_MN_SET_POWER;
    Irp.Stack.Parameters.Power.Type = type;
    Irp.Stack.Parameters.Power.State.SystemState = state;
    CHECK(FdoPower(&Ext, &Irp) == STATUS_PENDING, "the request is pended");
}

static void ehci_system(int vmm, ULONG system)
{
    int i;

    zero();
    Vmm = vmm;
    memset(&Ext, 0, sizeof(Ext));
    Ext.Started = TRUE;
    Ext.Host = &Ext;
    Ext.DState = RDCU_EHCI_D0;
    HandBacks = Kept = 0;
    for (i = 0; i < 8; i++) {
        Ext.DevState[i] = RDCU_EHCI_D3;
    }
    ehci_power(SystemPowerState, system);
}

static void test_ehci_side(void)
{
    ehci_system(1, RDCU_EHCI_S_SHUTDOWN);
    CHECK(Asked == 0 && Queued == 1 && QueuedSystem == TRUE &&
          Ext.SysStage == SYS_SHUT && Passed == 0,
          "EHCI, VMM, S5: no device request, the stop in the system work item");
    SysWork(&Ext);
    CHECK(Stops == 1 && HandBacks == 1 && Passed == 1 && Ext.SysIrp == NULL &&
          Asked == 0, "stopped and given back once, then the system request goes on");

    /* A device D3 that comes on its own before the work item ran. */
    ehci_system(1, RDCU_EHCI_S_SHUTDOWN);
    ehci_power(DevicePowerState, RDCU_EHCI_D3);
    CHECK(Queued == 2 && QueuedSystem == FALSE && Ext.DevStage == DEV_SHUT,
          "a device request during the shutdown makes the stop, not a suspend");
    ShutStop(&Ext);
    Ext.DState = RDCU_EHCI_D3;
    SysWork(&Ext);
    CHECK(Stops == 1 && HandBacks == 1 && Kept == 0 && Passed == 1,
          "the device request's stop first: not made a second time");
    ehci_system(1, RDCU_EHCI_S_SHUTDOWN);
    ehci_power(DevicePowerState, RDCU_EHCI_D3);
    SysWork(&Ext);
    ShutStop(&Ext);
    CHECK(Stops == 1 && HandBacks == 1 && Passed == 1,
          "the system request's stop first: not made a second time");

    /* A shutdown only asked about: a device request suspends. */
    zero();
    Vmm = 1;
    Ext.ShutStopped = FALSE;
    Ext.DState = RDCU_EHCI_D0;
    Irp.Stack.MinorFunction = IRP_MN_QUERY_POWER;
    Irp.Stack.Parameters.Power.Type = SystemPowerState;
    Irp.Stack.Parameters.Power.State.SystemState = RDCU_EHCI_S_SHUTDOWN;
    CHECK(FdoPower(&Ext, &Irp) == STATUS_PENDING && Asked == 1,
          "the query for S5 asks the device query as before");
    ehci_power(DevicePowerState, RDCU_EHCI_D3);
    CHECK(Ext.DevStage == DEV_SUSPEND, "during the query a device request suspends");

    ehci_system(1, RDCU_EHCI_S_SLEEP3);
    CHECK(Asked == 1 && AskedState == (int)RDCU_EHCI_D3 && Queued == 0,
          "EHCI, VMM, S3: asked for as before");
    ehci_system(0, RDCU_EHCI_S_SHUTDOWN);
    CHECK(Asked == 1 && AskedState == (int)RDCU_EHCI_D3 && Queued == 0,
          "EHCI, NT, S5: asked for as before");
    ehci_power(DevicePowerState, RDCU_EHCI_D3);
    CHECK(Ext.DevStage == DEV_SHUT, "its device request makes the stop");
    ehci_system(0, RDCU_EHCI_S_SLEEP3);
    CHECK(Asked == 1 && AskedState == (int)RDCU_EHCI_D3 && Queued == 0,
          "EHCI, NT, S3: asked for as before");
}

int main(void)
{
    test_xhci();
    test_ehci_side();
    printf("test_s5dev: %d checks, %d failures\n", checks, failures);
    return failures;
}
