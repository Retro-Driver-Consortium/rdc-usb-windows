/*
 * rdcu_ehci_os.c - rdc-usb-core's host contract's services (rdcuhost.h)
 * served by rdcuehci.sys on the WDM kernel calls Windows 98 first edition
 * exports (design record 0015, section 3.3; docs/gap-analysis/wdm9x.csv, the
 * first edition's column), one controller's by its host handle
 * (rdc-usb-core design record 0056, step 9). Written new; it keeps the
 * kernel calls of the interim seam's services this file held before, each
 * service in place of the seam's one it replaces (record 0056, section 2).
 *
 * Where it differs from the record's table, and why:
 * - RdcuSvcDmaAlloc takes contiguous memory below 4 GB
 *   (MmAllocateContiguousMemory and MmGetPhysicalAddress), not a
 *   controller's DMA adapter: an adapter belongs to one controller's PDO,
 *   which can be removed while the image runs on (roadmap question 187).
 * - The waits (RdcuSvcSleep, RdcuSvcEventWait) give up the processor in
 *   slices of at most 10 ms and run every running controller's deferred
 *   entry between them, as the seam's event wait polled every controller
 *   (question 1352): this image takes no interrupt, and its one worker
 *   thread runs both entries.
 * - The log goes to the kernel debugger (DbgPrint); the qemu flavour writes
 *   it to QEMU's debug console, port E9h, as well.
 * - The registers are read and written inline (RDCU_REG_INLINE, sources),
 *   as the seam's MmioRd and MmioWr were.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#include "rdcu_ehci.h"
#include "rdcuplat.h"

/* The Windows 98 DDK inc/win98/VMM.H, Begin_Service_Table(VMM, VMM):
   Get_VMM_Version is ordinal 0; count every VMM_Service/StdCall/FastCall
   entry, including WIN40SERVICES (defined by that header). The 273
   preceding entries give VMM_GetSystemInitState ordinal 0111h; no explicit
   numbering override precedes it. VMM.INC's table gives the same count.
   Device id 0001h, hence dword 00010111h, little endian below. NTKERN has
   no equivalent export. Supported 98 SE/ME VMMs provide this documented
   service; no missing-service recovery is promised (record 0081).
   IRQL: PASSIVE_LEVEL; CoreMutex held; only VMM executes the dynalink. */
ULONG RdcuEhciOsInitState(void)
{
    ULONG state = 0;

    if (!RdcuPlatIsVmm()) {
        return 0;
    }
#if defined(_M_IX86)
    __asm {
        pushad
        int 20h
        _emit 0x11
        _emit 0x01
        _emit 0x01
        _emit 0x00
        mov state, eax
        popad
    }
#endif
    return state;
}

PDRIVER_OBJECT RdcuEhciDriver;
KEVENT RdcuEhciWorkerEvent;

static KSPIN_LOCK TimeLock;         /* the clock */
static KSPIN_LOCK LogLock;          /* the log's output */
static KSPIN_LOCK DmaLock;          /* the list of contiguous blocks */
static KSPIN_LOCK OwnedLock;        /* the owned table */
static RDCU_CLOCK Clock;

/* ------------------------------------------------------------------ */
/* The settings                                                         */
/* ------------------------------------------------------------------ */

/* The key for every controller at once, read after the driver key, relative to
   RTL_REGISTRY_SERVICES: HKLM\System\CurrentControlSet\Services\RdcUsb, as
   rdcuxhci.sys reads it (src/wdm/rdcu_hcd_ctl.c, HCD_MACHINE_KEY; roadmap
   question 173, design record 0015, section 8). */
#define EHCI_MACHINE_KEY    L"RdcUsb"

/* Every name this host reads (record 0015, section 8), from
   rdcu_ehci_pure.h's one list, for the registry reads; rdcu_ehci_pure.c's
   RdcuEhciSettingAnswer answers the table of RDCU_START.Settings from the
   same rows (RdcuEhciStartSettings). Not read: RdcUsbMaxPciBus, given as
   the contract's default (the host answers RdcUsbAmdSmbusRev itself, so
   the core searches no bus), and RdcUsbUseInterrupts (this image connects
   no interrupt: RDCU_START.IrqMode is RDCU_IRQ_NONE). */
#define EHCI_CFG_WIDE(s) L ## s,

static const PCWSTR EhciConfigNames[] = {
    RDCU_EHCI_SETTING_NAMES(EHCI_CFG_WIDE)
};
OS_ASSERT(EhciConfigNamesAreTheList,
          sizeof(EhciConfigNames) / sizeof(EhciConfigNames[0]) == RDCU_EHCI_SETTING_COUNT);

static ULONG EhciSmbusAnswer(ULONG Default);

typedef struct _EHCI_TAKE {
    BOOLEAN Taken;
    BOOLEAN Seen;       /* a value there, of any type but an empty REG_NONE */
    ULONG   Value;
} EHCI_TAKE;

/* The query routine: a value is taken only when it is a REG_DWORD of four
   bytes, or a REG_BINARY of four bytes (Windows 95's setup has no DWORD
   type: rdcuehcw.inf writes each value there as four bytes of binary), as
   rdcuxhci.sys's hcdTakeDword takes it (RTL_QUERY_REGISTRY_DIRECT
   would write a value of another type over the four bytes). IRQL:
   PASSIVE_LEVEL; no lock held. */
static NTSTATUS NTAPI EhciTakeDword(PWSTR ValueName, ULONG ValueType, PVOID ValueData,
                                ULONG ValueLength, PVOID Context, PVOID EntryContext)
{
    EHCI_TAKE *take = (EHCI_TAKE *)EntryContext;

    (void)ValueName;
    (void)Context;
    if (!(ValueType == REG_NONE && ValueLength == 0)) {
        take->Seen = TRUE;
    }
    if ((ValueType != REG_DWORD && ValueType != REG_BINARY) || ValueLength != sizeof(ULONG) ||
        ValueData == NULL) {
        return STATUS_SUCCESS;
    }
    take->Value = *(ULONG *)ValueData;
    take->Taken = TRUE;
    return STATUS_SUCCESS;
}

/* One value from one key: EHCI_Q_DWORD with *Out set when it is a REG_DWORD
   of four bytes, EHCI_Q_OTHER when it is there of another type (an empty
   REG_NONE is absent, as rdcuxhci.sys's reading has it), EHCI_Q_ABSENT
   otherwise. IRQL: PASSIVE_LEVEL; no lock held. */
#define EHCI_Q_ABSENT   0
#define EHCI_Q_DWORD    1
#define EHCI_Q_OTHER    2

static int EhciQueryValue(ULONG RelativeTo, PWSTR Path, const WCHAR *Name, ULONG *Out)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    EHCI_TAKE take;

    UsbMemSet(table, 0, sizeof(table));
    take.Taken = FALSE;
    take.Seen = FALSE;
    take.Value = 0;
    table[0].QueryRoutine = EhciTakeDword;
    table[0].Flags = RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
    table[0].Name = (PWSTR)Name;
    table[0].EntryContext = &take;
    (void)RtlQueryRegistryValues(RelativeTo, Path, table, NULL, NULL);
    if (take.Taken) {
        *Out = take.Value;
        return EHCI_Q_DWORD;
    }
    return take.Seen ? EHCI_Q_OTHER : EHCI_Q_ABSENT;
}

/* One REG_DWORD from one key; TRUE with *Out set when it is there. IRQL:
   PASSIVE_LEVEL; no lock held. */
static BOOLEAN EhciQueryDword(ULONG RelativeTo, PWSTR Path, const WCHAR *Name, ULONG *Out)
{
    return (BOOLEAN)(EhciQueryValue(RelativeTo, Path, Name, Out) == EHCI_Q_DWORD);
}

static RDCU_EHCI_U32 EhciConfigValues[RDCU_EHCI_SETTING_COUNT];
static RDCU_EHCI_U8 EhciConfigPresent[RDCU_EHCI_SETTING_COUNT];
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
ULONG RdcuEhciQemuTakeOverHold;
#endif

/* rdcu_ehci.h: the settings, read again at a controller's start: each from
   the controller's driver key when it is there, else from the key for
   every controller at once that rdcuxhci.sys reads (roadmap question 173,
   answered (a): the driver key, then that key), but the logging level,
   read the other way round, as rdcuxhci.sys reads it (design record
   0064, section 9.3). Pdo is the starting
   controller's; the last start's driver key stands for the next tables.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
void RdcuEhciOsReadConfig(PDEVICE_OBJECT Pdo)
{
    HANDLE key = NULL;
    BOOLEAN haveKey;
    int k;

    haveKey = (BOOLEAN)NT_SUCCESS(IoOpenDeviceRegistryKey(Pdo, PLUGPLAY_REGKEY_DRIVER, KEY_READ, &key));
    for (k = 0; k < RDCU_EHCI_SETTING_COUNT; k++) {
        ULONG v = 0;

        EhciConfigPresent[k] = 0;
        /* The logging level, row RDCU_EHCI_ROW_LOG, is read as rdcuxhci.sys
           reads it, the key for every controller first (design record 0064,
           section 9.3, question 1639); the other rows the driver key first. */
        if (k == RDCU_EHCI_ROW_LOG) {
            /* a machine-wide value there in any type is in force, as
               rdcuxhci.sys reads it: one not a DWORD gives the default */
            int m = EhciQueryValue(RTL_REGISTRY_SERVICES, (PWSTR)EHCI_MACHINE_KEY, EhciConfigNames[k], &v);
            if (m == EHCI_Q_DWORD ||
                (m == EHCI_Q_ABSENT && haveKey &&
                 EhciQueryDword(RTL_REGISTRY_HANDLE, (PWSTR)key, EhciConfigNames[k], &v))) {
                EhciConfigValues[k] = v;
                EhciConfigPresent[k] = 1;
            }
        } else if (
                   ((haveKey && EhciQueryDword(RTL_REGISTRY_HANDLE, (PWSTR)key, EhciConfigNames[k], &v)) ||
                    EhciQueryDword(RTL_REGISTRY_SERVICES, (PWSTR)EHCI_MACHINE_KEY, EhciConfigNames[k], &v))) {
            EhciConfigValues[k] = v;
            EhciConfigPresent[k] = 1;
        }
    }
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    /* Record 0081: rigs supply this test value, never an installation INF.
       The caller snapshots it per FDO before leaving the gate. */
    RdcuEhciQemuTakeOverHold = 0;
    if (!(haveKey && EhciQueryDword(RTL_REGISTRY_HANDLE, (PWSTR)key,
                                    L"RdcUsbQemuTakeOverHold", &RdcuEhciQemuTakeOverHold))) {
        (void)EhciQueryDword(RTL_REGISTRY_SERVICES, (PWSTR)EHCI_MACHINE_KEY,
                             L"RdcUsbQemuTakeOverHold", &RdcuEhciQemuTakeOverHold);
    }
#endif
    if (haveKey) {
        ZwClose(key);
    }
}

/* rdcu_ehci.h: one setting as last read, Default where it is absent (the
   host's own: RdcUsbDisableControllers, rdc-usb-core record 0056, section
   6.2). IRQL: any; the core's mutex held. */
ULONG RdcuEhciOsSetting(const char *Name, ULONG Default)
{
    return RdcuEhciSettingAnswer(Name, Default, EhciConfigValues, EhciConfigPresent);
}

/* The installer's RdcUsbEhciSystemOwn value (record 0015, section 6.4,
   "Both families"; question 1778): the installer's reading, written at each
   of its runs into this driver's service key, Services\rdcuehci, of whether
   the system INF names PCI\CC_0C0320 with the service usbehci. Read once at
   a controller's start; where it is 1, logged once at error level, naming
   the service pack's driver (usbehci). The other checks of section 6.4's
   "What the driver does" (the usbehci service key and its ImagePath, the
   usbehci.sys file, NUSB's keys, the companions' bindings) are not written
   (question 1778 (b)); the value alone is. IRQL: PASSIVE_LEVEL; the core's
   mutex held. */
void RdcuEhciOsReadOwn(void)
{
    static int OwnLogged = 0;
    ULONG v = 0;
    int present;

    present = EhciQueryDword(RTL_REGISTRY_SERVICES, L"rdcuehci",
                             L"RdcUsbEhciSystemOwn", &v);
    if (RdcuEhciSystemOwnLog(v, (RDCU_EHCI_U8)(present != 0), OwnLogged)) {
        OwnLogged = 1;
        UsbLog(LOG_ERR, "the system's own EHCI driver (usbehci) is now "
               "installed: the installer's reading says the system INF "
               "names PCI\\CC_0C0320\n");
    }
}

/* The indices and states of rdcu_ehci_pure.h's table are the contract's. */
OS_ASSERT(EhciSetCount, RDCU_EHCI_SET_COUNT == RDCU_SET_COUNT);
OS_ASSERT(EhciSetXhciTimeout, RDCU_EHCI_SET_XHCI_TIMEOUT == RDCU_SET_XHCI_COMMAND_TIMEOUT_MS);
OS_ASSERT(EhciSetOhciOut, RDCU_EHCI_SET_OHCI_OUT == RDCU_SET_OHCI_OUT_PACKETS);
OS_ASSERT(EhciSetDebug, RDCU_EHCI_SET_DEBUG == RDCU_SET_DEBUG_LEVEL);
OS_ASSERT(EhciSetMtt, RDCU_EHCI_SET_MTT == RDCU_SET_HUB_MULTI_TT);
OS_ASSERT(EhciSetUsb3, RDCU_EHCI_SET_USB3 == RDCU_SET_USB3_HUBS);
OS_ASSERT(EhciSetVendor, RDCU_EHCI_SET_VENDOR == RDCU_SET_VENDOR_CONFIG);
OS_ASSERT(EhciSetSmbus, RDCU_EHCI_SET_SMBUS == RDCU_SET_AMD_SMBUS_REV);
OS_ASSERT(EhciSetMaxBus, RDCU_EHCI_SET_MAX_BUS == RDCU_SET_MAX_PCI_BUS);
OS_ASSERT(EhciSetAbsent, RDCU_EHCI_SET_ABSENT == RDCU_SET_ABSENT);
OS_ASSERT(EhciSetFound, RDCU_EHCI_SET_FOUND == RDCU_SET_FOUND);
OS_ASSERT(EhciSetSmbusDefault, RDCU_EHCI_SMBUS_UNKNOWN == RDCU_SET_AMD_SMBUS_REV_DEFAULT);

/* rdcu_ehci.h: a starting controller's table of RDCU_START.Settings from
   the settings as last read, every entry of the core's table given, an
   absent one with the default the interim seam's core gave at its call
   (RdcuEhciStartSettings), and RdcUsbAmdSmbusRev answered from the
   machine (EhciSmbusAnswer). IRQL: PASSIVE_LEVEL; the core's mutex held. */
void RdcuEhciOsStartSettings(struct RdcuHost *Host)
{
    RDCU_EHCI_U32 v[RDCU_EHCI_SET_COUNT];
    RDCU_EHCI_U8 st[RDCU_EHCI_SET_COUNT];
    ULONG k;

    RdcuEhciStartSettings(EhciConfigValues, EhciConfigPresent, EhciSmbusAnswer(RDCU_SET_AMD_SMBUS_REV_DEFAULT), v,
                          st);
    for (k = 0; k < RDCU_SET_COUNT; k++) {
        Host->Settings[k].Id = k;
        Host->Settings[k].Value = v[k];
        Host->Settings[k].State = st[k];
    }
    /* the transport's inputs, this controller's from its start on (design
       record 0079, section 2): absent, 1 each, as rdcuxhci.sys has them */
    Host->XportFlags = RdcuEhciXportFlags(
        RdcuEhciSettingAnswer("RdcUsbForceBulkOnly", 1, EhciConfigValues, EhciConfigPresent),
        RdcuEhciSettingAnswer("RdcUsbBulkOnlyOwnId", 1, EhciConfigValues, EhciConfigPresent));
}

/* The host's own state, first in DriverEntry. IRQL: PASSIVE_LEVEL; no lock
   held. */
int RdcuEhciOsInit(void)
{
    ULONG tick;

    KeInitializeSpinLock(&TimeLock);
    KeInitializeSpinLock(&LogLock);
    KeInitializeSpinLock(&DmaLock);
    KeInitializeSpinLock(&OwnedLock);
    KeInitializeEvent(&RdcuEhciWorkerEvent, SynchronizationEvent, FALSE);
    /* The tick count's low part only: KeTickCount is a variable, read
       through the import slot that holds its address, as the kit's
       KeQueryTickCount reads it on x86; the low ULONG comes first in its
       KSYSTEM_TIME, and the function KeQueryTickCount is registered by no
       Windows 98 (wdm9x.csv), so it is not called. */
    tick = **(volatile ULONG **)&KeTickCount;
    return RdcuClockInit(&Clock, tick, KeQueryTimeIncrement());
}

/* ------------------------------------------------------------------ */
/* Memory                                                               */
/* ------------------------------------------------------------------ */

/* Zeroed, nonpaged. IRQL: <= DISPATCH_LEVEL (work and deferred context);
   no lock of the contract held. */
void *RdcuSvcMemAlloc(RDCU_SIZE Size)
{
    void *p = ExAllocatePoolWithTag(NonPagedPool, Size ? (ULONG)Size : 1, RDCU_EHCI_TAG);

    if (p != NULL) {
        UsbMemSet(p, 0, (ULONG)Size);
    }
    return p;
}

/* IRQL: <= DISPATCH_LEVEL; no lock of the contract held. */
void RdcuSvcMemFree(void *Ptr)
{
    if (Ptr != NULL) {
        ExFreePool(Ptr);
    }
}

typedef struct _EHCI_DMA_BLOCK {
    struct _EHCI_DMA_BLOCK *Next;
    struct RdcuHost *Host;
    void   *Va;                         /* what the core was given */
    void   *Base;                       /* what MmAllocateContiguousMemory gave */
} EHCI_DMA_BLOCK;

static EHCI_DMA_BLOCK *DmaBlocks;
static ULONG DmaCount;
/* Set when a controller could not be proven halted: every block is then
   kept for the rest of the run (rdc-usb-core record 0015), the device
   layer's buffers too (RdcuEhciDmaKept). */
static BOOLEAN DmaKeep;

/* Whether Size bytes at device address Pa meet the alignment and the
   boundary (each a power of two). IRQL: any. */
static BOOLEAN DmaFits(ULONG Pa, ULONG Size, ULONG Align, ULONG Boundary)
{
    if ((Pa & (Align - 1)) != 0) {
        return FALSE;
    }
    return (BOOLEAN)(Boundary == 0 || ((Pa ^ (Pa + Size - 1)) & ~(Boundary - 1)) == 0);
}

/* Contiguous, below 4 GB, zeroed, aligned to Align and within Boundary
   (each a power of two, a page at least: rdcuhost.h). A whole number of
   pages is asked first, which the kernel gives page-aligned; where that
   does not meet the alignment or the boundary, a block larger by the
   greater of the two is asked and the first address in it that meets
   both is given. IRQL: <= DISPATCH_LEVEL (MmAllocateContiguousMemory's);
   no lock of the contract held. */
void *RdcuSvcDmaAlloc(RDCU_HOST *Host, RDCU_SIZE Size, RDCU_SIZE Align, RDCU_SIZE Boundary,
                      RDCU_DEVADDR *DevAddr)
{
    PHYSICAL_ADDRESS high;
    PHYSICAL_ADDRESS pa;
    EHCI_DMA_BLOCK *b;
    ULONG size = ((ULONG)Size + 4095UL) & ~4095UL;
    ULONG align = (Align > 4096) ? (ULONG)Align : 4096UL;
    ULONG boundary = (ULONG)Boundary;
    ULONG extra;
    ULONG at;
    KIRQL old;
    void *p;
    int pass;

    if (Size == 0 || (boundary != 0 && (ULONG)Size > boundary)) {
        return NULL;
    }
    high.LowPart = 0xFFFFFFFFUL;
    high.HighPart = 0;
    for (pass = 0; pass < 2; pass++) {
        extra = (pass == 0) ? 0 : ((align > boundary) ? align : boundary);
        p = MmAllocateContiguousMemory(size + extra, high);
        if (p == NULL) {
            continue;
        }
        pa = MmGetPhysicalAddress(p);
        if (pa.HighPart != 0) {
            MmFreeContiguousMemory(p);
            continue;
        }
        for (at = 0; at <= extra; at += 4096UL) {
            if (DmaFits(pa.LowPart + at, (ULONG)Size, align, boundary)) {
                break;
            }
        }
        if (at > extra) {
            MmFreeContiguousMemory(p);
            continue;
        }
        b = (EHCI_DMA_BLOCK *)ExAllocatePoolWithTag(NonPagedPool, sizeof(EHCI_DMA_BLOCK), RDCU_EHCI_TAG);
        if (b == NULL) {
            MmFreeContiguousMemory(p);
            break;
        }
        UsbMemSet(p, 0, size + extra);
        b->Host = Host;
        b->Base = p;
        b->Va = (UCHAR *)p + at;
        *DevAddr = pa.LowPart + at;
        KeAcquireSpinLock(&DmaLock, &old);
        b->Next = DmaBlocks;
        DmaBlocks = b;
        DmaCount++;
        KeReleaseSpinLock(&DmaLock, old);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        UsbLog(LOG_INFO, "g3.dma alloc %p bus %08x bytes %u\n",
               b->Va, (ULONG)*DevAddr, (ULONG)size);
#endif
        return b->Va;
    }
    UsbLog(LOG_ERR, "contiguous allocation of %u bytes failed\n", (ULONG)Size);
    return NULL;
}

/* A block given back is freed unless the memory is kept. IRQL:
   PASSIVE_LEVEL (MmFreeContiguousMemory's); no lock held. */
void RdcuSvcDmaFree(RDCU_HOST *Host, void *Ptr, RDCU_SIZE Size)
{
    EHCI_DMA_BLOCK **pp;
    EHCI_DMA_BLOCK *b = NULL;
    KIRQL old;

    (void)Size;
    if (Ptr == NULL || DmaKeep || Host->DmaKept) {
        return;
    }
    KeAcquireSpinLock(&DmaLock, &old);
    for (pp = &DmaBlocks; *pp != NULL; pp = &(*pp)->Next) {
        if ((*pp)->Va == Ptr) {
            b = *pp;
            *pp = b->Next;
            DmaCount--;
            break;
        }
    }
    KeReleaseSpinLock(&DmaLock, old);
    if (b != NULL) {
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        UsbLog(LOG_INFO, "g3.dma free %p\n", b->Va);
#endif
        MmFreeContiguousMemory(b->Base);
        ExFreePool(b);
    }
}

/* The controller's halt was not proven: no block is freed for the rest of
   the run, nor any of the device layer's buffers (record 0015). IRQL: any;
   no lock held. */
void RdcuSvcDmaKeep(RDCU_HOST *Host)
{
    Host->DmaKept = TRUE;
    DmaKeep = TRUE;
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    UsbLog(LOG_INFO, "g3.dma keep\n");
#endif
    UsbLog(LOG_ERR, "%02x:%02x.%u: its halt not proven: the core's memory is kept until Windows restarts\n",
           Host->Bus, Host->Dev, Host->Fn);
}

/* rdcu_ehci.h: a controller kept its memory. IRQL: <= DISPATCH_LEVEL; no
   lock held. */
void RdcuEhciDmaKeepForever(void)
{
    DmaKeep = TRUE;
}

/* Whether the memory is kept: the device layer's transfer buffers are not
   freed either (usbdi.c, BufRefill). IRQL: any; no lock held. */
BOOLEAN RdcuEhciDmaKept(void)
{
    return DmaKeep;
}

/* Gives back every block still listed, once every controller has stopped
   and given its memory back (the unload); none when the memory is kept.
   Returns how many it gave back. IRQL: PASSIVE_LEVEL; no lock held. */
ULONG RdcuEhciDmaFreeAll(void)
{
    EHCI_DMA_BLOCK *b;
    ULONG n = 0;
    KIRQL old;

    if (DmaKeep) {
        return 0;
    }
    KeAcquireSpinLock(&DmaLock, &old);
    b = DmaBlocks;
    DmaBlocks = NULL;
    DmaCount = 0;
    KeReleaseSpinLock(&DmaLock, old);
    while (b != NULL) {
        EHCI_DMA_BLOCK *next = b->Next;
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
        UsbLog(LOG_INFO, "g3.dma free %p\n", b->Va);
#endif
        MmFreeContiguousMemory(b->Base);
        ExFreePool(b);
        b = next;
        n++;
    }
    return n;
}

/* ------------------------------------------------------------------ */
/* Time                                                                 */
/* ------------------------------------------------------------------ */

/* IRQL: any; no lock held. */
void RdcuSvcStall(RDCU_U32 Us)
{
    while (Us > 50) {
        KeStallExecutionProcessor(50);
        Us -= 50;
    }
    if (Us != 0) {
        KeStallExecutionProcessor(Us);
    }
}

/* Elapsed milliseconds from the tick count (record 0015, section 3.3), not
   the adjustable time of day: KeQueryTimeIncrement's resolution, 10 to
   16 ms, stated at the start (RDCU_START.ClockResolutionMs). IRQL: <=
   DISPATCH_LEVEL; the controller lock may be held (TimeLock is taken after
   it, never before). */
RDCU_U32 RdcuSvcClockMs(void)
{
    KIRQL old;
    ULONG ms;

    KeAcquireSpinLock(&TimeLock, &old);
    ms = RdcuClockAt(&Clock, **(volatile ULONG **)&KeTickCount);
    KeReleaseSpinLock(&TimeLock, old);
    return ms;
}

/* rdcu_ehci.h: the clock's resolution for RDCU_START, the tick's length
   in whole milliseconds rounded up (RdcuClockStep). IRQL: any; no
   lock held or taken; init is complete before publication. */
ULONG RdcuEhciClockResolutionMs(void)
{
    return RdcuClockStep(&Clock);
}

/* One slice of a wait, at most 10 ms given up, then every running
   controller's deferred entry run (question 1352). IRQL: PASSIVE_LEVEL; no
   lock of the contract held. */
static void WaitSlice(ULONG Ms)
{
    LARGE_INTEGER t;

    if (Ms > 10) {
        Ms = 10;
    }
    t.QuadPart = -(LONGLONG)(LONG)(Ms * 10000UL);
    (void)KeDelayExecutionThread(KernelMode, FALSE, &t);
    RdcuEhciPollAll();
}

/* The cancel word read: one aligned 32-bit read, whole on x86. IRQL:
   any. */
RDCU_U32 RdcuSvcWaitCancelled(RDCU_HOST *Host)
{
    return (RDCU_U32)Host->Cancel;
}

/* Set once; gone replaces stopping, never the other way (rdcuhost.h). The
   waits read it at each slice, so a wait ends within 10 ms of it. IRQL:
   any. */
void RdcuSvcWaitCancel(RDCU_HOST *Host, RDCU_U32 Reason)
{
    LONG old;

    do {
        old = Host->Cancel;
        if ((ULONG)old >= Reason) {
            return;
        }
    } while (InterlockedCompareExchange((PLONG)&Host->Cancel, (LONG)Reason, old) != old);
    KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
}

/* The sleep, in slices of at most 10 ms, the controllers' deferred entries
   run after each (WaitSlice) and the cancel word read before each, until
   the clock has advanced by Ms and one step of its resolution: a kernel
   delay may end before its time (it is rounded to the system's tick), so
   the slices are not counted; the clock, whose difference of two readings
   is within one step of the real time (RdcuSvcClockMs), is read instead,
   and a minimum is never reported elapsed early. Above PASSIVE_LEVEL it
   stalls the whole of it in steps of 100 us, as the seam's did. IRQL: <=
   DISPATCH_LEVEL (work context); no lock held. */
RDCU_U32 RdcuSvcSleep(RDCU_HOST *Host, RDCU_U32 Ms)
{
    ULONG start;
    ULONG need;
    ULONG n;

    if (KeGetCurrentIrql() > PASSIVE_LEVEL) {
        for (n = 0; n < Ms; n++) {
            ULONG k;

            for (k = 0; k < 10; k++) {
                if (RdcuSvcWaitCancelled(Host) != RDCU_CANCEL_NONE) {
                    return RDCU_WAIT_CANCELLED;
                }
                RdcuSvcStall(100);
            }
        }
        return (RdcuSvcWaitCancelled(Host) != RDCU_CANCEL_NONE) ? RDCU_WAIT_CANCELLED : RDCU_WAIT_ELAPSED;
    }
    start = RdcuSvcClockMs();
    need = (Ms == 0) ? 0 : Ms + RdcuClockStep(&Clock);
    for (;;) {
        ULONG elapsed;

        if (RdcuSvcWaitCancelled(Host) != RDCU_CANCEL_NONE) {
            return RDCU_WAIT_CANCELLED;
        }
        elapsed = RdcuSvcClockMs() - start;
        if (elapsed >= need) {
            return RDCU_WAIT_ELAPSED;
        }
        WaitSlice(need - elapsed);
    }
}

/* ------------------------------------------------------------------ */
/* PCI configuration space                                              */
/* ------------------------------------------------------------------ */

#define EHCI_OWNED_MAX  RDCU_EHCI_HC_MAX

/* The controller types are the core's (rdcu_ehci_pure.h; design record
   0052, section 5.8). */
OS_ASSERT(EhciTypeUhciIsTheCores, RDCU_EHCI_HC_UHCI == HC_UHCI);
OS_ASSERT(EhciTypeOhciIsTheCores, RDCU_EHCI_HC_OHCI == HC_OHCI);
OS_ASSERT(EhciTypeEhciIsTheCores, RDCU_EHCI_HC_EHCI == HC_EHCI);

/* The table of the controllers whose port windows the core may reach
   (rdcu_ehci_pure.h), each row's window kind in it, and beside it each
   row's length for the port I/O's gate. Under OwnedLock. */
OS_ASSERT(EhciOwnedRowsAreTheCores, RDCU_EHCI_OWNED_MAX == EHCI_OWNED_MAX);

static RDCU_EHCI_OWNED Owned;
static ULONG OwnedLen[EHCI_OWNED_MAX];

/* A started controller joins the table, with its window's kind
   (RDCU_WINDOW_MEMORY or RDCU_WINDOW_IO); its row + 1, or 0 when the table is
   full. IRQL: <= DISPATCH_LEVEL; no lock held. */
ULONG RdcuEhciOwnedJoin(ULONG Raw, ULONG Len, PHYSICAL_ADDRESS Translated, ULONG Kind)
{
    KIRQL old;
    ULONG slot;

    (void)Translated;
    KeAcquireSpinLock(&OwnedLock, &old);
    slot = RdcuEhciOwnedAddKind(&Owned, Raw, Kind);
    if (slot != 0) {
        OwnedLen[slot - 1] = Len;
    }
    KeReleaseSpinLock(&OwnedLock, old);
    return slot;
}

/* Its FDO stopping: the controller stays reachable until RdcuEhciOwnedSweepAll,
   after the core's stop. IRQL: <= DISPATCH_LEVEL; no lock held. */
void RdcuEhciOwnedLeaveSlot(ULONG Slot)
{
    KIRQL old;

    KeAcquireSpinLock(&OwnedLock, &old);
    RdcuEhciOwnedLeave(&Owned, Slot);
    KeReleaseSpinLock(&OwnedLock, old);
}

/* The leaving controllers hidden, once the core has stopped and fenced
   them. IRQL: <= DISPATCH_LEVEL; no lock held. */
void RdcuEhciOwnedSweepAll(void)
{
    KIRQL old;

    KeAcquireSpinLock(&OwnedLock, &old);
    RdcuEhciOwnedSweep(&Owned);
    KeReleaseSpinLock(&OwnedLock, old);
}

/* Up to 256 bytes of a function's header through the HAL, from offset 0 as
   HalGetBusData reads (HalGetBusDataByOffset is registered by no Windows 98:
   wdm9x.csv); the bytes read, 0 for a bus that is not there and fewer than
   asked for a function that is not. IRQL: <= DISPATCH_LEVEL; no lock held. */
static ULONG RawRead(UCHAR Bus, UCHAR Dev, UCHAR Fn, UCHAR *Buf, ULONG Len)
{
    PCI_SLOT_NUMBER slot;

    slot.u.AsULONG = 0;
    slot.u.bits.DeviceNumber = Dev;
    slot.u.bits.FunctionNumber = Fn;
    return HalGetBusData(PCIConfiguration, Bus, slot.u.AsULONG, Buf, Len);
}

/* The bus the scan for the SMBus function goes up to: the contract's
   default for RdcUsbMaxPciBus, the bus the interim seam's core searched
   to. */
#define EHCI_SMBUS_MAX_BUS  RDCU_SET_MAX_PCI_BUS_DEFAULT

/* RdcuEhciSmbusRev's and RdcuEhciFindController's read: a header from
   offset 0 through the HAL.
   IRQL: <= DISPATCH_LEVEL; no lock held. */
static RDCU_EHCI_U32 SmbusRead(void *Ctx, RDCU_EHCI_U32 Bus, RDCU_EHCI_U32 Dev,
                               RDCU_EHCI_U32 Fn, RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 Len)
{
    (void)Ctx;
    return RawRead((UCHAR)Bus, (UCHAR)Dev, (UCHAR)Fn, Buf, Len);
}

static BOOLEAN SmbusKnown;
static ULONG SmbusRev;

/* The answer to the EHCI core's RdcUsbAmdSmbusRev (rdc-usb-core record
   0040, section 3; record 0015, section 3.5): the revision of the first
   SMBus function 1002:4385, 0 when the machine has none, read by this
   host through the HAL from the machine's own configuration space.
   Read at the first ask and kept for the run: the function is part of the
   chipset and does not come or go. When the system cannot tell, the
   setting's default is given, and the core's own read of the function
   (RdcuSvcPciReadAt, which this host does not route) then finds nothing
   and the fix is not made, as before the answer. Not read from the
   registry, so no user value makes or withholds the fix (question 265).
   IRQL: <= DISPATCH_LEVEL; no lock held (asked at a start, under the
   core's mutex, so two asks never race). */
static ULONG EhciSmbusAnswer(ULONG Default)
{
    if (!SmbusKnown) {
        SmbusRev = RdcuEhciSmbusRev(SmbusRead, NULL, EHCI_SMBUS_MAX_BUS);
        SmbusKnown = TRUE;
        if (SmbusRev == RDCU_EHCI_SMBUS_UNKNOWN) {
            UsbLog(LOG_INFO, "the SMBus function's revision cannot be read; the core's scan stands\n");
        }
    }
    return (SmbusRev == RDCU_EHCI_SMBUS_UNKNOWN) ? Default : SmbusRev;
}

/* The bus the search for an FDO's own function goes up to: the default
   of RdcUsbMaxPciBus, as for the SMBus function above. */
#define EHCI_LOCATE_MAX_BUS RDCU_SET_MAX_PCI_BUS_DEFAULT

/* rdcu_ehci.h: the bus, device and function of the UHCI, OHCI or EHCI
   controller whose window of kind Kind is at the bus address Raw, and its
   type, read by this host through the HAL from the machine's configuration
   space (RdcuEhciFindHc; design record 0052, section 5.8), for the
   controller's RDCU_PCI_ID and its configuration services. FALSE when no
   such function is found. IRQL: PASSIVE_LEVEL (it reads up to the whole
   bus range); no lock held. */
BOOLEAN RdcuEhciLocate(ULONG Raw, ULONG Kind, UCHAR *Bus, UCHAR *Dev, UCHAR *Fn, ULONG *Type)
{
    RDCU_EHCI_U32 b, d, f, cls;

    if (!RdcuEhciFindHc(SmbusRead, NULL, EHCI_LOCATE_MAX_BUS, Raw, Kind, &b, &d, &f, &cls)) {
        return FALSE;
    }
    *Bus = (UCHAR)b;
    *Dev = (UCHAR)d;
    *Fn = (UCHAR)f;
    *Type = RdcuEhciHcType(cls);
    return TRUE;
}

/* rdcu_ehci.h: a header through the HAL, from offset 0, the bytes read.
   IRQL: <= DISPATCH_LEVEL; no lock held. */
ULONG RdcuEhciCfgHeader(UCHAR Bus, UCHAR Dev, UCHAR Fn, UCHAR *Buf, ULONG Len)
{
    return RawRead(Bus, Dev, Fn, Buf, Len);
}

/* The controller's own configuration space, Length bytes at Offset, read
   as its whole header from offset 0 (RawRead); *Moved the bytes that
   came. A function that is not there (all ones in its identity) or a read
   short of the whole length zeroes the buffer and answers RDCU_E_IO or
   RDCU_E_SHORT (rdcuhost.h). IRQL: <= DISPATCH_LEVEL (work context); no
   lock held. */
RDCU_STATUS RdcuSvcPciRead(RDCU_HOST *Host, RDCU_U32 Offset, void *Buffer, RDCU_U32 Length,
                           RDCU_U32 *Moved)
{
    UCHAR hdr[256];
    ULONG got;

    *Moved = 0;
    if (Length == 0 || Offset >= sizeof(hdr) || Length > sizeof(hdr) - Offset) {
        UsbMemSet(Buffer, 0, Length);
        return RDCU_E_PARAM;
    }
    /* the identity's four bytes at least, whatever is asked */
    got = RawRead(Host->Bus, Host->Dev, Host->Fn, hdr, (Offset + Length > 4) ? Offset + Length : 4);
    if (got < 4 || (hdr[0] == 0xFF && hdr[1] == 0xFF)) {
        UsbMemSet(Buffer, 0, Length);
        return RDCU_E_IO;
    }
    if (got < Offset + Length) {
        UsbMemSet(Buffer, 0, Length);
        *Moved = (got > Offset) ? got - Offset : 0;
        return RDCU_E_SHORT;
    }
    UsbMemCpy(Buffer, hdr + Offset, Length);
    *Moved = Length;
    return RDCU_OK;
}

#if RDCU_CONTRACT_MINOR < 37
#error EHCI PCI writes require host contract 0.37 or later
#endif

#define EHCI_PCI_WAIT_MS 100UL
typedef struct _EHCI_PCI_WRITE {
    KEVENT Done;
    LONG Refs;
    PRDCU_EHCI_EXT Fdo;
    PDEVICE_OBJECT Pdo;
    UCHAR Buffer[256];
} EHCI_PCI_WRITE;

/* The caller and the completion each drop one reference. IRQL:
   <= DISPATCH_LEVEL; no spin lock held. */
static void PciWriteRelease(EHCI_PCI_WRITE *Write, PIRP Irp)
{
    if (InterlockedDecrement(&Write->Refs) == 0) {
        IoFreeIrp(Irp);
        ObDereferenceObject(Write->Pdo);
        ObDereferenceObject(Write->Fdo->Self);
        ExFreePool(Write);
        InterlockedDecrement(&RdcuEhciJobs);
    }
}

/* The PDO has finished with the buffer. Keep the I/O manager out of
   disposal of the IRP. IRQL: <= DISPATCH_LEVEL; no spin lock held. */
static NTSTATUS NTAPI PciWriteDone(PDEVICE_OBJECT Pdo, PIRP Irp, PVOID Context)
{
    EHCI_PCI_WRITE *write = (EHCI_PCI_WRITE *)Context;

    (void)Pdo;
    InterlockedExchange(&write->Fdo->PciWriteActive, 0);
    KeSetEvent(&write->Done, 0, FALSE);
    PciWriteRelease(write, Irp);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* Win9x can return early with the event unsatisfied. Yield between
   retries and recompute the remaining budget. IRQL: PASSIVE_LEVEL;
   CoreMutex may be held, no spin lock held. */
static BOOLEAN PciWriteWait(PKEVENT Done)
{
    ULONG start = RdcuSvcClockMs();

    for (;;) {
        LARGE_INTEGER due;
        ULONG elapsed = RdcuSvcClockMs() - start;
        ULONG left = elapsed < EHCI_PCI_WAIT_MS ? EHCI_PCI_WAIT_MS - elapsed : 0;
        NTSTATUS status;

        due.QuadPart = -(LONGLONG)(left * 10000UL);
        status = KeWaitForSingleObject(Done, Executive, KernelMode, FALSE, &due);
        if (status == STATUS_SUCCESS) {
            return TRUE;
        }
        if (status == STATUS_TIMEOUT || left == 0) {
            return FALSE;
        }
        due.QuadPart = -10000;
        (void)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}

/* 98 SE and Me's HAL write is a stub (record 0112). Copy the buffer
   because the PDO can complete after our wait expires. IRQL:
   PASSIVE_LEVEL; CoreMutex may be held, no spin lock held. */
static RDCU_STATUS PciWrite9x(PRDCU_EHCI_EXT Fdo, ULONG Offset, const void *Buffer,
                             ULONG Length, RDCU_U32 *Moved)
{
    EHCI_PCI_WRITE *write;
    NTSTATUS status;
    PIRP irp;
    PIO_STACK_LOCATION next;
    ULONG_PTR count;

    *Moved = 0;
    if (KeGetCurrentIrql() != PASSIVE_LEVEL) {
        return RDCU_E_REFUSED;
    }
    if (Buffer == NULL || Length == 0 || Offset >= 256 || Length > 256 - Offset) {
        return RDCU_E_PARAM;
    }
    if (InterlockedExchange(&Fdo->PciWriteActive, 1) != 0) {
        return RDCU_E_BUSY;
    }
    write = (EHCI_PCI_WRITE *)ExAllocatePoolWithTag(NonPagedPool, sizeof(*write), RDCU_EHCI_TAG);
    if (write == NULL) {
        InterlockedExchange(&Fdo->PciWriteActive, 0);
        return RDCU_E_NOMEM;
    }
    irp = IoAllocateIrp(Fdo->Pdo->StackSize, FALSE);
    if (irp == NULL) {
        ExFreePool(write);
        InterlockedExchange(&Fdo->PciWriteActive, 0);
        return RDCU_E_NOMEM;
    }
    write->Fdo = Fdo;
    write->Pdo = Fdo->Pdo;
    write->Refs = 2;
    ObReferenceObject(Fdo->Self);
    ObReferenceObject(write->Pdo);
    InterlockedIncrement(&RdcuEhciJobs);
    UsbMemCpy(write->Buffer, Buffer, Length);
    KeInitializeEvent(&write->Done, NotificationEvent, FALSE);

    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    /* NTKERN leaves Information alone. A reported zero is a short write. */
    irp->IoStatus.Information = (ULONG_PTR)-1;
    next = IoGetNextIrpStackLocation(irp);
    next->MajorFunction = IRP_MJ_PNP;
    next->MinorFunction = IRP_MN_WRITE_CONFIG;
    next->Parameters.ReadWriteConfig.WhichSpace = PCI_WHICHSPACE_CONFIG;
    next->Parameters.ReadWriteConfig.Buffer = write->Buffer;
    next->Parameters.ReadWriteConfig.Offset = Offset;
    next->Parameters.ReadWriteConfig.Length = Length;
    /* The checked kit's IoSetCompletionRoutine adds a RtlAssert import. */
    next->CompletionRoutine = PciWriteDone;
    next->Context = write;
    next->Control = SL_INVOKE_ON_SUCCESS | SL_INVOKE_ON_ERROR | SL_INVOKE_ON_CANCEL;

    (void)IoCallDriver(write->Pdo, irp);
    if (!PciWriteWait(&write->Done)) {
        /* VMM lacks IoSetCompletionRoutineEx. A stuck PDO must not
           block unload in its drain or leave a callback into freed code. */
        RdcuEhciDriver->DriverUnload = NULL;
        PciWriteRelease(write, irp);
        return RDCU_E_TIMEOUT;
    }
    status = irp->IoStatus.Status;
    count = irp->IoStatus.Information;
    PciWriteRelease(write, irp);

    if (!NT_SUCCESS(status)) {
        return RDCU_E_IO;
    }
    if (count == (ULONG_PTR)-1) {
        return RDCU_E_PCI_UNCOUNTED;
    }
    if (count > Length) {
        return RDCU_E_IO;
    }
    *Moved = (RDCU_U32)count;
    return (count == Length) ? RDCU_OK : RDCU_E_SHORT;
}

/* The FDO's configuration space. IRQL: PASSIVE_LEVEL; CoreMutex may be
   held, no spin lock held. */
static RDCU_STATUS PciWrite(PRDCU_EHCI_EXT Fdo, UCHAR Bus, UCHAR Dev, UCHAR Fn,
                            ULONG Offset, const void *Buffer, ULONG Length,
                            RDCU_U32 *Moved)
{
    PCI_SLOT_NUMBER slot;
    ULONG n;

    if (RdcuPlatIsVmm() && Fdo->HcType == RDCU_EHCI_HC_EHCI) {
        return PciWrite9x(Fdo, Offset, Buffer, Length, Moved);
    }
    slot.u.AsULONG = 0;
    slot.u.bits.DeviceNumber = Dev;
    slot.u.bits.FunctionNumber = Fn;
    n = HalSetBusDataByOffset(PCIConfiguration, Bus, slot.u.AsULONG, (PVOID)Buffer, Offset, Length);
    *Moved = n;
    if (n == 0) {
        return RDCU_E_IO;
    }
    return (n < Length) ? RDCU_E_SHORT : RDCU_OK;
}

/* IRQL: PASSIVE_LEVEL; CoreMutex may be held, no spin lock held. */
RDCU_STATUS RdcuSvcPciWrite(RDCU_HOST *Host, RDCU_U32 Offset, const void *Buffer, RDCU_U32 Length,
                            RDCU_U32 *Moved)
{
    return PciWrite(Host->Fdo, Host->Bus, Host->Dev, Host->Fn, Offset, Buffer, Length, Moved);
}

/* The resume header check reads back the BAR and Command. IRQL:
   PASSIVE_LEVEL; CoreMutex held, no spin lock held. */
void RdcuEhciCfgWrite(PRDCU_EHCI_EXT Fdo, ULONG Off, ULONG Val, ULONG Size)
{
    RDCU_U32 moved;

    (void)PciWrite(Fdo, Fdo->PciBus, Fdo->PciDev, Fdo->PciFn, Off, &Val, Size, &moved);
}

/* Another function's configuration space: not routed. This host keeps
   every function but its controllers' from the core, as it did on the
   seam (question 266): the one the EHCI core asks for, the AMD SMBus
   function, it answers itself (RdcUsbAmdSmbusRev, EhciSmbusAnswer). IRQL:
   any. */
RDCU_STATUS RdcuSvcPciReadAt(RDCU_HOST *Host, RDCU_U32 Bus, RDCU_U32 Device, RDCU_U32 Function,
                             RDCU_U32 Offset, void *Buffer, RDCU_U32 Length, RDCU_U32 *Moved)
{
    (void)Host;
    (void)Bus;
    (void)Device;
    (void)Function;
    (void)Offset;
    UsbMemSet(Buffer, 0, Length);
    *Moved = 0;
    return RDCU_E_NOT_SUPPLIED;
}

/* 1 gone, 0 read into *Cmd, -1 nothing proven.
   IRQL: PASSIVE_LEVEL; no lock held. */
static int BusMasterRead(struct RdcuHost *Host, ULONG *Cmd)
{
    UCHAR hdr[8];
    ULONG got = RawRead(Host->Bus, Host->Dev, Host->Fn, hdr, sizeof(hdr));

    if (got == 0 || (got >= 2 && hdr[0] == 0xFF && hdr[1] == 0xFF)) {
        return 1;                           /* gone */
    }
    if (got < 6) {
        return -1;                          /* nothing proven */
    }
    *Cmd = (ULONG)hdr[4] | ((ULONG)hdr[5] << 8);
    return (*Cmd == 0xFFFFUL) ? 1 : 0;
}

/* Bus mastering off, bit 2 of the Command register (04h), as the retired
   NT host's ntos.c did it: RDCU_OK when the bit reads 0 after the write, or the function
   is gone (its identity and Command register read as all ones, or the bus
   gives nothing for it), provided no write remains unproven. IRQL:
   PASSIVE_LEVEL; no lock held. */
RDCU_STATUS RdcuSvcBusMasterOff(RDCU_HOST *Host)
{
    ULONG cmd = 0;
    RDCU_U32 moved;
    RDCU_STATUS status;
    int r;

    r = BusMasterRead(Host, &cmd);
    if (r != 0) {
        /* A timed-out PDO write may still change Command after this read. */
        if (r > 0 && RdcuPlatIsVmm() && Host->Fdo != NULL &&
            InterlockedCompareExchange(&Host->Fdo->PciWriteActive, 0, 0) != 0) {
            return RDCU_E_IO;
        }
        return (r > 0) ? RDCU_OK : RDCU_E_IO;
    }
    cmd &= ~0x0004UL;
    status = RdcuSvcPciWrite(Host, 0x04, &cmd, 2, &moved);
    /* A pending PDO write makes even a gone read insufficient. */
    if (status == RDCU_E_BUSY || status == RDCU_E_TIMEOUT) {
        return RDCU_E_IO;
    }
    r = BusMasterRead(Host, &cmd);
    if (r != 0) {
        return (r > 0) ? RDCU_OK : RDCU_E_IO;
    }
    return ((cmd & 0x0004UL) == 0) ? RDCU_OK : RDCU_E_IO;
}

/* ------------------------------------------------------------------ */
/* Port I/O                                                             */
/* ------------------------------------------------------------------ */

/* Port I/O, the UHCI core's registers (design record 0052, section 5.2), as
   the retired NT host's ntos.c made it: READ_PORT_* and WRITE_PORT_* on the port, for a
   port wholly inside the I/O window of a row the table holds as reachable
   (RdcuEhciPortInWindow); outside every such window a read answers all
   ones and a write writes nothing, and the first such access of the run
   is logged. The services take no host handle (rdcuhost.h), so the gate is
   the table of every controller's window. IRQL: <= DISPATCH_LEVEL
   (OwnedLock); the controller lock may be held. */
static LONG PortRefusedLogged;

/* Whether Size bytes at Port lie inside a reachable port row's window.
   IRQL: <= DISPATCH_LEVEL; takes and releases OwnedLock. */
static BOOLEAN PortOk(ULONG Port, ULONG Size)
{
    ULONG raws[EHCI_OWNED_MAX];
    RDCU_EHCI_U8 kinds[EHCI_OWNED_MAX];
    BOOLEAN ok;
    KIRQL old;

    KeAcquireSpinLock(&OwnedLock, &old);
    RdcuEhciOwnedReachableKinds(&Owned, raws, kinds);
    ok = (BOOLEAN)RdcuEhciPortInWindow(Port, Size, raws, OwnedLen, kinds, EHCI_OWNED_MAX);
    KeReleaseSpinLock(&OwnedLock, old);
    if (!ok && InterlockedExchange(&PortRefusedLogged, 1) == 0) {
        UsbLog(LOG_ERR, "port %04x (%u bytes) is in no started controller's window: not reached\n", Port, Size);
    }
    return ok;
}

/* IRQL: <= DISPATCH_LEVEL (PortOk); the controller lock may be held. */
RDCU_U8 RdcuSvcIoIn8(RDCU_U32 Port)
{
    return PortOk(Port, 1) ? READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)Port) : (UCHAR)0xFF;
}

/* IRQL: <= DISPATCH_LEVEL (PortOk); the controller lock may be held. */
RDCU_U16 RdcuSvcIoIn16(RDCU_U32 Port)
{
    return PortOk(Port, 2) ? READ_PORT_USHORT((PUSHORT)(ULONG_PTR)Port) : (USHORT)0xFFFF;
}

/* IRQL: <= DISPATCH_LEVEL (PortOk); the controller lock may be held. */
RDCU_U32 RdcuSvcIoIn32(RDCU_U32 Port)
{
    return PortOk(Port, 4) ? READ_PORT_ULONG((PULONG)(ULONG_PTR)Port) : 0xFFFFFFFFUL;
}

/* IRQL: <= DISPATCH_LEVEL (PortOk); the controller lock may be held. */
void RdcuSvcIoOut8(RDCU_U32 Port, RDCU_U8 Val)
{
    if (PortOk(Port, 1)) {
        WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)Port, Val);
    }
}

/* IRQL: <= DISPATCH_LEVEL (PortOk); the controller lock may be held. */
void RdcuSvcIoOut16(RDCU_U32 Port, RDCU_U16 Val)
{
    if (PortOk(Port, 2)) {
        WRITE_PORT_USHORT((PUSHORT)(ULONG_PTR)Port, Val);
    }
}

/* IRQL: <= DISPATCH_LEVEL (PortOk); the controller lock may be held. */
void RdcuSvcIoOut32(RDCU_U32 Port, RDCU_U32 Val)
{
    if (PortOk(Port, 4)) {
        WRITE_PORT_ULONG((PULONG)(ULONG_PTR)Port, Val);
    }
}

/* ------------------------------------------------------------------ */
/* The interrupt's exclusion, the atomic operations                     */
/* ------------------------------------------------------------------ */

/* This image connects no interrupt and switches no controller on
   (RDCU_IRQ_NONE), so there is no run of a handler to exclude and the call
   is direct (rdcuhost.h: "Where no interrupt is connected, fn is called
   directly"); the image's interrupt (record 0015, section 5.6) brings
   KeSynchronizeExecution. IRQL: <= DISPATCH_LEVEL; the controller lock may
   be held. */
RDCU_U32 RdcuSvcIrqSync(RDCU_HOST *Host, RDCU_IRQ_FN Fn, void *Context)
{
    (void)Host;
    return Fn(Context);
}

/* Never called: the core moves delivery to polling only from a live
   interrupt, and this image starts every controller polled. Logged, should
   it come. IRQL: any. */
void RdcuSvcDeliveryPolled(RDCU_HOST *Host)
{
    UsbLog(LOG_INFO, "%02x:%02x.%u: delivery polled\n", Host->Bus, Host->Dev, Host->Fn);
}

/* Windows 98 exports the increment and the decrement alone (rdcuhost.h, the
   atomic operations; record 0025 of rdc-usb-core); each is a full barrier
   on x86. IRQL: any; any lock of the contract held or none. */
RDCU_U32 RdcuSvcAtomicAdd(volatile RDCU_U32 *P, RDCU_I32 Delta)
{
    if (Delta > 0) {
        return (RDCU_U32)InterlockedIncrement((PLONG)P);
    }
    return (RDCU_U32)InterlockedDecrement((PLONG)P);
}

/* IRQL: any; any lock of the contract held or none. */
RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *P, RDCU_U32 Value)
{
    return (RDCU_U32)InterlockedExchange((PLONG)P, (LONG)Value);
}

/* ------------------------------------------------------------------ */
/* The lock and events                                                  */
/* ------------------------------------------------------------------ */

/* IRQL: <= DISPATCH_LEVEL; returns at DISPATCH_LEVEL holding the lock. */
RDCU_TOKEN RdcuSvcCtlLock(RDCU_HOST *Host)
{
    KIRQL old;

    KeAcquireSpinLock(&Host->Lock, &old);
    return (RDCU_TOKEN)old;
}

/* IRQL: DISPATCH_LEVEL, the lock held. */
void RdcuSvcCtlUnlock(RDCU_HOST *Host, RDCU_TOKEN Token)
{
    KeReleaseSpinLock(&Host->Lock, (KIRQL)Token);
}

/* This host's event in the core's opaque storage (rdcuhost.h); the compile
   stops if it does not fit. The waits poll it (RdcuSvcEventWait), so the
   kernel event is a wake for a waiter, and Signaled is the state. */
typedef struct _EHCI_EVENT {
    KEVENT          Event;
    volatile LONG   Signaled;
    ULONG           Kind;               /* RDCU_EVENT_* */
} EHCI_EVENT;

typedef struct _EHCI_EVENT_PROBE {
    char            c;
    EHCI_EVENT      t;
} EHCI_EVENT_PROBE;

typedef struct _RDCU_EVENT_PROBE {
    char            c;
    RDCU_EVENT      t;
} RDCU_EVENT_PROBE;

OS_ASSERT(EhciEventFitsInSize, sizeof(EHCI_EVENT) <= sizeof(RDCU_EVENT));
OS_ASSERT(EhciEventFitsInAlignment, OS_OFFSET(EHCI_EVENT_PROBE, t) <= OS_OFFSET(RDCU_EVENT_PROBE, t));

/* IRQL: <= DISPATCH_LEVEL. */
void RdcuSvcEventInit(RDCU_HOST *Host, RDCU_EVENT *Storage, RDCU_U32 Kind)
{
    EHCI_EVENT *ev = (EHCI_EVENT *)Storage;

    (void)Host;
    KeInitializeEvent(&ev->Event, NotificationEvent, FALSE);
    ev->Signaled = 0;
    ev->Kind = Kind;
}

/* IRQL: <= DISPATCH_LEVEL; the controller lock may be held. */
void RdcuSvcEventSet(RDCU_HOST *Host, RDCU_EVENT *Storage)
{
    EHCI_EVENT *ev = (EHCI_EVENT *)Storage;

    (void)Host;
    (void)InterlockedExchange((PLONG)&ev->Signaled, 1);
    KeSetEvent(&ev->Event, 0, FALSE);
}

/* IRQL: <= DISPATCH_LEVEL; the controller lock may be held. */
void RdcuSvcEventReset(RDCU_HOST *Host, RDCU_EVENT *Storage)
{
    EHCI_EVENT *ev = (EHCI_EVENT *)Storage;

    (void)Host;
    (void)InterlockedExchange((PLONG)&ev->Signaled, 0);
    KeClearEvent(&ev->Event);
}

/* Whether the event is set, consuming a synchronization event's signal.
   IRQL: any. */
static BOOLEAN EventTake(EHCI_EVENT *Ev)
{
    if (Ev->Kind == RDCU_EVENT_SYNCHRONIZATION) {
        if (InterlockedExchange((PLONG)&Ev->Signaled, 0) != 0) {
            KeClearEvent(&Ev->Event);
            return TRUE;
        }
        return FALSE;
    }
    return (BOOLEAN)(Ev->Signaled != 0);
}

/* The wait of the core's work context, as the seam's event wait made it:
   a short spin first, polling the controllers, then waits of at most 10
   ms each with a poll between. The cancel word is read after each poll,
   which may set it (a controller found gone), and before the event is
   taken, so a cancelled answer leaves a synchronization event's signal
   where it was; the precedence is cancelled over signalled over timed out
   (rdcuhost.h). Timed out once the clock has advanced by Ms and one step
   of its resolution, as RdcuSvcSleep counts. IRQL: PASSIVE_LEVEL (work
   context); no lock held. */
RDCU_U32 RdcuSvcEventWait(RDCU_HOST *Host, RDCU_EVENT *Storage, RDCU_U32 Ms)
{
    EHCI_EVENT *ev = (EHCI_EVENT *)Storage;
    ULONG start = RdcuSvcClockMs();
    ULONG need = Ms + RdcuClockStep(&Clock);
    ULONG spun;
    LARGE_INTEGER t;
    NTSTATUS status;

    for (spun = 0; spun < 500; spun += 20) {
        RdcuEhciPollAll();
        if (RdcuSvcWaitCancelled(Host) != RDCU_CANCEL_NONE) {
            return RDCU_WAIT_CANCELLED;
        }
        if (EventTake(ev)) {
            return RDCU_WAIT_SIGNALLED;
        }
        KeStallExecutionProcessor(20);
    }
    for (;;) {
        ULONG elapsed;
        ULONG slice;

        RdcuEhciPollAll();
        if (RdcuSvcWaitCancelled(Host) != RDCU_CANCEL_NONE) {
            return RDCU_WAIT_CANCELLED;
        }
        if (EventTake(ev)) {
            return RDCU_WAIT_SIGNALLED;
        }
        elapsed = RdcuSvcClockMs() - start;
        if (elapsed >= need) {
            return RDCU_WAIT_TIMED_OUT;
        }
        slice = need - elapsed;
        if (slice > 10) {
            slice = 10;
        }
        if (KeGetCurrentIrql() != PASSIVE_LEVEL) {
            ASSERT(FALSE);
            RdcuSvcStall(100);
            continue;
        }
        t.QuadPart = -(LONGLONG)(LONG)(slice * 10000UL);
        status = KeWaitForSingleObject(&ev->Event, Executive, KernelMode, FALSE, &t);
        /* NTKERN can return an unsatisfied wait before the slice elapses. */
        if (status != STATUS_SUCCESS && status != STATUS_TIMEOUT) {
            t.QuadPart = -10000L;
            (void)KeDelayExecutionThread(KernelMode, FALSE, &t);
        }
    }
}

/* The worker runs the deferred entry at its next wake (rdcu_ehci_pnp.c).
   IRQL: any. */
void RdcuSvcKick(RDCU_HOST *Host)
{
    (void)Host;
    KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
}

/* The worker runs the work entry at its next wake: a wake made while the
   work entry runs is kept in WorkOwed and brings the next call forward.
   IRQL: any. */
void RdcuSvcWakeWork(RDCU_HOST *Host)
{
    (void)InterlockedExchange((PLONG)&Host->WorkOwed, 1);
    KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
}

/* ------------------------------------------------------------------ */
/* Failures, kept transfers and the host's steps                        */
/* ------------------------------------------------------------------ */

/* The controller declared failed: these cores have no recovery (record
   0056, section 2, "Notices the seam does not have"), so the notice is
   logged and the work entry woken; the FDO's next stop stops it. IRQL:
   any; no lock held. */
void RdcuSvcReportFailed(RDCU_HOST *Host, RDCU_U32 Reason, const RDCU_FAIL_PLACE *Place)
{
    (void)Place;
    UsbLog(LOG_ERR, "%02x:%02x.%u: the core declared the controller failed (%u)\n", Host->Bus, Host->Dev,
           Host->Fn, Reason);
    RdcuSvcWakeWork(Host);
}

/* A transfer the core holds after a halt it could not prove (record 0038):
   its request, its buffer and its IRP stay as they are for the rest of the
   run, never completed, as the seam left a transfer the core retained
   (usbdi.c's buffers are kept already: RdcuEhciDmaKept). IRQL: <=
   DISPATCH_LEVEL (deferred, or work from RdcuCtlRelease); no lock held. */
void RdcuSvcXferKept(RDCU_HOST *Host, RDCU_XFER *Xfer)
{
    UsbLog(LOG_ERR, "%02x:%02x.%u: a transfer of %u bytes kept by the controller for the run\n", Host->Bus,
           Host->Dev, Host->Fn, (ULONG)Xfer->Length);
}

/* IRQL: PASSIVE_LEVEL (work, from RdcuCtlRelease); no lock held. */
void RdcuSvcKeptDone(RDCU_HOST *Host)
{
    (void)Host;
}

/* The host's steps inside the start and the stop (record 0039 of
   rdc-usb-core): nothing to do at any of them. No connector is routed (an
   EHCI's companions keep the system's own drivers; record 0015, section
   5), no interrupt is connected, and the FDO's stop path makes its own
   steps after RdcuCtlStop returns. IRQL: PASSIVE_LEVEL; no lock held. */
RDCU_STATUS RdcuSvcCtlStep(RDCU_HOST *Host, RDCU_U32 Step)
{
    (void)Host;
    (void)Step;
    return RDCU_OK;
}

/* ------------------------------------------------------------------ */
/* The log                                                              */
/* ------------------------------------------------------------------ */

/* Copied out at once: never dropped. IRQL: <= DISPATCH_LEVEL; the
   controller lock may be held (LogLock is taken after it). */
RDCU_BOOL RdcuSvcLogLine(const char *Str)
{
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    KIRQL old;
    const char *p;

    /* QEMU's debug console (-debugcon), the qemu flavour alone, as
       rdcuxhci.sys's qemu flavour writes its trace (src/wdm, xhci_dbg.c). */
    KeAcquireSpinLock(&LogLock, &old);
    for (p = Str; *p != 0; p++) {
        WRITE_PORT_UCHAR((PUCHAR)0xE9, (UCHAR)*p);
    }
    KeReleaseSpinLock(&LogLock, old);
#endif
    DbgPrint("rdcuehci: %s", Str);
    return RDCU_TRUE;
}
