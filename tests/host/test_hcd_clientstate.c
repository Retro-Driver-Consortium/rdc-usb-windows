/*
 * Exercise the actual Windows client-state service and bounded D0 wait
 * with the controller thread, power gate and PDO list lock modeled.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>
#include "test_hcd_clientstate.h"

static HCD_CONTROLLER Controller;
static XHCI_CORE Core;
static HCD_USB_DEVICE Dev;
static HCD_DEVICE_PDO First, Second;
static DEVICE_OBJECT FirstObject;
static int ClientHandle;
static int PdoPresent, Thread, Gate;
static KIRQL Level;
static unsigned Checks, Fails, Lookups, Locks, Unlocks, Debug, Delays;
static unsigned ClearAt, Notes;
static ULONG Note;

#define CHECK(cond) do {                                                     \
    Checks++;                                                               \
    if (!(cond)) {                                                          \
        printf("FAIL line %d: %s\n", __LINE__, #cond);                        \
        Fails++;                                                            \
    }                                                                       \
} while (0)

static RDCU_DEV *handle(void)
{
    return (RDCU_DEV *)(void *)&ClientHandle;
}

PHCD_USB_DEVICE RdcuXhciDev(RDCU_DEV *h)
{
    CHECK(Thread && Gate && Level == PASSIVE_LEVEL && !Controller.PdoListLock);
    return h == handle() ? &Dev : NULL;
}

PDEVICE_OBJECT HcdDevicePdoOf(PHCD_USB_DEVICE dev)
{
    CHECK(dev == &Dev && Thread && Gate && Level == PASSIVE_LEVEL);
    CHECK(!Controller.PdoListLock);
    Lookups++;
    return PdoPresent ? &FirstObject : NULL;
}

void KeAcquireSpinLock(int *lock, KIRQL *saved)
{
    CHECK(lock == &Controller.PdoListLock && !*lock && Level == PASSIVE_LEVEL);
    *saved = Level;
    Level = DISPATCH_LEVEL;
    *lock = 1;
    Locks++;
}

void KeReleaseSpinLock(int *lock, KIRQL saved)
{
    CHECK(lock == &Controller.PdoListLock && *lock && Level == DISPATCH_LEVEL);
    CHECK(saved == PASSIVE_LEVEL);
    *lock = 0;
    Level = saved;
    Unlocks++;
}

void TestDebug(const char *name, ULONG pending)
{
    CHECK(name != NULL && pending != 0);
    CHECK(Controller.PdoListLock && Level == DISPATCH_LEVEL);
    Debug++;
}

static RDCU_U32 observe(RDCU_DEV *dev)
{
    RDCU_U32 answer = RdcuSvcDevClientState((RDCU_HOST *)(void *)&Controller, dev);

    CHECK(Level == PASSIVE_LEVEL && !Controller.PdoListLock && Locks == Unlocks);
    return answer;
}

static void live_group(void)
{
    memset(&First, 0, sizeof(First));
    memset(&Second, 0, sizeof(Second));
    First.Listed = Second.Listed = 1;
    First.Reported = Second.Reported = 1;
    First.Common.PnpState = Second.Common.PnpState = HCD_PNP_STARTED;
    First.Sibling = &Second;
    FirstObject.DeviceExtension = &First;
}

/* Change only one field per case, for each sibling. */
static void clients(void)
{
    HCD_DEVICE_PDO *pdo;
    int sibling;

    Thread = Gate = 1;
    CHECK(observe(handle()) == 0 && Lookups == 1 && Locks == 0);
    CHECK(observe(RDCU_NULL) == RDCU_DEV_CLIENT_BUSY && Lookups == 1 && Locks == 0);
    PdoPresent = 1;
    live_group();
    Dev.SlotId = 0;
    CHECK(observe(handle()) == 1 && Lookups == 2 && Locks == 1);
    Dev.SlotId = 17;
    CHECK(observe(handle()) == 1 && Lookups == 3 && Locks == 2);
    for (sibling = 0; sibling < 2; sibling++) {
        pdo = sibling ? &Second : &First;
#define CHECK_FACT(field, value, wanted) do {                                  \
        live_group();                                                        \
        pdo->field = value;                                                  \
        CHECK(observe(handle()) == (wanted));                                 \
    } while (0)
        CHECK_FACT(Listed, 0, 0);
        CHECK_FACT(Reported, 0, 0);
        CHECK_FACT(Surprised, 1, 0);
        CHECK_FACT(RemoveReceived, 1, 0);
        CHECK_FACT(ParentLetGo, 1, 0);
        CHECK_FACT(Closing, 1, 0);
        CHECK_FACT(Dormant, 1, 0);
        CHECK_FACT(Common.PnpState, 0, 0);
        CHECK_FACT(WaitWakeIrp, &ClientHandle, 3);
        CHECK_FACT(FwArmed, 1, 3);
        CHECK_FACT(ArmNow, 1, 3);
        CHECK_FACT(UrbsPending, 2, 5);
#undef CHECK_FACT
    }
    First.UrbsPending = 1;
    Second.ArmNow = 1;
    CHECK(observe(handle()) == 7);
    Second.Closing = 1;
    CHECK(observe(handle()) == 6);
    CHECK(Locks == 28 && Unlocks == 28 && Debug == 6);
}

static void HcdRelativeMs(LARGE_INTEGER *due, ULONG ms)
{
    due->Millis = ms;
}

static int KeDelayExecutionThread(int mode, int alertable, LARGE_INTEGER *due)
{
    CHECK(mode == KernelMode && alertable == FALSE && due->Millis == 10);
    CHECK(!Gate && Level == PASSIVE_LEVEL && !Controller.PdoListLock);
    Delays++;
    if (Delays == ClearAt)
        Core.ResumeKeepPending = 0;
    return 0;
}

static void XhciLogNote(int *extension, const char *name, ULONG value)
{
    CHECK(extension == &Core.Hc && strcmp(name, "resume.keep.d0wait") == 0);
    CHECK(!Gate && Level == PASSIVE_LEVEL && !Controller.PdoListLock);
    Notes++;
    Note = value;
}

#include "test_hcd_keepwait.inc"

static void keepwait(void)
{
    Thread = Gate = 0;
    Controller.Core = &Core;
    hcdResumeKeepWait(&Controller);
    CHECK(Delays == 0 && Notes == 0);
    Core.ResumeKeepPending = 1;
    ClearAt = 3;
    hcdResumeKeepWait(&Controller);
    CHECK(Core.ResumeKeepPending == 0 && Delays == 3 && Notes == 1 && Note == 30);
    Core.ResumeKeepPending = 1;
    Delays = ClearAt = Notes = 0;
    hcdResumeKeepWait(&Controller);
    CHECK(Core.ResumeKeepPending == 1 && Delays == 1500 && Notes == 1);
    CHECK(Note == (0x80000000UL | 15000UL));
}

int main(void)
{
    clients();
    keepwait();
    printf("test_hcd_clientstate: %u checks, %u failures\n", Checks, Fails);
    return Fails != 0;
}
