/*
 * test_net_upq.c - the deferred upcalls' queues of xhcinet.sys on 98 SE
 * and ME (src/net/net_upq.c; design record 35 section 7.8, task 48.38):
 * one timer asked for until the routine finds every queue empty, none
 * while it runs or after the halt; the completions in order with the
 * reset's after those queued before it; the frame ring in order across
 * its wrap with every byte kept, a frame that does not fit refused and
 * the ring whole again once empty, frames of up to 65550 bytes; the
 * halt's stop and cancel, the queues still delivered by a run after it.
 */

#include <stdio.h>
#include <string.h>
#include "../wdm/net/rdcu_net_upq.h"
#include "../src/wdm/net/ndis5/rdcu_n5_trace.h"
#include "test_harness.h"

/* A fake packet: its link slot and an id. */
typedef struct {
    PVOID Next;
    ULONG Id;
} ITEM;

static ITEM items[64];
static UCHAR ring[16384];
static UCHAR big[262144];
static UCHAR frame[70000];

static PVOID *link(PVOID item)
{
    return &((ITEM *)item)->Next;
}

static ULONG idOf(PVOID p)
{
    return ((ITEM *)p)->Id;
}

static void init(PNET_UPQ q, PUCHAR r, ULONG size)
{
    ULONG i;

    for (i = 0; i < 64; i++) {
        items[i].Next = (PVOID)1;
        items[i].Id = i;
    }
    NetUpqInit(q, r, size);
}

/* A frame of `len` bytes whose bytes say its number. */
static const UCHAR *mk(ULONG no, ULONG len)
{
    ULONG i;

    for (i = 0; i < len; i++) {
        frame[i] = (UCHAR)(no * 7 + i);
    }
    return frame;
}

static int same(const UCHAR *p, ULONG no, ULONG len)
{
    ULONG i;

    for (i = 0; i < len; i++) {
        if (p[i] != (UCHAR)(no * 7 + i)) {
            return 0;
        }
    }
    return 1;
}

/* One timer until the routine is done; none while it runs. */
static void testArm(void)
{
    NET_UPQ q;
    PVOID done;
    const UCHAR *f;
    ULONG len;
    ULONG reset;
    ULONG tag;

    init(&q, ring, sizeof(ring));
    CHECK_EQ(NetUpqBusy(&q), 0UL, "idle at the start");
    CHECK_EQ(NetUpqPending(&q), 0UL, "nothing pending");
    CHECK_EQ(NetUpqRx(&q, mk(0, 60), 60, 0), 1UL, "the first frame asks a timer");
    CHECK_EQ(NetUpqRx(&q, mk(1, 1514), 1514, 1), 0UL, "a second does not");
    CHECK_EQ(NetUpqDone(&q, &items[2], link), 0UL, "nor a completion");
    CHECK_EQ(NetUpqReset(&q), 0UL, "nor a reset");
    CHECK_EQ(NetUpqBusy(&q), 1UL, "busy with a timer set");
    CHECK_EQ(NetUpqPending(&q), 1UL, "pending");

    NetUpqEnter(&q);
    CHECK_EQ(q.Runs, 1UL, "one run");
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 1UL, "work");
    CHECK(done == &items[2] && items[2].Next == NULL, "the completion");
    CHECK_EQ(reset, 1UL, "the reset");
    CHECK(f != NULL && len == 60 && same(f, 0, 60), "the first frame");
    /* Queued while the routine runs: no timer, the same run takes it. */
    CHECK_EQ(NetUpqDone(&q, &items[4], link), 0UL, "no timer while it runs");
    NetUpqRxPop(&q);
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 1UL, "more work");
    CHECK(done == &items[4], "the late completion");
    CHECK_EQ(reset, 0UL, "the reset once only");
    CHECK(f != NULL && len == 1514 && same(f, 1, 1514), "the second frame");
    NetUpqRxPop(&q);
    CHECK_EQ(NetUpqRx(&q, mk(3, 100), 100, 3), 0UL, "no timer for a late frame");
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 1UL, "the late frame");
    CHECK(done == NULL && reset == 0 && len == 100 && same(f, 3, 100),
          "the late frame alone");
    NetUpqRxPop(&q);
    CHECK_EQ(NetUpqBusy(&q), 1UL, "still busy until an empty take");
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 0UL, "empty");
    CHECK(done == NULL && f == NULL && reset == 0, "nothing returned");
    CHECK_EQ(NetUpqBusy(&q), 0UL, "done: no timer, not running");
    CHECK_EQ(NetUpqDone(&q, &items[5], link), 1UL, "after it, a timer again");
}

/* Completions in order through the link; the reset after them. */
static void testOrder(void)
{
    NET_UPQ q;
    PVOID done;
    PVOID p;
    const UCHAR *f;
    ULONG len;
    ULONG reset;
    ULONG tag;
    ULONG i;
    ULONG ok;

    init(&q, ring, sizeof(ring));
    for (i = 10; i < 20; i++) {
        (VOID)NetUpqDone(&q, &items[i], link);
    }
    (VOID)NetUpqReset(&q);
    NetUpqEnter(&q);
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 1UL, "work");
    ok = 1;
    i = 10;
    for (p = done; p != NULL; p = *link(p)) {
        if (idOf(p) != i) {
            ok = 0;
        }
        i++;
    }
    CHECK(ok && i == 20, "ten completions in the order queued");
    CHECK_EQ(reset, 1UL, "the reset due after them, in the same take");
    CHECK(f == NULL, "no frame");
    CHECK(q.DoneHead == NULL && q.DoneTail == NULL, "the list emptied");
    (VOID)NetUpqDone(&q, &items[20], link);
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 1UL, "later");
    CHECK(done == &items[20] && *link(done) == NULL && reset == 0,
          "the later completion alone");
}

/* Frames of varied lengths in order across many wraps, every byte kept;
 * the ring never overruns what is held. */
static void testRing(void)
{
    NET_UPQ q;
    PVOID done;
    const UCHAR *f;
    ULONG len;
    ULONG reset;
    ULONG tag;
    ULONG put;
    ULONG got;
    ULONG k;
    ULONG r;
    ULONG lens[7];
    ULONG ok;
    ULONG held;

    lens[0] = 60;
    lens[1] = 1514;
    lens[2] = 61;
    lens[3] = 999;
    lens[4] = 14;
    lens[5] = 4093;
    lens[6] = 1;
    init(&q, ring, sizeof(ring));
    NetUpqEnter(&q);
    put = 0;
    got = 0;
    ok = 1;
    for (k = 0; k < 4000; k++) {
        /* Three in, two out, until it refuses; then drain a little. */
        r = NetUpqRx(&q, mk(put, lens[put % 7]), lens[put % 7], put);
        if (r == 2) {
            held = q.Frames;
            CHECK(held != 0 || lens[put % 7] > sizeof(ring),
                  "a refusal only when something is held");
        } else {
            put++;
        }
        if (k % 3 == 2 || r == 2) {
            if (NetUpqTake(&q, &done, &reset, &f, &len, &tag) && f != NULL) {
                if (len != lens[got % 7] || !same(f, got, len) ||
                    tag != got) {
                    ok = 0;
                }
                NetUpqRxPop(&q);
                got++;
            }
        }
        if (q.Used > q.Size) {
            ok = 0;
        }
    }
    while (NetUpqTake(&q, &done, &reset, &f, &len, &tag)) {
        if (f == NULL) {
            continue;
        }
        if (len != lens[got % 7] || !same(f, got, len)) {
            ok = 0;
        }
        NetUpqRxPop(&q);
        got++;
    }
    CHECK(ok, "every frame in order with its tag, every byte kept, never overrun");
    CHECK(put == got && put > 1000, "every frame queued was read");
    CHECK(q.Used == 0 && q.Head == 0 && q.Tail == 0 && q.Frames == 0,
          "the ring whole again when empty");
    CHECK(q.Refused != 0, "the ring filled at times");

    /* A full ring refuses; once read it takes the frame. */
    init(&q, ring, sizeof(ring));
    for (k = 0; k < 4; k++) {
        CHECK(NetUpqRx(&q, mk(k, 4088), 4088, k) != 2, "four of 4096 fit");
    }
    CHECK(q.Used == 16384 && q.Tail == 0, "the ring exactly full");
    CHECK_EQ(NetUpqRx(&q, mk(9, 4088), 4088, 9), 2UL, "a fifth does not");
    CHECK_EQ(q.Refused, 1UL, "counted");
    CHECK_EQ(NetUpqRx(&q, mk(9, 1), 1, 9), 2UL, "nor a byte");
    CHECK_EQ(NetUpqRx(&q, mk(9, 0), 0, 9), 2UL, "an empty frame refused");
    NetUpqEnter(&q);
    (VOID)NetUpqTake(&q, &done, &reset, &f, &len, &tag);
    NetUpqRxPop(&q);
    CHECK(tag == 0, "the first frame's tag");
    CHECK_EQ(NetUpqRx(&q, mk(10, 4088), 4088, 10), 0UL, "room again: at the start");
    CHECK_EQ(q.Tail, 4096UL, "after the marker-free wrap");
}

/* Frames up to 65550 bytes through a 256 KiB ring, wrapping. */
static void testBig(void)
{
    NET_UPQ q;
    PVOID done;
    const UCHAR *f;
    ULONG len;
    ULONG reset;
    ULONG tag;
    ULONG k;
    ULONG ok;

    init(&q, big, sizeof(big));
    NetUpqEnter(&q);
    ok = 1;
    for (k = 0; k < 20; k++) {
        CHECK(NetUpqRx(&q, mk(k, 65550), 65550, k) != 2, "a 65550-byte frame");
        CHECK(NetUpqRx(&q, mk(k + 100, 1514), 1514, k + 100) != 2, "and a small one");
        if (k >= 2) {
            (VOID)NetUpqTake(&q, &done, &reset, &f, &len, &tag);
            if (len != 65550 || !same(f, k - 2, 65550)) {
                ok = 0;
            }
            NetUpqRxPop(&q);
            (VOID)NetUpqTake(&q, &done, &reset, &f, &len, &tag);
            if (len != 1514 || !same(f, k - 2 + 100, 1514)) {
                ok = 0;
            }
            NetUpqRxPop(&q);
        }
    }
    CHECK(ok, "big and small frames in order across the wraps");
    CHECK_EQ(q.Refused, 0UL, "none refused with two of each held");
}

/* The halt: no timer after the stop; a cancelled timer clears the state;
 * what is queued is still delivered, in order, by a run. */
static void testStop(void)
{
    NET_UPQ q;
    PVOID done;
    const UCHAR *f;
    ULONG len;
    ULONG reset;
    ULONG tag;

    init(&q, ring, sizeof(ring));
    CHECK_EQ(NetUpqRx(&q, mk(0, 64), 64, 0), 1UL, "a timer");
    NetUpqStop(&q);
    CHECK_EQ(NetUpqDone(&q, &items[1], link), 0UL, "none after the stop");
    CHECK_EQ(NetUpqBusy(&q), 1UL, "the set timer still counts");
    NetUpqCancelled(&q);
    CHECK_EQ(NetUpqBusy(&q), 0UL, "cancelled: idle");
    (VOID)NetUpqDone(&q, &items[2], link);
    (VOID)NetUpqReset(&q);
    CHECK_EQ(NetUpqBusy(&q), 0UL, "still no timer after the stop");
    CHECK_EQ(NetUpqPending(&q), 1UL, "still pending");
    NetUpqEnter(&q);
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 1UL, "a run");
    CHECK(done == &items[1] && *link(done) == &items[2] &&
          items[2].Next == NULL, "both completions in order");
    CHECK_EQ(reset, 1UL, "the reset after them");
    CHECK(f != NULL && len == 64 && same(f, 0, 64), "the frame");
    NetUpqRxPop(&q);
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 0UL, "empty");
    CHECK_EQ(NetUpqPending(&q), 0UL, "nothing pending");
    CHECK_EQ(NetUpqBusy(&q), 0UL, "idle");
    CHECK(q.Used == 0 && q.Frames == 0, "the ring empty");

    /* A stop while the routine runs: it ends on its empty take. */
    init(&q, ring, sizeof(ring));
    (VOID)NetUpqRx(&q, mk(0, 64), 64, 0);
    NetUpqEnter(&q);
    NetUpqStop(&q);
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 1UL, "work");
    NetUpqRxPop(&q);
    CHECK_EQ(NetUpqTake(&q, &done, &reset, &f, &len, &tag), 0UL, "empty");
    CHECK_EQ(NetUpqBusy(&q), 0UL, "the routine ended");
}

/* A D3 with completions queued and the routine held off past 2 s: the
 * power request is not answered (no quiescence) for as long as the
 * routine has not run, every completion comes from the routine before
 * it is, the queues then ask for no timer until the D0, and the D0 sets
 * one for what was queued meanwhile. The worker's loop is modelled one
 * millisecond a pass, as the miniport's NdisMSleep(1000) loop. */
static void testPower(void)
{
    NET_UPQ q;
    PVOID done;
    PVOID p;
    const UCHAR *f;
    ULONG len;
    ULONG reset;
    ULONG tag;
    ULONG ms;
    ULONG answered;
    ULONG delivered;
    ULONG i;

    init(&q, ring, sizeof(ring));
    CHECK_EQ(NetUpqDone(&q, &items[0], link), 1UL, "a timer for the first");
    for (i = 1; i < 6; i++) {
        (VOID)NetUpqDone(&q, &items[i], link);
    }
    (VOID)NetUpqRx(&q, mk(1, 100), 100, 1);
    CHECK_EQ(NetUpqResume(&q), 0UL, "the D3's resume: a timer already set");
    answered = 0;
    delivered = 0;
    for (ms = 0; ms < 3000 && !answered; ms++) {
        answered = NetUpqQuiesce(&q);
    }
    CHECK_EQ(answered, 0UL, "not answered in 3 s while the routine is held");
    CHECK_EQ(q.Stopped, 0UL, "the queues not stopped meanwhile");
    /* The routine runs at last. */
    NetUpqEnter(&q);
    CHECK_EQ(NetUpqQuiesce(&q), 0UL, "not while the routine runs");
    while (NetUpqTake(&q, &done, &reset, &f, &len, &tag)) {
        for (p = done; p != NULL; p = *link(p)) {
            if (idOf(p) == delivered) {
                delivered++;
            }
        }
        if (f != NULL) {
            NetUpqRxPop(&q);
        }
        CHECK_EQ(NetUpqQuiesce(&q), 0UL, "not before the routine is done");
    }
    CHECK_EQ(delivered, 6UL, "every completion made by the routine, in order");
    CHECK_EQ(NetUpqQuiesce(&q), 1UL, "then answered");
    CHECK_EQ(q.Stopped, 1UL, "and the queues stopped");
    CHECK_EQ(NetUpqDone(&q, &items[7], link), 0UL, "no timer while asleep");
    CHECK_EQ(NetUpqBusy(&q), 0UL, "nothing running or set");
    CHECK_EQ(NetUpqResume(&q), 1UL, "the D0 sets one for what waited");
    CHECK_EQ(q.Stopped, 0UL, "delivery again");
    CHECK_EQ(NetUpqResume(&q), 0UL, "and not twice");
    init(&q, ring, sizeof(ring));
    CHECK_EQ(NetUpqQuiesce(&q), 1UL, "an idle D3 is answered at once");
    CHECK_EQ(NetUpqResume(&q), 0UL, "and its D0 sets no timer");
}


/* Compile the real upcall routing and worker against a small NDIS double. */
#define NET_DEFER 1
#define NET_DIAG 0
#define NET_WORK_NONE 0UL
#define NET_WORK_D0 1UL
#define NET_WORK_D3 2UL
#define NET_WORK_EXIT 3UL
#define NET_OPEN_RETRY_US 250000UL
#define NET_OPEN_RETRY_LIMIT 240UL
#define XHCI_CM_NET_OK 0L
#define XHCI_CM_NET_E_STATE (-2L)
#define NDIS_STATUS_FAILURE 0xC0000001UL
#define NET_RX_PACKET 1
#define NET_RX_DROPPED 2
#define NET_RXF_CRC_ERROR 1
#define NET_RXF_OVERFLOW 2
#define NET_UP_HALT_MS 2000UL
#define IO_NO_INCREMENT 0
#define DISPATCH_LEVEL 2
#define STATUS_SUCCESS 0
#define STATUS_TIMEOUT 0x102L
#define Executive 0
#define KernelMode 0
#define NDIS_STATUS_SUCCESS 0UL
#define NDIS_STATUS_RESOURCES 0xC000009AUL
#define NDIS_STATUS_MEDIA_CONNECT 0x4001000BUL
#define NDIS_STATUS_MEDIA_DISCONNECT 0x4001000CUL
#define NET_STATUS_DOWN 0xC001001FUL
#define NDIS_SET_PACKET_STATUS(p, s) ((p)->Status = (s))
#define NDIS_GET_PACKET_STATUS(p) ((p)->Status)
#define NET_NEXT(p) (*(PNDIS_PACKET *)&(p)->MiniportReserved[0])
#define NET_DONE_STATUS(p) ((p)->Status)
#ifndef UNREFERENCED_PARAMETER
#define UNREFERENCED_PARAMETER(p) ((VOID)(p))
#endif

typedef ULONG NDIS_STATUS;
typedef ULONG KIRQL;
typedef LONG NTSTATUS;
typedef struct { LONG QuadPart; } LARGE_INTEGER;
typedef struct {
    PVOID MiniportReserved[1];
    NDIS_STATUS Status;
} NDIS_PACKET, *PNDIS_PACKET;
typedef struct {
    ULONG PeerPrtcstns;
    UCHAR Mac[6];
} NET_CM_INFO;
typedef struct {
    PVOID Handle;
    NET_UPQ Upq;
    ULONG UpLock, TxLock, UpTimer[2], UpNext, UpGen;
    ULONG Serialized, CopyReceives, Defer, UpMedia, UpPowerPending, UpPowerStop;
    NDIS_STATUS UpPowerStatus;
    ULONG WorkReq, WorkStop, WorkEvent, WorkExited, OpenRetry;
    ULONG PowerD3, Halting, ResetGate, ResetPending, TxActive;
    ULONG LinkUp, LinkGen, RxSeenGen, PeerStns, RateMbps, BigLogged;
    ULONG Rx, RxNotUp, RxNoBuffer;
    ULONG Filter, TxOk;
#if NET_DP_TRACE
    ULONG TraceSendFail, TraceRxCb, TraceRxDropOther;
    ULONG TraceLinkUp, TraceLinkDown;
#endif
    UCHAR Mac[6];
} NET_ADAPTER, *PNET_ADAPTER;

enum call_kind { MEDIA, MEDIA_COMPLETE, SET_COMPLETE, SEND, RECEIVE, RESET };
enum call_context { FOREIGN, TIMER };
static struct {
    enum call_kind kind;
    enum call_context context;
    NDIS_STATUS status;
    ULONG power_d3;
} calls[32];
static unsigned int call_count;
static enum call_context context;
static unsigned int locks;
static int timer_armed;
static LONG open_status;
static int open_link;
static NET_ADAPTER adapter;
static NDIS_PACKET rx_packet;

#if NET_DP_TRACE
static int trace_recording;
static ULONG completion_traces;
static ULONG drop_traces;
static ULONG trace_status;
static ULONG trace_drops;

ULONG NetTraceIncrement(ULONG *count)
{
    return ++(*count);
}

VOID netEarlyTrace(const char *label, ULONG value)
{
    if (!trace_recording) {
        return;
    }
    if (strcmp(label, "net.dp.tx.complete") == 0) {
        completion_traces++;
        trace_status = value;
    } else if (strcmp(label, "net.dp.rx.drop.state") == 0) {
        drop_traces++;
        trace_drops = value;
    }
}
#endif

static VOID record(enum call_kind kind, PVOID handle, NDIS_STATUS status)
{
    CHECK(handle == &adapter && locks == 0, "upcall uses adapter without driver locks");
    CHECK(call_count < sizeof(calls) / sizeof(calls[0]), "recorder capacity");
    if (call_count < sizeof(calls) / sizeof(calls[0])) {
        calls[call_count].kind = kind;
        calls[call_count].context = context;
        calls[call_count].status = status;
        calls[call_count++].power_d3 = adapter.PowerD3;
    }
}

static VOID expect_call(unsigned int index, enum call_kind kind,
                        enum call_context where, NDIS_STATUS status)
{
    CHECK(index < call_count && calls[index].kind == kind &&
          calls[index].context == where && calls[index].status == status,
          "upcall kind, context and status match");
}

#define NdisMIndicateStatus(h, s, b, n) record(MEDIA, h, s)
#define NdisMIndicateStatusComplete(h) record(MEDIA_COMPLETE, h, 0)
#define NdisMSetInformationComplete(h, s) record(SET_COMPLETE, h, s)
#define NdisMSendComplete(h, p, s) ((VOID)(p), record(SEND, h, s))
#define NdisMIndicateReceivePacket(h, p, n) record(RECEIVE, h, (*(p))->Status)
#define NdisMResetComplete(h, s, b) record(RESET, h, s)

#define NdisAcquireSpinLock(p) (++*(p), ++locks)
#define NdisReleaseSpinLock(p) (--*(p), --locks)
#define NdisMSetTimer(p, ms) ((VOID)(p), ++timer_armed)
#define NdisMCancelTimer(p, c) ((VOID)(p), *(c) = FALSE)
#define KeRaiseIrql(level, old) (*(old) = 0)
#define KeLowerIrql(old) ((VOID)(old))
#define KeClearEvent(p) ((VOID)(p))
#define KeSetEvent(p, i, w) ((VOID)(p))
#define KeWaitForSingleObject(p, r, m, a, t) ((VOID)(p), (VOID)(t), STATUS_TIMEOUT)
#define PsTerminateSystemThread(s) ((VOID)(s))
#define NetCmLog(a, l, v) ((VOID)(a), (VOID)(v))
#define NetServe(a) ((VOID)(a))
#define NetCmClose(a) ((VOID)(a))
#define netWait(p) ((VOID)(p))
#define netSendsQuiet(a, s) ((VOID)(a))
#define NetCmIfMacMoved(m, i) 0
#define NetCmIfRateMbps(i) 0
#define NetRxReset(r) ((VOID)(r))
#define NetReturnPacket(a, p) ((VOID)(a), (VOID)(p))

VOID NTAPI NetCbLinkChange(PVOID ctx, BOOLEAN up);

static LONG NetCmOpen(PNET_ADAPTER a, BOOLEAN deferState)
{
    (VOID)deferState;
    if (open_link) {
        NetCbLinkChange(a, TRUE);
    }
    return open_status;
}

static ULONG NetCmQuery(PNET_ADAPTER a, NET_CM_INFO *info)
{
    (VOID)a;
    memset(info, 0, sizeof(*info));
    return 1;
}

static ULONG NetRxFrame(ULONG *rx, const UCHAR *frame, ULONG length,
                        ULONG flags, const UCHAR **pkt, PULONG len, PULONG why)
{
    (VOID)rx;
    (VOID)flags;
    *pkt = frame;
    *len = length;
    *why = 0;
    return NET_RX_PACKET;
}

static VOID netResetDone(PNET_ADAPTER a);
static VOID netUpcalls(PVOID s1, PVOID ctx, PVOID s2, PVOID s3);

static VOID run_timer(void)
{
    enum call_context previous = context;

    CHECK_EQ(timer_armed, 1, "exactly one NDIS timer armed");
    timer_armed = 0;
    context = TIMER;
    netUpcalls(NULL, &adapter, NULL, NULL);
    context = previous;
}

static VOID NdisMSleep(ULONG us)
{
    (VOID)us;
    run_timer();
}

/* Model the packet-pool handoff through the real receive upcall wrapper. */
static VOID netIndicateUp(PNET_ADAPTER a, PNDIS_PACKET p, ULONG len, ULONG low);
static VOID netDeliver(PNET_ADAPTER a, const UCHAR *pkt, ULONG len)
{
    CHECK(pkt != NULL && len == 60, "assembled frame reaches receive delivery");
    netIndicateUp(a, &rx_packet, len, a->Defer);
}

/* The worker shutdown shim is specific to the kernel thread exit path. */
#define RdcuPlatIsNt() 1
#define IoIsWdmVersionAvailable(m, n) 1
#define netWorkerEnd9x(a) ((VOID)(a))
#include "n5_upcalls.inc"

static void init_adapter(ULONG serialized, ULONG defer)
{
    memset(&adapter, 0, sizeof(adapter));
    adapter.Handle = &adapter;
    adapter.Serialized = serialized;
    adapter.CopyReceives = serialized;
    adapter.Defer = defer;
    NetUpqInit(&adapter.Upq, ring, sizeof(ring));
    call_count = 0;
    context = FOREIGN;
    timer_armed = 0;
    open_link = 0;
}

static void testContexts(ULONG serialized, ULONG defer)
{
    NDIS_PACKET packet;
    enum call_context data_context = defer ? TIMER : FOREIGN;
    enum call_context control_context = serialized ? TIMER : FOREIGN;

    init_adapter(serialized, defer);
    NetCbLinkChange(&adapter, TRUE);
    NetCbReceive(&adapter, mk(0, 60), 60, 0);
    netSendDone(&adapter, &packet, NET_STATUS_DOWN);
    adapter.ResetPending = 1;
    adapter.ResetGate = 1;
    adapter.TxActive = 1;
    NdisAcquireSpinLock(&adapter.TxLock);
    (VOID)netTxEnd(&adapter);
    CHECK_EQ(call_count, serialized ? 0 : defer ? 2 : 5,
             "only direct routes call NDIS on the calling thread");
    if (defer) {
        run_timer();
    }
    CHECK_EQ(call_count, 5, "status pair, receive, send and reset delivered");
    expect_call(0, MEDIA, control_context, NDIS_STATUS_MEDIA_CONNECT);
    expect_call(1, MEDIA_COMPLETE, control_context, 0);
    expect_call(defer ? 2 : 3, SEND, data_context, NET_STATUS_DOWN);
    expect_call(defer ? 3 : 2, RECEIVE, data_context,
                defer ? NDIS_STATUS_RESOURCES : NDIS_STATUS_SUCCESS);
    expect_call(4, RESET, data_context, NDIS_STATUS_SUCCESS);
    CHECK_EQ(adapter.ResetGate, 0, "reset gate retired");

    NetCbLinkChange(&adapter, FALSE);
    CHECK_EQ(call_count, serialized ? 5 : 7, "link callback disconnect context");
    if (serialized) {
        run_timer();
    }
    expect_call(5, MEDIA, control_context, NDIS_STATUS_MEDIA_DISCONNECT);
    expect_call(6, MEDIA_COMPLETE, control_context, 0);

    NetCbLinkChange(&adapter, TRUE);
    if (serialized) {
        run_timer();
    }
    call_count = 0;
    NetCbReceive(&adapter, mk(1, 60), 60, 0);
    netSendDone(&adapter, &packet, NET_STATUS_DOWN);
    adapter.PowerD3 = 1;
    NdisAcquireSpinLock(&adapter.TxLock);
    NetUpSleep(&adapter);
    NdisReleaseSpinLock(&adapter.TxLock);
    adapter.WorkStop = 1;
    adapter.WorkReq = NET_WORK_D3;
    netWorker(&adapter);
    CHECK_EQ(call_count, serialized ? 0 : defer ? 4 : 5,
             "serialized worker makes no upcalls on its own thread");
    if (serialized) {
        CHECK(adapter.UpPowerPending && adapter.UpPowerStop &&
              adapter.UpMedia == NDIS_STATUS_MEDIA_DISCONNECT,
              "D3 completion and disconnect are both queued before the timer");
        run_timer();
    }
    CHECK_EQ(call_count, defer ? 4 : 5, "one D3 completion after the send and disconnect");
    if (defer) {
        expect_call(0, MEDIA, control_context, NDIS_STATUS_MEDIA_DISCONNECT);
        expect_call(1, MEDIA_COMPLETE, control_context, 0);
        expect_call(2, SEND, TIMER, NET_STATUS_DOWN);
        CHECK_EQ(adapter.Upq.Stopped, 1, "D3 stopped data delivery");
    } else {
        expect_call(2, MEDIA, FOREIGN, NDIS_STATUS_MEDIA_DISCONNECT);
        expect_call(3, MEDIA_COMPLETE, FOREIGN, 0);
    }
    expect_call(defer ? 3 : 4, SET_COMPLETE, control_context, NDIS_STATUS_SUCCESS);

    call_count = 0;
    adapter.WorkReq = NET_WORK_D0;
    open_status = XHCI_CM_NET_E_STATE;
    netWorker(&adapter);
    CHECK_EQ(call_count, serialized ? 0 : 1, "D0 completion follows registration mode");
    if (serialized) {
        run_timer();
    }
    expect_call(0, SET_COMPLETE, control_context, NDIS_STATUS_FAILURE);
    CHECK_EQ(adapter.PowerD3, 1, "failed D0 leaves the adapter asleep");

    adapter.WorkReq = NET_WORK_D0;
    open_status = XHCI_CM_NET_OK;
    open_link = serialized != 0;
    netWorker(&adapter);
    if (serialized) {
        CHECK_EQ(adapter.PowerD3, 1, "receive gate stays closed until the timer completes D0");
        CHECK(adapter.UpPowerPending && adapter.UpMedia == NDIS_STATUS_MEDIA_CONNECT,
              "D0 completion and connect are both queued before the timer");
        CHECK_EQ(call_count, 1, "serialized D0 makes no upcalls from the worker");
        run_timer();
    }
    CHECK_EQ(call_count, serialized ? 4 : 2, "one completion per D0 and one deferred link pair");
    expect_call(1, SET_COMPLETE, control_context, NDIS_STATUS_SUCCESS);
    CHECK_EQ(calls[1].power_d3, 0, "receive gate clears before the successful D0 upcall");
    if (serialized) {
        expect_call(2, MEDIA, TIMER, NDIS_STATUS_MEDIA_CONNECT);
        expect_call(3, MEDIA_COMPLETE, TIMER, 0);
    }
    CHECK_EQ(adapter.PowerD3, 0, "successful D0 wakes the adapter");
    CHECK_EQ(adapter.Upq.Stopped, 0, "delivery resumed");
    CHECK_EQ(NetUpqBusy(&adapter.Upq), 0, "timer idle after the last upcall");
}

static void testHaltPendingPower(void)
{
    init_adapter(1, 1);
    adapter.Halting = 1;
    adapter.PowerD3 = 1;
    NetUpPowerDone(&adapter, NDIS_STATUS_SUCCESS, 1);
    CHECK(adapter.UpPowerPending && timer_armed == 1 && call_count == 0,
          "halt starts with a queued D3 completion");

    NetUpStop(&adapter);
    CHECK_EQ(call_count, 1, "halt delivers the pending power completion once");
    expect_call(0, SET_COMPLETE, TIMER, NDIS_STATUS_SUCCESS);
    CHECK(!adapter.UpPowerPending && adapter.Upq.Stopped &&
          !NetUpqBusy(&adapter.Upq) && timer_armed == 0,
          "halt returns with the power request retired and the timer idle");
}

static void testHaltAfterD3(void)
{
    NDIS_PACKET packet;

    init_adapter(1, 1);
    adapter.PowerD3 = 1;
    NetUpPowerDone(&adapter, NDIS_STATUS_SUCCESS, 1);
    run_timer();
    CHECK(adapter.Upq.Stopped && !NetUpqBusy(&adapter.Upq) && timer_armed == 0,
          "D3 leaves delivery stopped and the timer idle");
    CHECK_EQ(call_count, 1, "D3 completes before halt");

    adapter.Halting = 1;
    netSendDone(&adapter, &packet, NET_STATUS_DOWN);
    CHECK(NetUpqPending(&adapter.Upq) && timer_armed == 0,
          "a send completion queued while stopped waits for halt");
    NetUpStop(&adapter);
    CHECK_EQ(call_count, 2, "halt drains the send without repeating the D3 completion");
    expect_call(0, SET_COMPLETE, TIMER, NDIS_STATUS_SUCCESS);
    expect_call(1, SEND, TIMER, NET_STATUS_DOWN);
    CHECK(adapter.Upq.Stopped && !NetUpqPending(&adapter.Upq) &&
          !NetUpqBusy(&adapter.Upq) && timer_armed == 0,
          "halt returns with delivery stopped and the queues empty");
}

static void testMediaCoalesces(void)
{
    init_adapter(1, 1);
    NetCbLinkChange(&adapter, TRUE);
    NetCbLinkChange(&adapter, FALSE);
    CHECK(call_count == 0 && timer_armed == 1,
          "both link changes wait for the same timer");
    run_timer();
    CHECK_EQ(call_count, 2, "the latest link change produces one indication pair");
    expect_call(0, MEDIA, TIMER, NDIS_STATUS_MEDIA_DISCONNECT);
    expect_call(1, MEDIA_COMPLETE, TIMER, 0);
    CHECK(!adapter.LinkUp && adapter.UpMedia == 0 &&
          !NetUpqBusy(&adapter.Upq) && timer_armed == 0,
          "link state and queue converge after one timer run");
}

/* Exercise the production event sites before any other upcall test has
 * advanced their static counters. The release leg has no trace sink. */
static void testDataTrace(void)
{
    ULONG i;
#if NET_DP_TRACE
    /* The two sites run at different rates. Neither may borrow the other's
     * first 16 samples or its interval. */
    ULONG send_samples = 0;
    ULONG drop_samples = 0;
    ULONG drops = 0;

    trace_recording = 1;
#endif
    init_adapter(0, 0);
    for (i = 1; i <= 129; i++) {
        call_count = 0;
        netSendUp(&adapter, &rx_packet, NET_STATUS_DOWN);
        if (i % 2 != 0) {
            NetCbReceive(&adapter, frame, 60, 0);
#if NET_DP_TRACE
            drops++;
            if (drops <= 16 || drops == 64) {
                drop_samples++;
                CHECK_EQ(trace_drops, 0, "receive rejected while link is down");
            }
#endif
        }
        CHECK_EQ(call_count, 1, "sampling preserves the send completion");
#if NET_DP_TRACE
        if (i <= 16 || i == 64 || i == 128) {
            send_samples++;
            CHECK_EQ(trace_status, NET_STATUS_DOWN, "send completion trace status");
        }
        CHECK_EQ(completion_traces, send_samples, "send trace first 16 and every 64th");
        CHECK_EQ(drop_traces, drop_samples, "receive drop has independent sampling");
#endif
    }
#if NET_DP_TRACE
    trace_recording = 0;
    CHECK_EQ(adapter.TraceSendFail, 129, "unsampled failures also counted");
    CHECK_EQ(adapter.TraceRxCb, 65, "all callbacks counted");
    CHECK_EQ(adapter.TraceRxDropOther, 65, "all receive refusals counted");
#endif
#if !NET_DP_TRACE
    /* There is no declaration for this value in the release build. */
    NET_TRACE_EVENT("net.dp.test.argument", qemu_only_value);
#endif
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    testDataTrace();
    testArm();
    testOrder();
    testRing();
    testBig();
    testStop();
    testPower();
    testContexts(1, 1); /* 98 FE: serialized, all upcalls through the timer. */
    testContexts(0, 1); /* 98 SE and Me: only data upcalls through the timer. */
    testContexts(0, 0); /* NT: direct data and control upcalls. */
    testHaltPendingPower();
    testHaltAfterD3();
    testMediaCoalesces();
    printf("test_net_upq: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
