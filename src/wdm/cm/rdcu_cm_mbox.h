/* The publisher's mailbox operations (design record 0267 section 3.3).
 * The NHI thread is the sole publisher for its ordinal. The platform
 * supplies interlocked read/exchange and the static mailbox lookup. */
#ifndef RDCU_CM_MBOX_H
#define RDCU_CM_MBOX_H

#include "../net/ndisn/rdcu_nc_mbox.h"

/* IRQL: PASSIVE_LEVEL (lookup); no lock held. The reason codes are
 * recorded in design record 0275 section 2. */
static ULONG cmMboxWhy(RDCU_MBOX *box, ULONG ordinal, BOOLEAN ddbFound)
{
    if (!ddbFound)
        return 1;
    if (box == NULL)
        return 2;
    if (box->Magic != RDCU_MBOX_MAGIC)
        return 3;
    if (box->Version != RDCU_MBOX_VERSION)
        return 4;
    if (box->Size != sizeof(*box))
        return 5;
    if (box->Slots != RDCU_MBOX_SLOTS)
        return 6;
    if (ordinal >= RDCU_MBOX_SLOTS)
        return 7;
    return 0;
}

/* IRQL: PASSIVE_LEVEL (lookup); no lock held. */
static RDCU_MBOX_SLOT *cmMboxSlot(RDCU_MBOX *box, ULONG ordinal)
{
    return cmMboxWhy(box, ordinal, TRUE) == 0 ? &box->Slot[ordinal] : NULL;
}

/* IRQL: PASSIVE_LEVEL, publisher only; no lock held. The caller transfers
 * its table reference, and the slot is EMPTY. */
static VOID cmMboxPublish(RDCU_MBOX_SLOT *slot, const XHCI_CM_NET_INTERFACE *table)
{
    slot->Table = *table;
    cmMboxWrite(&slot->Generation, cmMboxRead(&slot->Generation) + 1UL);
    cmMboxWrite(&slot->Released, 0);
    cmMboxWrite(&slot->Owner, 0);
    cmMboxWrite(&slot->State, RDCU_MBOX_PUBLISHED);
}

/* IRQL: any; no lock. The claimant's last access transfers its reference. */
static BOOLEAN cmMboxAbandoned(RDCU_MBOX_SLOT *slot)
{
    return (BOOLEAN)(cmMboxRead(&slot->Owner) == 0xFFFFFFFFUL);
}

/* IRQL: PASSIVE_LEVEL, publisher only; no lock held. Open/Close may wait.
 * A claimant keeps its claim until requests complete or it sees REVOKED. */
static VOID cmMboxService(RDCU_MBOX_SLOT *slot, XHCI_CM_NET_OPEN open,
                          XHCI_CM_NET_CLOSE close, PVOID pdo, PVOID nhi)
{
    RDCU_U32 seq;
    LONG status;

    if (cmMboxRead(&slot->State) != RDCU_MBOX_CLAIMED || cmMboxAbandoned(slot)) {
        return;
    }
    seq = cmMboxRead(&slot->OpenReqSeq);
    if (seq != cmMboxRead(&slot->OpenDoneSeq) && !cmMboxAbandoned(slot)) {
        status = open(pdo, &slot->OpenCallbacks,
                      (PVOID)(ULONG_PTR)cmMboxRead((volatile RDCU_U32 *)&slot->OpenContext),
                      &slot->OpenConfig);
        if (cmMboxAbandoned(slot)) {
            /* Withdraw drains this Open before acknowledging it. */
            return;
        }
        cmMboxWrite((volatile RDCU_U32 *)&slot->OpenStatus, (RDCU_U32)status);
        cmMboxWrite(&slot->OpenDoneSeq, seq);
    }
    seq = cmMboxRead(&slot->CloseReqSeq);
    if (seq != cmMboxRead(&slot->CloseDoneSeq) && !cmMboxAbandoned(slot)) {
        close(nhi);
        cmMboxWrite(&slot->CloseDoneSeq, seq);
    }
}

/* IRQL: PASSIVE_LEVEL, publisher only, after Close rundown; no lock held.
 * A return of CLAIMED requires the owner to release or transfer its claim. */
static RDCU_U32 cmMboxRevoke(RDCU_MBOX_SLOT *slot)
{
    return cmMboxWrite(&slot->State, RDCU_MBOX_REVOKED);
}

/* IRQL: PASSIVE_LEVEL, publisher only, immediately after revoke; no lock. */
static VOID cmMboxRevokedGeneration(RDCU_MBOX_SLOT *slot)
{
    cmMboxWrite(&slot->Generation, cmMboxRead(&slot->Generation) + 1UL);
}

/* IRQL: any; no lock. A revoked slot may exit only after its last owner. */
static BOOLEAN cmMboxCanEmpty(RDCU_MBOX_SLOT *slot, BOOLEAN wasClaimed)
{
    return (BOOLEAN)(!wasClaimed || cmMboxRead(&slot->Released) == 1 ||
                     cmMboxAbandoned(slot));
}

/* IRQL: PASSIVE_LEVEL, publisher only; no lock held. Close has drained
 * and the claimant has released or transferred its reference. */
static VOID cmMboxRetireClaim(RDCU_MBOX_SLOT *slot)
{
    RDCU_U32 seq;

    seq = cmMboxRead(&slot->OpenReqSeq);
    if (seq != cmMboxRead(&slot->OpenDoneSeq)) {
        cmMboxWrite((volatile RDCU_U32 *)&slot->OpenStatus,
                    (RDCU_U32)XHCI_CM_NET_E_STATE);
        cmMboxWrite(&slot->OpenDoneSeq, seq);
    }
    cmMboxWrite(&slot->CloseDoneSeq, cmMboxRead(&slot->CloseReqSeq));
    if (cmMboxAbandoned(slot)) {
        slot->Table.Header.InterfaceDereference(slot->Table.Header.Context);
    }
    cmMboxWrite(&slot->Released, 0);
    cmMboxWrite(&slot->Owner, 0);
}

/* IRQL: PASSIVE_LEVEL, publisher only; no lock held. No claim may still
 * be outstanding. */
static VOID cmMboxEmpty(RDCU_MBOX_SLOT *slot)
{
    cmMboxRetireClaim(slot);
    slot->Table.Header.InterfaceDereference(slot->Table.Header.Context);
    cmMboxWrite(&slot->State, RDCU_MBOX_EMPTY);
}

#endif
