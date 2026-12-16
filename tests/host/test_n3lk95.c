/* Run the Windows 95 mailbox client against a simulated publisher.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/wdm/net/ndisn/rdcu_95_ndis.h"
#include "../../src/wdm/net/ndisn/rdcu_nc_lookup_95.h"
#include "../../src/wdm/net/ndisn/rdcu_nc_mbox.h"
#include "../../src/wdm/net/ndisn/rdcu_95_vmm.h"

#include "../../src/vxd/pfw/rdcu_pfw_mbox.h"

static unsigned checks, failures;
#define CHECK(expression) do { \
    ++checks; \
    if (!(expression)) { \
        ++failures; \
        printf("line %d: %s\n", __LINE__, #expression); \
    } \
} while (0)

static struct {
    unsigned long Prefix[0x2C / sizeof(unsigned long)];
    RDCU_MBOX *ReferenceData;
} ddb;

typedef struct {
    RDCU_MBOX Mailbox;
    PFW_STUBS Stubs;
} TEST_STORAGE;

#define TEST_PAGE_BYTES 4096UL
static unsigned char storageBytes[TEST_PAGE_BYTES * 3];
static TEST_STORAGE *testStorage;
#define storage (*testStorage)

#define mailbox storage.Mailbox
#define ABANDONED 0xFFFFFFFFUL
static RDCU_MBOX_SLOT *activeSlot;
static unsigned long nowMs;
static unsigned references, allocations, finds;
static unsigned takes, drops, releases, closeReqReads;
static int masked, ddbPresent;
static int revokeAtClaim, revokeAtReference, republishAtClaim;
static int invalidatePost, failOwnerWrite;
static RDCU_LK *contender;
static unsigned drainAfter, callbackWaits, callbackLogs;
static int advanceClock;

int PfwStubEnter(PFW_STUB_SLOT *slot);

void PfwStubInterleave(PFW_STUB_SLOT *slot)
{
    (void)slot;
}

static void Revoke(void);

unsigned RDCU95_CDECL Rdcu95VmmVersion(void) { return 0x0400; }

const void *RDCU95_CDECL Rdcu95GetDdb(const char *name)
{
    CHECK(strcmp(name, "RDCUPFW ") == 0 && !masked);
    ++finds;
    return ddbPresent ? &ddb : 0;
}

unsigned long RDCU95_CDECL Rdcu95NowMs(void) { return nowMs; }

void RDCU95_CDECL Rdcu95Wait(void)
{
    PFW_STUB_SLOT *record = &storage.Stubs.Slot[2];

    CHECK(!masked && !record->Attached && record->Active == 1);
    CHECK(drainAfter && references == 2 && allocations == 1);
    CHECK(activeSlot->State == RDCU_MBOX_CLAIMED && activeSlot->Owner != ABANDONED);
    if (!drainAfter)
        exit(1);
    ++callbackWaits;
    if (advanceClock)
        ++nowMs;
    if (--drainAfter == 0) {
        record->Real.Receive(record->RealContext, 0, 0, 0);
        --record->Active;
    }
}

void *RDCU95_CDECL Rdcu95Alloc(unsigned bytes)
{
    void *p = malloc(bytes);

    CHECK(p != 0);
    if (!p)
        exit(1);
    ++allocations;
    return p;
}

void RDCU95_CDECL Rdcu95Free(void *p, unsigned bytes)
{
    CHECK(p != 0 && bytes != 0 && allocations != 0);
    --allocations;
    free(p);
}

unsigned long RDCU95_CDECL Rdcu95Lock(void)
{
    unsigned long flags = masked ? 0 : RDCU95_INTERRUPT_FLAG;

    masked = 1;
    return flags;
}

void RDCU95_CDECL Rdcu95Unlock(unsigned long flags)
{
    CHECK(masked);
    masked = !(flags & RDCU95_INTERRUPT_FLAG);
}

unsigned long RDCU95_CDECL Rdcu95Cas(volatile unsigned long *word,
                                    unsigned long expected, unsigned long value)
{
    unsigned long prior;

    CHECK(masked);
    if (expected == 0 && value == 0) {
        if (word == &activeSlot->CloseReqSeq)
            ++closeReqReads;
        if (word == &activeSlot->OpenReqSeq && invalidatePost) {
            ++activeSlot->Generation;
            invalidatePost = 0;
        }
        CHECK(word == &activeSlot->State || word == &activeSlot->Generation ||
              word == &activeSlot->Owner ||
              word == &activeSlot->OpenReqSeq || word == &activeSlot->OpenDoneSeq ||
              word == (volatile RDCU_U32 *)&activeSlot->OpenStatus ||
              word == &activeSlot->CloseReqSeq || word == &activeSlot->CloseDoneSeq);
        return *word;
    }
    if (word == &activeSlot->OpenReqSeq || word == &activeSlot->CloseReqSeq) {
        CHECK(activeSlot->State == RDCU_MBOX_CLAIMED);
        CHECK(expected == *word && value == expected + 1UL);
    } else if (word == &activeSlot->Owner) {
        CHECK(value == ABANDONED && expected == *word && references == 2);
        CHECK(!storage.Stubs.Slot[2].Attached);
        if (failOwnerWrite) {
            failOwnerWrite = 0;
            return 42;
        }
    } else if (word == &storage.Stubs.Slot[2].Attached) {
        CHECK((expected == 0 && value == 1) || (expected == 1 && value == 0));
    } else if (word == &activeSlot->Released) {
        CHECK(expected == 0 && value == 1 && *word == 0);
        CHECK(activeSlot->State == RDCU_MBOX_REVOKED);
        CHECK(references == 1 && takes == drops);
        ++releases;
    } else {
        CHECK(word == &activeSlot->State);
        CHECK((expected == RDCU_MBOX_PUBLISHED && value == RDCU_MBOX_CLAIMED) ||
              (expected == RDCU_MBOX_CLAIMED && value == RDCU_MBOX_PUBLISHED));
        CHECK(activeSlot->Released == 0);
        if (expected == RDCU_MBOX_CLAIMED)
            CHECK(references == 1 && takes == drops);
        if (republishAtClaim) {
            CHECK(expected == RDCU_MBOX_PUBLISHED && references == 1);
            Revoke();
            ++activeSlot->Generation;
            activeSlot->Table.Header.Version = XHCI_CM_NET_VERSION;
            activeSlot->State = RDCU_MBOX_PUBLISHED;
            republishAtClaim = 0;
        }
    }

    prior = *word;
    if (prior != expected)
        return prior;
    *word = value;
    if (word == &activeSlot->State && value == RDCU_MBOX_CLAIMED) {
        if (contender) {
            RDCU_LK *other = contender;
            XHCI_CM_NET_INTERFACE table;
            unsigned before = finds;

            /* Interleave at the claim CAS, before the winner reads
             * Generation or takes its reference. */
            contender = 0;
            memset(&table, 0, sizeof(table));
            masked = 0;
            CHECK(!RdcuLkReady(other, &table));
            masked = 1;
            CHECK(finds == before && references == 1 && takes == 0);
            CHECK(table.Header.Context == 0);
        }
        if (revokeAtClaim) {
            Revoke();
            revokeAtClaim = 0;
        }
    }
    return prior;
}

static void RDCU95_API Reference(void *context)
{
    CHECK(context == activeSlot && masked);
    CHECK(activeSlot->Owner != 0 && activeSlot->Released == 0);
    CHECK(activeSlot->State == RDCU_MBOX_CLAIMED);
    ++references;
    ++takes;
    if (revokeAtReference) {
        Revoke();
        revokeAtReference = 0;
    }
}

static void RDCU95_API Dereference(void *context)
{
    CHECK(context == activeSlot && references == 2 && !masked);
    CHECK(activeSlot->Released == 0);
    CHECK(activeSlot->State == RDCU_MBOX_CLAIMED ||
          activeSlot->State == RDCU_MBOX_REVOKED);
    --references;
    ++drops;
}

static void Reset(unsigned ordinal)
{
    CHECK(allocations == 0 && references == 0 && !masked);
    testStorage = (TEST_STORAGE *)(((unsigned long)storageBytes + TEST_PAGE_BYTES - 1) &
                                  ~(TEST_PAGE_BYTES - 1));
    memset(&storage, 0, sizeof(storage));
    takes = drops = releases = closeReqReads = 0;
    ddb.ReferenceData = &mailbox;
    ddbPresent = 1;
    nowMs = 0;
    references = 0;
    finds = 0;
    activeSlot = &mailbox.Slot[ordinal];
    mailbox.Magic = RDCU_MBOX_MAGIC;
    mailbox.Version = RDCU_MBOX_VERSION;
    mailbox.Size = sizeof(mailbox);
    mailbox.Slots = RDCU_MBOX_SLOTS;
}

static void Publish(void)
{
    CHECK(references == 0);
    activeSlot->Table.Header.Size = sizeof(activeSlot->Table);
    activeSlot->Table.Header.Version = XHCI_CM_NET_VERSION;
    activeSlot->Table.Header.Context = activeSlot;
    activeSlot->Table.Header.InterfaceReference = Reference;
    activeSlot->Table.Header.InterfaceDereference = Dereference;
    activeSlot->Released = 0;
    activeSlot->Owner = 0;
    ++references;
    ++activeSlot->Generation;
    activeSlot->State = RDCU_MBOX_PUBLISHED;
}

static void Revoke(void)
{
    activeSlot->State = RDCU_MBOX_REVOKED;
    ++activeSlot->Generation;
}

static void Retire(void)
{
    CHECK(activeSlot->State == RDCU_MBOX_REVOKED);
    if (activeSlot->Owner == ABANDONED) {
        CHECK(references == 2 && takes == 1 && drops == 0 && !activeSlot->Released);
        --references; /* Publisher consumes the transferred hold. */
        ++drops;
    } else {
        CHECK(references == 1 && takes == drops);
    }
    if (activeSlot->OpenDoneSeq != activeSlot->OpenReqSeq) {
        activeSlot->OpenStatus = XHCI_CM_NET_E_STATE;
        activeSlot->OpenDoneSeq = activeSlot->OpenReqSeq;
    }
    activeSlot->CloseDoneSeq = activeSlot->CloseReqSeq;
    activeSlot->Released = 0;
    --references; /* Publisher releases its own hold. */
    activeSlot->State = RDCU_MBOX_EMPTY;
}

static RDCU_LK *Start(unsigned ordinal, unsigned seconds)
{
    RDCU_LK *lk = 0;
    unsigned before = finds;

    CHECK(RdcuLkOpen(ordinal, seconds, &lk) == RDCU_NC_OK);
    CHECK(lk != 0 && finds == before + 1);
    if (!lk)
        exit(1);
    return lk;
}

static void TestClaimAndRequests(void)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { sizeof(cb), 0, 0, 0, 0 };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    long status = 99;

    Reset(2);
    lk = Start(2, 1);
    CHECK(!RdcuLkReady(lk, &table) && activeSlot->State == RDCU_MBOX_EMPTY);
    Publish();
    CHECK(RdcuLkReady(lk, &table));
    CHECK(table.Header.Context == activeSlot && table.Header.Size == sizeof(table));
    CHECK(references == 2 && activeSlot->State == RDCU_MBOX_CLAIMED);
    CHECK(mailbox.Slot[0].State == RDCU_MBOX_EMPTY);
    CHECK(references == 2 && !activeSlot->Released);

    activeSlot->OpenDoneSeq = 7;
    activeSlot->OpenReqSeq = 9;
    CHECK(RdcuLkServiceOpen(lk, &cb, &status, &cfg) == RDCU_NC_PENDING);
    CHECK(activeSlot->OpenReqSeq == 10 && activeSlot->OpenDoneSeq == 7);
    CHECK(activeSlot->OpenContext == &status && activeSlot->OpenCallbacks.Size == sizeof(cb));
    CHECK(activeSlot->OpenConfig.MaxFrame == cfg.MaxFrame);
    CHECK(!RdcuLkServiceDone(lk, &status) && status == 99);
    activeSlot->OpenStatus = XHCI_CM_NET_E_BUSY;
    activeSlot->OpenDoneSeq = 10;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_BUSY);
    nowMs += 250;
    CHECK(RdcuLkReady(lk, &table));
    CHECK(RdcuLkServiceOpen(lk, &cb, &status, &cfg) == RDCU_NC_PENDING);
    CHECK(activeSlot->OpenReqSeq == 11 && activeSlot->OpenDoneSeq == 10);
    CHECK(!RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_BUSY);
    activeSlot->OpenDoneSeq = 11;
    activeSlot->OpenStatus = XHCI_CM_NET_OK;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    activeSlot->CloseReqSeq = 0xFFFFFFFFUL;
    activeSlot->CloseDoneSeq = 0xFFFFFFFEUL;
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_PENDING && activeSlot->CloseReqSeq == 0);
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_PENDING && activeSlot->CloseReqSeq == 0);
    CHECK(!RdcuLkServiceDone(lk, &status));
    activeSlot->CloseDoneSeq = 0;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(RdcuLkReady(lk, &table) && references == 2);
    RdcuLkClose(lk);
    CHECK(activeSlot->State == RDCU_MBOX_PUBLISHED && activeSlot->Released == 0);
    CHECK(takes == 1 && drops == 1 && releases == 0 && allocations == 0);
    Revoke();
    Retire();
}

static void TestExclusiveClaim(void)
{
    RDCU_LK *winner, *other;
    XHCI_CM_NET_INTERFACE table;
    unsigned before;

    Reset(0);
    Publish();
    winner = Start(0, 0);
    other = Start(0, 0);
    contender = other;
    CHECK(RdcuLkReady(winner, &table) && contender == 0);
    CHECK(references == 2 && takes == 1);
    before = finds;
    CHECK(!RdcuLkReady(other, &table) && finds == before);
    CHECK(references == 2 && takes == 1);

    RdcuLkClose(winner);
    CHECK(activeSlot->State == RDCU_MBOX_PUBLISHED && activeSlot->Released == 0);
    CHECK(references == 1 && drops == 1 && releases == 0);
    CHECK(RdcuLkReady(other, &table) && references == 2 && takes == 2);
    RdcuLkClose(other);
    CHECK(activeSlot->State == RDCU_MBOX_PUBLISHED && activeSlot->Released == 0);
    CHECK(drops == 2 && releases == 0 && allocations == 0);
    Revoke();
    Retire();
}

static void TestRevoke(void)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { sizeof(cb), 0, 0, 0, 0 };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    long status = 99;

    Reset(0);
    Publish();
    lk = Start(0, 1);
    CHECK(RdcuLkReady(lk, &table) && references == 2);
    CHECK(RdcuLkServiceOpen(lk, &cb, &status, &cfg) == RDCU_NC_PENDING);
    Revoke();
    CHECK(RdcuLkGone(lk) && !RdcuLkReady(lk, &table));
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_STATE);
    CHECK(references == 1 && releases == 1 && activeSlot->Released == 1);
    CHECK(activeSlot->OpenReqSeq == 1 && activeSlot->OpenDoneSeq == 0);
    activeSlot->OpenStatus = XHCI_CM_NET_OK;
    activeSlot->OpenDoneSeq = 1;
    CHECK(!RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_STATE);
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_OK);
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(activeSlot->CloseReqSeq == 0 && activeSlot->State == RDCU_MBOX_REVOKED);
    CHECK(references == 1 && activeSlot->Released == 1);

    Retire();
    Publish();
    CHECK(RdcuLkReady(lk, &table) && !RdcuLkGone(lk) && references == 2);
    CHECK(RdcuLkServiceOpen(lk, &cb, &status, &cfg) == RDCU_NC_PENDING);
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_PENDING);
    /* State changes before Generation. Ready must leave the Close for Done. */
    activeSlot->State = RDCU_MBOX_REVOKED;
    CHECK(RdcuLkGone(lk) && !RdcuLkReady(lk, &table));
    CHECK(references == 2 && !activeSlot->Released);
    ++activeSlot->Generation;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(activeSlot->CloseReqSeq == 1 && activeSlot->CloseDoneSeq == 0);
    CHECK(activeSlot->State == RDCU_MBOX_REVOKED);
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    RdcuLkClose(lk);
    CHECK(releases == 2 && activeSlot->Released == 1 && allocations == 0);
    Retire();

    Reset(0);
    Publish();
    lk = Start(0, 1);
    CHECK(RdcuLkReady(lk, &table) && references == 2);
    Revoke();
    CHECK(RdcuLkGone(lk));
    RdcuLkClose(lk);
    CHECK(activeSlot->State == RDCU_MBOX_REVOKED && activeSlot->Released == 1);
    CHECK(releases == 1 && allocations == 0);
    Retire();

    Reset(0);
    Publish();
    lk = Start(0, 1);
    CHECK(RdcuLkReady(lk, &table) && references == 2);
    CHECK(RdcuLkServiceOpen(lk, &cb, &status, &cfg) == RDCU_NC_PENDING);
    Revoke();
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_OK);
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(activeSlot->CloseReqSeq == 0 && activeSlot->CloseDoneSeq == 0);
    RdcuLkClose(lk);
    CHECK(releases == 1 && activeSlot->Released == 1 && allocations == 0);
    Retire();

    Reset(0);
    Publish();
    lk = Start(0, 1);
    CHECK(RdcuLkReady(lk, &table) && references == 2);
    Revoke();
    CHECK(RdcuLkGone(lk) && !RdcuLkReady(lk, &table));
    CHECK(references == 1 && releases == 1 && activeSlot->Released == 1);
    RdcuLkClose(lk);
    CHECK(releases == 1 && allocations == 0);
    Retire();
}

static void TestPendingOpenGenerationChange(void)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { sizeof(cb), 0, 0, 0, 0 };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    long status = 99;

    Reset(0);
    Publish();
    lk = Start(0, 1);
    CHECK(RdcuLkReady(lk, &table));
    CHECK(RdcuLkServiceOpen(lk, &cb, &status, &cfg) == RDCU_NC_PENDING);
    CHECK(!RdcuLkServiceDone(lk, &status) && status == 99);

    /* The generation is invalid before the publisher sets REVOKED. */
    ++activeSlot->Generation;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_STATE);
    CHECK(activeSlot->OpenReqSeq == 1 && activeSlot->OpenDoneSeq == 0);
    CHECK(activeSlot->State == RDCU_MBOX_CLAIMED && !activeSlot->Released);
    CHECK(references == 2);

    /* This Open completes locally while the slot's State is still CLAIMED. */
    CHECK(RdcuLkServiceOpen(lk, &cb, 0, &cfg) == RDCU_NC_PENDING);
    CHECK(activeSlot->OpenReqSeq == 1 && activeSlot->OpenContext == &status);
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_OK && activeSlot->CloseReqSeq == 0);
    CHECK(closeReqReads == 0);

    nowMs = 2000;
    Revoke();
    CHECK(!RdcuLkReady(lk, &table));
    CHECK(references == 1 && releases == 1);
    Retire();
    Publish();
    nowMs += 999;
    CHECK(RdcuLkReady(lk, &table) && !RdcuLkGone(lk));

    CHECK(RdcuLkServiceOpen(lk, &cb, &status, &cfg) == RDCU_NC_PENDING);
    CHECK(activeSlot->OpenReqSeq == 2);
    activeSlot->OpenStatus = XHCI_CM_NET_OK;
    activeSlot->OpenDoneSeq = 1; /* Late reply to the first Open. */
    CHECK(!RdcuLkServiceDone(lk, &status));
    activeSlot->OpenDoneSeq = 2;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);

    Revoke();
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_OK);
    RdcuLkClose(lk);
    CHECK(releases == 2 && allocations == 0);
    Retire();
}

static void TestClaimWindows(void)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;

    Reset(0);
    Publish();
    lk = Start(0, 0);
    revokeAtClaim = 1;
    memset(&table, 0, sizeof(table));
    CHECK(!RdcuLkReady(lk, &table) && table.Header.Context == 0);
    CHECK(activeSlot->State == RDCU_MBOX_REVOKED && activeSlot->Released == 1);
    CHECK(references == 1 && takes == 0 && drops == 0 && releases == 1);
    RdcuLkClose(lk);
    CHECK(takes == 0 && drops == 0 && releases == 1 && allocations == 0);
    Retire();

    Reset(0);
    Publish();
    lk = Start(0, 0);
    revokeAtReference = 1;
    CHECK(!RdcuLkReady(lk, &table) && table.Header.Context == 0);
    CHECK(activeSlot->State == RDCU_MBOX_REVOKED && activeSlot->Released == 1);
    CHECK(references == 1 && takes == 1 && drops == 1 && releases == 1);
    RdcuLkClose(lk);
    CHECK(takes == 1 && drops == 1 && releases == 1 && allocations == 0);
    Retire();

    Reset(0);
    Publish();
    lk = Start(0, 0);
    activeSlot->Table.Header.Version = 0;
    republishAtClaim = 1;
    CHECK(RdcuLkReady(lk, &table) && table.Header.Version == XHCI_CM_NET_VERSION);
    CHECK(!RdcuLkGone(lk) && references == 2);
    RdcuLkClose(lk);
    CHECK(activeSlot->State == RDCU_MBOX_PUBLISHED && activeSlot->Released == 0);
    CHECK(takes == 1 && drops == 1 && releases == 0 && allocations == 0);
    Revoke();
    Retire();
}

static void TestWait(void)
{
    RDCU_LK *lk = 0, *winner;
    XHCI_CM_NET_INTERFACE table;

    Reset(0);
    CHECK(RdcuLkOpen(RDCU_MBOX_SLOTS, 0, &lk) == RDCU_NC_FAILURE && lk == 0);
    Publish();
    nowMs = 0xFFFFFF00UL;
    ddbPresent = 0;
    lk = Start(0, 1);
    CHECK(!RdcuLkReady(lk, &table));
    ddbPresent = 1;
    CHECK(!RdcuLkReady(lk, &table) && finds == 1);
    RdcuLkClose(lk);
    mailbox.Magic = 0;
    lk = Start(0, 1);
    CHECK(!RdcuLkReady(lk, &table));
    RdcuLkClose(lk);
    mailbox.Magic = RDCU_MBOX_MAGIC;
    mailbox.Version = 2;
    lk = Start(0, 1);
    CHECK(!RdcuLkReady(lk, &table));
    RdcuLkClose(lk);
    mailbox.Version = RDCU_MBOX_VERSION;
    mailbox.Slots = 0;
    lk = Start(0, 1);
    CHECK(!RdcuLkReady(lk, &table));
    RdcuLkClose(lk);
    mailbox.Slots = RDCU_MBOX_SLOTS;
    --mailbox.Size;
    lk = Start(0, 1);
    CHECK(!RdcuLkReady(lk, &table) && finds == 5);
    RdcuLkClose(lk);
    ++mailbox.Size;

    winner = Start(0, 0);
    CHECK(RdcuLkReady(winner, &table));
    lk = Start(0, 1);
    ddbPresent = 0;
    nowMs += 999;
    CHECK(!RdcuLkReady(lk, &table) && !Rdcu95TakeLookupNotices(lk));
    ++nowMs;
    CHECK(!RdcuLkReady(lk, &table));
    CHECK(Rdcu95TakeLookupNotices(lk) == RDCU95_FIND_WAIT_EXPIRED);
    RdcuLkClose(winner);
    nowMs += 999;
    CHECK(!RdcuLkReady(lk, &table) && !Rdcu95TakeLookupNotices(lk));
    CHECK(activeSlot->State == RDCU_MBOX_PUBLISHED && references == 1);
    ++nowMs;
    CHECK(RdcuLkReady(lk, &table) && references == 2 && finds == 7);
    RdcuLkClose(lk);

    ddbPresent = 1;
    winner = Start(0, 0);
    CHECK(RdcuLkReady(winner, &table));
    lk = Start(0, 0);
    nowMs += 4000000;
    CHECK(!RdcuLkReady(lk, &table));
    RdcuLkClose(winner);
    CHECK(RdcuLkReady(lk, &table) && references == 2);
    CHECK(!Rdcu95TakeLookupNotices(lk) && finds == 9);
    RdcuLkClose(lk);
    CHECK(activeSlot->State == RDCU_MBOX_PUBLISHED && activeSlot->Released == 0);
    CHECK(takes == 4 && drops == 4 && releases == 0 && allocations == 0);
    Revoke();
    Retire();
}

static void TestOpenBackoff(void)
{
    static const unsigned long delays[] = {250, 500, 1000, 2000, 4000, 4000};
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { sizeof(cb), 0, 0, 0, 0 };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    unsigned i;
    long status;

    Reset(0);
    Publish();
    nowMs = 0xFFFFFF80UL;
    lk = Start(0, 0);
    CHECK(RdcuLkReady(lk, &table));
    for (i = 0; i < sizeof(delays) / sizeof(delays[0]); ++i) {
        CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
        CHECK(!RdcuLkServiceDone(lk, &status));
        activeSlot->OpenStatus = XHCI_CM_NET_E_BUSY;
        activeSlot->OpenDoneSeq = activeSlot->OpenReqSeq;
        CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_BUSY);
        CHECK(Rdcu95TakeLookupNotices(lk) == (i ? 0U : (unsigned)RDCU95_OPEN_RETRY));
        nowMs += delays[i] - 1;
        CHECK(!RdcuLkReady(lk, &table));
        ++nowMs;
        CHECK(RdcuLkReady(lk, &table));
    }
    CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
    activeSlot->OpenStatus = XHCI_CM_NET_OK;
    activeSlot->OpenDoneSeq = activeSlot->OpenReqSeq;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_PENDING);
    activeSlot->CloseDoneSeq = activeSlot->CloseReqSeq;
    CHECK(RdcuLkServiceDone(lk, &status) && RdcuLkReady(lk, &table));
    CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
    activeSlot->OpenStatus = XHCI_CM_NET_E_BUSY;
    activeSlot->OpenDoneSeq = activeSlot->OpenReqSeq;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_BUSY);
    nowMs += 250;
    CHECK(RdcuLkReady(lk, &table) && !Rdcu95TakeLookupNotices(lk));
    RdcuLkClose(lk);
    Revoke();
    Retire();
}

static void TestStubDetach(int revoke)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { sizeof(cb), 0, 0, 0, 0 };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    long status;

    Reset(2);
    PfwMboxInit(&PfwMailbox);
    storage.Stubs = PfwMailbox.Stubs;
    Publish();
    lk = Start(2, 0);
    CHECK(RdcuLkReady(lk, &table));
    CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
    activeSlot->OpenDoneSeq = activeSlot->OpenReqSeq;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_PENDING && storage.Stubs.Slot[2].Attached);
    if (revoke)
        Revoke();
    else
        activeSlot->CloseDoneSeq = activeSlot->CloseReqSeq;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
    CHECK(!storage.Stubs.Slot[2].Attached && !storage.Stubs.Slot[2].Active);
    CHECK((releases != 0) == revoke);
    RdcuLkClose(lk);
    if (!revoke)
        Revoke();
    Retire();
}

static void RDCU95_API UnexpectedStats(void *ctx, XHCI_CM_NET_STATS *stats)
{
    (void)ctx;
    (void)stats;
    CHECK(0);
}

static void TestDisconnectPaths(void)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { XHCI_CM_NET_CALLBACKS_V1_BYTES, 0, 0, 0, UnexpectedStats };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    PFW_STUB_SLOT *record;
    XHCI_CM_NET_STATS stats;
    long status;

    Reset(2);
    PfwMboxInit(&PfwMailbox);
    storage.Stubs = PfwMailbox.Stubs;
    record = &storage.Stubs.Slot[2];
    Publish();
    lk = Start(2, 0);
    CHECK(RdcuLkReady(lk, &table));

    CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
    CHECK(record->Attached && !record->Real.Stats &&
          activeSlot->OpenCallbacks.Size == XHCI_CM_NET_CALLBACKS_V1_BYTES);
    storage.Stubs.Entry.Stats(record, &stats);
    CHECK(!record->Active);
    activeSlot->OpenStatus = XHCI_CM_NET_E_BUSY;
    activeSlot->OpenDoneSeq = activeSlot->OpenReqSeq;
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_BUSY);
    CHECK(record->Attached == 0);

    invalidatePost = 1;
    CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
    CHECK(!invalidatePost && activeSlot->OpenReqSeq == 1 && record->Attached == 0);

    /* Exercise the local Close's defensive detach independently of Post. */
    record->Attached = 1;
    CHECK(RdcuLkServiceClose(lk) == RDCU_NC_OK);
    CHECK(activeSlot->CloseReqSeq == 0 && record->Attached == 0);

    record->Attached = 1;
    RdcuLkClose(lk);
    CHECK(record->Attached == 0 && activeSlot->State == RDCU_MBOX_PUBLISHED);
    Revoke();
    Retire();
}

static void TestStubPageBoundary(void)
{
    TEST_STORAGE *nearEnd;
    unsigned long end;

    Reset(2);
    PfwMboxInit(&PfwMailbox);
    storage.Stubs = PfwMailbox.Stubs;
    CHECK(Rdcu95HasResidentCallbacks(&mailbox));
    end = (unsigned long)testStorage + TEST_PAGE_BYTES;
    nearEnd = (TEST_STORAGE *)(end - sizeof(RDCU_MBOX) - offsetof(PFW_STUBS, Slot));
    *nearEnd = storage;
    CHECK(Rdcu95HasResidentCallbacks(&nearEnd->Mailbox));

    /* Leave a valid-looking header whose last entry crosses the page. */
    nearEnd = (TEST_STORAGE *)(end + 4 - sizeof(RDCU_MBOX) - offsetof(PFW_STUBS, Slot));
    *nearEnd = storage;
    CHECK(!Rdcu95HasResidentCallbacks(&nearEnd->Mailbox));
}

static unsigned admittedReceives;

static void RDCU95_API AdmittedReceive(void *context, const void *frame,
                                       unsigned long length, unsigned long flags)
{
    CHECK((RDCU_U32)context == activeSlot->Owner && frame == 0 && length == 0 && flags == 0);
    CHECK(allocations == 1 && !masked);
    ++admittedReceives;
}

static void LogCallbackWait(void *context)
{
    PFW_STUB_SLOT *record = &storage.Stubs.Slot[2];

    CHECK(!masked && drainAfter && record->Active == 1 && !record->Attached);
    CHECK(record->RealContext == context && (RDCU_U32)context == activeSlot->Owner);
    ++callbackLogs;
}

static void TestCallbackDrain(int clockRuns)
{
    RDCU_LK *lk;
    RDCU_MBOX_SLOT expected;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { sizeof(cb), 0, AdmittedReceive, 0, 0 };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    PFW_STUB_SLOT *record;
    unsigned waits = clockRuns ? 15 : 65540UL;

    Reset(2);
    PfwMboxInit(&PfwMailbox);
    storage.Stubs = PfwMailbox.Stubs;
    record = &storage.Stubs.Slot[2];
    Publish();
    lk = Start(2, 0);
    CHECK(RdcuLkReady(lk, &table));
    CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
    CHECK(activeSlot->OpenContext == record &&
          activeSlot->OpenCallbacks.Receive == storage.Stubs.Entry.Receive);
    CHECK(PfwStubEnter(record));
    expected = *activeSlot;
    callbackWaits = callbackLogs = admittedReceives = 0;
    drainAfter = waits;
    advanceClock = clockRuns;
    nowMs = 0xFFFFFFFEUL;
    Rdcu95DrainCallbacks(lk, LogCallbackWait, lk);
    CHECK(!masked && !drainAfter && callbackWaits == waits && callbackLogs == 1);
    CHECK(admittedReceives == 1 && !record->Attached && !record->Active);
    CHECK(!record->RealContext && !record->Real.Receive);
    storage.Stubs.Entry.Receive(record, 0, 0, 0);
    CHECK(admittedReceives == 1);

    CHECK(RdcuLkOrphan(lk));
    ++expected.CloseReqSeq;
    expected.Owner = ABANDONED;
    CHECK(memcmp(&expected, activeSlot, sizeof(expected)) == 0);
    CHECK(RdcuLkGone(lk) && !RdcuLkReady(lk, &table));
    RdcuLkClose(lk);
    CHECK(allocations == 0 && references == 2);
    Revoke();
    Retire();
    CHECK(activeSlot->OpenStatus == XHCI_CM_NET_E_STATE && references == 0);
    CHECK(activeSlot->CloseDoneSeq == expected.CloseReqSeq);
}

static void TestOrphanFailure(int noStubs, int ownerMismatch)
{
    RDCU_LK *lk;
    RDCU_MBOX_SLOT expected;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS cb = { sizeof(cb), 0, 0, 0, 0 };
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), XHCI_CM_NET_FRAME_STANDARD };
    long status;

    Reset(2);
    if (!noStubs) {
        PfwMboxInit(&PfwMailbox);
        storage.Stubs = PfwMailbox.Stubs;
    }
    Publish();
    lk = Start(2, 0);
    CHECK(RdcuLkReady(lk, &table));
    CHECK(RdcuLkServiceOpen(lk, &cb, lk, &cfg) == RDCU_NC_PENDING);
    Rdcu95DrainCallbacks(lk, LogCallbackWait, lk);
    if (ownerMismatch)
        activeSlot->Owner = (RDCU_U32)&storage;
    failOwnerWrite = !noStubs && !ownerMismatch;
    expected = *activeSlot;
    if (failOwnerWrite)
        ++expected.CloseReqSeq;
    CHECK(!RdcuLkOrphan(lk) && !failOwnerWrite);
    CHECK(memcmp(&expected, activeSlot, sizeof(expected)) == 0 && references == 2);
    activeSlot->Owner = (RDCU_U32)lk;
    Revoke();
    CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_STATE);
    RdcuLkClose(lk);
    Retire();
}

static void TestOrphanWithoutOpen(void)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;

    Reset(2);
    PfwMboxInit(&PfwMailbox);
    storage.Stubs = PfwMailbox.Stubs;
    Publish();
    lk = Start(2, 0);
    CHECK(RdcuLkReady(lk, &table));
    CHECK(RdcuLkOrphan(lk));
    CHECK(activeSlot->Owner == ABANDONED && !activeSlot->OpenReqSeq);
    CHECK(!activeSlot->CloseReqSeq && !closeReqReads);
    RdcuLkClose(lk);
    Revoke();
    Retire();
}

int main(void)
{
    TestClaimAndRequests();
    TestExclusiveClaim();
    TestRevoke();
    TestPendingOpenGenerationChange();
    TestClaimWindows();
    TestWait();
    TestOpenBackoff();
    TestStubDetach(0);
    TestStubDetach(1);
    TestDisconnectPaths();
    TestStubPageBoundary();
    TestCallbackDrain(1);
    TestCallbackDrain(0);
    TestOrphanFailure(0, 0);
    TestOrphanFailure(0, 1);
    TestOrphanFailure(1, 0);
    TestOrphanWithoutOpen();
    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
