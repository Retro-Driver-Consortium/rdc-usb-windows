/* Serialized NT edge, linked with rdcu_nc.c, rdcu_nc_oid.c and net_frame.c.
 * The simulated PASSIVE and DISPATCH contexts assert lock and callback order.
 * Build under WSL, from the worktree root, with CORE the rdc-usb-core checkout
 * and OUT a scratch folder:
 * gcc -m32 -std=c89 -fshort-wchar -D__stdcall= -fsanitize=address,undefined
 *     -Wall -Wextra -I src/include -I $CORE/src/include -I $CORE/src/xhci
 *     -I $CORE/src/usb4 -I src/wdm/net/ndisn tests/host/test_rdcu_nt_edge.c
 *     src/wdm/net/ndisn/rdcu_nc.c src/wdm/net/ndisn/rdcu_nc_oid.c
 *     $CORE/src/usb4/net_frame.c -o $OUT/test_nt_edge
 * The test includes the edge's two C files itself.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#if defined(XHCI_FLAVOUR_QEMU) && defined(__linux__) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE
#endif
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#if defined(XHCI_FLAVOUR_QEMU)
#if defined(_WIN32)
/* Declare the page APIs without pulling Windows types into the fake NDIS. */
__declspec(dllimport) void *__stdcall VirtualAlloc(void *, size_t, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualProtect(void *, size_t, unsigned long, unsigned long *);
__declspec(dllimport) int __stdcall VirtualFree(void *, size_t, unsigned long);
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define MEM_RELEASE 0x8000UL
#define PAGE_READWRITE 0x04UL
#define PAGE_NOACCESS 0x01UL
#else
#include <sys/mman.h>
#endif
#define TEST_PAGE_SIZE 4096
#endif

static unsigned checks;
#define CHECK(condition) do { ++checks; assert(condition); } while (0)

#define RDCU_NT_EDGE_TEST
#define DISPATCH_LEVEL 2
#define NDIS_STATUS_PENDING 0x103UL
#define KernelMode 0
#include "rdcu_nc_priv.h"
#include "rdcu_nc_oid.h"
#define NDIS_STATUS_SUCCESS 0UL
#define NDIS_STATUS_FAILURE 0xC0000001UL
#define NDIS_STATUS_NOT_SUPPORTED 0xC00000BBUL
#define NDIS_STATUS_RESOURCES 0xC000009AUL
#define NDIS_ERROR_CODE_DRIVER_FAILURE 0xC000138DUL
#define NDIS_STATUS_ADAPTER_NOT_FOUND 0xC0010006UL
#define NDIS_STATUS_UNSUPPORTED_MEDIA 0xC0010019UL
#define NdisZeroMemory(p, n) memset(p, 0, n)
#define NdisMoveMemory(p, q, n) memcpy(p, q, n)

typedef PVOID NDIS_HANDLE;
typedef struct Buffer {
    struct Buffer *Next;
    void *Data;
    unsigned Length;
} *PNDIS_BUFFER;
typedef struct Packet {
    PNDIS_BUFFER First;
    int Pending;
} *PNDIS_PACKET;
typedef void (*TIMER_FUNCTION)(PVOID, PVOID, PVOID, PVOID);
typedef struct { TIMER_FUNCTION Run; PVOID Context; int Armed; } NDIS_MINIPORT_TIMER;
typedef struct Dpc { void (*Run)(struct Dpc *, PVOID, PVOID, PVOID);
                     PVOID Context; int Queued; } KDPC, *PKDPC;
typedef int KIRQL;
typedef unsigned int UINT, *PUINT;
typedef BOOLEAN *PBOOLEAN;
typedef ULONG NDIS_STATUS, *PNDIS_STATUS, NDIS_OID;
typedef long NTSTATUS;
typedef struct { USHORT Length, MaximumLength; WCHAR *Buffer; } NDIS_STRING;
#define NDIS_STRING_CONST(s) { sizeof(L ## s) - sizeof(WCHAR), sizeof(L ## s), L ## s }
typedef NDIS_STRING *PUNICODE_STRING;
typedef struct Driver { int Unused; } *PDRIVER_OBJECT;
typedef struct EthFilter { int Unused; } *PETH_FILTER;
typedef struct {
    UCHAR Prefix[0xD8];
    PETH_FILTER EthDB;
} FAKE_MINIPORT_BLOCK;
typedef int NDIS_MEDIUM, *PNDIS_MEDIUM, NDIS_SPIN_LOCK;
typedef struct { ULONG LowPart; long HighPart; long QuadPart; } LARGE_INTEGER, NDIS_PHYSICAL_ADDRESS;

enum { NdisMedium802_3, NdisInterfaceInternal = 0 };
enum { NdisParameterInteger, NdisParameterHexInteger };
typedef struct {
    int ParameterType;
    union { ULONG IntegerData; } ParameterData;
} NDIS_CONFIGURATION_PARAMETER, *PNDIS_CONFIGURATION_PARAMETER;

typedef struct {
    unsigned char MajorNdisVersion, MinorNdisVersion;
    unsigned short Filler;
    UINT Reserved;
    BOOLEAN (*CheckForHangHandler)(NDIS_HANDLE);
    PVOID DisableInterruptHandler, EnableInterruptHandler;
    void (*HaltHandler)(NDIS_HANDLE);
    PVOID HandleInterruptHandler;
    NDIS_STATUS (*InitializeHandler)(PNDIS_STATUS, PUINT, PNDIS_MEDIUM, UINT,
                                     NDIS_HANDLE, NDIS_HANDLE);
    PVOID ISRHandler;
    NDIS_STATUS (*QueryInformationHandler)(NDIS_HANDLE, NDIS_OID, PVOID, ULONG,
                                           PULONG, PULONG);
    NDIS_STATUS (*ReconfigureHandler)(PNDIS_STATUS, NDIS_HANDLE, NDIS_HANDLE);
    NDIS_STATUS (*ResetHandler)(PBOOLEAN, NDIS_HANDLE);
    NDIS_STATUS (*SendHandler)(NDIS_HANDLE, PNDIS_PACKET, UINT);
    NDIS_STATUS (*SetInformationHandler)(NDIS_HANDLE, NDIS_OID, PVOID, ULONG,
                                         PULONG, PULONG);
    NDIS_STATUS (*TransferDataHandler)(PNDIS_PACKET, PUINT, NDIS_HANDLE,
                                       NDIS_HANDLE, UINT, UINT);
} NDIS_MINIPORT_CHARACTERISTICS;

#include "rdcu_nt.h"

struct _RDCU_LK {
    XHCI_CM_NET_INTERFACE Table;
    XHCI_CM_NET_CALLBACKS Callbacks;
    void *Client;
    int Ready, Gone, Opening, Closing, Opened, Critical;
    long LastOpen;
};
static RDCU_LK fakeLookup;
static NDIS_MINIPORT_CHARACTERISTICS registered;
static RDCU_NT *instance;
/* The NDIS stubs compare this simulated kernel address without dereferencing it. */
#define TEST_ETHDB ((PETH_FILTER)0x80001000UL)
#if defined(XHCI_FLAVOUR_QEMU)
static FAKE_MINIPORT_BLOCK *miniport;
#else
static FAKE_MINIPORT_BLOCK miniportStorage;
static FAKE_MINIPORT_BLOCK *miniport = &miniportStorage;
#endif
static unsigned receiveErrors;
static ULONG lastReceiveError;
static unsigned lockAcquires, detachedCount;
static int noMac, closeDuringPoll, runCancelledTimers, waitForKick;
static unsigned earlyKicks, dataArms;
static void queueKick(void);
static int autoWorker, goneAfterOpen;
static UCHAR macByte = 0x02, macLastByte = 0x02;
static ULONG readyAfterMs, noMacUntilMs, workerStart;
static const char *expected;
static ULONG lookupSeconds;
static int useConfig, failLookup, failAllocAfter;
static long openResult;
static int irql, inCm, closePolls, neverClose, full, receiveCount, receiveDone;
static int sendDone, resources, releaseCount, cancelRace;
static int closeFailures, lateLink;
static ULONG slowCloseAt;
static unsigned finishPollAfter;

static void NdisWriteErrorLogEntry(NDIS_HANDLE handle, ULONG code, ULONG valueCount, ...)
{
    va_list values;

    CHECK(irql == DISPATCH_LEVEL && !instance->CoreLock);
    CHECK(handle == miniport && code == 0xC000138DUL && valueCount == 1);
    va_start(values, valueCount);
    lastReceiveError = va_arg(values, unsigned long);
    va_end(values);
    ++receiveErrors;
}
static ULONG now;
static UCHAR txFrame[NET_BUF_LEN], ethernet[64];
static NDIS_CONFIGURATION_PARAMETER setting;
#if defined(XHCI_FLAVOUR_QEMU)
static const WCHAR *serviceNames[] = {
    L"RdcUsbQemuSvcLastInitStatus", L"RdcUsbQemuSvcLastInitExit",
    L"RdcUsbQemuSvcLastInitStartMs", L"RdcUsbQemuSvcLastInitEndMs",
    L"RdcUsbQemuSvcLastInitWaitSec", L"RdcUsbQemuSvcLastInitTableMs",
    L"RdcUsbQemuSvcLastInitMacMs", L"RdcUsbQemuSvcLastInitOpen",
    L"RdcUsbQemuSvcLastInitCount"
};
static ULONG serviceValues[sizeof(serviceNames) / sizeof(serviceNames[0])];
#endif
static unsigned configOpens, configReads, configWrites, configCloses;
static unsigned serviceWrites, serviceCreates;
static ULONG entryCount, wrapperNull, regStatus, initEnterCount;
static int captureInit, serviceKeyPresent, wrapperFails;
static NDIS_STATUS registerStatus;

#define NT_SUCCESS(status) ((NTSTATUS)(status) >= 0)
#define Executive 0
#define IO_NO_INCREMENT 0
#define SynchronizationEvent 1
typedef int KEVENT;

static unsigned imageReferences;
static int failPin, haltOnDpcUnlock;
static PDRIVER_OBJECT loadedDriver;

/* Simulated PASSIVE_LEVEL. The pin must precede lookup and DPC dispatch. */
static NTSTATUS ObReferenceObjectByPointer(PDRIVER_OBJECT driver, ULONG access,
                                           PVOID type, int mode)
{
    CHECK(!irql && driver == loadedDriver && !access && !type && mode == KernelMode);
    if (failPin)
        return (NTSTATUS)NDIS_STATUS_RESOURCES;
    ++imageReferences;
    return 0;
}

/* Simulated PASSIVE_LEVEL, no spin lock held. */
static void KeInitializeEvent(KEVENT *event, int type, BOOLEAN state)
{
    CHECK(!irql && type == SynchronizationEvent);
    *event = state;
}

/* Simulated PASSIVE_LEVEL, no spin lock held. */
static NTSTATUS KeWaitForSingleObject(KEVENT *event, int reason, int mode,
                                     BOOLEAN alertable, PVOID timeout)
{
    CHECK(!irql && *event && reason == Executive && mode == KernelMode &&
          !alertable && !timeout);
    *event = 0;
    return 0;
}

/* Simulated PASSIVE_LEVEL, no spin lock held. */
static LONG KeSetEvent(KEVENT *event, int increment, BOOLEAN wait)
{
    CHECK(!irql && !*event && increment == IO_NO_INCREMENT && !wait);
    *event = 1;
    return 0;
}

#if defined(XHCI_FLAVOUR_QEMU)
#define RTL_REGISTRY_ABSOLUTE 0
#define REG_DWORD 4
static const WCHAR serviceKey[] =
    L"\\Registry\\Machine\\System\\CurrentControlSet\\Services\\rdcunet\\Parameters";

/* Simulated PASSIVE_LEVEL, no spin lock held. */
static int sameWide(const WCHAR *a, const WCHAR *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

/* Simulated PASSIVE_LEVEL, no spin lock held. */
static NTSTATUS RtlCreateRegistryKey(ULONG relative, const WCHAR *path)
{
    CHECK(!irql && relative == RTL_REGISTRY_ABSOLUTE && sameWide(path, serviceKey));
    CHECK(!serviceKeyPresent);
    ++serviceCreates;
    serviceKeyPresent = 1;
    return 0;
}

/* Simulated PASSIVE_LEVEL, no spin lock held. */
static NTSTATUS RtlWriteRegistryValue(ULONG relative, const WCHAR *path,
                                     const WCHAR *name, ULONG type,
                                     PVOID data, ULONG size)
{
    ULONG value = *(ULONG *)data;
    unsigned i;

    CHECK(!irql && relative == RTL_REGISTRY_ABSOLUTE && sameWide(path, serviceKey));
    CHECK(type == REG_DWORD && size == sizeof(value));
    if (!serviceKeyPresent) {
        return (NTSTATUS)0xC0000034UL;
    }
    if (sameWide(name, L"RdcUsbQemuDrvEntryCount")) {
        entryCount = value;
    } else if (sameWide(name, L"RdcUsbQemuDrvWrapperNull")) {
        wrapperNull = value;
    } else if (sameWide(name, L"RdcUsbQemuDrvRegStatus")) {
        regStatus = value;
    } else if (sameWide(name, L"RdcUsbQemuInitEnterCount")) {
        initEnterCount = value;
    } else {
        for (i = 0; i < sizeof(serviceNames) / sizeof(serviceNames[0]); ++i) {
            if (sameWide(name, serviceNames[i])) {
                serviceValues[i] = value;
                break;
            }
        }
        CHECK(i < sizeof(serviceNames) / sizeof(serviceNames[0]));
        ++serviceWrites;
    }
    return 0;
}
#endif

/* Host assertion helper, any simulated IRQL. Takes no lock. */
static void observe(char step)
{
    if (*expected != step) {
        fprintf(stderr, "observed '%c', expected \"%s\"\n", step, expected);
    }
    CHECK(*expected == step);
    ++expected;
}

/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisInitializeWrapper(NDIS_HANDLE *wrapper, PDRIVER_OBJECT driver,
                                  PUNICODE_STRING path, PVOID unused)
{
#if defined(XHCI_FLAVOUR_QEMU)
    static ULONG wrapperCalls;
#endif

    (void)path;
    (void)unused;
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK(entryCount == ++wrapperCalls);
#endif
    *wrapper = wrapperFails ? NULL : driver;
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisTerminateWrapper(NDIS_HANDLE handle, PVOID unused)
{
    (void)unused;
    CHECK(handle);
    observe('U');
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static NDIS_STATUS NdisMRegisterMiniport(NDIS_HANDLE handle,
                                        NDIS_MINIPORT_CHARACTERISTICS *chars,
                                        UINT length)
{
    CHECK(handle && length == sizeof(*chars));
    CHECK(wrapperNull == 0);
    registered = *chars;
    return registerStatus;
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisOpenConfiguration(PNDIS_STATUS status, NDIS_HANDLE *config,
                                  NDIS_HANDLE wrapper)
{
    if (captureInit) {
        ++configOpens;
    }
    *config = wrapper;
#if defined(XHCI_FLAVOUR_QEMU)
    if (captureInit) {
        CHECK(initEnterCount == serviceValues[8] + 1);
    }
#endif
    *status = useConfig ? NDIS_STATUS_SUCCESS : NDIS_STATUS_NOT_SUPPORTED;
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisReadConfiguration(PNDIS_STATUS status,
                                  PNDIS_CONFIGURATION_PARAMETER *parameter,
                                  NDIS_HANDLE config, NDIS_STRING *name, int type)
{
    if (captureInit) {
        ++configReads;
    }
    CHECK(config == &setting && type == NdisParameterInteger);
    CHECK(name->Length == sizeof(L"RdcUsbNetWaitSeconds") - sizeof(WCHAR));
    CHECK(memcmp(name->Buffer, L"RdcUsbNetWaitSeconds", name->Length) == 0);
    *parameter = &setting;
    *status = NDIS_STATUS_SUCCESS;
}
/* Simulated PASSIVE_LEVEL. Any configuration write fails the guard. */
void NdisWriteConfiguration(PNDIS_STATUS status, NDIS_HANDLE config,
                            NDIS_STRING *name, PNDIS_CONFIGURATION_PARAMETER value)
{
    (void)config;
    (void)name;
    (void)value;
    ++configWrites;
    *status = NDIS_STATUS_FAILURE;
}

/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisCloseConfiguration(NDIS_HANDLE config)
{
    CHECK(config == &setting);
    if (captureInit) {
        ++configCloses;
    }
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisMSetAttributes(NDIS_HANDLE handle, NDIS_HANDLE context,
                               BOOLEAN busMaster, int bus)
{
    CHECK(handle == miniport && !busMaster && bus == NdisInterfaceInternal);
    instance = context;
    observe('A');
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisMRegisterAdapterShutdownHandler(NDIS_HANDLE handle, PVOID context,
                                                void (*shutdown)(PVOID))
{
    CHECK(handle && context == instance && shutdown);
    observe('S');
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisMDeregisterAdapterShutdownHandler(NDIS_HANDLE handle)
{
    CHECK(handle);
    observe('s');
}
/* Simulated <= DISPATCH_LEVEL, no driver lock at entry. */
static NDIS_STATUS NdisAllocateMemory(PVOID *mem, ULONG bytes, UINT flags,
                                      NDIS_PHYSICAL_ADDRESS highest)
{
    CHECK(flags == 0 && highest.HighPart == -1 && highest.LowPart == (ULONG)-1);
    if (failAllocAfter && --failAllocAfter == 0) {
        *mem = NULL;
        return NDIS_STATUS_RESOURCES;
    }
    *mem = malloc(bytes);
    return *mem ? NDIS_STATUS_SUCCESS : NDIS_STATUS_RESOURCES;
}
/* Simulated <= DISPATCH_LEVEL, no driver lock at entry. */
static void NdisFreeMemory(PVOID mem, ULONG bytes, UINT flags)
{
    CHECK(flags == 0);
    ++releaseCount;
    observe((char)(bytes == sizeof(RDCU_NT) ? 'F' : 'D'));
    free(mem);
}
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisAllocateSpinLock(NDIS_SPIN_LOCK *lock) { *lock = 0; }
/* Simulated PASSIVE_LEVEL, no driver lock at entry. */
static void NdisFreeSpinLock(NDIS_SPIN_LOCK *lock)
{
    CHECK(*lock == 0);
    observe('L');
}
/* Simulated <= DISPATCH_LEVEL, no driver lock at entry. */
static void NdisAcquireSpinLock(NDIS_SPIN_LOCK *lock)
{
    CHECK((*lock)++ == 0);
    ++lockAcquires;
}
/* Simulated DISPATCH_LEVEL, caller holds this spin lock. */
static void NdisReleaseSpinLock(NDIS_SPIN_LOCK *lock)
{
    CHECK((*lock)-- == 1);
    if (haltOnDpcUnlock) {
        CHECK(irql == DISPATCH_LEVEL && lock == &instance->CoreLock);
        CHECK(!instance->KickQueued && !instance->KickDpc.Queued);
        haltOnDpcUnlock = 0;
        /* The DPC is on the stack, but Halt on the other CPU can now
         * release all adapter storage and return to NDIS. */
        irql = 0;
        registered.HaltHandler(instance);
        CHECK(!*expected && imageReferences == 1);
        irql = DISPATCH_LEVEL;
    }
}
/* Simulated any IRQL, core lock may be held. */
static void KeQueryTickCount(LARGE_INTEGER *ticks)
{
    ticks->HighPart = 0;
    ticks->LowPart = now / 10;
}
/* Simulated any IRQL, core lock may be held. */
static ULONG KeQueryTimeIncrement(void) { return 100000; }
/* Simulated any IRQL, core lock may be held. */
static LARGE_INTEGER RtlExtendedIntegerMultiply(LARGE_INTEGER a, long b)
{
    a.LowPart *= b;
    return a;
}
/* Simulated any IRQL, core lock may be held. */
static LARGE_INTEGER RtlExtendedLargeIntegerDivide(LARGE_INTEGER a, ULONG b,
                                                   PULONG remainder)
{
    CHECK(!remainder);
    a.LowPart /= b;
    return a;
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
static void KeInitializeDpc(PKDPC dpc, void (*run)(PKDPC, PVOID, PVOID, PVOID),
                            PVOID context)
{
    dpc->Run = run;
    dpc->Context = context;
    dpc->Queued = 0;
}

/* Simulated CM DPC or other core caller. Core lock held. */
static int KeInsertQueueDpc(PKDPC dpc, PVOID arg1, PVOID arg2)
{
    CHECK(!arg1 && !arg2 && !dpc->Queued && instance->CoreLock);
    dpc->Queued = 1;
    return TRUE;
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
static void KeRaiseIrql(KIRQL level, KIRQL *old)
{
    CHECK(!irql && !instance->CoreLock);
    *old = irql;
    irql = level;
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
static void KeLowerIrql(KIRQL old)
{
    CHECK(irql == DISPATCH_LEVEL && !instance->CoreLock);
    irql = old;
}

/* Host test scheduler enters a serialized NDIS timer or edge DPC unlocked. */
static void fire(NDIS_MINIPORT_TIMER *timer);
static void runKickDpc(void);
static void finishPoll(void);

/* Simulated system worker thread that runs while Initialize waits: the
 * interface becomes Ready after readyAfterMs, the MAC reads zero until
 * noMacUntilMs, and a pending service Open completes. PASSIVE, no lock. */
static void workerStep(void)
{
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), NET_SMALL_MAX };
    KIRQL saved = irql;

    /* Initialize owns the core: the poll timer is not armed while it waits. */
    CHECK(!instance->PollTimer.Armed && fakeLookup.Critical);
    if (noMacUntilMs && now - workerStart >= noMacUntilMs) {
        noMac = 0;
    }
    if (!fakeLookup.Ready && now - workerStart >= readyAfterMs) {
        fakeLookup.Ready = 1;
    }
    if (fakeLookup.Ready && fakeLookup.Opening) {
        irql = 0;
        fakeLookup.LastOpen = openResult;
        if (openResult == XHCI_CM_NET_OK) {
            CHECK(fakeLookup.Table.Open(&fakeLookup, &fakeLookup.Callbacks,
                                        fakeLookup.Client, &cfg) == XHCI_CM_NET_OK);
        }
        fakeLookup.Opening = 0;
        if (goneAfterOpen) {
            /* The table goes away just after Open: the core must detach
             * (Close stays pending for two polls) and attach again. */
            goneAfterOpen = 0;
            fakeLookup.Gone = 1;
            fakeLookup.Ready = 0;
            closePolls = 2;
        }
        irql = saved;
    }
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
static int KeDelayExecutionThread(int mode, BOOLEAN alert, LARGE_INTEGER *delay)
{
    PKDPC dpc = &instance->KickDpc;

    CHECK(mode == KernelMode && !alert && !irql && !instance->CoreLock);
    CHECK(delay->QuadPart == -100000);
    now += (ULONG)(-delay->QuadPart / 10000);
    if (autoWorker) {
        workerStep();
        if (earlyKicks && !instance->Closing) {
            --earlyKicks;
            queueKick();
            runKickDpc();
            CHECK(instance->KickDeferred && !instance->KickQueued);
        }
        CHECK(!instance->Started && !instance->DataTimer.Armed && !instance->DataPending);
    }
    if (runCancelledTimers) {
        CHECK(instance->Closing && fakeLookup.Opened && !fakeLookup.Closing);
        CHECK(instance->PollPending || instance->DataPending);
        if (--runCancelledTimers == 5) {
            instance->PollTimer.Armed = 1;
            fire(&instance->PollTimer);
            CHECK(!instance->PollPending && instance->DataPending && !instance->ActiveTimers);
        }
        if (!runCancelledTimers) {
            instance->DataTimer.Armed = 1;
            fire(&instance->DataTimer);
            CHECK(!instance->DataPending && !instance->DataTimer.Armed && !instance->ActiveTimers);
        }
    }
    if (finishPollAfter) {
        CHECK(instance->Closing && instance->ActiveTimers == 1 && !instance->PollPending);
        CHECK(fakeLookup.Opened && !fakeLookup.Closing);
        if (!--finishPollAfter) {
            finishPoll();
        }
    }
    if (slowCloseAt && now == slowCloseAt) {
        CHECK(neverClose && fakeLookup.Closing && fakeLookup.Opened);
        neverClose = 0;
    }
    if (dpc->Queued) {
        if (waitForKick) {
            CHECK(instance->Closing && instance->Core->State == NcIdle);
            CHECK(delay->QuadPart == -100000);
            observe('Q');
        }
        runKickDpc();
    }
    return 0;
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
static void DbgPrint(const char *message)
{
    CHECK(irql <= DISPATCH_LEVEL && !instance->CoreLock);
    CHECK(strstr(message, "timed out") || strstr(message, "changed"));
    observe((char)(strstr(message, "Initialize") ? 'a' :
                   strstr(message, "changed") ? 'm' : '!'));
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
static void NdisMInitializeTimer(NDIS_MINIPORT_TIMER *timer, NDIS_HANDLE handle,
                                 TIMER_FUNCTION run, PVOID context)
{
    CHECK(!irql && handle == instance->Adapter && context == instance);
    timer->Armed = 0;
    timer->Run = run;
    timer->Context = context;
}

/* Simulated <= DISPATCH_LEVEL. The caller may hold CoreLock. */
static void NdisMSetTimer(NDIS_MINIPORT_TIMER *timer, UINT period)
{
    CHECK(!inCm && period == (timer == &instance->PollTimer ? 1000U : 0U));
    CHECK(instance->Started && !instance->Closing);
    if (timer == &instance->DataTimer) {
        ++dataArms;
    }
    timer->Armed = 1;
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
static void NdisMCancelTimer(NDIS_MINIPORT_TIMER *timer, PBOOLEAN cancelled)
{
    CHECK(!irql && !instance->CoreLock && instance->Closing && fakeLookup.Critical);
    observe((char)(timer == &instance->PollTimer ? 'P' : 'T'));
    *cancelled = timer->Armed && !cancelRace;
    timer->Armed = 0;
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
static void NdisQueryPacket(PNDIS_PACKET packet, PVOID physical, PVOID count,
                            PNDIS_BUFFER *first, PVOID length)
{
    CHECK(!physical && !count && !length && first && !instance->CoreLock);
    *first = packet->First;
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
static void NdisQueryBuffer(PNDIS_BUFFER buffer, PVOID *address, PUINT length)
{
    CHECK(!instance->CoreLock);
    *address = buffer->Data;
    *length = buffer->Length;
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
static void NdisGetNextBuffer(PNDIS_BUFFER buffer, PNDIS_BUFFER *next)
{
    *next = buffer->Next;
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
static void NdisMSendComplete(NDIS_HANDLE handle, PNDIS_PACKET packet,
                              NDIS_STATUS status)
{
    CHECK(irql == DISPATCH_LEVEL && !inCm && !instance->CoreLock);
    CHECK(handle == instance->Adapter && packet->Pending);
    CHECK(status == NDIS_STATUS_SUCCESS);
    packet->Pending = 0;
    ++sendDone;
    if (instance->Closing) {
        observe('d');
    }
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
static void NdisMSendResourcesAvailable(NDIS_HANDLE handle)
{
    CHECK(irql == DISPATCH_LEVEL && !inCm && !instance->CoreLock);
    CHECK(handle == instance->Adapter && !instance->Closing);
    ++resources;
}

/* Simulated DISPATCH_LEVEL. No driver lock held, including TransferData. */
static void EthFilterDprIndicateReceive(PETH_FILTER ethDb, NDIS_HANDLE receive,
                                        char *address, void *header, UINT headerBytes,
                                        void *data, UINT lookahead, UINT packetBytes)
{
    UCHAR copied[9];
    struct Buffer last = { NULL, NULL, 6 };
    struct Buffer first = { NULL, NULL, 3 };
    struct Packet packet = { NULL, 0 };
    UINT used;

    last.Data = copied + 3;
    first.Next = &last;
    first.Data = copied;
    packet.First = &first;

    CHECK(irql == DISPATCH_LEVEL && !inCm && !instance->CoreLock);
    CHECK(ethDb == TEST_ETHDB && receive == instance && !instance->Closing);
    CHECK((void *)address == header && (UCHAR *)data == (UCHAR *)header + NET_ETH_HDR);
    CHECK(headerBytes == NET_ETH_HDR);
    CHECK(lookahead == sizeof(ethernet) - NET_ETH_HDR && lookahead == packetBytes);
    CHECK(!memcmp(header, ethernet, headerBytes));
    CHECK(!memcmp(data, ethernet + NET_ETH_HDR, lookahead));
    CHECK(registered.TransferDataHandler(&packet, &used, instance, receive,
                                          5, sizeof(copied)) == NDIS_STATUS_SUCCESS);
    CHECK(used == sizeof(copied) && !memcmp(copied, ethernet + NET_ETH_HDR + 5, used));
    CHECK(registered.TransferDataHandler(&packet, &used, instance, receive,
                                          lookahead - 2, 9) == NDIS_STATUS_SUCCESS);
    CHECK(used == 2 && !memcmp(copied, ethernet + sizeof(ethernet) - 2, used));
    used = 99;
    CHECK(registered.TransferDataHandler(&packet, &used, instance, miniport,
                                          0, 1) == NDIS_STATUS_FAILURE && !used);
    used = 99;
    CHECK(registered.TransferDataHandler(&packet, &used, instance, receive,
                                          lookahead + 1, 9) == NDIS_STATUS_SUCCESS && !used);
    memset(copied, 0xA5, sizeof(copied));
    last.Data = NULL;
    CHECK(registered.TransferDataHandler(&packet, &used, instance, receive,
                                          5, sizeof(copied)) == NDIS_STATUS_SUCCESS);
    CHECK(used == 3 && !memcmp(copied, ethernet + NET_ETH_HDR + 5, used));
    CHECK(copied[3] == 0xA5);
    CHECK(receiveErrors == 1 && lastReceiveError == 0x52440002UL);
    ++receiveCount;
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
static void EthFilterDprIndicateReceiveComplete(PETH_FILTER ethDb)
{
    CHECK(irql == DISPATCH_LEVEL && !inCm && !instance->CoreLock);
    CHECK(ethDb == TEST_ETHDB && receiveCount == 2 && !instance->Closing);
    ++receiveDone;
}

/* Simulated <= DISPATCH_LEVEL. May enter with the core lock held. */
static LONG NTAPI queryInfo(PVOID context, PXHCI_CM_NET_INFO info)
{
    CHECK(context == &fakeLookup && info->Size == sizeof(*info));
    memset(info->Mac, noMac ? 0 : macByte, sizeof(info->Mac));
    info->Mac[5] = noMac ? 0 : macLastByte;
    info->PeerPrtcstns = 0;
    info->LinkMbps = 10000;
    return XHCI_CM_NET_OK;
}

/* Simulated PASSIVE_LEVEL worker. No core lock held. */
static LONG NTAPI tableOpen(PVOID context, const XHCI_CM_NET_CALLBACKS *cb,
                            PVOID client, const XHCI_CM_NET_CONFIG *cfg)
{
    RDCU_LK *lk = context;

    CHECK(!irql && !instance->CoreLock && cfg->MaxFrame == NET_SMALL_MAX);
    lk->Callbacks = *cb;
    lk->Client = client;
    lk->Opened = 1;
    inCm = 1;
    cb->LinkChange(client, TRUE);
    inCm = 0;
    return XHCI_CM_NET_OK;
}

/* Simulated PASSIVE_LEVEL worker. No core lock held. */
static VOID NTAPI tableClose(PVOID context)
{
    RDCU_LK *lk = context;

    CHECK(!irql && !instance->CoreLock && lk->Opened);
    lk->Opened = 0;
}

/* Simulated DISPATCH_LEVEL. Core lock held. */
static ULONG NTAPI reserve(PVOID context, ULONG count, PVOID *buffers,
                           PXHCI_CM_NET_TOKEN token)
{
    CHECK(context == &fakeLookup && count == 1 && instance->CoreLock);
    if (full) {
        return 0;
    }
    token->Count = count;
    *buffers = txFrame;
    return count;
}

/* Simulated DISPATCH_LEVEL. Core lock held. */
static LONG NTAPI commit(PVOID context, const XHCI_CM_NET_TOKEN *token,
                          ULONG count, const ULONG *length)
{
    CHECK(context == &fakeLookup && token->Count == count && instance->CoreLock);
    CHECK(*length == NET_HDR_LEN + sizeof(ethernet));
    CHECK(!memcmp(txFrame + NET_HDR_LEN, ethernet, sizeof(ethernet)));
    return XHCI_CM_NET_OK;
}

/* Simulated DISPATCH_LEVEL. Core lock held. */
static VOID NTAPI abortTx(PVOID context, const XHCI_CM_NET_TOKEN *token)
{
    CHECK(context == &fakeLookup && token->Count == 1 && instance->CoreLock);
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
RDCU_U32 RdcuNtLookupOpen(RDCU_U32 ordinal, RDCU_U32 seconds, BOOLEAN critical,
                          RDCU_LK **out)
{
    CHECK(!irql && !ordinal && critical && imageReferences == 1);
    lookupSeconds = seconds;
    observe('O');
    if (failLookup) {
        return RDCU_NC_RESOURCES;
    }
    memset(&fakeLookup, 0, sizeof(fakeLookup));
    fakeLookup.Table.Header.Context = &fakeLookup;
    fakeLookup.Table.Open = tableOpen;
    fakeLookup.Table.Close = tableClose;
    fakeLookup.Table.QueryInfo = queryInfo;
    fakeLookup.Table.TxReserve = reserve;
    fakeLookup.Table.TxCommit = commit;
    fakeLookup.Table.TxAbort = abortTx;
    fakeLookup.Critical = critical;
    *out = &fakeLookup;
    return RDCU_NC_OK;
}

/* Simulated <= DISPATCH_LEVEL. No driver lock held. */

/* Simulated <= DISPATCH_LEVEL. The core may hold its own lock. */
RDCU_U32 RdcuLkReady(const RDCU_LK *lk, XHCI_CM_NET_INTERFACE *table)
{
    if (lk->Ready) {
        *table = lk->Table;
    }
    return lk->Ready;
}

/* Simulated <= DISPATCH_LEVEL. The core may hold its own lock. */
RDCU_U32 RdcuLkGone(const RDCU_LK *lk)
{
    if (closeDuringPoll) {
        /* Halt on another CPU sets Closing after the poll's entry check. */
        CHECK(irql == DISPATCH_LEVEL && !instance->CoreLock && !instance->Closing);
        closeDuringPoll = 0;
        NdisAcquireSpinLock(&instance->CoreLock);
        instance->Closing = TRUE;
        NdisReleaseSpinLock(&instance->CoreLock);
    }
    return lk->Gone;
}

/* Simulated DISPATCH_LEVEL. No driver lock held. */
RDCU_U32 RdcuLkServiceOpen(RDCU_LK *lk, const XHCI_CM_NET_CALLBACKS *cb,
                           void *ctx, const XHCI_CM_NET_CONFIG *cfg)
{
    CHECK(irql <= DISPATCH_LEVEL && !instance->CoreLock && !lk->Opened);
    CHECK(cfg->Size == sizeof(*cfg));
    lk->Opening = 1;
    lk->Callbacks = *cb;
    lk->Client = ctx;
    return RDCU_NC_PENDING;
}

/* Simulated <= DISPATCH_LEVEL. No driver lock held. */
RDCU_U32 RdcuLkServiceClose(RDCU_LK *lk)
{
    CHECK(lk->Opened && !lk->Closing && !instance->CoreLock);
    lk->Closing = 1;
    if (instance->Closing) {
        observe('C');
    }
    return RDCU_NC_PENDING;
}

/* Simulated <= DISPATCH_LEVEL. No driver lock held. */
RDCU_U32 RdcuLkServiceDone(RDCU_LK *lk, long *status)
{
    CHECK(!instance->CoreLock);
    if (lk->Opening || (lk->Closing && (neverClose || closePolls-- > 0))) {
        return 0;
    }
    if (lk->Closing) {
        KIRQL old = irql;

        /* The core retries Close while DetachStep reports PENDING. */
        if (closeFailures > 0) {
            --closeFailures;
            lk->Closing = 0;
            *status = XHCI_CM_NET_E_STATE;
            if (instance->Closing) {
                observe('e');
            }
            return 1;
        }
        /* The worker runs at PASSIVE asynchronously to this observation. */
        irql = 0;
        lk->Table.Close(lk);
        irql = old;
        lk->Closing = 0;
        if (instance->Closing) {
            observe('c');
        }
        *status = XHCI_CM_NET_OK;
    } else {
        *status = lk->LastOpen;
    }
    return 1;
}

#if defined(XHCI_FLAVOUR_QEMU)
/* Simulated <= DISPATCH_LEVEL. No lookup lock held. */
long RdcuNtLookupLastOpen(RDCU_LK *lk)
{
    return lk->LastOpen;
}
#endif

/* Simulated DISPATCH_LEVEL. No driver lock held. */
void RdcuNtLookupDetached(RDCU_LK *lk)
{
    CHECK(!lk->Opened && !instance->CoreLock);
    ++detachedCount;
    lk->Gone = 0;
}

/* Simulated PASSIVE_LEVEL. No driver lock held. */
void RdcuNtLookupJoin(RDCU_LK *lk)
{
    CHECK(lk == &fakeLookup && !lk->Opened && !lk->Closing);
    CHECK(!irql && !instance->CoreLock);
    if (lateLink) {
        CHECK(instance->Closing && !instance->LinkUp);
        CHECK(instance->Core->State == NcIdle && !instance->Core->Lookup);
        /* Deliver an up snapshot selected before detach, while Halt still
         * owns both the core and the adapter. */
        irql = DISPATCH_LEVEL;
        instance->Core->Host.LinkStatus(instance, 1);
        irql = 0;
        CHECK(!instance->LinkUp && !instance->CoreLock);
        observe('k');
    }
    observe('X');
}

#include "rdcu_nt_main.c"
#if defined(XHCI_FLAVOUR_QEMU)
static char debugcon[4096];
static unsigned debugconLength;

static int _outp(unsigned short port, int value)
{
    assert(port == 0xE9 && debugconLength < sizeof(debugcon) - 1);
    debugcon[debugconLength++] = (char)value;
    debugcon[debugconLength] = '\0';
    return value;
}
#endif
#include "rdcu_nt_data.c"

/* Host test scheduler enters a serialized NDIS timer at DISPATCH, unlocked. */
static void fire(NDIS_MINIPORT_TIMER *timer)
{
    CHECK(!irql && timer->Armed && !instance->CoreLock);
    irql = DISPATCH_LEVEL;
    timer->Armed = 0;
    timer->Run(NULL, timer->Context, NULL, NULL);
    irql = 0;
}

/* Host test resumes a poll that had passed the Closing check before Halt. */
static void finishPoll(void)
{
    CHECK(!irql && !instance->CoreLock && instance->ActiveTimers == 1);
    irql = DISPATCH_LEVEL;
    CHECK(!RdcuLkGone(instance->Lookup));
    ntLeaveTimer(instance);
    irql = 0;
}

/* Host test scheduler enters the edge DPC at DISPATCH, unlocked. */
static void runKickDpc(void)
{
    PKDPC dpc = &instance->KickDpc;

    CHECK(!irql && dpc->Queued);
    irql = DISPATCH_LEVEL;
    dpc->Queued = 0;
    dpc->Run(dpc, dpc->Context, NULL, NULL);
    irql = 0;
}

/* Host test scheduler runs the edge's DPC then its NDIS data timer. */
static void drain(void)
{
    runKickDpc();
    fire(&instance->DataTimer);
}

/* Host test calls the core's Kick callback at DISPATCH with its lock held. */
static void queueKick(void)
{
    CHECK(!irql);
    irql = DISPATCH_LEVEL;
    NdisAcquireSpinLock(&instance->CoreLock);
    instance->Core->Host.Kick(instance);
    NdisReleaseSpinLock(&instance->CoreLock);
    irql = 0;
}

/* Host test schedules an unlocked PASSIVE worker between DISPATCH polls. */
static void attach(void)
{
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), NET_SMALL_MAX };

    fakeLookup.Ready = 1;
    fire(&instance->PollTimer);
    CHECK(fakeLookup.Opening && !RdcuNcIsAttached(instance->Core));
    fire(&instance->PollTimer);
    CHECK(fakeLookup.Opening && !RdcuNcIsAttached(instance->Core));
    CHECK(fakeLookup.Table.Open(&fakeLookup, &fakeLookup.Callbacks,
                                  fakeLookup.Client, &cfg) == XHCI_CM_NET_OK);
    fakeLookup.Opening = 0;
    fire(&instance->PollTimer);
    drain();
    CHECK(instance->LinkUp && RdcuNcIsAttached(instance->Core));
}

/* Host test enters Send at DISPATCH, unlocked. */
static NDIS_STATUS send(PNDIS_PACKET packet)
{
    NDIS_STATUS status;

    CHECK(!packet->Pending);
    irql = DISPATCH_LEVEL;
    status = registered.SendHandler(instance, packet, 0);
    irql = 0;
    packet->Pending = status == NDIS_STATUS_PENDING;
    return status;
}

/* Host test queries the media OID without the core lock. */
static void checkMedia(ULONG media)
{
    ULONG value, used, needed;

    CHECK(registered.QueryInformationHandler(instance, NC_OID_GEN_MEDIA_CONNECT_STATUS,
                                              &value, sizeof(value), &used, &needed)
           == RDCU_NC_OK && used == sizeof(value) && !needed && value == media);
}

/* Host test delivers the CM link callback at PASSIVE, unlocked. */
static void changeLink(BOOLEAN up)
{
    CHECK(!irql && !instance->CoreLock);
    inCm = 1;
    fakeLookup.Callbacks.LinkChange(fakeLookup.Client, up);
    inCm = 0;
}

/* Host test delivers a CM receive callback at DISPATCH, unlocked. */
static void receiveFrame(void)
{
    CHECK(!irql && !instance->CoreLock);
    irql = DISPATCH_LEVEL;
    inCm = 1;
    fakeLookup.Callbacks.Receive(fakeLookup.Client, txFrame,
                                 NET_HDR_LEN + sizeof(ethernet), 0);
    inCm = 0;
    irql = 0;
}

/* Host test enters CM receive and TxDone callbacks at DISPATCH, unlocked. */
static void checkData(PNDIS_PACKET packet)
{
    struct Packet shortPacket = { NULL, 0 };
    struct Packet blocked = { NULL, 0 };
    RDCU_NC_STATS stats;
    PETH_FILTER invalid[] = { (PETH_FILTER)0x7FFFFFFCUL, (PETH_FILTER)0x80001001UL };
    unsigned i;
    UINT used = 99;
#if defined(XHCI_FLAVOUR_QEMU)
    const char *word;
    const char *marker;
    char line[40];
#endif

    blocked.First = packet->First;
    checkMedia(0);
    CHECK(send(&shortPacket) == NDIS_STATUS_SUCCESS);
    RdcuNcGetStats(instance->Core, &stats);
    CHECK(stats.TxErr == 1 && !stats.TxOk && stats.TxDown == 1);

    CHECK(send(packet) == NDIS_STATUS_PENDING);
    RdcuNcGetStats(instance->Core, &stats);
    CHECK(stats.TxOk == 1 && stats.TxBytesLo == sizeof(ethernet));
#if defined(XHCI_FLAVOUR_QEMU)
    debugconLength = 0;
#endif
    receiveFrame();
    receiveFrame();
    CHECK(!sendDone && !resources && !receiveCount);
    /* The core reports the committed send before the ring reports TxDone. */
    drain();
    CHECK(sendDone == 1 && !packet->Pending && !resources);
    CHECK(receiveCount == 2 && receiveDone == 1 && !instance->ReceiveFrame);
    irql = DISPATCH_LEVEL;
    CHECK(registered.TransferDataHandler(&shortPacket, &used, instance, instance,
                                          0, 1) == NDIS_STATUS_FAILURE && !used);
    irql = 0;

    CHECK(instance->NullTransferBuffer == 2);
    CHECK(receiveErrors == 1 && lastReceiveError == 0x52440002UL);
    for (i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        miniport->EthDB = invalid[i];
        receiveFrame();
        drain();
        CHECK(receiveCount == 2 && receiveDone == 1 && !instance->ReceiveFrame);
        CHECK(instance->BadEthDb == i + 1);
        CHECK(receiveErrors == 1 && lastReceiveError == 0x52440002UL);
    }
    miniport->EthDB = TEST_ETHDB;

    full = 1;
    CHECK(send(&blocked) == NDIS_STATUS_RESOURCES);
    full = 0;
    irql = DISPATCH_LEVEL;
    inCm = 1;
    fakeLookup.Callbacks.TxDone(fakeLookup.Client, 1);
    inCm = 0;
    irql = 0;
    CHECK(!resources);
    drain();
    CHECK(sendDone == 1 && resources == 1);
#if defined(XHCI_FLAVOUR_QEMU)
    sprintf(line, "nt.block %08lx\n", (unsigned long)miniport);
    CHECK((marker = strstr(debugcon, line)) != NULL);
    CHECK(strstr(marker + strlen(line), "nt.block ") == NULL);
    word = debugcon;
    for (i = 0xC0; i <= 0xD8; i += 4) {
        sprintf(line, "nt.block.word %08x ", i);
        word = strstr(word, "nt.block.word ");
        CHECK(word != NULL && strncmp(word, line, strlen(line)) == 0);
        word += strlen(line);
    }
    CHECK(strstr(word, "nt.block.word ") == NULL);
    CHECK(strstr(debugcon, "nt.block.word 000000d8 80001000\n") != NULL);
    CHECK((marker = strstr(debugcon, "nt.ind.pre 80001000\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.td.pre 00000003\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.td.post 00000003\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.td.null 00000006\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.ind.post 80001000\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.ic.pre 80001000\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.ic.post 80001000\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.sc.pre ")) != NULL);
    CHECK((marker = strstr(marker, "nt.sc.post ")) != NULL);
    CHECK((marker = strstr(marker, "nt.ind.skip 80001001\n")) != NULL);
    CHECK((marker = strstr(marker, "nt.sr.pre ")) != NULL);
    CHECK(strstr(marker, "nt.sr.post ") != NULL);
#endif

    CHECK(send(packet) == NDIS_STATUS_PENDING);
    full = 1;
    CHECK(send(&blocked) == NDIS_STATUS_RESOURCES);
    full = 0;
    changeLink(FALSE);
    CHECK(instance->LinkUp);
    checkMedia(1);
    CHECK(send(&blocked) == NDIS_STATUS_SUCCESS);
    drain();
    CHECK(sendDone == 2 && !packet->Pending && resources == 2);
    CHECK(!instance->LinkUp);
    changeLink(TRUE);
    checkMedia(0);
    drain();
    CHECK(instance->LinkUp);
}

/* Host test revokes the table and runs the poll timer until the core has
 * detached, leaving the adapter in the not-attached state. */
static void revoke(void)
{
    unsigned polls;

    drain();
    fakeLookup.Ready = 0;
    fakeLookup.Gone = 1;
    for (polls = 0; polls < 8 && (polls == 0 || instance->Detaching); ++polls) {
        fire(&instance->PollTimer);
    }
    CHECK(!instance->Detaching && !fakeLookup.Opened && !fakeLookup.Gone);
    CHECK(!RdcuNcIsAttached(instance->Core) && !instance->LinkUp);
    if (instance->KickDpc.Queued) {
        runKickDpc();
    }
    if (instance->DataTimer.Armed) {
        fire(&instance->DataTimer);
    }
}

/* Host test reads the station address OIDs and the MAC-derived vendor id. */
static void checkAddress(UCHAR byte)
{
    UCHAR permanent[6], current[6];
    ULONG used, needed, vendor = 0, i;
    ULONG oids[2];

    oids[0] = NC_OID_802_3_PERMANENT_ADDRESS;
    oids[1] = NC_OID_802_3_CURRENT_ADDRESS;
    for (i = 0; i < 2; ++i) {
        used = needed = 99;
        CHECK(registered.QueryInformationHandler(instance, oids[i], permanent, 5,
                                                  &used, &needed)
               == RDCU_NC_BUF_TOO_SHORT && !used && needed == 6);
    }
    used = needed = 99;
    CHECK(registered.QueryInformationHandler(instance, NC_OID_GEN_VENDOR_ID, &vendor, 3,
                                              &used, &needed)
           == RDCU_NC_BUF_TOO_SHORT && !used && needed == 4);
    vendor = 0;

    memset(permanent, 0xEE, sizeof(permanent));
    memset(current, 0xDD, sizeof(current));
    CHECK(registered.QueryInformationHandler(instance, NC_OID_802_3_PERMANENT_ADDRESS,
                                              permanent, sizeof(permanent), &used, &needed)
           == RDCU_NC_OK && used == 6 && !needed);
    CHECK(registered.QueryInformationHandler(instance, NC_OID_802_3_CURRENT_ADDRESS,
                                              current, sizeof(current), &used, &needed)
           == RDCU_NC_OK && used == 6 && !needed);
    CHECK(registered.QueryInformationHandler(instance, NC_OID_GEN_VENDOR_ID,
                                              &vendor, sizeof(vendor), &used, &needed)
           == RDCU_NC_OK && used == sizeof(vendor));
    CHECK(!memcmp(permanent, current, 6));
    for (i = 0; i < 6; ++i) {
        CHECK(permanent[i] == byte);
    }
    CHECK(vendor == (((ULONG)byte << 16) | ((ULONG)byte << 8) | byte));
}

/* Host test enters Initialize at PASSIVE with the worker simulation armed;
 * the status is the handler's. */
static NDIS_STATUS startAdapter(ULONG readyMs, ULONG noMacMs)
{
    NDIS_STATUS openError;
    NDIS_MEDIUM media[] = { 1, NdisMedium802_3 };
    UINT selected = 99;
    NDIS_STATUS status;

    autoWorker = 1;
    readyAfterMs = readyMs;
    noMacUntilMs = noMacMs;
    noMac = noMacMs != 0;
    workerStart = now;
    status = registered.InitializeHandler(&openError, &selected, media, 2,
                                          miniport, &setting);
    autoWorker = 0;
    noMacUntilMs = 0;
    noMac = 0;
    if (status == NDIS_STATUS_SUCCESS) {
        CHECK(selected == 1 && openError == NDIS_STATUS_SUCCESS);
    }
    return status;
}

/* Host test enters Initialize at PASSIVE and exercises unlocked OID handlers. */
static void initialize(ULONG seconds)
{
    ULONG used, needed, value = 128;

    expected = "OAS";
    CHECK(startAdapter(0, 0) == NDIS_STATUS_SUCCESS);
    CHECK(!*expected && lookupSeconds == 0 && fakeLookup.Critical);
    (void)seconds;
    /* Initialize waited for the attach: the address is real at return. */
    CHECK(RdcuNcIsAttached(instance->Core));
    checkAddress(2);
    /* Older cases below start from the not-attached state. */
    revoke();
    fire(&instance->PollTimer);
    CHECK(!instance->LinkUp && !RdcuNcIsAttached(instance->Core));
    checkMedia(1);
    CHECK(registered.QueryInformationHandler(instance, NC_OID_GEN_CURRENT_LOOKAHEAD,
                                              NULL, 0, &used, &needed)
           == RDCU_NC_BUF_TOO_SHORT && !used && needed == sizeof(value));
    CHECK(registered.SetInformationHandler(instance, NC_OID_GEN_CURRENT_LOOKAHEAD,
                                            &value, sizeof(value), &used, &needed)
           == RDCU_NC_OK && used == sizeof(value) && !needed);
    value = 0;
    CHECK(registered.QueryInformationHandler(instance, NC_OID_GEN_CURRENT_LOOKAHEAD,
                                              &value, sizeof(value), &used, &needed)
           == RDCU_NC_OK && used == sizeof(value) && !needed && value == 128);
}

/* Host test: a re-attach that reports another MAC stays detached and the
 * address NDIS was given is kept (the first and last byte differ as told). */
static void checkMismatch(UCHAR first, UCHAR last)
{
    unsigned polls;
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), NET_SMALL_MAX };

    /* The address NDIS was given is kept: a re-attach that reports another
     * MAC stays detached, and the address OIDs do not change. */
    expected = "OAS";
    CHECK(startAdapter(0, 0) == NDIS_STATUS_SUCCESS);
    CHECK(!*expected);
    revoke();
    macByte = first;
    macLastByte = last;
    fakeLookup.Ready = 1;
    fire(&instance->PollTimer);
    CHECK(fakeLookup.Opening);
    CHECK(fakeLookup.Table.Open(&fakeLookup, &fakeLookup.Callbacks, fakeLookup.Client,
                                 &cfg) == XHCI_CM_NET_OK);
    fakeLookup.Opening = 0;
    expected = "m";
    fire(&instance->PollTimer);
    CHECK(!*expected && instance->MacMismatch && instance->Detaching);
    /* Detached in the same tick, not the next. */
    CHECK(fakeLookup.Closing);
    CHECK(instance->Core->Link.Mac[0] == first && instance->Core->Link.Mac[5] == last);
    checkAddress(2);
    for (polls = 0; polls < 6; ++polls) {
        fire(&instance->PollTimer);
    }
    CHECK(!instance->Detaching && !RdcuNcIsAttached(instance->Core));
    fakeLookup.Ready = 1;
    fire(&instance->PollTimer);
    CHECK(!fakeLookup.Opening && !RdcuNcIsAttached(instance->Core));
    checkAddress(2);
    macByte = macLastByte = 0x02;
    if (instance->KickDpc.Queued) {
        runKickDpc();
    }
    expected = "PTsXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected);
}

/* Host test: Initialize waits for the attach, and gives up on schedule. */
static void checkInitializeWait(void)
{
    ULONG start;
    unsigned detached;
    int frees;
    unsigned arms;
    XHCI_CM_NET_CONFIG cfg = { sizeof(cfg), NET_SMALL_MAX };

    /* Kicks during the wait coalesce into one data timer at success. */
    useConfig = 1;
    setting.ParameterData.IntegerData = 20;
    start = now;
    arms = dataArms;
    earlyKicks = 2;
    expected = "OAS";
    CHECK(startAdapter(2500, 0) == NDIS_STATUS_SUCCESS);
    CHECK(!*expected && now - start >= 2500 && now - start < 2600);
    CHECK(RdcuNcIsAttached(instance->Core) && instance->PollTimer.Armed);
    CHECK(!earlyKicks && dataArms == arms + 1 && instance->DataTimer.Armed &&
          instance->DataPending && !instance->KickDeferred && fakeLookup.Critical);
    CHECK(instance->KickDpc.Queued);
    runKickDpc();
    CHECK(dataArms == arms + 1 && instance->DataPending);
    checkAddress(2);
    expected = "PTsCcXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected);

    /* The MAC reads zero for 7 s: the core's 5 s MAC timeout fails the
     * attach, the wait detaches and attaches again. */
    detached = detachedCount;
    start = now;
    expected = "OAS";
    CHECK(startAdapter(0, 7000) == NDIS_STATUS_SUCCESS);
    CHECK(!*expected && now - start >= 7000 && now - start < 7200);
    CHECK(detachedCount == detached + 1 && RdcuNcIsAttached(instance->Core));
    checkAddress(2);
    expected = "PTsCcXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected);

    /* The table goes away just after Open: DetachStep stays PENDING for two
     * polls inside the wait, then the attach is made again. */
    detached = detachedCount;
    start = now;
    expected = "OAS";
    goneAfterOpen = 1;
    CHECK(startAdapter(0, 0) == NDIS_STATUS_SUCCESS);
    CHECK(!*expected && !goneAfterOpen && detachedCount == detached + 1);
    CHECK(now - start >= 40 && RdcuNcIsAttached(instance->Core));
    checkAddress(2);
    expected = "PTsCcXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected);

    checkMismatch(0x02, 0x04);
    checkMismatch(0x06, 0x02);

    /* The interface never appears: the adapter does not start after exactly
     * the configured wait, and everything is released, with no shutdown
     * handler and no timer was armed, so rundown need not wait. The lookup
     * is opened unlimited whatever the setting. */
    setting.ParameterData.IntegerData = 5;
    frees = releaseCount;
    start = now;
    arms = dataArms;
    earlyKicks = 2;
    expected = "OAaPTXDLF";
    CHECK(startAdapter(0xFFFFFFFFUL, 0) == NDIS_STATUS_ADAPTER_NOT_FOUND);
    CHECK(!*expected && now - start == 5000);
    CHECK(releaseCount == frees + 2 && lookupSeconds == 0);
    CHECK(!earlyKicks && dataArms == arms);

    /* 0 means 10 s for this wait. */
    setting.ParameterData.IntegerData = 0;
    start = now;
    expected = "OAaPTXDLF";
    CHECK(startAdapter(0xFFFFFFFFUL, 0) == NDIS_STATUS_ADAPTER_NOT_FOUND);
    CHECK(!*expected && now - start == 10000);

    /* No setting at all: 10 s too. */
    useConfig = 0;
    start = now;
    expected = "OAaPTXDLF";
    CHECK(startAdapter(0xFFFFFFFFUL, 0) == NDIS_STATUS_ADAPTER_NOT_FOUND);
    CHECK(!*expected && now - start == 10000);

    /* The wait is capped at 60 s whatever the setting says. */
    useConfig = 1;
    setting.ParameterData.IntegerData = 3600;
    start = now;
    expected = "OAaPTXDLF";
    CHECK(startAdapter(0xFFFFFFFFUL, 0) == NDIS_STATUS_ADAPTER_NOT_FOUND);
    CHECK(!*expected && now - start == 60000);
    setting.ParameterData.IntegerData = 61;
    start = now;
    expected = "OAaPTXDLF";
    CHECK(startAdapter(0xFFFFFFFFUL, 0) == NDIS_STATUS_ADAPTER_NOT_FOUND);
    CHECK(!*expected && now - start == 60000);
    useConfig = 0;
}

/* Host test advances the real core through its MAC timeout at DISPATCH. */
static void checkAttachTimeout(void)
{
    unsigned detached = detachedCount;

    fakeLookup.Ready = 1;
    noMac = 1;
    fire(&instance->PollTimer);
    CHECK(instance->Core->State == NcMac && !instance->Detaching);
    now += 4990;
    fire(&instance->PollTimer);
    CHECK(instance->Core->State == NcMac && !instance->Detaching);
    now += 10;
    fire(&instance->PollTimer);
    CHECK(instance->Core->State == NcFailed && instance->Detaching);
    CHECK(detachedCount == detached && !fakeLookup.Opening && !fakeLookup.Opened);

    fakeLookup.Ready = 0;
    fire(&instance->PollTimer);
    CHECK(instance->Core->State == NcIdle && !instance->Core->Lookup);
    CHECK(!instance->Detaching && detachedCount == detached + 1);
    noMac = 0;
}

/* PASSIVE_LEVEL. Only the wait-setting read may open NDIS configuration. */
static void checkInitRecord(NDIS_STATUS status, ULONG exit, ULONG start,
                            ULONG wait, ULONG table, ULONG mac, ULONG open)
{
    unsigned expectedOpens = exit >= 3 ? 1 : 0;
    unsigned expectedReads = useConfig ? expectedOpens : 0;

#if defined(XHCI_FLAVOUR_QEMU)
    static ULONG count;
#endif

    CHECK(configOpens == expectedOpens);
    CHECK(configReads == expectedReads && configCloses == expectedReads);
    CHECK(configWrites == 0);
    configOpens = configReads = configCloses = 0;

#if defined(XHCI_FLAVOUR_QEMU)
    CHECK(initEnterCount == ++count && serviceValues[8] == count);
    CHECK(serviceWrites == sizeof(serviceValues) / sizeof(serviceValues[0]));
    CHECK(serviceValues[0] == status && serviceValues[1] == exit);
    CHECK(serviceValues[2] == start && serviceValues[3] == now);
    CHECK(serviceValues[4] == wait && serviceValues[5] == table && serviceValues[6] == mac);
    CHECK(serviceValues[7] == open);
#else
    (void)status;
    (void)start;
    (void)wait;
    (void)table;
    (void)mac;
    (void)open;
    CHECK(serviceWrites == 0 && initEnterCount == 0);
#endif
    serviceWrites = 0;
}

/* PASSIVE_LEVEL. Both builds exercise the same Initialize exits. */
static void checkInitRecords(void)
{
    NDIS_STATUS error, status;
    UINT selected;
    NDIS_MEDIUM media = NdisMedium802_3;
    ULONG start = now;

    captureInit = 1;
    useConfig = 1;
    setting.ParameterData.IntegerData = 3601;
    expected = "";
    status = registered.InitializeHandler(&error, &selected, &media, 0,
                                          miniport, &setting);
    CHECK(status == NDIS_STATUS_UNSUPPORTED_MEDIA && !*expected);
    checkInitRecord(status, 1, start, 10, 0, 0, 0);

    failAllocAfter = 1;
    status = registered.InitializeHandler(&error, &selected, &media, 1,
                                          miniport, &setting);
    CHECK(status == NDIS_STATUS_RESOURCES && !*expected);
    checkInitRecord(status, 2, start, 10, 0, 0, 0);

    failAllocAfter = 2;
    expected = "LF";
    status = registered.InitializeHandler(&error, &selected, &media, 1,
                                          miniport, &setting);
    CHECK(status == RDCU_NC_FAILURE && !*expected);
    checkInitRecord(status, 3, start, 60, 0, 0, 0);

    useConfig = 0;
    failPin = 1;
    expected = "DLF";
    status = registered.InitializeHandler(&error, &selected, &media, 1,
                                          miniport, &setting);
    CHECK(status == NDIS_STATUS_RESOURCES && !*expected && !imageReferences);
    checkInitRecord(status, 3, start, 10, 0, 0, 0);
    failPin = 0;
    useConfig = 1;

    failLookup = 1;
    expected = "ODLF";
    status = registered.InitializeHandler(&error, &selected, &media, 1,
                                          miniport, &setting);
    CHECK(status == NDIS_STATUS_RESOURCES && !*expected);
    checkInitRecord(status, 3, start, 60, 0, 0, 0);
    failLookup = 0;

    setting.ParameterData.IntegerData = 1;
    openResult = XHCI_CM_NET_E_BUSY;
    expected = "OAaPTXDLF";
    status = startAdapter(20, 50);
    CHECK(status == NDIS_STATUS_ADAPTER_NOT_FOUND && !*expected);
    checkInitRecord(status, 4, start, 1, 20, 50, (ULONG)openResult);
    openResult = XHCI_CM_NET_OK;

    start = now;
    setting.ParameterData.IntegerData = 0;
    expected = "OAS";
    status = startAdapter(30, 70);
    CHECK(status == NDIS_STATUS_SUCCESS && !*expected);
    checkInitRecord(status, 5, start, 10, 30, 70, 0);
    expected = "PTsCcXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected);
    useConfig = 0;
    captureInit = 0;
}

/* PASSIVE_LEVEL. Check the markers across the wrapper and register outcomes. */
static void checkDriverEntry(PDRIVER_OBJECT driver)
{
    wrapperFails = 1;
    regStatus = NDIS_STATUS_PENDING;
    CHECK(DriverEntry(driver, NULL) == (NTSTATUS)NDIS_STATUS_FAILURE);
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK(entryCount == 1 && wrapperNull == 1 && regStatus == NDIS_STATUS_PENDING);
    CHECK(serviceCreates == 1 && serviceKeyPresent);
#endif

    wrapperFails = 0;
    registerStatus = NDIS_STATUS_RESOURCES;
    expected = "U";
    CHECK(DriverEntry(driver, NULL) == (NTSTATUS)NDIS_STATUS_RESOURCES && !*expected);
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK(entryCount == 2 && wrapperNull == 0 && regStatus == NDIS_STATUS_RESOURCES);
#endif

    registerStatus = NDIS_STATUS_SUCCESS;
    CHECK(DriverEntry(driver, NULL) == (NTSTATUS)NDIS_STATUS_SUCCESS);
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK(entryCount == 3 && wrapperNull == 0 && regStatus == NDIS_STATUS_SUCCESS);
    CHECK(serviceCreates == 1 && serviceWrites == 0 && initEnterCount == 0);
#else
    CHECK(entryCount == 0 && wrapperNull == 0 && regStatus == NDIS_STATUS_PENDING);
    CHECK(serviceCreates == 0 && !serviceKeyPresent);
#endif
}

int main(void)
{
    struct Driver driver = { 0 };
    struct Buffer last = { NULL, ethernet + 17, sizeof(ethernet) - 17 };
    struct Buffer empty = { NULL, NULL, 0 };
    struct Buffer first = { NULL, ethernet, 17 };
    struct Packet packet = { NULL, 0 };
    NDIS_STATUS openError;
    NDIS_MEDIUM media = NdisMedium802_3;
    UINT selected, i;
    ULONG start;
    int frees;
#if defined(XHCI_FLAVOUR_QEMU)
    UCHAR *pages;
#if defined(_WIN32)
    unsigned long oldProtection;

    pages = VirtualAlloc(NULL, 2 * TEST_PAGE_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    CHECK(pages != NULL);
    CHECK(VirtualProtect(pages + TEST_PAGE_SIZE, TEST_PAGE_SIZE, PAGE_NOACCESS, &oldProtection));
#else
    pages = mmap(NULL, 2 * TEST_PAGE_SIZE, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(pages != MAP_FAILED);
    CHECK(mprotect(pages + TEST_PAGE_SIZE, TEST_PAGE_SIZE, PROT_NONE) == 0);
#endif
    /* Any read at DCh crosses into the inaccessible page. */
    miniport = (FAKE_MINIPORT_BLOCK *)(pages + TEST_PAGE_SIZE - 0xDC);
#endif

    empty.Next = &last;
    first.Next = &empty;
    packet.First = &first;
    for (i = 0; i < sizeof(ethernet); ++i) {
        ethernet[i] = (UCHAR)i;
    }
    CHECK(sizeof(registered) == 0x3C);
    CHECK(sizeof(*miniport) == 0xDC && offsetof(FAKE_MINIPORT_BLOCK, EthDB) == 0xD8);
    CHECK(RDCU_NT_BLOCK_ETHDB == 0xD8);
    {
        RDCU_NT simulated;
        simulated.Adapter = TEST_ETHDB;
        CHECK(!ntValidEthDb(&simulated, TEST_ETHDB));
    }
    miniport->EthDB = TEST_ETHDB;
    loadedDriver = &driver;
    checkDriverEntry(&driver);
    CHECK(!imageReferences);
    CHECK(registered.MajorNdisVersion == 3 && registered.MinorNdisVersion == 0);
    CHECK(registered.CheckForHangHandler && registered.ReconfigureHandler);
    irql = DISPATCH_LEVEL;
    CHECK(!registered.CheckForHangHandler(NULL));
    irql = 0;
    openError = NDIS_STATUS_FAILURE;
    CHECK(registered.ReconfigureHandler(&openError, NULL, &setting) ==
           NDIS_STATUS_NOT_SUPPORTED && openError == NDIS_STATUS_SUCCESS);
    CHECK(!registered.ISRHandler &&
           !registered.DisableInterruptHandler && !registered.EnableInterruptHandler &&
           !registered.HandleInterruptHandler);

    checkInitRecords();
    checkInitializeWait();
    initialize(30);
    CHECK(send(&packet) == NDIS_STATUS_SUCCESS);
    checkAttachTimeout();
    attach();
    checkData(&packet);
    CHECK(send(&packet) == NDIS_STATUS_PENDING);
    fakeLookup.Ready = 0;
    fakeLookup.Gone = 1;
    fire(&instance->PollTimer);
    /* The poll must drain the committed send while Close is pending. */
    CHECK(instance->Detaching && fakeLookup.Closing);
    CHECK(sendDone == 3 && !packet.Pending);
    CHECK(send(&packet) == NDIS_STATUS_SUCCESS);
    drain();
    CHECK(sendDone == 3);
    CHECK(!instance->LinkUp && !RdcuNcIsAttached(instance->Core));
    closeFailures = 1;
    fire(&instance->PollTimer);
    CHECK(instance->Detaching && fakeLookup.Opened && fakeLookup.Gone);
    fire(&instance->PollTimer);
    CHECK(instance->Detaching && fakeLookup.Closing);
    fire(&instance->PollTimer);
    CHECK(!instance->Detaching && !fakeLookup.Opened && !fakeLookup.Gone);
    attach();

    CHECK(send(&packet) == NDIS_STATUS_PENDING);
    if (!instance->KickDpc.Queued) {
        queueKick();
    }
    runKickDpc();
    CHECK(instance->PollTimer.Armed && instance->DataTimer.Armed);
    closePolls = 3;
    closeFailures = 1;
    cancelRace = 1;
    runCancelledTimers = 110;
    lateLink = 1;
    start = now;
    expected = "PTsCdeCckXDLF";
    registered.HaltHandler(instance);
    lateLink = 0;
    cancelRace = 0;
    CHECK(!runCancelledTimers && !*expected && sendDone == 4 && !packet.Pending && now - start == 1160);

    useConfig = 1;
    setting.ParameterData.IntegerData = 0;
    initialize(0);
    attach();
    miniport->EthDB = NULL;
    receiveFrame();
    receiveFrame();
    drain();
    CHECK(!instance->BadEthDb && !instance->ReceiveErrorLogged && receiveErrors == 1);
    miniport->EthDB = (PETH_FILTER)0x7FFFFFFCUL;
    receiveFrame();
    drain();
    CHECK(instance->BadEthDb == 1 && receiveErrors == 2 && lastReceiveError == 0x52440001UL);
    receiveFrame();
    drain();
    CHECK(instance->BadEthDb == 2 && receiveErrors == 2 && lastReceiveError == 0x52440001UL);
    miniport->EthDB = TEST_ETHDB;
    CHECK(send(&packet) == NDIS_STATUS_PENDING);
    neverClose = 1;
    frees = releaseCount;
    start = now;
    slowCloseAt = now + RDCU_NT_HALT_MS + 30;
    expected = "PTsCd!cXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected && !neverClose && releaseCount == frees + 2 && now == slowCloseAt);
    CHECK(sendDone == 5 && !packet.Pending);
    slowCloseAt = 0;

    initialize(0);
    attach();
    irql = DISPATCH_LEVEL;
    instance->PollTimer.Armed = 0;
    CHECK(ntEnterTimer(instance, &instance->PollPending));
    irql = 0;
    finishPollAfter = 105;
    start = now;
    expected = "PTsCcXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected && !finishPollAfter && now - start >= 1050);

    setting.ParameterData.IntegerData = 3601;
    initialize(3600);
    queueKick();
    runKickDpc();
    queueKick();
    CHECK(instance->DataTimer.Armed && instance->PollTimer.Armed);
    CHECK(instance->KickQueued && instance->KickDpc.Queued);
    waitForKick = 1;
    start = now;
    expected = "PTsQXDLF";
    registered.HaltHandler(instance);
    waitForKick = 0;
    CHECK(!*expected && now - start == 10);

    initialize(3600);
    closeDuringPoll = 1;
    fire(&instance->PollTimer);
    CHECK(!closeDuringPoll && instance->Closing && !instance->PollTimer.Armed);
    queueKick();
    CHECK(!instance->KickQueued && !instance->KickDpc.Queued);
    expected = "PTsXDLF";
    registered.HaltHandler(instance);
    CHECK(!*expected);

    initialize(3600);
    queueKick();
    haltOnDpcUnlock = 1;
    expected = "PTsXDLF";
    runKickDpc();
    CHECK(!haltOnDpcUnlock && !*expected && imageReferences == 1);

    failLookup = 1;
    expected = "ODLF";
    CHECK(registered.InitializeHandler(&openError, &selected, &media, 1,
                                         miniport, &setting) == NDIS_STATUS_RESOURCES);
    CHECK(!*expected);
#if defined(XHCI_FLAVOUR_QEMU)
#if defined(_WIN32)
    CHECK(VirtualFree(pages, 0, MEM_RELEASE));
#else
    CHECK(munmap(pages, 2 * TEST_PAGE_SIZE) == 0);
#endif
#endif
    printf("test_rdcu_nt_edge: %u checks, 0 failures\n", checks);
    return 0;
}
