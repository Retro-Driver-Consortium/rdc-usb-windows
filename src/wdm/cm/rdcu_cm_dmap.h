/*
 * rdcu_cm_dmap.h - CM teardown decision, Design record 0155.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_CM_DMAP_H
#define RDCU_CM_DMAP_H

#define CM_DMA_KEEP_RING 1U
#define CM_DMA_KEEP_NET  2U

unsigned int CmDmaKeep(unsigned int ringMayRun, unsigned int netKept,
                       unsigned int finalRemove);

#endif
