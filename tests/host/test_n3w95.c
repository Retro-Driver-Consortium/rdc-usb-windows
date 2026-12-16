/* Host checks for the Windows 95 NDIS edge of design record 0267.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/wdm/net/ndisn/rdcu_95.h"
#include "../../src/wdm/net/ndisn/rdcu_95_vmm.h"
#include "../../src/wdm/net/ndisn/rdcu_nc_oid.h"

enum { ENTRY, INITIALIZE, TIMER, SEND, HALT, FOREIGN };
enum { FRAME_BYTES = 32, PAYLOAD_BYTES = FRAME_BYTES - 14 };
enum { WAIT_OBJECT_0 = 0 };

/* The host can pause the timer body while Halt runs on a second thread. */
typedef unsigned long (RDCU95_API *TEST_THREAD)(void *);
__declspec(dllimport) void *RDCU95_API CreateThread(void *, size_t, TEST_THREAD, void *,
                                                     unsigned long, unsigned long *);
__declspec(dllimport) void *RDCU95_API CreateEventA(void *, int, int, const char *);
__declspec(dllimport) int RDCU95_API SetEvent(void *);
__declspec(dllimport) unsigned long RDCU95_API WaitForSingleObject(void *, unsigned long);
__declspec(dllimport) int RDCU95_API CloseHandle(void *);

#include "../../src/wdm/net/ndisn/rdcu_nc_lookup_95.h"
#include "../../src/vxd/pfw/rdcu_pfw_mbox.h"

static unsigned checks, failures;
#define CHECK(expression) do { \
    ++checks; \
    if (!(expression)) { \
        ++failures; \
        printf("line %d: %s\n", __LINE__, #expression); \
    } \
} while (0)

typedef struct {
    RDCU95_BUFFER Header;
    unsigned char *Bytes;
    unsigned Length;
} TEST_BUFFER;

struct _RDCU_NC {
    const RDCU_NC_HOST *Host;
    void *Allocation;
    RDCU_NC_TOKEN PendingSend;
};
struct _RDCU_LK { int Live; };

static RDCU_NC fakeCore;
static RDCU_LK fakeLookup;
static RDCU95_CHARACTERISTICS miniport;
static RDCU95_MINIPORT block;
static RDCU95_MINIPORT_TIMER *timer;
static RDCU95_TIMER_FN timerProc;
static RDCU95_ADAPTER *adapter;
static RDCU95_PARAMETER parameter;
static RDCU95_HANDLE lastReceive;
static RDCU95_STATUS registerResult, configResult, lookupResult;
static RDCU_U32 waitSeconds, sendResult;
static unsigned phase, ndisCalls, timerMs, armCalls, cancelCalls, waitCalls;
static unsigned allocCalls, freeCalls, terminateCalls, openConfigCalls, closeConfigCalls;
static unsigned attachCalls, attachPending, detachCalls, detachPending, runCalls;
static unsigned createCalls, destroyCalls, lookupOpenCalls, lookupCloseCalls;
static unsigned indicateCalls, batchCalls, sendCompleteCalls, resourceCalls;
static unsigned statusCalls, statusCompleteCalls, logCalls, queryCalls, setCalls;
static unsigned order, cancelledAt, detachedAt, destroyedAt, closedAt, freedAt;
static unsigned char incoming[FRAME_BYTES], copied[FRAME_BYTES];
static unsigned char publishedMac[6] = {2, 1, 2, 3, 4, 5};
static unsigned char filterMac[6];
static int mailboxMissing;
static int armed, gone, irqMasked, receiveNext, resourceNext, linkNext, runtNext;
static int timerRunning, pauseTimerInArm, deliverLateTimer, finishCallback;
static int lastTimerCancelled;
static unsigned timerWaitsLeft, lateTimerCalls;
static void *timerThread, *timerEntered, *timerResume;
static int waitingClose, waitingOpen, closeDone;
static unsigned closeAnswerAt, runOrder;
static unsigned long nowMs = 1234;
static int attachFails, resident;
static unsigned orphanCalls, lateReceives, callbackWaitLogs;

int PfwStubEnter(PFW_STUB_SLOT *slot);

void PfwStubInterleave(PFW_STUB_SLOT *slot)
{
    CHECK(slot == &PfwMailbox.Stubs.Slot[0] && slot->Active == 1);
}

static void RDCU95_API RealReceive(void *ctx, const void *frame,
                                  unsigned long len, unsigned long flags)
{
    CHECK(ctx == adapter && fakeLookup.Live && frame == incoming &&
          len == sizeof(incoming) && flags == 0);
    ++lateReceives;
}

static void NdisCall(void)
{
    ++ndisCalls;
    CHECK(phase != FOREIGN);
}

static void Tick(void)
{
    CHECK(armed && timerProc != 0);
    if (!armed || timerProc == 0)
        return;
    armed = 0;
    phase = TIMER;
    timerProc(0, adapter, 0, 0);
}

unsigned RDCU95_CDECL Rdcu95VmmVersion(void) { return 0x0400; }
unsigned long RDCU95_CDECL Rdcu95NowMs(void) { return nowMs; }

void RDCU95_CDECL Rdcu95Wait(void)
{
    PFW_STUB_SLOT *record = &PfwMailbox.Stubs.Slot[0];

    CHECK(phase == HALT && !irqMasked && adapter->Halted && fakeLookup.Live &&
          fakeCore.Allocation != 0 && allocCalls == freeCalls + 2);
    ++waitCalls;
    ++nowMs;
    if (timerWaitsLeft) {
        CHECK(adapter->InTimer && !armed && timerRunning);
        if (--timerWaitsLeft == 0) {
            CHECK(SetEvent(timerResume));
            if (WaitForSingleObject(timerThread, 5000) != WAIT_OBJECT_0)
                exit(1);
            timerRunning = 0;
            CHECK(!adapter->InTimer);
        }
    } else if (finishCallback) {
        CHECK(!armed && !record->Attached && record->Active == 1 &&
              record->RealContext == adapter);
        if (--finishCallback == 0) {
            record->Real.Receive(record->RealContext, incoming, sizeof(incoming), 0);
            --record->Active;
        }
    } else {
        CHECK(0);
        exit(1);
    }
}

unsigned long RDCU95_CDECL Rdcu95Lock(void)
{
    unsigned long flags = irqMasked ? 0 : 0x200;

    irqMasked = 1;
    return flags;
}

void RDCU95_CDECL Rdcu95Unlock(unsigned long flags)
{
    CHECK(irqMasked);
    irqMasked = (flags & 0x200) == 0;
}

void RDCU95_API NdisInitializeWrapper(RDCU95_HANDLE *wrapper, void *system1, void *system2,
    void *system3)
{
    NdisCall();
    CHECK(phase == ENTRY && system1 == &miniport && system2 == &block && system3 == 0);
    *wrapper = &miniport;
}

void RDCU95_API NdisTerminateWrapper(RDCU95_HANDLE wrapper, void *system)
{
    NdisCall();
    CHECK(wrapper == &miniport && system == 0);
    ++terminateCalls;
}

RDCU95_STATUS RDCU95_API NdisMRegisterMiniport(RDCU95_HANDLE wrapper,
    RDCU95_CHARACTERISTICS *chars, unsigned length)
{
    NdisCall();
    CHECK(wrapper == &miniport && length == sizeof(*chars));
    /* On x86 the registration is 3Ch. A 64-bit stub keeps native pointers. */
    CHECK(length == 0x3C + 13 * (sizeof(void *) - 4));
    CHECK(chars->MajorNdisVersion == 3 && chars->MinorNdisVersion == 0);
    CHECK(chars->Reserved == 0 && chars->Filler == 0);
    CHECK(chars->ISRHandler == 0 && chars->DisableInterruptHandler == 0 &&
        chars->EnableInterruptHandler == 0 && chars->HandleInterruptHandler == 0);
    miniport = *chars;
    return registerResult;
}

void RDCU95_API NdisMSetAttributes(RDCU95_HANDLE handle, void *context,
    RDCU95_BOOL busMaster, int type)
{
    NdisCall();
    CHECK(phase == INITIALIZE && handle == &block && !busMaster &&
        type == RDCU95_INTERFACE_INTERNAL);
    adapter = context;
}

RDCU95_STATUS RDCU95_API NdisAllocateMemory(void **address, unsigned len, unsigned flags,
    unsigned long highestLow, long highestHigh)
{
    NdisCall();
    CHECK(flags == 0 && highestLow == ~0UL && highestHigh == -1);
    *address = malloc(len);
    if (*address == 0)
        return RDCU_NC_RESOURCES;
    ++allocCalls;
    return RDCU_NC_OK;
}

void RDCU95_API NdisFreeMemory(void *address, unsigned len, unsigned flags)
{
    NdisCall();
    CHECK(address != 0 && len != 0 && flags == 0);
    ++freeCalls;
    if (address == adapter) {
        CHECK(!armed && !timerRunning && !fakeLookup.Live && !fakeCore.Allocation);
        if (deliverLateTimer) {
            unsigned char state[sizeof(*adapter)];
            unsigned beforeNdis = ndisCalls;
            unsigned beforeRun = runCalls;

            /* A queued call reaches entry after core and lookup teardown.
             * The adapter holding the admission flag is still allocated. */
            CHECK(adapter->Halted && !adapter->InTimer && !irqMasked && timerProc);
            memcpy(state, adapter, sizeof(state));
            ++lateTimerCalls;
            phase = TIMER;
            timerProc(0, adapter, 0, 0);
            phase = HALT;
            CHECK(!irqMasked && !memcmp(state, adapter, sizeof(state)));
            CHECK(ndisCalls == beforeNdis && runCalls == beforeRun);
        }
        timer = 0;
        timerProc = 0;
        freedAt = ++order;
    }
    free(address);
}

void RDCU95_API NdisOpenConfiguration(RDCU95_STATUS *status, RDCU95_HANDLE *config,
    RDCU95_HANDLE context)
{
    NdisCall();
    CHECK(context == &block && phase == INITIALIZE);
    ++openConfigCalls;
    *status = RDCU_NC_OK;
    *config = &parameter;
}

void RDCU95_API NdisReadConfiguration(RDCU95_STATUS *status, RDCU95_PARAMETER **value,
    RDCU95_HANDLE config, RDCU95_STRING *keyword, int type)
{
    static const char expected[] = "RdcUsbNetWaitSeconds";
    unsigned i;

    NdisCall();
    CHECK(config == &parameter && type == RDCU95_PARAMETER_INTEGER);
    CHECK(keyword->Length == 2 * (sizeof(expected) - 1));
    CHECK(keyword->MaximumLength == 2 * sizeof(expected));
    for (i = 0; i < sizeof(expected); ++i)
        CHECK(keyword->Buffer[i] == (unsigned short)expected[i]);
    *status = configResult;
    *value = configResult == RDCU_NC_OK ? &parameter : 0;
}

void RDCU95_API NdisCloseConfiguration(RDCU95_HANDLE config)
{
    NdisCall();
    CHECK(config == &parameter);
    ++closeConfigCalls;
}

void RDCU95_API NdisMInitializeTimer(RDCU95_MINIPORT_TIMER *storage, RDCU95_HANDLE handle,
    RDCU95_TIMER_FN function, void *context)
{
    NdisCall();
    CHECK(handle == &block && context == adapter);
    timer = storage;
    timerProc = function;
}

static void PauseTimer(void)
{
    CHECK(adapter->InTimer && !irqMasked);
    CHECK(SetEvent(timerEntered));
    if (WaitForSingleObject(timerResume, 5000) != WAIT_OBJECT_0)
        exit(1);
}

void RDCU95_API NdisSetTimer(RDCU95_TIMER *storage, unsigned ms)
{
    NdisCall();
    CHECK((phase == INITIALIZE || phase == TIMER) && storage == &timer->Timer);
    CHECK(!armed);
    if (timerRunning && pauseTimerInArm)
        PauseTimer();
    armed = 1;
    timerMs = ms;
    ++armCalls;
}

void RDCU95_API NdisMCancelTimer(RDCU95_MINIPORT_TIMER *storage, RDCU95_BOOL *cancelled)
{
    NdisCall();
    CHECK(phase == HALT && storage == timer && adapter->Halted && !irqMasked);
    *cancelled = (RDCU95_BOOL)armed;
    lastTimerCancelled = *cancelled;
    if (*cancelled)
        armed = 0;
    ++cancelCalls;
    cancelledAt = ++order;
}

void RDCU95_API NdisQueryBuffer(RDCU95_BUFFER *buffer, void **address, unsigned *length)
{
    TEST_BUFFER *b = (TEST_BUFFER *)buffer;

    NdisCall();
    CHECK(phase == SEND || phase == TIMER);
    *address = b->Bytes;
    *length = b->Length;
}

void RDCU95_API EthFilterDprIndicateReceive(void *filter, RDCU95_HANDLE receiveContext,
    char *address, void *header, unsigned headerSize, void *lookahead,
    unsigned lookaheadSize, unsigned packetSize)
{
    unsigned char data[6];
    TEST_BUFFER first, second;
    RDCU95_PACKET packet;
    unsigned transferred;

    NdisCall();
    CHECK(phase == TIMER && !irqMasked && filter == block.EthDB);
    CHECK(address == (char *)incoming && header == incoming && headerSize == 14);
    CHECK(lookahead == incoming + 14 && lookaheadSize == PAYLOAD_BYTES &&
        packetSize == PAYLOAD_BYTES);
    /* The serialized NDIS filter binds directed receive to the startup OID. */
    if (memcmp(address, filterMac, sizeof(filterMac)) != 0)
        return;

    first.Header.Next = &second.Header;
    first.Bytes = data;
    first.Length = 2;
    second.Header.Next = 0;
    second.Bytes = data + 2;
    second.Length = 4;
    packet.Head = &first.Header;
    if (lastReceive != 0) {
        CHECK(miniport.TransferDataHandler(&packet, &transferred, adapter, lastReceive,
            3, sizeof(data)) == RDCU_NC_FAILURE);
        CHECK(transferred == 0);
    }
    CHECK(miniport.TransferDataHandler(&packet, &transferred, adapter, receiveContext,
        3, sizeof(data)) == RDCU_NC_OK);
    CHECK(transferred == sizeof(data) && memcmp(data, incoming + 17, sizeof(data)) == 0);
    CHECK(miniport.TransferDataHandler(&packet, &transferred, adapter, receiveContext,
        PAYLOAD_BYTES - 1, sizeof(data)) == RDCU_NC_OK);
    CHECK(transferred == 1 && data[0] == incoming[FRAME_BYTES - 1]);
    lastReceive = receiveContext;
    ++indicateCalls;
}

void RDCU95_API EthFilterDprIndicateReceiveComplete(void *filter)
{
    RDCU95_PACKET packet;
    unsigned transferred;

    NdisCall();
    CHECK(phase == TIMER && !irqMasked && filter == block.EthDB);
    CHECK(indicateCalls == 2);
    packet.Head = 0;
    CHECK(miniport.TransferDataHandler(&packet, &transferred, adapter, lastReceive,
        0, 1) == RDCU_NC_FAILURE);
    CHECK(transferred == 0);
    ++batchCalls;
}

void RDCU95_API NdisMSendComplete(RDCU95_HANDLE handle, RDCU95_PACKET *packet,
    RDCU95_STATUS status)
{
    NdisCall();
    CHECK(phase == TIMER && !irqMasked && handle == &block);
    (void)packet;
    (void)status;
    ++sendCompleteCalls;
}

void RDCU95_API NdisMSendResourcesAvailable(RDCU95_HANDLE handle)
{
    NdisCall();
    CHECK(phase == TIMER && !irqMasked && handle == &block);
    ++resourceCalls;
}

void RDCU95_API NdisMIndicateStatus(RDCU95_HANDLE handle, RDCU95_STATUS status,
    void *buffer, unsigned length)
{
    NdisCall();
    CHECK(phase == TIMER && !irqMasked && handle == &block);
    CHECK(status == RDCU95_MEDIA_CONNECT && buffer == 0 && length == 0);
    ++statusCalls;
}

void RDCU95_API NdisMIndicateStatusComplete(RDCU95_HANDLE handle)
{
    NdisCall();
    CHECK(phase == TIMER && !irqMasked && handle == &block && statusCalls == 1);
    ++statusCompleteCalls;
}

void RDCU95_API NdisMQueryInformationComplete(RDCU95_HANDLE handle, RDCU95_STATUS status)
{
    (void)handle;
    (void)status;
    NdisCall();
    CHECK(0);
}

void RDCU95_API NdisMSetInformationComplete(RDCU95_HANDLE handle, RDCU95_STATUS status)
{
    (void)handle;
    (void)status;
    NdisCall();
    CHECK(0);
}

void RDCU95_API NdisMResetComplete(RDCU95_HANDLE handle, RDCU95_STATUS status,
    RDCU95_BOOL addressing)
{
    (void)handle;
    (void)status;
    (void)addressing;
    NdisCall();
    CHECK(0);
}

void RDCU95_CDECL NdisWriteErrorLogEntry(RDCU95_HANDLE handle, unsigned long code,
    unsigned long count, ...)
{
    va_list args;
    unsigned long value;

    NdisCall();
    CHECK((phase == TIMER || phase == HALT) && !irqMasked && handle == &block);
    CHECK(code == RDCU95_ERROR_DRIVER_FAILURE && count == 1);
    va_start(args, count);
    value = va_arg(args, unsigned long);
    va_end(args);
    if (phase == HALT && value == RDCU95_HALT_CALLBACK_BUSY) {
        CHECK(finishCallback && PfwMailbox.Stubs.Slot[0].Active == 1);
        ++callbackWaitLogs;
    } else {
        CHECK(value == (phase == TIMER ? 42UL : RDCU_NC_PENDING));
        ++logCalls;
    }
}

RDCU_U32 RdcuNcCreate(const RDCU_NC_HOST *host, RDCU_NC **out)
{
    CHECK(phase == INITIALIZE && host->Size == sizeof(*host));
    CHECK(host->NowMs(host->EdgeContext) == nowMs);
    fakeCore.Host = host;
    fakeCore.Allocation = host->Alloc(host->EdgeContext, 8);
    CHECK(fakeCore.Allocation != 0);
    ++createCalls;
    *out = &fakeCore;
    return RDCU_NC_OK;
}

void RdcuNcDestroy(RDCU_NC *nc)
{
    CHECK(nc == &fakeCore && (phase == HALT || phase == INITIALIZE));
    CHECK(nc->PendingSend == 0);
    nc->Host->Free(nc->Host->EdgeContext, nc->Allocation, 8);
    nc->Allocation = 0;
    nc->Host = 0;
    ++destroyCalls;
    destroyedAt = ++order;
}

RDCU_U32 RdcuNcAttachStep(RDCU_NC *nc, RDCU_LK *lk)
{
    CHECK(nc == &fakeCore && lk == &fakeLookup && lk->Live && phase == TIMER);
    ++attachCalls;
    if (attachPending != 0) {
        --attachPending;
        return RDCU_NC_PENDING;
    }
    if (attachFails)
        return RDCU_NC_FAILURE;
    gone = 0;
    return RDCU_NC_OK;
}

RDCU_U32 RdcuNcDetachStep(RDCU_NC *nc)
{
    CHECK(nc == &fakeCore && fakeLookup.Live);
    CHECK(phase == TIMER || phase == HALT);
    ++detachCalls;
    detachedAt = ++order;
    if (phase == HALT) {
        CHECK(runOrder < detachedAt && runOrder + 1 == detachedAt);
        if (detachCalls == closeAnswerAt)
            closeDone = 1;
        if (waitingOpen || (waitingClose && !closeDone))
            return RDCU_NC_PENDING;
    }
    if (nc->PendingSend != 0)
        return RDCU_NC_PENDING;
    if (detachPending != 0) {
        --detachPending;
        return RDCU_NC_PENDING;
    }
    return RDCU_NC_OK;
}

RDCU_U32 RdcuNcSend(RDCU_NC *nc, RDCU_NC_TOKEN token, RDCU_U32 len)
{
    const RDCU_NC_HOST *host = nc->Host;

    CHECK(nc == &fakeCore && phase == SEND && len == FRAME_BYTES);
    if (sendResult == RDCU_NC_SEND_ACCEPTED) {
        CHECK(nc->PendingSend == 0);
        host->CopyPacket(host->EdgeContext, token, 4, copied, len - 4);
        nc->PendingSend = token;
    }
    return sendResult;
}

void RdcuNcRun(RDCU_NC *nc)
{
    const RDCU_NC_HOST *host = nc->Host;
    void *ctx = host->EdgeContext;
    RDCU_NC_TOKEN token = nc->PendingSend;

    CHECK(nc == &fakeCore && (phase == TIMER || phase == HALT) && !irqMasked);
    ++runCalls;
    runOrder = ++order;
    host->Lock(ctx);
    CHECK(irqMasked);
    host->Unlock(ctx);
    if (runtNext) {
        runtNext = 0;
        host->Indicate(ctx, incoming, 13);
        host->IndicateDone(ctx);
    }
    if (receiveNext) {
        receiveNext = 0;
        host->Indicate(ctx, incoming, FRAME_BYTES);
        host->Indicate(ctx, incoming, FRAME_BYTES);
        host->IndicateDone(ctx);
    }
    if (token != 0) {
        nc->PendingSend = 0;
        host->SendDone(ctx, token, 1);
    }
    if (resourceNext) {
        resourceNext = 0;
        host->SendResources(ctx);
    }
    if (linkNext) {
        linkNext = 0;
        host->LinkStatus(ctx, 1);
        host->LinkStatus(ctx, 0);
    }
}

RDCU_U32 RdcuNcQuery(RDCU_NC *nc, RDCU_U32 oid, void *buf, RDCU_U32 len,
    RDCU_U32 *written, RDCU_U32 *needed)
{
    CHECK(nc == &fakeCore && oid == RDCU95_OID_MAC_OPTIONS && len >= 4);
    ++queryCalls;
    memset(buf, 0xFA, 4);
    *written = 4;
    *needed = 0;
    return RDCU_NC_OK;
}

RDCU_U32 RdcuNcSet(RDCU_NC *nc, RDCU_U32 oid, const void *buf, RDCU_U32 len,
    RDCU_U32 *read, RDCU_U32 *needed)
{
    CHECK(nc == &fakeCore && oid == 0x0001010EUL && len == 4);
    CHECK(((const unsigned char *)buf)[0] == 0x0D);
    ++setCalls;
    *read = len;
    *needed = 0;
    return RDCU_NC_OK;
}

void RdcuNcLinkInfo(RDCU_NC *nc, RDCU_NC_LINKINFO *out)
{
    CHECK(nc == &fakeCore);
    out->LinkUp = 0;
    memcpy(out->Mac, publishedMac, sizeof(out->Mac));
}

void RdcuNcGetStats(RDCU_NC *nc, RDCU_NC_STATS *out)
{
    CHECK(nc == &fakeCore);
    out->TxOk = sendCompleteCalls;
}

RDCU_U32 RdcuLkOpen(RDCU_U32 ordinal, RDCU_U32 seconds, RDCU_LK **out)
{
    CHECK(ordinal == 0 && phase == INITIALIZE && !fakeLookup.Live);
    ++lookupOpenCalls;
    waitSeconds = seconds;
    if (lookupResult == RDCU_NC_OK) {
        fakeLookup.Live = 1;
        *out = &fakeLookup;
    }
    return lookupResult;
}

int Rdcu95QueryStation(const RDCU_LK *lk, XHCI_CM_NET_INFO *info)
{
    CHECK(lk == &fakeLookup && lk->Live && phase == INITIALIZE && info->Size == sizeof(*info));
    memcpy(info->Mac, publishedMac, sizeof(info->Mac));
    return !mailboxMissing && !gone;
}

RDCU_U32 RdcuLkGone(const RDCU_LK *lk)
{
    CHECK(lk == &fakeLookup && lk->Live && (phase == TIMER || phase == INITIALIZE));
    return (RDCU_U32)gone;
}

unsigned Rdcu95TakeLookupNotices(RDCU_LK *lk)
{
    CHECK(lk == &fakeLookup && lk->Live && phase == TIMER);
    if (timerRunning && !pauseTimerInArm)
        PauseTimer();
    return 0;
}

void Rdcu95DrainCallbacks(RDCU_LK *lk, void (*stalled)(void *), void *context)
{
    PFW_STUB_SLOT *record = &PfwMailbox.Stubs.Slot[0];
    unsigned start = waitCalls;

    CHECK(lk == &fakeLookup && lk->Live && phase == HALT && !armed && !timerRunning);
    if (!resident)
        return;
    record->Attached = 0;
    while (record->Active) {
        if (waitCalls - start == 10)
            stalled(context);
        Rdcu95Wait();
    }
    memset(&record->Real, 0, sizeof(record->Real));
    record->RealContext = 0;
}

int RdcuLkOrphan(RDCU_LK *lk)
{
    CHECK(lk == &fakeLookup && lk->Live && phase == HALT && !irqMasked);
    CHECK(!fakeCore.PendingSend && (waitingOpen || (waitingClose && !closeDone)));
    ++orphanCalls;
    CHECK(!PfwMailbox.Stubs.Slot[0].Attached && !PfwMailbox.Stubs.Slot[0].Active);
    return 1;
}

void RdcuLkClose(RDCU_LK *lk)
{
    CHECK(lk == &fakeLookup && lk->Live && (phase == HALT || phase == INITIALIZE));
    fakeLookup.Live = 0;
    ++lookupCloseCalls;
    closedAt = ++order;
}

static void CheckAddresses(const unsigned char *station)
{
    unsigned char permanent[6];
    unsigned long done, needed;

    CHECK(miniport.QueryInformationHandler(adapter, NC_OID_802_3_CURRENT_ADDRESS,
        filterMac, sizeof(filterMac), &done, &needed) == RDCU_NC_OK);
    CHECK(done == sizeof(filterMac) && !needed);
    CHECK(miniport.QueryInformationHandler(adapter, NC_OID_802_3_PERMANENT_ADDRESS,
        permanent, sizeof(permanent), &done, &needed) == RDCU_NC_OK);
    CHECK(done == sizeof(permanent) && !needed);
    CHECK(memcmp(filterMac, station, sizeof(filterMac)) == 0 && (filterMac[0] & 2));
    CHECK(memcmp(permanent, filterMac, sizeof(permanent)) == 0);
}

static void StartAdapter(void)
{
    int media[] = { 4, RDCU95_MEDIUM_802_3, 2 };
    RDCU95_STATUS openError;
    unsigned selected = 0;
    unsigned beforeAttach = attachCalls;
    unsigned beforeClock = waitCalls;

    phase = INITIALIZE;
    CHECK(miniport.InitializeHandler(&openError, &selected, media, 3, &block, &block)
        == RDCU_NC_OK);
    CHECK(selected == 1 && openError == RDCU_NC_OK);
    CHECK(attachCalls == beforeAttach && waitCalls == beforeClock);
    CHECK(armed && timerMs == 50);
    CheckAddresses(publishedMac);
}

#include "test_n3w95_halt.h"

int main(void)
{
    int unsupported = 4;
    RDCU95_STATUS openError;
    unsigned selected, i, before, beforeArms;
    unsigned long done, needed;
    unsigned char oidValue[4];
    RDCU95_PACKET packet;
    TEST_BUFFER first, second;
    const RDCU_NC_HOST *host;

    CHECK((unsigned char *)&block.EthDB - (unsigned char *)&block == 0xD8);
    phase = ENTRY;
    registerResult = RDCU_NC_FAILURE;
    CHECK(DriverEntry(&miniport, &block) == RDCU_NC_FAILURE && terminateCalls == 1);
    registerResult = RDCU_NC_OK;
    CHECK(DriverEntry(&miniport, &block) == RDCU_NC_OK && terminateCalls == 1);

    phase = INITIALIZE;
    CHECK(miniport.InitializeHandler(&openError, &selected, &unsupported, 1, &block, &block)
        == RDCU95_UNSUPPORTED_MEDIA);
    CHECK(createCalls == 0 && openConfigCalls == 0 && armCalls == 0);

    block.EthDB = &block;
    configResult = RDCU_NC_FAILURE;
    StartAdapter();
    CHECK(waitSeconds == 30 && openConfigCalls == 1 && closeConfigCalls == 1);
    CHECK(!miniport.CheckForHangHandler(adapter));
    CHECK(miniport.ReconfigureHandler(&openError, adapter, &block) == RDCU_NC_NOT_SUPPORTED);

    attachPending = 2;
    Tick();
    CHECK(attachCalls == 1 && runCalls == 0 && timerMs == 50);
    Tick();
    CHECK(attachCalls == 2 && runCalls == 0 && timerMs == 50);
    Tick();
    CHECK(attachCalls == 3 && runCalls == 1 && timerMs == 2);

    host = fakeCore.Host;
    phase = FOREIGN;
    before = ndisCalls;
    beforeArms = armCalls;
    host->Kick(host->EdgeContext);
    CHECK(!irqMasked && adapter->Kicked);
    host->Lock(host->EdgeContext);
    host->Kick(host->EdgeContext);
    CHECK(irqMasked && adapter->Kicked && ndisCalls == before && armCalls == beforeArms);
    host->Unlock(host->EdgeContext);
    CHECK(!irqMasked);
    host->Log(host->EdgeContext, "test diagnostic", 42);
    CHECK(ndisCalls == before);

    for (i = 0; i < sizeof(incoming); ++i)
        incoming[i] = (unsigned char)i;
    memcpy(incoming, publishedMac, sizeof(publishedMac));
    receiveNext = 1;
    linkNext = 1;
    Tick();
    CHECK(!adapter->Kicked && indicateCalls == 2 && batchCalls == 1);
    CHECK(statusCalls == 0 && statusCompleteCalls == 0 && logCalls == 1);
    runtNext = 1;
    Tick();
    CHECK(indicateCalls == 2 && batchCalls == 1);

    first.Header.Next = &second.Header;
    first.Bytes = incoming;
    first.Length = 7;
    second.Header.Next = 0;
    second.Bytes = incoming + 7;
    second.Length = FRAME_BYTES - 7;
    packet.Head = &first.Header;
    phase = SEND;
    sendResult = RDCU_NC_SEND_ACCEPTED;
    CHECK(miniport.SendHandler(adapter, &packet, 0) == RDCU_NC_OK);
    CHECK(sendCompleteCalls == 0 && memcmp(copied, incoming + 4, FRAME_BYTES - 4) == 0);
    Tick();
    CHECK(sendCompleteCalls == 0 && fakeCore.PendingSend == 0);
    phase = SEND;
    sendResult = RDCU_NC_SEND_FULL;
    CHECK(miniport.SendHandler(adapter, &packet, 0) == RDCU_NC_RESOURCES);
    CHECK(resourceCalls == 0);
    resourceNext = 1;
    Tick();
    CHECK(resourceCalls == 1 && sendCompleteCalls == 0);
    phase = SEND;
    sendResult = RDCU_NC_SEND_DOWN;
    CHECK(miniport.SendHandler(adapter, &packet, 0) == RDCU_NC_OK);
    Tick();
    CHECK(resourceCalls == 1 && sendCompleteCalls == 0);

    CHECK(miniport.QueryInformationHandler(adapter, RDCU95_OID_DRIVER_VERSION, oidValue, 1,
        &done, &needed) == RDCU_NC_INVALID_LEN && done == 0 && needed == 2);
    CHECK(miniport.QueryInformationHandler(adapter, RDCU95_OID_DRIVER_VERSION, oidValue, 2,
        &done, &needed) == RDCU_NC_OK);
    CHECK(done == 2 && needed == 0 && oidValue[0] == 0x0A && oidValue[1] == 3 && queryCalls == 0);
    CHECK(miniport.QueryInformationHandler(adapter, RDCU95_OID_MAC_OPTIONS, oidValue, 4,
        &done, &needed) == RDCU_NC_OK);
    CHECK(done == 4 && needed == 0 && queryCalls == 1);
    CHECK(oidValue[0] == 0x0F && oidValue[1] == 0 && oidValue[2] == 0 && oidValue[3] == 0);
    oidValue[0] = 0x0D;
    CHECK(miniport.SetInformationHandler(adapter, 0x0001010EUL, oidValue, 4,
        &done, &needed) == RDCU_NC_OK && done == 4 && needed == 0 && setCalls == 1);

    gone = 1;
    detachPending = 1;
    before = runCalls;
    Tick();
    CHECK(detachCalls == 1 && attachCalls == 3 && timerMs == 50);
    CHECK(runCalls == before + 1 && detachedAt < runOrder);
    gone = 0;
    Tick();
    CHECK(detachCalls == 2 && attachCalls == 3 && timerMs == 50);
    CHECK(runCalls == before + 2 && detachedAt < runOrder);
    Tick();
    CHECK(attachCalls == 4 && timerMs == 2);

    phase = SEND;
    sendResult = RDCU_NC_SEND_ACCEPTED;
    CHECK(miniport.SendHandler(adapter, &packet, 0) == RDCU_NC_OK && fakeCore.PendingSend);
    waitingClose = 1;
    closeAnswerAt = detachCalls + 2;
    receiveNext = resourceNext = linkNext = 1;
    phase = HALT;
    miniport.HaltHandler(adapter);
    CHECK(!armed && waitCalls == 0 && cancelCalls == 1 && detachCalls == 4);
    CHECK(closeDone && !fakeCore.PendingSend && sendCompleteCalls == 0);
    CHECK(indicateCalls == 2 && batchCalls == 1 && resourceCalls == 1);
    waitingClose = closeDone = 0;
    CHECK(cancelledAt < detachedAt && detachedAt < destroyedAt &&
        destroyedAt < closedAt && closedAt < freedAt);
    CHECK(destroyCalls == 1 && lookupCloseCalls == 1 && allocCalls == freeCalls);
    adapter = 0;

    configResult = RDCU_NC_OK;
    parameter.ParameterData.IntegerData = 9000;
    StartAdapter();
    CHECK(waitSeconds == 3600);
    TestHaltWithConsumedExpiry(0);
    parameter.ParameterData.IntegerData = 0;
    StartAdapter();
    CHECK(waitSeconds == 0);
    phase = HALT;
    miniport.HaltHandler(adapter);
    adapter = 0;

    phase = INITIALIZE;
    lookupResult = RDCU_NC_FAILURE;
    unsupported = RDCU95_MEDIUM_802_3;
    CHECK(miniport.InitializeHandler(&openError, &selected, &unsupported, 1, &block, &block)
        == RDCU_NC_FAILURE);
    CHECK(!armed && !fakeLookup.Live && allocCalls == freeCalls && lookupOpenCalls == 4);
    CHECK(createCalls == 4 && destroyCalls == 4 && lookupCloseCalls == 3);

    lookupResult = RDCU_NC_OK;
    StartAdapter();
    attachFails = 1;
    Tick();
    CHECK(adapter->Detaching && !adapter->Attached && timerMs == 50);
    attachFails = 0;
    Tick();
    CHECK(!adapter->Detaching && !adapter->Attached && timerMs == 50);
    Tick();
    CHECK(adapter->Attached && timerMs == 2);
    phase = HALT;
    miniport.HaltHandler(adapter);
    CHECK(!armed && allocCalls == freeCalls);

    StartAdapter();
    Tick();
    phase = SEND;
    CHECK(miniport.SendHandler(adapter, &packet, 0) == RDCU_NC_OK && fakeCore.PendingSend);
    waitingClose = 1;
    closeAnswerAt = 0;
    phase = HALT;
    before = waitCalls;
    beforeArms = cancelCalls;
    i = freeCalls;
    miniport.HaltHandler(adapter);
    CHECK(waitCalls == before && cancelCalls == beforeArms + 1);
    CHECK(!armed && !fakeLookup.Live && !fakeCore.PendingSend && logCalls == 2);
    CHECK(freeCalls == i + 2 && !timerProc && !timer);
    waitingClose = 0;
    adapter = 0;

    TestHaltWithRunningTimer(0);
    TestHaltWithRunningTimer(1);
    StartAdapter();
    TestHaltWithConsumedExpiry(1);

    StartAdapter();
    Tick();
    PfwMboxInit(&PfwMailbox);
    PfwMailbox.Stubs.Slot[0].Real.Receive = RealReceive;
    PfwMailbox.Stubs.Slot[0].RealContext = adapter;
    PfwMailbox.Stubs.Slot[0].Attached = 1;
    PfwMailbox.Stubs.Entry.Receive(&PfwMailbox.Stubs.Slot[0], incoming, sizeof(incoming), 0);
    CHECK(lateReceives == 1);

    waitingClose = resident = 1;
    phase = HALT;
    before = waitCalls;
    beforeArms = cancelCalls;
    i = freeCalls;
    miniport.HaltHandler(adapter);
    CHECK(orphanCalls == 2 && waitCalls == before && cancelCalls == beforeArms + 1);
    CHECK(!armed && !fakeLookup.Live && freeCalls == i + 2);
    CHECK(cancelledAt < detachedAt && detachedAt < destroyedAt &&
          destroyedAt < closedAt && closedAt < freedAt);
    adapter = 0;
    before = ndisCalls;
    PfwMailbox.Stubs.Entry.Receive(&PfwMailbox.Stubs.Slot[0], incoming, sizeof(incoming), 0);
    CHECK(lateReceives == 1 && ndisCalls == before && !PfwMailbox.Stubs.Slot[0].Active);

    waitingClose = 0;
    StartAdapter();
    attachPending = 1;
    Tick();
    CHECK(adapter->Attaching && !adapter->Attached);
    PfwMailbox.Stubs.Slot[0].RealContext = adapter;
    PfwMailbox.Stubs.Slot[0].Attached = 1;
    waitingOpen = 1;
    phase = HALT;
    before = waitCalls;
    i = freeCalls;
    miniport.HaltHandler(adapter);
    CHECK(orphanCalls == 3 && waitCalls == before && freeCalls == i + 2);
    CHECK(!armed && !fakeLookup.Live && !PfwMailbox.Stubs.Slot[0].Attached);
    adapter = 0;
    PfwMailbox.Stubs.Entry.Receive(&PfwMailbox.Stubs.Slot[0], incoming, sizeof(incoming), 0);
    CHECK(lateReceives == 1 && !PfwMailbox.Stubs.Slot[0].Active);

    waitingOpen = 0;
    /* A replacement MAC cannot change the running NDIS filter. */
    StartAdapter();
    Tick();
    gone = 1;
    Tick();
    publishedMac[5] ^= 1;
    detachPending = 1;
    receiveNext = 1;
    Tick();
    CHECK(adapter->MacMismatch && !adapter->Attached && adapter->Detaching && timerMs == 50);
    CheckAddresses(incoming);
    before = attachCalls;
    Tick();
    Tick();
    CHECK(attachCalls == before && !adapter->Attached && !adapter->Detaching);
    CHECK(!receiveNext && indicateCalls == 2 && batchCalls == 1);
    phase = HALT;
    miniport.HaltHandler(adapter);
    adapter = 0;

    /* Neither an unpublished slot nor an all-zero MAC may reach NDIS. */
    memset(publishedMac, 0, sizeof(publishedMac));
    for (i = 0; i < 2; ++i) {
        beforeArms = armCalls;
        before = freeCalls;
        mailboxMissing = i != 0;
        phase = INITIALIZE;
        CHECK(miniport.InitializeHandler(&openError, &selected, &unsupported, 1, &block, &block)
            == RDCU95_ADAPTER_NOT_FOUND);
        CHECK(!adapter && !armed && !fakeLookup.Live && armCalls == beforeArms);
        CHECK(freeCalls == before + 2);
    }
    mailboxMissing = 0;
    memcpy(publishedMac, incoming, sizeof(publishedMac));

    TestHaltWithAdmittedCallback();

    printf("%u checks, %u failures\n", checks, failures);
    return failures != 0;
}
