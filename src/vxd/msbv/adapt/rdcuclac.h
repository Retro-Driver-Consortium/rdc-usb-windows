/*
 * rdcuclac.h - the adapter of the class-driver contract's lower edge
 * (src/include/rdcuclle.h) over rdc-usb-core's host contract (rdcuhost.h,
 * its device layer, contract 0.14 or later): what a host that links class
 * cores with rdc-usb-core calls besides the RdcuCl operations themselves
 * (design record 0008, sections 2, 3.1, 8, 18 and 21; roadmap task 1.3).
 * The adapter is rdcuclad.c.
 *
 * DRAFT, as rdcuclle.h is (draft 0.3). Includes rdcuhost.h and rdcuclle.h.
 * A class core includes neither this file nor rdcuhost.h.
 *
 * Its first form, over rdc-usb-core's interim seam (rdcuclac.c, chosen by
 * the build switch RDCU_ON_CONTRACT of record 0008, section 18), was
 * removed with the seam (rdc-usb-core's record 0056, step 11): the
 * contract form is the only one, whether or not the switch is defined.
 *
 * Copyright (c) 2026 Retro Driver Consortium
 */

#ifndef RDCUCLAC_H
#define RDCUCLAC_H

#include "rdcuhost.h"
#include "rdcuclle.h"

/* What a host of rdc-usb-core's host contract calls besides the RdcuCl
   operations (record 0008, section 18; rdcuclad.c). Every
   handle of the core it is given (RDCU_HOST, RDCU_DEV) is the one the core
   gave the host in its presentation upcall. Context words are rdcuclle.h's. */

/* The largest class transfer, RDCUCL_Q_MAX_TRANSFER: the adapter splits a
   transfer into the core's own (RDCU_DEV_INFO.MaxTransfer), so the answer
   is 64 KB, as the adapter's first form answered (record 0008, section
   3.9). */
#define RDCUCL_AC_MAX_TRANSFER      0x10000UL

/* The most transfers a core may state at RdcuClPipeOpen; one slot each,
   with a bounce buffer of its own, allocated at the open. */
#define RDCUCL_AC_SLOTS_MAX         64UL

/* The most packets of one isochronous transfer a core may state
   (RDCUCL_PIPE_CAPS.MaxPackets), so that the open's sizes cannot wrap. */
#define RDCUCL_AC_PACKETS_MAX       1024UL

/* RdcuClAcBind's class flags: the function is every interface of the
   attach's class numbered below 32 (the rule of the interim seam's
   USB_CLASS_CLAIMS_ALL, record 0008, section 3.1). */
#define RDCUCL_AC_CLAIMS_ALL        0x00000001UL

/* Makes the RDCUCL_DEV of one function of a device the core presented:
   host and dev the presentation's, iface an interface descriptor inside
   RDCU_DEV_INFO.Config (end, when not NULL, a bound below the
   configuration's end), the set by the rule of RDCUCL_AC_CLAIMS_ALL (record
   0008, section 3.1). RDCUCL_E_PARAM:
   an interface not in the configuration, or a set that shares an interface
   with a function already bound; RDCUCL_E_BUSY: a reset of the device runs;
   RDCUCL_E_GONE: the device's absence has begun; RDCUCL_E_NOMEM.
   Context: work. */
RDCUCL_STATUS RdcuClAcBind(RDCU_HOST *host, RDCU_DEV *dev, const UCHAR *iface,
                           const UCHAR *end, ULONG class_flags, RDCUCL_DEV **out);

/* Frees a function after the core's detach has returned: every pipe still
   open closed as RdcuClPipeClose closes it (no call of the core once the
   device's absence has ended), a pipe with a kept or orphaned slot kept
   for the rest of the run. Refused (nothing done) while a reset of the
   device runs, unless the device's absence has begun inside it.
   Context: work. May wait. */
void RdcuClAcUnbind(RDCUCL_DEV *dev);

/* A function's reset entries (record 0008, section 3.8; question 70). */
typedef struct RdcuClAcResetOps {
    void          (*Begin)(PVOID ctx);
    RDCUCL_STATUS (*Restore)(PVOID ctx);
    void          (*End)(PVOID ctx, RDCUCL_STATUS result);
} RDCUCL_AC_RESET_OPS;

RDCUCL_STATUS RdcuClAcSetReset(RDCUCL_DEV *dev, const RDCUCL_AC_RESET_OPS *ops, PVOID ctx);

/* The host is about to enter the function's Detach (record 0002, section
   11; record 0008, section 22; roadmap question 1030): the function marked, from then until its unbind RdcuClDevReset of
   any function of its device answering RDCUCL_E_BUSY, and a reset the
   host makes itself, begun later, entering none of its entries (the three
   upcalls pass over it). RDCUCL_E_BUSY while a reset of its device runs
   and the device's absence has not begun inside it (the reset's entries
   of the function may still come, and are entered to the end), so that
   the host owes the detach and asks again once the reset has returned;
   RDCUCL_OK otherwise. RDCUCL_E_PARAM: not a bound function.
   Context: work. */
RDCUCL_STATUS RdcuClAcDetachBegin(RDCUCL_DEV *dev);

/* A port reset's three upcalls (rdcuhost.h, RdcuSvcDevResetBegin, Restore
   and End), for the host to call from its own definitions of them: each
   runs the reset entries of every function bound on dev, Begin in the
   order bound with the function that asked the reset last, Restore in the
   order bound, stopping at the first that fails, End each with the
   result. Restore and End first make every pipe of the device's functions
   invalid, as the core has closed them, a transfer the core still holds
   claimed kept. A device the adapter has no function of: nothing done,
   RDCU_OK.
   Context: work, inside RdcuDevReset. May wait. */
void RdcuClAcResetBegin(RDCU_DEV *dev);
RDCU_STATUS RdcuClAcResetRestore(RDCU_DEV *dev);
void RdcuClAcResetEnd(RDCU_DEV *dev, RDCU_STATUS status);

/* A device's absence notice (rdcuhost.h, RdcuSvcDevAbsent), bracketing
   the host's detach of the functions bound on it. Begin: from here a
   function's unbind is allowed even inside a reset of the device, and
   every operation of the device but the close, the cancel and the reads
   answers RDCUCL_E_GONE. End, before the upcall returns: the core's
   handles of the device are no longer used; a pipe left open is closed by
   the core, whose callbacks still reach the adapter until the function's
   unbind.
   Context: work, inside the absence upcall. */
void RdcuClAcAbsentBegin(RDCU_DEV *dev);
void RdcuClAcAbsentEnd(RDCU_DEV *dev);

/* For the host's RdcuSvcXferKept: RDCU_TRUE when xfer is the adapter's,
   which then completes the class transfer it carries with RDCUCL_E_KEPT
   (the drain rule) unless a drain claimed it first; RDCU_FALSE when it is
   another owner's, nothing done.
   Context: deferred, work. */
RDCU_BOOL RdcuClAcXferKept(RDCU_XFER *xfer);

/* The contract's status as the class contract's: RDCU_E_* from -1 to -15
   have the same values (rdcuclle.h); RDCU_E_FRAME, a start frame refused,
   is RDCUCL_E_BAD_FRAME (record 0008, section 21); every other is
   RDCUCL_E_FAILED.
   Context: any. */
RDCUCL_STATUS RdcuClAcMapStatus(LONG status);

/* The most controllers RdcuClAcSetCtl keeps. */
#define RDCUCL_AC_CTLS_MAX          16UL

/* The isochronous slice (record 0008, section 21; questions 947 and 948).
   RdcuClAcSetCtl: the core's handle of the controller host is, ctl the
   RDCU_CTL RdcuCtlCreate gave, so that RdcuClBusFrame answers from
   RdcuCtlFrame on that controller's devices; ctl RDCU_NULL takes it back,
   before RdcuCtlDestroy. RDCUCL_E_PARAM: host RDCU_NULL; RDCUCL_E_NOMEM:
   RDCUCL_AC_CTLS_MAX are kept. A host that gives none still has the frame
   on a function with an isochronous pipe open, from the pipe's limits
   (RdcuPipeIsoInfo).
   Context: work. */
RDCUCL_STATUS RdcuClAcSetCtl(RDCU_HOST *host, RDCU_CTL *ctl);

/* Completes the isochronous transfers the core refused at their submit
   for their start frame (RDCU_E_FRAME), which the adapter accepted: each
   RDCUCL_E_BAD_FRAME, every packet failed with it, in the order refused.
   The twin's tick (RdcuClChTick) calls it first; a drain of the
   transfer's pipe completes it before then. Nothing else to do: it
   returns.
   Context: deferred; lock not held. Never waits. */
void RdcuClAcDeferred(void);

#endif /* RDCUCLAC_H */
