/*
 * The Windows test build's real test Work gate admission.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#include <stdio.h>
#include <string.h>

typedef unsigned long ULONG;
typedef void VOID;
typedef ULONG RDCU_U32;
typedef struct _EXTENSION { int Hc; } EXTENSION;
typedef struct _MODEL {
    void *Ctl;
    int PowerGate;
    ULONG InjWorkDeferred;
    EXTENSION *Core;
} MODEL, *PHCD_CONTROLLER;

#define HCD_GATE_WAIT_BOUND 100UL

static MODEL Controller;
static EXTENSION Ext;
static unsigned Checks, Failures;
static unsigned Owned, Armed, ExerciseCalls, Exercises;
static unsigned Waits, WorkCalls, Releases, Deferrals;
static ULONG Missed;

#define CHECK(expr) do { \
    Checks++; \
    if (!(expr)) { Failures++; printf("line %d: %s\n", __LINE__, #expr); } \
} while (0)

/* IRQL: PASSIVE_LEVEL, no lock or gate held. Models QSTOP consumption. */
static void HcdInjExercise(PHCD_CONTROLLER hc)
{
    CHECK(hc == &Controller && !Owned);
    ExerciseCalls++;
    if (Armed) {
        Exercises++;
        Armed = 0;
    }
}

/* IRQL: PASSIVE_LEVEL, no lock held. Models successful waits by their
 * unsatisfied-return count, one fewer than the bound or less. */
static ULONG HcdWaitEvent(int *gate, ULONG bound)
{
    CHECK(gate == &Controller.PowerGate && bound == HCD_GATE_WAIT_BOUND);
    CHECK(!Owned);
    Waits++;
    if (Missed < bound) {
        Owned = 1;
    }
    return Missed;
}

/* IRQL: PASSIVE_LEVEL, controller and leaf locks released. */
static void XhciLogNote(int *ext, const char *label, ULONG value)
{
    CHECK(ext == &Controller.Core->Hc);
    if (strcmp(label, "qemu.inj.work.deferred") == 0) {
        CHECK(!Owned && value == ++Deferrals);
    } else {
        CHECK(strcmp(label, "gate.power.missed") == 0 && value == Missed);
    }
}

/* IRQL: PASSIVE_LEVEL, power gate held. Models FIFO arming in Work. */
static ULONG RdcuCtlWork(void *ctl, RDCU_U32 *notBefore)
{
    CHECK(ctl == Controller.Ctl && Owned && *notBefore == 0);
    WorkCalls++;
    Armed = 1;
    return 0;
}

/* IRQL: PASSIVE_LEVEL, power gate held on entry. */
static void HcdPowerGateLeave(PHCD_CONTROLLER hc)
{
    CHECK(hc == &Controller && Owned);
    Owned = 0;
    Releases++;
}

#include "../wdm/rdcu_hcd_injgate.h"

/* Host test, no lock. */
int main(void)
{
    Controller.Ctl = &Controller;
    Controller.Core = &Ext;
    Missed = HCD_GATE_WAIT_BOUND;
    hcdInjWorkPass(&Controller);
    CHECK(Waits == 1 && WorkCalls == 0 && Releases == 0 && !Owned);
    CHECK(ExerciseCalls == 1 && Exercises == 0 && !Armed);
    CHECK(Deferrals == 1 && Controller.InjWorkDeferred == 1);

    Missed = HCD_GATE_WAIT_BOUND;
    hcdInjWorkPass(&Controller);
    CHECK(Waits == 2 && WorkCalls == 0 && Releases == 0 && !Owned);
    CHECK(ExerciseCalls == 2 && Exercises == 0 && !Armed);
    CHECK(Deferrals == 2 && Controller.InjWorkDeferred == 2);

    Missed--;
    hcdInjWorkPass(&Controller);
    CHECK(Waits == 3 && WorkCalls == 1 && Releases == 1 && !Owned);
    CHECK(ExerciseCalls == 3 && Exercises == 0 && Armed);

    Missed = 0;
    hcdInjWorkPass(&Controller);
    CHECK(Waits == 4 && WorkCalls == 2 && Releases == 2 && !Owned);
    CHECK(ExerciseCalls == 4 && Exercises == 1 && Deferrals == 2);
    printf("test_injgate: %u checks, %u failures\n", Checks, Failures);
    return Failures ? 1 : 0;
}
