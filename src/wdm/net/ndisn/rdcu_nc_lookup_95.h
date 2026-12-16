/* Windows 95 private lookup interface (record 0267).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_NC_LOOKUP_95_H
#define RDCU_NC_LOOKUP_95_H

#include "rdcu_nc_lookup.h"

struct _RDCU_MBOX;

enum { RDCU95_FIND_WAIT_EXPIRED = 1, RDCU95_OPEN_RETRY = 2, RDCU95_HALT_CALLBACK_BUSY = 3 };

/* <= DISPATCH, no lock. Check the static mailbox and its STB1 header. */
int Rdcu95HasResidentCallbacks(const struct _RDCU_MBOX *mbox);

/* PASSIVE, no lock. Read the published identity with a temporary reference. */
int Rdcu95QueryStation(const RDCU_LK *lk, XHCI_CM_NET_INFO *info);

/* DISPATCH, serialized timer, no lock. Report each condition once. */
unsigned Rdcu95TakeLookupNotices(RDCU_LK *lk);

/* PASSIVE, no lock, timer work stopped. Close admission and join callbacks. */
void Rdcu95DrainCallbacks(RDCU_LK *lk, void (*stalled)(void *), void *context);

/* PASSIVE, no lock, callbacks drained. True if the claim was handed over
 * or there was no claim to transfer. */
int RdcuLkOrphan(RDCU_LK *lk);

#endif
