/* Retry host facts and elapsed clock, core record 0078.
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#include "rdcu_hcd.h"

/* IRQL: any; no lock acquired; controller lock may be held. */
RDCU_U32 RdcuSvcClockUnits(void)
{
    LARGE_INTEGER t;

    KeQuerySystemTime(&t);
    return ((RDCU_U32)t.HighPart << 12) | ((RDCU_U32)t.LowPart >> 20);
}

/* IRQL: DISPATCH_LEVEL; controller lock held, no other lock acquired. */
void RdcuSvcRetryFacts(RDCU_HOST *host, RDCU_RETRY_FACTS *out)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    out->MessageLost = hc->Msg4Lost ? 1UL : 0UL;
    out->MessageBarred = hc->Msg4Barred ? 1UL : 0UL;
    out->MessageQueryReleased = hc->Msg4QueryReleased ? 1UL : 0UL;
    out->MessageRemoval = hc->Msg4Removal ? 1UL : 0UL;
    out->Powered = (hc->Common.DevicePower == PowerDeviceD0) ? 1UL : 0UL;
    out->SuspendedWhilePowered = hc->SuspendedInD0 ? 1UL : 0UL;
    out->Started = hc->ControllerStarted ? 1UL : 0UL;
    out->WindowLive = (hc->BarVa != NULL) ? 1UL : 0UL;
    out->LifetimeAdmitted = (hc->Common.PnpState == HCD_PNP_STARTED) ? 1UL : 0UL;
}
