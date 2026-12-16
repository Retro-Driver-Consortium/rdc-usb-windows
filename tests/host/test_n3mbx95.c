/* Drive the Windows 95 lookup against the rdcucm mailbox helpers.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/wdm/net/ndisn/rdcu_95_ndis.h"
#include "../../src/wdm/net/ndisn/rdcu_nc_lookup_95.h"
#include "../../src/wdm/net/ndisn/rdcu_95_vmm.h"
#include "../../src/wdm/net/ndisn/rdcu_nc_mbox.h"

#include "../../src/vxd/pfw/rdcu_pfw_mbox.h"

enum { BeforeClaim, AtClaim, BeforeReference, BeforeOpen, PendingOpen,
       ReplyDuringRevoke, BeforeClose, PendingClose, CloseReplyDuringRevoke,
       BeforeRelease, DuringRelease, AfterRelease };

static struct {
    unsigned long Prefix[0x2C / sizeof(unsigned long)];
    RDCU_MBOX *Box;
} ddb;

static struct {
    RDCU_MBOX Mailbox;
    PFW_STUBS Stubs;
} storage;

#define mailbox storage.Mailbox
#define ABANDONED 0xFFFFFFFFUL
static RDCU_MBOX_SLOT *slot;
static RDCU_MBOX_SLOT withdrawn;
static XHCI_CM_NET_INTERFACE published;
static XHCI_CM_NET_CALLBACKS callbacks;
static XHCI_CM_NET_CONFIG config;
static unsigned refs, masked, released, service, opens, closes;
static unsigned stateReads;
static unsigned receives, linkChanges, txCompletions, statsCalls;
static int abandoned, orphaning, readingStation, revokeInQuery;
static RDCU_LK *orphanInOpen;
static unsigned char *liveEdge;
static XHCI_CM_NET_CALLBACKS dpcCallbacks;
static void *dpcContext;
static unsigned long nowMs;
static int claimed;
static unsigned checks;
static int cut, priorClaim, lateClaim, bumpAtRevoke;
static volatile RDCU_U32 *revokeOnRead;

#define CHECK(expr) do { \
    ++checks; \
    if (!(expr)) { \
        printf("cut %d, line %d: %s\n", cut, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

void PfwStubInterleave(PFW_STUB_SLOT *record)
{
    CHECK(record == &storage.Stubs.Slot[0] && record->Active == 1);
}

static void RDCU95_API Receive(void *context, const void *frame,
                               unsigned long len, unsigned long flags)
{
    CHECK(liveEdge && context == liveEdge && len == 1 && flags == 0);
    CHECK(storage.Stubs.Slot[0].Active == 1);
    ++receives;
    *liveEdge = *(const unsigned char *)frame;
}

static void RDCU95_API LinkChange(void *context, unsigned char up)
{
    CHECK(liveEdge && context == liveEdge && up && storage.Stubs.Slot[0].Active == 1);
    ++linkChanges;
}

static void RDCU95_API TxDone(void *context, unsigned long count)
{
    CHECK(liveEdge && context == liveEdge && count == 3 && storage.Stubs.Slot[0].Active == 1);
    ++txCompletions;
}

static void RDCU95_API Stats(void *context, XHCI_CM_NET_STATS *stats)
{
    CHECK(liveEdge && context == liveEdge && stats && storage.Stubs.Slot[0].Active == 1);
    ++statsCalls;
}

static void FireCallbacks(void)
{
    unsigned char frame = 42;
    XHCI_CM_NET_STATS stats;

    dpcCallbacks.LinkChange(dpcContext, 1);
    dpcCallbacks.Receive(dpcContext, &frame, sizeof(frame), 0);
    dpcCallbacks.TxDone(dpcContext, 3);
    dpcCallbacks.Stats(dpcContext, &stats);
}

static void RDCU95_API CloseService(void *context)
{
    CHECK(context == &mailbox && service);
    service = 0;
    ++closes;
}

/* The host publishes on one thread. These are the platform word operations
 * needed by the real helpers. */
static RDCU_U32 cmMboxRead(volatile RDCU_U32 *field)
{
    return *field;
}

static RDCU_U32 cmMboxWrite(volatile RDCU_U32 *field, RDCU_U32 value)
{
    RDCU_U32 old = *field;

    *field = value;
    return old;
}

#include "../../src/wdm/cm/rdcu_cm_mbox.h"

static void Withdraw(void)
{
    if (service)
        CloseService(&mailbox);
    priorClaim = cmMboxRevoke(slot) == RDCU_MBOX_CLAIMED;
    withdrawn = *slot;
    if (bumpAtRevoke)
        cmMboxRevokedGeneration(slot);
}

static void RDCU95_API Reference(void *context)
{
    CHECK(context == &mailbox && masked);
    if (readingStation)
        CHECK(refs == (unsigned)(claimed ? 2 : 1));
    else
        CHECK(refs == 1 && claimed);
    ++refs;
}

static void RDCU95_API Dereference(void *context)
{
    CHECK(context == &mailbox && refs);
    if (readingStation) {
        CHECK(!masked && refs == (unsigned)(claimed ? 3 : 2));
        --refs;
        return;
    }
    CHECK(!service);
    if (abandoned) {
        CHECK((slot->State == RDCU_MBOX_CLAIMED ||
              (priorClaim && slot->State == RDCU_MBOX_REVOKED)) && !slot->Released);
        if (refs == 2) {
            CHECK(claimed);
            claimed = 0;
        } else
            CHECK(!claimed);
    }
    --refs;
}

static long RDCU95_API QueryStation(void *context, XHCI_CM_NET_INFO *info)
{
    CHECK(readingStation && !masked && context == &mailbox && info->Size == sizeof(*info));
    memset(info->Mac, 0, sizeof(info->Mac));
    info->Mac[0] = 2;
    info->Mac[5] = 42;
    if (revokeInQuery)
        Withdraw();
    return XHCI_CM_NET_OK;
}

static void ReadStation(RDCU_LK *lk, int valid)
{
    XHCI_CM_NET_INFO info;

    info.Size = sizeof(info);
    readingStation = 1;
    CHECK(Rdcu95QueryStation(lk, &info) == valid);
    if (valid)
        CHECK(info.Mac[0] == 2 && info.Mac[5] == 42);
    readingStation = 0;
}

static long RDCU95_API OpenService(void *context, const XHCI_CM_NET_CALLBACKS *cb,
                                   void *client, const XHCI_CM_NET_CONFIG *cfg)
{
    if (orphanInOpen) {
        /* Service has selected this Open and must recheck Owner on return. */
        orphaning = 1;
        CHECK(RdcuLkOrphan(orphanInOpen));
        orphaning = 0;
        orphanInOpen = NULL;
    }
    CHECK(context == &mailbox && claimed && refs == 2);
    CHECK(client == (liveEdge || abandoned ? (void *)&storage.Stubs.Slot[0] : (void *)&ddb));
    if (liveEdge || abandoned) {
        CHECK(storage.Stubs.Slot[0].Attached == (unsigned long)!abandoned);
        CHECK(cb->LinkChange == storage.Stubs.Entry.LinkChange &&
              cb->Receive == storage.Stubs.Entry.Receive &&
              cb->TxDone == storage.Stubs.Entry.TxDone &&
              cb->Stats == storage.Stubs.Entry.Stats);
        dpcCallbacks = *cb;
        dpcContext = client;
    }
    CHECK(cb->Size == sizeof(*cb) && cfg->MaxFrame == 1514 && !service);
    ++opens;
    service = 1;
    if (abandoned)
        FireCallbacks();
    return XHCI_CM_NET_OK;
}

static void Publish(void)
{
    CHECK(slot->State == RDCU_MBOX_EMPTY);
    cmMboxPublish(slot, &published);
}

static void ServiceRequests(void)
{
    cmMboxService(slot, OpenService, CloseService, &mailbox, &mailbox);
}

static int CanRetirePublication(void)
{
    return cmMboxCanEmpty(slot, (BOOLEAN)priorClaim);
}

static void RetirePublication(void)
{
    CHECK(slot->State == RDCU_MBOX_REVOKED && CanRetirePublication());
    cmMboxEmpty(slot);
}

unsigned RDCU95_CDECL Rdcu95VmmVersion(void) { return 0x0400; }

const void *RDCU95_CDECL Rdcu95GetDdb(const char *name)
{
    CHECK(strcmp(name, RDCU_MBOX_DDB_NAME) == 0);
    return &ddb;
}

void *RDCU95_CDECL Rdcu95Alloc(unsigned size) { return malloc(size); }
void RDCU95_CDECL Rdcu95Free(void *p, unsigned size) { (void)size; free(p); }
unsigned long RDCU95_CDECL Rdcu95NowMs(void) { return nowMs; }
void RDCU95_CDECL Rdcu95Wait(void) { CHECK(0); }

unsigned long RDCU95_CDECL Rdcu95Lock(void)
{
    unsigned long old = masked;

    masked = 1;
    return old;
}

void RDCU95_CDECL Rdcu95Unlock(unsigned long flags) { masked = (unsigned)flags; }

unsigned long RDCU95_CDECL Rdcu95Cas(volatile unsigned long *word,
                                    unsigned long expected, unsigned long value)
{
    unsigned long prior;
    int taking = word == &slot->State && expected == RDCU_MBOX_PUBLISHED &&
                 value == RDCU_MBOX_CLAIMED;

    /* A fresh discovery may attempt a claim after Released. Fields of
     * the old publication must stay untouched. */
    CHECK(masked && (!released || taking) && (!abandoned || taking || readingStation));
    if (word == &slot->Owner && value == ABANDONED) {
        CHECK(priorClaim || slot->State == RDCU_MBOX_CLAIMED);
        CHECK(*word == expected && !storage.Stubs.Slot[0].Attached && !storage.Stubs.Slot[0].Active);
        abandoned = 1;
    }
    if (taking && lateClaim) {
        CHECK(!claimed && slot->State == RDCU_MBOX_PUBLISHED);
        Withdraw();
        if (!bumpAtRevoke)
            cmMboxRevokedGeneration(slot);
        CHECK(CanRetirePublication());
        RetirePublication();
        ++refs;
        published.Header.Version = XHCI_CM_NET_VERSION;
        Publish();
        lateClaim = 0;
    }
    if (cut == DuringRelease && word == &slot->State &&
        expected == RDCU_MBOX_CLAIMED && value == RDCU_MBOX_PUBLISHED) {
        CHECK(refs == 1);
        Withdraw();
    }
    prior = *word;
    if (prior == expected && value != expected)
        *word = value;
    if (word == revokeOnRead) {
        CHECK(expected == 0 && value == 0);
        revokeOnRead = NULL;
        Withdraw();
    }
    if (taking && prior == expected) {
        CHECK(!claimed && refs == 1);
        released = 0;
        claimed = 1;
        if (cut == AtClaim)
            Withdraw();
    } else if (cut == BeforeReference && claimed && refs == 1 &&
               word == &slot->State && value == 0 && slot->Owner == 0 &&
               prior == RDCU_MBOX_CLAIMED) {
        /* Let the header be read before revoking on the final State check. */
        if (++stateReads == 2) {
            stateReads = 0;
            Withdraw();
        }
    } else if (word == &slot->Released) {
        CHECK(prior == 0 && expected == 0 && value == 1);
        CHECK(priorClaim && refs == 1 && claimed && !service);
        CHECK(slot->OpenReqSeq == withdrawn.OpenReqSeq &&
              slot->OpenDoneSeq == withdrawn.OpenDoneSeq &&
              slot->OpenStatus == withdrawn.OpenStatus &&
              slot->CloseReqSeq == withdrawn.CloseReqSeq &&
              slot->CloseDoneSeq == withdrawn.CloseDoneSeq);
        released = 1;
        claimed = 0;
    } else if (word == &slot->State && value == RDCU_MBOX_PUBLISHED) {
        CHECK(refs == 1 && claimed && !service);
        if (prior == expected)
            claimed = 0;
    } else if (word == &slot->OpenReqSeq || word == &slot->CloseReqSeq) {
        if (value != expected) {
            CHECK(prior == expected && value == prior + 1 &&
                  slot->State == RDCU_MBOX_CLAIMED);
            if (orphaning && word == &slot->CloseReqSeq)
                CHECK(!storage.Stubs.Slot[0].Attached);
        }
    }
    return prior;
}

static RDCU_LK *Start(void)
{
    RDCU_LK *lk;

    CHECK(RdcuLkOpen(0, 0, &lk) == RDCU_NC_OK);
    return lk;
}

static void Init(void)
{
    memset(&storage, 0, sizeof(storage));
    memset(&callbacks, 0, sizeof(callbacks));
    mailbox.Magic = RDCU_MBOX_MAGIC;
    mailbox.Version = RDCU_MBOX_VERSION;
    mailbox.Size = sizeof(mailbox);
    mailbox.Slots = RDCU_MBOX_SLOTS;
    ddb.Box = &mailbox;
    slot = cmMboxSlot(&mailbox, 0);
    CHECK(slot == &mailbox.Slot[0]);
    published.Header.Context = &mailbox;
    published.Header.Version = 0;
    published.Header.InterfaceReference = Reference;
    published.Header.InterfaceDereference = Dereference;
    published.QueryInfo = QueryStation;
    callbacks.Size = sizeof(callbacks);
    config.Size = sizeof(config);
    config.MaxFrame = 1514;
    CHECK(!refs && !service && !claimed && !masked);
    released = opens = closes = stateReads = abandoned = 0;
    nowMs = 0;
    slot->OpenReqSeq = slot->OpenDoneSeq = 27;
    slot->CloseReqSeq = slot->CloseDoneSeq = 51;
    ++refs;
    Publish();
}

static void Retire(void)
{
    if (!bumpAtRevoke)
        cmMboxRevokedGeneration(slot);
    if (slot->Owner == ABANDONED)
        CHECK(priorClaim && !slot->Released && refs == 2 && claimed && !service);
    CHECK(CanRetirePublication());
    RetirePublication();
    CHECK(!refs && !claimed && !service && !slot->Released);
    CHECK(slot->State == RDCU_MBOX_EMPTY && slot->OpenReqSeq == slot->OpenDoneSeq &&
          slot->CloseReqSeq == slot->CloseDoneSeq);
}

/* Exercise every revoke position in the claimant model, including the
 * interval between the State exchange and Generation bump. */
static void TestWithdrawal(int point)
{
    RDCU_LK *lk;
    XHCI_CM_NET_INTERFACE table;
    RDCU_MBOX_SLOT afterRelease;
    long status = 99;

    cut = point;
    Init();
    lk = Start();
    if (point == BeforeClaim)
        Withdraw();
    CHECK((RdcuLkReady(lk, &table) != 0) == (point >= BeforeOpen));
    if (point >= BeforeOpen) {
        if (point == BeforeOpen)
            Withdraw();
        CHECK(RdcuLkServiceOpen(lk, &callbacks, &ddb, &config) == RDCU_NC_PENDING);
        if (point > BeforeOpen)
            CHECK(slot->OpenReqSeq == 28 && !RdcuLkServiceDone(lk, &status));
        if (point == PendingOpen || point == ReplyDuringRevoke) {
            if (point == ReplyDuringRevoke) {
                ServiceRequests();
                revokeOnRead = &slot->OpenDoneSeq;
            } else {
                Withdraw();
            }
        }
        if (point < BeforeClose) {
            CHECK(slot->OpenReqSeq == (point == BeforeOpen ? 27UL : 28UL));
            if (point != ReplyDuringRevoke) {
                CHECK(!CanRetirePublication());
                nowMs += 2000;
                CHECK(RdcuLkGone(lk) && refs == 2 && !slot->Released);
                CHECK(!CanRetirePublication());
            }
            CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_E_STATE);
        } else {
            ServiceRequests();
            CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
        }

        if (point == BeforeClose)
            Withdraw();
        if (point <= BeforeClose) {
            CHECK(RdcuLkServiceClose(lk) == RDCU_NC_OK && slot->CloseReqSeq == 51);
        } else {
            CHECK(RdcuLkServiceClose(lk) == RDCU_NC_PENDING);
            CHECK(!RdcuLkServiceDone(lk, &status) && slot->CloseReqSeq == 52);
            if (point == PendingClose) {
                /* Pause a selected Close after rundown and before its ack. */
                CloseService(&mailbox);
                CHECK(!RdcuLkServiceDone(lk, &status));
                Withdraw();
            } else {
                ServiceRequests();
            }
            if (point == CloseReplyDuringRevoke)
                revokeOnRead = &slot->CloseDoneSeq;
            CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
            if (point == BeforeRelease)
                Withdraw();
        }
    }
    if (released) {
        afterRelease = *slot;
        CHECK(!RdcuLkReady(lk, &table) && RdcuLkGone(lk));
        CHECK(RdcuLkServiceClose(lk) == RDCU_NC_OK);
        CHECK(RdcuLkServiceDone(lk, &status) && status == XHCI_CM_NET_OK);
        CHECK(memcmp(&afterRelease, slot, sizeof(afterRelease)) == 0);
    }
    RdcuLkClose(lk);
    if (point == AfterRelease && slot->State == RDCU_MBOX_PUBLISHED)
        Withdraw();
    CHECK((released != 0) == (point != BeforeClaim && point != AfterRelease));
    CHECK(opens == closes);
    Retire();
    if (point == PendingOpen)
        CHECK(slot->OpenStatus == XHCI_CM_NET_E_STATE);
}

static void TestReuse(void)
{
    RDCU_LK *first, *second;
    XHCI_CM_NET_INTERFACE table;
    long status;

    cut = AfterRelease;
    Init();
    first = Start();
    second = Start();
    lateClaim = 1;
    CHECK(RdcuLkReady(first, &table) && table.Header.Version == XHCI_CM_NET_VERSION);
    CHECK(!RdcuLkReady(second, &table) && refs == 2);
    CHECK(RdcuLkServiceOpen(first, &callbacks, &ddb, &config) == RDCU_NC_PENDING);
    Withdraw();
    CHECK(RdcuLkServiceDone(first, &status) && status == XHCI_CM_NET_E_STATE);
    Retire();
    ++refs;
    Publish();
    CHECK(RdcuLkReady(first, &table) && !RdcuLkGone(first));
    CHECK(!RdcuLkReady(second, &table));
    CHECK(RdcuLkServiceOpen(first, &callbacks, &ddb, &config) == RDCU_NC_PENDING);
    CHECK(slot->OpenReqSeq == 29 && slot->OpenDoneSeq == 28 && opens == 0);
    ServiceRequests();
    CHECK(RdcuLkServiceDone(first, &status) && status == XHCI_CM_NET_OK);
    CHECK(RdcuLkServiceClose(first) == RDCU_NC_PENDING);
    ServiceRequests();
    CHECK(RdcuLkServiceDone(first, &status) && status == XHCI_CM_NET_OK);
    RdcuLkClose(first);
    CHECK(slot->State == RDCU_MBOX_PUBLISHED && opens == 1 && closes == 1);
    /* Another owner can claim the same publication after a normal release. */
    CHECK(RdcuLkReady(second, &table));
    RdcuLkClose(second);
    Withdraw();
    Retire();
}

enum { UnansweredClose, SelectedOpen, UnselectedOpen, AlreadyRevoked, LiveOpen };

/* The publisher selects an Open before Halt and may finish that call after
 * the claimant has transferred the reference. Subsequent work skips any
 * outstanding request and ends service before the ordinal can be reused. */
static void TestOrphan(int scenario)
{
    RDCU_LK *oldAdapter, *newAdapter;
    XHCI_CM_NET_INTERFACE table;
    XHCI_CM_NET_CALLBACKS selectedCallbacks;
    void *selectedContext;
    RDCU_MBOX_SLOT expected;
    PFW_STUB_SLOT record;
    unsigned expectedCalls = 0;
    long status;

    cut = PendingClose;
    Init();
    PfwMboxInit(&PfwMailbox);
    storage.Stubs = PfwMailbox.Stubs;
    liveEdge = malloc(1);
    CHECK(liveEdge != NULL);
    receives = linkChanges = txCompletions = statsCalls = 0;
    callbacks.LinkChange = LinkChange;
    callbacks.Receive = Receive;
    callbacks.TxDone = TxDone;
    callbacks.Stats = Stats;
    oldAdapter = Start();
    newAdapter = Start();
    CHECK(oldAdapter != newAdapter && RdcuLkReady(oldAdapter, &table));
    CHECK(!RdcuLkReady(newAdapter, &table));
    CHECK(RdcuLkServiceOpen(oldAdapter, &callbacks, liveEdge, &config) == RDCU_NC_PENDING);
    selectedCallbacks = slot->OpenCallbacks;
    selectedContext = slot->OpenContext;
    if (scenario == UnansweredClose || scenario == AlreadyRevoked || scenario == LiveOpen) {
        ServiceRequests();
        CHECK(RdcuLkServiceDone(oldAdapter, &status) && status == XHCI_CM_NET_OK);
        FireCallbacks();
        expectedCalls = 1;
        CHECK(*liveEdge == 42);
        if (scenario != LiveOpen)
            CHECK(RdcuLkServiceClose(oldAdapter) == RDCU_NC_PENDING);
    }
    if (scenario != LiveOpen)
        CHECK(!RdcuLkServiceDone(oldAdapter, &status));
    if (scenario == AlreadyRevoked) {
        Withdraw();
        CHECK(!CanRetirePublication());
    }
    expected = *slot;
    if (scenario == SelectedOpen) {
        orphanInOpen = oldAdapter;
        ServiceRequests();
        CHECK(!orphanInOpen && service && opens == 1);
    } else {
        orphaning = 1;
        CHECK(RdcuLkOrphan(oldAdapter));
        orphaning = 0;
    }
    expected.Owner = ABANDONED;
    if (scenario == SelectedOpen || scenario == UnselectedOpen || scenario == LiveOpen)
        ++expected.CloseReqSeq;
    memset(&record, 0, sizeof(record));
    CHECK(!storage.Stubs.Slot[0].Attached && !storage.Stubs.Slot[0].Active);
    RdcuLkClose(oldAdapter);
    CHECK(refs == 2 && !slot->Released && memcmp(&expected, slot, sizeof(expected)) == 0);
    CHECK(memcmp(&record, &storage.Stubs.Slot[0], sizeof(record)) == 0);
    free(liveEdge);
    liveEdge = NULL;

    if (scenario == UnselectedOpen) {
        dpcCallbacks = selectedCallbacks;
        dpcContext = selectedContext;
    }
    FireCallbacks();
    CHECK(receives == expectedCalls && linkChanges == expectedCalls &&
          txCompletions == expectedCalls && statsCalls == expectedCalls);

    if (scenario != AlreadyRevoked) {
        CHECK(cmMboxAbandoned(slot) && slot->State == RDCU_MBOX_CLAIMED);
        ServiceRequests();
        CHECK(closes == 0 && opens == (unsigned)(scenario != UnselectedOpen));
        CHECK(memcmp(&expected, slot, sizeof(expected)) == 0);
        if (scenario != UnansweredClose)
            Withdraw();
    }
    if (scenario == UnansweredClose) {
        CHECK(!RdcuLkReady(newAdapter, &table));
        ReadStation(newAdapter, 1);
        CHECK(refs == 2 && slot->State == RDCU_MBOX_CLAIMED &&
              slot->Owner == ABANDONED && slot->CloseDoneSeq != slot->CloseReqSeq);
        CloseService(&mailbox);
        cmMboxRetireClaim(slot);
        cmMboxWrite(&slot->State, RDCU_MBOX_PUBLISHED);
        CHECK(refs == 1 && slot->Generation == expected.Generation);
    } else {
        CHECK(slot->State == RDCU_MBOX_REVOKED && slot->Owner == ABANDONED &&
              !slot->Released && refs == 2 && !service);
        Retire();
    }
    CHECK(opens == closes && closes == (unsigned)(scenario != UnselectedOpen));
    CHECK(slot->CloseDoneSeq == expected.CloseReqSeq);
    if (scenario == SelectedOpen || scenario == UnselectedOpen)
        CHECK(slot->OpenStatus == XHCI_CM_NET_E_STATE);

    abandoned = 0;
    if (scenario != UnansweredClose) {
        ++refs;
        Publish();
    }
    CHECK(!slot->Owner);
    CHECK(RdcuLkReady(newAdapter, &table) && slot->Owner == (RDCU_U32)newAdapter);
    if (scenario == UnansweredClose)
        ReadStation(newAdapter, 1);
    liveEdge = malloc(1);
    CHECK(liveEdge != NULL);
    CHECK(RdcuLkServiceOpen(newAdapter, &callbacks, liveEdge, &config) == RDCU_NC_PENDING);
    CHECK(slot->OpenReqSeq == expected.OpenReqSeq + 1);
    ServiceRequests();
    CHECK(RdcuLkServiceDone(newAdapter, &status) && status == XHCI_CM_NET_OK);
    CHECK(RdcuLkServiceClose(newAdapter) == RDCU_NC_PENDING);
    CHECK(slot->CloseReqSeq == expected.CloseReqSeq + 1);
    ServiceRequests();
    CHECK(RdcuLkServiceDone(newAdapter, &status) && status == XHCI_CM_NET_OK);
    RdcuLkClose(newAdapter);
    free(liveEdge);
    liveEdge = NULL;
    Withdraw();
    Retire();
}

static void TestStationRevoke(void)
{
    RDCU_LK *lk;

    cut = BeforeClaim;
    Init();
    lk = Start();
    revokeInQuery = 1;
    ReadStation(lk, 0);
    revokeInQuery = 0;
    CHECK(refs == 1 && slot->State == RDCU_MBOX_REVOKED);
    RdcuLkClose(lk);
    Retire();
}

int main(void)
{
    int point;

    for (bumpAtRevoke = 0; bumpAtRevoke <= 1; ++bumpAtRevoke) {
        for (point = BeforeClaim; point <= AfterRelease; ++point)
            TestWithdrawal(point);
        TestReuse();
        for (point = UnansweredClose; point <= LiveOpen; ++point)
            TestOrphan(point);
        TestStationRevoke();
    }
    printf("test_n3mbx95: %u checks, 0 failures\n", checks);
    return 0;
}
