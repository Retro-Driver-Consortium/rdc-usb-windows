/*
 * hcd_dma.c - the only IoGetDmaAdapter call and the only DMA_OPERATIONS calls
 * in xhci98.sys (design record 13 sections 7.5 and 11).
 *
 * One adapter per controller, from IoGetDmaAdapter on the PCI PDO with the
 * description Windows 98 SE's own openhci.sys and uhcd.sys pass: Master,
 * ScatterGather, Dma32BitAddresses, PCIBus. Every service goes through the
 * adapter's table; the legacy Hal* / Io*MapTransfer names have no Windows 98
 * precedent and are denied by the allowlist.
 *
 * At start the core requests a cache-enabled common buffer through
 * RdcuSvcDmaAlloc, sized by XHCI_HC_BYTES_FOR_SCRATCHPADS for the
 * controller's scratchpad count. XHCI_HC_RESOURCES_SIZE caps the block
 * that xhci_mem.c lays out (section 11.2). Since task 48.33 (section 11.11) it
 * and every other allocation the controller can name - the event ring's
 * block, the enumeration scratch, stream blocks and isochronous rings, and
 * all of the staging (hcd_stage.c) - is common buffer from this file.
 * Every transfer with data is mapped through the map pump below into the
 * page list it gives the core (design record 0060, section 6.2); with
 * RdcUsbDmaStaging 0, which the INFs write and which is the default
 * (rdcu_hcd_ctl.c, HCD_VALUE_DMA_STAGING), the controller reaches the
 * client's pages through it, as in 3.4.2.0, and with 1 the core copies
 * through staging and reads no page. Each
 * allocation is charged to the driver's boot ledger before it is made and
 * refused past its cap (Q-STG.3, the owner's answer (a): 64 MiB). Each is
 * freed at stop and remove before the adapter is put back - unless the
 * controller could not be proven to have stopped mastering
 * (HcdSvcDmaNotStopped) or a block remains in the DMA register at close.
 * Keep those allocations and their adapter for the boot, turn their
 * charges kept, and keep the driver image loaded. Each adapter retained
 * for a leftover block has a charge under the 64 MiB cap. The boot ledger
 * is shared by every image of the driver,
 * so an image Windows 98 SE or ME loads for a later start counts it too
 * (design record 0001, section 6.6).
 *
 * IRQL: PASSIVE_LEVEL (AllocateCommonBuffer and IoGetDmaAdapter require it).
 */

#include "rdcu_hcd.h"
#include "rdcu_hcdmap.h"
#include "xhci_hw.h"
#include "xhci_stage.h"
#include "xhci_pages.h"
#include "xhci_dbg.h"
#include "rdcu_ledger.h"

/* ----------------------------------------------------------------------- */
/* The boot ledger (task 48.33; design record 13 section 11.11.6)           */
/* ----------------------------------------------------------------------- */

/*
 * One for the driver image, not per controller, since a controller removed
 * and found again is a new FDO: the bytes of every allocation a controller
 * could name, at its allocation size in whole pages, charged before it is
 * made (rdcu_ledger.h). A charge is live while the allocation is, kept once
 * an unproven stop keeps it, and returned only when the allocation is
 * freed. At the first kept allocation the driver's DriverUnload is cleared,
 * under the ledger's lock, so the image and the ledger in it stay for the
 * boot.
 *
 * The cap is the boot's (design record 0001, section 6.6; roadmap question
 * 310): Windows 98 SE and ME may load a new image for a start after the
 * image that kept memory, and two images could serve controllers at once,
 * so the boot has one ledger (rdcu_ledger.h), the extension of a named
 * device object (HCD_LEDGER_DEVICE) with a spin lock of its own that every
 * image takes for every charge, return and keep. An image joins it at the
 * start of its first controller (HcdDmaOpen), finding it or making it, and
 * leaves it when it holds nothing (HcdDmaAdapterClose); the last image to leave
 * deletes it when nothing is kept, so an image that kept nothing unloads as
 * before. An image that kept memory never leaves, and is kept loaded.
 *
 * An image admits nothing until it has joined the boot ledger, noting the
 * first refusal, and tries to join again at each start, charge and keep; a
 * make that meets the name just taken by another image looks again. The
 * private ledger only holds what an image not joined could still hold.
 *
 * Locks: the image's HcdLedgerLock, then the joined ledger's own, never
 * the other way; both spin locks, taken at <= DISPATCH_LEVEL. Joining and
 * leaving, which open, make and delete the device at PASSIVE_LEVEL, are
 * serialised within the image by HcdLedgerGate, a synchronisation event
 * held by no one who holds a spin lock.
 */
static KSPIN_LOCK HcdLedgerLock;
static KEVENT HcdLedgerGate;
static RDCU_LEDGER HcdLedgerOwn;            /* this image's share          */
static RDCU_LEDGER_BOOT HcdLedgerPrivate;   /* used while not joined       */
static struct _HCD_LEDGER_DEVICE *HcdLedgerShared;  /* joined, or NULL     */
static ULONG HcdLedgerBlind;                /* a ledger exists, unreadable */
static ULONG HcdLedgerRefusalNoted;
static PDRIVER_OBJECT HcdLedgerDriver;

/* The boot ledger's device object: no PnP device, no I/O but the open an
 * image makes to find it. Kind where HCD_COMMON has it, which every
 * dispatch routine reads first, and Bytes, the extension's size, which a
 * reader checks before it reads further; the fields before Boot never
 * change, and Boot only grows, so another build reads what it can rely on
 * or nothing. */
typedef struct _HCD_LEDGER_DEVICE {
    ULONG Kind;                 /* HCD_KIND_LEDGER */
    ULONG Bytes;                /* sizeof(HCD_LEDGER_DEVICE) of its maker */
    KSPIN_LOCK Lock;            /* the boot ledger's own lock */
    PDEVICE_OBJECT Self;
    RDCU_LEDGER_BOOT Boot;
} HCD_LEDGER_DEVICE, *PHCD_LEDGER_DEVICE;

static const WCHAR hcdLedgerName[] = L"\\Device\\RdcuXhciLedger";

/* The locks a ledger operation holds, and the ledger it charges. */
typedef struct _HCD_LEDGER_HOLD {
    KIRQL Outer;
    KIRQL Inner;
    PHCD_LEDGER_DEVICE Rec;
    RDCU_LEDGER_BOOT *Boot;
} HCD_LEDGER_HOLD;

/* The image's ledger lock, then the joined boot ledger's; h->Boot the
 * ledger to charge, the boot's or the private one. IRQL: <=
 * DISPATCH_LEVEL. Neither lock held on entry; both, or the image's alone,
 * on return. */
static VOID hcdLedgerEnter(HCD_LEDGER_HOLD *h)
{
    KeAcquireSpinLock(&HcdLedgerLock, &h->Outer);
    h->Rec = HcdLedgerShared;
    if (h->Rec != NULL) {
        KeAcquireSpinLock(&h->Rec->Lock, &h->Inner);
        h->Boot = &h->Rec->Boot;
    } else {
        h->Boot = &HcdLedgerPrivate;
    }
}

/* The locks hcdLedgerEnter took, let go in the reverse order. IRQL:
 * DISPATCH_LEVEL, back to the caller's on return. */
static VOID hcdLedgerExit(HCD_LEDGER_HOLD *h)
{
    if (h->Rec != NULL) {
        KeReleaseSpinLock(&h->Rec->Lock, h->Inner);
    }
    KeReleaseSpinLock(&HcdLedgerLock, h->Outer);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* Task 49.29 (record 13 section 11.11.12), qemu only: the ledger's live and
 * kept totals on the 0xE9 channel, which outlives every controller: the
 * boot ledger's when joined, else the private one's. IRQL: <=
 * DISPATCH_LEVEL. Takes the ledger's locks; called without them. */
static VOID hcdLedgerPrint(const char *what)
{
    HCD_LEDGER_HOLD h;
    ULONG w[2];

    hcdLedgerEnter(&h);
    w[0] = h.Boot->Live;
    w[1] = h.Boot->Kept;
    hcdLedgerExit(&h);
    XHCI_DBG_WORDS(what, w, 2);
}
#endif

/* DriverEntry: the image's share empty, its private ledger empty, joined to
 * no boot ledger. IRQL: PASSIVE_LEVEL. No lock held; nothing else of the
 * image runs yet. */
VOID HcdDmaLedgerInit(PDRIVER_OBJECT driver)
{
    KeInitializeSpinLock(&HcdLedgerLock);
    KeInitializeEvent(&HcdLedgerGate, SynchronizationEvent, TRUE);
    HcdLedgerOwn.Live = 0;
    HcdLedgerOwn.Kept = 0;
    RdcuLedgerBootInit(&HcdLedgerPrivate);
    HcdLedgerShared = NULL;
    HcdLedgerBlind = 0;
    HcdLedgerRefusalNoted = 0;
    HcdLedgerDriver = driver;
}

/* The gate of joining and leaving. IRQL: PASSIVE_LEVEL. No spin lock held;
 * the gate not held by the caller on entry (taken), held on return. */
static VOID hcdLedgerGateTake(VOID)
{
    (VOID)KeWaitForSingleObject(&HcdLedgerGate, Executive, KernelMode, FALSE,
                                NULL);
}

/* The gate given back. IRQL: PASSIVE_LEVEL. The gate held on entry. */
static VOID hcdLedgerGateGive(VOID)
{
    (VOID)KeSetEvent(&HcdLedgerGate, IO_NO_INCREMENT, FALSE);
}

/* This image joins `rec`, carrying in what its private ledger holds: 1,
 * joined; 0, `rec` is being deleted. IRQL: PASSIVE_LEVEL (called so; the
 * work is under the spin locks). The gate held; takes the image's ledger
 * lock, then rec's. */
static ULONG hcdLedgerJoinRec(PHCD_LEDGER_DEVICE rec)
{
    KIRQL outer;
    KIRQL inner;
    ULONG joined;

    KeAcquireSpinLock(&HcdLedgerLock, &outer);
    KeAcquireSpinLock(&rec->Lock, &inner);
    joined = RdcuLedgerJoin(&rec->Boot, &HcdLedgerOwn);
    if (joined) {
        HcdLedgerShared = rec;
        RdcuLedgerBootInit(&HcdLedgerPrivate);
    }
    KeReleaseSpinLock(&rec->Lock, inner);
    KeReleaseSpinLock(&HcdLedgerLock, outer);
    return joined;
}

/* The open, close and cleanup of the boot ledger's device: an open from
 * kernel mode, an image looking for the ledger, succeeds; one from user mode is
 * refused, and every other request is not supported. IRQL: PASSIVE_LEVEL.
 * No lock held. */
NTSTATUS HcdDmaLedgerDispatch(PIRP irp)
{
    UCHAR major;

    major = IoGetCurrentIrpStackLocation(irp)->MajorFunction;
    if (major == IRP_MJ_CREATE) {
        return HcdCompleteIrp(irp,
                              (irp->RequestorMode == KernelMode)
                                  ? STATUS_SUCCESS
                                  : STATUS_ACCESS_DENIED,
                              0);
    }
    if (major == IRP_MJ_CLOSE || major == IRP_MJ_CLEANUP) {
        return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
    }
    return HcdCompleteIrp(irp, STATUS_NOT_SUPPORTED, 0);
}

/*
 * This image joins the boot ledger, when it has not and can: the one that
 * answers to the name, or one it makes. The open's reference is held until
 * the join is done, so a ledger its last image is deleting stays in memory
 * while it is looked at, and is then not joined (it is marked gone). A make
 * that meets the name taken (another image made it between this image's
 * look and its make) looks again, once. An image that has not joined
 * admits nothing (hcdLedgerCharge) and tries again at its next start or
 * charge: a device that is not a boot ledger of a layout this image can
 * read, an open that fails other than by the name not being there, or a
 * make that fails, each leaves it so (HcdLedgerBlind for the first two).
 * IRQL: PASSIVE_LEVEL (IoGetDeviceObjectPointer, IoCreateDevice). No spin
 * lock held; takes the gate, then the ledger's locks inside it.
 */
static VOID hcdLedgerJoin(PHCD_CONTROLLER hc)
{
    UNICODE_STRING name;
    PFILE_OBJECT file;
    PDEVICE_OBJECT device;
    PHCD_LEDGER_DEVICE rec;
    NTSTATUS status;
    ULONG joined;
    ULONG blind;
    ULONG pass;
    ULONG again;

    hcdLedgerGateTake();
    if (HcdLedgerShared != NULL) {
        hcdLedgerGateGive();
        return;
    }
    RtlInitUnicodeString(&name, hcdLedgerName);
    joined = 0;
    blind = 0;
    for (pass = 0; pass < 2 && !joined && !blind; pass++) {
        again = 0;
        file = NULL;
        device = NULL;
        status = IoGetDeviceObjectPointer(&name, FILE_READ_ATTRIBUTES, &file,
                                          &device);
        if (NT_SUCCESS(status)) {
            rec = (device != NULL)
                      ? (PHCD_LEDGER_DEVICE)device->DeviceExtension
                      : NULL;
            if (rec != NULL && rec->Kind == HCD_KIND_LEDGER &&
                rec->Bytes >= sizeof(HCD_LEDGER_DEVICE) &&
                RdcuLedgerBootUsable(&rec->Boot)) {
                joined = hcdLedgerJoinRec(rec);
            } else {
                blind = 1;
            }
            ObDereferenceObject(file);
        } else if (status != STATUS_OBJECT_NAME_NOT_FOUND &&
                   status != STATUS_OBJECT_PATH_NOT_FOUND) {
            blind = 1;
        } else {
            status = IoCreateDevice(HcdLedgerDriver,
                                    sizeof(HCD_LEDGER_DEVICE), &name,
                                    FILE_DEVICE_UNKNOWN, 0, FALSE, &device);
            if (NT_SUCCESS(status)) {
                rec = (PHCD_LEDGER_DEVICE)device->DeviceExtension;
                rec->Kind = HCD_KIND_LEDGER;
                rec->Bytes = sizeof(HCD_LEDGER_DEVICE);
                KeInitializeSpinLock(&rec->Lock);
                rec->Self = device;
                RdcuLedgerBootInit(&rec->Boot);
                joined = hcdLedgerJoinRec(rec);
                device->Flags &= ~DO_DEVICE_INITIALIZING;
            } else {
                XhciLogNote(&hc->Core->Hc, "dma.ledger.record",
                            (ULONG)status);
                again = (status == STATUS_OBJECT_NAME_COLLISION) ? 1UL : 0UL;
            }
        }
#if defined(XHCI_FLAVOUR_QEMU)
        XHCI_DBG_VALUE("dma.ledger: the boot ledger's open or make", status);
#endif
        if (!again) {
            break;
        }
    }
    HcdLedgerBlind = blind;
    hcdLedgerGateGive();
}

/* This image leaves the boot ledger when it holds nothing; the last image
 * to leave, with nothing kept, deletes it (any image may: the ledger names
 * its own device). IRQL: PASSIVE_LEVEL (IoDeleteDevice). No spin lock
 * held; takes the gate, then the ledger's locks inside it. */
static VOID hcdLedgerQuit(VOID)
{
    HCD_LEDGER_HOLD h;
    PDEVICE_OBJECT gone;

    gone = NULL;
    hcdLedgerGateTake();
    hcdLedgerEnter(&h);
    if (h.Rec != NULL && RdcuLedgerIdle(&HcdLedgerOwn)) {
        if (RdcuLedgerLeave(h.Boot)) {
            gone = h.Rec->Self;
        }
        HcdLedgerShared = NULL;
        RdcuLedgerBootInit(&HcdLedgerPrivate);
    }
    hcdLedgerExit(&h);
    if (gone != NULL) {
        IoDeleteDevice(gone);
    }
    hcdLedgerGateGive();
}

/* The image kept for the rest of the boot, whatever kept it: an unproven
 * stop's memory below, or mode 4's refusal table, whose entries must
 * outlive every device object (design record 15 section 4.5.4). Under the
 * ledger's lock, as the kept memory's own clearing is. IRQL: <=
 * DISPATCH_LEVEL. */
VOID HcdDmaKeepImage(VOID)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&HcdLedgerLock, &oldIrql);
    if (HcdLedgerDriver != NULL) {
        HcdLedgerDriver->DriverUnload = NULL;
    }
    KeReleaseSpinLock(&HcdLedgerLock, oldIrql);
}

/* Returns 0, nothing charged, past the cap, which counts every live and
 * kept byte of the boot ledger, or while the image has not joined it
 * (rdcu_ledger.h, RdcuLedgerRefuses; the first such refusal noted). An
 * image not joined tries to join first. IRQL: PASSIVE_LEVEL (hcdLedgerJoin;
 * hcdDmaAlloc, the one caller, runs there). Takes the gate, then the
 * ledger's locks; called without them. */
static ULONG hcdLedgerCharge(PHCD_CONTROLLER hc, ULONG bytes)
{
    HCD_LEDGER_HOLD h;
    ULONG fits;
    ULONG total;
    ULONG refuse;
    ULONG note;

    bytes = XhciStagePages(bytes);
    if (HcdLedgerShared == NULL) {
        /* Read without the lock: a stale answer only costs a look. */
        hcdLedgerJoin(hc);
    }
    hcdLedgerEnter(&h);
    refuse = RdcuLedgerRefuses(HcdLedgerBlind, (h.Rec != NULL) ? 1UL : 0UL);
    fits = (!refuse && RdcuLedgerCharge(h.Boot, &HcdLedgerOwn, bytes,
                                        XHCI_STAGE_LEDGER_CAP))
               ? 1UL
               : 0UL;
    total = RdcuLedgerAdd(h.Boot->Live, h.Boot->Kept);
    note = (refuse && !HcdLedgerRefusalNoted) ? 1UL : 0UL;
    if (note) {
        HcdLedgerRefusalNoted = 1;
    }
    hcdLedgerExit(&h);
    if (note) {
        XhciLogNote(&hc->Core->Hc, "dma.ledger.refuse", HcdLedgerBlind);
    }
    if (!fits) {
        XhciLogNote(&hc->Core->Hc, "dma.quarantine.cap", total);
#if defined(XHCI_FLAVOUR_QEMU)
        XHCI_DBG_VALUE("dma.ledger: REFUSED, bytes asked", bytes);
        hcdLedgerPrint("dma.ledger: at the refusal");
#endif
    }
    return fits;
}

/* A live charge given back with its allocation. IRQL: <= DISPATCH_LEVEL.
 * Takes the ledger's locks; called without them. */
static VOID hcdLedgerReturn(ULONG bytes)
{
    HCD_LEDGER_HOLD h;

    bytes = XhciStagePages(bytes);
    hcdLedgerEnter(&h);
    RdcuLedgerReturn(h.Boot, &HcdLedgerOwn, bytes);
    hcdLedgerExit(&h);
}

/* A live charge turned kept and the image kept for the boot; when the
 * image is joined to no boot ledger, one is looked for or made again, so
 * that its kept memory is counted and it admits charges again. IRQL:
 * PASSIVE_LEVEL (hcdLedgerJoin). Takes the ledger's locks, then the gate;
 * called without them. */
static VOID hcdLedgerKeep(PHCD_CONTROLLER hc, ULONG bytes)
{
    HCD_LEDGER_HOLD h;
    ULONG first;
    ULONG make;

    bytes = XhciStagePages(bytes);
    hcdLedgerEnter(&h);
    first = RdcuLedgerKeep(h.Boot, &HcdLedgerOwn, bytes);
    make = (h.Rec == NULL) ? 1UL : 0UL;
    if (HcdLedgerDriver != NULL) {
        HcdLedgerDriver->DriverUnload = NULL;
    }
    hcdLedgerExit(&h);
    hc->CommonBuffersKept++;
#if defined(XHCI_FLAVOUR_QEMU)
    hc->QemuDmaKept++;
    hc->QemuDmaKeptPages += bytes / PAGE_SIZE;
#endif
    if (first) {
        XhciLogNote(&hc->Core->Hc, "dma.quarantine.first", bytes);
    }
    if (make) {
        hcdLedgerJoin(hc);
    }
}

/* A common buffer of `bytes`, charged first and checked whole below 4 GB
 * (its high part 0 and its last byte below 4 GB); NULL otherwise, nothing
 * left charged. IRQL: PASSIVE_LEVEL; no spin lock held by the caller, the
 * ledger's locks taken and let go inside hcdLedgerCharge and
 * hcdLedgerReturn, none held across the DMA_OPERATIONS call. */
static PVOID hcdDmaAlloc(PHCD_CONTROLLER hc, ULONG bytes,
                         PPHYSICAL_ADDRESS pa)
{
    PVOID va;

    if (hc->Dma == NULL || bytes == 0 || !hcdLedgerCharge(hc, bytes)) {
        return NULL;
    }
    va = hc->Dma->DmaOperations->AllocateCommonBuffer(hc->Dma, bytes, pa,
                                                      TRUE);
    if (va != NULL &&
        (pa->HighPart != 0 || bytes - 1UL > 0xFFFFFFFFUL - pa->LowPart)) {
        hc->Dma->DmaOperations->FreeCommonBuffer(hc->Dma, bytes, *pa, va,
                                                 TRUE);
        va = NULL;
    }
    if (va == NULL) {
        hcdLedgerReturn(bytes);
    }
#if defined(XHCI_FLAVOUR_QEMU)
    if (va != NULL) {
        hc->QemuDmaMade++;
        hc->QemuDmaMadePages += XhciStagePages(bytes) / PAGE_SIZE;
    }
#endif
    return va;
}

/* Its release, or - a bus master that may still run holding it, which the
 * core has told (RdcuSvcDmaKeep, DmaKept) - kept for the boot, its charge
 * turned kept. IRQL: PASSIVE_LEVEL; no spin lock held by the caller, the
 * ledger's locks taken and let go inside hcdLedgerKeep and hcdLedgerReturn,
 * none held across the DMA_OPERATIONS call. */
static VOID hcdDmaFree(PHCD_CONTROLLER hc, ULONG bytes, PHYSICAL_ADDRESS pa,
                       PVOID va)
{
    if (va == NULL) {
        return;
    }
    if (hc->Dma == NULL || hc->DmaKept) {
        hcdLedgerKeep(hc, bytes);
        return;
    }
    hc->Dma->DmaOperations->FreeCommonBuffer(hc->Dma, bytes, pa, va, TRUE);
    hcdLedgerReturn(bytes);
#if defined(XHCI_FLAVOUR_QEMU)
    hc->QemuDmaFreed++;
    hc->QemuDmaFreedPages += XhciStagePages(bytes) / PAGE_SIZE;
#endif
}

/*
 * Task 47.30 (design record 13 section 11.10, point 2): the larger event
 * ring's block. 16 KiB first; when it has no 64 KiB-safe window
 * (XhciEventRingWindow) it is given back and 32 KiB asked for once, which
 * always has one. A refusal, a block above 4 GB or no window leaves the
 * start on the in-block ring, which every start carves anyway, so nothing
 * here can fail the start. IRQL: PASSIVE_LEVEL; no spin lock held by the
 * caller (the start, which runs with none), the ledger's locks taken and
 * let go inside hcdDmaAlloc and hcdDmaFree.
 */
static VOID hcdDmaEventRingOpen(PHCD_CONTROLLER hc)
{
    PHYSICAL_ADDRESS pa;
    PVOID va;
    ULONG bytes;
    ULONG offset;
    ULONG pass;
    ULONG first;
    ULONG refuse;

    hc->EvtBlockVa = NULL;
    hc->EvtBlockPa.LowPart = 0;
    hc->EvtBlockPa.HighPart = 0;
    hc->EvtBlockBytes = 0;
    hc->EvtRingVa = NULL;
    hc->EvtRingPa = 0;
    if (!hc->EvtWanted) {
        /* Task 49.35: which rule chose the smaller ring. */
        hc->EvtRoute = (hc->EvtPick == XHCI_EVT_PICK_HELD) ? HCD_EVT_ROUTE_HELD
                       : (hc->EvtPick == XHCI_EVT_PICK_DEFAULT)
                           ? HCD_EVT_ROUTE_DEFAULT
                           : HCD_EVT_ROUTE_VALUE;
        return;
    }
    first = 0;
    refuse = 0;
#if defined(XHCI_FLAVOUR_QEMU)
    if (hc->QemuEventRing == HCD_EVT_QEMU_SMALL) {
        hc->EvtRoute = HCD_EVT_ROUTE_TEST;
        return;
    }
    first = (hc->QemuEventRing == HCD_EVT_QEMU_WIDE) ? 1UL : 0UL;
    refuse = (hc->QemuEventRing == HCD_EVT_QEMU_REFUSE) ? 1UL : 0UL;
#endif
    hc->EvtRoute = HCD_EVT_ROUTE_REFUSED;
    for (pass = first; pass < 2; pass++) {
        bytes = (pass == 0) ? XHCI_EVENT_RING_BIG_BLOCK
                            : XHCI_EVENT_RING_BIG_WIDE;
        va = hcdDmaAlloc(hc, bytes, &pa);
        if (va == NULL) {
            return;
        }
        if (!refuse &&
            XhciEventRingWindow(pa.LowPart, bytes, XHCI_EVENT_RING_BIG_BYTES,
                                &offset)) {
            hc->EvtBlockVa = va;
            hc->EvtBlockPa = pa;
            hc->EvtBlockBytes = bytes;
            hc->EvtRingVa = (PVOID)((PUCHAR)va + offset);
            hc->EvtRingPa = pa.LowPart + offset;
            hc->EvtRoute = (pass == 0) ? HCD_EVT_ROUTE_BLOCK
                                       : HCD_EVT_ROUTE_WIDE;
            return;
        }
        hcdDmaFree(hc, bytes, pa, va);
    }
}

/* Its release with the controller block, under the same pin rule: a bus
 * master that may still run keeps it, counted. IRQL: PASSIVE_LEVEL; no spin
 * lock held by the caller, the ledger's locks taken and let go inside
 * hcdDmaFree. */
static VOID hcdDmaEventRingClose(PHCD_CONTROLLER hc)
{
    if (hc->EvtBlockVa != NULL) {
        hcdDmaFree(hc, hc->EvtBlockBytes, hc->EvtBlockPa, hc->EvtBlockVa);
    }
    hc->EvtBlockVa = NULL;
    hc->EvtBlockPa.LowPart = 0;
    hc->EvtBlockPa.HighPart = 0;
    hc->EvtBlockBytes = 0;
    hc->EvtRingVa = NULL;
    hc->EvtRingPa = 0;
}

/* The start's DMA: the boot's ledger joined, the DMA adapter made
 * (IoGetDmaAdapter) and the larger event ring's block asked for. IRQL:
 * PASSIVE_LEVEL (its one caller, hcdStartBody, the start); no spin lock held by
 * the caller (the start holds the door gate, an event), the ledger's gate and locks taken and let go inside
 * hcdLedgerJoin and hcdDmaAlloc. */
NTSTATUS HcdDmaOpen(PHCD_CONTROLLER hc)
{
    DEVICE_DESCRIPTION desc;
    ULONG mapRegisters;
    PHYSICAL_ADDRESS pa;
    PVOID va;
    PUCHAR p;
    ULONG i;

    p = (PUCHAR)&desc;
    for (i = 0; i < sizeof(desc); i++) {
        p[i] = 0;
    }
    desc.Version = DEVICE_DESCRIPTION_VERSION;
    desc.Master = TRUE;
    desc.ScatterGather = TRUE;
    desc.Dma32BitAddresses = TRUE;
    desc.InterfaceType = PCIBus;
    desc.MaximumLength = 0xFFFFFFFFUL;

    /* The boot's ledger joined before the first charge (design record
     * 0001, section 6.6); left again by HcdDmaAdapterClose. */
    hcdLedgerJoin(hc);
#if defined(XHCI_FLAVOUR_QEMU)
    /* Task 49.29 (record 13 section 11.11.12): this start's allocations
     * counted from 0, and what the ledger carries over printed. */
    hc->QemuDmaMade = 0;
    hc->QemuDmaMadePages = 0;
    hc->QemuDmaFreed = 0;
    hc->QemuDmaFreedPages = 0;
    hc->QemuDmaKept = 0;
    hc->QemuDmaKeptPages = 0;
    hcdLedgerPrint("dma.ledger: at the start, live/kept");
#endif
    mapRegisters = 0;
    hc->Dma = IoGetDmaAdapter(hc->Pdo, &desc, &mapRegisters);
    if (hc->Dma == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    hc->MapRegisters = mapRegisters;
    hc->MapGrantRaw = mapRegisters;

    /* The controller block and the enumeration's scratch are the adapter's
     * start's now (rdc-usb-core's xhci_adapt.c, RdcuCtlStart, through
     * RdcuSvcDmaAlloc below 4 GB; design record 0060, step W3), given back
     * by its release (HcdDmaClose, the adapter's). The core's notice that
     * this start's blocks are kept (RdcuSvcDmaKeep): none yet. */
    UNREFERENCED_PARAMETER(va);
    UNREFERENCED_PARAMETER(pa);
    hc->CommonVa = NULL;
    hc->CommonBytes = 0;
    hc->DmaKept = 0;
    hcdDmaEventRingOpen(hc);
    return STATUS_SUCCESS;
}

#if defined(XHCI_FLAVOUR_QEMU)
/* Task 49.29 (record 13 section 11.11.12): this start's allocations handed
 * to a caller (hcdDmaAlloc's own refusal of a range above 4 GB is not one),
 * freed and kept, in number and in pages, and those neither freed nor kept
 * (0 at an unproven stop with staging on; at staging 0 a kept device's own
 * blocks stay live), then the ledger after it. IRQL: PASSIVE_LEVEL; no spin
 * lock held by the caller, the ledger's locks taken and let go inside
 * hcdLedgerPrint, and the controller's spin lock inside the two
 * XhciLogNote calls. */
static VOID hcdDmaQemuTotals(PHCD_CONTROLLER hc)
{
    ULONG w[8];

    w[0] = hc->QemuDmaMade;
    w[1] = hc->QemuDmaMadePages;
    w[2] = hc->QemuDmaFreed;
    w[3] = hc->QemuDmaFreedPages;
    w[4] = hc->QemuDmaKept;
    w[5] = hc->QemuDmaKeptPages;
    w[6] = hc->QemuDmaMade - hc->QemuDmaFreed - hc->QemuDmaKept;
    w[7] = hc->QemuDmaMadePages - hc->QemuDmaFreedPages -
           hc->QemuDmaKeptPages;
    XHCI_DBG_WORDS("dma.alloc: made, freed, kept, left (n/pages each)", w,
                   8);
    XhciLogNote(&hc->Core->Hc, "dma.qemu.kept.pages", hc->QemuDmaKeptPages);
    XhciLogNote(&hc->Core->Hc, "dma.qemu.left", w[6]);
    hcdLedgerPrint("dma.ledger: after the release, live/kept");
}
#endif

/* This driver's part of the DMA close, after the core's release, whose
 * adapter's HcdDmaClose gave back the controller block and the scratch
 * (design record 0060, step W3): the contract's blocks left, the larger
 * event ring, then the DMA adapter and the boot's ledger. IRQL:
 * PASSIVE_LEVEL (its one caller, the release); no spin lock held by the caller,
 * the ledger's locks taken and let go inside the functions it calls. */
VOID HcdDmaAdapterClose(PHCD_CONTROLLER hc)
{
    BOOLEAN blocksKept;

    if (hc->Dma == NULL) {
        /* A start that failed before its adapter, or a second release:
         * the boot's ledger left if the image holds nothing. */
        hcdLedgerQuit();
        return;
    }
    /* Account for blocks the core or host left pinned before closing
     * the event ring and deciding whether the adapter can be returned. */
    blocksKept = HcdDmaBlocksRelease(hc);
    hcdDmaEventRingClose(hc);
    if (hc->DmaKept || blocksKept) {
        /* A retained common buffer requires its adapter for the boot.
         * Driver Verifier checks this on PutDmaAdapter (record 0116). */
        hc->Dma = NULL;
#if defined(XHCI_FLAVOUR_QEMU)
        hcdDmaQemuTotals(hc);
#endif
        return;
    }
    hc->Dma->DmaOperations->PutDmaAdapter(hc->Dma);
    hc->Dma = NULL;
#if defined(XHCI_FLAVOUR_QEMU)
    hcdDmaQemuTotals(hc);
#endif
    /* Everything this start held given back: the boot's ledger left if no
     * other controller of the image holds anything (design record 0001,
     * section 6.6). */
    hcdLedgerQuit();
}

/*
 * A stream endpoint's block (31-A.1; xhci_stream.h, XhciStreamLayout): the
 * Primary Stream Context Array and every stream's ring, one allocation per
 * endpoint with streams open - the second-allocation route design record 13
 * section 11.2 left for streams, since the fixed block's ring pool is sized
 * for endpoints, not for 31 rings at a time. Whole pages, cache-enabled as
 * the main block is, below 4 GB by the adapter's Dma32BitAddresses; NULL
 * when the allocation fails or lands above 4 GB, which no pointer field
 * here can name. IRQL: PASSIVE_LEVEL; no spin lock held by the caller, the
 * ledger's locks taken and let go inside hcdDmaAlloc.
 */
PVOID HcdDmaBlockAlloc(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR *pa)
{
    PHYSICAL_ADDRESS full;
    PVOID va;

    /* hcdDmaAlloc gives no block whose high part is not 0, so the device
     * address is the whole address. */
    va = hcdDmaAlloc(hc, bytes, &full);
    if (va != NULL) {
        *pa = full.LowPart;
    }
    return va;
}

/* Its release, once the controller holds no pointer into it - or, while a
 * bus master may still run (CommonBufferPinned), kept for good and counted,
 * as the main block is kept (HcdDmaAdapterClose). IRQL: PASSIVE_LEVEL; no
 * spin lock held by the caller, the ledger's locks taken and let go inside
 * hcdDmaFree. */
VOID HcdDmaBlockFree(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR pa,
                      PVOID va)
{
    PHYSICAL_ADDRESS full;

    full.LowPart = pa;
    full.HighPart = 0;
    hcdDmaFree(hc, bytes, full, va);
}

/* One its caller cannot give back (hcd_cfg.c, a ring page it could not
 * retire): kept, its charge turned kept. IRQL: PASSIVE_LEVEL; no spin lock held
 * by the caller, the ledger's locks taken and let go inside hcdLedgerKeep. */
VOID HcdDmaBlockKeep(PHCD_CONTROLLER hc, ULONG bytes)
{
    hcdLedgerKeep(hc, bytes);
}

/* ----------------------------------------------------------------------- */
/* The map pump (26-A.5; design record 13 section 11.3; record 0060, 6.2)  */
/* ----------------------------------------------------------------------- */

/*
 * Every piece of a transfer with data (design record 0060, section 6.2;
 * HCD_URB_XFER, hcd_io.c) reaches the controller through the adapter's map
 * registers, as in 3.4.2.0: AllocateAdapterChannel for the pages the piece
 * spans, MapTransfer per physically contiguous run in the execution
 * routine, the runs made into the transfer's page list (the contract's
 * Pages: device addresses of whole aligned pages but for the piece's first
 * and last byte, 32-bit), and at the piece's end FlushAdapterBuffers then
 * FreeMapRegisters (HcdDmaUxUnmap). A piece whose runs do not fit that
 * form goes by a bounce block instead (hcd_io.c), its registers given back
 * at once. With RdcUsbDmaStaging 1 the core copies through staging and
 * reads no page; the pieces are mapped all the same, since the contract's
 * submit takes no transfer with data and no device address. The pump runs
 * one channel request at a time - the request borrows the controller FDO's
 * own wait block, so a second one cannot be outstanding. MapDoneDpc
 * retires ordinary grants. A proven inline own-client UAS grant can
 * retire when the allocation call returns (record 0268 section 3).
 * MapsSynchronous and MapsDeferred count in-call versus later grants.
 * MapLock is never held across a DMA_OPERATIONS call.
 */

static IO_ALLOCATION_ACTION NTAPI hcdMapExecute(PDEVICE_OBJECT DeviceObject,
                                                PIRP Irp,
                                                PVOID MapRegisterBase,
                                                PVOID Context);

/* The piece's first byte's CPU address in the client's MDL. IRQL: any;
 * takes no lock. */
static PUCHAR hcdUxVa(PHCD_URB_XFER u)
{
    return (PUCHAR)MmGetMdlVirtualAddress(u->Mdl) + u->PieceStart;
}

/*
 * On x86 NT 4.0 and later, the public NT DDK inlines
 * KeGetCurrentProcessorNumber. NT 3.x and an unknown platform supply no
 * proof and use the DPC path; an unread version (a boot start) counts as
 * NT 4.0 or later unless HcdPoolLegacyNt says NT 3.1 to 4.0. On amd64
 * the WDK's per-processor PCR pointer avoids group-local numbers. At DISPATCH_LEVEL the allocating
 * context cannot migrate. VMM (98 and ME) needs only a constant identity
 * because it is single-processor. These reads add no imports.
 * IRQL: DISPATCH_LEVEL. No lock needed; MapLock may be held.
 */
static ULONG_PTR hcdMapProcessor(VOID)
{
#if defined(_M_AMD64)
    return (ULONG_PTR)KeGetPcr();
#else
    ULONG major;

    if (RdcuPlatIsVmm()) {
        return 1;
    }
    /* A boot start reads no version (major 0); then only NT 3.1 to 4.0,
     * which HcdPoolLegacyNt detects by the host's registry path, is
     * refused. */
    major = HcdPoolNtMajor();
    if (RdcuPlatIsNt() &&
        (major >= 4 || (major == 0 && !HcdPoolLegacyNt()))) {
        return (ULONG_PTR)KeGetCurrentProcessorNumber() + 1;
    }
    return 0;
#endif
}

/* Queue the grant's release, counted before publication. IRQL:
 * DISPATCH_LEVEL. Takes no lock; MapLock may be held. */
static VOID hcdMapQueueDone(PHCD_CONTROLLER hc)
{
    (VOID)InterlockedIncrement((PLONG)&hc->MapDpcsInFlight);
    if (!KeInsertQueueDpc(&hc->MapDoneDpc, NULL, NULL)) {
        (VOID)InterlockedDecrement((PLONG)&hc->MapDpcsInFlight);
    }
}

/* Publish a continuation before making the map idle. The reservation
 * keeps a producer from starting an ordinary head in the pump's turn.
 * IRQL: DISPATCH_LEVEL; caller holds MapLock. */
static VOID hcdMapPumpHandOff(PHCD_CONTROLLER hc)
{
    hc->MapGrantState = HCD_MAP_GRANT_KICK;
    HcdDmaMapKick(hc);
    hc->MapBusy = 0;
}

/* The removed entry is eligible. Keep ownership through the allocator's
 * return and any failure handoff, which can post back into this queue.
 * IRQL: DISPATCH_LEVEL; caller holds MapLock, released before returning
 * at oldIrql. XferLock is taken separately for the counters. */
static VOID hcdMapPump(PHCD_CONTROLLER hc, PHCD_URB_XFER u, KIRQL oldIrql)
{
    KIRQL innerIrql;
    NTSTATUS status;
    ULONG remaining;

    remaining = HCD_MAP_BUDGET;
    for (;;) {
        hc->MapGrantState = HCD_MAP_GRANT_CALLING;
        hc->MapProcessor = hcdMapProcessor();
        KeReleaseSpinLock(&hc->MapLock, DISPATCH_LEVEL);

        if (hc->PerfEnabled && remaining != HCD_MAP_BUDGET) {
            KeAcquireSpinLock(&hc->XferLock, &innerIrql);
            hc->PerfStages.PumpLoopStarts++;
            KeReleaseSpinLock(&hc->XferLock, innerIrql);
        }
        remaining--;
        /* The allocator may complete and free the transfer on success.
         * Only a refusal without a grant leaves it owned by this call. */
        u->MapBase = NULL;
        if (HCD_IO_UX_MEASURED(u)) {
            HcdTscStamp(&HcdIoUxPerf(u)->MapRequest);
        }
        status = hc->Dma->DmaOperations->AllocateAdapterChannel(
            hc->Dma, hc->Common.Self, u->MapCount, hcdMapExecute, u);

        KeAcquireSpinLock(&hc->MapLock, &innerIrql);
        hc->MapInCall = 0;
        if (!NT_SUCCESS(status)) {
            hc->MapRefusals++;
            /* No request is outstanding: the drain must not see ASKED. */
            hc->MapPhase = HCD_MAP_PHASE_IDLE;
            KeReleaseSpinLock(&hc->MapLock, innerIrql);
            HcdIoUxMapped(u, 0);
            KeAcquireSpinLock(&hc->MapLock, &innerIrql);
        } else if (hc->MapGrantState != HCD_MAP_GRANT_INLINE) {
            if (hc->MapGrantState == HCD_MAP_GRANT_EARLY_DPC) {
                hc->MapGrantState = HCD_MAP_GRANT_DEFERRED;
                hcdMapQueueDone(hc);
            }
            break;
        } else if (hc->PerfEnabled) {
            /* Keep MapBusy set until the retirement is recorded. */
            KeReleaseSpinLock(&hc->MapLock, innerIrql);
            KeAcquireSpinLock(&hc->XferLock, &innerIrql);
            hc->PerfStages.PumpRetiredInline++;
            KeReleaseSpinLock(&hc->XferLock, innerIrql);
            KeAcquireSpinLock(&hc->MapLock, &innerIrql);
        }

        hc->MapPhase = HCD_MAP_PHASE_IDLE;
        hc->MapGrantState = HCD_MAP_GRANT_NONE;
        hc->MapGrantPump = 0;
        u = NULL;
        if (!IsListEmpty(&hc->MapQueue)) {
            u = CONTAINING_RECORD(hc->MapQueue.Flink, HCD_URB_XFER, MapLink);
        }
        if (NT_SUCCESS(status) && u == NULL) {
            hc->MapBusy = 0;
            break;
        }
        if (!NT_SUCCESS(status) || remaining == 0 || !u->PumpOk) {
            /* Count while busy so drain also waits for this update. */
            if (hc->PerfEnabled) {
                KeReleaseSpinLock(&hc->MapLock, innerIrql);
                KeAcquireSpinLock(&hc->XferLock, &innerIrql);
                hc->PerfStages.PumpHandOffs++;
                KeReleaseSpinLock(&hc->XferLock, innerIrql);
                KeAcquireSpinLock(&hc->MapLock, &innerIrql);
            }
            hcdMapPumpHandOff(hc);
            break;
        }
        (VOID)RemoveHeadList(&hc->MapQueue);
        hc->MapGrantPump = u->PumpOk;
        hc->MapInCall = 1;
        hc->MapPhase = HCD_MAP_PHASE_ASKED;
    }
    KeReleaseSpinLock(&hc->MapLock, oldIrql);
}

/* Start the next queued piece's channel request if none is outstanding.
 * IRQL: <= DISPATCH_LEVEL; no lock held on entry. Takes MapLock and, in
 * the pump, XferLock separately. */
static VOID hcdMapStart(PHCD_CONTROLLER hc, ULONG continuation)
{
    PLIST_ENTRY entry;
    PHCD_URB_XFER u;
    KIRQL oldIrql;
    KIRQL raised;
    NTSTATUS status;

    KeAcquireSpinLock(&hc->MapLock, &oldIrql);
    if (hc->MapGrantState == HCD_MAP_GRANT_KICK) {
        if (!continuation) {
            KeReleaseSpinLock(&hc->MapLock, oldIrql);
            return;
        }
        hc->MapGrantState = HCD_MAP_GRANT_NONE;
    }
    if (hc->MapBusy || hc->MapQuarantined || IsListEmpty(&hc->MapQueue)) {
        KeReleaseSpinLock(&hc->MapLock, oldIrql);
        return;
    }
    entry = RemoveHeadList(&hc->MapQueue);
    hc->MapBusy = 1;
    hc->MapInCall = 1;
    hc->MapPhase = HCD_MAP_PHASE_ASKED;
    u = CONTAINING_RECORD(entry, HCD_URB_XFER, MapLink);
    hc->MapGrantPump = u->PumpOk;
    if (hc->MapGrantPump) {
        hcdMapPump(hc, u, oldIrql);
        return;
    }
    KeReleaseSpinLock(&hc->MapLock, oldIrql);

    KeRaiseIrql(DISPATCH_LEVEL, &raised);
    if (HCD_IO_UX_MEASURED(u)) {
        HcdTscStamp(&HcdIoUxPerf(u)->MapRequest);
    }
    status = hc->Dma->DmaOperations->AllocateAdapterChannel(
        hc->Dma, hc->Common.Self, u->MapCount, hcdMapExecute, u);
    /* Under the lock, so the drain's quarantine never sees a request still
     * inside this call as one only the HAL holds. An ordinary grant's
     * remote DPC may already have started an eligible request. Leave
     * that allocator's state to its pump turn. */
    KeAcquireSpinLock(&hc->MapLock, &oldIrql);
    if (!hc->MapGrantPump) {
        hc->MapInCall = 0;
    }
    KeReleaseSpinLock(&hc->MapLock, oldIrql);
    if (!NT_SUCCESS(status)) {
        hc->MapRefusals++;
        KeAcquireSpinLock(&hc->MapLock, &oldIrql);
        hc->MapBusy = 0;
        hc->MapPhase = HCD_MAP_PHASE_IDLE;
        KeReleaseSpinLock(&hc->MapLock, oldIrql);
        u->MapBase = NULL;
        /* Nothing acquired: the URB ends as a failed map does. */
        HcdIoUxMapped(u, 0);
        HcdDmaMapKick(hc);
    }
    KeLowerIrql(raised);
}

/*
 * The channel's release, queued only by the execution routine: a DPC queued
 * on this processor from DISPATCH_LEVEL runs after the routine has
 * returned. For an eligible grant, the allocation call must also have
 * returned. IRQL: DISPATCH_LEVEL (a DPC); no lock held on entry, MapLock
 * and XferLock taken separately.
 */
static VOID NTAPI hcdMapDoneDpc(PKDPC Dpc, PVOID Context, PVOID Arg1,
                                PVOID Arg2)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG resume;

    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(Arg1);
    UNREFERENCED_PARAMETER(Arg2);
    hc = (PHCD_CONTROLLER)Context;
    resume = 1;
    KeAcquireSpinLock(&hc->MapLock, &oldIrql);
    if (hc->MapGrantPump) {
        if (hc->MapInCall) {
            /* A remote grant's DPC can arrive while the allocator is active. */
            hc->MapGrantState = HCD_MAP_GRANT_EARLY_DPC;
            resume = 0;
        } else {
            hc->MapGrantPump = 0;
            hc->MapGrantState = HCD_MAP_GRANT_NONE;
        }
    }
    if (resume) {
        hc->MapBusy = 0;
        hc->MapPhase = HCD_MAP_PHASE_IDLE;
    }
    KeReleaseSpinLock(&hc->MapLock, oldIrql);
    if (hc->PerfEnabled) {
        KeAcquireSpinLock(&hc->XferLock, &oldIrql);
        hc->PerfStages.MapDoneDpcs++;
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
    }
    if (resume) {
        hcdMapStart(hc, 0);
    }
    (VOID)InterlockedDecrement((PLONG)&hc->MapDpcsInFlight);
}

/* The pump restarted from a DPC. IRQL: DISPATCH_LEVEL (a DPC routine); no
 * lock held on entry. */
static VOID NTAPI hcdMapDpc(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    PHCD_CONTROLLER hc;

    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(Arg1);
    UNREFERENCED_PARAMETER(Arg2);
    hc = (PHCD_CONTROLLER)Context;
    hcdMapStart(hc, 1);
    (VOID)InterlockedDecrement((PLONG)&hc->MapDpcsInFlight);
}

/* Restart the pump from its DPC, counted at queue time as the event DPC is
 * (the stop waits the count out). IRQL: <= DISPATCH_LEVEL; takes no lock
 * and may be called with MapLock held. */
VOID HcdDmaMapKick(PHCD_CONTROLLER hc)
{
    (VOID)InterlockedIncrement((PLONG)&hc->MapDpcsInFlight);
    if (!KeInsertQueueDpc(&hc->MapDpc, NULL, NULL)) {
        (VOID)InterlockedDecrement((PLONG)&hc->MapDpcsInFlight);
    }
}

/*
 * The execution routine: the piece mapped run by run into the transfer's
 * page list (design record 0060, section 6.2; RdcuWsvcPagesAdd, the pure
 * unit's): every run but the piece's first begins on a page and every run
 * but its last ends on one, each run's pages listed in order, the first's
 * offset the list's PageOffset - the contract's form, which the core cuts
 * into each chunk's list one element a page (rdc-usb-core's
 * xhci_pages.c). The first run that breaks the form,
 * or more pages than the list holds, sends the piece to a bounce block: the
 * rest is still mapped, so that the flush covers what was mapped, and the
 * registers are given back at once, nothing having moved through them. A
 * run past 4 GB, or one MapTransfer answers with no bytes, fails the piece
 * (AGENTS.md: no physical address above 4 GB is assumed usable). The
 * registers of a mapped piece are kept until HcdDmaUxUnmap. IRQL:
 * DISPATCH_LEVEL; no lock held on entry.
 */
static IO_ALLOCATION_ACTION NTAPI hcdMapExecute(PDEVICE_OBJECT DeviceObject,
                                                PIRP Irp,
                                                PVOID MapRegisterBase,
                                                PVOID Context)
{
    PHCD_CONTROLLER hc;
    PHCD_URB_XFER u;
    PHYSICAL_ADDRESS pa;
    RDCU_WSVC_PAGE_LIST list;
    PUCHAR va;
    KIRQL oldIrql;
    ULONG done;
    ULONG run;
    ULONG ok;
    ULONG fit;
    ULONG quarantined;
    ULONG synchronous;
    ULONG inlineGrant;
    BOOLEAN toDevice;
    HCD_PERF_URB *perf;
    XHCI_XSTAT_STAMP executed;

    UNREFERENCED_PARAMETER(Irp);
    hc = (PHCD_CONTROLLER)DeviceObject->DeviceExtension;
    u = (PHCD_URB_XFER)Context;
    /* Entered, or quarantined by a fail-closed stop that could not wait
     * for it (HcdDmaMapDrain): decided under the lock the drain decides
     * under. A quarantined request touches nothing but this FDO's
     * extension, which its REMOVE keeps - not the transfer, the adapter
     * pointer the stop dropped, or the pump - and hands the registers it
     * was just given straight back. */
    KeAcquireSpinLock(&hc->MapLock, &oldIrql);
    inlineGrant = 0;
    quarantined = hc->MapQuarantined;
    if (quarantined) {
        hc->MapsQuarantinedLate++;
    } else {
        hc->MapPhase = HCD_MAP_PHASE_ROUTINE;
        if (hc->MapGrantPump) {
            inlineGrant = HcdMapInline(hc->MapGrantState == HCD_MAP_GRANT_CALLING &&
                                       hc->MapInCall, hc->MapProcessor, hcdMapProcessor());
            hc->MapGrantState = inlineGrant ? HCD_MAP_GRANT_INLINE : HCD_MAP_GRANT_DEFERRED;
        }
    }
    KeReleaseSpinLock(&hc->MapLock, oldIrql);
    if (quarantined) {
        return DeallocateObject;
    }
    synchronous = hc->MapInCall;
    if (synchronous) {
        hc->MapsSynchronous++;
    } else {
        hc->MapsDeferred++;
    }
    if (HCD_IO_UX_MEASURED(u)) {
        HcdTscStamp(&executed);
        perf = HcdIoUxPerf(u);
        if (u->PieceStart == 0) {
            perf->Map = executed;
        }
        KeAcquireSpinLock(&hc->XferLock, &oldIrql);
        if (synchronous) {
            hc->PerfStages.MapsInline++;
        } else {
            hc->PerfStages.MapsDeferred++;
            HcdPerfMeasure(&hc->PerfStages.DeferredMap, &hc->PerfStages.Discarded,
                           &hc->PerfStages.Crossed, &perf->MapRequest, &executed);
        }
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
    }
    u->MapBase = MapRegisterBase;
    toDevice = (BOOLEAN)(u->X.Xfer.Direction == RDCU_DIR_OUT);
    va = hcdUxVa(u);
    RdcuWsvcPagesBegin(&list, (RDCU_WSVC_U32 *)u->Pages, u->PageRoom);
    ok = 1;
    done = 0;
    while (done < u->Piece) {
        run = u->Piece - done;
        pa = hc->Dma->DmaOperations->MapTransfer(hc->Dma, u->Mdl,
                                                 MapRegisterBase, va + done,
                                                 &run, toDevice);
        if (pa.HighPart != 0 ||
            !RdcuWsvcPagesAdd(&list, pa.LowPart, run, done, u->Piece)) {
            ok = 0;
            break;
        }
        done += run;
    }
    fit = list.Fit;
    if (ok && fit) {
        u->X.Xfer.Pages = u->Pages;
        u->X.Xfer.PageCount = list.Count;
        u->X.Xfer.PageOffset = list.First;
    } else if (MapRegisterBase != NULL) {
        /* Nothing moved through them: flushed over what was mapped, and
         * given back now. */
        (VOID)hc->Dma->DmaOperations->FlushAdapterBuffers(
            hc->Dma, u->Mdl, MapRegisterBase, va, done, toDevice);
        hc->Dma->DmaOperations->FreeMapRegisters(hc->Dma, MapRegisterBase,
                                                 u->MapCount);
        u->MapBase = NULL;
    } else {
        u->MapBase = NULL;
    }

    /*
     * The channel is not free until this routine has returned (the
     * AllocateAdapterChannel contract). The allocator retires proven inline
     * grants on return. Otherwise the DPC is queued on this processor and
     * cannot run before this DISPATCH_LEVEL code has left. It is counted
     * before anything is cleared
     * so the stop's drain cannot see an idle pump meanwhile (batch (c)).
     * The piece is handed on after the count, and touched no more here: its
     * URB may end inside the call.
     */
    if (!inlineGrant) {
        hcdMapQueueDone(hc);
    }
    HcdIoUxMapped(u, !ok ? 0UL : fit ? 1UL : 2UL);
    return DeallocateObjectKeepRegisters;
}

/* A piece queued for its map registers, reckoned from the pages it spans,
 * and the pump started. IRQL: <= DISPATCH_LEVEL; takes MapLock, no lock
 * held on entry. */
VOID HcdDmaUxQueue(PHCD_CONTROLLER hc, PHCD_URB_XFER u)
{
    KIRQL oldIrql;

    u->MapBase = NULL;
    u->MapCount = ADDRESS_AND_SIZE_TO_SPAN_PAGES(hcdUxVa(u), u->Piece);
    KeAcquireSpinLock(&hc->MapLock, &oldIrql);
    InsertTailList(&hc->MapQueue, &u->MapLink);
    KeReleaseSpinLock(&hc->MapLock, oldIrql);
    hcdMapStart(hc, 0);
}

/* Wide staged isochronous IN bypasses this HAL path (record 0063,
 * section 14.6). A mapped piece's end flushes and gives back its registers; a NULL base
 * (the register-free adapter) holds none. IRQL: <= DISPATCH_LEVEL (raised
 * for the call); no lock held. */
VOID HcdDmaUxUnmap(PHCD_CONTROLLER hc, PHCD_URB_XFER u)
{
    KIRQL oldIrql;

    if (u->MapBase == NULL) {
        return;
    }
    KeRaiseIrql(DISPATCH_LEVEL, &oldIrql);
    (VOID)hc->Dma->DmaOperations->FlushAdapterBuffers(
        hc->Dma, u->Mdl, u->MapBase, hcdUxVa(u), u->Piece,
        (BOOLEAN)(u->X.Xfer.Direction == RDCU_DIR_OUT));
    hc->Dma->DmaOperations->FreeMapRegisters(hc->Dma, u->MapBase,
                                             u->MapCount);
    KeLowerIrql(oldIrql);
    u->MapBase = NULL;
}


/* The pump's objects, the completion list and the slow requests, once,
 * beside the controller's other objects, staging's (hcd_stage.c) and the
 * transfer object's (hcd_io.c). IRQL: PASSIVE_LEVEL; no lock held. */
VOID HcdDmaInitObjects(PHCD_CONTROLLER hc)
{
    KeInitializeSpinLock(&hc->MapLock);
    InitializeListHead(&hc->MapQueue);
    InitializeListHead(&hc->Core->DoneList);
    KeInitializeDpc(&hc->MapDpc, hcdMapDpc, hc);
    KeInitializeDpc(&hc->MapDoneDpc, hcdMapDoneDpc, hc);
    hc->MapBusy = 0;
    hc->MapGrantPump = 0;
    hc->MapGrantState = HCD_MAP_GRANT_NONE;
    hc->MapPhase = HCD_MAP_PHASE_IDLE;
    hc->MapQuarantined = 0;
    hc->MapDpcsInFlight = 0;
    hc->UxWorkInFlight = 0;
    KeInitializeSpinLock(&hc->DmaBlocksLock);
    hc->DmaBlocks = NULL;
    HcdStageInitObjects(hc);
    HcdIoInitObjects(hc);
}

/* How many 1 ms waits - each a clock tick at most, so at least 0.1 s and
 * under 2 s - a fail-closed stop gives a channel request the HAL still
 * holds before it quarantines it (HcdDmaMapDrain). */
#define HCD_MAP_QUARANTINE_ROUNDS 100UL

/*
 * At a stop, before the adapter goes: no pump DPC, channel request or
 * bounce block's work item (hcd_io.c) may still be live. IRQL:
 * PASSIVE_LEVEL; no lock held on entry.
 *
 * One case cannot be waited out. A stop that could not prove the
 * controller stopped mastering (CommonBufferPinned) keeps every transfer
 * the core holds and the map registers its pieces hold, so a channel
 * request the HAL queued for want of registers may never be granted, and
 * there is no way to withdraw one (AllocateAdapterChannel has no cancel
 * before DMA version 3). Once it has stayed asked, with nothing of the
 * pump running, through HCD_MAP_QUARANTINE_ROUNDS waits, it is quarantined
 * instead, under MapLock, so its routine either had entered already - and
 * is waited for - or will find the mark: the pump stays closed, the HAL's
 * late call hands its registers back and touches nothing else
 * (hcdMapExecute), no start runs on this FDO again (hcd_pnp.c), and its
 * REMOVE keeps the device object, whose wait block the HAL still holds
 * and whose extension the late call reads, for the life of the system,
 * as the kept common buffer and adapter are. Not run: it needs real map
 * registers (2000 under PAE, 32-bit Vista to 10 with memory above 4 GB)
 * and a controller that would not stop.
 */
VOID HcdDmaMapDrain(PHCD_CONTROLLER hc)
{
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG asked;
    ULONG busy;

    asked = 0;
    for (;;) {
        busy = 1;
        KeAcquireSpinLock(&hc->MapLock, &oldIrql);
        if (hc->MapDpcsInFlight == 0) {
            busy = hc->MapBusy;
            if (busy && hc->Core->CommonBufferPinned && !hc->MapInCall &&
                hc->MapPhase == HCD_MAP_PHASE_ASKED) {
                asked++;
                if (asked >= HCD_MAP_QUARANTINE_ROUNDS) {
                    hc->MapQuarantined = 1;
                    busy = 0;
                }
            } else {
                asked = 0;
            }
        }
        KeReleaseSpinLock(&hc->MapLock, oldIrql);
        if (!busy && hc->UxWorkInFlight != 0) {
            busy = 1;
        }
        if (!busy) {
            break;
        }
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    if (hc->MapQuarantined) {
        XhciLogNote(&hc->Core->Hc, "dma.map.quarantined", asked);
    }
}

/* IRQL: PASSIVE_LEVEL; no spin lock held. Read the core's cumulative kept
 * count after release while the host's DMA ledger is still joined. */
VOID HcdDmaWideAccount(PHCD_CONTROLLER hc)
{
    RDCU_XHCI_STAGE_SNAPSHOT stage;
    ULONG kept;

    stage.Size = sizeof(stage);
    if (RdcuXhciStageSnapshot(hc->Ctl, &stage) != RDCU_OK) {
        return;
    }
    kept = stage.WidePoolsKept - hc->WidePoolsAccounted;
    hc->WidePoolsAccounted = stage.WidePoolsKept;
    if (kept != 0) {
        hc->CommonBuffersKept += kept;
        XhciLogNote(&hc->Core->Hc, "xfer.wide.kept", kept);
    }
}
