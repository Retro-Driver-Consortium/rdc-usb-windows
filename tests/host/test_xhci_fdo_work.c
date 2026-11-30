/* Exercise xHCI FDO work-item acquisition and rundown with fake devices.
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium.
 */
#include <stdio.h>
#include <string.h>
#include "rdcutypes.h"

typedef LONG NTSTATUS;
typedef struct { ULONG Flags; } DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef struct { int Live; } WORK_QUEUE_ITEM, *PIO_WORKITEM;
#include "xhci_work_macros.h"

#define STATUS_SUCCESS ((NTSTATUS)0)
#define STATUS_NO_SUCH_DEVICE ((NTSTATUS)0xC000000EUL)
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AUL)
#define DO_DEVICE_INITIALIZING 1
#define DO_POWER_PAGABLE 2
#define NotificationEvent 0
#define HCD_PNP_REMOVED 1
#define XHCI_DBG_VALUE(label, value) ((void)(value))

typedef struct {
    HCD_WORK_ITEM PowerWork, PowerWorkD0;
    PDEVICE_OBJECT LowerDevice;
    PVOID Core, Ctl;
    int RemoveEvent;
} HCD_CONTROLLER, *PHCD_CONTROLLER;
typedef struct {
    HCD_WORK_ITEM PowerWork;
    PDEVICE_OBJECT LowerDevice;
    struct { ULONG PnpState; } Common;
    int RemoveEvent;
} HCD_HUB_FDO, *PHCD_HUB_FDO;
typedef struct { ULONG Serial; } TEST_PDO;

static HCD_CONTROLLER Controller;
static HCD_HUB_FDO Hub;
static DEVICE_OBJECT Fdo, Pdo, LowerDevice;
static TEST_PDO Parent;
#define pdoExt (&Parent)
static ULONG Checks, Failures, Allocations, FailAllocation;
static ULONG Frees, Attaches, Deletes, Destroys, Phase;
static int AttachFails, Removing, IsController;

#define CHECK(p) do { Checks++; if (!(p)) { \
    Failures++; printf("FAIL line %d: %s\n", __LINE__, #p); \
} } while (0)

#if defined(_M_AMD64)
static WORK_QUEUE_ITEM Work[2];

static PIO_WORKITEM IoAllocateWorkItem(PDEVICE_OBJECT fdo)
{
    CHECK(fdo == &Fdo && Allocations < 2 && !Attaches);
    Allocations++;
    if (Allocations == FailAllocation || Allocations > 2) return NULL;
    Work[Allocations - 1].Live = 1;
    return &Work[Allocations - 1];
}

static void IoFreeWorkItem(PIO_WORKITEM item)
{
    CHECK((item == &Work[0] || item == &Work[1]) && item->Live && !Deletes && !Destroys);
    if (Removing) CHECK(Phase == (IsController ? 3UL : 2UL));
    item->Live = 0;
    Frees++;
}
#endif

static PDEVICE_OBJECT IoAttachDeviceToDeviceStack(PDEVICE_OBJECT fdo, PDEVICE_OBJECT pdo)
{
    CHECK(fdo == &Fdo && pdo == &Pdo && !Deletes);
#if defined(_M_AMD64)
    CHECK(Allocations == (IsController ? 2UL : 1UL));
#endif
    Attaches++;
    return AttachFails ? NULL : &LowerDevice;
}

static void IoDeleteDevice(PDEVICE_OBJECT fdo)
{
    CHECK(fdo == &Fdo && !Deletes && Destroys == (ULONG)IsController);
#if defined(_M_AMD64)
    CHECK(!Controller.PowerWork && !Controller.PowerWorkD0 && !Hub.PowerWork);
#endif
    Deletes++;
}

static void RdcuCtlDestroy(PVOID ctl)
{
    CHECK(ctl == &Controller && !Deletes && !Destroys);
    Destroys++;
}

static void HcdMsiAddDevice(PHCD_CONTROLLER hc) { CHECK(hc == &Controller && !Allocations); }
static void HcdQuirkAddDevice(PHCD_CONTROLLER hc) { CHECK(hc->LowerDevice == &LowerDevice); }
#define HcdNoRouteAddDevice HcdQuirkAddDevice
#define HcdSerialControllerAdd HcdQuirkAddDevice

static void KeInitializeEvent(int *event, int kind, int state)
{
    CHECK(event == &Hub.RemoveEvent && !kind && !state);
}

static void HcdIoLeave(PHCD_CONTROLLER hc)
{
    CHECK(hc == &Controller && Phase == 0);
    Phase++;
}

static void hcdHubIoLeave(PHCD_HUB_FDO fdo)
{
    CHECK(fdo == &Hub && fdo->Common.PnpState == HCD_PNP_REMOVED && Phase == 0);
    Phase++;
}

static int HcdWaitEvent(int *event, int timeout)
{
    CHECK(event == (IsController ? &Controller.RemoveEvent : &Hub.RemoveEvent));
    CHECK(!timeout && Phase == 1 && !Frees);
    Phase++;
    return 0;
}

static void HcdPowerShutJoin(PHCD_CONTROLLER hc)
{
    CHECK(hc == &Controller && Phase == 2 && !Frees);
    Phase++;
}

#include "xhci_fdo_work_bodies.h"

static void RunCase(int controller, ULONG allocation, int attach)
{
    NTSTATUS status;
    ULONG count = controller ? 2UL : 1UL;

    memset(&Controller, 0, sizeof(Controller));
    memset(&Hub, 0, sizeof(Hub));
    Controller.Ctl = Controller.Core = &Controller;
    Fdo.Flags = DO_DEVICE_INITIALIZING;
    Allocations = Frees = Attaches = Deletes = Destroys = Phase = 0;
    Removing = 0;
    IsController = controller;
    FailAllocation = allocation;
    AttachFails = attach;
    status = controller ? AddController(&Controller, &Fdo, &Pdo) : AddHub(&Hub, &Fdo, &Pdo);
    if (allocation || attach) {
        CHECK(status == (allocation ? STATUS_INSUFFICIENT_RESOURCES : STATUS_NO_SUCH_DEVICE));
        CHECK(Deletes == 1 && Attaches == (ULONG)attach);
        if (controller) CHECK(!Controller.Ctl && !Controller.Core);
#if defined(_M_AMD64)
        CHECK(Frees == (allocation ? allocation - 1 : count));
#endif
    } else {
        CHECK(status == STATUS_SUCCESS && Attaches == 1 && !Deletes && !Frees);
        CHECK(Fdo.Flags == DO_POWER_PAGABLE);
        Removing = 1;
        if (controller) RemoveController(&Controller);
        else RemoveHub(&Hub);
        CHECK(Phase == (controller ? 3UL : 2UL));
#if defined(_M_AMD64)
        CHECK(Frees == count && !Controller.PowerWork && !Controller.PowerWorkD0 && !Hub.PowerWork);
#endif
    }
#if defined(_M_AMD64)
    CHECK(!Work[0].Live && !Work[1].Live);
#else
    (void)count;
    CHECK(!Allocations && !Frees);
#endif
}

int main(void)
{
    RunCase(1, 0, 0);
    RunCase(1, 0, 1);
    RunCase(0, 0, 0);
    RunCase(0, 0, 1);
#if defined(_M_AMD64)
    RunCase(1, 1, 0);
    RunCase(1, 2, 0);
    RunCase(0, 1, 0);
#endif
    printf("test_xhci_fdo_work: %lu checks, %lu failures\n", Checks, Failures);
    return Failures != 0;
}
