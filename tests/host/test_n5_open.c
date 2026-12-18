/* Exercise the NDIS 5 startup worker and receive upcalls with a fake CM.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <setjmp.h>
#include <string.h>
#include "../wdm/net/ndis5/rdcunet.h"
#include "../wdm/net/ndis5/rdcu_n5_fe.h"
#include "test_harness.h"

#define NET_NEXT(p) ((p)->Next)
#define NET_DONE_STATUS(p) ((p)->Status)
#define NDIS_ATTRIBUTE_DESERIALIZE 0x00000020UL
#define NDIS_STATUS_RESOURCES 0xC000009AUL
#define NDIS_SET_PACKET_STATUS(p, status) ((p)->Status = (status))
#define NDIS_GET_PACKET_STATUS(p) ((p)->Status)
#define NDIS_SET_PACKET_HEADER_SIZE(p, len) ((p)->HeaderSize = (len))
#define NdisRecalculatePacketCounts(p) ((void)(p))

#define RX_POOL 8
#define RX_FRAGMENTS 3

static NET_ADAPTER adapter;
static NDIS_PACKET rxPackets[RX_POOL];
static NDIS_BUFFER rxBuffers[RX_POOL];
static UCHAR rxData[RX_POOL][NET_SMALL_MAX];
static PNDIS_PACKET lastPacket;
static NDIS_STATUS lastStatus;
static ULONG copyResources, copies;
static UCHAR protocolData[RX_FRAGMENTS][NET_SMALL_MAX];
static UINT protocolLength[RX_FRAGMENTS];
static jmp_buf receiveWait;
static XHCI_CM_NET_CALLBACKS callbacks;
static UCHAR ring[4096];
static UCHAR assembly[4096];
static UCHAR ethernet[60];
static LONG openResult;
static ULONG opens, closes, timeouts, errors, retryWaits;
static ULONG media, frames, timers, insideTimer, lockDepth;
static ULONG powerCompletions, stopInWait, powerInWait, finishOnJoin, freed;
static ULONG earlyWaits, shortSleeps;
static VOID netRetryOpen(PNET_ADAPTER a, ULONG attempt);
static ULONG netTakeWork(PNET_ADAPTER a, PULONG attempt);

#if NET_DP_TRACE
static ULONG retryMarkers, lateMarkers, lastLate;

ULONG NetTraceIncrement(ULONG *count)
{
    return ++*count;
}

VOID netEarlyTrace(const char *label, ULONG value)
{
    if (strcmp(label, "net.cm.open.retry") == 0) {
        CHECK_EQ(value, ++retryMarkers, "one-based retry marker");
    } else if (strcmp(label, "net.cm.open.late") == 0) {
        ++lateMarkers;
        lastLate = value;
        CHECK_EQ(value, (ULONG)openResult, "late Open marker has raw CM status");
        CHECK_EQ(retryMarkers, lateMarkers, "attempt precedes late status");
    }
}
#else
#define netEarlyTrace(label, value) ((void)0)
#endif

static VOID NdisAcquireSpinLock(NDIS_SPIN_LOCK *lock)
{
    CHECK(!*lock, "lock acquired once");
    CHECK(lock != &adapter.TxLock || !adapter.UpLock, "TxLock precedes UpLock");
    *lock = 1;
    ++lockDepth;
}

static VOID NdisReleaseSpinLock(NDIS_SPIN_LOCK *lock)
{
    CHECK(*lock, "release held lock");
    *lock = 0;
    --lockDepth;
}

static VOID NdisMSleep(ULONG us)
{
    CHECK_EQ(lockDepth, 0, "worker yields without spin locks");
    CHECK_EQ(us, 1000, "unsatisfied wait yields for one millisecond");
    ++shortSleeps;
}

NTSTATUS KeWaitForSingleObject(PVOID object, int reason, int mode,
                               BOOLEAN alertable, PLARGE_INTEGER timeout)
{
    CHECK_EQ(lockDepth, 0, "worker waits without spin locks");
    CHECK(object == &adapter.WorkEvent && reason == Executive &&
          mode == KernelMode && !alertable, "retry waits on the work event");
    CHECK(timeout && timeout->QuadPart == -(LONG)(NET_OPEN_RETRY_US - shortSleeps * 1000) * 10,
          "relative wait of 250 ms");
    CHECK(!adapter.WorkEvent.Signaled, "startup wake cleared before retry wait");
    ++retryWaits;
    if (earlyWaits) {
        --earlyWaits;
        return (NTSTATUS)-1;
    }
    if (stopInWait) {
        /* The two flags published by Halt and netStopWorker. */
        adapter.Halting = adapter.WorkStop = 1;
        KeSetEvent(&adapter.WorkEvent, IO_NO_INCREMENT, FALSE);
    }
    if (powerInWait) {
        adapter.PowerD3 = 1;
        adapter.WorkReq = powerInWait;
        KeSetEvent(&adapter.WorkEvent, IO_NO_INCREMENT, FALSE);
    }
    return adapter.WorkEvent.Signaled ? STATUS_SUCCESS : STATUS_TIMEOUT;
}

static VOID KeClearEvent(PKEVENT event)
{
    event->Signaled = 0;
}

LONG KeSetEvent(PKEVENT event, int increment, BOOLEAN wait)
{
    (void)increment;
    (void)wait;
    event->Signaled = 1;
    return 0;
}

static VOID netWait(PVOID object)
{
    ULONG attempt;

    if (object == &adapter.RxDrained) {
        CHECK(0, "Halt entered the receive wait with packets still out");
        longjmp(receiveWait, 1);
    }
    CHECK(object == &adapter.WorkExited && !lockDepth, "Halt joins worker unlocked");
    CHECK(adapter.Halting && adapter.WorkStop, "stop published before join");
    if (finishOnJoin) {
        /* Complete the Open admitted before Halt. Halt must keep the
         * table and adapter alive until this worker step finishes. */
        CHECK(!freed && !closes, "Halt keeps the CM open until after join");
        netRetryOpen(&adapter, finishOnJoin);
        CHECK(adapter.CmOpen, "racing Open is recorded for Halt to close");
    }
    CHECK_EQ(netTakeWork(&adapter, &attempt), NET_WORK_EXIT, "worker exits in Halt");
    CHECK_EQ(attempt, 0, "no retry admitted once Halt starts");
}

VOID NTAPI ObDereferenceObject(PVOID object)
{
    (void)object;
}

static ULONG netLiveSet(PNET_ADAPTER a, PNET_ADAPTER with)
{
    (void)a;
    (void)with;
    return 1;
}

static VOID netSendsQuiet(PNET_ADAPTER a, NDIS_STATUS status)
{
    (void)a;
    (void)status;
}

VOID NetUpStop(PNET_ADAPTER a)
{
    NetUpqStop(&a->Upq);
}

static VOID netFreeAdapter(PNET_ADAPTER a)
{
    CHECK(!a->CmOpen && !a->LinkUp && a->Upq.Stopped, "Halt closes before freeing");
    freed = 1;
}

#if NET_DP_TRACE
#define netTraceSummary(a, label) ((void)(a), (void)(label))
#endif

static VOID NdisMSetTimer(NDIS_MINIPORT_TIMER *timer, ULONG delay)
{
    (void)timer;
    CHECK_EQ(delay, 0, "normal upcall timer runs promptly");
    ++timers;
}

static VOID NdisMIndicateStatus(NDIS_HANDLE handle, NDIS_STATUS status, PVOID buf, ULONG len)
{
    (void)handle;
    (void)buf;
    (void)len;
    CHECK_EQ(lockDepth, 0, "media indicated unlocked");
    CHECK_EQ(insideTimer, adapter.Serialized, "media indication uses the expected context");
    CHECK_EQ(status, NDIS_STATUS_MEDIA_CONNECT, "late Open connects the medium");
    ++media;
}

static VOID NdisMIndicateStatusComplete(NDIS_HANDLE handle)
{
    (void)handle;
}

static VOID NdisMSetInformationComplete(NDIS_HANDLE handle, NDIS_STATUS status)
{
    (void)handle;
    CHECK(insideTimer && status == NDIS_STATUS_SUCCESS, "FE completes the power set from its timer with success");
    ++powerCompletions;
}

static VOID NdisMResetComplete(NDIS_HANDLE handle, NDIS_STATUS status, BOOLEAN reset)
{
    (void)handle;
    (void)status;
    (void)reset;
}

static VOID netSendUp(PNET_ADAPTER a, PNDIS_PACKET p, NDIS_STATUS status)
{
    (void)a;
    (void)p;
    (void)status;
}

static VOID NdisQueryPacket(PNDIS_PACKET packet, UINT *physical, UINT *count,
                            PNDIS_BUFFER *buffer, UINT *length)
{
    CHECK(!physical && !count && !length, "only the receive buffer is queried");
    *buffer = packet->Buffer;
}

static VOID NdisQueryBuffer(PNDIS_BUFFER buffer, PVOID *data, UINT *length)
{
    *data = buffer->Data;
    *length = buffer->Length;
}

static VOID NdisAdjustBufferLength(PNDIS_BUFFER buffer, UINT length)
{
    buffer->Length = length;
}

static VOID NdisMIndicateReceivePacket(NDIS_HANDLE handle, PPNDIS_PACKET packets,
                                       UINT count)
{
    PNDIS_BUFFER buffer = packets[0]->Buffer;

    CHECK(handle == adapter.Handle && count == 1, "one receive for the adapter");
    CHECK(!lockDepth && insideTimer == adapter.Defer, "receive indicated from its expected context");
    CHECK_EQ(media, 1, "media connect precedes frame indication");
    CHECK_EQ(packets[0]->HeaderSize, NET_ETH_HDR, "Ethernet header length");
    lastPacket = packets[0];
    lastStatus = NDIS_GET_PACKET_STATUS(lastPacket);
    ++frames;

    /* Serialized NDIS gives SUCCESS back implicitly in this model and
     * never calls NetReturnPacket. A protocol can copy on RESOURCES. */
    if (copyResources && lastStatus == NDIS_STATUS_RESOURCES) {
        CHECK(copies < RX_FRAGMENTS && buffer->Length <= NET_SMALL_MAX,
              "protocol copy fits");
        if (copies < RX_FRAGMENTS && buffer->Length <= NET_SMALL_MAX) {
            protocolLength[copies] = buffer->Length;
            memcpy(protocolData[copies], buffer->Data, buffer->Length);
            ++copies;
        }
    } else if (!copyResources) {
        CHECK(buffer->Length == sizeof(ethernet) &&
              !memcmp(ethernet, buffer->Data, sizeof(ethernet)),
              "indicated Ethernet frame matches the input in order");
    }
    /* The XP DDK receive guide: NDIS leaves SUCCESS in the packet after a
     * serialized RESOURCES indication, so only the supplied status counts. */
    if (adapter.Serialized && lastStatus == NDIS_STATUS_RESOURCES) {
        NDIS_SET_PACKET_STATUS(packets[0], NDIS_STATUS_SUCCESS);
    }
}

VOID NetServe(PNET_ADAPTER a)
{
    (void)a;
}

VOID NTAPI NetCbTxDone(PVOID ctx, ULONG count)
{
    (void)ctx;
    (void)count;
}

VOID NTAPI NetCbStats(PVOID ctx, PXHCI_CM_NET_STATS stats)
{
    (void)ctx;
    (void)stats;
}

ULONG NetCmQuery(PNET_ADAPTER a, PNET_CM_INFO info)
{
    (void)a;
    memset(info, 0, sizeof(*info));
    return 1;
}

ULONG NetCmIfRateMbps(const XHCI_CM_NET_INFO *info)
{
    (void)info;
    return 0;
}

ULONG NetCmIfMacMoved(const UCHAR *mac, const XHCI_CM_NET_INFO *info)
{
    return memcmp(mac, info->Mac, sizeof(info->Mac)) != 0;
}

static LONG NTAPI fakeOpen(PVOID ctx, const XHCI_CM_NET_CALLBACKS *cb,
                          PVOID client, const XHCI_CM_NET_CONFIG *cfg)
{
    CHECK(ctx == &adapter && client == &adapter && !lockDepth && !freed,
          "Open has a live adapter and can call back");
    CHECK_EQ(cfg->MaxFrame, adapter.MaxFrame, "original frame size used on retry");
    ++opens;
    if (openResult == XHCI_CM_NET_OK) {
        callbacks = *cb;
        if (adapter.Halting) {
            callbacks.LinkChange(client, TRUE);
        }
    }
    return openResult;
}

static VOID NTAPI fakeClose(PVOID ctx)
{
    CHECK(ctx == &adapter && !lockDepth && !freed, "Close precedes teardown");
    ++closes;
}

static VOID NTAPI fakeLog(PVOID ctx, const char *label, ULONG value)
{
    (void)ctx;
    if (!strcmp(label, "net.open.timeout")) {
        CHECK_EQ(value, NET_OPEN_RETRY_LIMIT, "timeout reports the retry count");
        ++timeouts;
    } else if (!strcmp(label, "net.open.fail")) {
        ++errors;
    }
}

static const char *vmmBuild;

static ULONG RdcuN5VmmVersion(void)
{
    return 0x040AUL;
}

static VOID RdcuRead9xVersion(RDCU_N5_VERSION *version, ULONG vmmVersion)
{
    CHECK_EQ(vmmVersion, 0x040AUL, "read uses the VMM version");
    if (vmmBuild != NULL) {
        CHECK(RdcuN5ParseVersion(vmmBuild, version), "parse fake VMM build");
    }
}

#include "test_n5_open.inc"

static void testInitializeBuild(const char *build, ULONG copy, ULONG serialized)
{
    vmmBuild = build;
    testInitializeModes(&adapter);
    CHECK_EQ(adapter.CopyReceives, copy, "netInitialize receive copy mode");
    CHECK_EQ(adapter.Serialized, serialized, "netInitialize serialized mode");
}

static void init(ULONG serialized)
{
    ULONG i;

    memset(&adapter, 0, sizeof(adapter));
    memset(&callbacks, 0, sizeof(callbacks));
    adapter.Cm.Header.Context = &adapter;
    adapter.Cm.Open = fakeOpen;
    adapter.Cm.Close = fakeClose;
    adapter.Cm.Log = fakeLog;
    adapter.CmHeld = 1;
    adapter.Handle = &adapter;
    adapter.MaxFrame = NET_SMALL_MAX;
    adapter.RxPackets = adapter.RxFreeCount = RX_POOL;
    for (i = 0; i < RX_POOL; ++i) {
        rxBuffers[i].Data = rxData[i];
        rxBuffers[i].Length = adapter.MaxFrame;
        rxPackets[i].Buffer = &rxBuffers[i];
        adapter.RxAll[i] = adapter.RxFree[i] = &rxPackets[i];
    }
    lastPacket = NULL;
    copyResources = copies = 0;
    adapter.Serialized = serialized;
    adapter.CopyReceives = serialized;
    adapter.Defer = 1; /* 98 FE and SE both defer receives. */
    NetUpqInit(&adapter.Upq, ring, sizeof(ring));
    NetRxInit(&adapter.Rx, assembly, sizeof(assembly));
    opens = closes = timeouts = errors = retryWaits = 0;
    media = frames = timers = insideTimer = lockDepth = 0;
    powerCompletions = stopInWait = powerInWait = finishOnJoin = freed = 0;
    earlyWaits = shortSleeps = 0;
    openResult = XHCI_CM_NET_E_STATE;
#if NET_DP_TRACE
    retryMarkers = lateMarkers = lastLate = 0;
#endif
}

static void timer(void)
{
    insideTimer = 1;
    netUpcalls(NULL, &adapter, NULL, NULL);
    insideTimer = 0;
}

static void haltAfterReceive(void)
{
    /* Stop the host run from hanging on the old receive ownership bug. */
    if (setjmp(receiveWait) == 0) {
        netHalt(&adapter);
    }
    CHECK(freed, "Halt freed the adapter after draining receives");
}

static void checkRxPool(void)
{
    CHECK_EQ(adapter.RxOut, 0, "no receive packet outstanding");
    CHECK_EQ(adapter.RxFreeCount, RX_POOL, "whole receive pool free");
#if NET_DIAG
    CHECK_EQ(adapter.DgBad, 0, "receive diagnostics found no ownership errors");
#endif
}

static void queueFrame(const UCHAR *frame, ULONG length)
{
    UCHAR usb4[4096];
    ULONG size = NetTxHeader(usb4, length, 0, 1, 0);

    memcpy(usb4 + size - length, frame, length);
    NetCbReceive(&adapter, usb4, size, 0);
}

static void beginReceive(ULONG serialized)
{
    init(serialized);
    NetCbLinkChange(&adapter, TRUE);
}

static void testSerializedReceive(void)
{
    ULONG i;

    beginReceive(1);
    for (i = 0; i < RX_POOL + 4; ++i) {
        memset(ethernet, (int)i, sizeof(ethernet));
        queueFrame(ethernet, sizeof(ethernet));
        CHECK_EQ(frames, i, "serialized receive deferred until the timer");
        timer();
        CHECK_EQ(frames, i + 1, "each serialized frame indicated once");
        CHECK_EQ(lastStatus, NDIS_STATUS_RESOURCES, "serialized receive uses RESOURCES");
        checkRxPool();
    }
    haltAfterReceive();
}

static void testDeserializedReceive(void)
{
    PNDIS_PACKET held[RX_POOL];
    ULONG i;
    ULONG high = RX_POOL - RX_POOL / 4;

    beginReceive(0);
    for (i = 0; i < high; ++i) {
        memset(ethernet, (int)i, sizeof(ethernet));
        queueFrame(ethernet, sizeof(ethernet));
        timer();
        CHECK_EQ(frames, i + 1, "each high-pool frame indicated once");
        CHECK_EQ(lastStatus, NDIS_STATUS_SUCCESS, "deserialized high pool uses SUCCESS");
        CHECK_EQ(adapter.RxOut, i + 1, "SUCCESS remains out until NDIS returns it");
        held[i] = lastPacket;
    }
    queueFrame(ethernet, sizeof(ethernet));
    timer();
    CHECK_EQ(frames, high + 1, "low-pool frame indicated once");
    CHECK_EQ(lastStatus, NDIS_STATUS_RESOURCES, "deserialized low pool uses RESOURCES");
    CHECK_EQ(adapter.RxOut, high, "only the SUCCESS packets remain outstanding");
    CHECK_EQ(adapter.RxFreeCount, RX_POOL - high, "RESOURCES packet reclaimed");
    for (i = 0; i < high; ++i) {
        NetReturnPacket(&adapter, held[i]);
        CHECK_EQ(adapter.RxOut, high - i - 1, "NDIS returns one outstanding packet");
    }
    checkRxPool();
    haltAfterReceive();
}

static void testDeserializedCopyReceive(void)
{
    init(0);
    testInitializeBuild(NULL, 1, 0);
    NetCbLinkChange(&adapter, TRUE);
    copyResources = 1;
    queueFrame(ethernet, sizeof(ethernet));
    CHECK_EQ(frames, 0, "fallback receive deferred until the timer");
    timer();
    CHECK_EQ(frames, 1, "fallback frame indicated once");
    CHECK_EQ(lastStatus, NDIS_STATUS_RESOURCES, "fallback high pool uses RESOURCES");
    CHECK_EQ(copies, 1, "protocol copied the fallback frame");
    CHECK(protocolLength[0] == sizeof(ethernet) &&
          !memcmp(protocolData[0], ethernet, sizeof(ethernet)),
          "protocol copy matches the fallback frame");
    checkRxPool();
    haltAfterReceive();
}

static void testSerializedSplit(void)
{
    enum { IP_HEADER = 20, HEADERS = NET_ETH_HDR + IP_HEADER,
           PIECE = (NET_SMALL_MAX - HEADERS) & ~7, PAYLOAD = 2 * PIECE + 97 };
    UCHAR frame[HEADERS + PAYLOAD];
    UCHAR *ip = frame + NET_ETH_HDR;
    ULONG i;
    ULONG sum;

    beginReceive(1);
    copyResources = 1;
    memset(frame, 0, sizeof(frame));
    frame[12] = 0x08;
    ip[0] = 0x45;
    ip[2] = (IP_HEADER + PAYLOAD) >> 8;
    ip[3] = (UCHAR)((IP_HEADER + PAYLOAD) & 0xff);
    ip[8] = 64;
    ip[9] = 17; /* UDP takes the IPv4 fragment path. */
    sum = ~NetSum16(ip, IP_HEADER, 0) & 0xffff;
    ip[10] = (UCHAR)(sum >> 8);
    ip[11] = (UCHAR)sum;
    for (i = 0; i < PAYLOAD; ++i) {
        frame[HEADERS + i] = (UCHAR)(i / PIECE + i);
    }

    queueFrame(frame, sizeof(frame));
    CHECK_EQ(frames, 0, "split frame deferred until the timer");
    timer();
    CHECK_EQ(frames, RX_FRAGMENTS, "all fragments indicated once");
    CHECK_EQ(copies, RX_FRAGMENTS, "protocol copied each RESOURCES fragment");
    for (i = 0; i < copies; ++i) {
        ULONG offset = i * PIECE;
        ULONG length = i + 1 < RX_FRAGMENTS ? PIECE : PAYLOAD - offset;
        const UCHAR *data = protocolData[i];
        const UCHAR *header = data + NET_ETH_HDR;
        ULONG fragment = ((ULONG)header[6] << 8) | header[7];

        CHECK_EQ(protocolLength[i], HEADERS + length, "fragment length");
        CHECK(!memcmp(data, frame, NET_ETH_HDR), "fragment Ethernet header");
        CHECK_EQ(fragment, offset / 8 + (i + 1 < RX_FRAGMENTS ? 0x2000 : 0),
                 "fragment offset and more-fragments flag in order");
        CHECK(!memcmp(data + HEADERS, frame + HEADERS + offset, length),
              "protocol copied the fragment payload in order");
    }
    checkRxPool();
    haltAfterReceive();
}

static void beginDeferred(void)
{
    CHECK_EQ(netOpenInitial(&adapter, TRUE), NDIS_STATUS_SUCCESS,
             "E_STATE allows successful initialization");
    CHECK(!adapter.LinkUp && !adapter.CmOpen && !timers,
          "initial media is disconnected with no link indication");
    CHECK_EQ(opens, 1, "one initial Open");
    CHECK_EQ(errors, 0, "transient E_STATE is not logged as failure");
}

static void retry(ULONG n)
{
    ULONG attempt;
    CHECK_EQ(netTakeWork(&adapter, &attempt), NET_WORK_NONE,
             "retry is selected during idle work");
    CHECK_EQ(attempt, n, "expected retry admitted");
    if (attempt != 0) {
        netRetryOpen(&adapter, attempt);
    }
}

static void testSuccess(ULONG serialized)
{
    UCHAR usb4[128];
    ULONG size;
    ULONG i;

    init(serialized);
    beginDeferred();
    retry(1);
    CHECK(!adapter.LinkUp && !adapter.CmOpen, "still down after a failed retry");
    openResult = XHCI_CM_NET_OK;
    retry(2);
    CHECK(adapter.CmOpen && !adapter.OpenRetry && callbacks.LinkChange && callbacks.Receive,
          "late Open installed the callbacks and ended startup retry");
    if (!callbacks.LinkChange || !callbacks.Receive) {
        return;
    }
    callbacks.LinkChange(&adapter, TRUE);
    CHECK(adapter.LinkUp && media == (serialized ? 0UL : 1UL),
          "link up with FE media indication queued");
    for (i = 0; i < sizeof(ethernet); ++i) {
        ethernet[i] = (UCHAR)i;
    }
    size = NetTxHeader(usb4, sizeof(ethernet), 0, 1, 0);
    memcpy(usb4 + size - sizeof(ethernet), ethernet, sizeof(ethernet));
    callbacks.Receive(&adapter, usb4, size, 0);
    CHECK_EQ(frames, 0, "CM receive does not call NDIS");
    CHECK_EQ(timers, 1, "media and receive share the armed timer on FE");
    timer();
    CHECK_EQ(frames, 1, "peer Ethernet frame delivered after a successful retry");
#if NET_DP_TRACE
    CHECK_EQ(retryMarkers, 2, "QEMU records both retries");
    CHECK_EQ(lastLate, (ULONG)XHCI_CM_NET_OK, "QEMU records late success");
#endif
    if (!serialized && lastPacket != NULL) {
        NetReturnPacket(&adapter, lastPacket);
    }
    haltAfterReceive();
    CHECK_EQ(closes, 1, "Halt closes the late open");
}

static void testExhaustion(void)
{
    ULONG attempt;
    ULONG n;

    init(1);
    beginDeferred();
    for (n = 1; n <= NET_OPEN_RETRY_LIMIT; ++n) {
        retry(n);
    }
    for (n = 0; n < 3; ++n) {
        CHECK_EQ(netTakeWork(&adapter, &attempt), NET_WORK_NONE, "worker is idle after timeout");
        CHECK_EQ(attempt, 0, "no further retries after exhaustion");
    }
    CHECK_EQ(retryWaits, NET_OPEN_RETRY_LIMIT, "fixed number of retry delays");
    CHECK_EQ(opens, NET_OPEN_RETRY_LIMIT + 1, "includes the initial Open");
    CHECK_EQ(timeouts, 1, "one timeout log");
    CHECK(!errors && !adapter.CmOpen && !adapter.LinkUp && !media,
          "exhausted adapter stays disconnected");
    netHalt(&adapter);
    CHECK_EQ(closes, 0, "no Close for a failed Open");
}

static void testPowerAfterExhaustion(void)
{
    NDIS_STATUS status;
    ULONG n;

    init(1);
    beginDeferred();
    for (n = 1; n <= NET_OPEN_RETRY_LIMIT; ++n) {
        retry(n);
    }
    CHECK_EQ(adapter.OpenRetry, NET_OPEN_RETRY_LIMIT + 1, "startup retry exhausted");

    adapter.PowerD3 = 1;
    NetCmClose(&adapter);
    NetUpPowerDone(&adapter, NDIS_STATUS_SUCCESS, 1);
    timer();
    CHECK(adapter.PowerD3 && adapter.Upq.Stopped && !closes, "D3 completes disconnected");

    status = netPowerOpen(&adapter);
    CHECK_EQ(status, NDIS_STATUS_SUCCESS, "D0 succeeds while CM still refuses Open");
    CHECK_EQ(opens, NET_OPEN_RETRY_LIMIT + 2, "D0 tries Open after exhaustion");
    NetUpPowerDone(&adapter, status, 0);
    timer();
    CHECK_EQ(powerCompletions, 2, "FE completes the D3 and D0 power sets");
    CHECK(!adapter.PowerD3 && !adapter.CmOpen && !adapter.LinkUp && !media,
          "failed Open leaves the adapter active and disconnected without indicating connect");
    CHECK_EQ(adapter.OpenRetry, NET_OPEN_RETRY_LIMIT + 1, "failed D0 Open preserves exhaustion");

    adapter.PowerD3 = 1;
    NetCmClose(&adapter);
    NetUpPowerDone(&adapter, NDIS_STATUS_SUCCESS, 1);
    timer();
    openResult = XHCI_CM_NET_OK;
    status = netPowerOpen(&adapter);
    CHECK_EQ(status, NDIS_STATUS_SUCCESS, "later D0 succeeds when CM accepts Open");
    CHECK_EQ(opens, NET_OPEN_RETRY_LIMIT + 3, "later D0 tries Open again");
    CHECK_EQ(adapter.OpenRetry, 0, "successful D0 Open clears exhaustion");
    CHECK(adapter.CmOpen && callbacks.LinkChange, "D0 Open installs the link callback");
    NetUpPowerDone(&adapter, status, 0);
    timer();
    CHECK(!adapter.PowerD3, "D0 restores the active power state");
    if (callbacks.LinkChange) {
        callbacks.LinkChange(&adapter, TRUE);
        CHECK(adapter.LinkUp && !media, "D0 link up queues the FE media indication");
        timer();
        CHECK_EQ(media, 1, "FE indicates media connect after D0 Open");
    }
    netHalt(&adapter);
    CHECK_EQ(closes, 1, "Halt closes the D0 Open");
}

static void testHalt(void)
{
    ULONG attempt;

    init(1);
    beginDeferred();
    stopInWait = 1;
    CHECK_EQ(netTakeWork(&adapter, &attempt), NET_WORK_EXIT, "Halt interrupts retry wait");
    CHECK_EQ(attempt, 0, "no Open scheduled after Halt");
    netHalt(&adapter);
    CHECK_EQ(opens, 1, "only the initial Open ran");

    init(1);
    beginDeferred();
    (void)netTakeWork(&adapter, &finishOnJoin);
    CHECK_EQ(finishOnJoin, 1, "first retry admitted before Halt");
    openResult = XHCI_CM_NET_OK;
    netHalt(&adapter);
    CHECK_EQ(opens, 2, "only the admitted Open finishes during Halt");
    CHECK_EQ(closes, 1, "Halt closes the racing success");
    CHECK(freed && !media && !timers, "Halt finishes without publishing a racing link");
}

static void testPowerInterruptsRetryWait(void)
{
    ULONG attempt;

    init(1);
    beginDeferred();
    powerInWait = NET_WORK_D3;
    CHECK_EQ(netTakeWork(&adapter, &attempt), NET_WORK_D3, "power work interrupts retry wait");
    CHECK_EQ(attempt, 0, "power work takes precedence over Open");
    CHECK_EQ(retryWaits, 1, "worker takes the request on the first wake");
    CHECK_EQ(adapter.OpenRetry, 1, "power wake preserves the retry budget");
}

static void testUnsatisfiedRetryWait(void)
{
    ULONG attempt;

    init(1);
    beginDeferred();
    earlyWaits = NET_OPEN_RETRY_US / 1000;
    CHECK_EQ(netTakeWork(&adapter, &attempt), NET_WORK_NONE, "wait has no queued power work");
    CHECK_EQ(attempt, 1, "repeated unsatisfied waits still admit the retry");
    CHECK_EQ(shortSleeps, NET_OPEN_RETRY_US / 1000, "unsatisfied waits yield up to the interval");
}

static void testPowerAndOtherErrors(void)
{
    ULONG attempt;

    init(1);
    beginDeferred();
    adapter.PowerD3 = 1;
    (void)netTakeWork(&adapter, &attempt);
    CHECK_EQ(attempt, 0, "startup retry paused in D3");
    CHECK_EQ(netPowerOpen(&adapter), NDIS_STATUS_SUCCESS, "D0 restores disconnected adapter");
    CHECK_EQ(opens, 1, "D0 leaves Open to startup retry");
    CHECK_EQ(adapter.OpenRetry, 1, "D0 preserves the live retry budget");
    NetUpPowerDone(&adapter, NDIS_STATUS_SUCCESS, 0);
    timer();
    CHECK(!adapter.PowerD3 && adapter.WorkEvent.Signaled, "FE D0 completion wakes the worker");
    openResult = XHCI_CM_NET_E_BUSY;
    retry(1);
    (void)netTakeWork(&adapter, &attempt);
    CHECK(!attempt && errors == 1 && !timeouts, "a different late error ends retry with one log");

    init(0);
    openResult = XHCI_CM_NET_E_BUSY;
    CHECK_EQ(netOpenInitial(&adapter, TRUE), NDIS_STATUS_FAILURE, "initial E_BUSY still fails");
    openResult = XHCI_CM_NET_E_PARAM;
    CHECK_EQ(netOpenInitial(&adapter, TRUE), NDIS_STATUS_FAILURE, "initial E_PARAM still fails");
    openResult = XHCI_CM_NET_E_STATE;
    CHECK_EQ(netOpenInitial(&adapter, FALSE), NDIS_STATUS_FAILURE, "NT keeps original E_STATE failure");
    CHECK(!adapter.OpenRetry && errors == 3, "hard errors are logged and never retried");

    init(1);
    openResult = XHCI_CM_NET_OK;
    CHECK_EQ(netOpenInitial(&adapter, TRUE), NDIS_STATUS_SUCCESS, "initial Open succeeds");
    adapter.PowerD3 = 1;
    NetCmClose(&adapter);
    openResult = XHCI_CM_NET_E_STATE;
    CHECK_EQ(netPowerOpen(&adapter), NDIS_STATUS_FAILURE, "D0 still fails after a normal initial Open");
}

int main(void)
{
    RdcuHostNoDialogs();
    testInitializeBuild("4.10.1998", 1, 1);
    testInitializeBuild("4.10.2222", 0, 0);
    testSerializedReceive();
    testDeserializedReceive();
    testDeserializedCopyReceive();
    testSerializedSplit();
    testSuccess(1);
    testSuccess(0);
    testExhaustion();
    testPowerAfterExhaustion();
    testHalt();
    testPowerInterruptsRetryWait();
    testUnsatisfiedRetryWait();
    testPowerAndOtherErrors();
    printf("test_n5_open (%s): %d checks, %d failures\n",
           NET_DP_TRACE ? "qemu" : "release", checks, failures);
    return failures != 0;
}
