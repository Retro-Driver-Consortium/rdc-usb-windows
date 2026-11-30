/*
 * rdcu_hcd_csvc.c - the contract's services that rdc-usb-core's record
 * 0050, pair 6 asks of this host (rdcuhost.h at 0.11): the work entry
 * woken, ordinary memory, the five presentation upcalls, the serial hold
 * and the port reset's three upcalls; and the controller's DMA blocks
 * that its record 0058, step 5 asks. Each rests on the host function the
 * core's moved code called by its interim name (record 0050, section 4),
 * so the two names answer alike while both are linked. Since that pair, as
 * the core's record 0061, section 12 amends it, the core calls the work
 * wake, the memory and the serial hold here under their own names; since
 * this repository's design record 0060, step W5, the presentation upcalls
 * too: the interim names the core still calls (HcdDevicePdoCreate and the
 * rest) are its adapter's, which calls these, and the host functions they
 * rest on are this driver's own (HcdPdoPresent and the rest,
 * rdcu_hcd_pdo.c). A device's handle is its host part, the record
 * recovered from it (rdcuCsvcDevice). Where the contract's form differs
 * from the host function's (the absent-done answer, the serial hold's
 * saved word, the presentation's status and generation, zeroed memory,
 * the DMA free's missing device address, the device's handle) the
 * difference is made here and nowhere else. Since rdc-usb-core's contract
 * 0.22 (its record 0065, section 14), the xHCI part's hold of a device
 * around the core's own function release, over the device's gate.
 *
 * Built with RDCU_CSVC_HOST, the host test's model of those functions
 * stands in for rdcu_hcd.h (tests/host/test_csvc.c).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#if defined(RDCU_CSVC_HOST)
#include "test_csvc.h"
#else
#include "rdcu_hcd.h"
#endif
#include "rdcuhost.h"
#include "rdcuxhc.h"

#if !defined(RDCU_CSVC_HOST)
/* The cores this image links (rdcuhost.h, RdcuCoreList; design record
 * 0060, section 2): the xHCI core's adapter alone, through rdc-usb-core's
 * front (src/common/rdcufront.c), which scans the list to its null entry. */
const RDCU_CORE *const RdcuCoreList[] = { &RdcuCoreXhci, RDCU_NULL };
#endif

/*
 * The device record a device's handle names. rdc-usb-core's xHCI core
 * gives the serial hold and the presentation upcalls the device's host
 * part as its RDCU_DEV * (its record 0061, section 3 and question 1267),
 * and its xHCI part gives the record back from it (rdcuxhc.h,
 * RdcuXhciDev; design record 0060, step W5), so this driver names no
 * layout of the adapter's. Any IRQL; takes no lock.
 */
static PHCD_USB_DEVICE rdcuCsvcDevice(RDCU_DEV *dev)
{
    return (PHCD_USB_DEVICE)RdcuXhciDev(dev);
}

/* The host-owned requests, observed in the admission hold. IRQL:
 * <= DISPATCH_LEVEL; controller lock held; takes no lock, never waits. */
RDCU_BOOL RdcuSvcDevRequestsIdle(RDCU_HOST *host, RDCU_DEV *dev)
{
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE device;

    hc = (PHCD_CONTROLLER)host;
    device = rdcuCsvcDevice(dev);
    return HcdIoUrbsIdle(hc, device) ? RDCU_TRUE : RDCU_FALSE;
}

/* --------------------------------------------------------------------- */
/* The work entry                                                         */
/* --------------------------------------------------------------------- */

/*
 * The contract's work wake (rdcuhost.h): the controller's thread, which
 * runs the core's service pass on this host until RdcuCtlWork, woken by
 * its work event (HcdThreadWake, rdcu_hcd_ctl.c). Setting an event already
 * set changes nothing, and a wake while the thread runs leaves the event
 * set for its next wait, so the wake is idempotent and never lost. A
 * kernel event is not set above DISPATCH_LEVEL: there the wake is owed to
 * the ISR's DPC, which sets the event (HcdThreadWakeRaised, rdcu_hcd_ctl.c).
 * IRQL: any, up to the interrupt's; any lock of the contract held or none;
 * never waits.
 */
void RdcuSvcWakeWork(RDCU_HOST *host)
{
    if (KeGetCurrentIrql() > DISPATCH_LEVEL) {
        HcdThreadWakeRaised((PHCD_CONTROLLER)host);
        return;
    }
    HcdThreadWake((PHCD_CONTROLLER)host);
}

/* --------------------------------------------------------------------- */
/* Memory                                                                 */
/* --------------------------------------------------------------------- */

/*
 * The contract's ordinary memory (rdcuhost.h): the host's pool
 * (HcdPoolAlloc, rdcu_hcd_pool.c: non-paged, no-execute where the kernel
 * has it, counted), zeroed here since the pool does not zero and the
 * contract promises it. The pool takes a 32-bit count: a size it cannot
 * carry (amd64 alone) is a failure, never a smaller block. The pool's
 * blocks are aligned to at least 8 bytes on x86 and 16 on amd64, at least
 * a pointer. Zeroed byte by byte, as the door's hcdZero does, with no call
 * of the C runtime. IRQL: <= DISPATCH_LEVEL; the caller may hold the
 * controller lock or none (non-paged pool at DISPATCH_LEVEL); takes no
 * lock; never waits.
 */
void *RdcuSvcMemAlloc(RDCU_SIZE size)
{
    PUCHAR p;
    ULONG bytes;
    ULONG i;

    bytes = (ULONG)size;
    if ((RDCU_SIZE)bytes != size) {
        return RDCU_NULL;
    }
    p = (PUCHAR)HcdPoolAlloc(bytes);
    if (p == NULL) {
        return RDCU_NULL;
    }
    for (i = 0; i < bytes; i++) {
        p[i] = 0;
    }
    return p;
}

/* Gives back a block RdcuSvcMemAlloc gave (HcdPoolFree, which passes
 * over RDCU_NULL). IRQL: <= DISPATCH_LEVEL; the caller may hold the
 * controller lock or none; takes no lock; never waits. */
void RdcuSvcMemFree(void *p)
{
    HcdPoolFree(p);
}

/* --------------------------------------------------------------------- */
/* The serial hold                                                        */
/* --------------------------------------------------------------------- */

/*
 * The IRQL the serial lock's acquire found, for the unhold. The contract's
 * pair carries no saved word (record 0050, section 4: the interim pair's
 * token dropped), so the host keeps it beside its lock: the lock is one
 * for every controller of this driver (hcdSerialLock, rdcu_hcd_pdo.c), so
 * one word serves, written only after the acquire and read only before
 * the release, by the holder alone.
 */
static KIRQL rdcuCsvcSerialIrql;

/*
 * The contract's serial hold (rdcuhost.h, G15): HcdSerialHold, which takes
 * the serial lock and leaves it held, and answers whether no listed PDO
 * group of any controller of this driver carries dev's vendor, product and
 * serial. The lock is released by RdcuSvcSerialUnhold alone, so a hold and
 * its unhold together are HcdSerialUnique (rdcu_hcd_pdo.c). IRQL: <=
 * DISPATCH_LEVEL on entry, DISPATCH_LEVEL on return with the serial lock
 * held; no other lock held on entry (the serial lock is outermost).
 */
RDCU_BOOL RdcuSvcSerialHold(RDCU_HOST *host, RDCU_DEV *dev)
{
    KIRQL irql;
    ULONG unique;

    UNREFERENCED_PARAMETER(host);
    unique = HcdSerialHold(rdcuCsvcDevice(dev), &irql);
    rdcuCsvcSerialIrql = irql;
    return unique != 0 ? RDCU_TRUE : RDCU_FALSE;
}

/* The release of the serial lock, back to the IRQL its acquire found.
 * IRQL: DISPATCH_LEVEL, the serial lock held by the caller and no lock
 * taken inside it still held. */
void RdcuSvcSerialUnhold(RDCU_HOST *host)
{
    UNREFERENCED_PARAMETER(host);
    HcdSerialUnhold(rdcuCsvcSerialIrql);
}

/* --------------------------------------------------------------------- */
/* The presentation upcalls (G15)                                         */
/* --------------------------------------------------------------------- */

/*
 * A device ready for its driver: its PDO, or its composite parent's and
 * functions' PDOs, made and listed, or a dormant group revived
 * (HcdPdoPresent), each PDO given the handle and this presentation's
 * generation, which the adapter gave before the upcall and RdcuDevInfo
 * answers (RDCU_DEV_INFO.Generation; design record 0060, section 7: the
 * identity a port's cycle names the presentation by). The host function's
 * outcome becomes the contract's status: presented, RDCU_OK, on which the
 * core sets its presence word and owes an absence notice; nothing
 * presented and the device left enumerated (sent back to USB 2.0, its hold
 * queued), RDCU_PRESENT_DEFERRED, a success on which the core leaves the
 * word clear, so its hold runs, and owes no notice; a failure
 * RDCU_E_FAILED, which the core's caller reads as the interim one read a
 * negative status. A device RdcuDevInfo answers gone, or one it gives
 * generation 0 (never given to a presentation), is not presented: a
 * failure, nothing made. IRQL: PASSIVE_LEVEL, the controller's work
 * context; no lock held.
 */
RDCU_STATUS RdcuSvcDevPresent(RDCU_HOST *host, RDCU_DEV *dev)
{
    RDCU_DEV_INFO info;
    ULONG outcome;

    if (RdcuDevInfo(dev, &info) != RDCU_OK || info.Generation == 0) {
        return RDCU_E_FAILED;
    }
    outcome = HcdPdoPresent((PHCD_CONTROLLER)host, rdcuCsvcDevice(dev), dev,
                            (ULONG)info.Generation);
    if (outcome == HCD_PRESENT_MADE) {
        return RDCU_OK;
    }
    if (outcome == HCD_PRESENT_DEFERRED) {
        return RDCU_PRESENT_DEFERRED;
    }
    return RDCU_E_FAILED;
}

/*
 * The device left: its PDOs withdrawn (HcdPdoAbsent). The ticket is the PDO
 * group's serial that the withdrawal waits on, 0 when nothing is left to
 * wait for (no PDO: never presented, deferred, or kept dormant), which the
 * core keeps for its wait alone. IRQL: PASSIVE_LEVEL, the controller's
 * work context or the stop's; no lock held.
 */
RDCU_U32 RdcuSvcDevAbsent(RDCU_HOST *host, RDCU_DEV *dev)
{
    return (RDCU_U32)HcdPdoAbsent((PHCD_CONTROLLER)host, rdcuCsvcDevice(dev));
}

/*
 * Whether the withdrawal the ticket names is done: the inverse of
 * HcdPdoGroupHeld, which answers whether a PDO of that group still holds
 * its port (record 0050, section 5, pair 6: "RdcuSvcDevAbsentDone returns
 * the inverse of HcdDevicePdoExists", the function HcdPdoGroupHeld is).
 * Ticket 0 names nothing and is done, as HcdPdoGroupHeld answers 0 for it.
 * IRQL: <= DISPATCH_LEVEL; called with no lock of the contract held and
 * not with the controller's PdoListLock held, which it takes and releases;
 * never waits.
 */
RDCU_BOOL RdcuSvcDevAbsentDone(RDCU_HOST *host, RDCU_U32 ticket)
{
    return HcdPdoGroupHeld((PHCD_CONTROLLER)host, (ULONG)ticket) != 0
               ? RDCU_FALSE
               : RDCU_TRUE;
}

/*
 * The device's functions presented again: each function PDO PnP let go of
 * with its composite parent's removed FDO replaced by a new one
 * (HcdPdoRefunction), under the same presentation and generation. It
 * answers how many it made; one that could not be made stays let go until
 * the parent's next start and is traced there, which the core does not
 * read either, so the answer is RDCU_OK. IRQL: PASSIVE_LEVEL, the
 * controller's work context; no lock held.
 */
RDCU_STATUS RdcuSvcDevRefunction(RDCU_HOST *host, RDCU_DEV *dev)
{
    (VOID)HcdPdoRefunction((PHCD_CONTROLLER)host, rdcuCsvcDevice(dev));
    return RDCU_OK;
}

/* Every device whose PDOs PnP has stopped kept listed and dormant across
 * the controller's stop, its PDOs keeping no record or handle of it
 * (HcdPdoDormantAll). IRQL: PASSIVE_LEVEL, the work entry not running; no
 * lock held. */
void RdcuSvcDevDormantAll(RDCU_HOST *host)
{
    HcdPdoDormantAll((PHCD_CONTROLLER)host);
}

/* --------------------------------------------------------------------- */
/* The port reset's upcalls (0.11)                                        */
/* --------------------------------------------------------------------- */

/*
 * Called by RdcuDevReset of kind RDCU_RESET_PORT, which this host makes for
 * a PDO's IOCTL_INTERNAL_USB_RESET_PORT, queued by rdcu_hcd_cfg.c, since
 * design record 0060, section 17.3 (question 1623): Begin notes each pipe
 * standing with its record and its contract handle, Restore selects each
 * interface's alternate again and opens each noted pipe again, its handle
 * and record the same, and End clears the notes (on a failure the core
 * has left every pipe unopened and paused and asked the cycle).
 * The bodies are rdcu_hcd_cfg.c's, beside the selects that open the pipes.
 */

/* IRQL: PASSIVE_LEVEL, the controller's work context inside RdcuDevReset;
 * no lock held; never waits. */
void RdcuSvcDevResetBegin(RDCU_HOST *host, RDCU_DEV *dev)
{
    HcdCfgResetBegin((PHCD_CONTROLLER)host, rdcuCsvcDevice(dev), dev);
}

/* IRQL: PASSIVE_LEVEL, the controller's work context inside RdcuDevReset;
 * no lock held; may wait inside the device layer's calls. */
RDCU_STATUS RdcuSvcDevResetRestore(RDCU_HOST *host, RDCU_DEV *dev)
{
    return HcdCfgResetRestore((PHCD_CONTROLLER)host, rdcuCsvcDevice(dev),
                              dev);
}

/* IRQL: PASSIVE_LEVEL, the controller's work context inside RdcuDevReset;
 * no lock held; never waits. */
void RdcuSvcDevResetEnd(RDCU_HOST *host, RDCU_DEV *dev, RDCU_STATUS status)
{
    HcdCfgResetEnd((PHCD_CONTROLLER)host, rdcuCsvcDevice(dev), status);
}

/* --------------------------------------------------------------------- */
/* The release's hold (rdc-usb-core's record 0065, section 14; 0.22)      */
/* --------------------------------------------------------------------- */

/*
 * A release of a function's interfaces may free the device's pipes.
 * The core closes the device gate around releases and queued configuration
 * transactions so that a submit or cancel cannot name a freed pipe. Enter returns
 * once the calls already in the gate have returned; Leave opens it and
 * makes what was held or owed meanwhile (HcdIoGateOpen). Services of the
 * xHCI part's list (a), declared in rdc-usb-core's xhci_cfgctl.h. IRQL:
 * PASSIVE_LEVEL (the controller thread); no lock held.
 */
VOID HcdCfgReleaseEnter(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    HcdIoGateClose(hc, dev);
}

/*
 * The release is over: its gate opened (see HcdCfgReleaseEnter). IRQL:
 * PASSIVE_LEVEL (the controller thread); no lock held.
 */
VOID HcdCfgReleaseLeave(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    HcdIoGateOpen(hc, dev);
}

/* --------------------------------------------------------------------- */
/* The controller's DMA blocks (rdc-usb-core's record 0058, step 5)       */
/* --------------------------------------------------------------------- */

/*
 * Each block the contract's RdcuSvcDmaAlloc gave this controller, in the
 * register the controller keeps (HCD_CONTROLLER.DmaBlocks, under
 * DmaBlocksLock): the block the core was given and its size, and the
 * common buffer it lies in, with that buffer's device address and size,
 * which the contract's free does not carry and FreeCommonBuffer needs.
 */
typedef struct _HCD_DMA_BLOCK {
    struct _HCD_DMA_BLOCK *Next;
    PUCHAR Va;
    ULONG Bytes;
    PUCHAR RealVa;
    RDCU_DEVADDR RealPa;
    ULONG RealBytes;
} HCD_DMA_BLOCK, *PHCD_DMA_BLOCK;

/* A run of `bytes` from `pa` aligned to `align` and crossing no multiple
 * of `boundary` (both powers of two, `boundary` at least `bytes`). A
 * boundary past 32 bits (amd64's size type) is met by every block below
 * 4 GB. IRQL: any; no lock taken. */
static ULONG rdcuDmaMeets(RDCU_DEVADDR pa, ULONG bytes, RDCU_SIZE align,
                          RDCU_SIZE boundary)
{
    ULONG mask;

    if ((pa & (RDCU_DEVADDR)(align - 1)) != 0) {
        return 0;
    }
    if (boundary > (RDCU_SIZE)0x80000000UL) {
        return 1;
    }
    mask = ~((ULONG)boundary - 1UL);
    return ((pa & mask) == ((pa + bytes - 1UL) & mask)) ? 1UL : 0UL;
}

/*
 * The contract's DMA memory (rdcuhost.h): a common buffer of the
 * controller's adapter (HcdDmaBlockAlloc, rdcu_hcd_dma.c: charged to the
 * boot ledger, checked whole below 4 GB, page-aligned as every common
 * buffer is), its device address the one the adapter gave. A block that
 * does not meet `align` and `boundary` is given back and one of twice the
 * size and the alignment's room asked instead, the block handed out the
 * first part of it that meets both: aligned, and moved to the next
 * boundary when it would cross one. Zeroed byte by byte, since the common
 * buffer is not. Kept in the register with its common buffer for the
 * free. RDCU_NULL, nothing held, when the arguments break the contract's
 * rules (an alignment or boundary not a power of two, a boundary under a
 * page or under the size), the size does not fit the adapter's 32-bit
 * count, the register's record or the buffer is refused, or no part of
 * the larger buffer meets them. IRQL: PASSIVE_LEVEL; no lock held.
 */
void *RdcuSvcDmaAlloc(RDCU_HOST *host, RDCU_SIZE size, RDCU_SIZE align,
                      RDCU_SIZE boundary, RDCU_DEVADDR *devaddr)
{
    PHCD_CONTROLLER hc = (PHCD_CONTROLLER)host;
    PHCD_DMA_BLOCK b;
    PUCHAR va;
    RDCU_DEVADDR pa;
    RDCU_DEVADDR at;
    ULONG bytes;
    ULONG real;
    ULONG i;
    KIRQL irql;

    *devaddr = 0;
    bytes = (ULONG)size;
    if (size == 0 || (RDCU_SIZE)bytes != size || align == 0 ||
        (align & (align - 1)) != 0 || boundary == 0 ||
        (boundary & (boundary - 1)) != 0 || boundary < RDCU_PAGE_SIZE ||
        size > boundary || align > (RDCU_SIZE)0x80000000UL) {
        return RDCU_NULL;
    }
    b = (PHCD_DMA_BLOCK)HcdPoolAlloc((ULONG)sizeof(HCD_DMA_BLOCK));
    if (b == NULL) {
        return RDCU_NULL;
    }
    real = bytes;
    va = (PUCHAR)HcdDmaBlockAlloc(hc, real, &pa);
    if (va == NULL) {
        HcdPoolFree(b);
        return RDCU_NULL;
    }
    at = pa;
    if (!rdcuDmaMeets(pa, bytes, align, boundary)) {
        HcdDmaBlockFree(hc, real, pa, va);
        va = NULL;
        /* Twice the size and the alignment's room: the first aligned
         * start, or the next boundary after it when that start would
         * cross one, lies inside, the block's end too. */
        real = 0;
        if (bytes <= 0x40000000UL && (ULONG)align <= 0x40000000UL) {
            real = 2UL * bytes + ((align > RDCU_PAGE_SIZE) ? (ULONG)align : 0UL);
            va = (PUCHAR)HcdDmaBlockAlloc(hc, real, &pa);
        }
        if (va != NULL) {
            at = (pa + ((RDCU_DEVADDR)align - 1)) & ~((RDCU_DEVADDR)align - 1);
            if (!rdcuDmaMeets(at, bytes, align, boundary)) {
                at = (at | ((RDCU_DEVADDR)boundary - 1)) + 1;
            }
            if (at - pa > real - bytes ||
                !rdcuDmaMeets(at, bytes, align, boundary)) {
                HcdDmaBlockFree(hc, real, pa, va);
                va = NULL;
            }
        }
    }
    if (va == NULL) {
        HcdPoolFree(b);
        return RDCU_NULL;
    }
    b->RealVa = va;
    b->RealPa = pa;
    b->RealBytes = real;
    b->Va = va + (at - pa);
    b->Bytes = bytes;
    for (i = 0; i < bytes; i++) {
        b->Va[i] = 0;
    }
    KeAcquireSpinLock(&hc->DmaBlocksLock, &irql);
    b->Next = hc->DmaBlocks;
    hc->DmaBlocks = b;
    KeReleaseSpinLock(&hc->DmaBlocksLock, irql);
    *devaddr = at;
    return b->Va;
}

/*
 * Gives back a block RdcuSvcDmaAlloc gave (rdcuhost.h): taken out of the
 * register, and its common buffer given back by HcdDmaBlockFree, which
 * keeps it instead, its charge turned kept, once the core has told
 * RdcuSvcDmaKeep or the adapter is gone, as it keeps every block of this
 * start. The core frees only a block the controller can no longer reach,
 * and none after its retention (its staging's hcdStageDmaFree). A block
 * not in the register (none this host gave, or one the release already
 * kept) is left alone. IRQL: PASSIVE_LEVEL; no lock held.
 */
void RdcuSvcDmaFree(RDCU_HOST *host, void *p, RDCU_SIZE size)
{
    PHCD_CONTROLLER hc = (PHCD_CONTROLLER)host;
    PHCD_DMA_BLOCK *link;
    PHCD_DMA_BLOCK b;
    KIRQL irql;

    UNREFERENCED_PARAMETER(size);
    if (p == RDCU_NULL) {
        return;
    }
    KeAcquireSpinLock(&hc->DmaBlocksLock, &irql);
    link = &hc->DmaBlocks;
    while ((b = *link) != NULL && b->Va != (PUCHAR)p) {
        link = &b->Next;
    }
    if (b != NULL) {
        *link = b->Next;
    }
    KeReleaseSpinLock(&hc->DmaBlocksLock, irql);
    if (b == NULL) {
        return;
    }
    HcdDmaBlockFree(hc, b->RealBytes, b->RealPa, b->RealVa);
    HcdPoolFree(b);
}

/*
 * At the release (HcdDmaAdapterClose), after the core's last free: every block
 * still in the register is one the core did not give back - after its
 * retention told RdcuSvcDmaKeep, by the contract's rule, or one a device
 * the stop kept still names - and stays allocated for the rest of the
 * run, its charge on the boot ledger turned kept once (HcdDmaBlockKeep),
 * as HcdDmaBlockFree turned a kept block's charge before the contract's
 * free; the register is emptied. Returns whether any buffer remains
 * allocated. IRQL: PASSIVE_LEVEL; no lock held.
 */
BOOLEAN HcdDmaBlocksRelease(PHCD_CONTROLLER hc)
{
    PHCD_DMA_BLOCK b;
    PHCD_DMA_BLOCK next;
    KIRQL irql;
    BOOLEAN kept;

    KeAcquireSpinLock(&hc->DmaBlocksLock, &irql);
    b = hc->DmaBlocks;
    hc->DmaBlocks = NULL;
    KeReleaseSpinLock(&hc->DmaBlocksLock, irql);
    kept = (BOOLEAN)(b != NULL);
    while (b != NULL) {
        next = b->Next;
        HcdDmaBlockKeep(hc, b->RealBytes);
        HcdPoolFree(b);
        b = next;
    }
    return kept;
}
