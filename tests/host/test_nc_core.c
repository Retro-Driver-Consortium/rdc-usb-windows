#include <stdlib.h>
#include <string.h>
#include "test_harness.h"
#include "rdcu_nc_priv.h"
#include "rdcu_nc_oid.h"

#define PACKET_BYTES 1514U
#define TEST_SLOTS 64U
#define STREAM_SENDS (2 * NC_DEPTH + 3)

enum { CopyNone, CopySendDown, CopyBounce, CopyDetach, CopyGone, CopySend };

typedef struct _RECORDER {
    RDCU_NC *Nc;
    RDCU_U32 Now;
    unsigned Locked, InTable, InRun;
    unsigned Allocations, Frees, Kicks;
    unsigned Copies, Indications, Batches, BatchFrames;
    unsigned Done, Resources, Links, Up;
    unsigned SendOnReceive, SendOnDone, InjectReceive;
    unsigned DetachOnLink;
    unsigned CopyAction, RunOnReceive, NestedKicks, Logs;
    RDCU_U32 LogValue;
    RDCU_NC_TOKEN CopiedToken;
    RDCU_NC_TOKEN DoneTokens[STREAM_SENDS];
    unsigned DoneOk[STREAM_SENDS];
    RDCU_U8 Packets[3][PACKET_BYTES];
} RECORDER;

struct _RDCU_LK {
    RECORDER *Host;
    XHCI_CM_NET_CALLBACKS Callbacks;
    void *Client;
    unsigned Ready, Gone, HaveMac, Up, Full, Reserved;
    unsigned Opens, Closes, CopiesBefore, InFlight, HoldOpen, HoldClose;
    unsigned Done, RefuseOpen, RefuseClose, CommitFail, ReapOnReserve;
    unsigned Reserves, Commits, Aborts, SilentReaps;
    long Result;
    RDCU_U8 Buffer[XHCI_CM_NET_BUFFER_BYTES];
};

static RDCU_LK lookup;
static const RDCU_U8 mac[6] = { 2, 0x11, 0x22, 0x33, 0x44, 0x55 };

/* PASSIVE_LEVEL. Core lock released. */
static void *recordAlloc(void *ctx, RDCU_U32 size)
{
    RECORDER *r = ctx;
    CHECK(!r->Locked && !r->InTable, "allocate outside callbacks and lock");
    ++r->Allocations;
    return malloc(size);
}

/* PASSIVE_LEVEL. Core lock released. */
static void recordFree(void *ctx, void *p, RDCU_U32 size)
{
    RECORDER *r = ctx;
    CHECK(!r->Locked && !r->InTable && size != 0, "free outside lock");
    ++r->Frees;
    free(p);
}

/* <= DISPATCH_LEVEL. Core lock must be released. */
static void recordLock(void *ctx)
{
    RECORDER *r = ctx;
    CHECK(!r->Locked, "lock is never nested");
    r->Locked = 1;
}

/* <= DISPATCH_LEVEL. Core lock held. */
static void recordUnlock(void *ctx)
{
    RECORDER *r = ctx;
    CHECK(r->Locked, "unlock balances acquire");
    r->Locked = 0;
}

/* Any IRQL. Either lock state. */
static RDCU_U32 recordNow(void *ctx)
{
    return ((RECORDER *)ctx)->Now;
}

/* Any IRQL. Either lock state. */
static void recordKick(void *ctx)
{
    ++((RECORDER *)ctx)->Kicks;
}

static void link(RECORDER *r, unsigned up);
static void reap(RECORDER *r, unsigned count);
static void run(RECORDER *r);

/* <= DISPATCH_LEVEL. Core lock released. */
static void recordLog(void *ctx, const char *what, RDCU_U32 value)
{
    RECORDER *r = ctx;

    CHECK(!r->Locked && !r->InTable, "close error logged outside core lock");
    CHECK(strcmp(what, "ServiceClose") == 0, "log identifies Close");
    r->LogValue = value;
    ++r->Logs;
}

/* <= DISPATCH_LEVEL. Core lock released. */
static void recordCopy(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 offset,
                       RDCU_U8 *dst, RDCU_U32 n)
{
    RECORDER *r = ctx;
    unsigned action = r->CopyAction;
    unsigned closes = lookup.Closes;
    unsigned resources = r->Resources;

    CHECK(!r->Locked && !r->InTable, "copy outside core lock and table callback");
    CHECK(lookup.Reserved, "copy occurs in a live reservation");
    CHECK(dst == lookup.Buffer + NET_HDR_LEN, "copy straight into DMA buffer");
    CHECK_EQ(offset, 0, "Ethernet copy starts with its header");
    CHECK_EQ(n, PACKET_BYTES, "one complete Ethernet frame");
    if (n != PACKET_BYTES) {
        return;
    }
    r->CopyAction = CopyNone;
    if (action == CopySend || action == CopySendDown) {
        CHECK_EQ(RdcuNcSend(r->Nc, r->Packets[1], PACKET_BYTES),
                 RDCU_NC_SEND_FULL, "nested send sees TxBusy");
        if (action == CopySend) {
            reap(r, 0);
            run(r);
            CHECK_EQ(r->Resources, resources, "TxDone defers the busy wake");
        }
    }
    if (action == CopySendDown || action == CopyBounce) {
        link(r, 0);
        if (action == CopyBounce) {
            link(r, 1);
        } else {
            run(r);
            CHECK_EQ(r->Resources, resources, "link down defers the busy wake");
        }
    } else if (action == CopyDetach) {
        CHECK_EQ(RdcuNcDetachStep(r->Nc), RDCU_NC_PENDING,
                 "detach waits while CopyPacket owns the reservation");
        CHECK_EQ(lookup.Closes, closes, "no Close during the copy");
    } else if (action == CopyGone) {
        lookup.Gone = 1;
    }
    memcpy(dst, (const RDCU_U8 *)token + offset, n);
    r->CopiedToken = token;
    ++r->Copies;
}

/* DISPATCH_LEVEL. Core lock released. Simulate another table context. */
static void receiveLength(RECORDER *r, unsigned byte, ULONG flags, ULONG bytes)
{
    RDCU_U8 wire[1600 + NET_HDR_LEN];
    ULONG len = NetTxHeader(wire, bytes, 0, 1, 7);

    memset(wire + NET_HDR_LEN, byte, bytes);
    ++r->InTable;
    lookup.Callbacks.Receive(lookup.Client, wire, len, flags);
    --r->InTable;
    memset(wire, 0xee, sizeof(wire));
}

/* DISPATCH_LEVEL. Core lock released. */
static void receiveFrame(RECORDER *r, unsigned byte, ULONG flags)
{
    receiveLength(r, byte, flags, PACKET_BYTES);
}

/* DISPATCH_LEVEL. Core lock released. */
static void checkUpcall(RECORDER *r)
{
    CHECK(r->InRun && !r->Locked && !r->InTable,
          "edge upcall only from Run with the lock released");
}

/* DISPATCH_LEVEL. Core lock released. */
static void recordIndicate(void *ctx, const RDCU_U8 *frame, RDCU_U32 len)
{
    RECORDER *r = ctx;
    unsigned expected = ++r->Indications;
    RDCU_U32 i, read, needed, filter = 0x21;

    checkUpcall(r);
    ++r->BatchFrames;
    CHECK_EQ(len, PACKET_BYTES, "indicated length excludes the USB4 header");
    if (r->InjectReceive) {
        r->InjectReceive = 0;
        receiveFrame(r, expected + TEST_SLOTS, 0);
    }
    if (r->RunOnReceive) {
        unsigned indications = r->Indications;
        unsigned batches = r->Batches;

        r->RunOnReceive = 0;
        receiveFrame(r, expected + 1, 0);
        r->NestedKicks = r->Kicks;
        RdcuNcRun(r->Nc);
        CHECK(r->Indications == indications && r->Batches == batches &&
              r->Kicks == r->NestedKicks, "nested Run returns immediately");
    }
    if (r->SendOnReceive) {
        r->SendOnReceive = 0;
        CHECK_EQ(RdcuNcSend(r->Nc, r->Packets[1], PACKET_BYTES),
                 RDCU_NC_SEND_ACCEPTED, "send from Indicate");
        CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_GEN_CURRENT_PACKET_FILTER, &filter,
                          sizeof(filter), &read, &needed), RDCU_NC_OK,
                 "set inside Indicate");
    }
    for (i = 0; i < len && frame[i] == expected; ++i) {
    }
    CHECK_EQ(i, len, "indication bytes survive table buffer reuse and reentry");
}

/* DISPATCH_LEVEL. Core lock released. */
static void recordBatch(void *ctx)
{
    RECORDER *r = ctx;
    checkUpcall(r);
    CHECK(r->BatchFrames != 0, "IndicateDone follows a nonempty batch");
    r->BatchFrames = 0;
    ++r->Batches;
}

/* DISPATCH_LEVEL. Core lock released. */
static void recordDone(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 ok)
{
    RECORDER *r = ctx;
    RDCU_U32 value, written, needed;

    checkUpcall(r);
    CHECK(r->Done < sizeof(r->DoneTokens) / sizeof(r->DoneTokens[0]),
          "completion recorder bounds");
    if (r->Done < sizeof(r->DoneTokens) / sizeof(r->DoneTokens[0])) {
        r->DoneTokens[r->Done] = token;
        r->DoneOk[r->Done++] = (unsigned)ok;
    }
    if (r->SendOnDone) {
        r->SendOnDone = 0;
        CHECK_EQ(RdcuNcSend(r->Nc, r->Packets[2], PACKET_BYTES),
                 RDCU_NC_SEND_ACCEPTED, "send from SendDone");
        CHECK_EQ(RdcuNcQuery(r->Nc, NC_OID_GEN_XMIT_OK, &value,
                            sizeof(value), &written, &needed), RDCU_NC_OK,
                 "query inside SendDone");
    }
}

/* DISPATCH_LEVEL. Core lock released. */
static void recordResources(void *ctx)
{
    RECORDER *r = ctx;
    checkUpcall(r);
    ++r->Resources;
}

/* DISPATCH_LEVEL. Core lock released. */
static void recordLink(void *ctx, RDCU_U32 up)
{
    RECORDER *r = ctx;
    checkUpcall(r);
    r->Up = (unsigned)up;
    ++r->Links;
    if (r->DetachOnLink) {
        r->DetachOnLink = 0;
        CHECK_EQ(RdcuNcDetachStep(r->Nc), RDCU_NC_PENDING,
                 "detach waits for the active Run in LinkStatus");
    }
}

/* PASSIVE_LEVEL. Core lock released. */
static LONG NTAPI tableOpen(PVOID context, const XHCI_CM_NET_CALLBACKS *cb,
                            PVOID client, const XHCI_CM_NET_CONFIG *cfg)
{
    RDCU_LK *lk = context;
    CHECK(!lk->Host->Locked, "service open outside core lock");
    CHECK_EQ(cb->Size, sizeof(*cb), "open callback size");
    CHECK_EQ(cfg->Size, sizeof(*cfg), "open config size");
    CHECK_EQ(cfg->MaxFrame, PACKET_BYTES, "open standard maximum frame");
    lk->Callbacks = *cb;
    lk->Client = client;
    ++lk->Opens;
    return XHCI_CM_NET_OK;
}

/* PASSIVE_LEVEL. Core lock released. */
static VOID NTAPI tableClose(PVOID context)
{
    RDCU_LK *lk = context;

    CHECK(!lk->Host->Locked, "service close outside core lock");
    CHECK(!lk->Reserved, "Close never overtakes a live reservation");
    ++lk->Closes;
    lk->InFlight = 0;
}

/* <= DISPATCH_LEVEL. Allows the core lock. */
static LONG NTAPI tableQuery(PVOID context, PXHCI_CM_NET_INFO info)
{
    RDCU_LK *lk = context;
    CHECK_EQ(info->Size, sizeof(*info), "query initializes size");
    memset(info, 0, sizeof(*info));
    info->Size = sizeof(*info);
    if (lk->HaveMac) {
        memcpy(info->Mac, mac, sizeof(mac));
    }
    info->LinkUp = (BOOLEAN)lk->Up;
    info->LinkMbps = lk->Up ? 20000 : 0;
    info->PeerPrtcstns = lk->Up ? XHCI_CM_NET_STNS_FRAME_ID : 0;
    return XHCI_CM_NET_OK;
}

/* <= DISPATCH_LEVEL. Allows the core lock. */
static ULONG NTAPI tableReserve(PVOID context, ULONG count, PVOID *buffers,
                                PXHCI_CM_NET_TOKEN token)
{
    RDCU_LK *lk = context;
    CHECK_EQ(count, 1, "one USB4 descriptor at the standard MTU");
    CHECK(!lk->Reserved && lk->Up, "serialize reservations on a live link");
    ++lk->Reserves;
    if (lk->ReapOnReserve) {
        lk->SilentReaps += lk->InFlight;
        lk->InFlight = 0;
    }
    if (lk->Reserved || lk->Gone || lk->Full) {
        return 0;
    }
    lk->CopiesBefore = lk->Host->Copies;
    lk->Reserved = 1;
    token->Count = count;
    buffers[0] = lk->Buffer;
    return count;
}

/* <= DISPATCH_LEVEL. Allows the core lock. */
static LONG NTAPI tableCommit(PVOID context, const XHCI_CM_NET_TOKEN *token,
                              ULONG count, const ULONG *lengths)
{
    RDCU_LK *lk = context;
    RDCU_U8 expected[NET_HDR_LEN];

    CHECK(lk->Reserved && token->Count == count, "commit matches reservation");
    CHECK_EQ(lk->Host->Copies, lk->CopiesBefore + 1, "one copy before commit");
    CHECK_EQ(lengths[0], PACKET_BYTES + NET_HDR_LEN, "USB4 frame length");
    NetTxHeader(expected, PACKET_BYTES, 0, 1, lk->Host->Copies - 1);
    CHECK(memcmp(expected, lk->Buffer, NET_HDR_LEN) == 0, "USB4 header intact");
    CHECK(lk->Host->CopiedToken &&
          memcmp(lk->Host->CopiedToken, lk->Buffer + NET_HDR_LEN,
                 PACKET_BYTES) == 0,
          "complete Ethernet frame including header");
    lk->Reserved = 0;
    ++lk->Commits;
    if (lk->CommitFail) {
        return XHCI_CM_NET_E_STATE;
    }
    ++lk->InFlight;
    return XHCI_CM_NET_OK;
}

/* <= DISPATCH_LEVEL. Allows the core lock. */
static VOID NTAPI tableAbort(PVOID context, const XHCI_CM_NET_TOKEN *token)
{
    RDCU_LK *lk = context;
    CHECK(lk->Reserved && token->Count == 1, "abort matches reservation");
    ++lk->Aborts;
    lk->Reserved = 0;
}

/* PASSIVE_LEVEL. Core lock released. */
RDCU_U32 RdcuLkOpen(RDCU_U32 ordinal, RDCU_U32 seconds, RDCU_LK **out)
{
    CHECK(ordinal == 0 && seconds == 0, "first adapter, unbounded lookup");
    *out = &lookup;
    return RDCU_NC_OK;
}

/* <= DISPATCH_LEVEL. Allows the core lock. */
RDCU_U32 RdcuLkReady(const RDCU_LK *lk, XHCI_CM_NET_INTERFACE *table)
{
    if (!lk->Ready) {
        return 0;
    }
    memset(table, 0, sizeof(*table));
    table->Header.Context = &lookup;
    table->Open = tableOpen;
    table->Close = tableClose;
    table->QueryInfo = tableQuery;
    table->TxReserve = tableReserve;
    table->TxCommit = tableCommit;
    table->TxAbort = tableAbort;
    return 1;
}

/* <= DISPATCH_LEVEL. Allows the core lock. */
RDCU_U32 RdcuLkGone(const RDCU_LK *lk)
{
    return lk->Gone;
}

/* <= DISPATCH_LEVEL. Core lock released. */
RDCU_U32 RdcuLkServiceOpen(RDCU_LK *lk, const XHCI_CM_NET_CALLBACKS *cb,
                           void *ctx, const XHCI_CM_NET_CONFIG *cfg)
{
    if (lk->RefuseOpen) {
        return RDCU_NC_FAILURE;
    }
    lk->Result = tableOpen(lk, cb, ctx, cfg);
    lk->Done = !lk->HoldOpen;
    return lk->Done ? RDCU_NC_OK : RDCU_NC_PENDING;
}

/* <= DISPATCH_LEVEL. Core lock released. */
RDCU_U32 RdcuLkServiceClose(RDCU_LK *lk)
{
    if (lk->RefuseClose) {
        return RDCU_NC_FAILURE;
    }
    tableClose(lk);
    lk->Result = XHCI_CM_NET_OK;
    lk->Done = !lk->HoldClose;
    return lk->Done ? RDCU_NC_OK : RDCU_NC_PENDING;
}

/* <= DISPATCH_LEVEL. Core lock released. */
RDCU_U32 RdcuLkServiceDone(RDCU_LK *lk, long *status)
{
    CHECK(!lk->Host->Locked, "poll service outside core lock");
    if (lk->Done) {
        *status = lk->Result;
    }
    return lk->Done;
}

/* PASSIVE_LEVEL. Core lock released. */
void RdcuLkClose(RDCU_LK *lk)
{
    CHECK(lk == &lookup && !lk->Host->Locked, "edge releases lookup");
}

/* DISPATCH_LEVEL. Core lock released. */
static void run(RECORDER *r)
{
    r->InRun = 1;
    RdcuNcRun(r->Nc);
    r->InRun = 0;
    CHECK_EQ(r->BatchFrames, 0, "run ended every indication batch");
}

/* PASSIVE_LEVEL. Core lock released. */
static void link(RECORDER *r, unsigned up)
{
    lookup.Up = up;
    ++r->InTable;
    lookup.Callbacks.LinkChange(lookup.Client, (BOOLEAN)up);
    --r->InTable;
}

/* DISPATCH_LEVEL. Core lock released. */
static void reap(RECORDER *r, unsigned count)
{
    CHECK(lookup.InFlight >= count, "completed descriptors were posted");
    lookup.InFlight -= count;
    ++r->InTable;
    lookup.Callbacks.TxDone(lookup.Client, count);
    --r->InTable;
}

/* <= DISPATCH_LEVEL. Core lock released. */
static void query(RECORDER *r, RDCU_U32 oid, const void *data, RDCU_U32 bytes)
{
    RDCU_U8 got[256];
    RDCU_U32 written, needed;

    if (bytes) {
        CHECK_EQ(RdcuNcQuery(r->Nc, oid, got, bytes - 1, &written, &needed),
                 RDCU_NC_BUF_TOO_SHORT, "short query");
        CHECK(written == 0 && needed == bytes, "short query reports exact size");
    }
    CHECK_EQ(RdcuNcQuery(r->Nc, oid, got, sizeof(got), &written, &needed),
             RDCU_NC_OK, "query succeeds");
    CHECK(written == bytes && needed == 0, "query reports exact bytes");
    CHECK(memcmp(got, data, bytes) == 0, "OID value");
}

/* <= DISPATCH_LEVEL. Core lock released. */
static void testOids(RECORDER *r)
{
    static const struct {
        RDCU_U32 Oid, Value;
    } scalar[] = {
        { NC_OID_GEN_HARDWARE_STATUS, 0 },
        { NC_OID_GEN_MEDIA_SUPPORTED, 0 },
        { NC_OID_GEN_MEDIA_IN_USE, 0 },
        { NC_OID_GEN_MEDIA_CONNECT_STATUS, 0 },
        { NC_OID_GEN_MAXIMUM_LOOKAHEAD, 1500 },
        { NC_OID_GEN_MAXIMUM_FRAME_SIZE, 1500 },
        { NC_OID_GEN_LINK_SPEED, 200000000 },
        { NC_OID_GEN_TRANSMIT_BUFFER_SPACE, 1514UL * 64 },
        { NC_OID_GEN_RECEIVE_BUFFER_SPACE, 1514UL * 64 },
        { NC_OID_GEN_TRANSMIT_BLOCK_SIZE, 1514 },
        { NC_OID_GEN_RECEIVE_BLOCK_SIZE, 1514 },
        { NC_OID_GEN_VENDOR_ID, 0x021122 },
        { NC_OID_GEN_VENDOR_DRIVER_VERSION, 0x10000 },
        { NC_OID_GEN_CURRENT_PACKET_FILTER, 0x21 },
        { NC_OID_GEN_CURRENT_LOOKAHEAD, 1500 },
        { NC_OID_GEN_MAXIMUM_TOTAL_SIZE, 1514 },
        { NC_OID_GEN_MAC_OPTIONS, 0x0f },
        { NC_OID_GEN_XMIT_OK, 3 },
        { NC_OID_GEN_RCV_OK, 67 },
        { NC_OID_GEN_XMIT_ERROR, 0 },
        { NC_OID_GEN_RCV_ERROR, 1 },
        { NC_OID_GEN_RCV_NO_BUFFER, 2 },
        { NC_OID_802_3_MAXIMUM_LIST_SIZE, 32 },
        { NC_OID_802_3_MAC_OPTIONS, 0 },
        { NC_OID_802_3_RCV_ERROR_ALIGNMENT, 0 },
        { NC_OID_802_3_XMIT_ONE_COLLISION, 0 },
        { NC_OID_802_3_XMIT_MORE_COLLISIONS, 0 }
    };
    static const RDCU_U32 rejectedFilters[] = {
        0x10, 0x40, 0x80, 0x1000, 0x2000, 0x4000, 0x8000
    };
    static const char vendor[] = "Thunderbolt networking (RDC)";
    static const RDCU_U16 version = 0x0300;
    RDCU_U32 value = 128, written, needed, bytes, i, k, matches;
    RDCU_U32 supported[64];
    RDCU_U8 mcast[33 * 6];

    for (i = 0; i < sizeof(scalar) / sizeof(scalar[0]); ++i) {
        query(r, scalar[i].Oid, &scalar[i].Value, sizeof(value));
    }
    query(r, NC_OID_GEN_VENDOR_DESCRIPTION, vendor, sizeof(vendor));
    query(r, NC_OID_GEN_DRIVER_VERSION, &version, sizeof(version));
    query(r, NC_OID_802_3_PERMANENT_ADDRESS, mac, sizeof(mac));
    query(r, NC_OID_802_3_CURRENT_ADDRESS, mac, sizeof(mac));
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_GEN_CURRENT_PACKET_FILTER, &value,
                      3, &written, &needed), RDCU_NC_INVALID_LEN,
             "short packet filter set");
    CHECK(written == 0 && needed == 4, "short filter reports size");
    value = 0x2f;
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_GEN_CURRENT_PACKET_FILTER, &value,
                      sizeof(value), &written, &needed), RDCU_NC_OK,
             "accept all five supported filter bits together");
    for (i = 0; i < sizeof(rejectedFilters) / sizeof(rejectedFilters[0]); ++i) {
        value = 0x2f | rejectedFilters[i];
        CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_GEN_CURRENT_PACKET_FILTER, &value,
                          sizeof(value), &written, &needed),
                 RDCU_NC_NOT_SUPPORTED, "reject unsupported packet filter bit");
        CHECK(written == 0 && needed == 0, "unsupported filter consumes no data");
    }
    value = 0x2f;
    query(r, NC_OID_GEN_CURRENT_PACKET_FILTER, &value, sizeof(value));
    value = 128;
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_GEN_CURRENT_LOOKAHEAD, &value,
                      3, &written, &needed), RDCU_NC_INVALID_LEN,
             "short lookahead set");
    CHECK(written == 0 && needed == 4, "short lookahead reports size");
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_GEN_CURRENT_LOOKAHEAD, &value,
                      sizeof(value), &written, &needed), RDCU_NC_OK,
             "set valid lookahead");
    query(r, NC_OID_GEN_CURRENT_LOOKAHEAD, &value, sizeof(value));
    value = 1501;
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_GEN_CURRENT_LOOKAHEAD, &value,
                      sizeof(value), &written, &needed), RDCU_NC_INVALID_DATA,
             "reject lookahead past MTU");

    memset(mcast, 0x41, sizeof(mcast));
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_802_3_MULTICAST_LIST, mcast,
                      32 * 6, &written, &needed), RDCU_NC_OK,
             "store 32 multicast addresses");
    query(r, NC_OID_802_3_MULTICAST_LIST, mcast, 32 * 6);
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_802_3_MULTICAST_LIST, mcast,
                      1, &written, &needed), RDCU_NC_INVALID_LEN,
             "reject partial multicast address");
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_802_3_MULTICAST_LIST, mcast,
                      sizeof(mcast), &written, &needed), NC_STATUS_MULTICAST_FULL,
             "reject more than 32 multicast addresses");

    CHECK_EQ(RdcuNcQuery(r->Nc, NC_OID_GEN_SUPPORTED_LIST, supported,
                        sizeof(supported), &bytes, &needed), RDCU_NC_OK,
             "supported list");
    CHECK_EQ(bytes, 32 * sizeof(value), "32 supported OIDs");
    if (bytes <= sizeof(supported)) {
        query(r, NC_OID_GEN_SUPPORTED_LIST, supported, bytes);
        for (i = 0; i < bytes / sizeof(value); ++i) {
            CHECK(supported[i] != NC_OID_GEN_MEDIA_CONNECT_STATUS,
                  "media connect status is available for edges to advertise");
            matches = 0;
            for (k = 0; k < bytes / sizeof(value); ++k) {
                matches += supported[k] == supported[i];
            }
            CHECK_EQ(matches, 1, "no duplicate supported OID");
            CHECK_EQ(RdcuNcQuery(r->Nc, supported[i], mcast, 0, &written,
                                 &needed), RDCU_NC_BUF_TOO_SHORT,
                     "every advertised OID supplies an answer");
            if (supported[i] != NC_OID_GEN_CURRENT_LOOKAHEAD &&
                supported[i] != NC_OID_GEN_CURRENT_PACKET_FILTER &&
                supported[i] != NC_OID_802_3_MULTICAST_LIST) {
                CHECK_EQ(RdcuNcSet(r->Nc, supported[i], &value, sizeof(value),
                                  &written, &needed), RDCU_NC_NOT_SUPPORTED,
                         "query-only OID cannot be set");
            }
        }
    }
    CHECK_EQ(RdcuNcQuery(r->Nc, 0, mcast, sizeof(mcast), &written, &needed),
             RDCU_NC_NOT_SUPPORTED, "unknown OID query");
    CHECK_EQ(RdcuNcSet(r->Nc, NC_OID_802_3_MULTICAST_LIST, NULL, 0,
                      &written, &needed), RDCU_NC_OK, "clear multicast list");
    query(r, NC_OID_802_3_MULTICAST_LIST, mcast, 0);
}

/* PASSIVE_LEVEL. Core lock released. */
static RDCU_LK *setupFixture(RECORDER *r)
{
    RDCU_NC_HOST host;
    RDCU_LK *lk;
    unsigned i;

    memset(r, 0, sizeof(*r));
    memset(&lookup, 0, sizeof(lookup));
    memset(&host, 0, sizeof(host));
    host.Size = sizeof(host);
    host.EdgeContext = r;
    host.Alloc = recordAlloc;
    host.Free = recordFree;
    host.Lock = recordLock;
    host.Unlock = recordUnlock;
    host.NowMs = recordNow;
    host.Kick = recordKick;
    host.CopyPacket = recordCopy;
    host.Indicate = recordIndicate;
    host.IndicateDone = recordBatch;
    host.SendDone = recordDone;
    host.SendResources = recordResources;
    host.LinkStatus = recordLink;
    host.Log = recordLog;
    lookup.Host = r;
    for (i = 0; i < 3; ++i) {
        memset(r->Packets[i], 0x41 + i, PACKET_BYTES);
        r->Packets[i][12] = 8;
        r->Packets[i][13] = 0;
    }
    CHECK_EQ(RdcuNcCreate(&host, &r->Nc), RDCU_NC_OK, "create");
    CHECK_EQ(RdcuLkOpen(0, 0, &lk), RDCU_NC_OK, "open lookup");
    return lk;

}

/* PASSIVE_LEVEL. Core lock released. */
static void attachFixture(RECORDER *r, RDCU_LK *lk)
{
    lookup.Ready = lookup.HaveMac = 1;
    CHECK_EQ(RdcuNcAttachStep(r->Nc, lk), RDCU_NC_OK, "attach fixture");
    link(r, 1);
    run(r);
}

/* PASSIVE_LEVEL, after detach. Core lock released. */
static void releaseFixture(RECORDER *r, RDCU_LK *lk)
{
    RdcuLkClose(lk);
    RdcuNcDestroy(r->Nc);
    CHECK_EQ(r->Allocations, r->Frees, "all allocations freed");
}

/* Host test. Core lock released. */
static void testSilentReap(void)
{
    static RECORDER r;
    static RDCU_U8 packets[STREAM_SENDS][PACKET_BYTES];
    RDCU_LK *lk = setupFixture(&r);
    RDCU_NC_STATS stats;
    unsigned i;

    attachFixture(&r, lk);
    lookup.ReapOnReserve = 1;
    for (i = 0; i < STREAM_SENDS; ++i) {
        memset(packets[i], i, sizeof(packets[i]));
        CHECK_EQ(RdcuNcSend(r.Nc, packets[i], PACKET_BYTES),
                 RDCU_NC_SEND_ACCEPTED, "sustained send without TxDone");
        if ((i + 1) % 17 == 0) {
            run(&r);
            CHECK_EQ(r.Done, i + 1, "each batch completes at the timer");
        }
    }
    RdcuNcGetStats(r.Nc, &stats);
    CHECK(stats.TxOk == STREAM_SENDS && stats.TxErr == 0 &&
          stats.TxBytesLo == STREAM_SENDS * PACKET_BYTES,
          "TX statistics count commits before Run");
    run(&r);
    CHECK_EQ(lookup.SilentReaps, STREAM_SENDS - 1, "reserve reaps silently");
    CHECK_EQ(lookup.InFlight, 1, "last descriptor still in hardware");
    CHECK_EQ(r.Done, STREAM_SENDS, "every token completed");
    for (i = 0; i < STREAM_SENDS; ++i) {
        CHECK(r.DoneTokens[i] == packets[i] && r.DoneOk[i],
              "distinct send tokens complete in FIFO order");
    }
    CHECK_EQ(r.Resources, 0, "silent reap emits no unsolicited resources");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING,
             "link notification alone keeps detach pending");
    run(&r);
    CHECK(r.Links == 2 && !r.Up, "link down delivered before detach OK");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after silent reap");
    releaseFixture(&r, lk);
}

/* Host test. Core lock released. */
static void testCopyRaces(void)
{
    static RECORDER r;
    static const unsigned actions[] = {
        CopySendDown, CopyBounce, CopyGone, CopyDetach
    };
    RDCU_LK *lk = setupFixture(&r);
    RDCU_NC_STATS stats;
    unsigned i, reserves, kicks;

    attachFixture(&r, lk);
    reserves = lookup.Reserves;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], 13), RDCU_NC_SEND_DOWN,
             "reject a short Ethernet frame");
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], 1515), RDCU_NC_SEND_DOWN,
             "reject a long Ethernet frame");
    lookup.Gone = 1;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES), RDCU_NC_SEND_DOWN,
             "lookup gone before Send");
    CHECK_EQ(lookup.Reserves, reserves, "bad length and Gone never reserve");
    lookup.Gone = 0;
    lookup.CommitFail = 1;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES), RDCU_NC_SEND_DOWN,
             "commit failure releases reservation without accepting token");
    CHECK(!lookup.Reserved && lookup.InFlight == 0 && lookup.Commits == 1,
          "failed commit posts no descriptor");
    run(&r);
    CHECK_EQ(r.Resources, 0, "failed commit without a refusal has no wake");
    lookup.CommitFail = 0;

    r.CopyAction = CopySend;
    reserves = lookup.Reserves;
    kicks = r.Kicks;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_ACCEPTED, "outer copy and commit succeed");
    CHECK_EQ(lookup.Reserves, reserves + 1, "nested send never enters reserve");
    CHECK_EQ(r.Kicks, kicks + 1, "commit kicks the timer");
    run(&r);
    CHECK(r.Done == 1 && r.DoneOk[0] && r.Resources == 1,
          "commit completes outer token and wakes blocked sender");
    reap(&r, 1);
    run(&r);
    CHECK_EQ(r.Resources, 1, "successful commit wakes the blocked sender once");

    lookup.CommitFail = 1;
    r.CopyAction = CopySend;
    kicks = r.Kicks;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_DOWN, "outer commit fails after nested send");
    CHECK_EQ(r.Kicks, kicks + 1, "failed commit kicks deferred wake");
    CHECK_EQ(r.Resources, 1, "failed commit defers resources to Run");
    run(&r);
    CHECK(r.Done == 1 && r.Resources == 2,
          "failed commit wakes blocked sender without completing a token");
    reap(&r, 0);
    run(&r);
    CHECK_EQ(r.Resources, 2, "failed commit wakes the blocked sender once");
    lookup.CommitFail = 0;

    for (i = 0; i < sizeof(actions) / sizeof(actions[0]); ++i) {
        r.CopyAction = actions[i];
        kicks = r.Kicks;
        CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
                 RDCU_NC_SEND_DOWN, "interrupted copy declines the token");
        CHECK_EQ(lookup.Aborts, i + 1, "interrupted copy aborts reservation");
        CHECK(!lookup.Reserved && lookup.Commits == 3,
              "interrupted copy posts nothing");
        lookup.Gone = 0;
        run(&r);
        CHECK_EQ(r.Done, 1, "interrupted copies produce no SendDone");
        CHECK_EQ(r.Resources, 3, "only the abort with a refusal wakes a sender");
        if (actions[i] == CopySendDown) {
            CHECK_EQ(r.Kicks, kicks + 2, "link down and abort each kick Run");
            link(&r, 1);
            reap(&r, 0);
            run(&r);
            CHECK_EQ(r.Resources, 3, "abort wakes the blocked sender once");
        }
    }
    RdcuNcGetStats(r.Nc, &stats);
    CHECK(stats.TxOk == 1 && stats.TxErr == 4 && stats.TxDown == 5 &&
          stats.TxBytesLo == PACKET_BYTES, "TX error and down accounting");
    CHECK_EQ(lookup.Closes, 0, "copy-time detach did not post Close");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach retries after copy");
    CHECK_EQ(lookup.Closes, 1, "service closed after copy ended");
    releaseFixture(&r, lk);

    lk = setupFixture(&r);
    attachFixture(&r, lk);
    r.CopyAction = CopySendDown;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_DOWN, "link down during copy aborts the send");
    CHECK(r.Links == 2 && !r.Up && r.Resources == 0 && r.Done == 0,
          "copy-time Run drains link down before the abort schedules a wake");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING,
             "deferred resources alone keep detach pending after copy abort");
    CHECK_EQ(lookup.Closes, 1, "service closed before deferred wake");
    run(&r);
    CHECK(r.Resources == 1 && r.Links == 2 && r.Done == 0,
          "rundown delivers one SendResources after copy abort");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after deferred wake");
    run(&r);
    CHECK_EQ(r.Resources, 1, "no repeat wake after detach OK");
    releaseFixture(&r, lk);
}

/* Host test. Core lock released. */
static void testOpenAndReceive(void)
{
    static RECORDER r;
    RDCU_LK *lk = setupFixture(&r);
    RDCU_NC_STATS stats;
    XHCI_CM_NET_STATS shortStats, unchanged;
    unsigned kicks, closes;

    lookup.Ready = lookup.HaveMac = lookup.Gone = 1;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_FAILURE, "Gone before Attach");
    CHECK_EQ(lookup.Opens, 0, "Gone prevents Open");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach before Open");

    lookup.Gone = 0;
    lookup.RefuseOpen = 1;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_FAILURE, "Open post refused");
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_FAILURE,
             "refused Open leaves attach failed until detached");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after Open refusal");

    lookup.RefuseOpen = 0;
    lookup.HoldOpen = 1;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "post pending Open");
    lookup.Gone = 1;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_FAILURE, "Gone mid-attach");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "wait for revoked Open");
    lookup.Result = XHCI_CM_NET_E_STATE;
    lookup.Done = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "revoked Open completes locally");
    CHECK_EQ(lookup.Closes, 0, "no Close posted for service that never opened");
    lookup.Gone = 0;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "post Open for error");
    lookup.Done = 1;
    lookup.Result = XHCI_CM_NET_E_STATE;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_FAILURE, "Open status failed");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after Open error");
    CHECK_EQ(lookup.Closes, 0, "Open failure leaves nothing to close");

    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "post successful Open");
    link(&r, 1);
    receiveFrame(&r, 1, 0);
    run(&r);
    CHECK(r.Indications == 0 && r.Links == 0, "Run defers upcalls during Open");
    kicks = r.Kicks;
    lookup.Done = 1;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_OK, "finish pending Open");
    CHECK_EQ(r.Kicks, kicks + 1, "Open completion kicks deferred work");
    r.RunOnReceive = 1;
    run(&r);
    CHECK(r.Indications == 1 && r.Batches == 1 && r.Links == 1,
          "first frame and link delivered after attach");
    CHECK_EQ(r.Kicks, r.NestedKicks + 1, "outer Run re-kicks for injected work");
    if (r.Indications != 1) {
        /* A nested drain can consume the pinned slot twice. End this fixture
         * before its damaged receive count is used for another batch. */
        CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach failed fixture");
        releaseFixture(&r, lk);
        return;
    }
    run(&r);
    CHECK(r.Indications == 2 && r.Batches == 2, "next tick delivers injected work");

    receiveLength(&r, 3, 0, 1600);
    run(&r);
    RdcuNcGetStats(r.Nc, &stats);
    CHECK(stats.RxErr == 1 && stats.RxOk == 2 && r.Indications == 2,
          "1600-byte single frame is rejected before copying");

    NcLock(r.Nc);
    r.Nc->Stats.TxBytesLo = r.Nc->Stats.RxBytesLo = 0xffffff00UL;
    r.Nc->Stats.TxBytesHi = 7;
    r.Nc->Stats.RxBytesHi = 3;
    NcUnlock(r.Nc);
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_ACCEPTED, "one transmit crosses low byte counter");
    receiveFrame(&r, 3, 0);
    run(&r);
    RdcuNcGetStats(r.Nc, &stats);
    CHECK(stats.TxBytesLo == PACKET_BYTES - 256 && stats.TxBytesHi == 8 &&
          stats.RxBytesLo == PACKET_BYTES - 256 && stats.RxBytesHi == 4,
          "both byte counters carry into their high words");

    memset(&shortStats, 0x5a, sizeof(shortStats));
    shortStats.Size = sizeof(shortStats) - 1;
    memcpy(&unchanged, &shortStats, sizeof(unchanged));
    ++r.InTable;
    lookup.Callbacks.Stats(lookup.Client, &shortStats);
    --r.InTable;
    CHECK(memcmp(&unchanged, &shortStats, sizeof(shortStats)) == 0,
          "Stats leaves a short output untouched");

    lookup.HoldClose = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "post pending Close");
    lookup.Result = XHCI_CM_NET_E_STATE;
    lookup.Done = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "Close status failed");
    CHECK(r.Logs == 1 && r.LogValue == (RDCU_U32)XHCI_CM_NET_E_STATE,
          "first Close error is logged");
    lookup.RefuseClose = 1;
    closes = lookup.Closes;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "Close retry refused");
    CHECK(r.Logs == 1 && lookup.Closes == closes, "repeated error logs once");
    lookup.RefuseClose = 0;
    lookup.HoldClose = 0;
    lookup.Result = XHCI_CM_NET_OK;
    run(&r);
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "Close retry succeeds");
    CHECK_EQ(lookup.Closes, closes + 1, "successful retry posted a fresh Close");

    lookup.HoldOpen = 0;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_OK, "attach for a new close");
    lookup.RefuseClose = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "new Close refused");
    CHECK(r.Logs == 2 && r.LogValue == RDCU_NC_FAILURE,
          "a new detach logs its first Close error");
    lookup.RefuseClose = 0;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "new Close retry succeeds");
    releaseFixture(&r, lk);
}

/* Host test. Core lock released. */
static void testResourcesAndDetach(void)
{
    static RECORDER r;
    RDCU_LK *lk = setupFixture(&r);
    unsigned kicks, links;

    attachFixture(&r, lk);
    lookup.Full = 1;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_FULL, "descriptor FULL with zero queued tokens");
    CHECK_EQ(r.Nc->TxCount, 0, "hardware FULL leaves TX FIFO empty");
    run(&r);
    CHECK_EQ(r.Resources, 0, "FULL waits until table or link progress");
    reap(&r, 0);
    run(&r);
    CHECK(r.Resources == 1 && r.Done == 0, "TxDone wakes without using count");
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_FULL, "hardware FULL before link-down callback");
    link(&r, 0);
    run(&r);
    CHECK_EQ(r.Resources, 2, "link down wakes blocked send with empty FIFO");
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_DOWN, "blocked packet retry can now complete down");
    /* With no active copy, link down clears TxBlocked under the core lock. */
    kicks = r.Kicks;
    reap(&r, 0);
    run(&r);
    CHECK(r.Resources == 2 && r.Kicks == kicks,
          "link-down wake clears the blocked flag and is delivered once");

    link(&r, 1);
    run(&r);
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_FULL, "hardware FULL before detach");
    lookup.HoldClose = 1;
    kicks = r.Kicks;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "detach with blocked sender");
    CHECK_EQ(r.Kicks, kicks + 1, "entering NcStopping kicks deferred work");
    run(&r);
    CHECK_EQ(r.Resources, 3, "pending detach wakes blocked sender");
    lookup.Done = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "finish pending detach");

    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_OK, "attach for scheduled wake");
    link(&r, 1);
    run(&r);
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_FULL, "hardware FULL before scheduling a wake");
    reap(&r, 0);
    link(&r, 0);
    run(&r);
    CHECK_EQ(r.Resources, 4, "link down preserves an already scheduled wake");
    lookup.HoldClose = 0;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after scheduled wake");

    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_OK, "reattach to test rundown");
    link(&r, 1);
    receiveFrame(&r, 1, 0);
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_FULL, "arm a resources notification before final OK");
    reap(&r, 0);
    links = r.Links;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING,
             "detach waits for scheduled resources and link down");
    CHECK(r.Resources == 4 && r.Links == links, "upcalls remain deferred to Run");
    run(&r);
    CHECK(r.Resources == 5 && r.Links == links + 1 && !r.Up,
          "Run delivers scheduled resources and link down before detach OK");
    CHECK_EQ(r.Indications, 1, "pending receive is drained during rundown");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after scheduled upcalls");
    run(&r);
    CHECK(r.Resources == 5 && r.Links == links + 1 && r.Indications == 1,
          "no resources, link or receive upcall after detach OK");

    /* Idle Attach always replaces Lookup before reading it. Omitting the
     * detach Lookup clear is equivalent through the public entry points. */
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_OK, "reattach after rundown");
    run(&r);
    CHECK_EQ(r.Indications, 1, "reattach sees no receive from old service");
    lookup.RefuseClose = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "initial Close refused");
    CHECK(r.Logs == 1 && r.LogValue == RDCU_NC_FAILURE, "log refused Close");
    lookup.RefuseClose = 0;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "retry refused Close");
    releaseFixture(&r, lk);
}

/* Host test. Core lock released. */
static void testFullDetachReattach(void)
{
    static RECORDER r;
    RDCU_LK *lk = setupFixture(&r);
    unsigned kicks;

    attachFixture(&r, lk);
    lookup.Full = 1;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_FULL, "hardware FULL before synchronous Close");
    kicks = r.Kicks;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING,
             "synchronous Close leaves blocked sender wake pending");
    CHECK_EQ(lookup.Closes, 1, "service already closed");
    CHECK_EQ(r.Kicks, kicks + 2, "stopping and closed each kick for rundown");
    CHECK(r.Resources == 0 && r.Links == 1 && r.Up,
          "detach defers wake and link down to Run");
    run(&r);
    CHECK(r.Resources == 1 && r.Links == 2 && !r.Up && r.Done == 0,
          "blocked sender gets one wake and link down before detach OK");
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES), RDCU_NC_SEND_DOWN,
             "refused packet can complete while detached service drains");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after blocked sender wake");
    run(&r);
    CHECK_EQ(r.Resources, 1, "no repeat wake after detach OK");

    lookup.Full = 0;
    attachFixture(&r, lk);
    CHECK(r.Resources == 1 && r.Links == 3 && r.Up,
          "reattach restores link without repeating the wake");
    link(&r, 0);
    run(&r);
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach reattached service");
    releaseFixture(&r, lk);
}

/* Host test. Core lock released. */
static void testDetachDuringRun(void)
{
    static RECORDER r;
    RDCU_LK *lk = setupFixture(&r);

    attachFixture(&r, lk);
    r.DetachOnLink = 1;
    link(&r, 0);
    run(&r);
    CHECK(r.Links == 2 && !r.Up && !r.DetachOnLink && lookup.Closes == 1,
          "link-down callback closed the service during Run");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after Run returns");
    releaseFixture(&r, lk);
}

/* Host test entry. No core lock held. */
int main(void)
{
    static RECORDER r;
    RDCU_LK *lk;
    RDCU_NC_LINKINFO info;
    RDCU_NC_STATS stats;
    XHCI_CM_NET_STATS cmStats;
    RDCU_U32 defaultRate = 1000000UL, disconnected = 1;
    unsigned i, kicks, firstCopy, firstDone;

    RdcuHostNoDialogs();
    lk = setupFixture(&r);
    if (!r.Nc) {
        return 1;
    }
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "no table yet");
    lookup.Ready = 1;
    r.Now = 0xfffffff0UL;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "zero MAC");
    r.Now += 4999;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "4999 ms across wrap");
    ++r.Now;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_FAILURE, "5000 ms MAC timeout");
    CHECK_EQ(lookup.Opens, 0, "timeout posts no open");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after timeout");
    CHECK_EQ(lookup.Closes, 0, "never close a service that was not opened");

    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "restart MAC wait");
    lookup.HaveMac = 1;
    lookup.HoldOpen = 1;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "open posted");
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_PENDING, "wait for open done");
    CHECK_EQ(lookup.Opens, 1, "open posted once");
    CHECK(!RdcuNcIsAttached(r.Nc), "not attached until service done");
    lookup.Done = 1;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_OK, "open done");
    CHECK(RdcuNcIsAttached(r.Nc), "attached");
    query(&r, NC_OID_GEN_LINK_SPEED, &defaultRate, sizeof(defaultRate));
    query(&r, NC_OID_GEN_MEDIA_CONNECT_STATUS, &disconnected,
          sizeof(disconnected));
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES), RDCU_NC_SEND_DOWN,
             "send while link down");
    receiveFrame(&r, 1, 0);
    link(&r, 1);
    CHECK_EQ(r.Links, 0, "link notification deferred");
    run(&r);
    CHECK(r.Links == 1 && r.Up, "link up from Run");
    RdcuNcLinkInfo(r.Nc, &info);
    CHECK(info.LinkUp && info.Mbps == 20000 && info.MaxFrame == 1514 &&
          memcmp(info.Mac, mac, sizeof(mac)) == 0, "link information");

    kicks = r.Kicks;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_ACCEPTED, "initial send");
    CHECK_EQ(r.Kicks, kicks + 1, "accepted send kicks the timer");
    lookup.Full = 1;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[1], PACKET_BYTES), RDCU_NC_SEND_FULL,
             "no descriptors");
    CHECK_EQ(r.Resources, 0, "no synchronous resources notification");
    lookup.Full = 0;
    kicks = r.Kicks;
    reap(&r, 1);
    CHECK_EQ(r.Kicks, kicks + 1, "TxDone wake kicks the timer");
    CHECK(r.Done == 0 && r.Resources == 0, "TX callbacks deferred");

    for (i = 1; i <= 3; ++i) {
        receiveFrame(&r, i, 0);
    }
    CHECK(r.Indications == 0 && r.Batches == 0, "receive deferred");
    r.SendOnReceive = r.SendOnDone = 1;
    run(&r);
    CHECK(r.Indications == 3 && r.Batches == 1, "three frames in one batch");
    CHECK(r.Done == 1 && r.DoneTokens[0] == r.Packets[0] && r.DoneOk[0],
          "initial token completes");
    CHECK_EQ(r.Resources, 1, "resources signalled once after FULL");
    reap(&r, 2);
    run(&r);
    CHECK(r.Done == 3 && r.DoneTokens[1] == r.Packets[1] && r.DoneOk[1] &&
          r.DoneTokens[2] == r.Packets[2] && r.DoneOk[2], "completion FIFO");
    CHECK_EQ(r.Resources, 1, "no spurious resources notification");
    CHECK_EQ(r.Copies, 3, "one copy for each send accepted");

    for (i = 4; i <= 4 + TEST_SLOTS; ++i) {
        receiveFrame(&r, i, 0);
    }
    r.InjectReceive = 1;
    run(&r);
    CHECK(r.Indications == 67 && r.Batches == 2, "ring full, slot pinned");
    receiveFrame(&r, 68, XHCI_CM_NET_RX_CRC_ERROR);
    run(&r);
    CHECK_EQ(r.Batches, 2, "invalid receive opens no batch");
    testOids(&r);
    cmStats.Size = sizeof(cmStats);
    ++r.InTable;
    lookup.Callbacks.Stats(lookup.Client, &cmStats);
    --r.InTable;
    CHECK(cmStats.TxPackets == 3 && cmStats.TxBytesLo == 3 * PACKET_BYTES &&
          cmStats.RxPackets == 67 && cmStats.RxNoBuffer == 2 &&
          cmStats.RxErrors == 1 && cmStats.RxNotUp == 1 &&
          cmStats.TxFullWaits == 1 && cmStats.TxDown == 1,
          "CM statistics match core counters");

    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES),
             RDCU_NC_SEND_ACCEPTED, "send before link down");
    link(&r, 0);
    CHECK_EQ(r.Links, 1, "link-down notification deferred");
    run(&r);
    CHECK(r.Links == 2 && !r.Up, "link down");
    CHECK(r.Done == 4 && r.DoneTokens[3] == r.Packets[0] && r.DoneOk[3],
          "link down preserves committed success");
    lookup.HoldClose = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "close posted");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING, "wait for close done");
    CHECK_EQ(lookup.Closes, 1, "close posted once");
    lookup.Done = 1;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "close done");
    CHECK(!RdcuNcIsAttached(r.Nc), "detached");
    kicks = r.Kicks;
    link(&r, 1);
    receiveFrame(&r, 68, 0);
    ++r.InTable;
    lookup.Callbacks.TxDone(lookup.Client, 1);
    --r.InTable;
    run(&r);
    CHECK(r.Kicks == kicks && r.Links == 2 && r.Indications == 67 &&
          r.Done == 4, "stale table callbacks ignored after close");
    RdcuNcGetStats(r.Nc, &stats);
    CHECK(stats.TxOk == 4 && stats.TxErr == 0 && stats.RxOk == 67 &&
          stats.RxNotUp == 1, "stale callbacks leave counters alone");

    lookup.HoldOpen = lookup.HoldClose = 0;
    CHECK_EQ(RdcuNcAttachStep(r.Nc, lk), RDCU_NC_OK, "synchronous reattach");
    link(&r, 1);
    run(&r);
    firstCopy = r.Copies;
    firstDone = r.Done;
    for (i = 0; i < TEST_SLOTS; ++i) {
        CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[(firstCopy + i) % 3],
                            PACKET_BYTES), RDCU_NC_SEND_ACCEPTED, "fill TX FIFO");
    }
    CHECK(r.Nc->TxCount == NC_DEPTH && r.Nc->TxReady != 0,
          "full software FIFO holds committed tokens");
    /* Every queued token is ready at commit, so deleting only the
     * TxReady predicate from the FIFO-full wake is equivalent. */
    kicks = r.Kicks;
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[0], PACKET_BYTES), RDCU_NC_SEND_FULL,
             "TX FIFO bounds apply even with hardware space");
    CHECK_EQ(r.Kicks, kicks + 1, "FIFO FULL kicks a resources notification");
    run(&r);
    CHECK_EQ(r.Done, firstDone + TEST_SLOTS, "all FIFO tokens completed");
    CHECK_EQ(r.Resources, 2, "resources signalled after freeing a FIFO slot");
    for (i = 0; i < TEST_SLOTS; ++i) {
        CHECK(r.DoneTokens[firstDone + i] == r.Packets[(firstCopy + i) % 3] &&
              r.DoneOk[firstDone + i], "full FIFO completed in order");
    }
    CHECK_EQ(RdcuNcSend(r.Nc, r.Packets[r.Copies % 3], PACKET_BYTES),
             RDCU_NC_SEND_ACCEPTED, "send before detach");
    kicks = r.Kicks;
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_PENDING,
             "detach leaves uncompleted token for Run");
    CHECK_EQ(r.Kicks, kicks + 2, "stopping and closed each kick pending work");
    run(&r);
    CHECK(r.Done == firstDone + TEST_SLOTS + 1 && r.DoneOk[r.Done - 1],
          "detach preserves committed success through Run");
    CHECK_EQ(RdcuNcDetachStep(r.Nc), RDCU_NC_OK, "detach after Run drains TX");

    releaseFixture(&r, lk);
    testSilentReap();
    testCopyRaces();
    testOpenAndReceive();
    testResourcesAndDetach();
    testFullDetachReattach();
    testDetachDuringRun();
    printf("test_nc_core: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
