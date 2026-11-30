/*
 * rdcuclch.h - the seam host's twin over rdc-usb-core's host contract: the
 * class-driver contract's services (src/include/rdcuclsv.h) and entries
 * (rdcuclen.h) for a host of rdcuhost.h, over the adapter's contract form
 * (rdcuclac.h, rdcuclad.c), so that a class core on the contract is
 * bound, serviced and detached with no header of the interim seam (record
 * 0008, section 18). It knows no device kind. The seam host it was the
 * twin of, rdcuclsh.c, went with the seam (rdc-usb-core's record 0056,
 * step 11).
 *
 * DRAFT, as the contract is (draft 0.3). The hosts it is for are the seam
 * host's were (roadmap question 412): those whose deferred context
 * never runs beside other code on another processor, as rdc-usb-dos's
 * bodies once they move onto the contract (rdc-usb-core record 0056, step
 * 10). Every entry but Deferred runs on the host's work sequence, outside
 * every entry of the core, and Deferred in the host's tick.
 *
 * What the host does with it:
 *   - its RdcuSvcDevPresent binds a class table to a function of the
 *     device (RdcuClChAttach); its RdcuSvcDevAbsent calls RdcuClChAbsent
 *     and returns its ticket, and its RdcuSvcDevAbsentDone asks
 *     RdcuClChAbsentDone;
 *   - its RdcuSvcDevResetBegin, Restore and End call the adapter's
 *     RdcuClAcResetBegin, Restore and End, and its RdcuSvcXferKept the
 *     adapter's RdcuClAcXferKept first;
 *   - it calls RdcuClChService on its work sequence, and when RdcuSvcWakeWork
 *     asks, and RdcuClChTick at its tick;
 *   - it gives the adapter each controller's RDCU_CTL (RdcuClAcSetCtl)
 *     after RdcuCtlCreate and takes it back before RdcuCtlDestroy, so that
 *     RdcuClBusFrame answers from RdcuCtlFrame.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCUCLCH_H
#define RDCUCLCH_H

#include "rdcuclac.h"
#include "rdcuclen.h"

/* A function of a device the core presented: binds it (RdcuClAcBind, with
   RDCUCL_AC_CLAIMS_ALL in class_flags for a class that takes every
   interface of its class) and runs the class's Attach; on a failure
   nothing is left. RDCUCL_OK with *host; RDCUCL_E_PARAM for a table of
   another contract version, without a required entry, with settings but
   no table of them, or with a ResetRestore and no ResetEnd; another
   status from the bind or the Attach. host may be NULL.
   Context: work, the presentation upcall or the host's work sequence. May
   wait. */
RDCUCL_STATUS RdcuClChAttach(const RDCUCL_CLASS *cls, ULONG class_flags, RDCU_HOST *rhost,
                             RDCU_DEV *rdev, const UCHAR *iface, const UCHAR *end,
                             RDCUCL_HOST **host);

/* Every instance of the class on the device detached, in the order bound:
   the detach begun (rdcuclen.h), a Deferred running waited for, Detach,
   the function unbound. An instance one of whose entries runs is left to
   the next RdcuClChService, its waits already cancelled.
   Context: work, outside every entry of the class. May wait. */
void RdcuClChDetach(const RDCUCL_CLASS *cls, RDCU_DEV *rdev);

/* The device's absence (rdcuhost.h, RdcuSvcDevAbsent), for every class
   bound on it: inside RdcuClAcAbsentBegin and RdcuClAcAbsentEnd, each
   instance detached as RdcuClChDetach detaches it, but one of whose
   entries runs (a reset it asked whose device did not come back, or a
   cycle), whose detach is owed: made once the entry has returned, by the
   RdcuClChService that ran it (its Work) or else by the next. Returns 0
   when nothing is owed, else a ticket RdcuClChAbsentDone answers.
   Context: work, inside the absence upcall. May wait. */
ULONG RdcuClChAbsent(RDCU_DEV *rdev);

/* Whether the detaches the ticket named are done.
   Context: any. Never waits. */
BOOLEAN RdcuClChAbsentDone(ULONG ticket);

/* The detaches owed, then Work of each instance of the class that asked
   for it, whose time has come, or that was just attached. An instance
   whose detach has begun is left to its detach.
   Context: work, the host's work sequence. May wait. */
void RdcuClChService(const RDCUCL_CLASS *cls);

/* First the adapter's RdcuClAcDeferred: the isochronous transfers the core
   refused for their start frame completed (record 0008, section 21). Then
   Deferred of each instance of the class whose timer is due, once; and a
   wake of the work sequence for a Work whose time has come.
   Context: deferred, the host's tick. */
void RdcuClChTick(const RDCUCL_CLASS *cls);

/* A device reset a host asks: RdcuClDevReset on the instance's function,
   the instance kept from a detach meanwhile.
   Context: work, outside every entry. May wait. */
RDCUCL_STATUS RdcuClChReset(RDCUCL_HOST *host, ULONG kind);

/* Where a host reads a class's settings by name: the value stored, or
   dflt. NULL (the default): every setting reads as its Default. The
   function stays the host's, called in work context. */
typedef ULONG (*RDCUCL_CH_CONFIG)(const char *name, ULONG dflt);
void RdcuClChConfig(RDCUCL_CH_CONFIG get);

/* A setting a kind's glue reads for every instance, not one class
   table's (record 0008, section 19): through the host's function as
   RdcuClChConfig gave it, else dflt; unbounded, the glue bounds it.
   Context: work. */
ULONG RdcuClChSetting(const char *name, ULONG dflt);

/* For a kind's glue: the core's device, the core's instance (NULL before
   Attach has returned), and the class's instances in the order bound,
   after a given one or from the first (NULL).
   Context: any, while the instance is bound. */
RDCU_DEV *RdcuClChDev(const RDCUCL_HOST *host);
RDCUCL_INST *RdcuClChInst(const RDCUCL_HOST *host);
RDCUCL_HOST *RdcuClChNext(const RDCUCL_CLASS *cls, RDCUCL_HOST *after);

#endif /* RDCUCLCH_H */
