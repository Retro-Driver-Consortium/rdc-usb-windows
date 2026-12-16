/*
 * Test the production CM DMA close paths with fake WDM DMA_OPERATIONS.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include "rdcu_cm_dmap.h"

#define NULL_PTR ((void *)0)
typedef void VOID;
typedef void *PVOID;
typedef unsigned char BOOLEAN;
typedef unsigned char UCHAR, *PUCHAR;
typedef unsigned short USHORT;
typedef unsigned long ULONG;
typedef ULONG *PULONG;
typedef size_t ULONG_PTR;
typedef long NTSTATUS;
#define TRUE 1
#define FALSE 0
#define STATUS_SUCCESS 0
#define STATUS_INSUFFICIENT_RESOURCES -1
#define STATUS_DEVICE_BUSY -2
#define STATUS_DEVICE_REMOVED -3
#define STATUS_UNSUCCESSFUL -4
#define STATUS_NOT_SUPPORTED -5
#define STATUS_PENDING 1
#define STATUS_DEVICE_CONFIGURATION_ERROR -6
#define NT_SUCCESS(status) ((status) >= 0)
#define UNREFERENCED_PARAMETER(value) (void)(value)
#define CM_PCI_COMMAND 4
#define CM_LIVE_REVOKED 1
#define CM_STAGE_STOPPED 0
#define CM_STAGE_ACTIVE 1
#define CM_STAGE_FAILED 2
#define CM_RIRQ_DOWN_STOP 1
#define PowerDeviceD0 1
#define CM_WORK_STOP 1
#define XHCI_LOG_REASON_STOP 1
#define PCI_WHICHSPACE_CONFIG 0
#define NotificationEvent 0
#define IRP_MJ_PNP 27
#define IRP_MN_START_DEVICE 0
#define IRP_MN_QUERY_DEVICE_RELATIONS 1
#define IRP_MN_QUERY_STOP_DEVICE 2
#define IRP_MN_QUERY_REMOVE_DEVICE 3
#define IRP_MN_CANCEL_STOP_DEVICE 4
#define IRP_MN_CANCEL_REMOVE_DEVICE 5
#define IRP_MN_STOP_DEVICE 6
#define IRP_MN_SURPRISE_REMOVAL 7
#define IRP_MN_REMOVE_DEVICE 8
#define IRP_MN_READ_CONFIG 9
#define IRP_MN_WRITE_CONFIG 10
#define BusRelations 1
#define RDCU_COEX_KIND(coex) (coex)
#define RDCU_COEX_KIND_UNSURE 0
#define TEST_IDS 0x15768086UL
#define TEST_COMMAND 0x0407UL
#define DEVICE_DESCRIPTION_VERSION 1
#define PCIBus 5
#define PAGE_SIZE 4096
#define TBT_RING_DMA_BYTES 4096
#define TBT_RING_DMA_ALIGN 16
#define CM_NETR_MIN_FRAMES 2
#define CM_NETR_MAX_FRAMES 4
#define CM_VAL_NET_RX_FRAMES 0
#define CM_VAL_NET_TX_FRAMES 1
#define BLOCK_COUNT (2 * CM_NETR_MAX_FRAMES + 3)
#define CM_NETR_BUFFER_BYTES 4096
#define TBT_DESC_BYTES 16

typedef struct { ULONG LowPart; long HighPart; } PHYSICAL_ADDRESS;
typedef struct {
    ULONG Version, Master, ScatterGather, Dma32BitAddresses, InterfaceType, MaximumLength;
} DEVICE_DESCRIPTION;
typedef struct _ADAPTER ADAPTER;
typedef struct {
    PVOID (*AllocateCommonBuffer)(ADAPTER *, ULONG, PHYSICAL_ADDRESS *, BOOLEAN);
    VOID (*FreeCommonBuffer)(ADAPTER *, ULONG, PHYSICAL_ADDRESS, PVOID, BOOLEAN);
    VOID (*PutDmaAdapter)(ADAPTER *);
} DMA_OPERATIONS;
struct _ADAPTER { DMA_OPERATIONS *DmaOperations; };
typedef struct {
    PVOID RxDescVa, TxDescVa, RxBufVa[CM_NETR_MAX_FRAMES], TxBufVa[CM_NETR_MAX_FRAMES];
    ULONG RxDescPa, TxDescPa, RxBufPa[CM_NETR_MAX_FRAMES], TxBufPa[CM_NETR_MAX_FRAMES];
    ULONG RxFrames, TxFrames, Ring, RingsOn, MemOn, MemMayRun, MemKept;
    int Lock;
    ULONG Applied, AppliedStns;
    struct { ULONG MemKept; } Counters;
} CM_NET, *PCM_NET;
typedef struct { ULONG StackSize; } DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef struct { PDEVICE_OBJECT Pdo, Self, Lower; } CM_COMMON;
typedef struct {
    UCHAR MajorFunction, MinorFunction;
    union {
        struct { ULONG WhichSpace, Offset, Length; PVOID Buffer; } ReadWriteConfig;
        struct { ULONG Type; } QueryDeviceRelations;
    } Parameters;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
typedef struct {
    IO_STACK_LOCATION Stack;
    struct { NTSTATUS Status; ULONG Information; } IoStatus;
} IRP, *PIRP;
typedef int KEVENT;
typedef int KIRQL;
typedef void *PDRIVER_OBJECT;
#ifndef CM_DMA_BASELINE
typedef struct { struct { PVOID Ring; } Icm; } CM_NHI_STORAGE;
static CM_NHI_STORAGE big;
#endif
typedef struct {
    CM_COMMON Common;
    struct {
        ULONG Revoked, State;
        struct { ULONG RefusedWrites, RefusedReads; } Counters;
    } Live;
    struct { ULONG ProofRead, Removal; } Rirq;
    ULONG LiveIds, SystemPower, PowerOnNt, Started, Stage, ThreadRunning;
    ULONG OscNetOwed, PnpStopPending, Stops;
    ULONG DevicePower, ReenumOn, U4On, BusMasterSetHere, BarLength;
    PVOID BarVa;
#ifdef CM_DMA_BASELINE
    struct { PVOID Ring; } Icm;
#else
    CM_NHI_STORAGE *Big;
#endif
    struct { ULONG Running, DmaMayRun; } Ring;
    struct { ULONG BuffersKept, ConfigFailures; } Counters;
    ADAPTER *Dma;
    ULONG DmaBytes;
    PVOID CommonVa;
    PHYSICAL_ADDRESS CommonPa;
    struct { ULONG Value[2]; } Values;
    CM_NET Net;
} CM_NHI, *PCM_NHI;

typedef struct {
    unsigned char Memory[PAGE_SIZE + TBT_RING_DMA_ALIGN];
    PVOID Va;
    PHYSICAL_ADDRESS Pa;
    ULONG Bytes;
    BOOLEAN Cache;
} BLOCK;
static BLOCK blocks[BLOCK_COUNT];
static ULONG getCount, allocs, frees, putCount, checks, failures, rundownCount;
static int failAt, highAt, failGet;
static ADAPTER adapter;
static DEVICE_OBJECT pdo, lower, self;
#ifndef CM_DMA_BASELINE
static IRP configIrp;
#endif
typedef enum {
    CONFIG_OK, CONFIG_GATED, CONFIG_STUCK, CONFIG_READ_FAIL,
    CONFIG_WRITE_FAIL, CONFIG_SHORT_READ, CONFIG_NO_ID, CONFIG_LOST_AT_COMMAND
} CONFIG_RESPONSE;

static ULONG cfgCount, cfgExpected, bmeUnconfirmed, bmeEmitted, deletes, unloads;
static ULONG bufferKeptNotes, busMasterCalls;
static BOOLEAN busMasterEnable;
static ULONG configGateRefusals, configIrpAllocations;
typedef enum {
    REMOVE_POWER_DRAIN, REMOVE_PDO_DRAIN, REMOVE_FREE, REMOVE_PUT
} REMOVE_CALL;
static REMOVE_CALL removeCalls[BLOCK_COUNT + 3];
static ULONG removeCallCount;
static BOOLEAN stopNotePending;
static CONFIG_RESPONSE configResponse;
static ULONG configIds, configCommand;
static BOOLEAN poweredDrained, pdoDrained;
static BOOLEAN removalWaiting;
static BOOLEAN CmOldNt;

static void expect(int passed, const char *description)
{
    ++checks;
    if (!passed) {
        ++failures;
        printf("FAIL %s\n", description);
    }
}

static void logRemoveCall(REMOVE_CALL call)
{
    if (removeCallCount < sizeof(removeCalls) / sizeof(removeCalls[0])) {
        removeCalls[removeCallCount++] = call;
    } else {
        expect(0, "terminal call log overflow");
    }
}

static void checkRemoveOrder(ULONG freeCount, ULONG adapterPuts)
{
    ULONG i;

    expect(removeCallCount == 2 + freeCount + adapterPuts &&
           removeCalls[0] == REMOVE_POWER_DRAIN && removeCalls[1] == REMOVE_PDO_DRAIN,
           "terminal call log starts with power and PDO drains");
    for (i = 0; i < freeCount; ++i) {
        expect(2 + i < removeCallCount && removeCalls[2 + i] == REMOVE_FREE,
               "terminal Free follows both drains");
    }
    if (adapterPuts) {
        expect(2 + freeCount < removeCallCount &&
               removeCalls[2 + freeCount] == REMOVE_PUT,
               "terminal Put follows both drains and every Free");
    }
}

static PVOID allocate(ADAPTER *owner, ULONG bytes, PHYSICAL_ADDRESS *pa, BOOLEAN cache)
{
    BLOCK *block;

    expect(owner == &adapter && cache && bytes == PAGE_SIZE, "allocation adapter, size and cache");
    ++allocs;
    if ((int)allocs == failAt) {
        return NULL_PTR;
    }
    if (allocs > BLOCK_COUNT) {
        expect(0, "too many allocation attempts");
        return NULL_PTR;
    }
    block = &blocks[allocs - 1];
    block->Va = (PVOID)(((ULONG_PTR)block->Memory + 15) & ~(ULONG_PTR)15);
    block->Pa.LowPart = allocs * PAGE_SIZE;
    block->Pa.HighPart = (int)allocs == highAt;
    block->Bytes = bytes;
    block->Cache = cache;
    *pa = block->Pa;
    return block->Va;
}

static VOID freeBuffer(ADAPTER *owner, ULONG bytes, PHYSICAL_ADDRESS pa, PVOID va, BOOLEAN cache)
{
    ULONG i;
    BLOCK *block;

    if (removalWaiting) {
        logRemoveCall(REMOVE_FREE);
        expect(cfgCount == cfgExpected, "final config attempt precedes every retained Free");
        if (configResponse == CONFIG_GATED) {
            expect(configGateRefusals == 1, "gate refusal precedes every retained Free");
        }
    }
    for (i = 0; i < BLOCK_COUNT; ++i) {
        block = &blocks[i];
        if (block->Va == va && va != NULL_PTR) {
            expect(owner == &adapter && bytes == block->Bytes && cache == block->Cache &&
                   pa.LowPart == block->Pa.LowPart && pa.HighPart == block->Pa.HighPart,
                   "free matches the acquired allocation tuple");
            block->Va = NULL_PTR;
            ++frees;
            return;
        }
    }
    expect(0, "free names an outstanding allocation");
}

static VOID put(ADAPTER *owner)
{
    ULONG i;

    if (removalWaiting) {
        logRemoveCall(REMOVE_PUT);
    }
    expect(owner == &adapter, "Put uses the acquired adapter");
    for (i = 0; i < BLOCK_COUNT; ++i) {
        if (blocks[i].Va != NULL_PTR) {
            expect(0, "Put follows every Free");
            break;
        }
    }
    expect(putCount < getCount, "Put is once per successful Get");
    ++putCount;
}

static DMA_OPERATIONS ops = { allocate, freeBuffer, put };

static ADAPTER *IoGetDmaAdapter(PVOID device, DEVICE_DESCRIPTION *desc, PULONG registers)
{
    expect(device == &pdo && desc->Master && desc->MaximumLength == PAGE_SIZE && *registers == 0,
           "Get receives the expected PDO and DMA description");
    if (failGet) {
        return NULL_PTR;
    }
    ++getCount;
    adapter.DmaOperations = &ops;
    return &adapter;
}

static void CmLogNote(PCM_NHI nhi, const char *name, ULONG value)
{
    (void)nhi;
    if (strcmp(name, "cm.dma.remove-bme-unconfirmed") == 0 && value == 1) {
        ++bmeUnconfirmed;
    } else if (strcmp(name, "cm.buffer-kept") == 0) {
        expect(value == 1, "retained ring note carries value one");
        ++bufferKeptNotes;
    } else if (strcmp(name, "cm.stop") == 0) {
        stopNotePending = TRUE;
    }
}

static void CmZero(void *memory, size_t bytes) { memset(memory, 0, bytes); }
static BOOLEAN CmNhiHwAccess(PCM_NHI nhi) { (void)nhi; return FALSE; }
#ifndef CM_DMA_BASELINE
static void KeAcquireSpinLock(int *lock, KIRQL *irql)
{
    expect(!*lock, "acquire the network lock to record completed teardown");
    *irql = 0;
    *lock = 1;
}

static void KeReleaseSpinLock(int *lock, KIRQL irql)
{
    expect(*lock && !irql, "release the network lock after recording teardown");
    *lock = 0;
}
#endif

static void cmNetRundown(PCM_NHI nhi, BOOLEAN lost)
{
    expect(lost, "surprise rundown sees access already revoked");
    ++rundownCount;
    nhi->Net.RingsOn = 0;
}

#ifndef CM_DMA_BASELINE
static BOOLEAN CmPowerSleeping(PCM_NHI nhi) { (void)nhi; return (BOOLEAN)(configResponse == CONFIG_GATED); }
static BOOLEAN CmPowerShutdownConfig(ULONG system, ULONG nt)
{
    (void)system;
    (void)nt;
    if (configResponse == CONFIG_GATED) {
        ++configGateRefusals;
        return FALSE;
    }
    return TRUE;
}

#define IoAllocateIrp(size, quota) (++configIrpAllocations, &configIrp)
#define IoGetNextIrpStackLocation(irp) (&(irp)->Stack)
#define IoFreeIrp(irp) (void)(irp)
#define KeInitializeEvent(event, type, state) (void)(event)
#define CM_SET_COMPLETION_ALWAYS(irp, routine, event) (void)(event)
#define CmWaitEvent(event, time) (void)(event)
#endif

static NTSTATUS IoCallDriver(PDEVICE_OBJECT device, PIRP irp)
{
    PIO_STACK_LOCATION stack = &irp->Stack;
    PUCHAR data;
    ULONG value, i;

    if (device == &lower) {
        if (stack->MinorFunction == IRP_MN_REMOVE_DEVICE) {
            expect(putCount == getCount, "adapter released before forwarding REMOVE");
        }
        return irp->IoStatus.Status;
    }
    expect(device == &pdo && stack->MajorFunction == IRP_MJ_PNP,
           "retirement uses the original PDO");
    expect(removalWaiting && !stopNotePending && poweredDrained && pdoDrained && putCount == 0,
           "configuration retirement follows rundown and precedes Put");
    expect(stack->Parameters.ReadWriteConfig.WhichSpace == PCI_WHICHSPACE_CONFIG,
           "retirement uses PCI configuration space");
    ++cfgCount;
    if (cfgCount == 1 && configResponse == CONFIG_READ_FAIL) {
        irp->IoStatus.Information = 0;
        return irp->IoStatus.Status = STATUS_DEVICE_REMOVED;
    }
    data = (PUCHAR)stack->Parameters.ReadWriteConfig.Buffer;
    if (stack->MinorFunction == IRP_MN_READ_CONFIG) {
        expect(stack->Parameters.ReadWriteConfig.Length == 4, "retirement read is one DW");
        if (cfgCount == 1) {
            expect(stack->Parameters.ReadWriteConfig.Offset == 0, "identity is read first");
            value = configIds;
        } else {
            expect((cfgCount == 2 || cfgCount == 4) &&
                   stack->Parameters.ReadWriteConfig.Offset == CM_PCI_COMMAND,
                   "Command read precedes the write and follows it");
            value = configResponse == CONFIG_LOST_AT_COMMAND ? 0xFFFFFFFFUL : configCommand;
        }
        for (i = 0; i < 4; ++i) {
            data[i] = (UCHAR)(value >> (i * 8));
        }
    } else {
        expect(cfgCount == 3 && stack->MinorFunction == IRP_MN_WRITE_CONFIG &&
               stack->Parameters.ReadWriteConfig.Offset == CM_PCI_COMMAND &&
               stack->Parameters.ReadWriteConfig.Length == 2,
               "retirement writes only the Command word after identity and Command reads");
        value = data[0] | ((ULONG)data[1] << 8);
        expect(value == (TEST_COMMAND & ~4UL), "Command write clears only BME");
        if (configResponse == CONFIG_WRITE_FAIL) {
            irp->IoStatus.Information = 0;
            return irp->IoStatus.Status = STATUS_UNSUCCESSFUL;
        }
        if (configResponse != CONFIG_STUCK) {
            configCommand = value;
        }
    }
    irp->IoStatus.Information =
        configResponse == CONFIG_SHORT_READ ? 2 : stack->Parameters.ReadWriteConfig.Length;
    return irp->IoStatus.Status = STATUS_SUCCESS;
}

static void CmThrRunPnp(PCM_NHI nhi, ULONG work);
#define CmQueryStopping(nhi) (void)(nhi)
#define CmQueryClose(nhi) (void)(nhi)
#define CmQueryForgetTables(nhi) (void)(nhi)
#define CmThrStop(nhi) (nhi)->ThreadRunning = 0
#define CmRirqDown(nhi, reason) (void)(nhi)
#define cmU4Contained(nhi) ((nhi)->Live.Revoked != 0)
#define CmNhiU4ContainEx(nhi, reconcile) (void)(nhi)
#define CmHpStop(nhi) (void)(nhi)
#define CmNetMboxStop(nhi) (void)(nhi)
#define CmNetOrdinalRelease(nhi) (void)(nhi)
#define CmReenumStop(nhi) (void)(nhi)
#define CmNhiUnbind(nhi) (void)(nhi)
#define CmNhiDrainActions(nhi) (void)(nhi)
#define TbtIcmUnbind(icm) (void)(icm)
#define cmLogTable(nhi) (void)(nhi)
#define cmLogCounters(nhi) (void)(nhi)
#define CmRirqLogCounters(nhi) (void)(nhi)
#define CmNetLogCounters(nhi) (void)(nhi)
#define CmLiveEpisode(live) 0UL
#define CmNhiPlatformRelease(nhi, mayClear) (void)(nhi)
#define MmUnmapIoSpace(va, length) (void)(va)
#define CmLiveDisarm(live) (void)(live)
#define IoGetCurrentIrpStackLocation(irp) (&(irp)->Stack)
#define IoSkipCurrentIrpStackLocation(irp) (void)(irp)
#define CmForwardSync(common, irp) STATUS_SUCCESS
#define cmStartDoneSet(nhi, done) (void)(nhi)
#define RdcuCoexLook(kind, sts) (*(sts) = STATUS_SUCCESS, 0UL)
#define RdcuCoexTakes(coex) ((coex) != 0)
#define CmWpuDomStart(nhi) (void)(nhi)
#define CmWpuDomStop(nhi) (void)(nhi)
#define CmWpuDomCancel(nhi) (void)(nhi)
#define CmWpuCount(nhi, enable) (void)(nhi)
#define CmNetStarted(nhi) (void)(nhi)
#define CmNetBusRelations(nhi, irp) STATUS_NOT_SUPPORTED
#define CmNhiRevoke(nhi) ((nhi)->Live.Revoked = (nhi)->Live.State = CM_LIVE_REVOKED)
#define CmNetGone(nhi) (void)(nhi)
#define cmU4CarryDrop(nhi) (void)(nhi)
#define CmStatusClose(nhi) (void)(nhi)
#define CmDetachOnce(common, pnp) (void)(common)
#define CmNvlinkUnload() (void)0
#define CmRirqNtEnd() (void)0

static void CmNhiSetBusMaster(PCM_NHI nhi, BOOLEAN enable)
{
    (void)nhi;
    busMasterEnable = enable;
    ++busMasterCalls;
    expect(busMasterEnable == FALSE, "teardown BME helper requests disable");
}

static void CmNetRemove(PCM_NHI nhi)
{
    expect(!nhi->Net.MemOn, "terminal close sees stopped network memory");
    logRemoveCall(REMOVE_PDO_DRAIN);
    pdoDrained = TRUE;
}

static void CmPowerDrain(PCM_NHI nhi)
{
    expect(!nhi->ThreadRunning, "worker joined before power rundown");
    logRemoveCall(REMOVE_POWER_DRAIN);
    poweredDrained = TRUE;
}

static NTSTATUS cmNhiStart(PCM_NHI nhi, PIRP irp)
{
    (void)irp;
    expect(0, "retained DMA must block START before NHI initialization");
    nhi->DmaBytes = 0;
    return STATUS_SUCCESS;
}

static NTSTATUS CmCompleteIrp(PIRP irp, NTSTATUS status, ULONG info)
{
    irp->IoStatus.Information = info;
    return irp->IoStatus.Status = status;
}

static void CmLogEmit(PCM_NHI nhi, ULONG reason)
{
    (void)nhi;
    /* A direct REMOVE can first emit the ordinary stop log. */
    if (stopNotePending) {
        stopNotePending = FALSE;
    } else {
        expect(removalWaiting && poweredDrained && pdoDrained,
               "terminal emit follows rundown");
        expect(reason == XHCI_LOG_REASON_STOP && putCount == getCount,
               "unconfirmed isolation emitted after reclamation");
        ++bmeEmitted;
    }
}

#ifndef CM_DMA_BASELINE
static ULONG bigFrees;

static void CmFree(PVOID address)
{
    expect(address == &big && ++bigFrees == 1, "one free of the NHI storage");
    expect(poweredDrained && pdoDrained && putCount == getCount,
           "NHI storage survives power, PDO and DMA rundown");
}
#endif

static void IoDeleteDevice(PDEVICE_OBJECT device)
{
    expect(device == &self && putCount == getCount,
           "no outstanding adapter at device deletion");
    expect(bmeEmitted == bmeUnconfirmed, "isolation note emitted before deletion");
#ifndef CM_DMA_BASELINE
    expect(bigFrees == 1, "NHI storage freed before device deletion");
#endif
    ++deletes;
}

static void CmCfgwkDrain(void)
{
    expect(deletes == 1 && putCount == getCount,
           "last NHI relinquished DMA before DriverUnload");
    ++unloads;
}

#include "test_cm_dma_close.inc"

static void CmThrRunPnp(PCM_NHI nhi, ULONG work)
{
    expect(work == CM_WORK_STOP && nhi->PnpStopPending, "NHI requested stop rundown");
    CmNhiStopWork(nhi);
}

static NTSTATUS pnp(PCM_NHI nhi, UCHAR minor)
{
    IRP irp;

    memset(&irp, 0, sizeof(irp));
    irp.Stack.MinorFunction = minor;
    return CmNhiPnp(nhi, &irp);
}

static void setup(PCM_NHI nhi)
{
    memset(nhi, 0, sizeof(*nhi));
#ifndef CM_DMA_BASELINE
    memset(&big, 0, sizeof(big));
    nhi->Big = &big;
    bigFrees = 0;
#endif
    memset(blocks, 0, sizeof(blocks));
    nhi->Common.Pdo = &pdo;
    nhi->Common.Lower = &lower;
    nhi->Common.Self = &self;
    nhi->LiveIds = TEST_IDS;
    nhi->Values.Value[CM_VAL_NET_RX_FRAMES] = CM_NETR_MIN_FRAMES;
    nhi->Values.Value[CM_VAL_NET_TX_FRAMES] = CM_NETR_MIN_FRAMES;
    getCount = allocs = frees = putCount = rundownCount = 0;
    failAt = highAt = failGet = 0;
    cfgCount = cfgExpected = bmeUnconfirmed = bmeEmitted = deletes = unloads = 0;
    bufferKeptNotes = busMasterCalls = removeCallCount = 0;
    configGateRefusals = configIrpAllocations = 0;
    busMasterEnable = FALSE;
    stopNotePending = FALSE;
    configResponse = CONFIG_OK;
    configIds = TEST_IDS;
    configCommand = TEST_COMMAND;
    poweredDrained = pdoDrained = removalWaiting = FALSE;
}

static void setupClearsRemovalState(void)
{
    CM_NHI nhi;

    removalWaiting = TRUE;
    configCommand = TEST_COMMAND & ~4UL;
    setup(&nhi);
    expect(!removalWaiting, "setup clears a stale removal flag");
    expect(configCommand == TEST_COMMAND, "setup restores the initial PCI Command word");
}

static void counts(ULONG gets, ULONG attempts, ULONG freed, ULONG puts,
                   const char *label)
{
    expect(getCount == gets && allocs == attempts && frees == freed &&
           putCount == puts, label);
}

static void allocationFailures(void)
{
    CM_NHI nhi;

    setup(&nhi);
    failGet = 1;
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_INSUFFICIENT_RESOURCES, "Get failure");
    CmDmaClose(&nhi, FALSE);
    counts(0, 0, 0, 0, "failed Get owns nothing");

    setup(&nhi);
    failAt = 1;
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_INSUFFICIENT_RESOURCES, "ring allocation failure");
    CmDmaClose(&nhi, FALSE);
    counts(1, 1, 0, 1, "failed ring allocation puts its adapter");

    setup(&nhi);
    highAt = 1;
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_INSUFFICIENT_RESOURCES, "high address rejected");
    CmDmaClose(&nhi, FALSE);
    counts(1, 1, 1, 1, "rejected ring allocation freed before Put");

    setup(&nhi);
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_SUCCESS, "partial network: acquired adapter");
    failAt = 5;
    expect(!cmNetMemAlloc(&nhi), "partial network: allocation fails midway");
    counts(1, 5, 3, 0, "partial network: only its successful allocations are freed");
    CmNetStopWork(&nhi);
    CmDmaClose(&nhi, FALSE);
    CmDmaClose(&nhi, FALSE);
    counts(1, 5, 4, 1, "partial network: close frees the ring and puts once");
}

static void orderly(void)
{
    CM_NHI nhi;

    setup(&nhi);
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_SUCCESS, "orderly: acquired adapter");
    expect(cmNetMemAlloc(&nhi), "orderly: allocated network buffers");
    nhi.Stage = CM_STAGE_ACTIVE;
    nhi.DevicePower = PowerDeviceD0;
    nhi.U4On = 1;
    nhi.Net.Applied = nhi.Net.AppliedStns = 1;
    CmNhiStopWork(&nhi);
#ifndef CM_DMA_BASELINE
    expect(!nhi.Net.Applied && !nhi.Net.AppliedStns,
           "completed teardown clears the engine's applied network request");
#endif
    expect(busMasterCalls == 1, "orderly active stop uses the BME helper");
    CmDmaClose(&nhi, FALSE);
    counts(1, 7, 7, 1, "orderly: all buffers released and one Put");
    expect(!nhi.Dma && !nhi.CommonVa && !nhi.Net.MemOn, "orderly: ownership cleared");
    expect(!nhi.Counters.BuffersKept && !bufferKeptNotes, "orderly stop reports no retained ring");
}

static void removeAfterOrderlyStop(void)
{
    CM_NHI nhi;

    setup(&nhi);
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_SUCCESS,
           "STOP then REMOVE: acquired adapter");
    expect(cmNetMemAlloc(&nhi), "STOP then REMOVE: allocated network buffers");
    nhi.Started = nhi.ThreadRunning = 1;
    expect(pnp(&nhi, IRP_MN_STOP_DEVICE) == STATUS_SUCCESS,
           "STOP then REMOVE: stop succeeds");
    counts(1, 7, 7, 1, "STOP then REMOVE: stop returned the adapter");
    expect(!nhi.Dma && !nhi.Net.MemOn && !nhi.Net.MemKept && !nhi.ThreadRunning,
           "STOP then REMOVE: stop cleared DMA ownership");
    /* The fake PDO still has the matching identity and BME set. */
    removalWaiting = TRUE;
    expect(pnp(&nhi, IRP_MN_REMOVE_DEVICE) == STATUS_SUCCESS,
           "STOP then REMOVE: final REMOVE succeeds");
    checkRemoveOrder(0, 0);
    counts(1, 7, 7, 1, "STOP then REMOVE: final REMOVE has no DMA to return");
    expect(cfgCount == 0 && busMasterCalls == 0 && configCommand == TEST_COMMAND &&
           !bmeUnconfirmed && !bmeEmitted,
           "STOP then REMOVE: no BME retirement without retained DMA");
    expect(deletes == 1 && nhi.Stops == 1, "STOP then REMOVE: one stop and one delete");
}

static void removeRetained(ULONG ids, ULONG command, CONFIG_RESPONSE response,
                           ULONG accesses, BOOLEAN ringMayRun,
                           BOOLEAN priorSurprise, BOOLEAN lastDevice)
{
    CM_NHI nhi;
    CM_NET saved;
    PVOID common;
    ULONG releasedBeforeRemove, terminalCalls, stopCount, rundowns, keptNotes;
    ULONG terminalEmits, unconfirmedNotes;

    setup(&nhi);
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_SUCCESS, "retained DMA: acquired adapter");
    expect(cmNetMemAlloc(&nhi), "retained DMA: acquired network common buffers");
    common = nhi.CommonVa;
    nhi.Ring.Running = ringMayRun && response == CONFIG_STUCK;
    nhi.Ring.DmaMayRun = ringMayRun && response != CONFIG_STUCK;
    nhi.Started = nhi.ThreadRunning = 1;
    nhi.Net.RingsOn = nhi.Net.MemMayRun = 1;
    nhi.Net.Applied = nhi.Net.AppliedStns = 1;
    if (priorSurprise) {
        /* Exercise the active D0 branch with ordinary access revoked. */
        nhi.Stage = CM_STAGE_ACTIVE;
        nhi.DevicePower = PowerDeviceD0;
        nhi.U4On = 1;
    }
    saved = nhi.Net;
    releasedBeforeRemove = !ringMayRun;
    expect(pnp(&nhi, (UCHAR)(priorSurprise ? IRP_MN_SURPRISE_REMOVAL : IRP_MN_STOP_DEVICE)) ==
           STATUS_SUCCESS, "pre-REMOVE stop succeeds");
    CmDmaClose(&nhi, FALSE);
#ifndef CM_DMA_BASELINE
    expect(nhi.Net.Applied && nhi.Net.AppliedStns,
           "an unconfirmed network stop leaves the applied request outstanding");
#endif
    counts(1, 7, releasedBeforeRemove, 0, "stop retains DMA until final REMOVE");
    expect((nhi.Live.Revoked != 0) == priorSurprise && !nhi.ThreadRunning &&
           rundownCount == 1 && nhi.Net.Counters.MemKept == 1,
           "one rundown before final REMOVE");
    expect(cfgCount == 0 && busMasterCalls == 0,
           "retained STOP paths make no pre-REMOVE BME attempt");
    expect(nhi.Counters.BuffersKept == (ULONG)ringMayRun &&
           bufferKeptNotes == (ULONG)ringMayRun, "stop reports the retained ring once");
    expect(nhi.Dma == &adapter && nhi.CommonVa == (ringMayRun ? common : NULL_PTR) &&
           !nhi.Net.MemOn && nhi.Net.MemKept &&
           nhi.Net.RxDescVa == saved.RxDescVa && nhi.Net.TxDescVa == saved.TxDescVa &&
           nhi.Net.RxBufVa[0] == saved.RxBufVa[0] && nhi.Net.TxBufVa[0] == saved.TxBufVa[0],
           "original adapter and live tuples retained");
    expect(pnp(&nhi, IRP_MN_START_DEVICE) == STATUS_DEVICE_BUSY &&
           nhi.DmaBytes == TBT_RING_DMA_BYTES, "NHI START blocked before reinitialization");
    expect(CmDmaOpen(&nhi, 2 * TBT_RING_DMA_BYTES) == STATUS_DEVICE_BUSY &&
           nhi.DmaBytes == TBT_RING_DMA_BYTES, "second DMA open preserves the length");
    expect(!cmNetMemAlloc(&nhi), "retained network memory blocks allocation");
#ifndef CM_DMA_BASELINE
    if (priorSurprise) {
        expect(!CmCfgBusMasterRetire(&nhi, FALSE) && cfgCount == 0,
               "ordinary BME retirement remains refused after revocation");
    }
#endif

    configIds = ids;
    configCommand = command;
    configResponse = response;
    if (response == CONFIG_NO_ID) {
        nhi.LiveIds = 0;
    }
    cfgExpected = accesses;
    removalWaiting = TRUE;
    expect(pnp(&nhi, IRP_MN_REMOVE_DEVICE) == STATUS_SUCCESS, "final REMOVE succeeds");
    checkRemoveOrder(7 - releasedBeforeRemove, 1);
    counts(1, 7, 7, 1, "final REMOVE frees every tuple and puts once");
    expect(!nhi.Dma && !nhi.CommonVa && !nhi.Net.MemKept && !nhi.Net.MemMayRun,
           "final REMOVE cleared all ownership");
    expect(cfgCount == accesses, "final REMOVE made the expected configuration accesses");
    if (response == CONFIG_GATED) {
        expect(configGateRefusals == 1, "retained REMOVE reaches the shutdown config gate once");
        expect(configIrpAllocations == 0 && cfgCount == 0,
               "gated retained REMOVE neither allocates nor sends a config IRP");
    }
    expect(configCommand == (accesses == 4 && response == CONFIG_OK ?
                             command & ~4UL : command),
           "BME result matches the hardware response");
    expect(bmeUnconfirmed == (ULONG)(response != CONFIG_OK || ids != TEST_IDS) &&
           bmeEmitted == bmeUnconfirmed,
           "unconfirmed isolation recorded and emitted when applicable");
    expect(deletes == 1, "final REMOVE deletes the NHI once");
    expect(rundownCount == 1 && nhi.Stops == 1 && bufferKeptNotes == (ULONG)ringMayRun,
           "final REMOVE does not repeat stop, rundown or the buffer note");
    if (lastDevice) {
        cmUnload(NULL_PTR);
        expect(unloads == 1, "unload follows last NHI removal");
    } else {
        /* The REMOVE dispatch deleted the FDO. Replay only terminal DMA
         * close on the saved fixture state, with no second PnP IRP. */
        terminalCalls = removeCallCount;
        stopCount = nhi.Stops;
        rundowns = rundownCount;
        keptNotes = bufferKeptNotes;
        terminalEmits = bmeEmitted;
        unconfirmedNotes = bmeUnconfirmed;
        CmDmaClose(&nhi, TRUE);
        counts(1, 7, 7, 1, "repeat terminal close cannot Free or Put again");
        expect(cfgCount == accesses && busMasterCalls == 0,
               "repeat terminal close skips config access");
        expect(deletes == 1 && removeCallCount == terminalCalls &&
               rundownCount == rundowns && nhi.Stops == stopCount &&
               bmeEmitted == terminalEmits && bmeUnconfirmed == unconfirmedNotes &&
               bufferKeptNotes == keptNotes,
               "repeat terminal close leaves retirement side effects unchanged");
    }
}

static void removeDirect(void)
{
    CM_NHI nhi;

    setup(&nhi);
    expect(CmDmaOpen(&nhi, TBT_RING_DMA_BYTES) == STATUS_SUCCESS,
           "direct REMOVE: acquired adapter");
    expect(cmNetMemAlloc(&nhi) && nhi.Net.MemOn && !nhi.Net.MemKept,
           "direct REMOVE starts with network memory in use");
    nhi.Started = nhi.ThreadRunning = 1;
    nhi.Net.RingsOn = nhi.Net.MemMayRun = 1;
    nhi.Ring.DmaMayRun = 1;
    cfgExpected = 4;
    removalWaiting = TRUE;
    expect(pnp(&nhi, IRP_MN_REMOVE_DEVICE) == STATUS_SUCCESS, "direct REMOVE succeeds");
    checkRemoveOrder(7, 1);
    counts(1, 7, 7, 1, "direct REMOVE frees every tuple before Put");
    expect(nhi.Stops == 1 && !nhi.ThreadRunning && rundownCount == 1 &&
           nhi.Counters.BuffersKept == 1 && bufferKeptNotes == 1 &&
           nhi.Net.Counters.MemKept == 1, "direct REMOVE runs stop and records retention once");
    expect(!nhi.Dma && !nhi.CommonVa && !nhi.Net.MemOn && !nhi.Net.MemMayRun &&
           !nhi.Net.MemKept && !nhi.Net.RxDescVa && !nhi.Net.TxDescVa,
           "direct REMOVE clears ring and network ownership");
    expect(cfgCount == cfgExpected && !(configCommand & 4UL) &&
           !bmeUnconfirmed && !bmeEmitted, "direct REMOVE confirms the BME clear");
    cmUnload(NULL_PTR);
    expect(unloads == 1 && deletes == 1, "unload after direct REMOVE owns no DMA");
}

int main(void)
{
    setupClearsRemovalState();
    orderly();
    allocationFailures();
    removeAfterOrderlyStop();
    removeDirect();
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_OK, 4, TRUE, TRUE, FALSE);
    removeRetained(0xFFFFFFFFUL, TEST_COMMAND, CONFIG_OK, 1, TRUE, TRUE, TRUE);
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_STUCK, 4, TRUE, TRUE, FALSE);
    /* Refuse the identity read before allocating a config IRP, with all
     * seven DMA tuples and the adapter still owned at final REMOVE. */
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_GATED, 0, TRUE, TRUE, FALSE);
    removeRetained(TEST_IDS ^ 1UL, TEST_COMMAND, CONFIG_OK, 1, FALSE, TRUE, FALSE);
    removeRetained(TEST_IDS, TEST_COMMAND & ~4UL, CONFIG_OK, 2, TRUE, TRUE, FALSE);
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_READ_FAIL, 1, TRUE, TRUE, FALSE);
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_WRITE_FAIL, 3, TRUE, TRUE, FALSE);
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_SHORT_READ, 1, TRUE, TRUE, FALSE);
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_NO_ID, 1, TRUE, TRUE, FALSE);
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_LOST_AT_COMMAND, 2, TRUE, TRUE, FALSE);
    removeRetained(TEST_IDS, TEST_COMMAND, CONFIG_OK, 4, FALSE, FALSE, FALSE);
    printf("%lu checks, %lu failures\n", checks, failures);
    return failures != 0;
}
