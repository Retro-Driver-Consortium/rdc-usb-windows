/* rdcu_nc_lookup.h - how an edge finds rdcucm's network table.
 *
 * Frozen with design record 0267 sections 3.1 to 3.3.
 */
#ifndef RDCU_NC_LOOKUP_H
#define RDCU_NC_LOOKUP_H

/* Include order: the kit header (ndis.h) first where the file includes one,
 * then this. */
#include "rdcu_nc.h"

#include "../../rdcu_cmnet.h"        /* XHCI_CM_NET_INTERFACE */

typedef struct _RDCU_LK RDCU_LK;     /* opaque, one per adapter instance */

/* PASSIVE_LEVEL. Starts looking for adapter `ordinal` (0 for the first NHI)
 * and keeps looking until RdcuLkClose or the platform's wait limit.
 * On 95, `waitSeconds` sets when the mailbox poll slows (0 = normal rate).
 * Never blocks the caller. NT: a work item; 95: the mailbox. */
RDCU_U32 RdcuLkOpen(RDCU_U32 ordinal, RDCU_U32 waitSeconds, RDCU_LK **out);
/* 1 when a table is held and usable. Valid until RdcuLkGone reads 1 or
 * RdcuLkClose. <= DISPATCH_LEVEL (a flag read). */
RDCU_U32 RdcuLkReady(const RDCU_LK *lk, XHCI_CM_NET_INTERFACE *table);
/* 1 when the held table was revoked (NHI stopped or removed): the edge
 * detaches, and the lookup, still open, looks again by itself. <= DISPATCH. */
RDCU_U32 RdcuLkGone(const RDCU_LK *lk);
/* The table's Open and Close, run on the lookup's own context (NT: its work
 * item, at PASSIVE_LEVEL; 95: the mailbox, performed by rdcucm's thread). Both
 * are callable at <= DISPATCH_LEVEL and never wait: they post the request and
 * return OK (done at once) or PENDING. RdcuLkServiceDone reads 1 when the
 * last posted request (Open or Close) has finished, with its result in
 * *status (an XHCI_CM_NET_* value). After a Close is done, no callback of the
 * table comes. */
RDCU_U32 RdcuLkServiceOpen (RDCU_LK *lk, const XHCI_CM_NET_CALLBACKS *cb,
                            void *ctx, const XHCI_CM_NET_CONFIG *cfg);
RDCU_U32 RdcuLkServiceClose(RDCU_LK *lk);
RDCU_U32 RdcuLkServiceDone (RDCU_LK *lk, long *status);
#if defined(XHCI_FLAVOUR_QEMU)
/* <= DISPATCH_LEVEL. Caller holds no lookup lock. NT lookup only. */
long RdcuNtLookupLastOpen(RDCU_LK *lk);
#endif
/* PASSIVE_LEVEL, bounded. Releases the table and the lookup; nothing is held
 * after. On 95 Halt may transfer an outstanding claim before closing. */
void     RdcuLkClose(RDCU_LK *lk);

#endif /* RDCU_NC_LOOKUP_H */
