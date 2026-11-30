/* Bulk-Only host byte diagnostic (core record 0079).
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#include "rdcu_hcd.h"
#include "xhci_dbg.h"
/* IRQL: <= DISPATCH_LEVEL; no lock held; takes no lock, never waits.
   The core has already captured the bytes before this callback. */
VOID HcdBotXferEnd(PHCD_CONTROLLER hc, PHCD_PIPE pipe,
                   const HCD_URB_XFER *u, ULONG moved, LONG status)
{
    UNREFERENCED_PARAMETER(hc);
    UNREFERENCED_PARAMETER(pipe);
    if (!u->Control && u->X.Xfer.Direction == RDCU_DIR_IN &&
        status == XHCI_USBD_STATUS_SUCCESS && u->X.Bot.EndBytes == 0 &&
        moved <= XHCI_BOT_STASH_BYTES) {
        XHCI_DBG_VALUE_CHANGED("hcd: bot, short IN unreadable, mdl flags",
            u->Mdl != NULL ? (ULONG)u->Mdl->MdlFlags : 0xFFFFFFFFUL);
    }
}
