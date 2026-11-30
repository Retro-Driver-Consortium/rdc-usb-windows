/* Retry burst host bridge, core record 0078 step 4.
 * Admission, evidence, work, recovery and status belong to the core.
 * Windows retains message re-arm outside the controller lock and power
 * delivery bookkeeping. Lifecycle exclusion spans Admit through Commit.
 */

#include "rdcu_hcd.h"
#include "hcd_svc.h"
#include "xhci_retryburst.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"

/* The resume phase's values are the pure core's (xhci_retry.h). */
XHCI_C_ASSERT(hcd_retry_phase,
              RDCU_RESUME_RUNNING == XHCI_RETRY_RESUME_RUNNING &&
                  RDCU_RESUME_PENDING == XHCI_RETRY_RESUME_PENDING &&
                  RDCU_RESUME_FAILED == XHCI_RETRY_RESUME_FAILED);

/*
 * The latched resume (record 38 section 9), where hcdResumeContained has
 * refused: only with the value not 0 and every row true, the controller is
 * taken to D0 without reinitializing. Returns 1 when it was. Value 0 never
 * reaches past the first row, so today's refusal stands exactly. The power
 * gate held by the D0 path; IRQL PASSIVE_LEVEL. The controller lock is not
 * held on entry: the function takes it itself, in separate holds, and
 * Msg4's re-arm runs outside it.
 */
ULONG HcdRetryResumeLatched(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    KIRQL oldIrql;
    ULONG admit;
    ULONG failed;

    ext = &hc->Core->Hc;
    XhciControllerLockAcquire(ext, &oldIrql);
    admit = RdcuXhciRetryResumeAdmitLocked(hc->Ctl);
    XhciControllerLockRelease(ext, oldIrql);
    if (!admit) {
        return 0;
    }
    if (HcdMsg4Live(hc)) {
        /* Mode 4's re-arm and open, in their own context, outside the
         * controller lock; a failure latches the loss as hcdResumeMsg4
         * does, terminal 6, excluded for the lifetime. */
        failed = HcdMsg4Resume(hc);
        if (failed != 0) {
            HcdMsg4LostLatch(hc, (failed == 2) ? HCD_MSG4_LOST_BRAKED
                                               : HCD_MSG4_LOST_REARM);
            return 0;
        }
        XhciControllerLockAcquire(ext, &oldIrql);
        hc->Msg4Barred = 0;
        XhciControllerLockRelease(ext, oldIrql);
    }
    hc->SuspendHaltProven = 0;
    XhciControllerLockAcquire(ext, &oldIrql);
    RdcuXhciRetryResumeCommitLocked(hc->Ctl);
    XhciControllerLockRelease(ext, oldIrql);
    return 1;
}
