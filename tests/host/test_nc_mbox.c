/* Enumerate scheduler steps of the two sides of one native mailbox slot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_harness.h"
#include "xhci_types.h"

typedef struct {
    USHORT Size, Version;
    PVOID Context;
    VOID (*InterfaceReference)(PVOID);
    VOID (*InterfaceDereference)(PVOID);
} INTERFACE;

#undef XHCI_HOST_TEST
#include "../wdm/net/ndisn/rdcu_nc_mbox.h"

enum { Observe, Claim, ReadTable, TakeReference, PostOpen, WaitOpen,
       PostClose, WaitClose, Dereference, Release, Signal, Finished };
enum { Publish, Running, Withdraw, Bump, Drain, MailboxWait, Delete, Done };
enum { ServiceRequests, WithdrawOrTimeOut, RaceOpen, RaceClose };
enum { TwoOwners = 1, ClaimWindow = 2, ReleaseFirst = 4, RevokeFirst = 8,
       Unclaimed = 16, Republished = 32, LocalClose = 64, AbandonedOpen = 128,
       LateClaim = 256, ClaimCollision = 512, TimedOut = 1024,
       LateEmpty = 2048, FailedOpen = 4096, ClosePending = 8192, Reclaimed = 16384,
       AbandonClaimed = 32768, AbandonRevoked = 65536, AbandonDuringOpen = 131072,
       AbandonDuringClose = 262144, AbandonAfterTimeout = 524288,
       AbandonSecondRound = 1048576 };
#define BASE_COVERAGE (TwoOwners | ClaimWindow | ReleaseFirst | RevokeFirst | \
    Unclaimed | Republished | LocalClose | AbandonedOpen | LateClaim | \
    ClaimCollision | TimedOut | LateEmpty | FailedOpen | ClosePending | Reclaimed)
#define ABANDON_COVERAGE (AbandonClaimed | AbandonRevoked | AbandonDuringOpen | AbandonDuringClose | \
    AbandonAfterTimeout | AbandonSecondRound)

typedef struct {
    ULONG Step, Generation, Seq, ObservedRound;
    int HasClaim, HasRef, LocalClose, Revoked, PostedClose;
} CLAIMANT;

typedef struct {
    RDCU_MBOX Box;
    CLAIMANT Client[2];
    int Step, Round, Service, PriorClaim, PublishRef, Refs, Owner;
    int LastRelease, ClaimsInRound, OpenCalls, CloseCalls;
    int CloseForwards;
    LONG OpenResult;
} MODEL;

static MODEL *Now;
static int abandon(MODEL *m, int id);
static int AbandonInOpen, AbandonInClose;
static volatile RDCU_U32 *AbandonBeforeRequest;
static int CheckNoRequestRead;
static unsigned Coverage;
static unsigned States;
static unsigned Checks;
typedef struct _VISIT {
    struct _VISIT *Next;
    unsigned long Hash;
    MODEL Model;
} VISIT;
static VISIT *Visited[4096];

static RDCU_U32 cmMboxRead(volatile RDCU_U32 *field)
{
    if (CheckNoRequestRead) {
        RDCU_MBOX_SLOT *s = &Now->Box.Slot[0];

        CHECK(field != &s->OpenReqSeq && field != &s->CloseReqSeq,
              "a slot abandoned at entry is skipped before inspecting requests");
    }
    if (field == AbandonBeforeRequest) {
        AbandonBeforeRequest = NULL;
        CHECK(abandon(Now, Now->Owner), "claimant abandons just before request selection");
    }
    return *field;
}

static RDCU_U32 cmMboxWrite(volatile RDCU_U32 *field, RDCU_U32 value)
{
    RDCU_MBOX_SLOT *slot = &Now->Box.Slot[0];
    RDCU_U32 old = *field;

    if (field == &slot->OpenDoneSeq && old != value) {
        CHECK(slot->OpenStatus == (slot->State == RDCU_MBOX_REVOKED
                  ? XHCI_CM_NET_E_STATE : Now->OpenResult),
              "OpenStatus is visible before its sequence acknowledgement");
    }
    if (field == &slot->CloseDoneSeq) {
        CHECK(!Now->Service, "service is closed before acknowledging Close");
    }
    if (field == &slot->State && value == RDCU_MBOX_EMPTY) {
        CHECK(!slot->Released && !slot->Owner && !Now->PublishRef,
              "clear release and owner and drop references before EMPTY");
    }
    *field = value;
    return old;
}

#include "../wdm/cm/rdcu_cm_mbox.h"

static RDCU_MBOX *lookup(MODEL *m)
{
    return &m->Box;
}

static RDCU_MBOX_SLOT *slot_of(MODEL *m)
{
    return cmMboxSlot(lookup(m), 0);
}

static void reference(PVOID context)
{
    CHECK(context == (PVOID)1 && Now->PublishRef, "reference a live table");
    Now->Refs++;
}

static void dereference(PVOID context)
{
    CHECK(context == (PVOID)1 && Now->PublishRef && Now->Refs != 0,
          "dereference a live table");
    Now->Refs--;
    if (!Now->Refs) {
        CHECK(Now->Owner == -1 && !Now->Service, "publisher drops after claimant and service");
        Now->PublishRef = 0;
    }
}

static LONG NTAPI open_request(PVOID context, const XHCI_CM_NET_CALLBACKS *cb,
                                PVOID client, const XHCI_CM_NET_CONFIG *cfg)
{
    CLAIMANT *c = &Now->Client[Now->Owner < 0 ? 0 : Now->Owner];
    CHECK(Now->Owner >= 0 && (c->Step == WaitOpen || c->Step == WaitClose) && c->HasRef &&
          (c->Step == WaitClose || c->Seq == slot_of(Now)->OpenReqSeq) && !Now->Service &&
          context == (PVOID)1 && client == (PVOID)(ULONG_PTR)(Now->Owner + 1) &&
          cb->Size == sizeof(*cb) && cfg->MaxFrame == 1514,
          "open runs once with the posting claimant's inputs");
    Now->OpenResult = Now->Owner == 0 ? XHCI_CM_NET_OK : XHCI_CM_NET_E_BUSY;
    Now->Service = Now->OpenResult == XHCI_CM_NET_OK;
    Now->OpenCalls++;
    if (AbandonInOpen) {
        AbandonInOpen = 0;
        Coverage |= AbandonDuringOpen;
        CHECK(abandon(Now, Now->Owner), "the Open callback still has a claimant to abandon");
    }
    return Now->OpenResult;
}

static VOID NTAPI close_request(PVOID context)
{
    CHECK(context == (PVOID)1, "close reaches the mailbox session");
    if (AbandonInClose) {
        AbandonInClose = 0;
        Coverage |= AbandonDuringClose;
        CHECK(abandon(Now, Now->Owner), "the Close callback still has a claimant to abandon");
    }
    if (Now->Service) {
        Now->Service = 0;
        Now->CloseCalls++;
        if (Now->Owner >= 0) {
            Now->CloseForwards++;
        }
    }
}

static int exchange_state(RDCU_MBOX_SLOT *s, ULONG old, ULONG next)
{
    if (cmMboxRead(&s->State) != old) {
        return 0;
    }
    cmMboxWrite(&s->State, next);
    return 1;
}

static int claimant(MODEL *m, int id, int cancelOpen)
{
    CLAIMANT *c = &m->Client[id];
    RDCU_MBOX_SLOT *s = slot_of(m);
    ULONG state = cmMboxRead(&s->State);

    if (cancelOpen) {
        if (c->Step != WaitOpen || state != RDCU_MBOX_CLAIMED ||
            cmMboxRead(&s->OpenDoneSeq) == c->Seq) {
            return 0;
        }
        Coverage |= ClosePending;
        c->Step = PostClose;
    }
    switch (c->Step) {
    case Observe:
        if (state != RDCU_MBOX_PUBLISHED) {
            return 0;
        }
        c->ObservedRound = (ULONG)m->Round;
        c->Step = Claim;
        return 1;
    case Claim:
        if (!exchange_state(s, RDCU_MBOX_PUBLISHED, RDCU_MBOX_CLAIMED)) {
            if (state == RDCU_MBOX_CLAIMED) {
                Coverage |= ClaimCollision;
            }
            c->Step = Observe;
            return 1;
        }
        CHECK(m->Owner == -1 && m->PublishRef, "claim is exclusive");
        if (m->LastRelease >= 0 && m->LastRelease != id) {
            Coverage |= TwoOwners;
        }
        if (c->ObservedRound != (ULONG)m->Round) {
            Coverage |= LateClaim;
        }
        if (c->Revoked) {
            Coverage |= Reclaimed;
        }
        m->ClaimsInRound++;
        m->Owner = id;
        c->HasClaim = 1;
        c->PostedClose = 0;
        cmMboxWrite(&s->Owner, (ULONG)(id + 1));
        c->Step = ReadTable;
        return 1;
    case ReadTable:
        if (state == RDCU_MBOX_REVOKED) {
            Coverage |= ClaimWindow;
            c->Step = Signal;
        } else {
            CHECK(m->PublishRef, "only a successful claimant reads the table");
            c->Generation = cmMboxRead(&s->Generation);
            CHECK(s->Table.Header.InterfaceReference == reference, "table is populated");
            c->Step = TakeReference;
        }
        return 1;
    case TakeReference:
        /* Revoke may have run after ReadTable, before InterfaceReference. */
        if (state == RDCU_MBOX_REVOKED) {
            Coverage |= ClaimWindow;
        }
        s->Table.Header.InterfaceReference(s->Table.Header.Context);
        c->HasRef = 1;
        c->Step = PostOpen;
        return 1;
    case PostOpen:
        if (state == RDCU_MBOX_REVOKED) {
            c->Step = PostClose;
            return 1;
        }
        s->OpenCallbacks.Size = sizeof(s->OpenCallbacks);
        s->OpenConfig.MaxFrame = 1514;
        s->OpenContext = (PVOID)(ULONG_PTR)(id + 1);
        c->Seq = cmMboxRead(&s->OpenReqSeq) + 1UL;
        CHECK(c->Seq != cmMboxRead(&s->OpenDoneSeq), "new Open has no stale ack");
        cmMboxWrite(&s->OpenReqSeq, c->Seq);
        c->Step = WaitOpen;
        return 1;
    case WaitOpen:
        if (state == RDCU_MBOX_REVOKED) {
            if (cmMboxRead(&s->OpenDoneSeq) != c->Seq) {
                Coverage |= AbandonedOpen;
            }
        } else if (cmMboxRead(&s->OpenDoneSeq) != c->Seq) {
            return 0;
        } else {
            CHECK(c->Generation == cmMboxRead(&s->Generation) &&
                  s->OpenStatus == (id == 0 ? XHCI_CM_NET_OK : XHCI_CM_NET_E_BUSY),
                  "Open acknowledgement belongs to the current generation");
            if (s->OpenStatus != XHCI_CM_NET_OK) {
                Coverage |= FailedOpen;
                c->Step = Dereference;
                return 1;
            }
        }
        c->Step = PostClose;
        return 1;
    case PostClose:
        if (state == RDCU_MBOX_REVOKED) {
            c->Step = Dereference;
            c->LocalClose = 1;
        } else {
            c->Seq = cmMboxRead(&s->CloseReqSeq) + 1UL;
            CHECK(c->Seq != cmMboxRead(&s->CloseDoneSeq), "new Close has no stale ack");
            cmMboxWrite(&s->CloseReqSeq, c->Seq);
            c->PostedClose = 1;
            c->Step = WaitClose;
        }
        return 1;
    case WaitClose:
        if (state == RDCU_MBOX_REVOKED) {
            if (cmMboxRead(&s->CloseDoneSeq) != c->Seq) {
                Coverage |= LocalClose;
            }
            c->LocalClose = 1;
        } else if (cmMboxRead(&s->CloseDoneSeq) != c->Seq) {
            return 0;
        }
        CHECK(!m->Service, "Close completion fences callbacks");
        c->Step = Dereference;
        return 1;
    case Dereference:
        CHECK(c->HasRef && m->PublishRef, "client never dereferences a withdrawn table");
        s->Table.Header.InterfaceDereference(s->Table.Header.Context);
        c->HasRef = 0;
        c->Step = Release;
        return 1;
    case Release:
        if (!exchange_state(s, RDCU_MBOX_CLAIMED, RDCU_MBOX_PUBLISHED)) {
            CHECK(state == RDCU_MBOX_REVOKED, "failed release CAS observes revoke");
            Coverage |= RevokeFirst;
            c->Step = Signal;
            return 1;
        }
        CHECK(!m->Service && !c->LocalClose, "a normal release has drained the service");
        m->LastRelease = id;
        break;
    case Signal:
        CHECK(state == RDCU_MBOX_REVOKED && !cmMboxRead(&s->Released) &&
              !c->HasRef, "one release signal, only after revoke and dereference");
        cmMboxWrite(&s->Released, 1);
        if (!m->Round) {
            c->Revoked = 1;
            c->LocalClose = 0;
            m->Owner = -1;
            c->HasClaim = 0;
            c->Step = Observe;
            return 1;
        }
        break;
    default:
        return 0;
    }
    m->Owner = -1;
    c->HasClaim = 0;
    c->Step = Finished;
    return 1;
}

static int abandon(MODEL *m, int id)
{
    CLAIMANT *c;
    RDCU_MBOX_SLOT *s;

    if (id < 0 || !m->Client[id].HasClaim || !m->Client[id].HasRef) {
        return 0;
    }
    c = &m->Client[id];
    s = slot_of(m);
    CHECK(m->Owner == id && !s->Released && m->Refs == 2,
          "abandon transfers the claim reference without a release signal");
    if (s->State == RDCU_MBOX_CLAIMED) {
        Coverage |= AbandonClaimed;
        if (!c->PostedClose) {
            c->Step = PostClose;
            claimant(m, id, 0);
        }
    } else {
        CHECK(s->State == RDCU_MBOX_REVOKED, "the held slot is claimed or revoked");
        Coverage |= AbandonRevoked;
    }
    if (m->Step == MailboxWait) {
        Coverage |= AbandonAfterTimeout;
    }
    if (m->Round == 1) {
        Coverage |= AbandonSecondRound;
    }
    c->HasClaim = c->HasRef = 0;
    c->Step = Finished;
    m->Owner = -1;
    cmMboxWrite(&s->Owner, 0xFFFFFFFFUL);
    return 1;
}

static int publisher(MODEL *m, int action)
{
    RDCU_MBOX_SLOT *s = slot_of(m);
    XHCI_CM_NET_INTERFACE table;
    ULONG prior;
    ULONG generation = cmMboxRead(&s->Generation);

    switch (m->Step) {
    case Publish:
        memset(&table, 0, sizeof(table));
        table.Header.Context = (PVOID)1;
        table.Header.InterfaceReference = reference;
        table.Header.InterfaceDereference = dereference;
        m->PublishRef = m->Refs = 1;
        cmMboxPublish(s, &table);
        CHECK(s->Generation == generation + 1UL, "publish advances generation");
        if (m->Round) {
            Coverage |= Republished;
        }
        m->Step = Running;
        return 1;
    case Running:
        if (action != WithdrawOrTimeOut) {
            if (s->State != RDCU_MBOX_CLAIMED || cmMboxAbandoned(s) ||
                (s->OpenReqSeq == s->OpenDoneSeq && s->CloseReqSeq == s->CloseDoneSeq) ||
                (action == RaceOpen && s->OpenReqSeq == s->OpenDoneSeq) ||
                (action == RaceClose && s->CloseReqSeq == s->CloseDoneSeq)) {
                return 0;
            }
            AbandonInOpen = action == RaceOpen;
            AbandonInClose = action == RaceClose;
            cmMboxService(s, open_request, close_request, (PVOID)1, (PVOID)1);
            CHECK(!AbandonInOpen && !AbandonInClose, "the selected callback ran");
            AbandonInOpen = AbandonInClose = 0;
            return 1;
        }
        if (m->Service) {
            close_request((PVOID)1);
        }
        m->Step = Withdraw;
        return 1;
    case Withdraw:
        prior = cmMboxRevoke(s);
        m->PriorClaim = prior == RDCU_MBOX_CLAIMED;
        if (!m->ClaimsInRound) {
            Coverage |= Unclaimed;
        }
        if (!m->PriorClaim && m->LastRelease >= 0) {
            Coverage |= ReleaseFirst;
        }
        m->Step = Bump;
        return 1;
    case Bump:
        cmMboxRevokedGeneration(s);
        CHECK(s->Generation == generation + 1UL, "revoke advances generation");
        m->Step = Drain;
        return 1;
    case Drain:
        if (action == WithdrawOrTimeOut) {
            if (cmMboxCanEmpty(s, (BOOLEAN)m->PriorClaim)) {
                return 0;
            }
            Coverage |= TimedOut;
            m->Step = MailboxWait;
            return 1;
        }
        /* fall through */
    case MailboxWait:
        if (!cmMboxCanEmpty(s, (BOOLEAN)m->PriorClaim)) {
            return 0;
        }
        if (m->Step == MailboxWait) {
            Coverage |= LateEmpty;
        }
        cmMboxEmpty(s);
        m->Step = Delete;
        return 1;
    case Delete:
        CHECK(!m->Refs && !m->PublishRef && m->Owner == -1,
              "PDO deletion follows the final possible table access");
        m->LastRelease = -1;
        m->ClaimsInRound = 0;
        m->Step = m->Round++ == 0 ? Publish : Done;
        return 1;
    default:
        return 0;
    }
}

static void check_invariants(MODEL *m)
{
    RDCU_MBOX_SLOT *s = slot_of(m);
    CLAIMANT *a = &m->Client[0], *b = &m->Client[1];

    CHECK(!s->Released || s->State == RDCU_MBOX_REVOKED, "Released belongs only to REVOKED");
    CHECK(m->Refs == m->PublishRef + a->HasRef + b->HasRef + cmMboxAbandoned(s),
          "all references accounted for");
    CHECK(a->HasClaim + b->HasClaim <= 1, "one claimant at a time");
    CHECK(m->PublishRef || (!a->HasClaim && !b->HasClaim), "pending reference pins table");
    CHECK(s->State != RDCU_MBOX_REVOKED || !m->Service, "service stopped before revoke");
    CHECK(s->State != RDCU_MBOX_EMPTY ||
          (s->OpenDoneSeq == s->OpenReqSeq && s->CloseDoneSeq == s->CloseReqSeq),
          "empty slot has no abandoned work");
}

static void schedule(const MODEL *input, int allowAbandon)
{
    MODEL m;
    int actor, moved, progress = 0;
    const unsigned char *bytes = (const unsigned char *)input;
    unsigned long hash = 2166136261UL;
    unsigned int i;
    unsigned long index;
    VISIT *entry;

    /* Fold identical states reached through different schedules. */
    for (i = 0; i < sizeof(*input); i++) {
        hash = ((hash ^ bytes[i]) * 16777619UL) & 0xFFFFFFFFUL;
    }
    index = hash % (sizeof(Visited) / sizeof(Visited[0]));
    for (entry = Visited[index]; entry != NULL; entry = entry->Next) {
        if (entry->Hash == hash && memcmp(&entry->Model, input, sizeof(*input)) == 0) {
            return;
        }
    }
    entry = (VISIT *)malloc(sizeof(*entry));
    if (entry == NULL) {
        exit(2);
    }
    entry->Hash = hash;
    memcpy(&entry->Model, input, sizeof(*input));
    entry->Next = Visited[index];
    Visited[index] = entry;
    States++;
    check_invariants((MODEL *)input);
    for (actor = 0; actor != 10; actor++) {
        memcpy(&m, input, sizeof(m));
        Now = &m;
        if (actor < 4) {
            moved = claimant(&m, actor % 2, actor >= 2);
        } else if (actor < 6) {
            moved = allowAbandon && abandon(&m, actor - 4);
        } else {
            int action = actor - 6;
            moved = (allowAbandon || (action != RaceOpen && action != RaceClose)) &&
                (action == ServiceRequests || m.Step == Running ||
                     (action == WithdrawOrTimeOut && m.Step == Drain)) &&
                publisher(&m, action);
        }
        Now = NULL;
        if (moved) {
            progress = 1;
            Checks++;
            check_invariants(&m);
            schedule(&m, allowAbandon);
        }
    }
    if (!progress) {
        CHECK(input->Step == Done && input->Owner == -1 && input->Refs == 0,
              "terminal schedule drained the publisher and all references");
        for (actor = 0; actor < 2; actor++) {
            const CLAIMANT *c = &input->Client[actor];
            CHECK((c->Step == Observe || c->Step == Finished) && !c->HasClaim && !c->HasRef,
                  "terminal schedule left no blocked claimant or held reference");
        }
    }
}

static void explore(const MODEL *initial, int allowAbandon)
{
    unsigned int i;

    Coverage = States = Checks = 0;
    schedule(initial, allowAbandon);
    if (allowAbandon) {
        CHECK((Coverage & ABANDON_COVERAGE) == ABANDON_COVERAGE,
              "exploration reached all required abandonment races");
    } else {
        CHECK(Coverage == BASE_COVERAGE,
              "exploration reached all required races and both release orders without abandonment");
    }
    printf("test_nc_mbox: abandonment %s, %u states, %u steps\n",
           allowAbandon ? "enabled" : "disabled", States, Checks);
    for (i = 0; i < sizeof(Visited) / sizeof(Visited[0]); i++) {
        while (Visited[i] != NULL) {
            VISIT *entry = Visited[i];
            Visited[i] = entry->Next;
            free(entry);
        }
    }
}

static void model_claim(MODEL *m, int id)
{
    while (m->Client[id].Step != WaitOpen) {
        if (!claimant(m, id, 0)) {
            CHECK(0, "claimant reaches pending Open");
            return;
        }
    }
}

static void model_revoke(MODEL *m)
{
    CHECK(publisher(m, WithdrawOrTimeOut) && publisher(m, ServiceRequests) && publisher(m, ServiceRequests) && m->Step == Drain,
          "publisher stops service and reaches the release wait");
}

static void model_retire(MODEL *m, LONG status)
{
    RDCU_MBOX_SLOT *s = slot_of(m);

    CHECK(publisher(m, ServiceRequests) && m->Step == Delete && s->State == RDCU_MBOX_EMPTY &&
          !m->Service && !m->Refs && !s->Released && !s->Owner &&
          s->OpenDoneSeq == s->OpenReqSeq && s->CloseDoneSeq == s->CloseReqSeq &&
          s->OpenStatus == status, "publisher retires the handover and both sequences");
    check_invariants(m);
}

static void test_handover(const MODEL *initial)
{
    MODEL m;
    RDCU_MBOX_SLOT *s;
    ULONG openSeq, closeSeq;
    int scenario;

    for (scenario = 0; scenario < 6; scenario++) {
        m = *initial;
        Now = &m;
        s = slot_of(&m);
        publisher(&m, ServiceRequests);
        model_claim(&m, 0);
        if (scenario == 0 || scenario == 4) {
            publisher(&m, ServiceRequests);
            claimant(&m, 0, 0);
            claimant(&m, 0, 0);
        }
        if (scenario == 2 || scenario == 3) {
            model_revoke(&m);
            if (scenario == 3) {
                CHECK(publisher(&m, WithdrawOrTimeOut) && m.Step == MailboxWait && m.Refs == 2,
                      "timeout retains the outstanding claim");
                CHECK(!publisher(&m, ServiceRequests), "retry still needs release or transfer");
            }
            closeSeq = s->CloseReqSeq;
            CHECK(abandon(&m, 0), "claimant transfers its reference");
            CHECK(s->CloseReqSeq == closeSeq, "a revoked claimant leaves the sequences alone");
        } else if (scenario >= 4) {
            publisher(&m, scenario == 4 ? RaceClose : RaceOpen);
            CHECK(cmMboxAbandoned(s) && (scenario == 4 ?
                  m.CloseCalls == 1 && s->CloseDoneSeq == s->CloseReqSeq :
                  m.Service && s->OpenDoneSeq != s->OpenReqSeq),
                  "selected Close finishes and a racing Open awaits rundown");
            model_revoke(&m);
        } else {
            closeSeq = s->CloseReqSeq;
            CHECK(abandon(&m, 0), "claimant transfers its reference");
            CHECK(s->CloseReqSeq == closeSeq + (scenario == 0 ? 0 : 1),
                  "handover leaves a posted Close in place or posts one");
            cmMboxService(s, open_request, close_request, (PVOID)1, (PVOID)1);
            CHECK(m.OpenCalls == (scenario == 0) && !m.CloseCalls &&
                  s->CloseReqSeq != s->CloseDoneSeq,
                  "an observed marker suppresses outstanding service requests");
            model_revoke(&m);
        }
        model_retire(&m, scenario == 0 || scenario == 4 ? XHCI_CM_NET_OK : XHCI_CM_NET_E_STATE);
        CHECK(m.CloseCalls == (scenario == 0 || scenario >= 4),
              "the old session closes once, including a selected Close");
        CHECK(!m.CloseForwards, "rundown cannot forward to detached handlers");
        if (scenario == 4) {
            openSeq = s->OpenReqSeq;
            closeSeq = s->CloseReqSeq;
            publisher(&m, ServiceRequests);
            cmMboxWrite(&s->Owner, 0xFFFFFFFFUL);
            publisher(&m, ServiceRequests);
            CHECK(s->Owner == 0, "publication clears a stale marker before claim");
            m.Client[0].Step = Observe;
            model_claim(&m, 0);
            CHECK(s->Owner == 1 && s->OpenReqSeq == openSeq + 1,
                  "new claimant uses a fresh cookie and Open sequence");
            publisher(&m, ServiceRequests);
            claimant(&m, 0, 0);
            claimant(&m, 0, 0);
            publisher(&m, ServiceRequests);
            CHECK(s->CloseReqSeq == closeSeq + 1 && s->CloseDoneSeq == s->CloseReqSeq,
                  "new claimant completes Close at the next sequence");
            claimant(&m, 0, 0);
            claimant(&m, 0, 0);
            claimant(&m, 0, 0);
            model_revoke(&m);
            model_retire(&m, XHCI_CM_NET_OK);
            publisher(&m, ServiceRequests);
            CHECK(m.Step == Done && !m.Refs, "the republished model reaches its terminal state");
        }
    }
    Now = NULL;
}

static void test_service_guards(const MODEL *initial)
{
    MODEL m;
    RDCU_MBOX_SLOT *s;
    int scenario;

    for (scenario = 0; scenario < 3; scenario++) {
        m = *initial;
        Now = &m;
        s = slot_of(&m);
        publisher(&m, ServiceRequests);
        model_claim(&m, 0);
        if (scenario == 0) {
            CHECK(abandon(&m, 0), "abandon before entering service");
            CheckNoRequestRead = 1;
        } else if (scenario == 1) {
            AbandonBeforeRequest = &s->OpenReqSeq;
        } else {
            publisher(&m, ServiceRequests);
            claimant(&m, 0, 0);
            claimant(&m, 0, 0);
            AbandonBeforeRequest = &s->CloseReqSeq;
        }
        cmMboxService(s, open_request, close_request, (PVOID)1, (PVOID)1);
        CheckNoRequestRead = 0;
        CHECK(!AbandonBeforeRequest && cmMboxAbandoned(s),
              "abandonment reached the selected boundary");
        CHECK(m.OpenCalls == (scenario == 2) && !m.CloseCalls &&
              s->CloseDoneSeq != s->CloseReqSeq,
              "a request selected after abandonment is left for rundown");
        model_revoke(&m);
        model_retire(&m, scenario == 2 ? XHCI_CM_NET_OK : XHCI_CM_NET_E_STATE);
    }
    Now = NULL;
}

static void test_lookup(const RDCU_MBOX *valid)
{
    RDCU_MBOX box = *valid;

    CHECK_EQ(cmMboxWhy(NULL, 0, 0), 1, "no device block");
    CHECK_EQ(cmMboxWhy(NULL, 0, 1), 2, "no reference data");
    CHECK(cmMboxSlot(NULL, 0) == NULL, "no mailbox is refused");

    box.Magic = 0;
    CHECK_EQ(cmMboxWhy(&box, 0, 1), 3, "bad magic");
    CHECK(cmMboxSlot(&box, 0) == NULL, "bad magic is refused");
    box = *valid;
    box.Version = RDCU_MBOX_VERSION + 1;
    CHECK_EQ(cmMboxWhy(&box, 0, 1), 4, "bad version");
    CHECK(cmMboxSlot(&box, 0) == NULL, "bad version is refused");
    box = *valid;
    box.Size--;
    CHECK_EQ(cmMboxWhy(&box, 0, 1), 5, "bad size");
    CHECK(cmMboxSlot(&box, 0) == NULL, "bad size is refused");
    box = *valid;
    box.Slots--;
    CHECK_EQ(cmMboxWhy(&box, 0, 1), 6, "bad slot count");
    CHECK(cmMboxSlot(&box, 0) == NULL, "bad slot count is refused");
    box = *valid;
    CHECK_EQ(cmMboxWhy(&box, 4, 1), 7, "ordinal out of range");
    CHECK(cmMboxSlot(&box, 4) == NULL, "ordinal is bounded");
    CHECK_EQ(cmMboxWhy(&box, 3, 1), 0, "last slot is usable");
    CHECK(cmMboxSlot(&box, 3) == &box.Slot[3], "last slot is returned");
}

int main(void)
{
    MODEL m;

    memset(&m, 0, sizeof(m));
    m.Box.Magic = RDCU_MBOX_MAGIC;
    m.Box.Version = RDCU_MBOX_VERSION;
    m.Box.Size = sizeof(m.Box);
    m.Box.Slots = RDCU_MBOX_SLOTS;
    test_lookup(&m.Box);
    m.Owner = m.LastRelease = -1;
    /* A stuck claimant must be detectable even when Halt never occurs. */
    explore(&m, 0);
    explore(&m, 1);
    test_handover(&m);
    test_service_guards(&m);
    printf("test_nc_mbox: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
