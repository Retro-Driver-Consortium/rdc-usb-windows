/*
 * xHCI host start and resume with synthetic Windows and PCI operations.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "rdcuhost.h"
#define RDCU_SFR_BUILDER
#include "rdcu_sfr.h"
#include "rdcu_tr_lgx.h"

typedef unsigned long ULONG;
typedef unsigned short USHORT;
typedef unsigned char UCHAR;
typedef void VOID;
typedef void *PVOID;
typedef UCHAR *PUCHAR;
typedef ULONG *PULONG;
typedef long NTSTATUS;
typedef NTSTATUS *PNTSTATUS;
typedef unsigned char KIRQL;
enum { PowerDeviceD0 = 1, PowerDeviceD3 = 4 };
enum { DevicePowerState = 1, PowerSystemWorking = 1, PowerSystemShutdown = 6 };
typedef struct { ULONG DeviceState; } POWER_STATE;
typedef struct {
    struct { struct { POWER_STATE State; } Power; } Parameters;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
typedef struct {
    struct { NTSTATUS Status; } IoStatus;
    IO_STACK_LOCATION Stack;
} IRP, *PIRP;
typedef struct {
    ULONG LowPart;
    long HighPart;
} PHYSICAL_ADDRESS;

#define STATUS_SUCCESS 0L
#define STATUS_ALREADY_COMPLETE 0x000000FFL
#define STATUS_UNSUCCESSFUL (-1L)
#define STATUS_DEVICE_CONFIGURATION_ERROR (-2L)
#define STATUS_INSUFFICIENT_RESOURCES (-3L)
#define STATUS_NOT_FOUND (-4L)
#define NT_SUCCESS(s) ((s) >= 0)
#define FALSE 0
#define NTAPI
#define RtlCopyMemory memcpy
#define MmNonCached 0
#ifndef _M_IX86
#define _M_IX86 1
#endif
#define XHCI_POLL_MODE_AUTO 0
#define XHCI_POLL_MODE_MSG4 4
#define XHCI_POLL_DELIVERY_NONE 0
#define XHCI_POLL_DELIVERY_LINE 1
#define XHCI_POLL_DELIVERY_POLL 2
#define XHCI_POLL_DELIVERY_MESSAGE 3
#define XHCI_POLL_DELIVERY_MSI 4
#define XHCI_POLL_DELIVERY_MSIX 5
#define XHCI_PIRQ_DELIVERY_POLL 4
#define XHCI_POLL_R_AUTO_LINE_NOT_CONNECTED 10
#define XHCI_POLL_R_MSG4_REFUSED 20
#define HCD_MSG4_ST_READY 0
#define HCD_CONNECT_MESSAGE_BASED 1
#define HCD_MSI_LIFE_CONNECT 0
#define HCD_MSG4_LOST_BRAKED 1
#define HCD_MSG4_LOST_REARM 2
#define XHCI_PCI_COMMAND 4
#define XHCI_PCI_COMMAND_MSE 2
#define XHCI_PCI_COMMAND_BME 4
#define XHCI_PCI_COMMAND_INTX_DISABLE 0x400
#define XHCI_EXTENSION_SIGNATURE 0x10
#define XHCI_EXTENSION_TRAILING 0x20
#define XHCI_INIT_STEP_EVENT_RING 16
#define XHCI_INIT_STEP_RUN 18
#define XHCI_INIT_STEP_ROOT_HUB 20
#define XHCI_INIT_STEP_NOOP 21
#define XHCI_INIT_STEP_FAIL_INJECT 250
#define XHCI_INIT_NO_RMW_OPERAND 64
#define XHCI_RING_BAD_PARAM 1
#define XHCI_RH_BAD_PARAM 1
#define XHCI_CMD_RING_FULL 4
#define XHCI_INIT_WAIT_USBCMD 0
#define XHCI_INIT_WAIT_USBSTS 1
#define XHCI_INIT_WAIT_CONDITION 2
#define XHCI_INIT_WAIT_HCH_CLEAR 2
#define XHCI_INIT_VALID_STEP_WORD(i) (0x0100UL << (i))
#define XHCI_INIT_VALID_WAITED_US 0x1000UL
#define XHCI_USBSTS_HCH 0x00000001UL
#define XHCI_USBSTS_HSE 0x00000004UL
#define XHCI_USBSTS_HCE 0x00001000UL
#define XHCI_LOG_REASON_FAILURE 1
#define XHCI_LOG_REASON_PERIODIC 2
#define MP_STATUS_SUCCESS 0

typedef struct {
    ULONG Step, Valid, WaitedUs, StepWord[4];
} XHCI_INIT_EVIDENCE;

typedef struct {
    ULONG EventDelivery, Signature, TrailingSignature;
    ULONG InitStep, InitStatus;
    XHCI_INIT_EVIDENCE InitEvidence;
    struct { ULONG Unreadable; } Tol;
} XHCI_EXTENSION, *PXHCI_EXTENSION;
typedef struct {
    XHCI_EXTENSION Hc;
    struct { ULONG IntrDelivery, IntrReason, IntxDisableCleared; } Counters;
    ULONG ResumePhase, MarkGen, ShutLatched, CommonBufferPinned;
} CORE;
typedef struct {
    ULONG Bdf;
    UCHAR Header[0x1B];
} HCD_BME_HOP;
typedef enum {
    HcdBmeRefuse,
    HcdBmeRepair,
    HcdBmeRepairOrContinue
} HCD_BME_MODE;
typedef struct {
    CORE *Core;
    RDCU_CTL *Ctl;
    struct { ULONG EffectiveMode; } PollInput;
    PVOID Interrupt, MsgConnectEx, MsgDisconnectEx, BarVa;
    PHYSICAL_ADDRESS BarRaw, BarTranslated;
    ULONG BarLength, HaveMemory, HaveInterrupt, IntVector, IntIrql, IntMode, IntShared;
    ULONG IntAffinity, IntDelivery, PollDelivery, PollReason, MsgVersion, MsgConnected;
    ULONG QemuLineConnFail, QemuMsgFail, QemuBmeTrace;
    ULONG MsgCapability, SfrStep, SfrDetail, SfrDetail2, RegMachineWon;
    ULONG ControllerStarted, SuspendHaltProven, RestoreBme;
    ULONG ResumeFailures, SuspendedInD0, D0Refusals, WakesWithoutPower;
    ULONG PowerDirectWant, PowerWorkKind, QemuPowerDeferred;
    PIRP PowerWorkIrp;
    struct { ULONG DevicePower, SystemPower; PVOID Self; } Common;
    NTSTATUS MsgConnectStatus, CtlStepStatus, LineConnectStatus, ConfigLastStatus;
    ULONG ConfigLastInformation, HandBackOwed;
    const char *BmeNote;
    ULONG BmeNoteValue, BmeFence, BmeFenceValid, BmeSet[8], BmeSetCount, BmeFailed;
    ULONG BmeBlocked;
    HCD_BME_HOP BmeRoute[16];
    ULONG BmeHopCount;
} HCD_CONTROLLER, *PHCD_CONTROLLER;

enum {
    BRIDGE_STABLE, BRIDGE_GONE, BRIDGE_BUS_CHANGED, BRIDGE_NO_MEMORY,
    BRIDGE_STUCK, BRIDGE_UNREADABLE, BRIDGE_GONE_AFTER_WRITE,
    BRIDGE_REVISION_CHANGED, BRIDGE_CLASS_CHANGED, BRIDGE_HEADER_CHANGED,
    BRIDGE_ID_CHANGED, BRIDGE_ALREADY_SET, BRIDGE_BUS_CHANGED_AFTER_WRITE,
    BRIDGE_NO_BME
};
typedef struct {
    ULONG Bdf;
    UCHAR Config[28];
    unsigned Change;
} BRIDGE;
typedef struct {
    ULONG Port, Width, Value, Write, Interrupts, Address;
    USHORT EndpointCommand;
} PORT_ACCESS;
static struct {
    BRIDGE Bridges[17];
    unsigned BridgeCount;
    PORT_ACCESS Access[768];
    unsigned AccessCount, Sections, BridgeWrites, StatusWrites, BadRestore;
    unsigned NoMechanism, Selections, RefuseSelection, BusWrites;
    unsigned CpuLookupMissing, CpuLookups, CommandReads;
    unsigned CommandReadFails, CommandReadOnes, CommandWriteFails, CommandStuck;
    unsigned ChangeOnFence, CommandAccessCount;
    char CommandAccess[3];
    ULONG Cf8, Flags, Processors, SavedFlags;
    USHORT Command;
} pci;
#define INITIAL_CF8 0x80221810UL
#define INTERRUPT_FLAG 0x200UL
static ULONG hostFamily, known, endpoint, mapFails, mapCalls, resumes, routes;
static ULONG writes, connects, fallbackNotes, commandNotes, mapNotes, bridgeNotes;
static ULONG caps, irqMode, commandValid, failureFlushes, flushedBridgeNotes;
static ULONG flushedCommandNotes, flushedMapNotes, mapLow, mapHigh;
static ULONG blockedStartNotes, blockedStartValue;
static ULONG flushedBlockedStart, flushedBlockedValue, flushedFailed, flushedFailedValue;
static ULONG logSwitchReads, flushedSwitchReads, failureFlushCalls;
static const struct contractFailure {
    const char *Name;
    RDCU_STATUS Result;
    ULONG Step, Status, Valid, Word[4], WaitedUs;
    int Early, BridgeRecord;
} *contractFailure;
static const char *unknownKey = "", *flushedUnknown = "";
static ULONG beforeResetWrites, bmeWrites, preStartCommand, foundNote, foundValue;
static ULONG hookNote, hookValue, hookReads, hookTrace, resetComplete, qemuClearBme;
static ULONG completions, powerReports, reportedPower, keepWaits;
static NTSTATUS completedStatus;
static ULONG resumeContained, resumeCommand, resumeBridgeWrites;
static ULONG fenceNotes, fenceValue, setNotes, setValues[8], failedNotes, failedValue;

static NTSTATUS HcdCtlQemuReadMachineDword(const wchar_t *name, PULONG value)
{
    if (wcscmp(name, L"RdcUsbQemuClearBme") != 0) return STATUS_NOT_FOUND;
    hookReads++;
    *value = qemuClearBme;
    return STATUS_SUCCESS;
}

#define XHCI_DBG_VALUE(key, value) ((void)0)
static CORE core;
static int checks, failures;
static ULONG releasedWithHandBack;
static unsigned releaseCalls;

#define CHECK(label, condition) do { \
    ++checks; \
    if (!(condition)) { ++failures; printf("FAIL %s (line %d)\n", (label), __LINE__); } \
} while (0)

static ULONG RdcuPlatIsVmm(void) { return hostFamily == 0; }
static ULONG RdcuPlatIsNt(void) { return hostFamily != 0; }
static ULONG HcdPoolLegacyNt(void) { return hostFamily == 1; }
static ULONG IoIsWdmVersionAvailable(int major, int minor)
{
    (void)major; (void)minor;
    return hostFamily == 3;
}

static ULONG HcdCtlMsg4Location(PHCD_CONTROLLER hc, PULONG bdf, PULONG matches)
{
    (void)hc; *bdf = endpoint << 8; *matches = known;
    return known;
}

static BRIDGE *findBridge(ULONG bdf)
{
    unsigned i;

    for (i = 0; i < pci.BridgeCount; ++i) {
        if (pci.Bridges[i].Bdf == bdf) return &pci.Bridges[i];
    }
    return NULL;
}

static ULONG hcdHeldRead(PVOID context, ULONG bus, ULONG device, ULONG function,
                         PUCHAR buffer, ULONG length)
{
    BRIDGE *bridge = findBridge((bus << 8) | (device << 3) | function);

    (void)context;
    if (bridge == NULL || bridge->Config[0] == 0xFF) return 0;
    if (length > sizeof(bridge->Config)) length = sizeof(bridge->Config);
    memcpy(buffer, bridge->Config, length);
    return length;
}

static ULONG queryActiveProcessors(void) { return pci.Processors; }

typedef ULONG (*QUERY_PROCESSORS)(void);

static QUERY_PROCESSORS HcdMsgNtFindRoutine(PHCD_CONTROLLER hc, const wchar_t *name)
{
    (void)hc;
    pci.CpuLookups++;
    if (wcscmp(name, L"KeQueryActiveProcessors") != 0 || pci.CpuLookupMissing) {
        return NULL;
    }
    return &queryActiveProcessors;
}

static void portAccess(ULONG port, ULONG width, ULONG value, ULONG write)
{
    PORT_ACCESS *access = &pci.Access[pci.AccessCount++];

    access->Port = port;
    access->Width = width;
    access->Value = value;
    access->Write = write;
    access->Interrupts = pci.Flags & INTERRUPT_FLAG;
    access->Address = pci.Cf8;
    access->EndpointCommand = pci.Command;
}

static ULONG hcdPciMask(void)
{
    pci.SavedFlags = pci.Flags;
    pci.Sections++;
    pci.Flags &= ~INTERRUPT_FLAG;
    return pci.SavedFlags;
}

static void hcdPciUnmask(ULONG flags)
{
    if (pci.Cf8 != INITIAL_CF8 || flags != pci.SavedFlags) pci.BadRestore++;
    pci.Flags = flags;
}

static ULONG hcdPciIn32(USHORT port)
{
    BRIDGE *bridge;
    ULONG off;
    ULONG value = 0xFFFFFFFFUL;

    if (port == 0xCF8) {
        value = pci.Cf8;
    } else if (port == 0xCFC && (pci.Cf8 & 0x80000000UL) != 0) {
        bridge = findBridge((pci.Cf8 >> 8) & 0xFFFF);
        off = pci.Cf8 & 0xFC;
        if (bridge != NULL && off + 4 <= sizeof(bridge->Config)) {
            /* Apply a hardware change only once the direct port reads begin. */
            switch (bridge->Change) {
            case BRIDGE_GONE: bridge->Config[0] = 0xFF; break;
            case BRIDGE_BUS_CHANGED: bridge->Config[0x19]++; break;
            case BRIDGE_NO_MEMORY: bridge->Config[4] &= (UCHAR)~2; break;
            case BRIDGE_REVISION_CHANGED: bridge->Config[8]++; break;
            case BRIDGE_CLASS_CHANGED: bridge->Config[9]++; break;
            case BRIDGE_HEADER_CHANGED: bridge->Config[0x0E] ^= 0x80; break;
            case BRIDGE_ID_CHANGED: bridge->Config[2]++; break;
            case BRIDGE_ALREADY_SET: bridge->Config[4] |= 4; break;
            default: break;
            }
            if (bridge->Change != BRIDGE_STUCK && bridge->Change != BRIDGE_UNREADABLE &&
                bridge->Change != BRIDGE_GONE_AFTER_WRITE &&
                bridge->Change != BRIDGE_BUS_CHANGED_AFTER_WRITE) {
                bridge->Change = BRIDGE_STABLE;
            }
            if (bridge->Config[0] != 0xFF &&
                (off != 4 || bridge->Change != BRIDGE_UNREADABLE)) {
                const UCHAR *data = &bridge->Config[off];

                value = (ULONG)data[0] | ((ULONG)data[1] << 8) |
                        ((ULONG)data[2] << 16) | ((ULONG)data[3] << 24);
            }
        }
    }
    portAccess(port, 32, value, 0);
    return value;
}

static void bridgeWrite(ULONG port, ULONG value, ULONG width)
{
    BRIDGE *bridge = findBridge((pci.Cf8 >> 8) & 0xFFFF);

    ULONG offset = (pci.Cf8 & 0xFC) + (port - 0xCFC);
    ULONG bytes = width / 8;
    ULONG i;

    if ((pci.Cf8 & 0x80000000UL) == 0) return;
    if (offset >= 0x18 && offset < 0x1B) pci.BusWrites++;
    if (offset == 4) pci.BridgeWrites++;
    if (offset == 6 || (offset == 4 && width == 32)) pci.StatusWrites++;
    if (bridge == NULL || offset + bytes > sizeof(bridge->Config) ||
        bridge->Change == BRIDGE_STUCK) return;
    if (offset == 4) {
        if (bridge->Change == BRIDGE_GONE_AFTER_WRITE) {
            bridge->Config[0] = 0xFF;
            return;
        }
        if (bridge->Change == BRIDGE_BUS_CHANGED_AFTER_WRITE) bridge->Config[0x19]++;
    }
    /* Configuration data reaches the dword the chipset actually retained. */
    for (i = 0; i < bytes; ++i) {
        if (offset + i == 6 || offset + i == 7) {
            bridge->Config[offset + i] &= (UCHAR)~value;
        } else {
            bridge->Config[offset + i] = (UCHAR)value;
        }
        value >>= 8;
    }
}

static void hcdPciOut32(USHORT port, ULONG value)
{
    portAccess(port, 32, value, 1);
    if (port == 0xCF8) {
        if (value != INITIAL_CF8) pci.Selections++;
        if (!pci.NoMechanism &&
            (value == INITIAL_CF8 || pci.Selections != pci.RefuseSelection)) {
            pci.Cf8 = value;
        }
    } else {
        bridgeWrite(port, value, 32);
    }
}

static void hcdPciOut16(USHORT port, USHORT value)
{
    portAccess(port, 16, value, 1);
    bridgeWrite(port, value, 16);
}

static void addBridge(ULONG bdf, UCHAR secondary, UCHAR subordinate, USHORT cmd)
{
    BRIDGE *bridge = &pci.Bridges[pci.BridgeCount++];

    memset(bridge, 0, sizeof(*bridge));
    bridge->Bdf = bdf;
    bridge->Config[0] = 0x34;
    bridge->Config[1] = 0x12;
    bridge->Config[2] = 0x78;
    bridge->Config[3] = 0x56;
    bridge->Config[4] = (UCHAR)cmd;
    bridge->Config[5] = (UCHAR)(cmd >> 8);
    bridge->Config[6] = 0xA0;
    bridge->Config[7] = 0xF9;
    bridge->Config[10] = 4;
    bridge->Config[11] = 6;
    bridge->Config[14] = 1;
    bridge->Config[24] = (UCHAR)(bdf >> 8);
    bridge->Config[25] = secondary;
    bridge->Config[26] = subordinate;
}

#define hcdIsr NULL
static NTSTATUS IoConnectInterrupt(PVOID *out, ...)
{
    *out = out;
    connects++;
    return STATUS_UNSUCCESSFUL;
}

static void XhciLogNote(PXHCI_EXTENSION ext, const char *key, ULONG value)
{
    if (strcmp(key, "bme.found") == 0) { foundNote++; foundValue = value; }
    if (strcmp(key, "qemu.bme.cleared") == 0) { hookNote++; hookValue = value; }
    if (ext->Signature != XHCI_EXTENSION_SIGNATURE) return;
    if (strcmp(key, "intr.line.connect.status") == 0 ||
        strcmp(key, "intr.delivery") == 0 ||
        strcmp(key, "intr.reason") == 0) fallbackNotes++;
    if (strcmp(key, "pci.command.bme.clear") == 0) commandNotes++;
    if (strcmp(key, "start.map.bar.low") == 0) mapLow++;
    if (strcmp(key, "start.map.bar.high") == 0) mapHigh++;
    if (strncmp(key, "start.map.bar.", 14) == 0) {
        mapNotes = mapLow <= 1 && mapHigh <= 1 ? mapLow + mapHigh : 0;
    }
    if (strcmp(key, "pci.bridge.location.unknown") == 0 ||
        strcmp(key, "pci.bridge.route.unknown") == 0) unknownKey = key;
    if (strncmp(key, "pci.bridge.", 11) == 0) bridgeNotes++;
    if (strcmp(key, "pci.bridge.blocked.start") == 0) {
        blockedStartNotes++;
        blockedStartValue = value;
    }
    if (strcmp(key, "pci.bridge.master.fence") == 0) { fenceNotes++; fenceValue = value; }
    if (strcmp(key, "pci.bridge.master.set") == 0 && setNotes < 8) setValues[setNotes++] = value;
    if (strcmp(key, "pci.bridge.master.failed") == 0) { failedNotes++; failedValue = value; }
}

static ULONG XhciReadPciConfig(PXHCI_EXTENSION ext, ULONG offset, void *value,
                               ULONG length)
{
    USHORT read;

    (void)ext;
    pci.CommandReads++;
    if (pci.CommandAccessCount < sizeof(pci.CommandAccess)) {
        pci.CommandAccess[pci.CommandAccessCount] = 'R';
    }
    pci.CommandAccessCount++;
    if (pci.ChangeOnFence == BRIDGE_BUS_CHANGED) pci.Bridges[1].Config[25]++;
    if (pci.ChangeOnFence == BRIDGE_GONE) pci.Bridges[1].Config[0] = 0xFF;
    if (pci.ChangeOnFence == BRIDGE_ID_CHANGED) {
        pci.Bridges[1].Config[2]++;
        pci.Bridges[1].Config[4] |= 0x40;
    }
    if (pci.ChangeOnFence == BRIDGE_NO_MEMORY) pci.Bridges[1].Config[4] &= (UCHAR)~2;
    if (pci.ChangeOnFence == BRIDGE_NO_BME) pci.Bridges[1].Config[4] &= (UCHAR)~4;
    pci.ChangeOnFence = 0;
    if (offset != XHCI_PCI_COMMAND || length != sizeof(read) ||
        pci.CommandReads == pci.CommandReadFails) return 1;
    read = pci.CommandReads == pci.CommandReadOnes ? 0xFFFF : pci.Command;
    memcpy(value, &read, sizeof(read));
    return MP_STATUS_SUCCESS;
}

static ULONG XhciWritePciConfig(PXHCI_EXTENSION ext, ULONG offset, void *value,
                                ULONG length)
{
    USHORT written;

    (void)ext;
    if (offset != XHCI_PCI_COMMAND || length != sizeof(written)) return 1;
    memcpy(&written, value, sizeof(written));
    writes++;
    if (pci.CommandAccessCount < sizeof(pci.CommandAccess)) {
        pci.CommandAccess[pci.CommandAccessCount] = 'W';
    }
    pci.CommandAccessCount++;
    if (!resetComplete) beforeResetWrites++;
    if ((pci.Command ^ written) & XHCI_PCI_COMMAND_BME) bmeWrites++;
    if (pci.CommandWriteFails) return 1;
    if (!pci.CommandStuck) pci.Command = written;
    return MP_STATUS_SUCCESS;
}

static NTSTATUS hcdParseResources(PHCD_CONTROLLER hc, PIRP irp)
{ (void)hc; (void)irp; return STATUS_SUCCESS; }
static NTSTATUS hcdSettleDelivery(PHCD_CONTROLLER hc)
{ (void)hc; return STATUS_SUCCESS; }
/* mapKeeps: the address bits above 4 GB this kernel keeps. */
static PHYSICAL_ADDRESS mapAsked;
static UCHAR mapWindow[0x10000];
static ULONG mapKeeps = 0xFFFFFFFFUL;
static ULONG unmapCalls;
static PVOID MmMapIoSpace(PHYSICAL_ADDRESS address, ULONG length, int cache)
{ (void)length; (void)cache; mapAsked = address; mapCalls++; return mapFails ? NULL : mapWindow; }
static void MmUnmapIoSpace(PVOID va, ULONG length)
{ (void)length; if (va == mapWindow) unmapCalls++; }
static PHYSICAL_ADDRESS MmGetPhysicalAddress(PVOID va)
{
    PHYSICAL_ADDRESS at = mapAsked;

    at.LowPart += (ULONG)((PUCHAR)va - mapWindow);
    at.HighPart = (long)(((ULONG)at.HighPart +
                          (at.LowPart < mapAsked.LowPart ? 1UL : 0UL)) & mapKeeps);
    return at;
}
#include "rdcumap.h"

#define HcdMsg4Connect(hc) STATUS_UNSUCCESSFUL
#define hcdMsgConnect(hc, conn, disconn) STATUS_UNSUCCESSFUL
#define XhciPollConnected(mode, ok, line, reason) XHCI_POLL_DELIVERY_NONE
#define hcdMsgCapability(hc) XHCI_POLL_DELIVERY_NONE
#define HcdMsiCountersStart(hc) ((void)0)
#define HcdMsiTraceLife(hc, event, ver, status) ((void)0)
#define hcdPswStart(hc) ((void)0)
#define hcdPirqStart(hc) ((void)0)
#define hcdPswEnd(hc) ((void)0)
#define hcdLogRefused(hc) HcdLogFlush(hc, XHCI_LOG_REASON_FAILURE, 1)
#define hcdReadLogSwitches(hc) ((void)++logSwitchReads)
#define hcdVersionCounters(hc) ((void)0)
#define HcdSuspDoneDrain(hc) ((void)0)
#define XhciCountersPoll(core) ((void)0)
#define HcdCountersHostTrace(hc) ((void)0)
/* PASSIVE_LEVEL, no spin lock held. Count the flush that can carry the notes. */
static void HcdLogFlush(PHCD_CONTROLLER hc, ULONG reason, ULONG counters)
{
    if (reason == XHCI_LOG_REASON_FAILURE) failureFlushCalls++;
    if (reason == XHCI_LOG_REASON_FAILURE && counters == 1 &&
        hc->Core->Hc.Signature == XHCI_EXTENSION_SIGNATURE &&
        hc->Core->Hc.TrailingSignature == XHCI_EXTENSION_TRAILING) {
        failureFlushes++;
        flushedBridgeNotes = bridgeNotes;
        flushedBlockedStart = blockedStartNotes;
        flushedBlockedValue = blockedStartValue;
        flushedFailed = failedNotes;
        flushedFailedValue = failedValue;
        flushedSwitchReads = logSwitchReads;
        flushedCommandNotes = commandNotes;
        flushedMapNotes = mapNotes;
        flushedUnknown = unknownKey;
    }
}
static void hcdRelease(PHCD_CONTROLLER hc)
{
    releaseCalls++;
    releasedWithHandBack = hc->HandBackOwed;
}
#define HcdPowerGateLeave(hc) ((void)0)
#define HcdMsg4Live(hc) 0
#define HcdMsg4Open(hc) 0
#define HcdMsg4RefuseStart(hc, reason, step) STATUS_UNSUCCESSFUL
#define HcdQuirkPowerAccess(core, on) ((void)0)
#define HcdPswRoute(hc) ((void)++routes)
#define HcdPirqResume(hc) ((void)++routes)
#define hcdResumeContained(hc) resumeContained
#define HcdMsg4Resume(hc) 0UL
#define HcdRetryResumeLatched(hc) ((void)0)
#define HcdMsg4LostLatch(hc, reason) ((void)0)

/* Ids 10 and 11 as the adapter gave them to the core. */
static RDCU_SETTING alignRow, readbackRow;

RDCU_STATUS RdcuCtlStart(RDCU_CTL *ctl, const RDCU_START *start, RDCU_STARTED *done)
{
    (void)done;
    alignRow = start->Settings[RDCU_SET_XHCI_PACKET_ALIGN];
    readbackRow = start->Settings[RDCU_SET_XHCI_DOORBELL_READBACK];
    preStartCommand = pci.Command;
    hookTrace = ((HCD_CONTROLLER *)ctl)->QemuBmeTrace;
    caps = start->Caps;
    irqMode = start->IrqMode;
    commandValid = start->PciCommandValid;
    /* The adapter resets the host's pre-start log ring. */
    fallbackNotes = commandNotes = bridgeNotes = 0;
    fenceNotes = setNotes = failedNotes = 0;
    core.Hc.Signature = XHCI_EXTENSION_SIGNATURE;
    core.Hc.TrailingSignature = XHCI_EXTENSION_TRAILING;
    foundNote = hookNote = 0;
    if (contractFailure != NULL) {
        XHCI_INIT_EVIDENCE *evidence = &core.Hc.InitEvidence;

        if (contractFailure->Early) {
            core.Hc.Signature = core.Hc.TrailingSignature = 0;
        }
        core.Hc.InitStep = evidence->Step = contractFailure->Step;
        core.Hc.InitStatus = contractFailure->Status;
        evidence->Valid = contractFailure->Valid;
        evidence->WaitedUs = contractFailure->WaitedUs;
        memcpy(evidence->StepWord, contractFailure->Word, sizeof(evidence->StepWord));
        return contractFailure->Result;
    }
    (void)RdcuSvcCtlStep((RDCU_HOST *)ctl, RDCU_STEP_BEFORE_RESET);
    resetComplete = 1;
    return RdcuSvcCtlStep((RDCU_HOST *)ctl, RDCU_STEP_BEFORE_ENABLE);
}

RDCU_STATUS RdcuCtlResume(RDCU_CTL *ctl)
{
    (void)ctl;
    resumes++;
    resumeCommand = pci.Command;
    resumeBridgeWrites = pci.BridgeWrites;
    return RDCU_OK;
}

#define RDCU_RESUME_PENDING 1
#define RDCU_RESUME_FAILED 3
#define XHCI_TOL_SHUT_CMDS 1
#define XHCI_TOL_SHUT_XFERS 2
#define HCD_POWER_WORK_DIRECT 1
#define HCD_POWER_WORK_SHUT 2
#define IO_NO_INCREMENT 0
#define HCD_WORK_UNUSED_DEVICE() ((void)0)
#define InterlockedDecrement(value) (--*(value))
#define XhciControllerLockAcquire(ext, oldIrql) (*(oldIrql) = 0)
#define XhciControllerLockRelease(ext, oldIrql) ((void)(oldIrql))
#define XhciTolShutFlush(latched, halted, pinned, unreadable) 0UL
#define HcdCfgShutFlush(hc) 0UL
#define HcdIoShutFlush(core) ((void)0)
#define HcdSuspSettleLatched(hc) ((void)0)
#define HcdEnumLeaveRaise(core, why) ((void)0)
#define HcdEnumLeaveClear(core, why) ((void)0)
#define HcdInjRealEnter(hc, why, timeout) ((void)0)
#define HcdInjRealLeave(hc) ((void)0)
#define HcdPowerGateEnter(hc) ((void)0)
#define HcdPollGrant(core) ((void)0)
#define HcdIoLeave(hc) ((void)0)
#define PoStartNextPowerIrp(irp) ((void)0)
#define IoGetCurrentIrpStackLocation(irp) (&(irp)->Stack)
#define RdcuXhciTickBar(ctl) ((void)0)
#define hcdSuspendSettled(hc) ((void)0)
#define hcdShutFlush(hc) ((void)0)
#define HcdPswRelease(hc) ((void)0)
#define HcdQuirkShutdown(hc) 0UL
#define HcdQuirkShutdownFlush(hc) ((void)0)
#define hcdShutWhy(hc) 0UL
#define hcdShutThreadStart(hc, irp, why) 0UL
#define hcdSystemRequest(hc, irp, want) 0UL
#define hcdResumeKeepWait(hc) ((void)++keepWaits)
#define PoSetPowerState(device, type, state) ((void)(++powerReports, reportedPower = (state).DeviceState))
#define IoCompleteRequest(irp, boost) ((void)(++completions, completedStatus = (irp)->IoStatus.Status))

#define HCD_VALUE_EXTENDED_TBC L"RdcUsbXhciExtendedTbc"
#define HCD_VALUE_PACKET_ALIGN L"RdcUsbXhciPacketAlign"
#define HCD_VALUE_DOORBELL_READBACK L"RdcUsbXhciDoorbellReadback"
#define STATUS_OBJECT_TYPE_MISMATCH ((long)-2)
static long ExtendedTbcStatus = -1;
static ULONG ExtendedTbcValue;
static long RuleStatus = -1;
static ULONG RuleValue;

static long hcdReadDword(PHCD_CONTROLLER hc, const wchar_t *name, ULONG *value)
{
    (void)hc;
    if (wcscmp(name, HCD_VALUE_PACKET_ALIGN) == 0 ||
        wcscmp(name, HCD_VALUE_DOORBELL_READBACK) == 0) {
        *value = RuleValue;
        return RuleStatus;
    }
    if (wcscmp(name, HCD_VALUE_EXTENDED_TBC) != 0) {
        return -1;
    }
    *value = ExtendedTbcValue;
    return ExtendedTbcStatus;
}

/* src/wdm/rdcu_s5hb.c, linked in; its header brings types of its own. */
ULONG RdcuS5NoDevice(ULONG vmm, ULONG system);
/* The shutdown's stop of the bus mastering is test_s5dev's; no shutdown here. */
static VOID HcdMsg4ClearBusMaster(CORE *c) { (void)c; }

#include "xhci-start-paths.h"

static void reset(PHCD_CONTROLLER hc)
{
    memset(hc, 0, sizeof(*hc));
    memset(&core, 0, sizeof(core));
    hc->Core = &core;
    hc->Ctl = (RDCU_CTL *)hc;
    hc->PollDelivery = XHCI_POLL_DELIVERY_LINE;
    hc->HaveInterrupt = 1;
    hc->HaveMemory = 1;
    known = 1;
    endpoint = 0;
    memset(&pci, 0, sizeof(pci));
    pci.Command = XHCI_PCI_COMMAND_INTX_DISABLE;
    pci.Cf8 = INITIAL_CF8;
    pci.Flags = 2 | INTERRUPT_FLAG;
    pci.Processors = 1;
    mapFails = mapCalls = resumes = routes = writes = connects = 0;
    fallbackNotes = commandNotes = mapNotes = bridgeNotes = 0;
    mapLow = mapHigh = 0;
    blockedStartNotes = blockedStartValue = 0;
    flushedBlockedStart = flushedBlockedValue = flushedFailed = flushedFailedValue = 0;
    logSwitchReads = flushedSwitchReads = failureFlushCalls = 0;
    contractFailure = NULL;
    releaseCalls = 0;
    releasedWithHandBack = 0;
    unknownKey = flushedUnknown = "";
    failureFlushes = flushedBridgeNotes = flushedCommandNotes = flushedMapNotes = 0;
    caps = irqMode = commandValid = 0;
    beforeResetWrites = bmeWrites = preStartCommand = resetComplete = 0;
    foundNote = foundValue = hookNote = hookValue = hookReads = hookTrace = qemuClearBme = 0;
    completions = powerReports = reportedPower = keepWaits = 0;
    completedStatus = STATUS_UNSUCCESSFUL;
    resumeContained = resumeCommand = resumeBridgeWrites = 0;
    fenceNotes = fenceValue = setNotes = failedNotes = failedValue = 0;
}

/* PASSIVE_LEVEL, no locks. A legacy host with a bridge blocking DMA. */
static void testPowerRefusals(void)
{
    HCD_CONTROLLER hc;
    IRP irp;

    hostFamily = 0;
    reset(&hc);
    memset(&irp, 0, sizeof(irp));
    endpoint = 2;
    addBridge(0x0008, 2, 2, 6);
    CHECK("the bridge was open at start", startMap(&hc, NULL) == STATUS_SUCCESS);
    pci.Bridges[0].Config[4] = 0;
    pci.Command = 0x406;
    hc.ControllerStarted = 1;
    hc.RestoreBme = 1;
    hc.Common.DevicePower = PowerDeviceD0;
    hc.Common.SystemPower = PowerSystemWorking;
    hc.SuspendedInD0 = 1;
    hc.PowerDirectWant = PowerDeviceD0;
    hc.PowerWorkIrp = &irp;
    hc.PowerWorkKind = HCD_POWER_WORK_DIRECT;
    irp.IoStatus.Status = STATUS_ALREADY_COMPLETE;
    hcdPowerWork(&hc);
    CHECK("bridge refusal preserves the S0 completion status",
          completions == 1 && completedStatus == STATUS_ALREADY_COMPLETE);
    CHECK("S0 latches the refusal and leaves resume for a retry",
          hc.D0Refusals == 1 && core.ShutLatched && hc.SuspendedInD0 &&
          !keepWaits && !resumes && !routes && !powerReports && !writes && !pci.AccessCount);

    pci.Bridges[0].Config[4] = 2;
    hc.PowerWorkIrp = &irp;
    hc.PowerWorkKind = HCD_POWER_WORK_DIRECT;
    irp.IoStatus.Status = STATUS_SUCCESS;
    hcdPowerWork(&hc);
    CHECK("S0 retries the suspended controller when the bridge recovers",
          completions == 2 && completedStatus == STATUS_SUCCESS &&
          keepWaits == 1 && resumes == 1 && !hc.SuspendedInD0 && !core.ShutLatched &&
          resumeCommand == 0x402 && resumeBridgeWrites == 1);

    reset(&hc);
    endpoint = 2;
    addBridge(0x0008, 2, 2, 6);
    CHECK("the bridge was open at start", startMap(&hc, NULL) == STATUS_SUCCESS);
    pci.Bridges[0].Config[4] = 0;
    pci.Command = 0x406;
    hc.ControllerStarted = 1;
    hc.RestoreBme = 1;
    hc.Common.DevicePower = PowerDeviceD3;
    irp.Stack.Parameters.Power.State.DeviceState = PowerDeviceD0;
    irp.IoStatus.Status = STATUS_SUCCESS;
    hcdD0Finish(&hc, &irp);
    CHECK("bridge refusal fails the D0 completion and latches a retry",
          completions == 1 && completedStatus == STATUS_DEVICE_CONFIGURATION_ERROR &&
          hc.D0Refusals == 1 && core.ShutLatched && hc.SuspendedInD0 &&
          !keepWaits && !resumes && !routes && !writes && !pci.AccessCount);
    CHECK("failed D0 preserves recorded and reported device power",
          hc.Common.DevicePower == PowerDeviceD3 && !powerReports);

    pci.Bridges[0].Config[4] = 2;
    irp.IoStatus.Status = STATUS_SUCCESS;
    hcdD0Finish(&hc, &irp);
    CHECK("D0 retries and publishes D0 when the bridge recovers",
          completions == 2 && completedStatus == STATUS_SUCCESS &&
          keepWaits == 1 && resumes == 1 && !hc.SuspendedInD0 && !core.ShutLatched &&
          hc.Common.DevicePower == PowerDeviceD0 &&
          powerReports == 1 && reportedPower == PowerDeviceD0 &&
          resumeCommand == 0x402 && resumeBridgeWrites == 1);
}

static void testRecords(void)
{
    HCD_CONTROLLER hc;
    RDCU_SFR_IN in;
    TR_SFR record;
    TR_TEXT text;
    unsigned char bytes[RDCU_SFR_BYTES];
    char line[1024];
    ULONG version;

    reset(&hc);
    memset(&in, 0, sizeof(in));
    in.Driver = RDCU_SFR_DRV_XHCI;
    in.Step = RDCU_SFR_STEP_MAP;
    in.Detail = 8;
    hostFamily = 0;
    hc.BarRaw.LowPart = 0x1234;
    hc.BarRaw.HighPart = 1;
    recordWindow(&hc, &in);
    CHECK("record keeps raw high BAR", in.BarHigh == 1 && in.BarLow == 0x1234);
    hc.BarTranslated.LowPart = 0xFEDC0000UL;
    hc.BarTranslated.HighPart = 2;
    recordWindow(&hc, &in);
    CHECK("record keeps translated high BAR", in.BarHigh == 2 &&
          in.BarLow == 0xFEDC0000UL && (in.Flags & RDCU_SFR_F_MEMORY));
    hostFamily = 2;
    hc.BarTranslated.LowPart = 0xFFFFF000UL;
    hc.BarTranslated.HighPart = 0;
    recordWindow(&hc, &in);
    CHECK("NT records the translated BAR that crosses 4 GB", in.BarHigh == 0 &&
          in.BarLow == 0xFFFFF000UL);

    for (version = 1; version <= 2; version++) {
        size_t size = version == 1 ? RDCU_SFR_V1_BYTES : RDCU_SFR_BYTES;

        in.Step = RDCU_SFR_STEP_MAP;
        in.Detail = 8;
        RdcuSfrBuild(bytes, &in);
        RDCU_SFR_PUT32(bytes, RDCU_SFR_O_VERSION, version);
        RDCU_SFR_PUT32(bytes, RDCU_SFR_O_BYTES, size);
        CHECK("Tree parses high BAR record", tr_sfr_parse(bytes, size, &record));
        tr_text_init(&text, line, sizeof(line));
        tr_sfr_text(&text, &record);
        CHECK("Tree explains the high BAR", strstr(line,
              "This Windows cannot reach the address of this controller's registers. "
              "Turn off Above 4G Decoding in firmware setup.\r\n") != NULL);

        in.Step = RDCU_SFR_STEP_OTHER;
        in.Detail = 9;
        in.Detail2 = 0x00400103UL;
        RdcuSfrBuild(bytes, &in);
        RDCU_SFR_PUT32(bytes, RDCU_SFR_O_VERSION, version);
        RDCU_SFR_PUT32(bytes, RDCU_SFR_O_BYTES, size);
        CHECK("Tree parses bridge record", tr_sfr_parse(bytes, size, &record));
        tr_text_init(&text, line, sizeof(line));
        tr_sfr_text(&text, &record);
        CHECK("Tree identifies bridge and Command",
              strstr(line, "PCI bridge 00:08.0 blocks memory or DMA (Command 0103h).") != NULL);
    }
}

/* The interrupted access must be intact before its interrupt flag returns. */
static void checkPorts(ULONG flags)
{
    unsigned i;
    unsigned sections = 0;
    ULONG valid = pci.AccessCount != 0;

    for (i = 0; i < pci.AccessCount; ++i) {
        const PORT_ACCESS *access = &pci.Access[i];

        if (access->Interrupts ||
            (access->Port != 0xCF8 && access->Port != 0xCFC) ||
            (access->Port == 0xCF8 && access->Width != 32) ||
            (!access->Write && access->Width != 32) ||
            (access->Port == 0xCFC && access->Write && access->Width != 16)) {
            valid = 0;
        }
        if (access->Port == 0xCF8 && access->Write && access->Value == INITIAL_CF8) {
            sections++;
        }
    }
    CHECK("each section uses masked, correctly sized accesses and restores CF8 last",
          valid && sections == pci.Sections && sections > 0 &&
          pci.Access[i - 1].Port == 0xCF8 && pci.Access[i - 1].Write &&
          pci.Access[i - 1].Value == INITIAL_CF8);
    CHECK("interrupted CF8 and flags restored without touching Status",
          pci.Cf8 == INITIAL_CF8 && pci.Flags == flags && !pci.StatusWrites && !pci.BadRestore);
}

/* Section 4.1's first walk and the ordering of writes on a complete route. */
static void testBridgeWalk(void)
{
    HCD_CONTROLLER hc;
    unsigned i;
    unsigned dataWrites;
    ULONG correctWrites;

    hostFamily = 0;
    reset(&hc);
    endpoint = 5;
    pci.Command = 0x407;
    addBridge(0x0008, 2, 5, 0x103);
    addBridge(0x0210, 5, 5, 0);
    CHECK("later memory-off bridge stops the read-only walk before the fence",
          startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
          !mapCalls && !writes && !pci.AccessCount && !pci.CommandReads &&
          hc.SfrStep == RDCU_SFR_STEP_OTHER && hc.SfrDetail == 9 &&
          hc.SfrDetail2 == 0x02100000UL);
    pci.Bridges[1].Config[4] = 0x07;
    pci.Bridges[1].Config[5] = 0x05;
    pci.ChangeOnFence = BRIDGE_NO_BME;
    CHECK("start succeeds when the later bridge loses BME between walks",
          startMap(&hc, NULL) == STATUS_SUCCESS && mapCalls == 1);
    dataWrites = 0;
    correctWrites = 1;
    for (i = 0; i < pci.AccessCount; ++i) {
        const PORT_ACCESS *access = &pci.Access[i];

        if (!access->Write || access->Port != 0xCFC) continue;
        if (access->EndpointCommand != 0x403 ||
            (dataWrites == 0 && (access->Address != 0x80000804UL || access->Value != 0x107)) ||
            (dataWrites == 1 && (access->Address != 0x80021004UL || access->Value != 0x507))) {
            correctWrites = 0;
        }
        dataWrites++;
    }
    CHECK("the later bridge is repaired after the root using the second walk's Command",
          writes == 1 && pci.CommandReads == 2 && correctWrites &&
          dataWrites == 2 && pci.Sections == 2 && !pci.CpuLookups);
    CHECK("both bridge Status registers keep their original bits",
          pci.Bridges[0].Config[6] == 0xA0 && pci.Bridges[0].Config[7] == 0xF9 &&
          pci.Bridges[1].Config[6] == 0xA0 && pci.Bridges[1].Config[7] == 0xF9);
    checkPorts(2 | INTERRUPT_FLAG);
    (void)hcdStartContract(&hc);
    CHECK("core receives the grant and the fenced endpoint until it owns BME",
          (caps & RDCU_CAP_XHCI_RESTORE_BME) && preStartCommand == 0x403 &&
          pci.Command == 3 && bmeWrites == 1 && beforeResetWrites == 1);
    CHECK("repair notes survive the core log reset",
          foundValue == 0x403 && fenceNotes == 1 && fenceValue == 0x407 &&
          setNotes == 2 && setValues[0] == 0x00080103UL &&
          setValues[1] == 0x02100503UL && failedNotes == 0);

    reset(&hc);
    endpoint = 5;
    addBridge(0x0008, 2, 5, 2);
    CHECK("blocked bridge before an unknown hop refuses without writes",
          startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
          hc.SfrDetail2 == 0x00080002UL && !writes && !pci.AccessCount &&
          !pci.CommandReads);
    pci.Bridges[0].Config[4] = 6;
    CHECK("unknown route without a blocked bridge admits start",
          startMap(&hc, NULL) == STATUS_SUCCESS && !writes && !pci.AccessCount);
    (void)hcdStartContract(&hc);
    CHECK("unknown route is logged and grants BME",
          hc.BmeNote != NULL && strcmp(hc.BmeNote, "pci.bridge.route.unknown") == 0 &&
          bridgeNotes == 1 && (caps & RDCU_CAP_XHCI_RESTORE_BME));

    reset(&hc);
    endpoint = 5;
    addBridge(0x0008, 2, 5, 6);
    addBridge(0x0210, 5, 5, 6);
    addBridge(0x0211, 5, 5, 0);
    CHECK("healthy route skips a single-function slot alias and touches no Command",
          startMap(&hc, NULL) == STATUS_SUCCESS && !pci.AccessCount && !pci.CommandReads);
    reset(&hc);
    endpoint = 5;
    addBridge(0x0008, 2, 5, 6);
    addBridge(0x0210, 0, 0, 0);
    pci.Bridges[1].Config[14] = 0x80;
    addBridge(0x0213, 5, 5, 2);
    CHECK("bridge on a multifunction slot is repaired with endpoint already fenced",
          startMap(&hc, NULL) == STATUS_SUCCESS && !writes &&
          pci.CommandReads == 1 && pci.Bridges[2].Config[4] == 6);
    checkPorts(2 | INTERRUPT_FLAG);

    reset(&hc);
    known = 0;
    CHECK("unknown location admits start", startMap(&hc, NULL) == STATUS_SUCCESS &&
          !pci.AccessCount && !pci.CommandReads);
    (void)hcdStartContract(&hc);
    CHECK("unknown location is logged and grants BME",
          bridgeNotes == 1 && (caps & RDCU_CAP_XHCI_RESTORE_BME));

    reset(&hc);
    endpoint = 9;
    for (i = 0; i < 9; ++i) addBridge((i << 8) | 8, (UCHAR)(i + 1), 9, 2);
    CHECK("more bridges are repaired than fit in the log",
          startMap(&hc, NULL) == STATUS_SUCCESS && pci.BridgeWrites == 9 &&
          hc.BmeSetCount == 8 && hc.BmeSet[7] == 0x07080002UL);
}

static void testBridgeAccessFailures(void)
{
    static const struct {
        const char *Name;
        unsigned Change, NoMechanism;
        ULONG Reason, Command, Writes;
    } cases[] = {
        {"mechanism absent", BRIDGE_STABLE, 1, 2, 0x103, 0},
        {"bridge disappears", BRIDGE_GONE, 0, 3, 0x103, 0},
        {"bus numbers differ with matching IDs", BRIDGE_BUS_CHANGED, 0, 3, 0x103, 0},
        {"class differs", BRIDGE_CLASS_CHANGED, 0, 3, 0x103, 0},
        {"header type differs", BRIDGE_HEADER_CHANGED, 0, 3, 0x103, 0},
        {"device ID differs", BRIDGE_ID_CHANGED, 0, 3, 0x103, 0},
        {"memory disappears", BRIDGE_NO_MEMORY, 0, 4, 0x101, 0},
        {"Command reads all ones", BRIDGE_UNREADABLE, 0, 4, 0xFFFF, 0},
        {"bridge ignores write", BRIDGE_STUCK, 0, 5, 0x103, 1},
        {"bridge unplugs during write", BRIDGE_GONE_AFTER_WRITE, 0, 4, 0xFFFF, 1},
        {"bridge renumbered during write", BRIDGE_BUS_CHANGED_AFTER_WRITE, 0, 3, 0x107, 1}
    };
    HCD_CONTROLLER hc;
    unsigned i;

    hostFamily = 0;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        puts(cases[i].Name);
        reset(&hc);
        endpoint = 2;
        addBridge(0x0008, 2, 2, 0x103);
        pci.Bridges[0].Change = cases[i].Change;
        pci.NoMechanism = cases[i].NoMechanism;
        CHECK("direct access refusal names reason and last Command before map",
              startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR && !mapCalls &&
              hc.SfrDetail2 == (0x00080000UL | cases[i].Command) &&
              failedNotes == 1 && failedValue == (0x00080000UL | cases[i].Reason) &&
              bridgeNotes == 3 && fenceNotes == 1 && setNotes == 0);
        CHECK("failure attempts only the expected writes",
              pci.BridgeWrites == cases[i].Writes && !writes);
        checkPorts(2 | INTERRUPT_FLAG);
    }
    reset(&hc);
    endpoint = 2;
    addBridge(0x0008, 2, 2, 2);
    pci.Flags = 2;
    pci.Bridges[0].Change = BRIDGE_REVISION_CHANGED;
    CHECK("revision is ignored and a disabled interrupt flag stays disabled",
          startMap(&hc, NULL) == STATUS_SUCCESS && pci.BridgeWrites == 1);
    checkPorts(2);

    reset(&hc);
    endpoint = 2;
    addBridge(0x0008, 2, 2, 2);
    pci.Bridges[0].Change = BRIDGE_ALREADY_SET;
    CHECK("port read finding BME already set skips the write",
          startMap(&hc, NULL) == STATUS_SUCCESS && !pci.BridgeWrites && !hc.BmeSetCount);
    checkPorts(2 | INTERRUPT_FLAG);

    reset(&hc);
    endpoint = 5;
    addBridge(0x0008, 2, 5, 2);
    addBridge(0x0210, 5, 5, 2);
    pci.Bridges[1].Change = BRIDGE_STUCK;
    CHECK("a downstream failure leaves a proven upstream repair in place",
          startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
          pci.Bridges[0].Config[4] == 6 && pci.Bridges[1].Config[4] == 2 &&
          setNotes == 1 && setValues[0] == 0x00080002UL && failedValue == 0x02100005UL);
    checkPorts(2 | INTERRUPT_FLAG);

}

/* PASSIVE_LEVEL, no spin lock held. A rejected address can leave the
 * bus-number dword selected, whose primary bus can look like Command.MSE. */
static void testBridgeSelections(void)
{
    HCD_CONTROLLER hc;
    unsigned i;
    NTSTATUS status;

    hostFamily = 0;
    for (i = 1; i <= 11; ++i) {
        reset(&hc);
        endpoint = 5;
        addBridge(0x0008, 2, 5, 6);
        addBridge(0x0210, 5, 5, 0x103);
        pci.RefuseSelection = i;
        status = startMap(&hc, NULL);
        CHECK("a rejected selection never writes bus numbers or Status",
              pci.Bridges[1].Config[24] == 2 && pci.Bridges[1].Config[25] == 5 &&
              pci.Bridges[1].Config[26] == 5 && pci.Bridges[1].Config[6] == 0xA0 &&
              pci.Bridges[1].Config[7] == 0xF9 && !pci.BusWrites && !pci.StatusWrites);
        if (i == 6 || i == 7) {
            CHECK("reselecting the same retained Command still reads back equal",
                  status == STATUS_SUCCESS && pci.BridgeWrites == 1);
        } else {
            CHECK("a mismatched CF8 read-back refuses before accessing CFCh",
                  status == STATUS_DEVICE_CONFIGURATION_ERROR &&
                  failedValue == 0x02100002UL && !mapCalls &&
                  hc.SfrDetail2 == (i <= 5 ? 0x02100103UL : 0x02100107UL) &&
                  pci.BridgeWrites == (unsigned)(i >= 8) && pci.AccessCount >= 3 &&
                  pci.Access[pci.AccessCount - 2].Port == 0xCF8 &&
                  !pci.Access[pci.AccessCount - 2].Write);
        }
        checkPorts(2 | INTERRUPT_FLAG);
    }
}

/* PASSIVE_LEVEL, no spin lock held. The root stays closed until the
 * whole route can be matched, and long routes can still start as found. */
static void testBridgeRouteProof(void)
{
    static const struct {
        unsigned Change;
        ULONG Reason, Command;
    } cases[] = {
        {BRIDGE_GONE, 3, 6},
        {BRIDGE_ID_CHANGED, 3, 0x46},
        {BRIDGE_BUS_CHANGED, 3, 6},
        {BRIDGE_NO_MEMORY, 4, 4}
    };
    HCD_CONTROLLER hc;
    unsigned i;

    hostFamily = 0;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        reset(&hc);
        endpoint = 5;
        pci.Command = 0x406;
        addBridge(0x0008, 2, 5, 2);
        addBridge(0x0210, 5, 5, 6);
        pci.ChangeOnFence = cases[i].Change;
        CHECK("an invalid downstream hop refuses before opening the blocked root",
              startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
              !mapCalls && !pci.AccessCount && writes == 1 && fenceNotes == 1 &&
              pci.Bridges[0].Config[4] == 2 &&
              hc.SfrDetail2 == (0x02100000UL | cases[i].Command) &&
              failedValue == (0x02100000UL | cases[i].Reason));
    }

    reset(&hc);
    endpoint = 17;
    pci.Command = 0x406;
    for (i = 0; i < 17; ++i) {
        addBridge((i << 8) | 8, (UCHAR)(i + 1), 17, 6);
    }
    pci.Bridges[16].Config[4] = 2;
    CHECK("a blocked seventeenth hop refuses before the fence or any port access",
          startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
          hc.SfrDetail2 == 0x10080002UL && failedValue == 0x10080007UL &&
          !mapCalls && !writes && !pci.CommandReads && !pci.AccessCount);
    hostFamily = 1;
    pci.Processors = 3;
    CHECK("NT with two processors refuses a blocked seventeen-hop route",
          startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
          hc.SfrDetail2 == 0x10080002UL && failedValue == 0x10080007UL &&
          !hc.BmeBlocked && !mapCalls && !writes && !pci.CommandReads &&
          !pci.AccessCount);
    mapCalls = 0;
    pci.Bridges[16].Config[4] = 6;
    CHECK("a seventeen-hop route with every bridge open starts without repair",
          startMap(&hc, NULL) == STATUS_SUCCESS && mapCalls == 1 &&
          !writes && !pci.AccessCount && !hc.BmeFailed && !hc.BmeBlocked);
}

/* PASSIVE_LEVEL, no spin lock held. The core cannot replay an early
 * failure, so both legacy host families must flush the pending notes. */
static void testBridgeMapFailure(void)
{
    HCD_CONTROLLER hc;
    ULONG family;

    for (family = 0; family <= 1; ++family) {
        hostFamily = family;
        reset(&hc);
        endpoint = 2;
        pci.Command = 0x406;
        addBridge(0x0008, 2, 2, 2);
        mapFails = 1;
        CHECK("failed map preserves the repair notes in a single failure flush",
              startMap(&hc, NULL) == STATUS_INSUFFICIENT_RESOURCES &&
              mapCalls == 1 && pci.BridgeWrites == 1 && pci.Command == 0x402 &&
              fenceNotes == 1 && fenceValue == 0x406 && setNotes == 1 &&
              setValues[0] == 0x00080002UL && failureFlushes == 1 &&
              flushedBridgeNotes == 2 &&
              flushedMapNotes == (family == 1 ? 2UL : 0UL));

        reset(&hc);
        known = 0;
        mapFails = 1;
        CHECK("failed map with unknown location flushes its note once",
              startMap(&hc, NULL) == STATUS_INSUFFICIENT_RESOURCES &&
              strcmp(flushedUnknown, "pci.bridge.location.unknown") == 0 &&
              failureFlushes == 1 && flushedBridgeNotes == 1 &&
              flushedMapNotes == (family == 1 ? 2UL : 0UL));

        reset(&hc);
        endpoint = 2;
        mapFails = 1;
        CHECK("failed map with unknown route flushes its note once",
              startMap(&hc, NULL) == STATUS_INSUFFICIENT_RESOURCES &&
              strcmp(flushedUnknown, "pci.bridge.route.unknown") == 0 &&
              failureFlushes == 1 && flushedBridgeNotes == 1 &&
              flushedMapNotes == (family == 1 ? 2UL : 0UL));
    }
}

static void testBridgeProcessors(void)
{
    static const struct {
        const char *Name;
        ULONG Mask;
        unsigned Missing;
    } cases[] = {
        {"NT start admits a known route with two processors", 3, 0},
        {"NT start admits a known route with an empty processor mask", 0, 0},
        {"NT start admits a known route with processor one alone", 2, 0},
        {"NT start admits a known route with no processor routine", 1, 1}
    };
    HCD_CONTROLLER hc;
    unsigned i;

    hostFamily = 1;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        reset(&hc);
        endpoint = 2;
        addBridge(0x0008, 2, 2, 0x103);
        hc.PollDelivery = XHCI_POLL_DELIVERY_POLL;
        pci.Command = 0x107;
        pci.Processors = cases[i].Mask;
        pci.CpuLookupMissing = cases[i].Missing;
        CHECK(cases[i].Name,
              startMap(&hc, NULL) == STATUS_SUCCESS && mapCalls == 1 &&
              hc.BmeBlocked == 0x00080103UL && hc.SfrDetail2 == 0 &&
              hc.BmeFailed == 0x00080001UL && hc.BmeNote == NULL &&
              pci.CpuLookups == 1 && !pci.CommandReads &&
              !hc.BmeFenceValid && !writes && !pci.AccessCount);
        CHECK("the contract receives the grant and replays only the processor note",
              hcdStartContract(&hc) == RDCU_OK &&
              (caps & RDCU_CAP_XHCI_RESTORE_BME) && bridgeNotes == 1 &&
              failedNotes == 1 && failedValue == 0x00080001UL &&
              !writes && !pci.AccessCount && pci.Command == 0x107);

        pci.Bridges[0].Config[4] = 1;
        CHECK("NT refuses a bridge with Memory Space clear before asking about processors",
              startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
              hc.SfrDetail2 == 0x00080101UL && !hc.BmeBlocked &&
              pci.CpuLookups == 1 && !writes && !pci.AccessCount);

        endpoint = 3;
        pci.Bridges[0].Config[4] = 3;
        pci.Bridges[0].Config[26] = 3;
        CHECK("NT refuses a blocked bridge before an unknown hop",
              startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
              hc.SfrDetail2 == 0x00080103UL && !hc.BmeBlocked &&
              pci.CpuLookups == 1 && !writes && !pci.AccessCount);
    }

    reset(&hc);
    endpoint = 2;
    addBridge(0x0008, 2, 2, 0x103);
    pci.Processors = 3;
    mapFails = 1;
    CHECK("a map failure before the contract flushes the processor note once",
          startMap(&hc, NULL) == STATUS_INSUFFICIENT_RESOURCES &&
          failedNotes == 1 && failedValue == 0x00080001UL &&
          failureFlushes == 1 && flushedBridgeNotes == 1 && flushedMapNotes == 2);

    reset(&hc);
    endpoint = 2;
    addBridge(0x0008, 2, 2, 2);
    CHECK("NT with processor zero alone can repair",
          startMap(&hc, NULL) == STATUS_SUCCESS &&
          pci.CpuLookups == 1 && pci.BridgeWrites == 1);
    checkPorts(2 | INTERRUPT_FLAG);
}

static void testBridgeFenceFailures(void)
{
    HCD_CONTROLLER hc;
    unsigned i;

    hostFamily = 0;
    for (i = 0; i < 6; ++i) {
        reset(&hc);
        endpoint = 2;
        addBridge(0x0008, 2, 2, 2);
        pci.Command = 0x407;
        if (i < 2) pci.CommandReadFails = i + 1;
        else if (i < 4) pci.CommandReadOnes = i - 1;
        else if (i == 4) pci.CommandWriteFails = 1;
        else pci.CommandStuck = 1;
        CHECK("a failed endpoint fence precludes any bridge port access",
              startMap(&hc, NULL) == STATUS_DEVICE_CONFIGURATION_ERROR &&
              hc.SfrDetail2 == 0x00080002UL && failedValue == 0x00080006UL &&
              !pci.AccessCount && !mapCalls && writes == ((i != 0 && i != 2) ? 1UL : 0UL));
    }

    for (hostFamily = 2; hostFamily <= 3; ++hostFamily) {
        reset(&hc);
        endpoint = 2;
        addBridge(0x0008, 2, 2, 2);
        pci.Command = 0x407;
        CHECK("later Windows owns Command even with a blocked bridge",
              startMap(&hc, NULL) == STATUS_SUCCESS && !hc.RestoreBme &&
              !pci.AccessCount && !writes && pci.Command == 0x407);
    }
}

static void testBridgeResume(void)
{
    HCD_CONTROLLER hc;

    hostFamily = 0;
    reset(&hc);
    endpoint = 2;
    addBridge(0x0008, 2, 2, 2);
    pci.Command = 0x407;
    hc.RestoreBme = 1;
    core.Hc.Signature = XHCI_EXTENSION_SIGNATURE;
    resumeContained = 1;
    CHECK("contained resume refuses a blocked bridge without touching Command",
          resumeContract(&hc) == STATUS_DEVICE_CONFIGURATION_ERROR &&
          !resumes && !routes && !writes && !pci.CommandReads && !pci.AccessCount &&
          core.ResumePhase == RDCU_RESUME_FAILED);
    resumeContained = 0;
    CHECK("resume retries after containment clears and repairs before the core",
          resumeContract(&hc) == STATUS_SUCCESS && resumes == 1 &&
          resumeBridgeWrites == 1 && resumeCommand == 0x403 && setNotes == 1);
    CHECK("next healthy resume clears prior repair notes",
          resumeContract(&hc) == STATUS_SUCCESS && resumes == 2 &&
          setNotes == 1 && !hc.BmeSetCount && !hc.BmeFenceValid && !hc.BmeFailed);
    checkPorts(2 | INTERRUPT_FLAG);
}

static void testBlockedBridgeResume(void)
{
    HCD_CONTROLLER hc;
    IRP irp;
    int direct;

    hostFamily = 1;
    for (direct = 0; direct <= 1; ++direct) {
        reset(&hc);
        memset(&irp, 0, sizeof(irp));
        endpoint = 2;
        addBridge(0x0008, 2, 2, 0x103);
        pci.Command = 0x107;
        pci.Processors = 3;
        hc.ControllerStarted = hc.RestoreBme = 1;
        core.Hc.Signature = XHCI_EXTENSION_SIGNATURE;
        hc.Common.SystemPower = PowerSystemWorking;
        if (direct) {
            hc.Common.DevicePower = PowerDeviceD0;
            hc.SuspendedInD0 = 1;
            hc.PowerDirectWant = PowerDeviceD0;
            hc.PowerWorkIrp = &irp;
            hc.PowerWorkKind = HCD_POWER_WORK_DIRECT;
            irp.IoStatus.Status = STATUS_ALREADY_COMPLETE;
            hcdPowerWork(&hc);
            CHECK("two-processor S0 refuses the bridge and preserves IRP status",
                  completedStatus == STATUS_ALREADY_COMPLETE);
        } else {
            hc.Common.DevicePower = PowerDeviceD3;
            irp.Stack.Parameters.Power.State.DeviceState = PowerDeviceD0;
            hcdD0Finish(&hc, &irp);
            CHECK("two-processor D0 fails the IRP and preserves D3",
                  completedStatus == STATUS_DEVICE_CONFIGURATION_ERROR &&
                  hc.Common.DevicePower == PowerDeviceD3);
        }
        CHECK("two-processor resume records the refusal without running the core",
              completions == 1 && hc.SuspendedInD0 && hc.D0Refusals == 1 &&
              core.ResumePhase == RDCU_RESUME_FAILED && !resumes && !routes &&
              !keepWaits && !powerReports && !writes && !pci.AccessCount &&
              !hc.BmeBlocked && pci.CpuLookups == 1 && bridgeNotes == 2 &&
              failedNotes == 1 && failedValue == 0x00080001UL);
    }
}

static void testContractFailureRecord(void)
{
#define WORD(i) XHCI_INIT_VALID_STEP_WORD(i)
#define RUN_WAIT (WORD(0) | WORD(1) | WORD(2) | XHCI_INIT_VALID_WAITED_US)
    static const struct contractFailure cases[] = {
        {"Host Controller Error at Run after ERSTBA", RDCU_E_FAILED,
         XHCI_INIT_STEP_RUN, XHCI_USBSTS_HCE, RUN_WAIT,
         {0, XHCI_USBSTS_HCE, XHCI_INIT_WAIT_HCH_CLEAR, 0}, 0, 0, 1},
        {"Host System Error with HCH still set at Run", RDCU_E_FAILED,
         XHCI_INIT_STEP_RUN, XHCI_USBSTS_HSE | XHCI_USBSTS_HCH, RUN_WAIT,
         {0, XHCI_USBSTS_HSE | XHCI_USBSTS_HCH, XHCI_INIT_WAIT_HCH_CLEAR, 0},
         40000, 0, 1},
        {"event ring validation", RDCU_E_FAILED,
         XHCI_INIT_STEP_EVENT_RING, XHCI_RING_BAD_PARAM, 0, {0}, 0, 0, 0},
        {"unreadable event ring register operand", RDCU_E_FAILED,
         XHCI_INIT_STEP_EVENT_RING, XHCI_INIT_NO_RMW_OPERAND, 0, {0}, 0, 0, 0},
        {"controller already running with HCE", RDCU_E_FAILED,
         XHCI_INIT_STEP_RUN, XHCI_USBSTS_HCE, WORD(XHCI_INIT_WAIT_USBSTS),
         {0, XHCI_USBSTS_HCE}, 0, 0, 0},
        {"USBSTS all ones at Run", RDCU_E_FAILED,
         XHCI_INIT_STEP_RUN, 0xFFFFFFFFUL, WORD(1), {0, 0xFFFFFFFFUL}, 0, 0, 0},
        {"USBCMD all ones with earlier HCE at Run", RDCU_E_FAILED,
         XHCI_INIT_STEP_RUN, XHCI_USBSTS_HCE | XHCI_USBSTS_HCH, WORD(0) | WORD(1),
         {0xFFFFFFFFUL, XHCI_USBSTS_HCE | XHCI_USBSTS_HCH}, 0, 0, 0},
        {"HCH timeout without an error bit", RDCU_E_FAILED,
         XHCI_INIT_STEP_RUN, XHCI_USBSTS_HCH, RUN_WAIT,
         {0, XHCI_USBSTS_HCH, XHCI_INIT_WAIT_HCH_CLEAR, 0}, 40000, 0, 0},
        {"root hub port map", RDCU_E_FAILED,
         XHCI_INIT_STEP_ROOT_HUB, XHCI_RH_BAD_PARAM, 0, {0}, 0, 0, 0},
        {"No Op submission refused", RDCU_E_FAILED,
         XHCI_INIT_STEP_NOOP, XHCI_CMD_RING_FULL, WORD(0) | WORD(2) | WORD(3),
         {XHCI_CMD_RING_FULL, 0, 0x80000000UL, 0x80000000UL}, 0, 0, 0},
        {"injected failure after a successful No Op submission", RDCU_E_FAILED,
         XHCI_INIT_STEP_FAIL_INJECT, 0, 0, {0}, 0, 0, 0},
        {"short BAR before adapter restores signatures", RDCU_E_FAILED,
         0, 0, 0, {0}, 0, 1, 0},
        {"DMA allocation failure before adapter restores signatures", RDCU_E_NOMEM,
         0, 0, 0, {0}, 0, 1, 0}
    };
#undef RUN_WAIT
#undef WORD
    HCD_CONTROLLER hc;
    unsigned i;
    int blocked;

    hostFamily = 1;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        for (blocked = 0; blocked <= 1; ++blocked) {
            const struct contractFailure *test = &cases[i];
            int bridgeRecord = blocked && test->BridgeRecord;
            ULONG flush = test->Result == RDCU_E_FAILED || blocked;
            ULONG switches = blocked && test->Early;

            reset(&hc);
            endpoint = 2;
            pci.Processors = 3;
            addBridge(0x0040, 2, 2, (USHORT)(blocked ? 0x103 : 0x107));
            hc.PollDelivery = XHCI_POLL_DELIVERY_POLL;
            CHECK("start maps before contract failure", startMap(&hc, NULL) == STATUS_SUCCESS);
            contractFailure = test;
            CHECK(test->Name, startContractResult(&hc) ==
                  (test->Result == RDCU_E_NOMEM ? STATUS_INSUFFICIENT_RESOURCES
                                               : STATUS_DEVICE_CONFIGURATION_ERROR));
            CHECK("ordinary failed start releases with hand-back owed",
                  releaseCalls == 1 && releasedWithHandBack == 1);
            CHECK(test->Name, hc.SfrStep ==
                  (bridgeRecord ? RDCU_SFR_STEP_OTHER : RDCU_SFR_STEP_OF_INIT(test->Step)) &&
                  hc.SfrDetail == (bridgeRecord ? RDCU_SFR_AT_BRIDGE : test->Step) &&
                  hc.SfrDetail2 == (bridgeRecord ? 0x00400103UL : test->Status));
            CHECK(test->Name, failureFlushCalls == flush &&
                  failureFlushes == (test->Early && !blocked ? 0UL : flush) &&
                  logSwitchReads == switches && flushedSwitchReads == switches);
            CHECK(test->Name, flushedBridgeNotes == (ULONG)(blocked + bridgeRecord) &&
                  flushedFailed == (ULONG)blocked &&
                  flushedFailedValue == (blocked ? 0x00400001UL : 0UL) &&
                  flushedBlockedStart == (ULONG)bridgeRecord &&
                  flushedBlockedValue == (bridgeRecord ?
                      (test->Step << 16) | (test->Status & 0xFFFFUL) : 0UL));
        }
    }
}

static void testAbandonedStart(void)
{
    static const struct contractFailure gone = {
        "gone", RDCU_E_GONE, 0, 0, 0, {0}, 0, 0, 0
    };
    static const struct contractFailure cancelled = {
        "cancelled", RDCU_E_CANCELLED, 0, 0, 0, {0}, 0, 0, 0
    };
    HCD_CONTROLLER hc;

    reset(&hc);
    contractFailure = &gone;
    CHECK("gone start fails and releases without firmware hand-back",
          startContractResult(&hc) == STATUS_UNSUCCESSFUL &&
          releaseCalls == 1 && releasedWithHandBack == 0);

    reset(&hc);
    contractFailure = &cancelled;
    CHECK("cancelled start fails and releases with firmware hand-back owed",
          startContractResult(&hc) == STATUS_UNSUCCESSFUL &&
          releaseCalls == 1 && releasedWithHandBack == 1);
}

int main(void)
{
    static const char *families[] = {"VMM", "NT4-class", "2000/XP", "Vista+"};
    HCD_CONTROLLER hc;
    NTSTATUS status;
    ULONG mode;

    for (hostFamily = 0; hostFamily < 4; ++hostFamily) {
        puts(families[hostFamily]);
        for (mode = 0; mode < 3; ++mode) {
            reset(&hc);
            core.Hc.Signature = XHCI_EXTENSION_SIGNATURE;
            hc.PollInput.EffectiveMode = mode;
            if (mode == 2) hc.PollDelivery = XHCI_POLL_DELIVERY_POLL;
            status = startConnect(&hc);
            if (mode == 0) {
                CHECK("automatic line failure polls",
                      status == STATUS_SUCCESS && connects == 1 &&
                      hc.Interrupt == NULL && fallbackNotes == 3 &&
                      hc.PollDelivery == XHCI_POLL_DELIVERY_POLL &&
                      hc.PollReason == XHCI_POLL_R_AUTO_LINE_NOT_CONNECTED);
                (void)hcdStartContract(&hc);
                CHECK("fallback reaches core with no IRQ", irqMode == RDCU_IRQ_NONE &&
                      core.Hc.EventDelivery == XHCI_POLL_DELIVERY_POLL &&
                      hc.IntDelivery == XHCI_PIRQ_DELIVERY_POLL);
                CHECK("fallback log survives core start", fallbackNotes == 3);
            } else if (mode == 1) {
                CHECK("forced line failure propagates", status == STATUS_UNSUCCESSFUL &&
                      connects == 1 && hc.PollDelivery == XHCI_POLL_DELIVERY_LINE &&
                      hc.SfrStep == RDCU_SFR_STEP_CONNECT);
            } else {
                CHECK("forced polling bypasses connect", status == STATUS_SUCCESS &&
                      connects == 0 && hc.PollDelivery == XHCI_POLL_DELIVERY_POLL);
            }
        }
        reset(&hc);
        CHECK("root bus admits start without a bridge access",
              startMap(&hc, NULL) == STATUS_SUCCESS && !pci.AccessCount && !writes);
        CHECK("contract starts", hcdStartContract(&hc) == RDCU_OK);
        CHECK("grant only on VMM and NT4-class",
              ((caps & RDCU_CAP_XHCI_RESTORE_BME) != 0) == (hostFamily < 2));
        CHECK("no hand-back command snapshot", commandValid == 0);
        CHECK("ordinary start has no host Command write before HCRST or changing BME",
              beforeResetWrites == 0 && bmeWrites == 0);
        CHECK("line start clears INTx Disable after HCRST",
              writes == 1 && pci.Command == 0 && core.Counters.IntxDisableCleared == 1);
        CHECK("original Command logged on granting hosts",
              hostFamily < 2 ? foundNote == 1 && foundValue == XHCI_PCI_COMMAND_INTX_DISABLE
                             : foundNote == 0);
        if (hostFamily >= 2) {
            CHECK("Windows-owned clear BME logged", commandNotes == 1);
        }
        CHECK("absent rule settings reach the core as absent",
              alignRow.Id == RDCU_SET_XHCI_PACKET_ALIGN &&
              alignRow.State == RDCU_SET_ABSENT &&
              readbackRow.Id == RDCU_SET_XHCI_DOORBELL_READBACK &&
              readbackRow.State == RDCU_SET_ABSENT);
        for (mode = 0; mode < 3; ++mode) {
            reset(&hc);
            RuleStatus = 0;
            RuleValue = mode;
            (void)startMap(&hc, NULL);
            CHECK("rule setting 0, 1 or 2 starts", hcdStartContract(&hc) == RDCU_OK);
            CHECK("rule setting reaches the core as found",
                  alignRow.State == RDCU_SET_FOUND && alignRow.Value == mode &&
                  readbackRow.State == RDCU_SET_FOUND && readbackRow.Value == mode);
        }
        RuleStatus = -1;
        RuleValue = 0;
        reset(&hc);
        hc.PollDelivery = XHCI_POLL_DELIVERY_POLL;
        pci.Command = XHCI_PCI_COMMAND_INTX_DISABLE | XHCI_PCI_COMMAND_MSE | XHCI_PCI_COMMAND_BME;
        qemuClearBme = 1;
        (void)startMap(&hc, NULL);
        (void)hcdStartContract(&hc);
#if defined(XHCI_FLAVOUR_QEMU)
        if (hostFamily < 2) {
            CHECK("QEMU hook clears only BME before contract",
                  writes == 1 && beforeResetWrites == 1 && bmeWrites == 1 &&
                  preStartCommand == (XHCI_PCI_COMMAND_INTX_DISABLE | XHCI_PCI_COMMAND_MSE));
            CHECK("QEMU hook records its before and read-back Command",
                  hookReads == 1 && foundNote == 1 && foundValue == 0x406 &&
                  hookNote == 1 && hookValue == 0x04060402UL && hookTrace == 1);
            CHECK("QEMU hook reads, writes, then reads controller Command",
                  pci.CommandAccessCount == 3 && memcmp(pci.CommandAccess, "RWR", 3) == 0);

            reset(&hc);
            hc.PollDelivery = XHCI_POLL_DELIVERY_POLL;
            pci.Command = 0x406;
            pci.CommandStuck = 1;
            qemuClearBme = 1;
            (void)startMap(&hc, NULL);
            (void)hcdStartContract(&hc);
            CHECK("QEMU hook verifies a successful write even if BME stays set",
                  writes == 1 && preStartCommand == 0x406 &&
                  pci.CommandAccessCount == 3 && memcmp(pci.CommandAccess, "RWR", 3) == 0);
            CHECK("QEMU hook with BME still set gives no success note or trace",
                  hookReads == 1 && hookNote == 0 && hookTrace == 0);
        } else
#endif
        {
            CHECK("release or Windows-owned BME ignores the hook",
                  writes == 0 && hookReads == 0 && hookNote == 0 &&
                  preStartCommand == pci.Command && pci.Command == 0x406);
        }
        reset(&hc);
        hc.PollDelivery = XHCI_POLL_DELIVERY_MESSAGE;
        CHECK("message reaches start", startMap(&hc, NULL) == STATUS_SUCCESS);
        (void)hcdStartContract(&hc);
        CHECK("message excludes grant", irqMode == RDCU_IRQ_MESSAGE &&
              (caps & RDCU_CAP_XHCI_RESTORE_BME) == 0);

        if (hostFamily >= 2) {
            reset(&hc);
            hc.PollDelivery = XHCI_POLL_DELIVERY_MESSAGE;
            CHECK("message reaches connect with a pending Command note",
                  startMap(&hc, NULL) == STATUS_SUCCESS && hc.BmeNote != NULL);
            core.Hc.Signature = XHCI_EXTENSION_SIGNATURE;
            core.Hc.TrailingSignature = XHCI_EXTENSION_TRAILING;
            CHECK("message refusal flushes its pending Command note once",
                  startConnect(&hc) == STATUS_DEVICE_CONFIGURATION_ERROR &&
                  failureFlushes == 1 && flushedCommandNotes == 1);
        }
    }

    hostFamily = 0;
    reset(&hc);
    hc.BarRaw.HighPart = 1;
    CHECK("raw high BAR refused before map", startMap(&hc, NULL) ==
          STATUS_DEVICE_CONFIGURATION_ERROR && mapCalls == 0 &&
          hc.SfrStep == RDCU_SFR_STEP_MAP && hc.SfrDetail == 8);
    reset(&hc);
    hc.BarTranslated.HighPart = 2;
    CHECK("translated high BAR refused before map", startMap(&hc, NULL) ==
          STATUS_DEVICE_CONFIGURATION_ERROR && mapCalls == 0 &&
          hc.SfrStep == RDCU_SFR_STEP_MAP && hc.SfrDetail == 8);
    hostFamily = 2;
    reset(&hc);
    hc.BarTranslated.HighPart = 2;
    mapFails = 1;
    CHECK("x86 NT failed map logs BAR without changing status", startMap(&hc, NULL) ==
          STATUS_INSUFFICIENT_RESOURCES && mapCalls == 1 && flushedMapNotes == 2);
    for (hostFamily = 1; hostFamily <= 3; hostFamily++) {
        reset(&hc);
        hc.BarTranslated.LowPart = 0x01100000UL;
        hc.BarTranslated.HighPart = 0x60;
        hc.BarLength = 0x10000UL;
        CHECK("NT starts on a high BAR its kernel maps", startMap(&hc, NULL) == STATUS_SUCCESS &&
              hc.BarVa == mapWindow && mapCalls == 1);
        reset(&hc);
        hc.BarTranslated.LowPart = 0x01100000UL;
        hc.BarTranslated.HighPart = 0x60;
        hc.BarLength = 0x10000UL;
        mapKeeps = 0x3F;
        unmapCalls = 0;
        CHECK("NT refuses a high BAR its kernel maps elsewhere", startMap(&hc, NULL) ==
              STATUS_DEVICE_CONFIGURATION_ERROR && hc.BarVa == NULL && mapCalls == 1 &&
              unmapCalls == 1 && releaseCalls == 1 &&
              hc.SfrStep == RDCU_SFR_STEP_MAP && hc.SfrDetail == RDCU_SFR_AT_BAR_HIGH);
        CHECK("and its log names the address", flushedMapNotes == 2);
        reset(&hc);
        hc.BarTranslated.LowPart = 0xFFFFF000UL;
        hc.BarLength = 0x2000UL;
        CHECK("NT starts on a BAR across 4 GB", startMap(&hc, NULL) == STATUS_SUCCESS &&
              hc.BarVa == mapWindow);
        reset(&hc);
        hc.BarTranslated.LowPart = 0xFFFFF000UL;
        hc.BarLength = 0x2000UL;
        mapKeeps = 0;
        CHECK("and refuses it where the kernel keeps no high bit", startMap(&hc, NULL) ==
              STATUS_DEVICE_CONFIGURATION_ERROR && hc.BarVa == NULL);
        mapKeeps = 0xFFFFFFFFUL;
    }

    testBridgeWalk();
    testBridgeAccessFailures();
    testBridgeSelections();
    testBridgeRouteProof();
    testBridgeMapFailure();
    testBridgeProcessors();
    testBridgeFenceFailures();
    testBridgeResume();
    testBlockedBridgeResume();
    testContractFailureRecord();
    testAbandonedStart();
    testPowerRefusals();
    testRecords();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
