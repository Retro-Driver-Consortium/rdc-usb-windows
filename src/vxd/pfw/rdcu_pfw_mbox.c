/* RDCUPFW.VXD's locked mailbox storage (record 0267 section 3.3).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_pfw_mbox.h"

/* LINK 5.12 needs an external symbol for the DDB's address fixup. */
PFW_MAILBOX_STORAGE PfwMailbox = { { 0 }, { 0 } };

#ifdef __WATCOMC__
void PfwStubInc(volatile unsigned long *word);
#pragma aux PfwStubInc = 0xf0 0xff 0x00 parm [eax] modify exact [];
void PfwStubDec(volatile unsigned long *word);
#pragma aux PfwStubDec = 0xf0 0xff 0x08 parm [eax] modify exact [];
#else
/* Host suites interleave synchronously at the admission boundary. */
#define PfwStubInc(word) (++*(word))
#define PfwStubDec(word) (--*(word))
#endif

/* PASSIVE or DISPATCH, no caller lock. A late entrant that lost the race
 * with detach touches only the resident record. */
int PfwStubEnter(PFW_STUB_SLOT *slot)
{
    if (!slot->Attached)
        return 0;
    PfwStubInc(&slot->Active);
#ifdef RDCU95_HOST_TEST
    PfwStubInterleave(slot);
#endif
    if (slot->Attached)
        return 1;
    PfwStubDec(&slot->Active);
    return 0;
}

/* PASSIVE, no caller lock. The context selects the ordinal's record. */
void PFW_STDCALL PfwStubLinkChange(void *ctx, unsigned char up)
{
    PFW_STUB_SLOT *slot = ctx;

    if (PfwStubEnter(slot)) {
        if (slot->Real.LinkChange)
            slot->Real.LinkChange(slot->RealContext, up);
        PfwStubDec(&slot->Active);
    }
}

/* DISPATCH, no caller lock. */
void PFW_STDCALL PfwStubReceive(void *ctx, const void *frame,
                                unsigned long len, unsigned long flags)
{
    PFW_STUB_SLOT *slot = ctx;

    if (PfwStubEnter(slot)) {
        if (slot->Real.Receive)
            slot->Real.Receive(slot->RealContext, frame, len, flags);
        PfwStubDec(&slot->Active);
    }
}

/* DISPATCH, no caller lock. */
void PFW_STDCALL PfwStubTxDone(void *ctx, unsigned long count)
{
    PFW_STUB_SLOT *slot = ctx;

    if (PfwStubEnter(slot)) {
        if (slot->Real.TxDone)
            slot->Real.TxDone(slot->RealContext, count);
        PfwStubDec(&slot->Active);
    }
}

/* PASSIVE, no caller lock. */
void PFW_STDCALL PfwStubStats(void *ctx, struct _XHCI_CM_NET_STATS *stats)
{
    PFW_STUB_SLOT *slot = ctx;

    if (PfwStubEnter(slot)) {
        if (slot->Real.Stats)
            slot->Real.Stats(slot->RealContext, stats);
        PfwStubDec(&slot->Active);
    }
}

/* Sys_Critical_Init, interrupts disabled. The loader zeroes the slots
 * before this one-time publication of both headers. */
void PfwMboxInit(PFW_MAILBOX_STORAGE *storage)
{
    PFW_STUBS *stubs = &storage->Stubs;
    PFW_MBOX *mailbox = &storage->Mailbox;

    stubs->Version = PFW_STUB_VERSION;
    stubs->Size = sizeof(*stubs);
    stubs->Entry.LinkChange = PfwStubLinkChange;
    stubs->Entry.Receive = PfwStubReceive;
    stubs->Entry.TxDone = PfwStubTxDone;
    stubs->Entry.Stats = PfwStubStats;
    stubs->Magic = PFW_STUB_MAGIC;

    mailbox->Version = PFW_MBOX_VERSION;
    mailbox->Size = PFW_MBOX_BYTES;
    mailbox->Slots = PFW_MBOX_SLOTS;
    mailbox->Magic = PFW_MBOX_MAGIC;
}

/* VMM's loader may write DDB_Reference_Data from the real-mode init
 * result (design record 0275 section 1.3). Publish after that stage. */
void PfwMboxPublish(PFW_DDB *ddb, PFW_MAILBOX_STORAGE *storage)
{
    PfwMboxInit(storage);
    ddb->ReferenceData = (unsigned long)storage;
}
