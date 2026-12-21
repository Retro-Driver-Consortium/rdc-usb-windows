/*
 * hcd_stage.c - what this host keeps of staging: the mapping of a client's
 * buffer for staging's copies, its mapping resources and the staging lock.
 *
 * Staging itself is rdc-usb-core's (src/xhci/xhci_staging.c, the
 * executor note's section 12.5): the admission pass and its order, the
 * pool's bookkeeping, the copies and an IN's copy-out (rdc-usb-core's
 * record 0047, slice 4), the copy-out's wait and retry, the test build's
 * hold, and the pipes' and streams' staging. It calls this host through
 * the interim seam its header declares (xhci_staging.h) and the contract's
 * services, with the host's handle, which is this driver's HCD_CONTROLLER.
 *
 * What stays here: the mapping the copies go through (RdcuSvcXbufMap and
 * RdcuSvcXbufUnmap: a URB with a TransferBuffer, or an MDL already mapped
 * or built for non-paged pool, is given at its system address; any other
 * MDL through a window of at most 64 KiB, a partial MDL the driver owns,
 * mapped and unmapped at once, the client's MDL never changed; a window
 * that will not map is refused, which the core retries), the staging lock,
 * and creation and release of the host mapping resources.
 *
 * Locks: the controller lock, then StageLock, never the reverse; no copy
 * runs under either. IRQL: <= DISPATCH_LEVEL unless a function says
 * otherwise.
 */

#include <ntddk.h>
#include <usbdi.h>
#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_xfer.h"
#include "xhci_stage.h"
#include "xhci_dbg.h"
#include "xhci_staging.h"

#ifndef MDL_MAPPING_CAN_FAIL
#define MDL_MAPPING_CAN_FAIL 0x0040
#endif

/* A window MDL's pages: 64 KiB from any page offset. */
#define HCD_STAGE_WINDOW_PAGES (HCD_STAGE_WINDOW / PAGE_SIZE + 1UL)

/* ----------------------------------------------------------------------- */
/* Byte moves                                                               */
/* ----------------------------------------------------------------------- */

/* No memcpy import is admitted (the import gate). IRQL: any. */
#if defined(_M_AMD64)
void __movsb(unsigned char *dst, unsigned char const *src, size_t n);
#pragma intrinsic(__movsb)

/* The amd64 form. IRQL: any; no lock, no state but the two buffers. */
static VOID hcdStageBytes(PUCHAR dst, const UCHAR *src, ULONG n)
{
    __movsb(dst, src, (size_t)n);
}
#else
/* The x86 form. IRQL: any; no lock, no state but the two buffers. */
static VOID hcdStageBytes(PUCHAR dst, const UCHAR *src, ULONG n)
{
    __asm {
        push esi
        push edi
        mov esi, src
        mov edi, dst
        mov ecx, n
        mov edx, ecx
        shr ecx, 2
        cld
        rep movsd
        mov ecx, edx
        and ecx, 3
        rep movsb
        pop edi
        pop esi
    }
}
#endif

/* ----------------------------------------------------------------------- */
/* The client's buffer: its system address, or a window                     */
/* ----------------------------------------------------------------------- */

/* The piece's own system address at its first byte, NULL when it must be
 * mapped: with no MDL its TransferBuffer (non-paged by the USB contract;
 * the transfer's Buffer, at the piece's first byte), else its MDL's system
 * address when it has one, at the piece's first byte (design record 0060,
 * step W4: a URB longer than a piece is given in pieces). IRQL: any; reads
 * the transfer and its MDL's flags only, takes no lock and needs none held
 * (its one caller is RdcuSvcXbufMap's, with no lock held). */
static PUCHAR hcdStageDirect(PHCD_URB_XFER u, RDCU_XFER *t)
{
    if (u->Mdl == NULL) {
        return (PUCHAR)t->Buffer;
    }
    if ((u->Mdl->MdlFlags &
         (MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL)) != 0) {
        return (PUCHAR)u->Mdl->MappedSystemVa + u->PieceStart;
    }
    return NULL;
}

#if defined(XHCI_FLAVOUR_QEMU)
/*
 * The qemu flavour's reading of where a copy's client bytes are reached
 * (record 13 section 11.11.11): each source counted, the first addresses
 * of each printed on the 0xE9 channel, and those below 0x80000000 counted,
 * since a copy runs in whatever process context the DPC finds and only a
 * system address is valid in every one. XhciQemuStageFault bit 1 sends an
 * MDL's copy through a window on Windows 98 and ME even when it has a
 * system address (`*direct` cleared), so that MmMapLockedPages and the
 * probe are reached there. IRQL: <= DISPATCH_LEVEL, no lock held.
 */
static VOID hcdStageQemuDirect(PHCD_CONTROLLER hc, PHCD_URB_XFER u,
                               PUCHAR *direct)
{
    if (*direct == NULL) {
        return;
    }
    if (u->Mdl == NULL) {
        (VOID)InterlockedIncrement((PLONG)&hc->StageDirectBuffer);
        XHCI_DBG_VALUE_LIMITED("stage.direct: TransferBuffer", *direct);
    } else {
        (VOID)InterlockedIncrement((PLONG)&hc->StageDirectMdl);
        XHCI_DBG_VALUE_LIMITED("stage.direct: MDL flags", u->Mdl->MdlFlags);
        XHCI_DBG_VALUE_LIMITED("stage.direct: MDL MappedSystemVa", *direct);
    }
#if !defined(_WIN64)
    if ((ULONG)(ULONG_PTR)*direct < 0x80000000UL) {
        (VOID)InterlockedIncrement((PLONG)&hc->StageDirectLow);
        XHCI_DBG_VALUE_LIMITED("stage.direct: LOW address", *direct);
    }
#endif
    if (u->Mdl != NULL && !hc->StageNt &&
        (hc->StageOptions.QemuFault & HCD_STAGE_QEMU_WINDOW98) != 0) {
        *direct = NULL;
    }
}
#endif

/* A free window MDL, or -1. IRQL: <= DISPATCH_LEVEL. Takes StageLock
 * itself, so the caller holds none (its one caller is RdcuSvcXbufMap's, with
 * no lock held). */
static LONG hcdStageWinTake(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;
    LONG w;
    ULONG i;

    w = -1;
    KeAcquireSpinLock(&hc->StageLock, &oldIrql);
    for (i = 0; i < HCD_STAGE_WINDOWS; i++) {
        if (hc->StageWin[i] != NULL && !hc->StageWinBusy[i]) {
            hc->StageWinBusy[i] = 1;
            w = (LONG)i;
            break;
        }
    }
    KeReleaseSpinLock(&hc->StageLock, oldIrql);
    return w;
}

/* The window given back. IRQL: <= DISPATCH_LEVEL. Takes StageLock itself,
 * so the caller holds none (its callers are RdcuSvcXbufMap's and
 * RdcuSvcXbufUnmap's, with no lock held). */
static VOID hcdStageWinGive(PHCD_CONTROLLER hc, LONG w)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&hc->StageLock, &oldIrql);
    hc->StageWinBusy[w] = 0;
    KeReleaseSpinLock(&hc->StageLock, oldIrql);
}

/*
 * The window's system address, NULL when it will not map (Q-STG.1): on
 * amd64 MmMapLockedPagesSpecifyCache, which returns NULL rather than
 * stopping the system when its last but one argument says so; on x86
 * under NT MmMapLockedPages with MDL_MAPPING_CAN_FAIL set on the driver's
 * own window MDL, the WDM 1.0 way to the same; on Windows 98 and ME
 * MmMapLockedPages, whose failure NTKERN's leg reads (record 13 section
 * 11.11.4). IRQL: <= DISPATCH_LEVEL. Takes no lock, and its callers
 * (RdcuSvcXbufMap, hcdStageMapProbe and HcdStageCopyHead) hold none.
 */
static PUCHAR hcdStageMap(PHCD_CONTROLLER hc, PMDL win)
{
#if defined(_WIN64)
    UNREFERENCED_PARAMETER(hc);
    return (PUCHAR)MmMapLockedPagesSpecifyCache(win, KernelMode, MmCached,
                                                NULL, FALSE,
                                                NormalPagePriority);
#else
    PUCHAR va;

    if (hc->StageNt) {
        win->MdlFlags |= MDL_MAPPING_CAN_FAIL;
        va = (PUCHAR)MmMapLockedPages(win, KernelMode);
        win->MdlFlags &= ~MDL_MAPPING_CAN_FAIL;
        return va;
    }
    return (PUCHAR)MmMapLockedPages(win, KernelMode);
#endif
}

#if defined(XHCI_FLAVOUR_QEMU)
/*
 * XhciQemuStageMapProbe (qemu only; record 13 section 11.11.4): how many
 * mappings of a window the system holds at once before its mapping call
 * fails, which no leg reaches on its own. Each of the probe's own window
 * MDLs is built over the same span of the client's MDL and mapped once,
 * none unmapped, until a mapping returns NULL or the MDLs run out; the
 * count and the outcome go to the 0xE9 channel and the log, and each MDL
 * that holds a mapping is unmapped through itself, once, before the copy
 * goes on. Once per start, from the first window copy. IRQL:
 * <= DISPATCH_LEVEL, no lock held.
 */
static VOID hcdStageMapProbe(PHCD_CONTROLLER hc, PMDL client, PVOID base,
                             ULONG n)
{
    PUCHAR va;
    ULONG count;
    ULONG outcome;

    if (hc->StageProbeVa == NULL ||
        InterlockedExchange((PLONG)&hc->StageProbeArmed, 0) == 0) {
        return;
    }
    count = 0;
    outcome = 2;
    XHCI_DBG_VALUE("stage.probe: window bytes", n);
    XHCI_DBG_VALUE("stage.probe: MDLs", hc->StageProbeMdls);
    while (count < hc->StageProbeMdls) {
        IoBuildPartialMdl(client, hc->StageProbeMdl[count], base, n);
        if (!hc->StageNt &&
            (hc->StageOptions.QemuFault & HCD_STAGE_QEMU_WINDOW98) != 0) {
            hc->StageProbeMdl[count]->MdlFlags &=
                ~(MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL);
        }
        va = hcdStageMap(hc, hc->StageProbeMdl[count]);
        if (va == NULL) {
            outcome = 1;
            break;
        }
        hc->StageProbeVa[count] = va;
        count++;
    }
    XHCI_DBG_VALUE("stage.probe: maps held", count);
    XHCI_DBG_VALUE("stage.probe: outcome (1 NULL, 2 MDLs ran out)",
                   outcome);
    XHCI_DBG_VALUE("stage.probe: first",
                   count != 0 ? hc->StageProbeVa[0] : NULL);
    XHCI_DBG_VALUE("stage.probe: last",
                   count != 0 ? hc->StageProbeVa[count - 1] : NULL);
    XhciLogNote(&hc->Core->Hc, "stage.probe.maps", count);
    XhciLogNote(&hc->Core->Hc, "stage.probe.outcome", outcome);
    while (count > 0) {
        count--;
        MmUnmapLockedPages(hc->StageProbeVa[count], hc->StageProbeMdl[count]);
    }
    XHCI_DBG_TEXT("stage.probe: every mapping held unmapped");
}

/* The probe's MDLs and address table at a start (none when the switch is
 * 0 or the tables cannot be had), and back at the stop. IRQL:
 * PASSIVE_LEVEL. No spin lock is held on entry. */
static VOID hcdStageProbeOpen(PHCD_CONTROLLER hc)
{
    ULONG i;

    if (hc->QemuMapProbe == 0) {
        return;
    }
    hc->StageProbeMdl = (PMDL *)HcdPoolAlloc(hc->QemuMapProbe *
                                             (ULONG)sizeof(PMDL));
    hc->StageProbeVa = (PVOID *)HcdPoolAlloc(hc->QemuMapProbe *
                                             (ULONG)sizeof(PVOID));
    if (hc->StageProbeMdl == NULL || hc->StageProbeVa == NULL) {
        HcdPoolFree(hc->StageProbeMdl);
        HcdPoolFree(hc->StageProbeVa);
        hc->StageProbeMdl = NULL;
        hc->StageProbeVa = NULL;
        return;
    }
    for (i = 0; i < hc->QemuMapProbe; i++) {
        hc->StageProbeMdl[i] = HcdPoolWindowMdl(HCD_STAGE_WINDOW_PAGES *
                                                PAGE_SIZE);
        if (hc->StageProbeMdl[i] == NULL) {
            break;
        }
    }
    hc->StageProbeMdls = i;
    (VOID)InterlockedExchange((PLONG)&hc->StageProbeArmed,
                              i != 0 ? 1L : 0L);
}

/* IRQL: PASSIVE_LEVEL, no spin lock held (HcdStageClose's, at a stop). The
 * door gate is held and the power gate is not: the release that reaches it
 * (hcdRelease, through XhciCtlRelease) runs inside HcdStartController or
 * HcdStopController, and after the power gate has been left (the start body
 * leaves it before its failure releases; the stop's halted step leaves it
 * before hcdRelease). This function takes and tests neither gate. */
static VOID hcdStageProbeClose(PHCD_CONTROLLER hc)
{
    ULONG i;

    (VOID)InterlockedExchange((PLONG)&hc->StageProbeArmed, 0);
    for (i = 0; hc->StageProbeMdl != NULL && i < hc->StageProbeMdls; i++) {
        HcdPoolWindowMdlFree(hc->StageProbeMdl[i]);
    }
    HcdPoolFree(hc->StageProbeMdl);
    HcdPoolFree(hc->StageProbeVa);
    hc->StageProbeMdl = NULL;
    hc->StageProbeVa = NULL;
    hc->StageProbeMdls = 0;
}


/* A copy for a transfer whose URB has already ended (hcd_io.c, its end
 * marks it) is counted, `stage.copy.detached`; it must not happen. IRQL:
 * <= DISPATCH_LEVEL; takes no lock (an interlocked count, and a plain read
 * of the transfer's state) and needs none held. */
static VOID hcdStageQemuDetached(PHCD_CONTROLLER hc, PHCD_URB_XFER u)
{
    if (u->State == HCD_UX_ENDED) {
        (VOID)InterlockedIncrement((PLONG)&hc->StageCopyDetached);
        XHCI_DBG_VALUE_LIMITED("stage.copy: DETACHED record", u);
    }
}

#endif

/*
 * The contract's mapping of a client's buffer for staging's copies
 * (rdcuhost.h, G18; rdc-usb-core's record 0047, slice 4): a CPU address
 * for `length` bytes of the transfer's buffer from
 * `offset`. The transfer is this driver's own (HCD_URB_XFER, never a
 * copy: a record's Client), its piece's first byte at PieceStart in the
 * URB's buffer (design record 0060, step W4). A buffer with its own system
 * address is given at that address; any other is mapped through a free
 * window MDL over its MDL. RDCU_E_BUSY when no window is free or the map
 * fails, the copy's retry. The core decides whether a reserved window
 * may be mapped and observes successful temporary mappings. The test
 * build counts detached records and direct addresses. Fault bit 1
 * forces the window path on Windows 98 and ME. IRQL: <= DISPATCH_LEVEL,
 * no lock held on entry or at either call into the core.
 */
RDCU_STATUS RdcuSvcXbufMap(RDCU_HOST *host, RDCU_XFER *xfer,
                           RDCU_SIZE offset, RDCU_SIZE length, void **va)
{
    PHCD_CONTROLLER hc;
    PHCD_URB_XFER u;
    PUCHAR direct;
    PUCHAR base;
    PUCHAR m;
    LONG w;

    hc = (PHCD_CONTROLLER)host;
    *va = NULL;
    u = HcdIoUxOfClient(xfer);
    if (u == NULL) {
        return RDCU_E_PARAM;
    }
#if defined(XHCI_FLAVOUR_QEMU)
    hcdStageQemuDetached(hc, u);
#endif
    /* For wide staged IN this is the authoritative CPU view through
     * completion. The HAL never owns a map for that piece. */
    if (u->PieceBounced) {
        if (offset > xfer->Length || length > xfer->Length - offset) {
            return RDCU_E_PARAM;
        }
        RdcuXhciStageMapObserved(hc->Ctl, 0);
        *va = u->Bounce + offset;
        return RDCU_OK;
    }
    direct = hcdStageDirect(u, xfer);
#if defined(XHCI_FLAVOUR_QEMU)
    hcdStageQemuDirect(hc, u, &direct);
#endif
    if (direct != NULL) {
        RdcuXhciStageMapObserved(hc->Ctl, 0);
        *va = direct + offset;
        return RDCU_OK;
    }
    w = hcdStageWinTake(hc);
    if (w < 0) {
        return RDCU_E_BUSY;
    }
    if (!RdcuXhciStageWindowPermit(hc->Ctl)) {
        hcdStageWinGive(hc, w);
        return RDCU_E_BUSY;
    }
    base = (PUCHAR)MmGetMdlVirtualAddress(u->Mdl) + u->PieceStart + offset;
#if defined(XHCI_FLAVOUR_QEMU)
    hcdStageMapProbe(hc, u->Mdl, base, (ULONG)length);
#endif
    IoBuildPartialMdl(u->Mdl, hc->StageWin[w], base, (ULONG)length);
#if defined(XHCI_FLAVOUR_QEMU)
    /* XhciQemuStageFault bit 1: the window mapped through its pages,
     * not through a system address the client's MDL carried. */
    if (!hc->StageNt &&
        (hc->StageOptions.QemuFault & HCD_STAGE_QEMU_WINDOW98) != 0) {
        hc->StageWin[w]->MdlFlags &=
            ~(MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL);
    }
#endif
    m = hcdStageMap(hc, hc->StageWin[w]);
    if (m == NULL) {
        hcdStageWinGive(hc, w);
        return RDCU_E_BUSY;
    }
    hc->StageWinVa[w] = m;
    RdcuXhciStageMapObserved(hc->Ctl, 1);
    *va = m;
    return RDCU_OK;
}

/* A mapping given back: a window's unmapped and the window freed; a
 * buffer's own address needs nothing. IRQL: <= DISPATCH_LEVEL, no lock
 * held. */
void RdcuSvcXbufUnmap(RDCU_HOST *host, RDCU_XFER *xfer, void *va)
{
    PHCD_CONTROLLER hc;
    ULONG i;

    UNREFERENCED_PARAMETER(xfer);
    hc = (PHCD_CONTROLLER)host;
    for (i = 0; i < HCD_STAGE_WINDOWS; i++) {
        if (hc->StageWinBusy[i] && hc->StageWinVa[i] == va) {
            MmUnmapLockedPages(va, hc->StageWin[i]);
            hc->StageWinVa[i] = NULL;
            hcdStageWinGive(hc, (LONG)i);
            return;
        }
    }
}

/* ----------------------------------------------------------------------- */
/* The contract's staging lock (rdcuhost.h; rdc-usb-core record 0032): this
 * host's spin lock, the one its own staging code takes, the host handle
 * being the controller; the IRQL the acquire found is the token its release
 * returns to. IRQL: <= DISPATCH_LEVEL on entry, DISPATCH_LEVEL while held;
 * inside the controller lock or alone, never the reverse. */
RDCU_TOKEN RdcuSvcStageLock(RDCU_HOST *host)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&((PHCD_CONTROLLER)host)->StageLock, &oldIrql);
    return (RDCU_TOKEN)oldIrql;
}

/* The release, with the acquire's token. IRQL: DISPATCH_LEVEL, the staging
 * lock held by the caller; returns to the token's IRQL. */
void RdcuSvcStageUnlock(RDCU_HOST *host, RDCU_TOKEN token)
{
    KeReleaseSpinLock(&((PHCD_CONTROLLER)host)->StageLock, (KIRQL)token);
}

/* ----------------------------------------------------------------------- */
/* The controller                                                           */
/* ----------------------------------------------------------------------- */

/* Once, beside the controller's other objects (AddDevice). IRQL:
 * PASSIVE_LEVEL. No spin lock is held on entry. */
VOID HcdStageInitObjects(PHCD_CONTROLLER hc)
{
    KeInitializeSpinLock(&hc->StageLock);
}

/*
 * The mapping resources are ready before the core start. Bulk-Only keep
 * can need its own window even when staging is off. IRQL: PASSIVE_LEVEL;
 * the caller holds the door gate and no spin lock; no power gate held.
 */
NTSTATUS HcdStageOpen(PHCD_CONTROLLER hc)
{
    RDCU_XHCI_STAGE_SNAPSHOT stage;
    RDCU_STATUS status;
    ULONG i;

    hc->StageOptions.CopyMapCapacity = 0;
    status = RdcuXhciStageConfigure(hc->Ctl, &hc->StageOptions);
    if (status != RDCU_OK) {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    stage.Size = sizeof(stage);
    status = RdcuXhciStageSnapshot(hc->Ctl, &stage);
    if (status != RDCU_OK) {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    /* The core holds the configured mode through this I/O lifetime.
     * A full restart opens the mapping resources and samples it again. */
    hc->StageEnabled = stage.Staging;
    XhciLogNote(&hc->Core->Hc, "stage.switch", stage.Staging);

    hc->StageNt = RdcuPlatIsNt() ? 1UL : 0UL;
    hc->BotWin = (hc->Core->ResumeKeepOn && hc->Core->ResumeKeepBot != 0)
                     ? HcdPoolWindowMdl(2UL * PAGE_SIZE)
                     : NULL;
    (VOID)InterlockedExchange((PLONG)&hc->BotWinBusy, 0);
#if defined(XHCI_FLAVOUR_QEMU)
    hc->StageDirectBuffer = 0;
    hc->StageDirectMdl = 0;
    hc->StageDirectLow = 0;
    hc->StageCopyDetached = 0;
#endif
    if (!stage.Staging) {
        return STATUS_SUCCESS;
    }
#if defined(XHCI_FLAVOUR_QEMU)
    hcdStageProbeOpen(hc);
    XhciLogNote(&hc->Core->Hc, "qemu.stage.probe", hc->StageProbeMdls);
#endif
    for (i = 0; i < HCD_STAGE_WINDOWS; i++) {
        hc->StageWin[i] = HcdPoolWindowMdl(HCD_STAGE_WINDOW_PAGES *
                                           PAGE_SIZE);
        hc->StageWinBusy[i] = 0;
        if (hc->StageWin[i] != NULL) {
            hc->StageOptions.CopyMapCapacity++;
        }
    }
    status = RdcuXhciStageConfigure(hc->Ctl, &hc->StageOptions);
    return status == RDCU_OK ? STATUS_SUCCESS : STATUS_DEVICE_CONFIGURATION_ERROR;
}

/* This host's readings of staging at a stop, after the core's
 * (XhciStageNotes): the test build's counts of requests. IRQL:
 * PASSIVE_LEVEL. No spin lock is held on entry. */
VOID HcdStageNotes(PHCD_CONTROLLER hc)
{
#if defined(XHCI_FLAVOUR_QEMU)
    XhciLogNote(&hc->Core->Hc, "stage.direct.buffer", hc->StageDirectBuffer);
    XhciLogNote(&hc->Core->Hc, "stage.direct.mdl", hc->StageDirectMdl);
    XhciLogNote(&hc->Core->Hc, "stage.direct.low", hc->StageDirectLow);
    XHCI_DBG_VALUE("stage: copies through a TransferBuffer",
                   hc->StageDirectBuffer);
    XHCI_DBG_VALUE("stage: copies through an MDL's system address",
                   hc->StageDirectMdl);
    XHCI_DBG_VALUE("stage: copies through an address below 0x80000000",
                   hc->StageDirectLow);
    XhciLogNote(&hc->Core->Hc, "stage.copy.detached", hc->StageCopyDetached);
    XHCI_DBG_VALUE("stage: copies for a record already detached",
                   hc->StageCopyDetached);
    XHCI_DBG_VALUE("urb.log: in, total", (ULONG)HcdQemuUrbsIn);
    XHCI_DBG_VALUE("urb.log: out, total", (ULONG)HcdQemuUrbsOut);
#else
    UNREFERENCED_PARAMETER(hc);
#endif
}

/*
 * At a stop, after the core's close of the pool and the control slab
 * (XhciStageClose): this host's window MDLs, the Bulk-Only keep's window
 * and the test build's probe freed. IRQL: PASSIVE_LEVEL.
 * No spin lock is held on entry.
 */
VOID HcdStageClose(PHCD_CONTROLLER hc)
{
    ULONG i;

    for (i = 0; i < HCD_STAGE_WINDOWS; i++) {
        HcdPoolWindowMdlFree(hc->StageWin[i]);
        hc->StageWin[i] = NULL;
    }
    HcdPoolWindowMdlFree(hc->BotWin);
    hc->BotWin = NULL;
#if defined(XHCI_FLAVOUR_QEMU)
    hcdStageProbeClose(hc);
#endif
}

/*
 * hcd.h (design record 0060, step W4): a client MDL's system address for a
 * bounce block's copies (hcd_io.c) - the address it carries when it is
 * mapped or describes non-paged pool, else mapped into the MDL itself by
 * the windows' own rule (hcdStageMap), as the kit's
 * MmGetSystemAddressForMdl maps one, the mapping then the MDL's until it
 * is freed or unlocked. NULL when it will not map. IRQL: <= DISPATCH_LEVEL;
 * takes no lock, and its callers hold none.
 */
PUCHAR HcdStageMdlVa(PHCD_CONTROLLER hc, PMDL mdl)
{
    if (mdl == NULL) {
        return NULL;
    }
    if ((mdl->MdlFlags &
         (MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL)) != 0) {
        return (PUCHAR)mdl->MappedSystemVa;
    }
    return hcdStageMap(hc, mdl);
}

/* hcd.h (task 49.34): the window over the client's MDL as a copy's window
 * is (IoBuildPartialMdl, hcdStageMap, MmUnmapLockedPages), held by an
 * interlocked flag; a second caller meanwhile reads nothing. IRQL:
 * <= DISPATCH_LEVEL. It takes no lock and the caller holds none (its one
 * caller, hcdBotXferBytesCopy, runs from HcdBotXferEnd before that takes
 * the controller lock). */
ULONG HcdStageCopyHead(PHCD_CONTROLLER hc, PMDL client, PUCHAR to, ULONG n)
{
    PUCHAR va;
    ULONG i;

    if (hc->BotWin == NULL || client == NULL || n == 0 ||
        n > HCD_BOT_COPY_BYTES || MmGetMdlByteCount(client) < n ||
        (client->MdlFlags & (MDL_PAGES_LOCKED | MDL_SOURCE_IS_NONPAGED_POOL |
                             MDL_MAPPED_TO_SYSTEM_VA)) == 0) {
        return 0;
    }
    if (InterlockedExchange((PLONG)&hc->BotWinBusy, 1) != 0) {
        return 0;
    }
    IoBuildPartialMdl(client, hc->BotWin, MmGetMdlVirtualAddress(client), n);
    va = hcdStageMap(hc, hc->BotWin);
    if (va != NULL) {
        for (i = 0; i < n; i++) {
            to[i] = va[i];
        }
        MmUnmapLockedPages(va, hc->BotWin);
    }
    (VOID)InterlockedExchange((PLONG)&hc->BotWinBusy, 0);
    return va != NULL ? 1UL : 0UL;
}
