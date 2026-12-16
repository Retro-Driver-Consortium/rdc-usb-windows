/* Host test of the NT 3.1 full MAC with NDIS, HAL and core stubs.
 * Adapted from rdc-winwdm src/qa/wkn31mac_test.c, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RDCU31_HOST_TEST
/* Use the lookup declarations with the INTERFACE supplied by rdcu_31_nt.h. */
#undef XHCI_HOST_TEST
static char debugcon[64];
static unsigned debugconLength;
int captureDebugPort(unsigned short port, int value);
#define _outp captureDebugPort
#include "rdcu_31_nt.c"
#undef _outp
#include "rdcu_31_mac.c"

static unsigned checks, failures;
static void check(int result, unsigned line, const char *condition)
{
    ++checks;
    if (result) return;
    ++failures;
    printf("FAIL %u: %s\n", line, condition);
}

#define CHECK(c) check((c), __LINE__, #c)

int captureDebugPort(unsigned short port, int value)
{
    CHECK(port == 0xE9 && debugconLength + 1 < sizeof(debugcon));
    if (debugconLength + 1 < sizeof(debugcon)) {
        debugcon[debugconLength++] = (char)value;
        debugcon[debugconLength] = '\0';
    }
    return value;
}

typedef struct TEST_BUFFER {
    struct TEST_BUFFER *Next;
    RDCU31_U8 *Data;
    unsigned Length;
} TEST_BUFFER;

struct _RDCU_NC {
    RDCU_NC_HOST Host;
    RDCU_U32 Filter;
    RDCU_U8 Multicast[RDCU31_MULTICAST_MAX * 6];
    unsigned MulticastLength;
    unsigned TxCount;
    int LinkDirty;
};

static RDCU31_MAC_CHARS registered;
static RDCU31_ADAPTER *adapter;
static RDCU31_ADDRESS_CHANGE changeAddress;
static RDCU31_FILTER_CHANGE changeFilter;
static RDCU31_DEFERRED_CLOSE deferredClose;
static char filterHandle, ndisAdapterHandle;
static unsigned receiveErrors;
static RDCU31_U8 filterAddress[6];
static RDCU31_U8 localAddress[6] = { 2, 5, 4, 3, 2, 1 };
static RDCU31_STATUS registerStatus, adapterStatus, closeStatus, setStatus;
static int failCore, failFilter, failOpen, configAvailable, waitMissing;
static RDCU31_U32 configuredWait;
static unsigned allocations, terminated, registeredAdapters, deregisteredAdapters;
static unsigned initializedTimers, createdFilters, deletedFilters, completed, closedConfigs;
static __declspec(thread) unsigned held;
static __declspec(thread) KIRQL irql;

/* The fake DPC can pause in RdcuNcRun while a second thread enters the timer. */
typedef unsigned long (RDCU31_API *TEST_THREAD)(void *);
__declspec(dllimport) void *RDCU31_API CreateThread(void *, size_t, TEST_THREAD, void *, ULONG, ULONG *);
__declspec(dllimport) void *RDCU31_API CreateEventA(void *, int, int, const char *);
__declspec(dllimport) int RDCU31_API SetEvent(void *);
__declspec(dllimport) ULONG RDCU31_API WaitForSingleObject(void *, ULONG);
__declspec(dllimport) int RDCU31_API CloseHandle(void *);

struct _RDCU_LK {
    int Gone, Borrowed;
};

static RDCU_LK lookup;
static RDCU_U32 lookupStatus, sendResult, attachResult;
static unsigned attachPending, detachPending, attachCalls, detachCalls, runCalls, sendCalls;
static unsigned lookupCloses, coreDestroys, filterAdjusts, addressChanges, filterCloses;
static unsigned detachNotices, coreQueries, coreSets, closeChanges;
static unsigned delayCalls, timerMs, timerArms, indicateCalls, indicateCompleteCalls, logs;
static int kickOnRearm, loopDecision, removeDpc;
static int advanceClock, retryAttach, changeOnClose, revokeOpen;
static unsigned macChangeLogs, attachTimeoutLogs;
static void *sendEntered, *sendResume, *sendWorker;
static void *dpcEntered, *dpcResume;
static RDCU31_TIMER_ROUTINE timerRoutine;
static RDCU31_HANDLE receiveBinding, sendBinding;
static RDCU31_PACKET *receiveSend;
static RDCU31_U8 sendCopy[RDCU31_MAX_FRAME];
static unsigned sendLength, loopReadsOutsideFlight;
static const RDCU31_U8 *rxFrame;
static unsigned rxLength;
static RDCU31_U8 receivedMarker[16];
static const RDCU31_U8 destination[6] = { 2, 5, 4, 3, 2, 9 };
static const RDCU31_U8 boundAddress[6] = { 2, 5, 4, 3, 2, 1 };
static char trace[32];
static unsigned traceLength;
static int tracing;
static __int64 ticks;

static void record(char event)
{
    if (tracing && traceLength + 1 < sizeof(trace)) {
        trace[traceLength++] = event;
        trace[traceLength] = '\0';
    }
}

static void tick(RDCU31_ADAPTER *a)
{
    KIRQL saved = irql;
    irql = 2;
    timerRoutine(NULL, a, NULL, NULL);
    irql = saved;
}

void NTAPI KeQueryTickCount(PLARGE_INTEGER value)
{
    value->QuadPart = ticks;
}

ULONG NTAPI KeQueryTimeIncrement(void)
{
    return 156250;
}

LARGE_INTEGER NTAPI RtlExtendedIntegerMultiply(LARGE_INTEGER value, LONG factor)
{
    value.QuadPart *= factor;
    return value;
}

LARGE_INTEGER NTAPI RtlExtendedLargeIntegerDivide(LARGE_INTEGER value, ULONG divisor, PULONG remainder)
{
    CHECK(!remainder);
    value.QuadPart /= divisor;
    return value;
}

BOOLEAN NTAPI KeCancelTimer(PKTIMER timer)
{
    CHECK(!held && irql == 0 && timer == &adapter->Timer.Timer && adapter->Stopping);
    record('C');
    if (removeDpc) tick(adapter);
    return 0;
}

NTSTATUS NTAPI KeDelayExecutionThread(char mode, BOOLEAN alertable, PLARGE_INTEGER interval)
{
    CHECK(!held && irql == 0 && mode == KernelMode && !alertable && interval->QuadPart == -100000);
    ++delayCalls;
    if (advanceClock) ++ticks;
    if (sendWorker) {
        CHECK(adapter->Stopping && adapter->InFlight == 1);
        record('W');
        SetEvent(sendResume);
        if (WaitForSingleObject(sendWorker, 10000) != 0) exit(1);
        sendWorker = NULL;
    }
    return 0;
}

ULONG __cdecl DbgPrint(const char *format, ...)
{
    CHECK(format != NULL);
    ++logs;
    if (strstr(format, "keeping the bound address")) ++macChangeLogs;
    if (strstr(format, "attach timed out")) ++attachTimeoutLogs;
    return 0;
}

void NTAPI KeRaiseIrql(KIRQL level, PKIRQL old)
{
    CHECK(!held && irql == 0 && level == DISPATCH_LEVEL);
    *old = irql;
    irql = level;
}

void NTAPI KeLowerIrql(KIRQL old)
{
    CHECK(!held && irql == DISPATCH_LEVEL && old == 0);
    irql = old;
}

void NTAPI KeInitializeSpinLock(PKSPIN_LOCK lock)
{
    CHECK(irql == 0 && held == 0);
    *lock = 0;
}

void NTAPI KeAcquireSpinLock(PKSPIN_LOCK lock, PKIRQL old)
{
    CHECK(!*lock && irql <= 2);
    *old = irql;
    *lock = 1;
    irql = 2;
    ++held;
}

void NTAPI KeReleaseSpinLock(PKSPIN_LOCK lock, KIRQL old)
{
    CHECK(*lock == 1 && held != 0 && irql == 2);
    *lock = 0;
    --held;
    irql = old;
}

RDCU31_U32 RDCU31_API NdisAllocateMemory(void **p, unsigned n, unsigned flags,
    RDCU31_U32 highestLow, long highestHigh)
{
    CHECK(!flags && highestLow == 0xFFFFFFFFUL && highestHigh == -1);
    *p = malloc(n + 8);
    if (!*p) return RDCU_NC_RESOURCES;
    ++allocations;
    /* Check that the edge initializes storage even when NDIS returns old bytes. */
    memset(*p, 0xA5, n + 8);
    return RDCU_NC_OK;
}

void RDCU31_API NdisFreeMemory(void *p, unsigned n, unsigned flags)
{
    CHECK(p && n && !flags && allocations);
    CHECK(memcmp((RDCU31_U8 *)p + n, "\xA5\xA5\xA5\xA5\xA5\xA5\xA5\xA5", 8) == 0);
    if (p == adapter) {
        adapter = NULL;
        record('U');
    }
    free(p);
    --allocations;
}

void RDCU31_API NdisOpenConfiguration(RDCU31_STATUS *s, RDCU31_HANDLE *h, RDCU31_HANDLE c)
{
    CHECK(!held && irql == 0);
    *s = configAvailable ? RDCU_NC_OK : RDCU_NC_FAILURE;
    *h = c;
}

void RDCU31_API NdisReadConfiguration(RDCU31_STATUS *s, RDCU31_CONFIG_PARAMETER **p,
    RDCU31_HANDLE h, RDCU31_USTRING *keyword, int type)
{
    static RDCU31_CONFIG_PARAMETER value;
    const WCHAR *name = keyword->Buffer;
    CHECK(!held && irql == 0 && h == &registered && type == 0);
    CHECK(keyword->Length == wcslen(name) * sizeof(WCHAR));
    CHECK(keyword->MaximumLength == keyword->Length + sizeof(WCHAR));
    *s = RDCU_NC_OK;
    *p = &value;
    value.ParameterType = 0;
    if (wcscmp(name, L"AdapterNumber") == 0) {
        value.ParameterData.IntegerData = 4;
    } else {
        CHECK(wcscmp(name, L"RdcUsbNetWaitSeconds") == 0);
        if (waitMissing) {
            *s = RDCU_NC_FAILURE;
            *p = NULL;
            return;
        }
        value.ParameterData.IntegerData = configuredWait;
    }
}

void RDCU31_API NdisCloseConfiguration(RDCU31_HANDLE h)
{
    CHECK(!held && irql == 0 && h == &registered);
    ++closedConfigs;
}

void RDCU31_API NdisQueryBuffer(RDCU31_BUFFER b, void **p, unsigned *n)
{
    TEST_BUFFER *buffer = b;
    if (adapter && adapter->AdapterLock.SpinLock && !adapter->InFlight) ++loopReadsOutsideFlight;
    *p = buffer->Data;
    *n = buffer->Length;
}

void RDCU31_API NdisInitializeWrapper(RDCU31_HANDLE *w, void *a, void *b, void *c)
{
    CHECK(!held && irql == 0 && a == &registered && b == NULL && c == NULL);
    *w = &registered;
}

void RDCU31_API NdisTerminateWrapper(RDCU31_HANDLE w, void *s)
{
    CHECK(w == &registered && s == NULL);
    ++terminated;
}

void RDCU31_API NdisRegisterMac(RDCU31_STATUS *s, RDCU31_HANDLE *m, RDCU31_HANDLE w,
    RDCU31_HANDLE c, RDCU31_MAC_CHARS *chars, unsigned n)
{
    CHECK(!held && irql == 0 && w == &registered && c == &registered);
    CHECK(n == 0x38 && chars->MajorNdisVersion == 3 && chars->MinorNdisVersion == 0);
    CHECK(chars->Reserved == 0 && chars->Filler == 0);
    CHECK(chars->Name.Length == 18 && chars->Name.MaximumLength == 20);
    CHECK(wcscmp(chars->Name.Buffer, L"RDCUNET31") == 0);
    registered = *chars;
    *s = registerStatus;
    *m = &registered;
}

RDCU31_STATUS RDCU31_API NdisRegisterAdapter(RDCU31_HANDLE *h, RDCU31_HANDLE m,
    RDCU31_HANDLE c, RDCU31_HANDLE f, RDCU31_USTRING *name, void *info)
{
    static const RDCU31_ADAPTER_INFORMATION empty = {0};
    CHECK(!held && irql == 0 && m == &registered && f == &registered && name == NULL);
    CHECK(memcmp(info, &empty, sizeof(empty)) == 0);
    CHECK(c == adapter && adapter->AttachState == Attached && !adapter->TimerEnabled);
    CHECK(adapter->Filter == &filterHandle);
    CHECK(memcmp(adapter->Address, localAddress, sizeof(localAddress)) == 0);
    record('G');
    if (adapterStatus == RDCU_NC_OK) {
        *h = &ndisAdapterHandle;
        ++registeredAdapters;
    }
    return adapterStatus;
}

RDCU31_STATUS RDCU31_API NdisDeregisterAdapter(RDCU31_HANDLE h)
{
    CHECK(!held && irql == 0 && h == &ndisAdapterHandle);
    record('D');
    if (adapter->Stopping) adapter = NULL;
    ++deregisteredAdapters;
    return RDCU_NC_OK;
}

void __cdecl NdisWriteErrorLogEntry(RDCU31_HANDLE handle, RDCU31_U32 code,
                                  RDCU31_U32 valueCount, ...)
{
    va_list values;

    CHECK(!held && irql <= DISPATCH_LEVEL && handle == &ndisAdapterHandle);
    CHECK(code == 0xC000138DUL && valueCount == 1);
    if (valueCount == 1) {
        va_start(values, valueCount);
        CHECK(va_arg(values, unsigned long) == 0x52440002UL);
        va_end(values);
    }
    ++receiveErrors;
}

void RDCU31_API NdisInitializeTimer(RDCU31_NDIS_TIMER *timer, RDCU31_TIMER_ROUTINE routine, void *c)
{
    CHECK(!held && irql == 0 && c == adapter && timer == &adapter->Timer);
    CHECK(routine == drainTimer);
    timerRoutine = routine;
    ++initializedTimers;
}

void RDCU31_API NdisSetTimer(RDCU31_NDIS_TIMER *timer, unsigned ms)
{
    CHECK(timer == &adapter->Timer && !adapter->Stopping);
    if (ms && kickOnRearm) {
        /* Model a producer winning the timer write just before the watchdog. */
        RDCU_NC_HOST *host = &adapter->Core->Host;
        kickOnRearm = 0;
        host->Lock(host->EdgeContext);
        host->Kick(host->EdgeContext);
        host->Unlock(host->EdgeContext);
    }
    timerMs = ms;
    ++timerArms;
    record('S');
}

void RDCU31_API NdisCompleteCloseAdapter(RDCU31_HANDLE binding, RDCU31_STATUS s)
{
    CHECK(!held && irql == 2 && binding == adapter && s == RDCU_NC_OK);
    Rdcu31AcquireLock(&adapter->FilterLock);
    Rdcu31ReleaseLock(&adapter->FilterLock);
    ++completed;
}

RDCU31_U8 RDCU31_API EthCreateFilter(unsigned n, RDCU31_ADDRESS_CHANGE a, RDCU31_FILTER_CHANGE f,
    RDCU31_DEFERRED_CLOSE c, RDCU31_U8 *address, RDCU31_SPIN_LOCK *lock, void **out)
{
    CHECK(!held && irql == 0 && lock == &adapter->FilterLock);
    CHECK(n == RDCU31_MULTICAST_MAX && address == adapter->Address);
    CHECK(memcmp(address, localAddress, sizeof(localAddress)) == 0);
    record('E');
    if (failFilter) return 0;
    changeAddress = a;
    changeFilter = f;
    deferredClose = c;
    memcpy(filterAddress, address, sizeof(filterAddress));
    *out = &filterHandle;
    ++createdFilters;
    return 1;
}

void RDCU31_API EthDeleteFilter(void *f)
{
    CHECK(!held && irql == 0 && f == &filterHandle);
    record('F');
    ++deletedFilters;
}

RDCU31_U8 RDCU31_API EthShouldAddressLoopBack(void *filter, char *address)
{
    CHECK(held == 1 && irql == 2 && adapter->FilterLock.SpinLock && filter == &filterHandle);
    CHECK(memcmp(address, destination, sizeof(destination)) == 0 ||
        memcmp(address, localAddress, sizeof(localAddress)) == 0);
    return (RDCU31_U8)(loopDecision ||
        memcmp(address, filterAddress, sizeof(filterAddress)) == 0);
}

void RDCU31_API EthFilterIndicateReceive(void *filter, RDCU31_HANDLE context, char *address,
    void *header, unsigned headerSize, void *lookahead, unsigned lookaheadSize, unsigned packetSize)
{
    RDCU31_U8 payload[2];
    TEST_BUFFER head;
    RDCU31_PACKET packet;
    unsigned copied;
    CHECK(!held && irql == 2 && filter == &filterHandle);
    CHECK(address == header && headerSize == 14 && lookahead == (char *)header + 14);
    CHECK(lookaheadSize == packetSize && packetSize >= 3);
    CHECK((memcmp(header, destination, sizeof(destination)) == 0 ||
        memcmp(header, localAddress, sizeof(localAddress)) == 0) && receiveBinding);
    CHECK(indicateCalls < sizeof(receivedMarker));
    if (indicateCalls < sizeof(receivedMarker)) receivedMarker[indicateCalls] = *(RDCU31_U8 *)lookahead;
    ++indicateCalls;
    head.Next = NULL;
    head.Data = payload;
    head.Length = sizeof(payload);
    packet.Private.Head = &head;
    CHECK(registered.TransferDataHandler(receiveBinding, context, 1, 5, &packet, &copied) == RDCU_NC_OK);
    CHECK(copied == sizeof(payload) && memcmp(payload, (char *)lookahead + 1, copied) == 0);
    if (receiveSend) {
        RDCU31_PACKET *outgoing = receiveSend;
        receiveSend = NULL;
        CHECK(registered.SendHandler(sendBinding, outgoing) == RDCU_NC_OK);
    }
}

void RDCU31_API EthFilterIndicateReceiveComplete(void *filter)
{
    CHECK(!held && irql == 2 && filter == &filterHandle);
    ++indicateCompleteCalls;
}

RDCU31_U8 RDCU31_API EthNoteFilterOpenAdapter(void *f, RDCU31_HANDLE open,
    RDCU31_HANDLE context, RDCU31_HANDLE *handle)
{
    CHECK(held == 1 && irql == 2 && adapter->FilterLock.SpinLock && f == &filterHandle && context == adapter);
    *handle = open;
    return (RDCU31_U8)!failOpen;
}

RDCU31_STATUS RDCU31_API EthDeleteFilterOpenAdapter(void *f, RDCU31_HANDLE h, RDCU31_REQUEST *r)
{
    CHECK(held == 1 && irql == 2 && f == &filterHandle && h && r == NULL);
    ++filterCloses;
    if (changeOnClose) {
        ++closeChanges;
        return changeFilter(((RDCU31_OPEN *)h)->PacketFilter, 0, h, r, 0);
    }
    return closeStatus;
}

RDCU31_STATUS RDCU31_API EthFilterAdjust(void *f, RDCU31_HANDLE h, RDCU31_REQUEST *r, unsigned v,
    RDCU31_U8 set)
{
    CHECK(held == 1 && irql == 2 && f == &filterHandle && set);
    ++filterAdjusts;
    /* Model the union of this open's filter and another binding's broadcast bit. */
    return changeFilter(0, v | 8, h, r, set);
}

RDCU31_STATUS RDCU31_API EthChangeFilterAddresses(void *f, RDCU31_HANDLE h, RDCU31_REQUEST *r,
    unsigned n, char (*addresses)[6], RDCU31_U8 set)
{
    CHECK(held == 1 && irql == 2 && f == &filterHandle && set);
    ++addressChanges;
    /* Accept oversized input here so the MAC's own guard is exercised. */
    if (n > RDCU31_MULTICAST_MAX) return RDCU_NC_OK;
    return changeAddress(0, NULL, n, addresses, h, r, set);
}

RDCU_U32 RdcuNcCreate(const RDCU_NC_HOST *host, RDCU_NC **out)
{
    RDCU_NC *core;
    CHECK(!held && irql == 0 && host->Size == sizeof(*host) && !adapter);
    adapter = host->EdgeContext;
    *out = NULL;
    if (failCore) return RDCU_NC_RESOURCES;
    core = host->Alloc(host->EdgeContext, sizeof(*core));
    if (!core) return RDCU_NC_RESOURCES;
    memset(core, 0, sizeof(*core));
    core->Host = *host;
    *out = core;
    return RDCU_NC_OK;
}

void RdcuNcDestroy(RDCU_NC *core)
{
    CHECK(!held && irql == 0 && core == adapter->Core);
    ++coreDestroys;
    record('X');
    core->Host.Free(core->Host.EdgeContext, core, sizeof(*core));
}

RDCU_U32 RdcuNtLookupOpen(RDCU_U32 ordinal, RDCU_U32 wait, BOOLEAN critical, RDCU_LK **out)
{
    CHECK(!held && irql == 0 && adapter->Core && !adapter->AdapterLock.SpinLock);
    CHECK(ordinal == 4 && wait == 0 && critical == TRUE);
    memset(&lookup, 0, sizeof(lookup));
    *out = lookupStatus == RDCU_NC_OK ? &lookup : NULL;
    return lookupStatus;
}

RDCU_U32 RdcuLkGone(const RDCU_LK *lk)
{
    CHECK(!held && irql == 2 && !adapter->AdapterLock.SpinLock && lk == &lookup);
    return lk->Gone;
}

void RdcuLkClose(RDCU_LK *lk)
{
    CHECK(!held && irql == 0 && !adapter->AdapterLock.SpinLock && lk == &lookup);
    CHECK(!lk->Borrowed);
    ++lookupCloses;
    record('L');
}

void RdcuNtLookupDetached(RDCU_LK *lk)
{
    CHECK(!held && irql <= DISPATCH_LEVEL && lk == &lookup);
    CHECK(!adapter->Core->LinkDirty);
    lk->Borrowed = 0;
    ++detachNotices;
    record('B');
}

RDCU_U32 RdcuNcAttachStep(RDCU_NC *core, RDCU_LK *lk)
{
    CHECK(!held && !adapter->AdapterLock.SpinLock && core == adapter->Core);
    CHECK(lk == &lookup);
    if (irql == 0) {
        CHECK(!adapter->TimerEnabled && !adapter->NdisAdapter && !adapter->Filter);
        core->Host.Kick(adapter);
    } else {
        CHECK(irql == 2);
    }
    ++attachCalls;
    record('A');
    if (lk->Gone && lk->Borrowed) return RDCU_NC_FAILURE;
    lk->Gone = 0;
    if (attachPending) {
        --attachPending;
        return RDCU_NC_PENDING;
    }
    if (revokeOpen) {
        revokeOpen = 0;
        lk->Borrowed = lk->Gone = 1;
        core->LinkDirty = 1;
        return RDCU_NC_PENDING;
    }
    if (attachResult != RDCU_NC_PENDING) lk->Borrowed = 1;
    return attachResult;
}

RDCU_U32 RdcuNcDetachStep(RDCU_NC *core)
{
    CHECK(!held && !adapter->AdapterLock.SpinLock && core == adapter->Core);
    ++detachCalls;
    record('T');
    if (detachPending) {
        --detachPending;
        return RDCU_NC_PENDING;
    }
    if (core->TxCount || core->LinkDirty) {
        core->Host.Kick(adapter);
        return RDCU_NC_PENDING;
    }
    if (retryAttach) {
        attachResult = RDCU_NC_OK;
        attachPending = 1;
    }
    return RDCU_NC_OK;
}

RDCU_U32 RdcuNcSend(RDCU_NC *core, RDCU_NC_TOKEN token, RDCU_U32 length)
{
    RDCU_NC_HOST *host = &core->Host;
    CHECK(!held && !adapter->AdapterLock.SpinLock && core == adapter->Core);
    CHECK(length >= 14 && length <= sizeof(sendCopy));
    ++sendCalls;
    if (sendEntered) {
        CHECK(adapter->InFlight == 1);
        SetEvent(sendEntered);
        if (WaitForSingleObject(sendResume, 10000) != 0) exit(1);
    }
    if (sendResult == RDCU_NC_SEND_ACCEPTED) {
        host->CopyPacket(host->EdgeContext, token, 0, sendCopy, length);
        sendLength = (unsigned)length;
        ++core->TxCount;
    }
    return sendResult;
}

void RdcuNcLinkInfo(RDCU_NC *core, RDCU_NC_LINKINFO *info)
{
    CHECK(!held && !adapter->AdapterLock.SpinLock && core == adapter->Core);
    CHECK(irql == (adapter->TimerEnabled ? 2 : 0));
    record('K');
    CHECK(info->Size == sizeof(*info));
    memcpy(info->Mac, localAddress, sizeof(info->Mac));
}

void RdcuNcRun(RDCU_NC *core)
{
    RDCU_NC_HOST *host = &core->Host;
    unsigned done = core->TxCount;
    CHECK(!held && irql == 2 && !adapter->AdapterLock.SpinLock && core == adapter->Core);
    ++runCalls;
    core->LinkDirty = 0;
    if (dpcEntered) {
        SetEvent(dpcEntered);
        CHECK(WaitForSingleObject(dpcResume, 10000) == 0);
    }
    if (rxFrame) {
        host->Indicate(host->EdgeContext, rxFrame, rxLength);
        host->IndicateDone(host->EdgeContext);
        host->SendResources(host->EdgeContext);
        rxFrame = NULL;
    }
    /* Leave sends accepted during a reentrant indication for the next run. */
    while (done--) {
        --core->TxCount;
        host->SendDone(host->EdgeContext, sendCopy, 1);
    }
}

RDCU_U32 RdcuNcQuery(RDCU_NC *core, RDCU_U32 oid, void *buf, RDCU_U32 length,
    RDCU_U32 *written, RDCU_U32 *needed)
{
    RDCU_U32 options = 0x0F;
    const void *data = &options;
    *written = *needed = 0;
    ++coreQueries;
    CHECK(!held && core == adapter->Core && !adapter->AdapterLock.SpinLock && adapter->InFlight);
    core->Host.Lock(core->Host.EdgeContext);
    if (oid == RDCU31_OID_PACKET_FILTER) data = &core->Filter;
    if (length >= sizeof(options)) {
        memcpy(buf, data, sizeof(options));
        *written = sizeof(options);
    } else {
        *needed = sizeof(options);
    }
    core->Host.Unlock(core->Host.EdgeContext);
    return *needed ? RDCU_NC_BUF_TOO_SHORT : RDCU_NC_OK;
}

RDCU_U32 RdcuNcSet(RDCU_NC *core, RDCU_U32 oid, const void *buf, RDCU_U32 length,
    RDCU_U32 *read, RDCU_U32 *needed)
{
    ++coreSets;
    CHECK(!adapter->AdapterLock.SpinLock && core == adapter->Core);
    CHECK(adapter->FilterLock.SpinLock || adapter->InFlight);
    *read = *needed = 0;
    core->Host.Lock(core->Host.EdgeContext);
    CHECK(adapter->AdapterLock.SpinLock == 1 && irql == 2);
    if (setStatus == RDCU_NC_OK) {
        if (oid == RDCU31_OID_PACKET_FILTER) memcpy(&core->Filter, buf, sizeof(core->Filter));
        if (oid == RDCU31_OID_MULTICAST) {
            if (length) memcpy(core->Multicast, buf, length);
            core->MulticastLength = length;
        }
        *read = length;
    }
    core->Host.Unlock(core->Host.EdgeContext);
    return setStatus;
}

static void testImage(void)
{
    static RDCU31_U8 storage[0x3000], copy[0x2004];
    const unsigned imageSize = 0x2000;
    RDCU31_U8 *loaded = (RDCU31_U8 *)(((unsigned long)storage + RDCU31_IMAGE_PAGE - 1)
        & ~(RDCU31_IMAGE_PAGE - 1));
    RDCU31_U32 field;
    RDCU31_U8 *optional = loaded + 0x40 + 24;
    loaded[0] = 'M';
    loaded[1] = 'Z';
    loaded[0x3C] = 0x40;
    loaded[0x40] = 'P';
    loaded[0x41] = 'E';
    optional[0] = 0x0B;
    optional[1] = 1;
    optional[0x39] = 0x20;            /* SizeOfImage = 0x2000 */
    optional[0x5C] = 6;               /* NumberOfRvaAndSizes */
    optional[0x60 + 5 * 8 + 1] = 2;   /* .reloc RVA = 0x200 */
    optional[0x60 + 5 * 8 + 4] = 12;
    loaded[0x201] = 0x10;             /* block page RVA = 0x1000 */
    loaded[0x204] = 12;
    loaded[0x208] = 4;
    loaded[0x209] = 0x30;             /* HIGHLOW, offset 4; ABSOLUTE pad */
    field = 0x12345678;
    memcpy(loaded + 0x1004, &field, sizeof(field));

    CHECK(Rdcu31ImageSize(loaded) == imageSize);
    CHECK(Rdcu31ImageBase(loaded + 0x1004) == loaded);
    memcpy(copy, loaded, imageSize);
    CHECK(Rdcu31ImageRelocate(copy, imageSize, 0x10000));
    memcpy(&field, copy + 0x1004, sizeof(field));
    CHECK(field == 0x12355678);
    memcpy(&field, loaded + 0x1004, sizeof(field));
    CHECK(field == 0x12345678);
    CHECK(!Rdcu31ImageRelocate(copy, 0x1000, 0x10000));
    copy[0x209] = 0x20;
    CHECK(!Rdcu31ImageRelocate(copy, imageSize, 0x10000));
    copy[0x209] = 0x30;
    copy[0x204] = 11;
    CHECK(!Rdcu31ImageRelocate(copy, imageSize, 0x10000));
    copy[0x204] = 10;
    CHECK(!Rdcu31ImageRelocate(copy, imageSize, 0x10000));
    copy[0x204] = 12;
    copy[0x208] = 0xFD;               /* HIGHLOW spans 0x1FFD through 0x2000. */
    copy[0x209] = 0x3F;
    copy[imageSize] = 0xA5;
    CHECK(!Rdcu31ImageRelocate(copy, imageSize, 0x10000));
    CHECK(copy[imageSize] == 0xA5);
}

static void testLayout(void)
{
    CHECK(sizeof(registered) == 0x38);
    CHECK(offsetof(RDCU31_MAC_CHARS, Reserved) == 4);
    CHECK(offsetof(RDCU31_MAC_CHARS, OpenAdapterHandler) == 8);
    CHECK(offsetof(RDCU31_MAC_CHARS, CloseAdapterHandler) == 0x0C);
    CHECK(offsetof(RDCU31_MAC_CHARS, SendHandler) == 0x10);
    CHECK(offsetof(RDCU31_MAC_CHARS, TransferDataHandler) == 0x14);
    CHECK(offsetof(RDCU31_MAC_CHARS, ResetHandler) == 0x18);
    CHECK(offsetof(RDCU31_MAC_CHARS, RequestHandler) == 0x1C);
    CHECK(offsetof(RDCU31_MAC_CHARS, QueryGlobalStatisticsHandler) == 0x20);
    CHECK(offsetof(RDCU31_MAC_CHARS, UnloadMacHandler) == 0x24);
    CHECK(offsetof(RDCU31_MAC_CHARS, AddAdapterHandler) == 0x28);
    CHECK(offsetof(RDCU31_MAC_CHARS, RemoveAdapterHandler) == 0x2C);
    CHECK(offsetof(RDCU31_MAC_CHARS, Name) == 0x30);
    CHECK(offsetof(RDCU31_REQUEST, RequestType) == 0x10);
    CHECK(offsetof(RDCU31_REQUEST, BytesNeeded) == 0x24);
    CHECK(offsetof(RDCU31_ADAPTER_INFORMATION, NumberOfPortDescriptors) == 0x18);
    CHECK(sizeof(RDCU31_NDIS_TIMER) == 0x48);
}

static void testTransfer(RDCU31_HANDLE binding)
{
    static const RDCU31_U8 frame[20] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6 };
    const RDCU31_U8 *payload = frame + 14;
    RDCU31_U8 first[2], last[2], joined[4];
    TEST_BUFFER tail, empty, head;
    RDCU31_PACKET packet;
    RDCU31_RECEIVE receive;
    unsigned transferred, i;
    RDCU31_U32 nullTransfers = adapter->NullTransferBuffer;
    unsigned errors = receiveErrors;

    debugconLength = 0;
    debugcon[0] = '\0';

    tail.Next = NULL;
    tail.Data = last;
    tail.Length = sizeof(last);
    empty.Next = &tail;
    empty.Data = NULL;
    empty.Length = 0;
    head.Next = &empty;
    head.Data = first;
    head.Length = sizeof(first);
    packet.Private.Head = &head;
    receive.Frame = frame;
    receive.Length = sizeof(frame);
    CHECK(registered.TransferDataHandler(binding, &receive, 3, 7, &packet, &transferred) == RDCU_NC_OK);
    CHECK(transferred == 3 && first[0] == 4 && first[1] == 5 && last[0] == 6);
    CHECK(registered.TransferDataHandler(binding, &receive, 0, 8, &packet, &transferred) == RDCU_NC_OK);
    CHECK(transferred == 4);
    CHECK(Rdcu31ReadPacket(&packet, 1, joined, sizeof(joined)) == 3);
    CHECK(memcmp(joined, payload + 1, 3) == 0);
    CHECK(registered.TransferDataHandler(binding, &receive, 6, 1, &packet, &transferred) == RDCU_NC_OK);
    CHECK(transferred == 0);
    CHECK(receiveErrors == errors && debugconLength == 0);

    empty.Length = 1;
    last[0] = 0xA5;
    for (i = 0; i < 2; ++i) {
        CHECK(registered.TransferDataHandler(binding, &receive, 0, 6, &packet, &transferred) == RDCU_NC_OK);
        CHECK(transferred == sizeof(first) && memcmp(first, payload, sizeof(first)) == 0);
        CHECK(last[0] == 0xA5 && adapter->NullTransferBuffer == nullTransfers + i + 1);
        CHECK(receiveErrors == errors + (nullTransfers == 0));
    }
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK(strcmp(debugcon, "nt31.td.null\nnt31.td.null\n") == 0);
#else
    CHECK(debugconLength == 0 && debugcon[0] == '\0');
#endif
}

static void testRequests(RDCU31_HANDLE binding, RDCU31_HANDLE other)
{
    RDCU31_REQUEST r;
    RDCU31_U32 word;
    RDCU31_U8 address[6] = { 1, 2, 3, 4, 5, 6 };
    RDCU31_U8 out[6], oversized[198];
    unsigned changes;
    memset(&r, 0, sizeof(r));
    r.Oid = RDCU31_OID_MAC_OPTIONS;
    r.InformationBuffer = &word;
    r.InformationBufferLength = 1;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_BUF_TOO_SHORT);
    CHECK(r.BytesDone == 0 && r.BytesNeeded == 4);
    r.InformationBufferLength = sizeof(word);
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_OK);
    CHECK(word == 7 && r.BytesDone == 4 && r.BytesNeeded == 0);

    r.Oid = RDCU31_OID_CURRENT_MAC;
    r.InformationBuffer = out;
    r.InformationBufferLength = sizeof(out) - 1;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_BUF_TOO_SHORT);
    CHECK(r.BytesDone == 0 && r.BytesNeeded == 6);
    r.Oid = RDCU31_OID_PERMANENT_MAC;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_BUF_TOO_SHORT);
    CHECK(r.BytesDone == 0 && r.BytesNeeded == 6);
    r.InformationBuffer = &word;
    r.InformationBufferLength = sizeof(word);

    r.Oid = RDCU31_OID_PACKET_FILTER;
    r.RequestType = RDCU31_REQUEST_SET;
    changes = filterAdjusts;
    word = 0x10;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_NOT_SUPPORTED);
    CHECK(filterAdjusts == changes && !r.BytesDone && !r.BytesNeeded);
    word = 7;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_OK && r.BytesDone == 4);
    CHECK(adapter->Core->Filter == 15);
    r.RequestType = RDCU31_REQUEST_QUERY_STATISTICS;
    CHECK(registered.QueryGlobalStatisticsHandler(adapter, &r) == RDCU_NC_OK && word == 15);
    r.RequestType = RDCU31_REQUEST_QUERY;
    CHECK(registered.RequestHandler(other, &r) == RDCU_NC_OK && word == 0);
    r.InformationBufferLength = 2;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_INVALID_LEN && r.BytesNeeded == 4);
    r.InformationBufferLength = 4;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_OK && word == 7);
    r.RequestType = RDCU31_REQUEST_SET;
    word = 2;
    setStatus = RDCU_NC_NOT_SUPPORTED;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_NOT_SUPPORTED);
    setStatus = RDCU_NC_OK;
    r.RequestType = RDCU31_REQUEST_QUERY;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_OK && word == 7);

    r.Oid = RDCU31_OID_MULTICAST;
    r.RequestType = RDCU31_REQUEST_SET;
    r.InformationBuffer = address;
    r.InformationBufferLength = 5;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_INVALID_LEN && r.BytesNeeded == 6);
    r.InformationBufferLength = sizeof(address);
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_OK && r.BytesDone == 6);
    CHECK(adapter->Core->MulticastLength == 6 && memcmp(address, adapter->Core->Multicast, 6) == 0);
    changes = addressChanges;
    memset(oversized, 0xAA, sizeof(oversized));
    r.InformationBuffer = oversized;
    r.InformationBufferLength = sizeof(oversized);
    CHECK(registered.RequestHandler(binding, &r) == RDCU31_MULTICAST_FULL);
    CHECK(addressChanges == changes && !r.BytesDone && !r.BytesNeeded);
    r.RequestType = RDCU31_REQUEST_QUERY;
    r.InformationBuffer = out;
    r.InformationBufferLength = 0;
    CHECK(registered.RequestHandler(other, &r) == RDCU_NC_OK && r.BytesDone == 0);
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_INVALID_LEN && r.BytesNeeded == 6);
    r.InformationBufferLength = sizeof(out);
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_OK && r.BytesDone == 6);
    CHECK(memcmp(address, out, sizeof(out)) == 0);
}

static void testStopping(RDCU31_HANDLE binding)
{
    RDCU31_REQUEST r;
    RDCU31_U32 word = 1;
    unsigned queries = coreQueries, sets = coreSets, adjusts = filterAdjusts;
    unsigned changes = closeChanges;
    RDCU31_STATUS status;

    memset(&r, 0, sizeof(r));
    r.Oid = RDCU31_OID_MAC_OPTIONS;
    r.InformationBuffer = &word;
    r.InformationBufferLength = sizeof(word);
    Rdcu31AcquireLock(&adapter->FilterLock);
    adapter->Stopping = 1;
    Rdcu31ReleaseLock(&adapter->FilterLock);
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_FAILURE);
    CHECK(coreQueries == queries && r.BytesDone == 0 && r.BytesNeeded == 0);
    r.Oid = RDCU31_OID_PACKET_FILTER;
    r.RequestType = RDCU31_REQUEST_SET;
    CHECK(registered.RequestHandler(binding, &r) == RDCU_NC_FAILURE);
    CHECK(filterAdjusts == adjusts && coreSets == sets);

    changeOnClose = 1;
    status = registered.CloseAdapterHandler(binding);
    CHECK(status == RDCU_NC_OK);
    CHECK(closeChanges == changes + 1 && coreSets == sets);
    changeOnClose = 0;
    Rdcu31AcquireLock(&adapter->FilterLock);
    adapter->Stopping = 0;
    Rdcu31ReleaseLock(&adapter->FilterLock);
    /* Let the remaining cases run if the old edge rejected the close. */
    if (status != RDCU_NC_OK) CHECK(registered.CloseAdapterHandler(binding) == RDCU_NC_OK);
    CHECK(allocations == 3);
}

static void testBindings(KIRQL entryIrql)
{
    RDCU31_HANDLE binding = NULL, other = NULL;
    RDCU31_STATUS error;
    unsigned selected, closes;
    RDCU31_OPEN unknown;
    int media[2] = { 1, 0 };
    irql = entryIrql;
    CHECK(registered.OpenAdapterHandler(&error, &binding, &selected, media, 1,
        adapter, adapter, 0, NULL) == RDCU31_UNSUPPORTED_MEDIA);
    failOpen = 1;
    CHECK(registered.OpenAdapterHandler(&error, &binding, &selected, media, 2,
        adapter, adapter, 0, NULL) == RDCU_NC_RESOURCES);
    failOpen = 0;
    CHECK(!held && irql == entryIrql && allocations == 2);
    CHECK(registered.OpenAdapterHandler(&error, &binding, &selected, media, 2,
        adapter, adapter, 0, NULL) == RDCU_NC_OK);
    CHECK(binding && selected == 1 && error == RDCU_NC_OK);
    CHECK(registered.OpenAdapterHandler(&error, &other, &selected, media, 2,
        adapter, adapter, 0, NULL) == RDCU_NC_OK);
    if (!binding || !other) return;

    memset(&unknown, 0, sizeof(unknown));
    unknown.Adapter = adapter;
    unknown.FilterHandle = &unknown;
    closes = filterCloses;
    CHECK(registered.CloseAdapterHandler(&unknown) == RDCU_NC_FAILURE);
    CHECK(filterCloses == closes);
    CHECK(registered.ResetHandler(binding) == RDCU_NC_OK);
    CHECK(registered.SendHandler(binding, NULL) == RDCU_NC_FAILURE);
    testRequests(binding, other);
    testTransfer(binding);
    CHECK(!held && irql == entryIrql);
    closeStatus = RDCU_NC_FAILURE;
    CHECK(registered.CloseAdapterHandler(binding) == RDCU_NC_FAILURE && allocations == 4);
    closeStatus = RDCU_NC_OK;
    testStopping(binding);
    closeStatus = RDCU31_CLOSING_INDICATING;
    CHECK(registered.CloseAdapterHandler(other) == 0x103UL && allocations == 3);
    CHECK(!adapter->Opens);
    irql = 2;
    Rdcu31AcquireLock(&adapter->FilterLock);
    deferredClose(other);
    CHECK(held == 1 && irql == 2 && allocations == 2);
    Rdcu31ReleaseLock(&adapter->FilterLock);
    CHECK(!held && irql == 2);
    irql = 0;
}

static void testReattach(void)
{
    RDCU31_REQUEST request;
    RDCU31_U8 address[6];
    unsigned attaches = attachCalls, detaches = detachCalls, runs = runCalls;
    unsigned messages = macChangeLogs, notices = detachNotices;

    ++localAddress[5];
    lookup.Gone = 1;
    detachPending = 1;
    tick(adapter);
    CHECK(detachCalls == detaches + 1 && runCalls == runs + 1 && timerMs == 100);
    tick(adapter);
    CHECK(detachCalls == detaches + 2 && attachCalls == attaches && adapter->AttachState == Idle);
    CHECK(detachNotices == notices + 1 && !lookup.Borrowed);
    attachPending = 2;
    tick(adapter);
    tick(adapter);
    CHECK(attachCalls == attaches + 2 && runCalls == runs + 1 && timerMs == 100);
    tick(adapter);
    CHECK(attachCalls == attaches + 3 && runCalls == runs + 2 && timerMs == 250);
    CHECK(macChangeLogs == messages + 1 && adapter->AttachState == Attached);
    CHECK(memcmp(adapter->Address, boundAddress, sizeof(boundAddress)) == 0);
    CHECK(memcmp(filterAddress, boundAddress, sizeof(boundAddress)) == 0);

    memset(&request, 0, sizeof(request));
    request.RequestType = RDCU31_REQUEST_QUERY_STATISTICS;
    request.InformationBuffer = address;
    request.InformationBufferLength = sizeof(address);
    request.Oid = RDCU31_OID_CURRENT_MAC;
    CHECK(registered.QueryGlobalStatisticsHandler(adapter, &request) == RDCU_NC_OK);
    CHECK(request.BytesDone == sizeof(address) && memcmp(address, boundAddress, sizeof(address)) == 0);
    request.Oid = RDCU31_OID_PERMANENT_MAC;
    CHECK(registered.QueryGlobalStatisticsHandler(adapter, &request) == RDCU_NC_OK);
    CHECK(request.BytesDone == sizeof(address) && memcmp(address, boundAddress, sizeof(address)) == 0);
    --localAddress[5];
}

static void testTraffic(void)
{
    RDCU31_U8 frame[18] = { 0 };
    TEST_BUFFER head, tail;
    RDCU31_PACKET packet;
    RDCU31_STATUS error;
    unsigned i, sent, selected;
    int media = 0;

    memcpy(frame, destination, sizeof(destination));
    tail.Next = NULL;
    tail.Data = frame + 3;
    tail.Length = sizeof(frame) - 3;
    head.Next = &tail;
    head.Data = frame;
    head.Length = 3;
    packet.Private.Head = &head;
    packet.Private.TotalLength = 0;
    CHECK(registered.OpenAdapterHandler(&error, &sendBinding, &selected, &media, 1,
        adapter, adapter, 0, NULL) == RDCU_NC_OK);
    receiveBinding = sendBinding;

    sent = sendCalls;
    Rdcu31AcquireLock(&adapter->FilterLock);
    adapter->Stopping = 1;
    Rdcu31ReleaseLock(&adapter->FilterLock);
    CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_FAILURE && sendCalls == sent);
    Rdcu31AcquireLock(&adapter->FilterLock);
    adapter->Stopping = 0;
    Rdcu31ReleaseLock(&adapter->FilterLock);

    tail.Length = 10;
    CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_FAILURE);
    tail.Length = 1512;
    CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_FAILURE && sendCalls == sent);
    tail.Length = sizeof(frame) - 3;

    sendResult = RDCU_NC_SEND_ACCEPTED;
    CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_OK);
    CHECK(sendLength == sizeof(frame) && memcmp(frame, sendCopy, sizeof(frame)) == 0);
    CHECK(!adapter->LoopCount);
    loopDecision = 1;
    sendResult = RDCU_NC_SEND_FULL;
    CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_RESOURCES);
    CHECK(!adapter->LoopCount && timerMs == 250);

    frame[14] = 1;
    /* Only the NDIS filter's current adapter address decides this loopback. */
    loopDecision = 0;
    frame[5] = localAddress[5];
    sendResult = RDCU_NC_SEND_ACCEPTED;
    CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_OK);
    CHECK(adapter->LoopCount == 1 && timerMs == 0);
    frame[5] = destination[5];
    loopDecision = 1;
    sendResult = RDCU_NC_SEND_DOWN;
    for (i = 2; i <= 9; ++i) {
        frame[14] = (RDCU31_U8)i;
        CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_OK);
    }
    CHECK(adapter->LoopCount == 8 && adapter->LoopDrops == 1 && !indicateCalls);
    tick(adapter);
    CHECK(!adapter->LoopCount && indicateCalls == 8 && indicateCompleteCalls == 1);
    for (i = 0; i < 8; ++i) CHECK(receivedMarker[i] == i + 1);

    frame[14] = 10;
    frame[15] = 0xA5;
    frame[16] = 0x5A;
    rxFrame = frame;
    rxLength = sizeof(frame);
    receiveSend = &packet;
    sendResult = RDCU_NC_SEND_ACCEPTED;
    sent = sendCalls;
    tick(adapter);
    CHECK(!receiveSend && sendCalls == sent + 1 && adapter->LoopCount == 1);
    CHECK(indicateCalls == 9 && indicateCompleteCalls == 2 && receivedMarker[8] == 10);
    CHECK(timerMs == 0);
    tick(adapter);
    CHECK(!adapter->LoopCount && indicateCalls == 10 && indicateCompleteCalls == 3);
    CHECK(receivedMarker[9] == 10);
    CHECK(!loopReadsOutsideFlight);

    irql = DISPATCH_LEVEL;
    adapter->Core->Host.Indicate(adapter, frame, 13);
    adapter->Core->Host.Indicate(adapter, frame, 1515);
    adapter->AttachState = Detaching;
    adapter->Filter = NULL;
    adapter->Core->Host.Indicate(adapter, frame, sizeof(frame));
    adapter->Core->Host.IndicateDone(adapter);
    adapter->Filter = &filterHandle;
    adapter->AttachState = Attached;
    irql = 0;
    CHECK(indicateCalls == 10 && indicateCompleteCalls == 3);

    closeStatus = RDCU31_CLOSING_INDICATING;
    CHECK(registered.CloseAdapterHandler(sendBinding) == 0x103UL);
    sent = sendCalls;
    CHECK(registered.SendHandler(sendBinding, &packet) == RDCU_NC_FAILURE && sendCalls == sent);
    irql = 2;
    Rdcu31AcquireLock(&adapter->FilterLock);
    deferredClose(sendBinding);
    Rdcu31ReleaseLock(&adapter->FilterLock);
    irql = 0;
    receiveBinding = sendBinding = NULL;
}

static ULONG RDCU31_API tickThread(void *arg)
{
    tick(arg);
    return 0;
}

static void testTimer(void)
{
    unsigned runs = runCalls, arms = timerArms;
    void *worker;
    dpcEntered = CreateEventA(NULL, 1, 0, NULL);
    dpcResume = CreateEventA(NULL, 1, 0, NULL);
    CHECK(dpcEntered && dpcResume);
    worker = CreateThread(NULL, 0, tickThread, adapter, 0, NULL);
    if (!worker || WaitForSingleObject(dpcEntered, 10000) != 0) {
        puts("timer thread did not reach the fake core");
        exit(1);
    }
    tick(adapter);
    CHECK(adapter->RunBusy && adapter->RunAgain && runCalls == runs + 1 && timerArms == arms);
    SetEvent(dpcResume);
    if (WaitForSingleObject(worker, 10000) != 0) exit(1);
    CloseHandle(worker);
    CloseHandle(dpcResume);
    CloseHandle(dpcEntered);
    dpcEntered = dpcResume = NULL;
    CHECK(!adapter->RunBusy && !adapter->RunAgain && timerMs == 0 && timerArms == arms + 2);

    kickOnRearm = 1;
    arms = timerArms;
    tick(adapter);
    CHECK(!kickOnRearm && timerArms == arms + 3 && timerMs == 0);

    ticks = 17;
    adapter->Core->Host.Lock(adapter);
    CHECK(adapter->Core->Host.NowMs(adapter) == 265);
    ticks = ((__int64)1 << 32) + 17;
    CHECK(adapter->Core->Host.NowMs(adapter) == (RDCU_U32)(ticks * 156250 / 10000));
    adapter->Core->Host.Unlock(adapter);
}

typedef struct {
    RDCU31_HANDLE Binding;
    RDCU31_PACKET Packet;
    RDCU31_STATUS Result;
} TEST_SEND;

static ULONG RDCU31_API sendThread(void *context)
{
    TEST_SEND *send = context;
    irql = 2;
    send->Result = registered.SendHandler(send->Binding, &send->Packet);
    return 0;
}

static void testRemove(int waitForSend)
{
    RDCU31_ADAPTER *old = adapter;
    RDCU31_STATUS error;
    unsigned arms = timerArms, delays = delayCalls, selected;
    unsigned destroys = coreDestroys, closes = lookupCloses, detaches = detachCalls;
    int media = 0;
    RDCU31_U8 frame[18] = {0};
    TEST_BUFFER buffer;
    TEST_SEND send;
    void *worker;

    memcpy(frame, destination, sizeof(destination));
    buffer.Next = NULL;
    buffer.Data = frame;
    buffer.Length = sizeof(frame);
    memset(&send, 0, sizeof(send));
    send.Packet.Private.Head = &buffer;
    CHECK(registered.OpenAdapterHandler(&error, &send.Binding, &selected, &media, 1,
        adapter, adapter, 0, NULL) == RDCU_NC_OK);
    closeStatus = RDCU_NC_OK;
    sendResult = RDCU_NC_SEND_ACCEPTED;
    loopDecision = 0;
    sendEntered = CreateEventA(NULL, 0, 0, NULL);
    sendResume = CreateEventA(NULL, 0, 0, NULL);
    worker = CreateThread(NULL, 0, sendThread, &send, 0, NULL);
    if (!worker || WaitForSingleObject(sendEntered, 10000) != 0) exit(1);
    CHECK(registered.CloseAdapterHandler(send.Binding) == RDCU_NC_OK);
    CHECK(adapter->InFlight == 1);

    traceLength = 0;
    tracing = 1;
    removeDpc = 1;
    if (waitForSend) {
        sendWorker = worker;
        detachPending = 2;
    } else {
        advanceClock = 1;
    }
    registered.RemoveAdapterHandler(adapter);
    if (waitForSend) {
        CHECK(strcmp(trace, "CWTTTBLXFD") == 0 && delayCalls == delays + 3);
        CHECK(!sendWorker && allocations == 1);
        if (coreDestroys == destroys) Rdcu31Free(old->Core, sizeof(*old->Core));
    } else {
        CHECK(strcmp(trace, "CFD") == 0 && delayCalls == delays + 384);
        CHECK(old->InFlight == 1 && allocations == 2 && old->Lookup == &lookup);
        CHECK(lookupCloses == closes && coreDestroys == destroys && detachCalls == detaches);
        SetEvent(sendResume);
        if (WaitForSingleObject(worker, 10000) != 0) exit(1);
        Rdcu31Free(old->Core, sizeof(*old->Core));
    }
    CHECK(send.Result == RDCU_NC_OK && old->InFlight == 0);
    CHECK(!adapter && allocations == 1 && retired);
    tick(old);
    CHECK(timerArms == arms && !old->RunBusy);
    Rdcu31Free(old, sizeof(*old));  /* The fake DPC above is the last firing. */
    tracing = removeDpc = advanceClock = 0;
    CloseHandle(worker);
    CloseHandle(sendEntered);
    CloseHandle(sendResume);
    sendEntered = sendResume = NULL;
}

static void testAttachTimeout(void)
{
    static const struct {
        RDCU31_U32 ConfiguredWait;
        int WaitMissing;
        unsigned AttachSeconds;
        unsigned DeadlineSeconds;
    } cases[] = {
        {          0, 1,   11, 10 },
        {          0, 0,   31, 10 },
        {         30, 0,   31, 30 },
        {         61, 0,   62, 60 },
        {       3600, 0, 3601, 60 },
        {       4000, 0,   61, 60 },
        {0xFFFFFFFFU, 0,   61, 60 }
    };
    unsigned attaches = attachCalls, reg = registeredAdapters, arms = timerArms;
    unsigned messages = attachTimeoutLogs, timers = initializedTimers, delays = delayCalls;
    unsigned i, deadlineTicks;

    configuredWait = 23;
    advanceClock = 1;
    attachPending = 24 * 64;
    detachPending = 1;
    tracing = 1;
    traceLength = 0;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU31_ADAPTER_NOT_FOUND);
    /* Each second takes 64 ticks at 15.625 ms, with one extra delay to detach. */
    CHECK(attachCalls == attaches + 23 * 64 && delayCalls == delays + 23 * 64 + 1);
    CHECK(!adapter && !allocations && initializedTimers == timers);
    CHECK(registeredAdapters == reg && timerArms == arms && attachTimeoutLogs == messages + 1);

    tracing = 0;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        configuredWait = cases[i].ConfiguredWait;
        waitMissing = cases[i].WaitMissing;
        attachPending = cases[i].AttachSeconds * 64;
        deadlineTicks = cases[i].DeadlineSeconds * 64;
        attaches = attachCalls;
        delays = delayCalls;
        CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU31_ADAPTER_NOT_FOUND);
        CHECK(attachCalls == attaches + deadlineTicks && delayCalls == delays + deadlineTicks);
        CHECK(!adapter && !allocations && initializedTimers == timers);
        CHECK(registeredAdapters == reg && timerArms == arms && attachTimeoutLogs == messages + i + 2);
    }

    lookupStatus = RDCU31_ADAPTER_NOT_FOUND;
    tracing = 1;
    traceLength = 0;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU31_ADAPTER_NOT_FOUND);
    CHECK(strcmp(trace, "TXU") == 0 && !adapter && !allocations);
    tracing = advanceClock = attachPending = 0;
    lookupStatus = RDCU_NC_OK;
}

static void testDetachTimeout(void)
{
    RDCU31_ADAPTER *old;
    unsigned delays, messages, detaches, arms;
    unsigned closes = lookupCloses, destroys = coreDestroys;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_OK);
    old = adapter;
    tick(old);
    CHECK(old->AttachState == Attached);
    delays = delayCalls;
    messages = logs;
    detaches = detachCalls;
    detachPending = RDCU31_REMOVE_POLLS + 1;
    traceLength = 0;
    tracing = 1;
    arms = timerArms;
    registered.RemoveAdapterHandler(old);
    CHECK(detachCalls == detaches + RDCU31_REMOVE_POLLS + 1 &&
        delayCalls == delays + RDCU31_REMOVE_POLLS && logs == messages + 1);
    CHECK(!adapter && allocations == 2 && old->Lookup == &lookup && !old->TimerEnabled);
    CHECK(trace[0] == 'C' && lookupCloses == closes && coreDestroys == destroys);
    tick(old);
    old->Core->Host.Kick(old);
    CHECK(timerArms == arms && detachCalls == detaches + RDCU31_REMOVE_POLLS + 1);
    tracing = 0;
    /* The fake service owns no callback after the test. */
    Rdcu31Free(old->Core, sizeof(*old->Core));
    Rdcu31Free(old, sizeof(*old));
}

static void testStartupDetachTimeout(void)
{
    unsigned detaches = detachCalls, destroys = coreDestroys, closes = lookupCloses;
    unsigned notices = detachNotices;

    retired = 0;
    adapterStatus = RDCU_NC_FAILURE;
    detachPending = RDCU31_REMOVE_POLLS + 1;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_FAILURE);
    CHECK(detachCalls == detaches + RDCU31_REMOVE_POLLS + 1);
    CHECK(adapter && allocations == 2 && retired);
    CHECK(coreDestroys == destroys && lookupCloses == closes && detachNotices == notices);
    if (adapter) {
        CHECK(adapter->Lookup == &lookup && !adapter->TimerEnabled && lookup.Borrowed);
        Rdcu31Free(adapter->Core, sizeof(*adapter->Core));
        Rdcu31Free(adapter, sizeof(*adapter));
    }
    adapterStatus = RDCU_NC_OK;
    detachPending = 0;
}

static void testSendDetach(int gone)
{
    RDCU31_ADAPTER *old;
    RDCU31_STATUS error;
    RDCU31_HANDLE binding;
    RDCU31_PACKET packet;
    RDCU31_U8 frame[18] = {0};
    TEST_BUFFER buffer;
    unsigned selected, runs = runCalls, detaches = detachCalls, notices = detachNotices;
    unsigned destroys = coreDestroys, closes = lookupCloses;
    unsigned receives = indicateCalls, completes = indicateCompleteCalls;
    int media = 0;

    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_OK);
    if (!adapter) return;
    old = adapter;
    memcpy(frame, destination, sizeof(destination));
    buffer.Next = NULL;
    buffer.Data = frame;
    buffer.Length = sizeof(frame);
    memset(&packet, 0, sizeof(packet));
    packet.Private.Head = &buffer;
    CHECK(registered.OpenAdapterHandler(&error, &binding, &selected, &media, 1,
        old, old, 0, NULL) == RDCU_NC_OK);
    sendResult = RDCU_NC_SEND_ACCEPTED;
    loopDecision = 0;
    CHECK(registered.SendHandler(binding, &packet) == RDCU_NC_OK);
    CHECK(runCalls == runs && old->Core->TxCount == 1);
    rxFrame = frame;
    rxLength = sizeof(frame);
    if (gone) {
        receiveBinding = binding;
        lookup.Gone = 1;
        tick(old);
        CHECK(detachCalls == detaches + 1 && runCalls == runs + 1);
        CHECK(old->AttachState == Detaching && !old->Core->TxCount);
        CHECK(indicateCalls == receives + 1 && indicateCompleteCalls == completes + 1);
        tick(old);
        CHECK(detachCalls == detaches + 2 && old->AttachState == Idle);
        CHECK(detachNotices == notices + 1 && !lookup.Borrowed);
        receiveBinding = NULL;
    }

    closeStatus = RDCU_NC_OK;
    CHECK(registered.CloseAdapterHandler(binding) == RDCU_NC_OK);
    registered.RemoveAdapterHandler(old);
    if (!gone) {
        CHECK(runCalls == runs + 1 && detachCalls == detaches + 2);
        CHECK(detachNotices == notices + 1 && !lookup.Borrowed);
        CHECK(indicateCalls == receives && indicateCompleteCalls == completes && !rxFrame);
    }
    CHECK(coreDestroys == destroys + 1 && lookupCloses == closes + 1);
    CHECK(!adapter && allocations == 1 && irql == 0);
    if (coreDestroys == destroys) Rdcu31Free(old->Core, sizeof(*old->Core));
    Rdcu31Free(old, sizeof(*old));
    rxFrame = NULL;
}

static void testZeroWaitAttach(void)
{
    configuredWait = 0;
    attachPending = 1;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_OK);
    if (adapter) {
        RDCU31_ADAPTER *old = adapter;
        registered.RemoveAdapterHandler(old);
        Rdcu31Free(old, sizeof(*old));
    }
}

#include "n31mac_startup_cases.h"

static void testRegistration(void)
{
    RDCU31_SETTINGS settings;

    registerStatus = RDCU_NC_FAILURE;
    CHECK(macEntry(&registered, NULL) == (NTSTATUS)RDCU_NC_FAILURE && terminated == 1);
    registerStatus = RDCU_NC_OK;
    CHECK(macEntry(&registered, NULL) == 0);
    CHECK(registered.AddAdapterHandler && registered.RemoveAdapterHandler && registered.UnloadMacHandler);
    Rdcu31ReadSettings(&registered, &settings);
    CHECK(settings.WaitSeconds == 10 && settings.AdapterNumber == 0);
    configAvailable = 1;
    configuredWait = 3601;
    Rdcu31ReadSettings(&registered, &settings);
    CHECK(settings.WaitSeconds == 3600 && settings.AdapterNumber == 4);
    configuredWait = 3600;
    Rdcu31ReadSettings(&registered, &settings);
    CHECK(settings.WaitSeconds == 3600 && settings.AdapterNumber == 4);
    configuredWait = 0;
    Rdcu31ReadSettings(&registered, &settings);
    CHECK(settings.WaitSeconds == 0 && settings.AdapterNumber == 4);

    adapterStatus = RDCU_NC_FAILURE;
    tracing = 1;
    traceLength = 0;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_FAILURE);
    CHECK(strcmp(trace, "AKEGFTBLXU") == 0);
    tracing = 0;
    adapterStatus = RDCU_NC_OK;
    failFilter = 1;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_RESOURCES);
    failFilter = 0;
    failCore = 1;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_RESOURCES);
    failCore = 0;
    CHECK(!adapter && !allocations && !registeredAdapters && !deregisteredAdapters);
    CHECK(createdFilters == 1 && deletedFilters == 1 && !initializedTimers);
    lookupStatus = RDCU_NC_RESOURCES;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_RESOURCES);
    CHECK(!adapter && !allocations && !timerArms && deletedFilters == 1);

    lookupStatus = RDCU_NC_OK;
    testAttachTimeout();

    configuredWait = 1;
    attachResult = RDCU_NC_FAILURE;
    detachPending = 1;
    /* The first attach fails, then the fake core becomes available. */
    tracing = advanceClock = retryAttach = 1;
    traceLength = 0;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_OK);
    CHECK(strcmp(trace, "ATTBAAKEGS") == 0);
    tracing = advanceClock = retryAttach = 0;
    CHECK(adapter && initializedTimers == 1 && closedConfigs == 17);
    if (!adapter) return;
    CHECK(adapter->Settings.WaitSeconds == 1 && adapter->Settings.AdapterNumber == 4);
    CHECK(timerArms == 1 && timerMs == 250 && adapter->AttachState == Attached);
    testBindings(0);
    testBindings(2);
    CHECK(completed == 2);
    testTraffic();
    testTimer();
    testReattach();
    testRemove(1);
    registered.UnloadMacHandler(&registered);
    CHECK(!adapter && !allocations && !held && irql == 0);
    CHECK(registeredAdapters == 1 && deregisteredAdapters == 1 && deletedFilters == 2);
    testDetachTimeout();
    detachPending = 0;
    CHECK(registered.AddAdapterHandler(&registered, &registered, NULL) == RDCU_NC_OK);
    if (adapter) {
        RDCU31_OPEN binding = {0};
        binding.Adapter = adapter;
        irql = DISPATCH_LEVEL;
        CHECK(adapter->NullTransferBuffer == 0);
        testTransfer(&binding);
        irql = 0;
        testRemove(0);
    }
    testStartupDetachTimeout();
    testSendDetach(1);
    testSendDetach(0);
    testZeroWaitAttach();
    testRevokedStartupOpen(0);
    testRevokedStartupOpen(1);
    CHECK(!adapter && !allocations && !held && irql == 0);
}

int main(void)
{
    testLayout();
    testImage();
    testRegistration();
    printf("test_n31mac: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
