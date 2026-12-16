/* Windows 95 mailbox lookup for the native network edge (record 0267).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_95_ndis.h"
#include "rdcu_nc.h"
#include "rdcu_nc_lookup_95.h"
#include "rdcu_nc_mbox.h"
#include "rdcu_95_vmm.h"
#include "../../../vxd/pfw/rdcu_pfw_stubs.h"
#include <stddef.h>

#define RDCU95_DDB_REFERENCE_DATA 0x2C
#define RDCU95_CLOCK_MASK         0xFFFFFFFFUL
#define RDCU95_PAGE_BYTES         4096UL
#define RDCU95_ABANDONED          0xFFFFFFFFUL
#define RDCU95_STUB_DRAIN_MS      10UL
#define RDCU95_STUB_DRAIN_POLLS   65536UL
#define RDCU95_FIND_SLOW_MS       1000UL
#define RDCU95_OPEN_RETRY_MS      250UL
#define RDCU95_OPEN_RETRY_MAX_MS  4000UL

enum { LK_IDLE, LK_OPEN, LK_CLOSE, LK_CLOSED };

struct _RDCU_LK {
    RDCU_U32 Ordinal;
    RDCU_U32 WaitMs;
    RDCU_U32 Started;
    RDCU_U32 LastFind;
    RDCU_U32 OpenFailedAt;
    RDCU_U32 OpenRetryMs;
    RDCU_U32 Generation;
    unsigned Expired;
    unsigned Notices;
    unsigned ReportedNotices;
    unsigned Request;
    unsigned OpenLocalComplete;
    unsigned Released;
    RDCU_U32 Seq;
    RDCU_MBOX *Mailbox;
    RDCU_MBOX_SLOT *Slot;
    PFW_STUBS *Stubs;
    XHCI_CM_NET_INTERFACE Table;
};

/* <= DISPATCH, interrupts masked. */
static RDCU_U32 ReadWord(volatile RDCU_U32 *word)
{
    return Rdcu95Cas(word, 0, 0);
}

/* <= DISPATCH, interrupts masked. The current claim owns this record. */
static void DisconnectCallbacks(RDCU_LK *lk)
{
    PFW_STUB_SLOT *record;

    if (lk->Stubs) {
        record = &lk->Stubs->Slot[lk->Ordinal];
        Rdcu95Cas(&record->Attached, 1, 0);
        /* An admitted stub can still be about to read the real target. */
        if (!record->Active) {
            record->Real.LinkChange = 0;
            record->Real.Receive = 0;
            record->Real.TxDone = 0;
            record->Real.Stats = 0;
            record->RealContext = 0;
        }
    }
}

/* <= DISPATCH, core lock optional. The old VxD may end at the mailbox.
 * Probe only in the already mapped last mailbox page. The linked VxD
 * layout keeps the new extension header within that page. */
static PFW_STUBS *FindStubs(const RDCU_MBOX *mbox)
{
    PFW_STUBS *stubs = (PFW_STUBS *)((const unsigned char *)mbox + sizeof(*mbox));
    RDCU_U32 tail = ((RDCU_U32)stubs - 1) & (RDCU95_PAGE_BYTES - 1);

    if (tail + offsetof(PFW_STUBS, Slot) >= RDCU95_PAGE_BYTES ||
        stubs->Magic != PFW_STUB_MAGIC || stubs->Version != PFW_STUB_VERSION ||
        stubs->Size != sizeof(*stubs) || !stubs->Entry.LinkChange ||
        !stubs->Entry.Receive || !stubs->Entry.TxDone || !stubs->Entry.Stats)
        return 0;
    return stubs;
}

/* <= DISPATCH, core lock optional. The mailbox header is immutable. */
static int ValidMailbox(const RDCU_MBOX *mbox)
{
    return mbox && mbox->Magic == RDCU_MBOX_MAGIC &&
           mbox->Version == RDCU_MBOX_VERSION && mbox->Size == sizeof(*mbox) &&
           mbox->Slots == RDCU_MBOX_SLOTS;
}

/* <= DISPATCH, no lock. The production VMM lookup requires resident stubs. */
int Rdcu95HasResidentCallbacks(const RDCU_MBOX *mbox)
{
    return ValidMailbox(mbox) && FindStubs(mbox) != 0;
}

/* <= DISPATCH, interrupts masked. Read State last because the publisher
 * withdraws the slot before advancing Generation. */
static int LookupGone(const RDCU_LK *lk)
{
    RDCU_U32 generation = ReadWord(&lk->Slot->Generation);

    return ReadWord(&lk->Slot->State) == RDCU_MBOX_REVOKED ||
           generation != lk->Generation;
}

/* <= DISPATCH, interrupts masked. Clear the local slot before signalling:
 * the publisher may retire and reuse it as soon as Released is visible. */
static void SignalReleased(RDCU_LK *lk, RDCU_MBOX_SLOT *slot)
{
    lk->Slot = 0;
    lk->Released = 1;
    lk->Started = Rdcu95NowMs();
    lk->Expired = 0;
    if (lk->Request == LK_OPEN)
        lk->OpenLocalComplete = 1;
    else if (lk->Request == LK_CLOSE)
        lk->Request = LK_CLOSED;
    Rdcu95Cas(&slot->Released, 0, 1);
}

/* <= DISPATCH, interrupts masked. The claim no longer owns a reference. */
static void ReturnClaim(RDCU_LK *lk)
{
    RDCU_MBOX_SLOT *slot = lk->Slot;

    lk->Stubs = 0;
    if (ReadWord(&slot->State) == RDCU_MBOX_REVOKED ||
        Rdcu95Cas(&slot->State, RDCU_MBOX_CLAIMED, RDCU_MBOX_PUBLISHED) ==
            RDCU_MBOX_REVOKED)
        SignalReleased(lk, slot);
    else
        lk->Slot = 0;
}

/* <= DISPATCH, core lock optional. CM drains callbacks before revoking
 * a live session. Drop the matching reference before releasing the slot. */
static void Release(RDCU_LK *lk, const INTERFACE *header)
{
    unsigned long flags;

    flags = Rdcu95Lock();
    DisconnectCallbacks(lk);
    Rdcu95Unlock(flags);
    header->InterfaceDereference(header->Context);
    flags = Rdcu95Lock();
    ReturnClaim(lk);
    Rdcu95Unlock(flags);
}

/* PASSIVE, no lock. The static VxD's DDB is immutable. */
static RDCU_MBOX *GetMailbox(void)
{
    const unsigned char *ddb;
    RDCU_MBOX *mbox;

    if (Rdcu95VmmVersion() < 0x0400)
        return 0;
    ddb = Rdcu95GetDdb(RDCU_MBOX_DDB_NAME);
    if (!ddb)
        return 0;
    mbox = *(RDCU_MBOX * const *)(ddb + RDCU95_DDB_REFERENCE_DATA);
    return ValidMailbox(mbox) ? mbox : 0;
}

/* PASSIVE, no lock. Windows 95 is uniprocessor. Mask interrupts across
 * the publication check and first reference, as for an exclusive claim. */
int Rdcu95QueryStation(const RDCU_LK *lk, XHCI_CM_NET_INFO *info)
{
    RDCU_MBOX *mbox = lk->Mailbox;
    RDCU_MBOX_SLOT *slot;
    XHCI_CM_NET_INTERFACE table;
    RDCU_U32 generation, state;
    unsigned long flags;
    int valid;

    if (!mbox)
        return 0;
    slot = &mbox->Slot[lk->Ordinal];
    flags = Rdcu95Lock();
    state = ReadWord(&slot->State);
    if (state != RDCU_MBOX_PUBLISHED && state != RDCU_MBOX_CLAIMED) {
        Rdcu95Unlock(flags);
        return 0;
    }
    generation = ReadWord(&slot->Generation);
    table = slot->Table;
    table.Header.InterfaceReference(table.Header.Context);
    Rdcu95Unlock(flags);

    valid = table.QueryInfo(table.Header.Context, info) == XHCI_CM_NET_OK;
    flags = Rdcu95Lock();
    state = ReadWord(&slot->State);
    valid = valid && (state == RDCU_MBOX_PUBLISHED || state == RDCU_MBOX_CLAIMED) &&
            ReadWord(&slot->Generation) == generation;
    Rdcu95Unlock(flags);
    table.Header.InterfaceDereference(table.Header.Context);
    return valid;
}

/* <= DISPATCH, serialized edge timer. The caller may already have
 * interrupts masked via the core lock. */
static void Find(RDCU_LK *lk)
{
    RDCU_MBOX *mbox = lk->Mailbox;
    RDCU_MBOX_SLOT *slot;
    INTERFACE header;
    RDCU_U32 now;
    unsigned long flags;

    if (!mbox)
        return;
    now = Rdcu95NowMs();
    if (lk->Expired) {
        if (((now - lk->LastFind) & RDCU95_CLOCK_MASK) < RDCU95_FIND_SLOW_MS)
            return;
    } else if (lk->WaitMs != 0 &&
               ((now - lk->Started) & RDCU95_CLOCK_MASK) >= lk->WaitMs) {
        lk->Expired = 1;
        lk->Notices |= RDCU95_FIND_WAIT_EXPIRED;
    }
    lk->LastFind = now;
    slot = &mbox->Slot[lk->Ordinal];
    flags = Rdcu95Lock();
    if (Rdcu95Cas(&slot->State, RDCU_MBOX_PUBLISHED, RDCU_MBOX_CLAIMED) !=
            RDCU_MBOX_PUBLISHED) {
        Rdcu95Unlock(flags);
        return;
    }
    lk->Slot = slot;
    lk->Generation = ReadWord(&slot->Generation);
    if (ReadWord(&slot->State) == RDCU_MBOX_REVOKED)
        goto revoked;
    header = slot->Table.Header;
    if (LookupGone(lk))
        goto revoked;

    /* The reference callback is an interlocked increment. Keep interrupts
     * masked across validation and the first reference. */
    slot->Owner = (RDCU_U32)lk;
    header.InterfaceReference(header.Context);
    Rdcu95Unlock(flags);

    flags = Rdcu95Lock();
    if (!LookupGone(lk)) {
        lk->Table = slot->Table;
        if (!LookupGone(lk)) {
            lk->Request = LK_IDLE;
            lk->Released = 0;
            lk->OpenRetryMs = 0;
            lk->Stubs = FindStubs(mbox);
            Rdcu95Unlock(flags);
            return;
        }
    }
    Rdcu95Unlock(flags);
    Release(lk, &header);
    return;

revoked:
    /* The publisher still owns its reference. Acknowledge the revoke
     * without calling anything from this publication. */
    ReturnClaim(lk);
    Rdcu95Unlock(flags);
}

/* PASSIVE, no lock. Initialize resolves the VxD before the first slot poll. */
RDCU_U32 RdcuLkOpen(RDCU_U32 ordinal, RDCU_U32 waitSeconds, RDCU_LK **out)
{
    RDCU_LK *lk;

    *out = 0;
    if (ordinal >= RDCU_MBOX_SLOTS)
        return RDCU_NC_FAILURE;
    lk = Rdcu95Alloc(sizeof(*lk));
    if (!lk)
        return RDCU_NC_RESOURCES;

    lk->Ordinal = ordinal;
    /* Bound the interval to the range of the 32-bit millisecond clock.
     * The edge's setting is already capped at 3600 seconds. */
    if (waitSeconds > RDCU95_CLOCK_MASK / 1000)
        waitSeconds = RDCU95_CLOCK_MASK / 1000;
    lk->WaitMs = waitSeconds * 1000;
    lk->Started = Rdcu95NowMs();
    lk->LastFind = lk->Started;
    lk->OpenFailedAt = 0;
    lk->OpenRetryMs = 0;
    lk->Expired = 0;
    lk->Notices = 0;
    lk->ReportedNotices = 0;
    lk->Request = LK_IDLE;
    lk->OpenLocalComplete = 0;
    lk->Released = 0;
    lk->Seq = 0;
    lk->Mailbox = GetMailbox();
    lk->Slot = 0;
    lk->Stubs = 0;
    *out = lk;
    return RDCU_NC_OK;
}

/* DISPATCH, serialized timer, no lock. */
unsigned Rdcu95TakeLookupNotices(RDCU_LK *lk)
{
    unsigned notices = lk->Notices & ~lk->ReportedNotices;

    lk->ReportedNotices |= notices;
    return notices;
}

/* <= DISPATCH, serialized edge timer. The caller may hold the core lock.
 * Retain a claim during Open backoff, but wait to offer it to attach again. */
RDCU_U32 RdcuLkReady(const RDCU_LK *lk, XHCI_CM_NET_INTERFACE *table)
{
    RDCU_LK *lookup = (RDCU_LK *)lk;
    unsigned long flags;

    /* After release only a new claim may make the table usable again. */
    if (!lk->Slot && lk->Request != LK_OPEN && lk->Request != LK_CLOSE)
        Find(lookup);
    flags = Rdcu95Lock();
    if (!lk->Slot) {
        Rdcu95Unlock(flags);
        return 0;
    }
    if (LookupGone(lk)) {
        int revoked = ReadWord(&lk->Slot->State) == RDCU_MBOX_REVOKED;

        Rdcu95Unlock(flags);
        /* The pending request's Done poll owns the revoke acknowledgement. */
        if (revoked && lk->Request != LK_OPEN && lk->Request != LK_CLOSE)
            Release(lookup, &lk->Table.Header);
        return 0;
    }
    if (lk->OpenRetryMs &&
        ((Rdcu95NowMs() - lk->OpenFailedAt) & RDCU95_CLOCK_MASK) < lk->OpenRetryMs) {
        Rdcu95Unlock(flags);
        return 0;
    }
    *table = lk->Table;
    Rdcu95Unlock(flags);
    return 1;
}

/* <= DISPATCH, core lock optional. Retain the table through detach. */
RDCU_U32 RdcuLkGone(const RDCU_LK *lk)
{
    unsigned long flags = Rdcu95Lock();
    int gone = lk->Released || (lk->Slot && LookupGone(lk));

    Rdcu95Unlock(flags);
    return gone;
}

/* <= DISPATCH, interrupts masked. The claimant is the only ReqSeq writer.
 * Use the slot's current sequence, even when DoneSeq has a different value. */
static int Post(RDCU_LK *lk, volatile RDCU_U32 *req)
{
    RDCU_U32 prior = ReadWord(req);

    if (LookupGone(lk))
        return 0;
    lk->Seq = prior + 1UL;
    Rdcu95Cas(req, prior, lk->Seq);
    return 1;
}

/* <= DISPATCH, no lock. Publish the payload before the request sequence. */
RDCU_U32 RdcuLkServiceOpen(RDCU_LK *lk, const XHCI_CM_NET_CALLBACKS *cb,
                           void *ctx, const XHCI_CM_NET_CONFIG *cfg)
{
    unsigned long flags = Rdcu95Lock();
    RDCU_MBOX_SLOT *slot = lk->Slot;
    PFW_STUBS *stubs = lk->Stubs;
    PFW_STUB_SLOT *record = stubs ? &stubs->Slot[lk->Ordinal] : 0;

    if (lk->Request != LK_OPEN && lk->Request != LK_CLOSE) {
        lk->Request = LK_OPEN;
        lk->OpenLocalComplete = 1;
        /* A previous claimant's admitted call can still read the record. */
        if (slot && !LookupGone(lk) && (!record || !record->Active)) {
            slot->OpenCallbacks.Size = cb->Size;
            slot->OpenCallbacks.LinkChange = cb->LinkChange;
            slot->OpenCallbacks.Receive = cb->Receive;
            slot->OpenCallbacks.TxDone = cb->TxDone;
            slot->OpenCallbacks.Stats = cb->Size >= sizeof(*cb) ? cb->Stats : 0;
            slot->OpenContext = ctx;
            if (record) {
                record->Real.LinkChange = cb->LinkChange;
                record->Real.Receive = cb->Receive;
                record->Real.TxDone = cb->TxDone;
                record->Real.Stats = slot->OpenCallbacks.Stats;
                record->RealContext = ctx;
                Rdcu95Cas(&record->Attached, 0, 1);
                slot->OpenCallbacks.LinkChange = stubs->Entry.LinkChange;
                slot->OpenCallbacks.Receive = stubs->Entry.Receive;
                slot->OpenCallbacks.TxDone = stubs->Entry.TxDone;
                slot->OpenCallbacks.Stats = stubs->Entry.Stats;
                slot->OpenContext = record;
            }
            slot->OpenConfig = *cfg;
            lk->OpenLocalComplete = !Post(lk, &slot->OpenReqSeq);
            if (lk->OpenLocalComplete)
                DisconnectCallbacks(lk);
        }
    }
    Rdcu95Unlock(flags);
    return RDCU_NC_PENDING;
}

/* <= DISPATCH, no lock. Close posts once and never waits. */
RDCU_U32 RdcuLkServiceClose(RDCU_LK *lk)
{
    unsigned long flags = Rdcu95Lock();
    RDCU_MBOX_SLOT *slot = lk->Slot;
    int revoked;

    if (slot && lk->Request != LK_CLOSE && lk->Request != LK_IDLE &&
        lk->Request != LK_CLOSED && !lk->OpenLocalComplete &&
        Post(lk, &slot->CloseReqSeq))
        lk->Request = LK_CLOSE;

    revoked = slot && ReadWord(&slot->State) == RDCU_MBOX_REVOKED;
    if (!slot || revoked || lk->Request == LK_IDLE || lk->Request == LK_CLOSED ||
        (lk->Request == LK_OPEN && lk->OpenLocalComplete)) {
        lk->Request = LK_CLOSED;
        DisconnectCallbacks(lk);
        Rdcu95Unlock(flags);
        if (revoked)
            Release(lk, &lk->Table.Header);
        return RDCU_NC_OK;
    }
    Rdcu95Unlock(flags);
    return RDCU_NC_PENDING;
}

/* <= DISPATCH, no lock. Validate again after reading a shared reply.
 * Revoked requests complete from local state, including after release. */
RDCU_U32 RdcuLkServiceDone(RDCU_LK *lk, long *status)
{
    unsigned long flags = Rdcu95Lock();
    RDCU_MBOX_SLOT *slot = lk->Slot;
    int done = 0;
    int revoked = 0;
    long result = XHCI_CM_NET_OK;

    if (slot) {
        if (!LookupGone(lk)) {
            if (lk->Request == LK_OPEN && !lk->OpenLocalComplete &&
                ReadWord(&slot->OpenDoneSeq) == lk->Seq) {
                result = (long)ReadWord((volatile RDCU_U32 *)&slot->OpenStatus);
                done = 1;
            } else if (lk->Request == LK_CLOSE &&
                       ReadWord(&slot->CloseDoneSeq) == lk->Seq) {
                done = 1;
            }
        }
        if (LookupGone(lk)) {
            done = 0;
            if (lk->Request == LK_OPEN)
                lk->OpenLocalComplete = 1;
            revoked = ReadWord(&slot->State) == RDCU_MBOX_REVOKED;
        }
    }
    if (lk->Request == LK_OPEN && lk->OpenLocalComplete) {
        result = XHCI_CM_NET_E_STATE;
        done = 1;
    } else if (lk->Request == LK_CLOSE && (revoked || done)) {
        lk->Request = LK_CLOSED;
        DisconnectCallbacks(lk);
    }
    if (lk->Request == LK_CLOSED)
        done = 1;
    if (done) {
        if (lk->Request == LK_OPEN) {
            if (result == XHCI_CM_NET_OK) {
                lk->OpenRetryMs = 0;
            } else {
                DisconnectCallbacks(lk);
                lk->Request = LK_IDLE;
                lk->OpenLocalComplete = 0;
                if (slot && !LookupGone(lk)) {
                    lk->OpenFailedAt = Rdcu95NowMs();
                    if (!lk->OpenRetryMs)
                        lk->OpenRetryMs = RDCU95_OPEN_RETRY_MS;
                    else if (lk->OpenRetryMs < RDCU95_OPEN_RETRY_MAX_MS)
                        lk->OpenRetryMs *= 2;
                    lk->Notices |= RDCU95_OPEN_RETRY;
                }
            }
        }
        *status = result;
    }
    Rdcu95Unlock(flags);
    if (revoked)
        Release(lk, &lk->Table.Header);
    return done;
}

/* PASSIVE, timer work stopped, no lock and interrupts enabled. */
void Rdcu95DrainCallbacks(RDCU_LK *lk, void (*stalled)(void *), void *context)
{
    PFW_STUB_SLOT *record;
    RDCU_U32 started, polls = 0;
    int active, logged = 0;
    unsigned long flags;

    if (!lk->Stubs)
        return;
    record = &lk->Stubs->Slot[lk->Ordinal];
    flags = Rdcu95Lock();
    DisconnectCallbacks(lk);
    active = record->Active != 0;
    Rdcu95Unlock(flags);
    if (!active)
        return;

    started = Rdcu95NowMs();
    while (record->Active) {
        if (!logged && (++polls >= RDCU95_STUB_DRAIN_POLLS ||
            ((Rdcu95NowMs() - started) & RDCU95_CLOCK_MASK) >= RDCU95_STUB_DRAIN_MS)) {
            logged = 1;
            stalled(context);
        }
        Rdcu95Wait();
    }
    flags = Rdcu95Lock();
    DisconnectCallbacks(lk);
    Rdcu95Unlock(flags);
}

/* PASSIVE, timer and callback work drained, no lock. */
int RdcuLkOrphan(RDCU_LK *lk)
{
    RDCU_MBOX_SLOT *slot = lk->Slot;
    RDCU_U32 owner;
    unsigned long flags;

    if (slot) {
        if (!lk->Stubs)
            return 0;
        flags = Rdcu95Lock();
        DisconnectCallbacks(lk);
        if (ReadWord(&slot->Owner) != (RDCU_U32)lk) {
            Rdcu95Unlock(flags);
            return 0;
        }
        if (lk->Request == LK_OPEN && !lk->OpenLocalComplete)
            Post(lk, &slot->CloseReqSeq);
        /* The publisher may consume the transfer as soon as it is visible.
         * It owns our reference and all subsequent accesses to the slot. */
        owner = Rdcu95Cas(&slot->Owner, (RDCU_U32)lk, RDCU95_ABANDONED);
        Rdcu95Unlock(flags);
        if (owner != (RDCU_U32)lk)
            return 0;
    }
    lk->Slot = 0;
    lk->Stubs = 0;
    lk->Mailbox = 0;
    lk->Released = 1;
    lk->Request = LK_CLOSED;
    return 1;
}

/* <= DISPATCH, no lock. The edge completed detach or orphan rundown. */
void RdcuLkClose(RDCU_LK *lk)
{
    if (lk->Slot)
        Release(lk, &lk->Table.Header);
    Rdcu95Free(lk, sizeof(*lk));
}
