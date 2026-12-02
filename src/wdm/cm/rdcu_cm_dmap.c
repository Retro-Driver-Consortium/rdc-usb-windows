/*
 * rdcu_cm_dmap.c - CM teardown decision, Design record 0155.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_cm_dmap.h"

/* IRQL: any. Pure decision, with no lock taken or required. CmDmaClose
 * holds no lock and supplies flags after rundown. */
unsigned int CmDmaKeep(unsigned int ringMayRun, unsigned int netKept,
                       unsigned int finalRemove)
{
    if (finalRemove) {
        return 0;
    }
    return (ringMayRun ? CM_DMA_KEEP_RING : 0U) |
           (netKept ? CM_DMA_KEEP_NET : 0U);
}
