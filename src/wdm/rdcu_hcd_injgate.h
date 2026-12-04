/*
 * The test build's work admission (core record 0082, T4).
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef RDCU_HCD_INJGATE_H
#define RDCU_HCD_INJGATE_H

/* IRQL: PASSIVE_LEVEL, no spin lock or gate held. Exercise can consume
 * an arm from a prior pass. Work runs only on confirmed gate ownership. */
static VOID hcdInjWorkPass(PHCD_CONTROLLER hc)
{
    RDCU_U32 notBefore;

    HcdInjExercise(hc);
    if (!HcdPowerGateWorkerEnter(hc)) {
        hc->InjWorkDeferred++;
        XhciLogNote(&hc->Core->Hc, "qemu.inj.work.deferred",
                    hc->InjWorkDeferred);
        return;
    }
    notBefore = 0;
    (VOID)RdcuCtlWork(hc->Ctl, &notBefore);
    HcdPowerGateLeave(hc);
}

#endif
