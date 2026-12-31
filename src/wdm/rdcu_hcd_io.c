/*
 * hcd_io.c - what this host keeps of the URB transfer path: a device PDO's
 * request onto a pipe and back.
 *
 * Since design record 0060, step W4, a URB is one transfer of this
 * driver's (HCD_URB_XFER, hcd.h; the record's section 6.2), submitted to
 * rdc-usb-core through the contract (RdcuXferSubmit) and ended by its
 * callback. The transfer model the core runs it on - the records, the
 * pipes' waiting transfers, the cancel's marks and the completion pass -
 * is the core's adapter's (src/xhci/xhci_adapt.c), which lays out the
 * device's, the pipe's and the record's host parts itself; this driver
 * keeps nothing in a core record.
 *
 * What stays here: the time-stamp counter's service, the URB's transfer
 * (its fill from the URB, its references, the split of a URB longer than
 * a piece, the callback's three ends), the IRP's cancel routine and a
 * function PDO's cancel (RdcuXferCancelOne), the device's gate for the
 * request path's calls, the park and the refusals.
 *
 * The device record lives while any URB holds it: hcd_urb.c takes a
 * reference (Refs) under PdoListLock while the PDO still names the record,
 * and every IRP that reaches HcdIoSubmit returns it at its end.
 *
 * IRQL: <= DISPATCH_LEVEL unless a function says otherwise.
 */

#include <ntddk.h>
#include <usbdi.h>
#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "xhci_xfer.h"
#include "xhci_pipe.h"
#include "xhci_dbg.h"
#include "xhci_stage.h"

/* ----------------------------------------------------------------------- */
/* The time-stamp counter (task 36.21; hcd.h)                               */
/* ----------------------------------------------------------------------- */

#if defined(_M_AMD64)
/* The compiler's CPUID intrinsic (intrin.h's declaration; wdm.h has none). */
void __cpuid(int info[4], int leaf);
#pragma intrinsic(__cpuid)
#endif

#if !defined(_M_AMD64)
/*
 * What this processor has of CPUID and RDTSC (issue 0024). Windows 98 and ME
 * run on processors with neither (a 486, some x86 systems on a chip), where
 * either instruction is an invalid opcode, in the kernel a stop. CPUID where
 * EFLAGS' ID bit can be changed, RDTSC where CPUID's leaf 1 says it (EDX bit
 * 4). A processor whose ID bit is fixed although its CPUID works (some
 * Vortex86) is taken to have neither: its times read 0 and nothing else
 * changes. Asked once; two processors that ask at once get the same answer
 * and store it whole. IRQL: any; takes no lock (the one word is stored whole).
 */
#define HCD_CPU_ASKED 1UL
#define HCD_CPU_CPUID 2UL
#define HCD_CPU_TSC   4UL
static volatile ULONG hcdCpuHas;

/* The processor's CPUID and RDTSC flags, asked on the first call. IRQL:
 * any; takes no lock and needs none held (see the note above). */
static ULONG hcdCpuAsk(VOID)
{
    ULONG id;
    ULONG leaves;
    ULONG edx1;
    ULONG has;

    if (hcdCpuHas != 0) {
        return hcdCpuHas;
    }
    id = 0;
    leaves = 0;
    edx1 = 0;
    /* CPUID is 0F A2, which MSVC 6.0's assembler does not name; EBX is the
     * caller's (hcdCpuId below). CPUID wrote EDX, and the compiler is not
     * told: it is set to 0 at the end, as hcdCpuId does. */
    __asm {
        push ebx
        pushfd
        pop eax
        mov ecx, eax
        xor eax, 200000h
        push eax
        popfd
        pushfd
        pop eax
        push ecx
        popfd
        xor eax, ecx
        and eax, 200000h
        mov id, eax
        jz none
        xor eax, eax
        _emit 0x0F
        _emit 0xA2
        mov leaves, eax
        test eax, eax
        jz none
        mov eax, 1
        xor ecx, ecx
        _emit 0x0F
        _emit 0xA2
        mov edx1, edx
    none:
        pop ebx
        xor edx, edx
    }
    has = HCD_CPU_ASKED;
    if (id != 0 && leaves != 0) {
        has |= HCD_CPU_CPUID;
        if ((edx1 & 0x10UL) != 0) {
            has |= HCD_CPU_TSC;
        }
    }
    hcdCpuHas = has;
    return has;
}
#endif

/* The processor's time-stamp count, low and high words; 0 where the
 * processor has none. RdcuSvcClockFine's count; the interim names
 * HcdTscRead and HcdTscStamp are the adapter's, over that service (design
 * record 0060, step W3). IRQL: any; takes no lock. */
static VOID hcdTscOwn(PULONG lo, PULONG hi)
{
#if defined(_M_AMD64)
    ULONG64 tsc;

    tsc = ReadTimeStampCounter();
    *lo = (ULONG)tsc;
    *hi = (ULONG)(tsc >> 32);
#else
    ULONG l;
    ULONG h;

    if ((hcdCpuAsk() & HCD_CPU_TSC) == 0) {
        *lo = 0;
        *hi = 0;
        return;
    }
    /* RDTSC, 0F 31: MSVC 6.0's assembler has no mnemonic for it. */
    __asm {
        _emit 0x0F
        _emit 0x31
        mov l, eax
        mov h, edx
    }
    *lo = l;
    *hi = h;
#endif
}

/* The initial APIC ID of the processor running this, CPUID leaf 1's EBX
 * bits 31:24 (0 where there is none). IRQL: any; takes no lock and needs
 * none held. */
static ULONG hcdCpuId(VOID)
{
#if defined(_M_AMD64)
    int info[4];

    __cpuid(info, 1);
    return ((ULONG)info[1] >> 24) & 0xFFUL;
#else
    ULONG b;

    if ((hcdCpuAsk() & HCD_CPU_CPUID) == 0) {
        return 0;
    }
    /* CPUID, 0F A2, which MSVC 6.0's assembler does not name either. CPUID
     * writes EAX, EBX, ECX and EDX, and the emitted bytes tell the compiler
     * none of that. EAX, ECX and EDX are scratch across a call. EBX is the
     * caller's, and merely reading it here does not make MSVC 6.0 save it
     * (the built function had no push of EBX). So it is saved and restored
     * by hand: without that, RdcuSvcClockFine's `raised`, which it keeps in EBX,
     * read CPUID's EBX, and KeLowerIrql ran with an unset IRQL inside the
     * event DPC - STOP 0xB8 on Windows 2000 at the first enumeration
     * (p36-int smoke leg). */
    __asm {
        push ebx
        mov eax, 1
        xor ecx, ecx
        _emit 0x0F
        _emit 0xA2
        mov b, ebx
        pop ebx
        xor edx, edx
    }
    return (b >> 24) & 0xFFUL;
#endif
}

/* The contract's fine clock (rdcuhost.h, RdcuSvcClockFine; design record
 * 0060, section 3): the time-stamp count and the processor it was read on.
 * Below DISPATCH_LEVEL the IRQL is raised for the pair, so the count and
 * the processor's ID come from one processor. Context: any. IRQL: any;
 * takes no lock. */
void RdcuSvcClockFine(RDCU_U32 *lo, RDCU_U32 *hi, RDCU_U32 *cpu)
{
    KIRQL oldIrql;
    ULONG raised;
    ULONG l;
    ULONG h;

    raised = (KeGetCurrentIrql() < DISPATCH_LEVEL) ? 1UL : 0UL;
    if (raised) {
        KeRaiseIrql(DISPATCH_LEVEL, &oldIrql);
    }
    *cpu = (RDCU_U32)hcdCpuId();
    hcdTscOwn(&l, &h);
    if (raised) {
        KeLowerIrql(oldIrql);
    }
    *lo = (RDCU_U32)l;
    *hi = (RDCU_U32)h;
}


/* ----------------------------------------------------------------------- */
/* The transfer object (design record 0060, section 6)                      */
/* ----------------------------------------------------------------------- */

/*
 * A URB is one transfer of this driver's (HCD_URB_XFER, hcd.h), made at its
 * dispatch and given to the core through the contract (RdcuXferSubmit), a
 * piece at a time: a bulk or interrupt URB longer than a piece's room is
 * made several transfers in turn, each submitted from the callback of the
 * one before (section 6.2, the split; rdcu_wsvc_pure.c). Each piece's
 * buffer is mapped through this driver's DMA adapter into the transfer's
 * page list (hcd_dma.c), or copied through a bounce block below 4 GB where
 * its runs do not fit the contract's page form. The callback writes the
 * URB back and ends it by today's ends: parked on its PDO when its device
 * left, else completed. An IRP's cancel routine marks its one transfer
 * (RdcuXferCancelOne, section 6.3).
 *
 * The request path - the dispatch, the map's routine, a cancel routine -
 * calls the core at DISPATCH_LEVEL holding no lock (question 1406). The
 * pipe a call names stays valid across it because the device's gate
 * (HCD_SLOT_HOST) counts the call: the thread closes the gate around its
 * service of the device's slow IRPs, the one path of this host that frees
 * a live device's pipes, and waits for the calls to end; a call that finds
 * it closed holds its submit, or owes its cancel, to the gate's opener. A
 * device's records go only once its references are gone, which a URB and
 * each cancel that calls the core hold; a function's pipes only after its
 * PDO's REMOVE, which waits for the URBs, and each such cancel's own
 * count, on it.
 */

#define HCD_UX_MAP_FAILED   0UL
#define HCD_UX_MAP_OK       1UL
#define HCD_UX_MAP_BOUNCE   2UL

static VOID hcdUxDone(RDCU_XFER *t);
static VOID hcdUxPieceStart(PHCD_URB_XFER u);
static VOID hcdUxSubmitPiece(PHCD_URB_XFER u);
static VOID hcdUxBounceQueue(PHCD_URB_XFER u);

/* The transfer a record's Client, or a callback's argument, is, when it is
 * this driver's: it completes in hcdUxDone, its Context names it, and it
 * carries the signature; NULL for a transfer of the core's own (an
 * enumeration's, the door's). The completion routine is asked first: the
 * Context of another transfer names a smaller object, and the signature
 * read there lies past its end, on a page that need not be there. The core
 * puts its own routine in a transfer's place only while the transfer ends
 * (HcdIoXferEnding), after the last copy, and gives this one back before
 * the callback. IRQL: any; takes no lock. */
PHCD_URB_XFER HcdIoUxOfClient(RDCU_XFER *t)
{
    PHCD_URB_XFER u;

    if (t == NULL || t->Complete != hcdUxDone || t->Context == NULL) {
        return NULL;
    }
    u = (PHCD_URB_XFER)t->Context;
    return (u->Signature == HCD_UX_SIGNATURE) ? u : NULL;
}

/* The transfer list, its lock and every slot's gate, once, at AddDevice
 * (HcdDmaInitObjects). IRQL: PASSIVE_LEVEL; takes no lock. */
VOID HcdIoInitObjects(PHCD_CONTROLLER hc)
{
    ULONG i;

    KeInitializeSpinLock(&hc->XferLock);
    InitializeListHead(&hc->Xfers);
    hc->XferSeq = 0;
    for (i = 0; i <= XHCI_MAX_SLOTS; i++) {
        InitializeListHead(&hc->SlotHost[i].Held);
        hc->SlotHost[i].Gate.Calls = 0;
        hc->SlotHost[i].Gate.Closing = 0;
        hc->SlotHost[i].Urbs = 0;
    }
}

/* Whether the device has no URB alive (the Bulk-Only keep's idle test, with
 * the core's HcdIoDeviceIdleLocked): counted in the admission's hold of the
 * controller lock and let go at the URB's end. IRQL: any; the caller holds
 * the controller lock; a plain read. */
ULONG HcdIoUrbsIdle(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    return HcdSlotHost(hc, dev)->Urbs == 0 ? 1UL : 0UL;
}

/* ---- References and the calls' guard --------------------------------- */

/*
 * A guard for one call of the core that names the transfer's pipe from
 * outside the URB's own path (a cancel): one reference of the transfer, so
 * its storage stays to the call's return; one of its device (Refs) and one
 * count on its PDO (UrbsPending), so that neither the device's departure
 * nor the function's release frees the pipe meanwhile; and one call
 * counted on the device's gate. Taken only while the URB has not ended,
 * whose own counts make the increments safe, and only while the gate is
 * open: 0 with nothing taken otherwise. IRQL: DISPATCH_LEVEL; XferLock
 * held by the caller (the gate's words are its); takes no other lock.
 */
static ULONG hcdUxGuardTakeLocked(PHCD_URB_XFER u)
{
    PHCD_SLOT_HOST s;

    if (u->State == HCD_UX_ENDED || u->Life.Ended) {
        return 0;
    }
    s = HcdSlotHost(u->Controller, u->Device);
    if (!RdcuWsvcCallEnter(&s->Gate)) {
        return 0;
    }
    u->Life.Refs++;
    (VOID)InterlockedIncrement((PLONG)&u->Device->Refs);
    (VOID)InterlockedIncrement((PLONG)&u->Pdo->UrbsPending);
    return 1;
}

/* The transfer's storage back to the pool, its last reference gone. IRQL:
 * <= DISPATCH_LEVEL; no lock held. */
static VOID hcdUxFree(PHCD_URB_XFER u)
{
    HcdWorkFree(u->Work);
    u->Signature = 0;
    HcdPoolFree(u);
}

#if defined(_M_AMD64)
/* The controller can still own a kept transfer's DMA memory after release.
 * It will never complete that piece. A quarantined map takes no late action
 * on its transfer either. The drain and contract release have finished, so
 * neither can use its bounce work item again. IRQL: PASSIVE_LEVEL. Takes
 * XferLock; the caller holds no spin lock. */
VOID HcdIoUxReleaseKeptWork(PHCD_CONTROLLER hc)
{
    PLIST_ENTRY entry;
    PHCD_URB_XFER u;
    KIRQL oldIrql;

    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    for (entry = hc->Xfers.Flink; entry != &hc->Xfers; entry = entry->Flink) {
        u = CONTAINING_RECORD(entry, HCD_URB_XFER, Link);
        if ((u->State == HCD_UX_CORE && u->X.Xfer.Status == RDCU_E_KEPT) ||
            (u->State == HCD_UX_MAPPING && hc->MapQuarantined)) {
            HcdWorkFree(u->Work);
        }
    }
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
}
#endif

/* A reference let go; the last frees the transfer. IRQL: <= DISPATCH_LEVEL;
 * no lock held. */
static VOID hcdUxDrop(PHCD_URB_XFER u)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    int last;

    hc = u->Controller;
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    last = RdcuWsvcXferLifeDrop(&u->Life);
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    if (last) {
        hcdUxFree(u);
    }
}

/* The guard let go: the gate's call, the PDO's count, the device's
 * reference, then the transfer's. IRQL: <= DISPATCH_LEVEL; no lock held. */
static VOID hcdUxGuardDrop(PHCD_URB_XFER u)
{
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    PHCD_DEVICE_PDO pdo;
    KIRQL oldIrql;

    hc = u->Controller;
    dev = u->Device;
    pdo = u->Pdo;
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    RdcuWsvcCallLeave(&HcdSlotHost(hc, dev)->Gate);
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
    (VOID)InterlockedDecrement((PLONG)&dev->Refs);
    hcdUxDrop(u);
}

/* The one-transfer cancel of a guarded transfer (section 6.3; question
 * 1407): the core marks it, or ends it where it waits, and its callback
 * comes either way. IRQL: DISPATCH_LEVEL or below (raised for the call);
 * no lock held; the guard held, let go here. */
static VOID hcdUxCancelCall(PHCD_URB_XFER u)
{
    KIRQL raised;

    KeRaiseIrql(DISPATCH_LEVEL, &raised);
    (VOID)RdcuXferCancelOne(u->X.Xfer.Pipe, &u->X.Xfer);
    KeLowerIrql(raised);
    hcdUxGuardDrop(u);
}

/* A cancel list's transfer (a PDO's cancel, the gate's opener) taken off
 * it and its call made; CancelListed, which keeps a transfer on one such
 * list at a time, cleared first. IRQL: <= DISPATCH_LEVEL; no lock held;
 * the guard held. */
static VOID hcdUxListedCall(PLIST_ENTRY entry)
{
    PHCD_URB_XFER u;
    KIRQL oldIrql;

    u = CONTAINING_RECORD(entry, HCD_URB_XFER, CancelLink);
    KeAcquireSpinLock(&u->Controller->XferLock, &oldIrql);
    u->CancelListed = 0;
    KeReleaseSpinLock(&u->Controller->XferLock, oldIrql);
    hcdUxCancelCall(u);
}

/* ---- The IRP's cancel routine (section 6.2, 6.3) ---------------------- */

/*
 * The cancel spin lock still holds the IRP: the transfer named in
 * DriverContext[1] is alive (its end disarms this routine and syncs on that
 * lock first, hcdUxCancelOff), and a reference is taken while its number,
 * DriverContext[3], still matches and the URB has not ended. The cancel
 * latches on the URB, so no further piece is submitted; a piece the core
 * holds is marked through the contract once the cancel spin lock is let
 * go, guarded (hcdUxGuardTakeLocked), or owed to the device's gate when it
 * is closed. A piece not yet the core's ends cancelled where its submit
 * would have been. IRQL: DISPATCH_LEVEL; the cancel spin lock held on
 * entry, XferLock taken and let go inside its hold, then the cancel spin
 * lock let go before the core is called.
 */
static VOID NTAPI hcdUxCancel(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PHCD_URB_XFER u;
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG seq;
    ULONG call;
    int took;

    UNREFERENCED_PARAMETER(DeviceObject);
    u = (PHCD_URB_XFER)Irp->Tail.Overlay.DriverContext[1];
    seq = (ULONG)(ULONG_PTR)Irp->Tail.Overlay.DriverContext[3];
    hc = u->Controller;
    call = 0;
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    took = RdcuWsvcXferLifeCancel(&u->Life, seq);
    if (took) {
        u->Latched = 1;
        if (u->State == HCD_UX_CORE) {
            call = hcdUxGuardTakeLocked(u);
            if (!call) {
                u->CancelOwed = 1;
            }
        }
    }
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    IoReleaseCancelSpinLock(Irp->CancelIrql);
    if (call) {
        hcdUxCancelCall(u);
    }
    if (took) {
        hcdUxDrop(u);
    }
}

/* Armed for a pending IRP; one cancelled already latches at once. IRQL:
 * <= DISPATCH_LEVEL; no lock held. */
static VOID hcdUxCancelOn(PIRP irp, PHCD_URB_XFER u)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;

    hc = u->Controller;
    irp->Tail.Overlay.DriverContext[1] = u;
    irp->Tail.Overlay.DriverContext[3] = (PVOID)(ULONG_PTR)u->Seq;
    (VOID)IoSetCancelRoutine(irp, hcdUxCancel);
    if (irp->Cancel && IoSetCancelRoutine(irp, NULL) != NULL) {
        KeAcquireSpinLock(&hc->XferLock, &oldIrql);
        u->Latched = 1;
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
    }
}

/* Disarmed before the URB ends. NULL back means the routine was called:
 * its hold of the cancel spin lock is waited out, after which it has taken
 * its reference or done nothing. IRQL: <= DISPATCH_LEVEL; no lock held. */
static VOID hcdUxCancelOff(PIRP irp)
{
    KIRQL cancelIrql;

    if (IoSetCancelRoutine(irp, NULL) == NULL) {
        IoAcquireCancelSpinLock(&cancelIrql);
        IoReleaseCancelSpinLock(cancelIrql);
    }
}

/* ---- The URB's fill (section 6.2) ------------------------------------- */

/* An isochronous URB refused before a transfer was filled: every packet
 * says so. Only for a URB whose packet count hcd_urb.c accepted. IRQL:
 * <= DISPATCH_LEVEL; takes no lock. */
VOID HcdIoIsoRefused(PVOID urb, LONG usbd)
{
    struct _URB_ISOCH_TRANSFER *it;
    ULONG fixed;
    ULONG room;
    ULONG i;

    it = &((PURB)urb)->UrbIsochronousTransfer;
    if (it->Hdr.Function != URB_FUNCTION_ISOCH_TRANSFER) {
        return;
    }
    /* Only what the URB's own length holds: a refusal may be of a URB too
     * short for its fixed fields, or whose NumberOfPackets failed
     * validation. */
    fixed = FIELD_OFFSET(struct _URB_ISOCH_TRANSFER, IsoPacket);
    if (it->Hdr.Length < fixed) {
        return;
    }
    room = (it->Hdr.Length - fixed) / sizeof(USBD_ISO_PACKET_DESCRIPTOR);
    for (i = 0; i < it->NumberOfPackets && i < room; i++) {
        it->IsoPacket[i].Status = usbd;
        it->IsoPacket[i].Length = 0;
    }
    it->ErrorCount = it->NumberOfPackets;
}

/*
 * The transfer filled from its request (question 1409): the URB's function
 * held to its pipe's type, the direction the endpoint's, the SETUP bytes, a
 * short IN allowed, an isochronous URB's packets with their start policy
 * and frame; then the buffer's MDL - the client's, or one built here over
 * its TransferBuffer - which the pieces are mapped from (hcd_dma.c). A
 * length past the MDL's own byte count is refused rather than mapped past
 * its page list. Returns the USBD status that refuses the request, or
 * success. IRQL: <= DISPATCH_LEVEL, no lock held.
 */
static LONG hcdUxOfRequest(PHCD_CONTROLLER hc, PHCD_URB_XFER u,
                           const HCD_IO_REQUEST *req)
{
    struct _URB_ISOCH_TRANSFER *it;
    RDCU_XFER *t;
    ULONG isoch;
    ULONG isochPipe;
    ULONG in;
    ULONG i;

    isoch = (req->Flags & HCD_IO_ISOCH) != 0;
    in = (req->Flags & HCD_IO_IN) != 0;
    if (!req->Control) {
        /* A URB's function must match its pipe's type: an isochronous URB
         * only on an isochronous pipe and a bulk or interrupt one on any
         * other, the default pipe never - a Normal or Isoch TD on a
         * control ring is a TRB Error at best. */
        isochPipe = (u->PipeType == XHCI_PIPE_XFER_ISOCH) ? 1UL : 0UL;
        if (u->PipeType == XHCI_PIPE_XFER_CONTROL ||
            isoch != isochPipe) {
            if (isoch || isochPipe) {
                (VOID)InterlockedIncrement(
                    (PLONG)&hc->Core->Hc.IsoSubmitsWrongType);
            }
            return HCD_USBD_INVALID_PIPE;
        }
        /* The endpoint's direction, never the client's flag: usbport sets
         * the flag from the endpoint for every non-control pipe (ReactOS
         * usbport urb.c:393-401). */
        in = u->PipeIn;
    }
    u->Control = req->Control ? 1UL : 0UL;
    u->Isoch = isoch;
    u->Flags = req->Flags;
    t = &u->X.Xfer;
    t->Length = req->Length;
    t->Direction = in ? RDCU_DIR_IN : RDCU_DIR_OUT;
    /* A 0x602 client's short bulk or interrupt IN is a success, as on
     * Windows 8's own stack; the endpoint's direction above decides IN. */
    t->Flags = XhciUsbdxShortOk(
        (req->Flags & HCD_IO_SHORT_OK) != 0, in,
        (!req->Control && !isoch) ? 1UL : 0UL,
        u->Pdo->Usbdx602 != 0 ? 1UL : 0UL)
                   ? RDCU_XFER_SHORT_OK
                   : 0UL;
    t->StartPolicy = (req->Flags & HCD_IO_ASAP) != 0 ? RDCU_ISO_ASAP
                                                     : RDCU_ISO_AT_FRAME;
    for (i = 0; i < 8; i++) {
        t->Setup[i] = req->Control ? req->Setup[i] : 0;
    }
    /* An isochronous request's packets: each offset the URB's, its length
     * up to the next packet's offset, the last up to the buffer's length,
     * as the core derived it before (its record 0063, section 6, question
     * 1374); each packet's exact USBD status into the words the transfer
     * names (rdcuxhc.h, RDCU_XHCI_XFER; the record's C1). */
    t->Packets = NULL;
    t->PacketCount = 0;
    t->StartFrame = 0;
    u->X.Usbd = NULL;
    if (isoch) {
        it = &((PURB)u->Urb)->UrbIsochronousTransfer;
        t->Packets = (RDCU_ISO_PACKET *)(u->Pages + u->PageRoom);
        u->X.Usbd = (RDCU_U32 *)(t->Packets + u->PacketRoom);
        t->PacketCount = it->NumberOfPackets;
        t->StartFrame = it->StartFrame;
        t->Flags |= RDCU_XFER_XHCI_USBD;
        for (i = 0; i < it->NumberOfPackets && i < u->PacketRoom; i++) {
            t->Packets[i].Offset = it->IsoPacket[i].Offset;
            t->Packets[i].Length = XhciPipeIsoLength(
                (const XHCI_PIPE_ISO_PACKET *)it->IsoPacket,
                it->NumberOfPackets, req->Length, i);
            t->Packets[i].Actual = 0;
            t->Packets[i].Status = RDCU_OK;
            u->X.Usbd[i] = XHCI_USBD_STATUS_SUCCESS;
        }
    }
    u->Length = req->Length;
    u->LengthOut = req->LengthOut;
    u->Buffer = (PUCHAR)req->Buffer;
    t->Buffer = req->Buffer;
    if (req->Length == 0) {
        return XHCI_USBD_STATUS_SUCCESS;
    }
    if (req->Mdl != NULL) {
        if (MmGetMdlByteCount(req->Mdl) < req->Length) {
            (VOID)InterlockedIncrement((PLONG)&hc->UrbsMdlShort);
            (VOID)InterlockedIncrement(
                (PLONG)&hc->Core->Counters.UrbsMalformed);
            return HCD_USBD_INVALID_PARAMETER;
        }
        u->Mdl = req->Mdl;
    } else if (req->Buffer != NULL) {
        /* Non-paged by the USB contract: an MDL of this driver's over it,
         * which the map reads its pages from and staging's copies its
         * system address from. */
        u->Mdl = HcdPoolMdlBuild(req->Buffer, req->Length);
        if (u->Mdl == NULL) {
            return HCD_USBD_NO_MEMORY;
        }
        u->OwnMdl = 1;
    } else {
        (VOID)InterlockedIncrement((PLONG)&hc->Core->Counters.UrbsMalformed);
        return HCD_USBD_INVALID_PARAMETER;
    }
    return XHCI_USBD_STATUS_SUCCESS;
}

/*
 * A piece's room, in bytes of its page list counted from its first byte's
 * page: the pages the DMA adapter grants (one map register a page), and the
 * limits the core states for the device (RdcuDevInfo, P9: MaxTransfer and
 * SgMax; rdc-usb-core's question 1266), the smallest, in whole pages.
 * IRQL: <= DISPATCH_LEVEL; no lock held.
 */
static ULONG hcdUxLimit(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    RDCU_DEV_INFO info;
    RDCU_DEV *handle;
    int have;

    handle = RdcuXhciDevHandle(dev);
    have = (handle != RDCU_NULL && RdcuDevInfo(handle, &info) == RDCU_OK);
    return (ULONG)RdcuWsvcPieceRoom(hc->MapRegisters, have,
                                    have ? info.SgMax : 0UL,
                                    have ? info.MaxTransfer : 0UL);
}

/* A transfer for a request: its page list's room (the pages a piece spans
 * at most: the request's span, held to the piece's room for a request the
 * split cuts), an isochronous URB's packets and their USBD words, all in
 * one block of the pool, zeroed. A measured bulk transfer has its stamps
 * after the page list. NULL when the pool refuses. IRQL:
 * <= DISPATCH_LEVEL; no lock held. */
static PHCD_URB_XFER hcdUxAlloc(const HCD_IO_REQUEST *req, PVOID urb,
                                ULONG limit, int measure)
{
    PHCD_URB_XFER u;
    PUCHAR b;
    PUCHAR va;
    ULONG pages;
    ULONG packets;
    ULONG bytes;
    ULONG i;

    va = (req->Mdl != NULL) ? (PUCHAR)MmGetMdlVirtualAddress(req->Mdl)
                            : (PUCHAR)req->Buffer;
    pages = (req->Length == 0)
                ? 0
                : ADDRESS_AND_SIZE_TO_SPAN_PAGES(va, req->Length);
    if (!req->Control && (req->Flags & HCD_IO_ISOCH) == 0 &&
        pages > limit / PAGE_SIZE) {
        pages = limit / PAGE_SIZE;
    }
    packets = 0;
    if ((req->Flags & HCD_IO_ISOCH) != 0) {
        packets = ((PURB)urb)->UrbIsochronousTransfer.NumberOfPackets;
    }
    bytes = (ULONG)sizeof(HCD_URB_XFER) + pages * (ULONG)sizeof(RDCU_DEVADDR) +
            packets * (ULONG)(sizeof(RDCU_ISO_PACKET) + sizeof(RDCU_U32));
    if (measure) {
        bytes += sizeof(HCD_PERF_URB);
    }
    u = (PHCD_URB_XFER)HcdPoolAlloc(bytes);
    if (u == NULL) {
        return NULL;
    }
    b = (PUCHAR)u;
    for (i = 0; i < bytes; i++) {
        b[i] = 0;
    }
    u->Signature = HCD_UX_SIGNATURE;
    u->PageRoom = pages;
    u->Pages = (RDCU_DEVADDR *)(u + 1);
    u->PacketRoom = packets;
    u->Urb = urb;
    return u;
}

/*
 * Submit one transfer for `irp`, as `req` describes it, on `dev`, on which
 * the caller holds a reference (hcd_urb.c). The handle is resolved and the
 * request counted on its PDO and its device in one hold of the controller
 * lock, so the Bulk-Only keep and a function's cancel see it from there.
 * The reference passes to the URB: it is returned at the URB's end. Returns
 * STATUS_PENDING, the IRP completed either way, never inside this call.
 * IRQL: <= DISPATCH_LEVEL; no lock held by the caller; takes the
 * controller lock and XferLock, each let go before the core is called.
 */
NTSTATUS HcdIoSubmit(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                     PHCD_DEVICE_PDO pdo, PIRP irp, PVOID urb,
                     const HCD_IO_REQUEST *req, ULONG pumpCandidate,
                     const XHCI_XSTAT_STAMP *dispatch)
{
    PHCD_URB_XFER u;
    PHCD_PIPE pipe;
    PVOID handle;
    PVOID endpoint;
    KIRQL oldIrql;
    ULONG gone;
    ULONG unreadable;
    ULONG latched;
    ULONG limit;
    LONG usbd;
    PVOID parent;
    ULONG maxPacket;
    ULONG pipeType;
    ULONG pipeIn;
    ULONG wideIsoIn;
    ULONG kind;
    HCD_PERF_URB *perf;

    kind = 0;
    parent = NULL;
    maxPacket = 0;
    pipeType = 0;
    pipeIn = 0;
    wideIsoIn = 0;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    /* 35-T.6: read under the lock the containment sets it under, so a
     * request that passed hcd_urb.c's test as it was set is held too. */
    unreadable = hc->Core->Hc.Tol.Unreadable;
    gone = dev->Gone;
    /* 37.3: and the shutdown latch under the lock it is set under, so a
     * request either sees it or is admitted before the flush that follows
     * the halt (record 13 section 5.8). */
    latched = hc->Core->ShutLatched;
    pipe = (gone || latched) ? NULL : hcdPipeFromHandle(dev, req->Handle);
    if (pipe != NULL && pipe->Closed) {
        pipe = NULL;
    }
    if (pipe != NULL && !HcdPdoOwnsPipe(pdo, dev, pipe)) {
        /* A sibling function's handle (design record 13 section 10.9). */
        pipe = NULL;
    }
    if (pipe != NULL && pipe != &dev->Ep0Pipe) {
        /* Task 45.23 (design record 20 section 4.3.3): a transfer taken
         * off EP0 voids the function's quiet declaration. */
        dev->QuietMark = 0;
    }
    if (pipe == NULL || unreadable) {
        RdcuXhciBotAdmitOutside(RdcuXhciDevHandle(dev));
    }
    if (unreadable) {
        /* Only compared later, never dereferenced (hcdAbortedLocked). The
         * handle is resolved even on a Gone device, whose pipes stay
         * allocated while this reference is held, so a stream's request
         * keeps its endpoint and an abort of either covers it. */
        pipe = hcdPipeFromHandle(dev, req->Handle);
        if (pipe != NULL && pipe != &dev->Ep0Pipe) {
            dev->QuietMark = 0;
        }
        handle = (pipe == NULL) ? req->Handle
                 : (pipe == &dev->Ep0Pipe) ? NULL : (PVOID)pipe;
        endpoint = (pipe != NULL) ? (PVOID)pipe->Parent : NULL;
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        return HcdIoHoldUnreadable(pdo, irp, urb, handle, endpoint);
    }
    if (pipe != NULL) {
        /* Counted on the PDO until its end: its REMOVE waits the count
         * out, so no completion can reach a client driver that has
         * unloaded (c4-2k: 0xCE in hidusb on an unplug); and on the
         * device, for the Bulk-Only keep's idle test. The PDO rides on
         * the IRP (the refusals and the park read it there). */
        irp->Tail.Overlay.DriverContext[2] = pdo;
        (VOID)InterlockedIncrement((PLONG)&pdo->UrbsPending);
        (VOID)InterlockedIncrement(&HcdSlotHost(hc, dev)->Urbs);
        /* The pipe's words the fill and the split read, read here: once
         * the lock goes, a selection or a stream's close on the thread may
         * free the record, which is then only compared (the piece's
         * submit finds the handle again under this lock). */
        parent = (PVOID)pipe->Parent;
        maxPacket = pipe->MaxPacketSize;
        pipeType = pipe->TransferType;
        pipeIn = pipe->Ep.DirectionIn ? 1UL : 0UL;
        wideIsoIn = hc->StageEnabled && pipeIn &&
                    pipeType == XHCI_PIPE_XFER_ISOCH &&
                    pipe->Ep.MaxEsitPayload > RDCU_PAGE_SIZE;
        if (hc->PerfEnabled && pipeType == XHCI_PIPE_XFER_BULK) {
            kind = HcdPerfIuKind(pipeIn, pipe->StreamId, req->Length);
        }
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    if (gone) {
        (VOID)InterlockedIncrement((PLONG)&hc->UrbsGone);
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        return HcdIoRefuseLater(pdo, irp, urb, HCD_USBD_DEVICE_GONE);
    }
    if (latched) {
        /* Never DEVICE_GONE, which the end would park on the PDO for a
         * stop that a shutdown never sends. */
        if ((req->Flags & HCD_IO_ISOCH) != 0) {
            HcdIoIsoRefused(urb, XHCI_USBD_STATUS_DEV_NOT_RESPONDING);
        }
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        return HcdIoRefuseLater(pdo, irp, urb,
                                XHCI_USBD_STATUS_DEV_NOT_RESPONDING);
    }
    if (pipe == NULL) {
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        return HcdIoRefuseLater(pdo, irp, urb, HCD_USBD_INVALID_PIPE);
    }

    /* The transfer: a refused allocation completes the URB as the
     * adapter's own refused node would (RDCU_E_NOMEM; question 1409). */
    limit = hcdUxLimit(hc, dev);
    u = hcdUxAlloc(req, urb, limit,
                   hc->PerfEnabled && pipeType == XHCI_PIPE_XFER_BULK &&
                   !req->Control && (req->Flags & HCD_IO_ISOCH) == 0);
    usbd = HCD_USBD_NO_MEMORY;
    if (u == NULL) {
        (VOID)InterlockedIncrement((PLONG)&hc->UxAllocFailed);
    } else {
        u->Controller = hc;
        u->Device = dev;
        u->Pdo = pdo;
        u->Irp = irp;
        u->Handle = req->Handle;
        u->Pipe = pipe;
        u->ParkHandle = (pipe == &dev->Ep0Pipe) ? NULL : (PVOID)pipe;
        u->ParkParent = parent;
        u->MaxPacket = maxPacket;
        u->PipeType = pipeType;
        u->PumpOk = pumpCandidate && pipeType == XHCI_PIPE_XFER_BULK;
        u->PipeIn = pipeIn;
        u->WideIsoIn = wideIsoIn;
        u->Limit = limit;
        u->X.Xfer.Context = u;
        u->X.Xfer.Complete = hcdUxDone;
        usbd = hcdUxOfRequest(hc, u, req);
        if (usbd == XHCI_USBD_STATUS_SUCCESS && HCD_IO_UX_MEASURED(u)) {
            perf = HcdIoUxPerf(u);
            perf->Kind = kind;
            if (dispatch != NULL) {
                perf->Dispatch = *dispatch;
            }
        }
    }
    if (usbd != XHCI_USBD_STATUS_SUCCESS) {
        if ((req->Flags & HCD_IO_ISOCH) != 0) {
            HcdIoIsoRefused(urb, usbd);
        }
        if (u != NULL) {
            if (u->OwnMdl) {
                HcdPoolMdlFree(u->Mdl);
            }
            hcdUxFree(u);
        }
        (VOID)HcdIoRefuseLater(pdo, irp, urb, usbd);
        (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
        (VOID)InterlockedDecrement(&HcdSlotHost(hc, dev)->Urbs);
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        return STATUS_PENDING;
    }
    RdcuWsvcSplitBegin(&u->Split, u->Length,
                       u->Mdl != NULL
                           ? BYTE_OFFSET(MmGetMdlVirtualAddress(u->Mdl))
                           : 0UL);
    u->Seq = (ULONG)InterlockedIncrement(&hc->XferSeq);
    RdcuWsvcXferLifeInit(&u->Life, u->Seq);
    IoMarkIrpPending(irp);
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    u->State = HCD_UX_MAPPING;
    InsertTailList(&hc->Xfers, &u->Link);
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    hcdUxCancelOn(irp, u);
    hcdUxPieceStart(u);
    return STATUS_PENDING;
}

/* ---- The pieces (section 6.2, the split) ------------------------------ */

/* An isochronous IN's bounce block copied out packet by packet: each
 * packet's Actual bytes from its offset in the URB's buffer (the packets'
 * offsets are the buffer's, the piece's first byte PieceStart), to the
 * same offset of the client's buffer at `va` (the piece's first byte); a
 * packet not wholly inside the piece is not copied (RdcuWsvcIsoSpan).
 * IRQL: <= DISPATCH_LEVEL; takes no lock. */
static VOID hcdUxIsoCopyOut(PHCD_URB_XFER u, PUCHAR va)
{
    const RDCU_ISO_PACKET *p;
    RDCU_WSVC_U32 off;
    ULONG i;
    ULONG j;
    ULONG n;

    for (i = 0; i < u->X.Xfer.PacketCount && i < u->PacketRoom; i++) {
        p = &u->X.Xfer.Packets[i];
        if (u->WideIsoIn && p->Status != RDCU_OK && p->Status != RDCU_E_SHORT) {
            continue;
        }
        n = (ULONG)p->Actual;
        if (!RdcuWsvcIsoSpan(u->PieceStart, u->Piece, (RDCU_WSVC_U32)p->Offset,
                             (RDCU_WSVC_U32)n, &off)) {
            continue;
        }
        for (j = 0; j < n; j++) {
            va[off + j] = u->Bounce[off + j];
        }
    }
}

/* Count the bytes copied by hcdUxIsoCopyOut, only when enabled.
 * IRQL: <= DISPATCH_LEVEL; takes no lock. */
static ULONG hcdUxIsoCopied(PHCD_URB_XFER u)
{
    const RDCU_ISO_PACKET *p;
    RDCU_WSVC_U32 off;
    ULONG i, copied;

    copied = 0;
    for (i = 0; i < u->X.Xfer.PacketCount && i < u->PacketRoom; i++) {
        p = &u->X.Xfer.Packets[i];
        if (u->WideIsoIn && p->Status != RDCU_OK && p->Status != RDCU_E_SHORT) {
            continue;
        }
        if (RdcuWsvcIsoSpan(u->PieceStart, u->Piece, (RDCU_WSVC_U32)p->Offset,
                            (RDCU_WSVC_U32)p->Actual, &off)) {
            copied += (ULONG)p->Actual;
        }
    }
    return copied;
}

/* The byte total is read as a pair under the controller lock. IRQL:
 * <= DISPATCH_LEVEL, no lock held on entry. */
static VOID hcdUxBounceBytes(PHCD_CONTROLLER hc, ULONG in, ULONG bytes)
{
    KIRQL oldIrql;

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    if (in) {
        HcdPerfAdd64(&hc->Perf.InLo, &hc->Perf.InHi, bytes);
    } else {
        HcdPerfAdd64(&hc->Perf.OutLo, &hc->Perf.OutHi, bytes);
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/* A piece's map given back: its registers flushed and freed, or, for a
 * piece that went by a bounce block, an IN's bytes copied out to the
 * client's buffer. Returns 0 when an IN's copy could not map the client's
 * buffer. IRQL: <= DISPATCH_LEVEL; no lock held. */
static ULONG hcdUxPieceUndo(PHCD_URB_XFER u, ULONG actual)
{
    PHCD_CONTROLLER hc;
    PUCHAR va;
    ULONG i;

    hc = u->Controller;
    if (u->Mapped) {
        HcdDmaUxUnmap(hc, u);
        u->Mapped = 0;
        return 1;
    }
    if (!u->PieceBounced) {
        return 1;
    }
    u->PieceBounced = 0;
    if (u->X.Xfer.Direction != RDCU_DIR_IN || actual == 0) {
        return 1;
    }
    va = HcdStageMdlVa(hc, u->Mdl);
    if (va == NULL) {
        return 0;
    }
    va += u->PieceStart;
    if (u->Isoch && u->X.Xfer.Packets != NULL) {
        /* An isochronous IN's bytes lie at each packet's offset, its
         * Actual the sum of the packets' (rdcuhost.h, RDCU_ISO_PACKET):
         * each packet's received bytes copied at its own offset, those
         * outside the piece not at all. */
        hcdUxIsoCopyOut(u, va);
        if (hc->PerfEnabled) {
            hcdUxBounceBytes(hc, 1, hcdUxIsoCopied(u));
        }
        return 1;
    }
    if (actual > u->Piece) {
        actual = u->Piece;
    }
    for (i = 0; i < actual; i++) {
        va[i] = u->Bounce[i];
    }
    if (hc->PerfEnabled) {
        hcdUxBounceBytes(hc, 1, actual);
    }
    return 1;
}

/*
 * The URB's notes (task 49.45; design record 13 section 6.13.11), read
 * before its status is written into it; nothing is changed: a bulk or
 * interrupt IN that ended short for want of USBD_SHORT_TRANSFER_OK, and at
 * level 3 a UAS interface's URBs whose client is not this package's own.
 * Each group under one hold of the controller lock. The pipe is alive: the
 * transfer's node holds it until the callback returns. IRQL: DISPATCH_LEVEL
 * or below; the controller lock not held.
 */
static VOID hcdUxNotes(PHCD_CONTROLLER hc, PHCD_URB_XFER u, PHCD_PIPE pipe,
                       LONG status, ULONG moved)
{
    PHCD_DEVICE_PDO pdo;
    PHCD_USB_DEVICE dev;
    PURB urb;
    KIRQL oldIrql;
    ULONG flags;
    ULONG stream;
    ULONG count;

    urb = (PURB)u->Urb;
    if (u->Control || u->Isoch ||
        urb->UrbHeader.Function != URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER) {
        return;
    }
    dev = u->Device;
    stream = pipe->StreamId;
    if (status == HCD_USBD_ERROR_SHORT_TRANSFER &&
        u->X.Xfer.Direction == RDCU_DIR_IN) {
        (VOID)InterlockedIncrement((PLONG)&hc->Core->Counters.XferShortRefused);
        count = (ULONG)InterlockedIncrement((PLONG)&pipe->ShortRefused);
        if (XhciUsbdxNoteWanted(count, XHCI_USBDX_NOTE_SHORT_MAX)) {
            XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
            XhciLogNoteLocked(&hc->Core->Hc, "xfer.short.err",
                              XhciUsbdxNoteXfer(dev->SlotId, pipe->Dci,
                                                stream, count));
            XhciLogNoteLocked(&hc->Core->Hc, "xfer.short.len",
                              XhciUsbdxNoteLengths(u->Length, moved));
            XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        }
    }
    pdo = u->Pdo;
    if (pdo->OwnClient || pdo->Xport.Transport != XHCI_XPORT_UAS ||
        hc->Core->Hc.Log.Verbosity < XHCI_LOG_VERBOSITY_PORTSC ||
        pdo->NoteUrbs >= (LONG)XHCI_USBDX_NOTE_URB_MAX ||
        !XhciUsbdxNoteWanted((ULONG)InterlockedIncrement((PLONG)&pdo->NoteUrbs),
                             XHCI_USBDX_NOTE_URB_MAX)) {
        return;
    }
    flags = urb->UrbBulkOrInterruptTransfer.TransferFlags;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    XhciLogNoteLocked(&hc->Core->Hc, "uas.urb",
                      XhciUsbdxNoteXfer(dev->SlotId, pipe->Dci, stream,
                                        flags));
    XhciLogNoteLocked(&hc->Core->Hc, "uas.urb.len",
                      XhciUsbdxNoteLengths(u->Length, moved));
    XhciLogNoteLocked(&hc->Core->Hc, "uas.urb.st", (ULONG)status);
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/* A bounce block given back at PASSIVE_LEVEL, then the reference the URB's
 * end kept for it. IRQL: PASSIVE_LEVEL (a system worker); no lock held. */
static HCD_WORK_ROUTINE(hcdUxBounceFreeWork)
{
    PHCD_URB_XFER u;
    PHCD_CONTROLLER hc;

    HCD_WORK_UNUSED_DEVICE();
    u = (PHCD_URB_XFER)context;
    hc = u->Controller;
    RdcuSvcDmaFree((RDCU_HOST *)hc, u->Bounce, u->BounceBytes);
    u->Bounce = NULL;
    hcdUxDrop(u);
    (VOID)InterlockedDecrement(&hc->UxWorkInFlight);
}

#define HCD_UX_END_DONE     0UL     /* the callback's end                  */
#define HCD_UX_END_REFUSED  1UL     /* ended before the core had a piece   */

XHCI_C_ASSERT(io_stamp_after_urb, sizeof(HCD_URB_XFER) % 4 == 0);
XHCI_C_ASSERT(io_stamp_after_pages, sizeof(RDCU_DEVADDR) % 4 == 0);

/* Only measured URBs have room here. No URB outlives a controller start,
 * and PerfEnabled is set before admission. IRQL: <= DISPATCH_LEVEL;
 * takes no lock. */
HCD_PERF_URB *HcdIoUxPerf(PHCD_URB_XFER u)
{
    return (HCD_PERF_URB *)(PUCHAR)(u->Pages + u->PageRoom);
}

/* Account the callback's stamp under the transfer lock that settles the
 * piece. Only a stamped callback calls this. IRQL: DISPATCH_LEVEL;
 * XferLock held, no other lock taken. */
static VOID hcdUxPerfDone(PHCD_URB_XFER u, const XHCI_XSTAT_STAMP *ended)
{
    PHCD_CONTROLLER hc;

    hc = u->Controller;
    HcdPerfInterval(&hc->Perf, &HcdIoUxPerf(u)->PieceSubmit, ended);
    (VOID)InterlockedIncrement((PLONG)&hc->PerfActivity);
}

/*
 * The URB's end (section 6.2, the callback's three ends), from its last
 * piece's callback or from a refusal before the core had a piece: its
 * notes and the Bulk-Only machine told (the callback's end alone, whose
 * pipe the node keeps), the URB written, its MDL let go, its cancel
 * routine disarmed and the transfer marked ended; then a transfer of a
 * departed device ended DEVICE_GONE parked on its PDO (HcdIoPark) by this
 * driver's own identity of it in place of the core's Core[2] to Core[4];
 * one refused before the core had it completed at the next tick
 * (HcdIoRefuseLater); any other completed. The counts go back once the IRP
 * is done with. Give back the bounce block at PASSIVE_LEVEL, on a worker
 * when called at higher IRQL. On amd64 the block stays pinned if release
 * has already returned the work item. Free the transfer when its
 * references are gone. IRQL: <= DISPATCH_LEVEL; no lock held.
 */
static VOID hcdUxEnd(PHCD_URB_XFER u, LONG usbd, ULONG moved, ULONG how,
                     const XHCI_XSTAT_STAMP *ended)
{
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    PHCD_DEVICE_PDO pdo;
    PIRP irp;
    PURB urb;
    PVOID handle;
    PVOID parent;
    PUCHAR bounce;
    KIRQL oldIrql;
    ULONG bounceBytes;
    ULONG contained;
    ULONG parked;
    ULONG bounceLater;
    int last;
    HCD_PERF_URB timing;
    int measure;
    XHCI_XSTAT_STAMP complete;

    hc = u->Controller;
    dev = u->Device;
    pdo = u->Pdo;
    irp = u->Irp;
    urb = (PURB)u->Urb;
    if (how == HCD_UX_END_DONE) {
        hcdUxNotes(hc, u, u->Pipe, usbd, moved);
    } else if (u->Isoch) {
        HcdIoIsoRefused(urb, usbd);
    }
    if (u->LengthOut != NULL) {
        *u->LengthOut = moved;
    }
    urb->UrbHeader.Status = usbd;
    if (u->OwnMdl) {
        HcdPoolMdlFree(u->Mdl);
        u->OwnMdl = 0;
    }
    u->Mdl = NULL;
    hcdUxCancelOff(irp);
    handle = u->ParkHandle;
    parent = u->ParkParent;
    bounce = NULL;
    bounceBytes = 0;
    bounceLater = 0;
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    if (ended != NULL) {
        hcdUxPerfDone(u, ended);
    }
    u->State = HCD_UX_ENDED;
    RemoveEntryList(&u->Link);
    /* A transfer told kept never ends here: its block stays with it for
     * the run (RdcuWsvcBounceDispose's rule); this one's goes back, at
     * PASSIVE_LEVEL here or on a worker that holds a reference of its own,
     * so that nothing of the transfer is read below once the URB's own
     * reference is let go, another holder being free to free it. The IRQL
     * is the caller's, read before the lock raised it. */
    if (u->Bounce != NULL &&
        RdcuWsvcBounceDispose(1, 0) == RDCU_WSVC_BOUNCE_FREE) {
#if defined(_M_AMD64)
        if (u->Work == NULL) {
            /* Release returned the item. The adapter may already be gone
             * or belong to a later start; leave this block pinned. */
            XHCI_DBG_TEXT("hcd: bounce disposal skipped, work item missing");
        } else
#endif
        if (oldIrql > PASSIVE_LEVEL) {
            u->Life.Refs++;
            bounceLater = 1;
        } else {
            bounce = u->Bounce;
            bounceBytes = u->BounceBytes;
            u->Bounce = NULL;
        }
    }
    measure = how == HCD_UX_END_DONE && HCD_IO_UX_MEASURED(u);
    if (measure) {
        /* A reference holder can free u as soon as the end lets go of it. */
        timing = *HcdIoUxPerf(u);
    }
    last = RdcuWsvcXferLifeEnd(&u->Life);
    KeReleaseSpinLock(&hc->XferLock, oldIrql);

    parked = 0;
    if (usbd == HCD_USBD_DEVICE_GONE) {
        XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
        contained = hc->Core->Hc.Tol.Unreadable != 0 ? 1UL : 0UL;
        XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        /* Its device left: held, as a request to a device that stopped
         * answering is, until the client aborts or cancels it or its PDO
         * is stopped or removed - or, on 2000 and later, until its PDO's
         * report (HcdIoPark, HcdIoGoneClaim). Still counted on the PDO,
         * no longer on the device. */
        parked = HcdIoPark(pdo, irp, urb, handle, parent,
                           XHCI_PARK_KIND_DRAIN, contained);
    }
    if (parked) {
        /* Held: its count on the PDO is the park's to return. */
    } else if (how == HCD_UX_END_REFUSED) {
        /* No piece reached the core, or the core refused one: completed
         * at the next tick, never inside the client's submission, as a
         * refusal at the dispatch is. */
        (VOID)HcdIoRefuseLater(pdo, irp, urb, usbd);
    } else {
        irp->IoStatus.Status = (NTSTATUS)XhciPipeNtStatus((ULONG)usbd);
        irp->IoStatus.Information = 0;
        HCD_URB_OUT(irp);
        if (measure) {
            HcdTscStamp(&complete);
            IoCompleteRequest(irp, IO_NO_INCREMENT);
            KeAcquireSpinLock(&hc->XferLock, &oldIrql);
            HcdPerfRecordUrb(&hc->PerfStages, &timing, &complete);
            KeReleaseSpinLock(&hc->XferLock, oldIrql);
        } else {
            IoCompleteRequest(irp, IO_NO_INCREMENT);
        }
    }
    if (!parked) {
        (VOID)InterlockedIncrement((PLONG)&hc->UrbsCompleted);
        (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
    }
    (VOID)InterlockedDecrement(&HcdSlotHost(hc, dev)->Urbs);
    (VOID)InterlockedDecrement((PLONG)&dev->Refs);
    if (bounce != NULL) {
        RdcuSvcDmaFree((RDCU_HOST *)hc, bounce, bounceBytes);
    } else if (bounceLater) {
        (VOID)InterlockedIncrement(&hc->UxWorkInFlight);
        HcdWorkQueue(u->Work, hcdUxBounceFreeWork, u);
    }
    if (last) {
        hcdUxFree(u);
    }
}

/* A piece that ends before the core has it, or that the core refused: the
 * URB ends with its status and the bytes the pieces before it moved.
 * IRQL: <= DISPATCH_LEVEL; no lock held. */
static VOID hcdUxPieceRefused(PHCD_URB_XFER u, LONG usbd)
{
    (VOID)hcdUxPieceUndo(u, 0);
    hcdUxEnd(u, usbd, u->Split.Done, HCD_UX_END_REFUSED, NULL);
}

/* Keep the staging copy authoritative even if the HAL can map the whole
 * piece: an IN flush could copy stale bytes over it. IRQL: <= DISPATCH_LEVEL;
 * no lock held. */
static VOID hcdUxMapPiece(PHCD_URB_XFER u)
{
    PHCD_CONTROLLER hc;
    PUCHAR va;

    hc = u->Controller;
    if (u->WideIsoIn) {
        hcdUxBounceQueue(u);
        return;
    }
    va = (PUCHAR)MmGetMdlVirtualAddress(u->Mdl) + u->PieceStart;
    if (ADDRESS_AND_SIZE_TO_SPAN_PAGES(va, u->Piece) > hc->MapRegisters ||
        ADDRESS_AND_SIZE_TO_SPAN_PAGES(va, u->Piece) > u->PageRoom) {
        hcdUxBounceQueue(u);
        return;
    }
    HcdDmaUxQueue(hc, u);
}

/*
 * The URB's next piece (section 6.2): a control, an isochronous or an
 * empty URB is one piece; a bulk or interrupt URB is cut by the split to
 * the piece's room after its first byte's page offset, every piece but the
 * last on a whole packet of the endpoint, the zero packet on the last
 * piece alone where the URB asks it. A cancel latched on the URB submits
 * nothing more and ends it cancelled; a split that cannot reduce the bytes
 * left (a room of 0, or under one packet with bytes left over) ends it
 * failed with the bytes done. A non-empty piece goes to its map; a piece
 * the adapter's grant cannot map whole (a control or isochronous transfer
 * wider than it) goes by a bounce block. IRQL: <= DISPATCH_LEVEL; no lock
 * held.
 */
static VOID hcdUxPieceStart(PHCD_URB_XFER u)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    KIRQL raised;
    RDCU_WSVC_U32 piece;
    ULONG latched;
    int last;
    int r;

    hc = u->Controller;
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    latched = u->Latched;
    u->State = HCD_UX_MAPPING;
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    if (latched) {
        hcdUxEnd(u, HCD_USBD_CANCELED, u->Split.Done, HCD_UX_END_REFUSED, NULL);
        return;
    }
    if (u->Control || u->Isoch || u->Length == 0) {
        u->PieceStart = 0;
        u->Piece = u->Length;
        u->Last = 1;
        u->Split.Left = 0;
    } else {
        r = RdcuWsvcSplitNext(&u->Split, u->Limit, u->MaxPacket, &piece,
                              &last);
        if (r != 1) {
            hcdUxEnd(u, HCD_USBD_INVALID_PARAMETER, u->Split.Done,
                     HCD_UX_END_REFUSED, NULL);
            return;
        }
        u->PieceStart = u->NextStart;
        u->NextStart += (ULONG)piece;
        u->Piece = (ULONG)piece;
        u->Last = last ? 1UL : 0UL;
    }
    u->X.Xfer.Flags &= ~RDCU_XFER_ZERO_PACKET;
    if (RdcuWsvcSplitZero(u->ZeroAsked != 0, u->Last != 0,
                          u->X.Xfer.Direction, u->Length, u->MaxPacket)) {
        u->X.Xfer.Flags |= RDCU_XFER_ZERO_PACKET;
    }
    u->X.Xfer.Pages = NULL;
    u->X.Xfer.PageCount = 0;
    u->X.Xfer.PageOffset = 0;
    u->X.Xfer.DevAddr = 0;
    if (u->Piece == 0) {
        KeRaiseIrql(DISPATCH_LEVEL, &raised);
        hcdUxSubmitPiece(u);
        KeLowerIrql(raised);
        return;
    }
    hcdUxMapPiece(u);
}

/* The map's half done (hcd_dma.c): the piece's pages are in its page list
 * (submitted), or its runs did not fit the page form (a bounce block), or
 * the map failed (the URB ends INTERNAL_HC_ERROR, as a failed map has).
 * IRQL: DISPATCH_LEVEL; no lock held. */
VOID HcdIoUxMapped(PHCD_URB_XFER u, ULONG ok)
{
    if (ok == HCD_UX_MAP_OK) {
        u->Mapped = 1;
        hcdUxSubmitPiece(u);
        return;
    }
    if (ok == HCD_UX_MAP_BOUNCE) {
        hcdUxBounceQueue(u);
        return;
    }
    hcdUxPieceRefused(u, HCD_USBD_INTERNAL_HC_ERROR);
}

/*
 * A bounce block for the piece (section 6.2; question 1409): a block below
 * 4 GB of this driver's (RdcuSvcDmaAlloc, work context, so on a system
 * worker), page-aligned, for the URB's largest piece and kept for its next
 * pieces, given to the core as a page list of its own aligned pages, never
 * as DevAddr; an OUT's bytes copied in first, through the client buffer's
 * system address. A block the pool refuses, or a client buffer that will
 * not map, ends the URB NO_MEMORY. IRQL: PASSIVE_LEVEL (a system worker);
 * no lock held.
 */
static HCD_WORK_ROUTINE(hcdUxBounceWork)
{
    PHCD_URB_XFER u;
    PHCD_CONTROLLER hc;
    RDCU_DEVADDR pa;
    PUCHAR va;
    KIRQL raised;
    ULONG bytes;
    ULONG span;
    ULONG pages;
    ULONG i;

    HCD_WORK_UNUSED_DEVICE();
    u = (PHCD_URB_XFER)context;
    hc = u->Controller;
    if (u->Bounce == NULL) {
        bytes = (u->Control || u->Isoch) ? u->Length
                : (u->Limit < u->Length ? u->Limit : u->Length);
        bytes = (bytes + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
        span = PAGE_SIZE;
        while (span < bytes && span < 0x80000000UL) {
            span <<= 1;
        }
        u->Bounce = (PUCHAR)RdcuSvcDmaAlloc((RDCU_HOST *)hc, bytes,
                                            PAGE_SIZE, span, &pa);
        if (u->Bounce != NULL) {
            u->BouncePa = pa;
            u->BounceBytes = bytes;
        }
    }
    pages = (u->Piece + PAGE_SIZE - 1) / PAGE_SIZE;
    va = NULL;
    if (u->Bounce != NULL && pages <= u->PageRoom &&
        u->Piece <= u->BounceBytes) {
        va = (u->X.Xfer.Direction == RDCU_DIR_OUT)
                 ? HcdStageMdlVa(hc, u->Mdl)
                 : (PUCHAR)u->Bounce;
    }
    KeRaiseIrql(DISPATCH_LEVEL, &raised);
    if (va == NULL) {
        if (hc->PerfEnabled && (u->Bounce == NULL || pages > u->PageRoom ||
                               u->Piece > u->BounceBytes)) {
            (VOID)InterlockedIncrement((PLONG)&hc->Perf.Refused);
        }
        hcdUxPieceRefused(u, HCD_USBD_NO_MEMORY);
    } else {
        if (u->X.Xfer.Direction == RDCU_DIR_OUT) {
            va += u->PieceStart;
            for (i = 0; i < u->Piece; i++) {
                u->Bounce[i] = va[i];
            }
        }
        for (i = 0; i < pages; i++) {
            u->Pages[i] = u->BouncePa + i * PAGE_SIZE;
        }
        u->X.Xfer.Pages = u->Pages;
        u->X.Xfer.PageCount = pages;
        u->X.Xfer.PageOffset = 0;
        u->PieceBounced = 1;
        if (hc->PerfEnabled) {
            if (u->X.Xfer.Direction == RDCU_DIR_OUT) {
                hcdUxBounceBytes(hc, 0, u->Piece);
            }
            (VOID)InterlockedIncrement((PLONG)&hc->UxBounced);
        }
        hcdUxSubmitPiece(u);
    }
    KeLowerIrql(raised);
    (VOID)InterlockedDecrement(&hc->UxWorkInFlight);
}

/* The piece queued for its bounce block on a system worker, counted for
 * the stop's drain (HcdDmaMapDrain). IRQL: <= DISPATCH_LEVEL; no lock
 * held. */
static VOID hcdUxBounceQueue(PHCD_URB_XFER u)
{
    PHCD_CONTROLLER hc;

    hc = u->Controller;
#if defined(_M_AMD64)
    /* Reserve the queue entry before a bounce block can need disposal
     * at DISPATCH_LEVEL. The transfer keeps it until its last reference. */
    if (u->Work == NULL && !HcdWorkAllocate(u->Work, hc->Common.Self)) {
        hcdUxPieceRefused(u, HCD_USBD_NO_MEMORY);
        return;
    }
#endif
    (VOID)InterlockedIncrement(&hc->UxWorkInFlight);
    HcdWorkQueue(u->Work, hcdUxBounceWork, u);
}

/* The core's refusal of a submit as the URB's USBD status. IRQL: any;
 * takes no lock. */
static LONG hcdUxRefusal(RDCU_STATUS status)
{
    switch (status) {
    case RDCU_E_REFUSED:
        return XHCI_USBD_STATUS_DEV_NOT_RESPONDING;
    case RDCU_E_GONE:
        return HCD_USBD_DEVICE_GONE;
    case RDCU_E_NOMEM:
        return HCD_USBD_NO_MEMORY;
    case RDCU_E_FRAME:
        return HCD_USBD_BAD_START_FRAME;
    default:
        return HCD_USBD_INVALID_PARAMETER;
    }
}

/*
 * The piece given to the core (question 1406): behind the device's gate -
 * a piece that finds it closed is held for the gate's opener - and with the
 * transfer referenced across the call, so that a callback that ends the URB
 * on another processor before the submit returns leaves the storage this
 * reads after it. The pipe is the one the handle named at the dispatch,
 * found again under the controller lock; one closed or gone meanwhile ends
 * the URB as a refused submit would. The piece is marked the core's
 * (HCD_UX_CORE) only once its pipe is in the transfer, so that a cancel
 * never calls the core with no pipe. A cancel latched before that, or while
 * the call ran, is made once it has returned, guarded. A refused submit has no callback
 * and ends the URB at the next tick. IRQL: DISPATCH_LEVEL; no lock held.
 */
static VOID hcdUxSubmitPiece(PHCD_URB_XFER u)
{
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    PHCD_SLOT_HOST s;
    PHCD_PIPE pipe;
    RDCU_PIPE *ph;
    RDCU_XFER *t;
    RDCU_STATUS status;
    KIRQL oldIrql;
    ULONG latched;
    ULONG call;

    hc = u->Controller;
    dev = u->Device;
    s = HcdSlotHost(hc, dev);
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    latched = u->Latched;
    if (!latched && !RdcuWsvcCallEnter(&s->Gate)) {
        u->State = HCD_UX_HELD;
        InsertTailList(&s->Held, &u->MapLink);
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
        return;
    }
    if (!latched) {
        u->Life.Refs++;
    }
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    if (latched) {
        hcdUxPieceRefused(u, HCD_USBD_CANCELED);
        return;
    }
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    pipe = dev->Gone ? NULL : hcdPipeFromHandle(dev, u->Handle);
    if (pipe != u->Pipe || (pipe != NULL && pipe->Closed)) {
        pipe = NULL;
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    ph = (pipe != NULL) ? RdcuXhciPipeHandle(pipe) : RDCU_NULL;
    if (ph == RDCU_NULL) {
        status = dev->Gone ? RDCU_E_GONE : RDCU_E_PARAM;
    } else {
        t = &u->X.Xfer;
        t->Pipe = ph;
        t->Length = u->Piece;
        t->Status = RDCU_OK;
        t->Actual = 0;
        t->StreamId = 0;
        t->Context = u;
        t->Complete = hcdUxDone;
        /* The URB's TransferBuffer at the piece's first byte, or none. */
        t->Buffer = (u->Buffer != NULL) ? u->Buffer + u->PieceStart : NULL;
        /* The piece is the core's only now that its pipe is in the
         * transfer: a cancel that finds it so names that pipe. One that
         * latched before this point is made once the submit returns, below. */
        KeAcquireSpinLock(&hc->XferLock, &oldIrql);
        u->State = HCD_UX_CORE;
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
        t->Flags |= RDCU_XFER_XHCI_BOT;
        u->X.Bot.HostEnd = 0;
        u->X.Bot.SubmitBytes = 0;
        if (t->Direction == RDCU_DIR_OUT && t->Length == XHCI_BOT_CBW_BYTES) {
            PVOID va;
            ULONG i;
            if (RdcuSvcXbufMap((RDCU_HOST *)hc, t, 0,
                                XHCI_BOT_CBW_BYTES, &va) == RDCU_OK) {
                for (i = 0; i < XHCI_BOT_CBW_BYTES; i++) {
                    u->X.Bot.Submit[i] = ((PUCHAR)va)[i];
                }
                RdcuSvcXbufUnmap((RDCU_HOST *)hc, t, va);
                u->X.Bot.SubmitBytes = XHCI_BOT_CBW_BYTES;
            }
        }
        if (hc->PerfEnabled && u->PipeType == XHCI_PIPE_XFER_BULK &&
            !u->Control && !u->Isoch) {
            HCD_PERF_URB *perf;

            perf = HcdIoUxPerf(u);
            (VOID)InterlockedIncrement((PLONG)&hc->PerfActivity);
            HcdTscStamp(&perf->PieceSubmit);
            if (u->PieceStart == 0) {
                perf->Submit = perf->PieceSubmit;
            }
        }
        status = RdcuXferSubmit(ph, t);
    }
    call = 0;
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    RdcuWsvcCallLeave(&s->Gate);
    if (status != RDCU_OK) {
        u->State = HCD_UX_MAPPING;
    } else if (u->Latched && !u->CancelOwed) {
        call = hcdUxGuardTakeLocked(u);
        if (!call && u->State == HCD_UX_CORE && !u->Life.Ended) {
            u->CancelOwed = 1;
        }
    }
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    if (status != RDCU_OK) {
        hcdUxPieceRefused(u, hcdUxRefusal(status));
    } else if (call) {
        hcdUxCancelCall(u);
    }
    hcdUxDrop(u);
}

/*
 * The transfer's callback (section 6.2): in deferred context, in the work
 * context whose call completed it (this host states RDCU_CAP_PASS_AT_ONCE,
 * design record 0067), or in the stop's own work context; outside every
 * lock; on the copy the adapter's pass gives, whose Context, Status,
 * Actual, Core[1] and StartFrame are the transfer's, the packets' Actual
 * and Status and their exact USBD words in this transfer's own lists. The
 * piece's map given back; an isochronous URB's packets written from the
 * exact statuses (RdcuWsvcIsoStatuses), its StartFrame the core's; the
 * status the engine's own USBD code (Core[1]) or, where that is success
 * and the status is not, the status mapped (RdcuWsvcStatusUsbd). A split
 * URB's next piece submitted from here, unless this piece ends it: the
 * last, a short IN, an error, or a cancel latched (RdcuWsvcSplitAfter),
 * its length the bytes done. IRQL: <= DISPATCH_LEVEL; no lock held.
 */
static VOID hcdUxDone(RDCU_XFER *t)
{
    struct _URB_ISOCH_TRANSFER *it;
    PHCD_URB_XFER u;
    PHCD_CONTROLLER hc;
    RDCU_WSVC_I32 end;
    RDCU_STATUS status;
    KIRQL oldIrql;
    XHCI_XSTAT_STAMP ended;
    const XHCI_XSTAT_STAMP *stamp;
    ULONG actual;
    ULONG moved;
    ULONG latched;
    ULONG i;
    LONG usbd;
    int r;

    u = HcdIoUxOfClient(t);
    if (u == NULL) {
        return;
    }
    hc = u->Controller;
    stamp = NULL;
    if (hc->PerfEnabled && u->PipeType == XHCI_PIPE_XFER_BULK &&
        !u->Control && !u->Isoch) {
        HcdTscStamp(&ended);
        HcdIoUxPerf(u)->Callback = ended;
        stamp = &ended;
    }
    status = t->Status;
    actual = (ULONG)t->Actual;
    usbd = (LONG)RdcuWsvcUrbUsbd((RDCU_WSVC_I32)(ULONG)t->Core[1],
                                 (RDCU_WSVC_I32)status);
    HcdBotXferEnd(hc, u->Pipe, u, actual, usbd);
    if (!hcdUxPieceUndo(u, actual) && usbd == XHCI_USBD_STATUS_SUCCESS) {
        usbd = HCD_USBD_INTERNAL_HC_ERROR;
        status = RDCU_E_IO;
    }
    if (u->Isoch && u->X.Xfer.Packets != NULL) {
        /* Each packet's bytes from the transfer's packets and its exact
         * USBD status from the words the adapter filled (rdcuxhc.h, the
         * record's C1): DATA_UNDERRUN already stored as success, so
         * ErrorCount is every packet not a success; an ASAP request's
         * StartFrame the frame the core chose. */
        it = &((PURB)u->Urb)->UrbIsochronousTransfer;
        for (i = 0; i < u->X.Xfer.PacketCount; i++) {
            it->IsoPacket[i].Length = (ULONG)u->X.Xfer.Packets[i].Actual;
            it->IsoPacket[i].Status = (USBD_STATUS)u->X.Usbd[i];
        }
        it->ErrorCount = 0;
        for (i = 0; i < u->X.Xfer.PacketCount; i++) {
            if (u->X.Usbd[i] != XHCI_USBD_STATUS_SUCCESS) {
                it->ErrorCount++;
            }
        }
        it->StartFrame = t->StartFrame;
    }
    moved = actual;
    if (!u->Control && !u->Isoch && u->Length != 0) {
        KeAcquireSpinLock(&hc->XferLock, &oldIrql);
        latched = u->Latched;
        if (stamp != NULL) {
            hcdUxPerfDone(u, stamp);
            stamp = NULL;
        }
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
        end = RDCU_WSVC_OK;
        r = RdcuWsvcSplitAfter(&u->Split, (int)u->Last,
                               (RDCU_WSVC_U32)u->X.Xfer.Direction,
                               (RDCU_WSVC_U32)u->Piece, (RDCU_WSVC_U32)actual,
                               (RDCU_WSVC_I32)status, (int)latched, &end);
        if (r == RDCU_WSVC_SPLIT_MORE) {
            (VOID)InterlockedIncrement((PLONG)&hc->UxPieces);
            hcdUxPieceStart(u);
            return;
        }
        moved = (ULONG)u->Split.Done;
        if (usbd == XHCI_USBD_STATUS_SUCCESS && end == RDCU_WSVC_E_CANCELLED) {
            usbd = HCD_USBD_CANCELED;
        }
    }
    hcdUxEnd(u, usbd, moved, HCD_UX_END_DONE, stamp);
}

/* ---- The device's gate (section 6.3, the request path's calls) ------- */

/*
 * The thread's service of a device's slow IRP is about to begin, or the
 * core's own release of a function of the device (HcdCfgReleaseEnter,
 * rdcu_hcd_csvc.c; rdc-usb-core's record 0065, section 14), either of
 * which may free the device's pipes (a select, a release, the streams'
 * close, a port reset): the gate closed, so that a submit or a cancel of the request
 * path that comes now is held or owed, and the calls already running
 * waited out. IRQL: PASSIVE_LEVEL (the controller thread); no lock held.
 */
VOID HcdIoGateClose(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    PHCD_SLOT_HOST s;
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG calls;

    s = HcdSlotHost(hc, dev);
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    calls = RdcuWsvcCallClose(&s->Gate);
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    while (calls != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
        KeAcquireSpinLock(&hc->XferLock, &oldIrql);
        calls = s->Gate.Calls;
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
    }
}

/*
 * The service done: the gate opened, then, in the thread's work context,
 * the pieces held meanwhile submitted in their order and the cancels owed
 * made, each guarded as the request path's are. IRQL: PASSIVE_LEVEL (the
 * controller thread); no lock held.
 */
VOID HcdIoGateOpen(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    PHCD_SLOT_HOST s;
    PHCD_URB_XFER u;
    PLIST_ENTRY entry;
    LIST_ENTRY held;
    LIST_ENTRY cancels;
    KIRQL oldIrql;
    KIRQL raised;

    s = HcdSlotHost(hc, dev);
    InitializeListHead(&held);
    InitializeListHead(&cancels);
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    RdcuWsvcCallOpen(&s->Gate);
    while (!IsListEmpty(&s->Held)) {
        entry = RemoveHeadList(&s->Held);
        u = CONTAINING_RECORD(entry, HCD_URB_XFER, MapLink);
        u->State = HCD_UX_MAPPING;
        InsertTailList(&held, entry);
    }
    for (entry = hc->Xfers.Flink; entry != &hc->Xfers; entry = entry->Flink) {
        u = CONTAINING_RECORD(entry, HCD_URB_XFER, Link);
        if (u->Device == dev && u->CancelOwed && !u->CancelListed &&
            u->State == HCD_UX_CORE && hcdUxGuardTakeLocked(u)) {
            u->CancelOwed = 0;
            u->CancelListed = 1;
            InsertTailList(&cancels, &u->CancelLink);
        }
    }
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    while (!IsListEmpty(&held)) {
        entry = RemoveHeadList(&held);
        u = CONTAINING_RECORD(entry, HCD_URB_XFER, MapLink);
        KeRaiseIrql(DISPATCH_LEVEL, &raised);
        hcdUxSubmitPiece(u);
        KeLowerIrql(raised);
    }
    while (!IsListEmpty(&cancels)) {
        entry = RemoveHeadList(&cancels);
        hcdUxListedCall(entry);
    }
}

/*
 * ABORT_PIPE (hcd_cfg.c), before the pipe's own cancel (RdcuXferCancel):
 * every transfer of the pipe, a stream's of the endpoint included, latched
 * cancelled, so that one between its pieces or before its first submits
 * nothing more and ends cancelled, and one the core holds ends there by
 * the abort. The gate is closed (the thread's service), so nothing is
 * submitted meanwhile. IRQL: PASSIVE_LEVEL (the controller thread); no
 * lock held.
 */
VOID HcdIoPipeLatch(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev, PHCD_PIPE pipe)
{
    PHCD_URB_XFER u;
    PLIST_ENTRY entry;
    KIRQL oldIrql;

    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    for (entry = hc->Xfers.Flink; entry != &hc->Xfers; entry = entry->Flink) {
        u = CONTAINING_RECORD(entry, HCD_URB_XFER, Link);
        if (u->Device == dev && u->State != HCD_UX_ENDED &&
            (u->Pipe == pipe || u->ParkParent == (PVOID)pipe)) {
            u->Latched = 1;
        }
    }
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
}

/*
 * A function PDO stopping or being removed (hcd_pdo.c): every URB of that
 * PDO on any pipe of the device - EP0's included, which its siblings share
 * - latched cancelled and, where the core holds a piece, marked through the
 * one-transfer cancel (RdcuXferCancelOne), guarded; the siblings' URBs are
 * not touched. A transfer another cancel has on its list is left to that
 * one, its latch set. The quiesce closed admission and waited out the
 * dispatches first. IRQL: PASSIVE_LEVEL, a device reference held; no lock
 * held.
 */
VOID HcdIoCancelPdo(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                    PHCD_DEVICE_PDO pdo)
{
    PHCD_URB_XFER u;
    PLIST_ENTRY entry;
    LIST_ENTRY mine;
    KIRQL oldIrql;

    InitializeListHead(&mine);
    KeAcquireSpinLock(&hc->XferLock, &oldIrql);
    for (entry = hc->Xfers.Flink; entry != &hc->Xfers; entry = entry->Flink) {
        u = CONTAINING_RECORD(entry, HCD_URB_XFER, Link);
        if (u->Device != dev || u->Pdo != pdo || u->State == HCD_UX_ENDED) {
            continue;
        }
        u->Latched = 1;
        if (u->State != HCD_UX_CORE || u->CancelListed) {
            continue;
        }
        if (hcdUxGuardTakeLocked(u)) {
            u->CancelListed = 1;
            InsertTailList(&mine, &u->CancelLink);
        } else {
            u->CancelOwed = 1;
        }
    }
    KeReleaseSpinLock(&hc->XferLock, oldIrql);
    while (!IsListEmpty(&mine)) {
        entry = RemoveHeadList(&mine);
        hcdUxListedCall(entry);
    }
    XHCI_DBG_VALUE("hcd: function PDO requests cancelled, MI",
                   pdo->Func.FirstInterface);
}

/* 36.21: a departed device's class driver records kept, said departed, and
 * owned by nothing: the next device takes them afresh. Formerly the tail of
 * this driver's HcdIoDeviceGone, which is the adapter's since design record
 * 0060, step W4; the device layer calls it at the device's absence. IRQL:
 * <= DISPATCH_LEVEL; takes the controller lock. */
VOID HcdIoTeleDeparted(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    KIRQL oldIrql;
    ULONG i;

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    for (i = 0; i < HCD_UAS_TELE_RECORDS; i++) {
        if (hc->UasTele[i].Owner == (PVOID)dev) {
            hc->UasTele[i].Owner = NULL;
            hc->UasTele[i].State = XHCI_SNAPSHOT_HCD_TELE_S_DEPARTED;
        }
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/* ----------------------------------------------------------------------- */
/* Requests held for a device that left                                     */
/* ----------------------------------------------------------------------- */

/*
 * A URB IRP whose device left while it was queued, on the ring or waiting
 * for a record: held on its PDO, cancellable, instead of completed
 * DEVICE_GONE - as a request to a device that stopped answering stays
 * pending under the hub drivers this bus stands in for - until its client
 * aborts its pipe (ABORT_PIPE, hcd_urb.c), cancels the IRP, or its PDO is
 * stopped, surprise removed or removed (hcdPdoQuiesce); each completes it
 * CANCELED (HcdIoParkedRelease). A URB submitted after the device left is
 * still refused DEVICE_GONE at the next tick (HcdIoRefuseLater).
 *
 * Why (27-V.1): Windows 98 SE's hidclass.sys answers a read
 * failing STATUS_DEVICE_NOT_CONNECTED by failing every client read and
 * resubmitting at once while its device is still started (hcdRefusedDpc),
 * and those retries kept the guest busy for minutes - once eleven - before
 * its configuration manager sent the REMOVE: a USB keyboard unplugged from
 * a root port, its reads completed DEVICE_GONE as the teardown drained
 * them. A read that never fails puts hidclass in no such state.
 *
 * An abort is remembered as a horizon (HcdIoAbortMark): a request
 * submitted before an abort of its pipe - its dispatch stamp (HcdIoStamp)
 * at or below the pipe's horizon - is completed CANCELED here at once
 * instead of held; one the teardown reaches only after the abort released
 * the list would otherwise be held for good while its client waits for it
 * before passing its removal down (reviewed and revised after f99f184).
 * A later submission cannot revoke that: it only carries a later stamp
 * (reviewed and revised after 6dae92b). The pipe is the caller's, from the
 * request's transfer, never parsed back out of a URB the completion has
 * rewritten. Its hardware resources are
 * already released by then.
 *
 * Not held once the PDO is closing (a stop or removal under way, read under
 * the cancel spin lock its release takes, so nothing is held after the
 * release has run) or the IRP is cancelled: the caller completes those as
 * before (returns 0). Returns 1 when held or completed here; either way
 * the IRP's count in pdo->UrbsPending is this file's to return, and the
 * caller returns its device reference, which neither needs. IRQL:
 * <= DISPATCH_LEVEL, no lock held.
 */
static VOID hcdParkedCancel(PDEVICE_OBJECT obj, PIRP irp);

static VOID hcdParkedComplete(PHCD_DEVICE_PDO pdo, PIRP irp);

/* A held IRP's IoStatus.Information while a departure holds it
 * (HcdIoPark, HcdIoIsoRelease): "DPRT". */
#define HCD_PARK_DEPARTED ((ULONG_PTR)0x54525044UL)
/* Task 50.28: the departure drain's own hold, which its PDO's report ends
 * on 2000 and later (HcdIoGoneClaim): "DPRD". A departure's too, for
 * HcdIoIsoRelease. */
#define HCD_PARK_DRAIN ((ULONG_PTR)0x44525044UL)

/* Whether an IRP was submitted at or before an abort of its pipe - its own
 * horizon or every pipe's - its full stamp rebuilt from the PDO's 64-bit
 * count (xhci_pipe.h, XhciSeqCovers; reviewed and revised after 09ed9d1).
 * A stream's
 * request (31-A.1) has its stream's own handle and, in `endpoint`, its
 * endpoint's: an abort of either covers it, as ABORT_PIPE on the endpoint's
 * handle reaches every stream of a live device (rdcu_streams.h). NULL
 * for a request on no stream. Only compared, never dereferenced: the pipes
 * may be gone. IRQL: DISPATCH_LEVEL, the caller's cancel spin lock held
 * (it takes no lock itself); reads the PDO's abort horizons and sequence
 * count and the IRP's submission stamp, and writes nothing. */
static ULONG hcdAbortedLocked(PHCD_DEVICE_PDO pdo, PIRP irp, PVOID handle,
                              PVOID endpoint)
{
    ULONG stamp;
    ULONG i;

    stamp = (ULONG)(ULONG_PTR)irp->Tail.Overlay.DriverContext[0];
    if (XhciSeqCovers(&pdo->AbortAll, stamp, &pdo->SubmitSeq)) {
        return 1;
    }
    for (i = 0; i < pdo->AbortCount; i++) {
        /* HCD_IO_ENDPOINT_ANY: a request held with no device record left
         * to name its endpoint (35-T.6) - any pipe's abort covers it, as
         * its handle may be a stream of whichever endpoint was aborted. */
        if ((pdo->AbortPipe[i] == handle ||
             endpoint == HCD_IO_ENDPOINT_ANY ||
             (endpoint != NULL && pdo->AbortPipe[i] == endpoint)) &&
            XhciSeqCovers(&pdo->AbortHorizon[i], stamp, &pdo->SubmitSeq)) {
            return 1;
        }
    }
    return 0;
}

/*
 * Every URB IRP is stamped at its dispatch, before anything of this driver
 * reads or rewrites its URB: the PDO's next submission sequence, in
 * DriverContext[0], which nothing else uses on a transfer's IRP (hcd_cfg.c
 * moves it to DriverContext[1] while it pends a request, and back before
 * holding one). IRQL:
 * <= DISPATCH_LEVEL; no lock held by the caller (the dispatch); takes the
 * cancel spin lock for the count's step and lets it go.
 */
VOID HcdIoStamp(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    KIRQL cancelIrql;
    ULONG stamp;

    /* The 64-bit count moves under the lock its readers hold; its low word
     * is never 0 (XhciSeqNext), which marks an unstamped IRP. */
    IoAcquireCancelSpinLock(&cancelIrql);
    XhciSeqNext(&pdo->SubmitSeq);
    stamp = pdo->SubmitSeq.Lo;
    IoReleaseCancelSpinLock(cancelIrql);
    irp->Tail.Overlay.DriverContext[0] = (PVOID)(ULONG_PTR)stamp;
}

/* Holds an IRP on its PDO, or declines, or completes it CANCELED, by
 * XhciPipeParkVerdict over what is read under the cancel spin lock. Returns
 * 1 when the IRP is held or completed here, 0 when the caller must dispose
 * of it. IRQL: <= DISPATCH_LEVEL; no lock held by the caller; takes the
 * cancel spin lock (raising to DISPATCH_LEVEL) and lets it go before it
 * completes an IRP (hcdParkedComplete) or returns. */
ULONG HcdIoPark(PHCD_DEVICE_PDO pdo, PIRP irp, PVOID urb, PVOID handle,
                PVOID endpoint, ULONG kind, ULONG contained)
{
    KIRQL cancelIrql;
    ULONG in;
    ULONG verdict;

    if (pdo == NULL) {
        return 0;
    }
    IoAcquireCancelSpinLock(&cancelIrql);
    /* The decision is XhciPipeParkVerdict's (task 50.28, design record 13
     * section 10.5.3, point 6), over what is read here under the lock the
     * mark, the latch, the horizons and the list are under. Task 48.33:
     * none held after an unproven stop released them (HcdIoParkReleaseAll);
     * the caller completes it as for a closing PDO. An abort covers it,
     * or - a departed device's isochronous request on a PDO whose client
     * has selected since (HcdIoIsoRelease) - it is not held either:
     * completed CANCELED here, its packets as the drain wrote them. The
     * latch is read under the lock it is set under, so a request the drain
     * reaches after the select is never listed; the mark (GoneNow) is
     * read the same way, so a request the drain reaches after a report's
     * claim is never listed, and one listed before it is the claim's. */
    in = 0;
    if (pdo->Closing) {
        in |= XHCI_PARK_IN_CLOSING;
    }
    if (irp->Cancel) {
        in |= XHCI_PARK_IN_CANCELLED;
    }
    if (pdo->Controller != NULL && pdo->Controller->ParkClosed) {
        in |= XHCI_PARK_IN_PARK_CLOSED;
    }
    if (hcdAbortedLocked(pdo, irp, handle, endpoint)) {
        in |= XHCI_PARK_IN_ABORTED;
    }
    if (pdo->IsoReleased) {
        in |= XHCI_PARK_IN_ISO_RELEASED;
    }
    if (((PURB)urb)->UrbHeader.Function == URB_FUNCTION_ISOCH_TRANSFER) {
        in |= XHCI_PARK_IN_ISO;
    }
    if (pdo->GoneNow) {
        in |= XHCI_PARK_IN_GONE_NOW;
    }
    if (contained) {
        in |= XHCI_PARK_IN_CONTAINED;
    }
    in |= (HCD_UNPLUG_ISO_KEEP != 0) ? XHCI_PARK_IN_ISO_KEEP : 0UL;
    verdict = XhciPipeParkVerdict(kind, in);
    HCD_QEMU_URB_EVENT(irp,
                       (verdict == XHCI_PARK_DECLINE)    ? HCD_QEMU_EV_DECLINED
                       : (verdict == XHCI_PARK_NOT_HELD) ? HCD_QEMU_EV_NOT_HELD
                       : (verdict == XHCI_PARK_CANCEL)
                           ? HCD_QEMU_EV_HOLD_CANCEL
                       : (kind == XHCI_PARK_KIND_DRAIN) ? HCD_QEMU_EV_HELD_DRAIN
                                                        : HCD_QEMU_EV_HELD,
                       pdo->Serial);
    if (verdict == XHCI_PARK_DECLINE || verdict == XHCI_PARK_NOT_HELD) {
        IoReleaseCancelSpinLock(cancelIrql);
        return 0;
    }
    if (verdict == XHCI_PARK_CANCEL) {
        IoReleaseCancelSpinLock(cancelIrql);
        hcdParkedComplete(pdo, irp);
        return 1;
    }
    ((PURB)urb)->UrbHeader.Status = HCD_USBD_DEVICE_GONE;
    /* The handle it was submitted on, and for a stream its endpoint's
     * (DriverContext[3], which only a waiting IRP used and this one has
     * left that list). */
    irp->Tail.Overlay.DriverContext[1] = handle;
    irp->Tail.Overlay.DriverContext[3] = endpoint;
    irp->Tail.Overlay.DriverContext[2] = pdo;
    /* Which hold this is, for HcdIoIsoRelease and the report's claim: the
     * drain's, which a report ends (HcdIoGoneClaim); another departure's
     * (a contained controller's queued command); or a contained
     * controller's or a ghost's new request (HcdIoHoldUnreadable), which
     * both leave alone. The IRP's status block is this driver's until the
     * completion, which writes Information 0 (hcdParkedComplete). */
    irp->IoStatus.Information = (kind == XHCI_PARK_KIND_DRAIN)
                                    ? HCD_PARK_DRAIN
                                : (kind == XHCI_PARK_KIND_DEPART)
                                    ? HCD_PARK_DEPARTED
                                    : 0;
    IoMarkIrpPending(irp);
    (VOID)IoSetCancelRoutine(irp, hcdParkedCancel);
    InsertTailList(&pdo->ParkedIrps, &irp->Tail.Overlay.ListEntry);
    pdo->ParkedCount++;
    IoReleaseCancelSpinLock(cancelIrql);
    return 1;
}

/*
 * A new request on a contained controller (35-T.6, design record 17 section
 * 4.6: Unreadable set): held on its PDO as a departed device's is, so a
 * class driver's read simply pends, and released as those are. A refusal
 * would complete DEVICE_GONE, which reads STATUS_DEVICE_NOT_CONNECTED on a
 * PDO that is not closing - the status Windows 98 SE's hidclass.sys
 * resubmits on at once (hcdRefusedDpc). Where HcdIoPark declines - the PDO
 * closing or the IRP cancelled - the deferred refusal completes it
 * STATUS_DELETE_PENDING or STATUS_CANCELLED, never that status. The IRP is
 * pending before the hold, since a request an abort already covers is
 * completed inside it. Counted on the PDO as a held request is. IRQL:
 * <= DISPATCH_LEVEL, no lock held.
 */
NTSTATUS HcdIoHoldUnreadable(PHCD_DEVICE_PDO pdo, PIRP irp, PVOID urb,
                             PVOID handle, PVOID endpoint)
{
    HcdIoIsoRefused(urb, HCD_USBD_DEVICE_GONE);
    IoMarkIrpPending(irp);
    (VOID)InterlockedIncrement((PLONG)&pdo->UrbsPending);
    if (HcdIoPark(pdo, irp, urb, handle, endpoint, XHCI_PARK_KIND_HOLD,
                  1)) {
        return STATUS_PENDING;
    }
    (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
    HcdIoIsoRefused(urb, HCD_USBD_CANCELED);
    return HcdIoRefuseLater(pdo, irp, urb, HCD_USBD_CANCELED);
}

/*
 * ABORT_PIPE on the PDO (hcd_urb.c): the sequence its own stamp took
 * becomes the pipe's horizon, so every request of the pipe submitted
 * before it - held now or reaching the hold later - completes CANCELED
 * (HcdIoPark, HcdIoParkedRelease). `known`: the caller placed the handle -
 * a pipe of the live device (validated there), or one a held request of a
 * departed device names. Horizons live in the 64-bit count's space
 * (xhci_pipe.h), so none is ever retired or reused.
 *
 * The every-pipe horizon (AbortAll) is a deliberately conservative
 * departure policy: when the handle cannot be placed - an unknown handle
 * on a departed PDO - or the PDO has already kept horizons for
 * HCD_PDO_ABORTS distinct live handles (repeated selects can accumulate
 * that many over its life), the abort covers every pipe of the PDO, so
 * aborting one pipe also releases the PDO's held requests on its other
 * pipes, EP0's included. It is consulted only for requests of a departed
 * device, never for live transfers, and never crosses into a sibling
 * function PDO (reviewed and revised after ed025d2). IRQL:
 * <= DISPATCH_LEVEL. Takes the cancel spin lock for the whole mark and lets
 * it go at its end; every caller holds no lock.
 */
VOID HcdIoAbortMark(PHCD_DEVICE_PDO pdo, PIRP abortIrp, PVOID handle,
                    ULONG known)
{
    PLIST_ENTRY entry;
    KIRQL cancelIrql;
    XHCI_SEQ64 horizon;
    ULONG i;

    IoAcquireCancelSpinLock(&cancelIrql);
    XhciSeqFromStamp(&pdo->SubmitSeq,
                     (ULONG)(ULONG_PTR)abortIrp->Tail.Overlay.DriverContext[0],
                     &horizon);
    if (!known) {
        for (i = 0; i < pdo->AbortCount && !known; i++) {
            known = pdo->AbortPipe[i] == handle;
        }
    }
    for (entry = pdo->ParkedIrps.Flink;
         !known && entry != &pdo->ParkedIrps; entry = entry->Flink) {
        /* A held request's own handle, or for a stream's its endpoint's
         * (hcdAbortedLocked). */
        known = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry)
                        ->Tail.Overlay.DriverContext[1] == handle ||
                (handle != NULL &&
                 CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry)
                         ->Tail.Overlay.DriverContext[3] == handle);
    }
    if (!known) {
        XhciSeqLatest(&pdo->AbortAll, &horizon);
    } else {
        for (i = 0; i < pdo->AbortCount; i++) {
            if (pdo->AbortPipe[i] == handle) {
                break;
            }
        }
        if (i < pdo->AbortCount) {
            XhciSeqLatest(&pdo->AbortHorizon[i], &horizon);
        } else if (pdo->AbortCount < HCD_PDO_ABORTS) {
            pdo->AbortPipe[pdo->AbortCount] = handle;
            pdo->AbortHorizon[pdo->AbortCount] = horizon;
            pdo->AbortCount++;
        } else {
            XhciSeqLatest(&pdo->AbortAll, &horizon);
        }
    }
    HCD_QEMU_URB_EVENT(abortIrp, HCD_QEMU_EV_HORIZON, pdo->Serial);
    IoReleaseCancelSpinLock(cancelIrql);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* Task 50.28, XhciQemuStageFault bit 22 (hcd.h): the every-pipe horizon
 * HcdIoAbortMark records for a handle it cannot place, at the PDO's latest
 * submission, so every request submitted so far is covered. IRQL:
 * <= DISPATCH_LEVEL (its one caller, the sweep, runs at PASSIVE_LEVEL, no
 * lock held); takes the cancel spin lock and lets it go. */
VOID HcdIoQemuHorizon(PHCD_DEVICE_PDO pdo)
{
    KIRQL cancelIrql;
    XHCI_SEQ64 horizon;

    IoAcquireCancelSpinLock(&cancelIrql);
    horizon = pdo->SubmitSeq;
    XhciSeqLatest(&pdo->AbortAll, &horizon);
    HCD_QEMU_URB_EVENT(NULL, HCD_QEMU_EV_HORIZON_QEMU, pdo->Serial);
    IoReleaseCancelSpinLock(cancelIrql);
}
#endif

/* A held IRP completed CANCELED and its count on the PDO returned. IRQL:
 * <= DISPATCH_LEVEL (IoCompleteRequest's); no lock held, the cancel spin
 * lock let go by every caller before it, and takes none. */
static VOID hcdParkedComplete(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    ((PURB)IoGetCurrentIrpStackLocation(irp)->Parameters.Others.Argument1)
        ->UrbHeader.Status = HCD_USBD_CANCELED;
    irp->IoStatus.Status = STATUS_CANCELLED;
    irp->IoStatus.Information = 0;
    HCD_URB_OUT(irp);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
}

/* A held IRP its client cancelled. Called with the cancel spin lock held; a
 * release takes its IRPs off the list and clears their routines under that
 * lock, so one still listed is this routine's alone. IRQL: DISPATCH_LEVEL at
 * entry (the cancel spin lock held), lowered by letting that lock go to the
 * IRQL the cancel was raised from (<= DISPATCH_LEVEL), where the IRP is
 * completed with no lock held. */
static VOID hcdParkedCancel(PDEVICE_OBJECT obj, PIRP irp)
{
    PHCD_DEVICE_PDO pdo;

    UNREFERENCED_PARAMETER(obj);
    pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
    RemoveEntryList(&irp->Tail.Overlay.ListEntry);
    pdo->ParkedCount--;
    HCD_QEMU_URB_EVENT(irp, HCD_QEMU_EV_CANCELLED, pdo->Serial);
    IoReleaseCancelSpinLock(irp->CancelIrql);
    hcdParkedComplete(pdo, irp);
}

/* The IRPs held on the PDO - every one, or with `aborted` those an abort
 * horizon now covers (HcdIoAbortMark) - completed CANCELED. Returns how
 * many. IRQL: <= DISPATCH_LEVEL, no lock held. */
ULONG HcdIoParkedRelease(PHCD_DEVICE_PDO pdo, ULONG aborted)
{
    LIST_ENTRY mine;
    PLIST_ENTRY entry;
    PLIST_ENTRY next;
    PIRP irp;
    KIRQL cancelIrql;
    ULONG n;

    InitializeListHead(&mine);
    IoAcquireCancelSpinLock(&cancelIrql);
    for (entry = pdo->ParkedIrps.Flink; entry != &pdo->ParkedIrps;
         entry = next) {
        next = entry->Flink;
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        if (aborted &&
            !hcdAbortedLocked(pdo, irp, irp->Tail.Overlay.DriverContext[1],
                              irp->Tail.Overlay.DriverContext[3])) {
            continue;
        }
        RemoveEntryList(entry);
        (VOID)IoSetCancelRoutine(irp, NULL);
        InsertTailList(&mine, entry);
        pdo->ParkedCount--;
        HCD_QEMU_URB_EVENT(irp,
                           aborted ? HCD_QEMU_EV_REL_ABORT
                                   : HCD_QEMU_EV_REL_CLOSE,
                           pdo->Serial);
    }
    IoReleaseCancelSpinLock(cancelIrql);
    n = 0;
    while (!IsListEmpty(&mine)) {
        entry = RemoveHeadList(&mine);
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        hcdParkedComplete(pdo, irp);
        n++;
    }
    if (n != 0) {
        XHCI_DBG_VALUE("hcd: held URBs released, count", n);
    }
    return n;
}

/*
 * Task 48.33 (design record 13 section 11.11.6, step 4; record 17 section
 * 4.13.8): an unproven stop of the controller - its devices already
 * drained and gone - releases every child PDO's held requests CANCELED
 * before the stop completes, whether or not PnP stopped the PDO first, so
 * no client request outlives the stop: a rebalance stops the controller
 * alone and its children's own stops may never come. ParkClosed is set
 * first, an interlocked write, so a request reaching HcdIoPark after the
 * sweep, which reads it under the cancel spin lock the sweep takes, is not
 * held but completed as on a closing PDO; the next start clears it. The
 * IRPs are taken off under PdoListLock and the cancel spin lock and
 * completed with neither held, each still counted on its PDO, which its
 * REMOVE therefore keeps. A proven stop keeps today's route. Returns how
 * many. Formerly HcdIoParkCloseAll, which the core's stop called and which
 * the adapter answers 0 for a contract host since design record 0060, step
 * W4: this host's stop calls it itself. IRQL: PASSIVE_LEVEL, the thread
 * stopped.
 */
ULONG HcdIoParkReleaseAll(PHCD_CONTROLLER hc)
{
    LIST_ENTRY mine;
    PLIST_ENTRY entry;
    PHCD_DEVICE_PDO pdo;
    PHCD_DEVICE_PDO lists[3];
    PIRP irp;
    KIRQL listIrql;
    KIRQL cancelIrql;
    ULONG n;
    ULONG i;

    (VOID)InterlockedExchange((PLONG)&hc->ParkClosed, 1);
    InitializeListHead(&mine);
    KeAcquireSpinLock(&hc->PdoListLock, &listIrql);
    lists[0] = hc->DevicePdos;
    lists[1] = hc->GonePdos;
    lists[2] = hc->RemovedPdos;
    for (i = 0; i < 3; i++) {
        for (pdo = lists[i]; pdo != NULL; pdo = pdo->Next) {
            IoAcquireCancelSpinLock(&cancelIrql);
            while (!IsListEmpty(&pdo->ParkedIrps)) {
                entry = RemoveHeadList(&pdo->ParkedIrps);
                irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
                (VOID)IoSetCancelRoutine(irp, NULL);
                pdo->ParkedCount--;
                InsertTailList(&mine, entry);
                HCD_QEMU_URB_EVENT(irp, HCD_QEMU_EV_REL_STOP, pdo->Serial);
            }
            IoReleaseCancelSpinLock(cancelIrql);
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, listIrql);
    n = 0;
    while (!IsListEmpty(&mine)) {
        entry = RemoveHeadList(&mine);
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        hcdParkedComplete((PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2],
                          irp);
        n++;
    }
    return n;
}

/*
 * A SELECT_CONFIGURATION has reached a PDO whose device left (hcd_urb.c,
 * hcdSubmitUrb's departed branch; design record 13 section 18.5): on 98 SE
 * and ME the departed device's held isochronous requests complete now,
 * CANCELED, rather than at the REMOVE. ME's usbaudio.sys selects before it
 * passes its REMOVE down, and completing its stream's requests inside the
 * PDO's REMOVE stopped ME in NTKERN at about one unplug in four (Phase 47,
 * runs/run-47.md); completed at the select they did not. The latch is set
 * and the requests taken off the list under the cancel spin lock, the lock
 * both departure park points read the latch under (HcdIoPark), so none is
 * held after this; they complete after the lock is released, each
 * returning its UrbsPending count once (hcdParkedComplete). Only a
 * departure's holds are taken. A departure parks a request only once the
 * teardown has taken it off the hardware - its transfer's callback after
 * its map is given back, or a submit refused before the core had it - and
 * a controller whose mastering could not be proven stopped parks nothing
 * (the core's HcdIoDeviceDrain holds its transfers, which are told kept
 * and never end), so nothing released here can still be reached by
 * DMA. A contained controller's or a ghost's hold (HcdIoHoldUnreadable) is
 * not a departure's and stays. Interrupt, bulk and control requests stay
 * held: hidclass's reason (section 10.5). NT is left as it is (section
 * 18.5). Returns how many. IRQL: <= DISPATCH_LEVEL, no spin lock held.
 */
ULONG HcdIoIsoRelease(PHCD_DEVICE_PDO pdo)
{
    LIST_ENTRY mine;
    PLIST_ENTRY entry;
    PLIST_ENTRY next;
    PIRP irp;
    PURB urb;
    KIRQL cancelIrql;
    ULONG n;

    if (!pdo->IsoReleaseOn) {
        return 0;
    }
    InitializeListHead(&mine);
    IoAcquireCancelSpinLock(&cancelIrql);
    pdo->IsoReleased = 1;
    for (entry = pdo->ParkedIrps.Flink; entry != &pdo->ParkedIrps;
         entry = next) {
        next = entry->Flink;
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        urb = (PURB)IoGetCurrentIrpStackLocation(irp)
                  ->Parameters.Others.Argument1;
        if ((irp->IoStatus.Information != HCD_PARK_DEPARTED &&
             irp->IoStatus.Information != HCD_PARK_DRAIN) ||
            urb->UrbHeader.Function != URB_FUNCTION_ISOCH_TRANSFER) {
            continue;
        }
        /* Listed, so its cancel routine has not run: that routine takes
         * the IRP off this list under this lock (hcdParkedCancel). */
        RemoveEntryList(entry);
        (VOID)IoSetCancelRoutine(irp, NULL);
        InsertTailList(&mine, entry);
        pdo->ParkedCount--;
        HCD_QEMU_URB_EVENT(irp, HCD_QEMU_EV_REL_ISO, pdo->Serial);
    }
    IoReleaseCancelSpinLock(cancelIrql);
    n = 0;
    while (!IsListEmpty(&mine)) {
        entry = RemoveHeadList(&mine);
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        hcdParkedComplete(pdo, irp);
        n++;
    }
    XHCI_DBG_VALUE("hcd: departed PDO selected, isochronous held released",
                   n);
    return n;
}

/*
 * Task 50.28 (design record 13 section 10.5.3, point 6, step 4): a PDO
 * reported missing on 2000 and later, once its relations request has been
 * issued (HcdDevicePdoGone). Under the cancel spin lock - the lock HcdIoPark
 * reads the mark under, so a request is either listed before the mark and
 * claimed here, or decided after it and not held - the PDO is marked
 * (GoneNow) and each IRP held with the drain's mark is decided by
 * XhciPipeClaimVerdict and claimed onto `mine`: unlinked, its cancel
 * routine cleared, with its verdict in its IoStatus.Status (this driver's
 * until the completion). The claim is the ownership boundary: an abort
 * horizon recorded before it - HcdIoAbortMark and HcdIoParkedRelease are
 * separate critical sections - is read here and wins (CANCELED); an abort
 * after it finds the IRP unlisted. A closing PDO's holds are left to the
 * closing's release (hcdPdoQuiesce and hcdDeletePdo set Closing before they
 * take this lock); an IRP whose cancel routine has run is no longer listed
 * (hcdParkedCancel). Nothing when the PDO's policy holds (98 SE and ME, or
 * XhciUnplugComplete 0) or the controller is `contained` (its holds stay,
 * point 5): the PDO is then not marked. Each claimed IRP keeps its count in
 * UrbsPending until HcdIoGoneFinish has completed it. The caller holds a
 * reference on the PDO's device object across this call and the finish.
 * Returns how many were claimed, and in *left how many it left held - a
 * closing PDO's, and any hold without the drain's mark - each of which its
 * PDO's closing (or an abort or cancel before it) completes; 0 when it
 * returns at once. IRQL: <= DISPATCH_LEVEL, no spin lock held.
 */
ULONG HcdIoGoneClaim(PHCD_DEVICE_PDO pdo, ULONG contained, PLIST_ENTRY mine,
                     PULONG left)
{
    PLIST_ENTRY entry;
    PLIST_ENTRY next;
    PIRP irp;
    KIRQL cancelIrql;
    ULONG in;
    ULONG verdict;
    ULONG n;

    *left = 0;
    if (pdo->UnplugAtOnce != XHCI_PIPE_UNPLUG_AT_ONCE || contained) {
        return 0;
    }
    n = 0;
    IoAcquireCancelSpinLock(&cancelIrql);
    pdo->GoneNow = 1;
    HCD_QEMU_URB_EVENT(NULL, HCD_QEMU_EV_CLAIM, pdo->Serial);
    for (entry = pdo->ParkedIrps.Flink; entry != &pdo->ParkedIrps;
         entry = next) {
        next = entry->Flink;
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        in = 0;
        if (pdo->Closing) {
            in |= XHCI_PARK_IN_CLOSING;
        }
        if (hcdAbortedLocked(pdo, irp, irp->Tail.Overlay.DriverContext[1],
                             irp->Tail.Overlay.DriverContext[3])) {
            in |= XHCI_PARK_IN_ABORTED;
        }
        if (((PURB)IoGetCurrentIrpStackLocation(irp)
                 ->Parameters.Others.Argument1)
                ->UrbHeader.Function == URB_FUNCTION_ISOCH_TRANSFER) {
            in |= XHCI_PARK_IN_ISO;
        }
        in |= (HCD_UNPLUG_ISO_KEEP != 0) ? XHCI_PARK_IN_ISO_KEEP : 0UL;
        verdict = XhciPipeClaimVerdict(
            irp->IoStatus.Information == HCD_PARK_DRAIN ? 1UL : 0UL, in);
        if (verdict == XHCI_PARK_CLAIM_LEAVE) {
            HCD_QEMU_URB_EVENT(irp, HCD_QEMU_EV_CLAIM_LEFT, pdo->Serial);
            (*left)++;
            continue;
        }
        RemoveEntryList(entry);
        (VOID)IoSetCancelRoutine(irp, NULL);
        pdo->ParkedCount--;
        HCD_QEMU_URB_EVENT(irp,
                           (verdict == XHCI_PARK_CLAIM_CANCEL)
                               ? HCD_QEMU_EV_CLAIM_CANCEL
                               : HCD_QEMU_EV_CLAIM_GONE,
                           pdo->Serial);
        irp->IoStatus.Status = (verdict == XHCI_PARK_CLAIM_CANCEL)
                                   ? STATUS_CANCELLED
                                   : STATUS_DEVICE_NOT_CONNECTED;
        InsertTailList(mine, entry);
        n++;
    }
    IoReleaseCancelSpinLock(cancelIrql);
    return n;
}

/*
 * Step 5: what HcdIoGoneClaim took, completed with its verdict - CANCELED
 * as hcdParkedComplete completes a released hold; DEVICE_GONE with the
 * URB's header as HcdIoPark wrote it and its packets as the drain wrote
 * them, the IRP STATUS_DEVICE_NOT_CONNECTED - each through HCD_URB_OUT,
 * its UrbsPending count returned once, after IoCompleteRequest has
 * returned. Returns how many of each, for the trace: DEVICE_GONE in bits
 * 15:8, CANCELED in bits 7:0, each at most 255. IRQL: <= DISPATCH_LEVEL,
 * no spin lock held.
 */
ULONG HcdIoGoneFinish(PLIST_ENTRY mine)
{
    PLIST_ENTRY entry;
    PHCD_DEVICE_PDO pdo;
    PIRP irp;
    ULONG gone;
    ULONG cancelled;

    gone = 0;
    cancelled = 0;
    while (!IsListEmpty(mine)) {
        entry = RemoveHeadList(mine);
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
        if (irp->IoStatus.Status == STATUS_CANCELLED) {
            hcdParkedComplete(pdo, irp);
            if (cancelled < 0xFFUL) {
                cancelled++;
            }
            continue;
        }
        irp->IoStatus.Status = STATUS_DEVICE_NOT_CONNECTED;
        irp->IoStatus.Information = 0;
        HCD_URB_OUT(irp);
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        (VOID)InterlockedDecrement((PLONG)&pdo->UrbsPending);
        if (gone < 0xFFUL) {
            gone++;
        }
    }
    return (gone << 8) | cancelled;
}

/* ----------------------------------------------------------------------- */
/* Refusals completed later                                                 */
/* ----------------------------------------------------------------------- */

/*
 * A URB this dispatch refuses is not completed inside the dispatch that
 * received it: Windows 98 SE's hidclass.sys resubmits its interrupt read
 * from that read's completion routine, so a refusal completed inline
 * recursed until the kernel stack overflowed and the guest reset (measured,
 * c8-98: a mouse unplugged, the trace one "refused" line after
 * another, then the guest gone). It is pended instead and completed by a
 * timer DPC at the next clock tick, which also paces a client's retries to
 * the tick. The timer, not the controller thread: the thread stops before
 * the devices' transfers are drained at a controller stop, and a drained
 * read's completion resubmits (batch (c)). Every refusal the URB path can
 * reach comes here - device gone, PDO closing, a closed pipe, no record
 * free, no MDL.
 *
 * The list, timer and DPC are the PDO's own, not the controller's: a PDO
 * can outlive its controller (orphaned while it awaits its REMOVE), and its
 * refusals must stay deferred then too, while the controller's storage
 * goes (batch (c)). The list lives under the cancel spin lock, so a
 * refusal is cancellable like any pended IRP. Counted on the PDO apart
 * from its URBs
 * (RefusedPending, which also holds one count while the timer is armed or
 * its DPC runs): a STOP or SURPRISE_REMOVAL waits for the URBs only, since
 * a client may keep resubmitting until its own stack hears of the stop; a
 * REMOVE, which reaches this PDO after every driver above has stopped
 * submitting, waits for both, and the PDO is never deleted before the
 * count is 0 (hcd_pdo.c). IRQL: <= DISPATCH_LEVEL.
 */
static VOID hcdRefusedCancel(PDEVICE_OBJECT obj, PIRP irp);

/* Pends the refusal and arms the tick that completes it (see above). IRQL:
 * <= DISPATCH_LEVEL; no lock held by the caller; takes the cancel spin lock
 * (raising to DISPATCH_LEVEL) and lets it go before it returns. */
NTSTATUS HcdIoRefuseLater(PHCD_DEVICE_PDO pdo, PIRP irp, PVOID urb,
                          LONG usbd)
{
    LARGE_INTEGER due;
    KIRQL cancelIrql;

    /* An isochronous URB's packets say so too, every path alike (the
     * bounds are HcdIoIsoRefused's; a call already made writes the same). */
    HcdIoIsoRefused(urb, usbd);
    ((PURB)urb)->UrbHeader.Status = usbd;
    irp->Tail.Overlay.DriverContext[2] = pdo;
    (VOID)InterlockedIncrement((PLONG)&pdo->RefusedPending);
    IoMarkIrpPending(irp);
    IoAcquireCancelSpinLock(&cancelIrql);
    (VOID)IoSetCancelRoutine(irp, hcdRefusedCancel);
    InsertTailList(&pdo->RefusedIrps, &irp->Tail.Overlay.ListEntry);
    if (!pdo->RefuseArmed) {
        pdo->RefuseArmed = 1;
        (VOID)InterlockedIncrement((PLONG)&pdo->RefusedPending);
        HcdRelativeMs(&due, 1);         /* the next tick */
        (VOID)KeSetTimer(&pdo->RefuseTimer, due, &pdo->RefuseDpc);
    }
    IoReleaseCancelSpinLock(cancelIrql);
    return STATUS_PENDING;
}

/* A refusal cancelled before its tick: completed here, as cancelled. The
 * DPC takes its IRPs off the list under the cancel spin lock and clears
 * their routines there, so one still listed is this routine's alone.
 * Called with the cancel spin lock held. IRQL: DISPATCH_LEVEL at entry,
 * lowered by letting that lock go to the IRQL the cancel was raised from
 * (<= DISPATCH_LEVEL), where the IRP is completed with no lock held. */
static VOID hcdRefusedCancel(PDEVICE_OBJECT obj, PIRP irp)
{
    PHCD_DEVICE_PDO pdo;

    UNREFERENCED_PARAMETER(obj);
    RemoveEntryList(&irp->Tail.Overlay.ListEntry);
    IoReleaseCancelSpinLock(irp->CancelIrql);
    pdo = (PHCD_DEVICE_PDO)irp->Tail.Overlay.DriverContext[2];
    HcdIoIsoRefused(
        IoGetCurrentIrpStackLocation(irp)->Parameters.Others.Argument1,
        HCD_USBD_CANCELED);
    ((PURB)IoGetCurrentIrpStackLocation(irp)->Parameters.Others.Argument1)
        ->UrbHeader.Status = HCD_USBD_CANCELED;
    irp->IoStatus.Status = STATUS_CANCELLED;
    irp->IoStatus.Information = 0;
    HCD_URB_OUT(irp);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    (VOID)InterlockedDecrement((PLONG)&pdo->RefusedPending);
}

/* The refusals listed at the tick - only those, so a client resubmitting
 * from its completion routine waits for the next one. IRQL:
 * DISPATCH_LEVEL (a timer's DPC); takes the cancel spin lock to take the
 * list and lets it go before any completion, so none is held across one. */
static VOID hcdRefusedDpc(PKDPC dpc, PVOID context, PVOID arg1, PVOID arg2)
{
    LIST_ENTRY mine;
    PLIST_ENTRY entry;
    PHCD_DEVICE_PDO pdo;
    PIRP irp;
    PURB urb;
    NTSTATUS status;
    KIRQL cancelIrql;

    UNREFERENCED_PARAMETER(dpc);
    UNREFERENCED_PARAMETER(arg1);
    UNREFERENCED_PARAMETER(arg2);
    pdo = (PHCD_DEVICE_PDO)context;
    InitializeListHead(&mine);
    IoAcquireCancelSpinLock(&cancelIrql);
    while (!IsListEmpty(&pdo->RefusedIrps)) {
        entry = RemoveHeadList(&pdo->RefusedIrps);
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        (VOID)IoSetCancelRoutine(irp, NULL);
        InsertTailList(&mine, entry);
    }
    pdo->RefuseArmed = 0;
    IoReleaseCancelSpinLock(cancelIrql);
    while (!IsListEmpty(&mine)) {
        entry = RemoveHeadList(&mine);
        irp = CONTAINING_RECORD(entry, IRP, Tail.Overlay.ListEntry);
        urb = (PURB)IoGetCurrentIrpStackLocation(irp)
                  ->Parameters.Others.Argument1;
        if (irp->Cancel) {
            /* The URB says what the IRP says, its packets too. */
            HcdIoIsoRefused(urb, HCD_USBD_CANCELED);
            urb->UrbHeader.Status = HCD_USBD_CANCELED;
            status = STATUS_CANCELLED;
        } else if (pdo->Closing) {
            /*
             * A STOP or REMOVE is under way: STATUS_DELETE_PENDING, never
             * STATUS_DEVICE_NOT_CONNECTED. Windows 98 SE's hidclass.sys
             * answers a read failing with DEVICE_NOT_CONNECTED by failing
             * every client read and resubmitting at once while its device
             * is still started (0x110A7, then 0x10C20's state test at
             * 0x10C60, static), and it leaves that state only after the
             * REMOVE this PDO is waiting in returns - so the resubmissions
             * never stopped and the REMOVE never ended (c10/c11, a USB
             * keyboard and tablet unplugged). Any other
             * failure takes its one-second back-off instead.
             */
            status = STATUS_DELETE_PENDING;
        } else {
            status = (NTSTATUS)XhciPipeNtStatus(
                (ULONG)urb->UrbHeader.Status);
        }
        irp->IoStatus.Status = status;
        irp->IoStatus.Information = 0;
        HCD_URB_OUT(irp);
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        (VOID)InterlockedDecrement((PLONG)&pdo->RefusedPending);
    }
    /* The arm's count, last: once it is 0 the PDO may be deleted. */
    (VOID)InterlockedDecrement((PLONG)&pdo->RefusedPending);
}

/* The PDO's list, timer and DPC, at its creation (hcd_pdo.c). IRQL:
 * PASSIVE_LEVEL; takes no lock (the PDO is not yet reachable by another
 * thread). */
VOID HcdIoRefusedInit(PHCD_DEVICE_PDO pdo)
{
    ULONG i;

    InitializeListHead(&pdo->RefusedIrps);
    InitializeListHead(&pdo->ParkedIrps);
    pdo->ParkedCount = 0;
    pdo->IsoReleased = 0;
    /* The 9x class drivers' release, under VMM alone (the platform answer,
     * rdcuplat.h; design record 0025, section 9.4). */
    pdo->IsoReleaseOn = RdcuPlatIsVmm() ? 1UL : 0UL;
    /* Task 50.28: held until its creator copies the controller's policy. */
    pdo->UnplugAtOnce = XHCI_PIPE_UNPLUG_HELD;
    pdo->GoneNow = 0;
    pdo->SubmitSeq.Lo = 0;
    pdo->SubmitSeq.Hi = 0;
    pdo->AbortAll.Lo = 0;
    pdo->AbortAll.Hi = 0;
    pdo->AbortCount = 0;
    for (i = 0; i < HCD_PDO_ABORTS; i++) {
        pdo->AbortPipe[i] = NULL;
        pdo->AbortHorizon[i].Lo = 0;
        pdo->AbortHorizon[i].Hi = 0;
    }
    KeInitializeTimer(&pdo->RefuseTimer);
    KeInitializeDpc(&pdo->RefuseDpc, hcdRefusedDpc, pdo);
    pdo->RefuseArmed = 0;
    pdo->RefusedPending = 0;
}

/* Before the PDO is deleted, and at its REMOVE: every refusal completed,
 * the timer disarmed and its DPC returned. IRQL: PASSIVE_LEVEL (it
 * waits); takes no lock and holds none across the wait. */
VOID HcdIoRefusedDrain(PHCD_DEVICE_PDO pdo)
{
    LARGE_INTEGER due;

    while (pdo->RefusedPending != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}
