/*
 * hcd_dev.c - what this host keeps of the device layer the controller
 * files call into (xhci_hw.h, the XhciSlot* and XhciRootHub* contracts).
 *
 * The layer itself is rdc-usb-core's (src/xhci/xhci_devev.c, the
 * executor note's section 12.6; the call-outs it answers with nothing are
 * xhci_devcall.c): the command completions, the slot-fatal marks, the
 * Transfer Events matched and retired, the stream trace, the save gate,
 * the invalidation and the root ports' change marks. It calls this host
 * through the interim seam its header declares (xhci_devev.h), with the
 * host's handle, which is this driver's HCD_CONTROLLER; selective
 * suspend's two reaches are the unit's edge (xhci_suspedge.c), built here.
 *
 * What stays here: whether IRPs wait for a pipe's record, which the save
 * gate asks (the pipe's Waiting list is this host's), and the system time
 * in the notes' units, which no service of the contract gives.
 */

#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_xfer.h"
#include "xhci_dbg.h"
#include "xhci_devcall.h"
#include "xhci_devev.h"

/* The system time in the `at` note's units (XhciXstatSysUnits), for the
 * device layer's notes and the stream trace (xhci_devev.h). IRQL: any; takes
 * no lock and may be called with the controller lock held or not (the
 * layer calls it for a note's value inside the lock). */
ULONG hcdSysUnitsNow(VOID)
{
    LARGE_INTEGER now;

    KeQuerySystemTime(&now);
    return XhciXstatSysUnits(now.LowPart, (ULONG)now.HighPart);
}

/* Whether transfers wait for one of a pipe's records, the save gate's test
 * of a pipe (xhci_devev.c, hcdPipeSaveBusy), is the adapter's since design
 * record 0060, step W4 (rdc-usb-core's xhci_adapt.c, HcdPipeWaiting), whose
 * waiting list it is. */
