/* Exercise the NDIS 5 startup worker and receive upcalls with a fake CM.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <string.h>
#include "../wdm/net/ndis5/rdcunet.h"
#include "test_harness.h"

#define NET_NEXT(p) ((p)->Next)
#define NET_DONE_STATUS(p) ((p)->Status)

static NET_ADAPTER adapter;
static XHCI_CM_NET_CALLBACKS callbacks;
static UCHAR ring[1024];
static UCHAR assembly[1024];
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

static VOID netDeliver(PNET_ADAPTER a, const UCHAR *frame, ULONG len)
{
    CHECK(!lockDepth && insideTimer == a->Defer, "receive delivered from its expected context");
    CHECK_EQ(media, 1, "media connect precedes frame delivery");
    CHECK(len == sizeof(ethernet) && !memcmp(ethernet, frame, len),
          "received Ethernet frame matches the CM input");
    ++frames;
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

#include "test_n5_open.inc"

static void init(ULONG serialized)
{
    memset(&adapter, 0, sizeof(adapter));
    memset(&callbacks, 0, sizeof(callbacks));
    adapter.Cm.Header.Context = &adapter;
    adapter.Cm.Open = fakeOpen;
    adapter.Cm.Close = fakeClose;
    adapter.Cm.Log = fakeLog;
    adapter.CmHeld = 1;
    adapter.MaxFrame = 1514;
    adapter.Serialized = serialized;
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
    netHalt(&adapter);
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
