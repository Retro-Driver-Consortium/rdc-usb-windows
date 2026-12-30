/*
 * hcd.h - the WDM objects of xhci98.sys, the successor host controller driver
 * (design record 13 section 5.2; roadmap-hcd.md Phase 26).
 *
 * One driver object in two PnP roles. As the controller's function driver it
 * owns a controller FDO attached over the PCI PDO; as the root hub's it owns a
 * root-hub FDO attached over the root-hub PDO the controller FDO created. The
 * role is decided at AddDevice by whether this driver object created the PDO
 * (section 5.2), and every extension begins with HCD_COMMON so a dispatch
 * routine can tell which object it was handed.
 *
 * The controller FDO's extension embeds the miniport's XHCI_EXTENSION, which
 * the kept controller sequence (xhci_init.c, xhci_cmd.c, xhci_evt.c) runs on
 * unchanged; HcdControllerFromExt is the way back from it.
 *
 * DDK-dependent: this header is for the kernel files only. The pure core never
 * includes it.
 */

#ifndef RDCU_HCD_H
#define RDCU_HCD_H

/* The kit first: the core's headers bring none (rdc-usb-core record 0031),
 * and their names give way to the kit's. The two pool macros undone, as the
 * core's header did when it brought the kit. */
#include <ntddk.h>
#ifdef ExAllocatePool
#undef ExAllocatePool
#endif
#ifdef ExFreePool
#undef ExFreePool
#endif
#include "rdcuplat.h"
#include "xhci_types.h"
#include "xhci.h"
#include "xhci_usbport.h"
#include "xhci_enum.h"
#include "xhci_pipe.h"
#include "xhci_func.h"
#include "xhci_xport.h"
#include "xhci_bot.h"
#include "rdcu_silent.h"
#include "xhci_regsrc.h"
#include "xhci_hub.h"
#include "xhci_sshub.h"
#include "xhci_link.h"
#include "xhci_susp.h"
#include "xhci_suspctl.h"
#include "xhci_psw.h"
#include "xhci_pirq.h"
#include "xhci_stream.h"
#include "rdcu_usbdx.h"
#include "xhci_counters.h"
#include "xhci_strictchk.h"
#include "xhci_inj.h"
#include "xhci_retryctl.h"
#include "xhci_xstat.h"
#include "rdcu_hcdperf.h"
#include "xhci_quirkctl.h"
#include "xhci_xpipe.h"
#include "rdcu_xfer.h"
#include "xhci_poll.h"
#include "xhci_msi.h"
#include "xhci_hlpr.h"
#include "rdcu_msg4.h"
#include "xhci_core.h"
/* The contract's xHCI part (rdc-usb-core's src/include; design record 0060,
 * step W3): the handles' records (RdcuXhciCore) and the start's settings
 * (HcdCtlStartSettings) this host defines. */
#include "rdcuxhc.h"
#include "xhci_reset.h"
#include "xhci_ctltimers.h"
#include "xhci_ctl.h"
#include "xhci_msg4ctl.h"
#include "xhci_poller.h"
/* The transfer model's pure parts (design record 0060, step W7), which the
 * transfer object of step W4 keeps its references and its split in. */
#include "rdcu_wsvc_pure.h"
#include "rdcu_hcd_cfgpure.h"
#include "xhci_cfgctl.h"

/*
 * The x86 image must load on 98 SE, whose NTKERN has no I/O work items.
 * Both queues call back at PASSIVE_LEVEL. Allocate, free and queue at
 * <= DISPATCH_LEVEL, with the owner still live and the item off the queue.
 */
#if defined(_M_AMD64)
typedef PIO_WORKITEM HCD_WORK_ITEM;
#define HcdWorkAllocate(Item, Device) (((Item) = IoAllocateWorkItem(Device)) != NULL)
#define HcdWorkFree(Item) do { \
    if ((Item) != NULL) { \
        IoFreeWorkItem(Item); \
        (Item) = NULL; \
    } \
} while (0)
#define HcdWorkQueue(Item, Routine, Context) \
    IoQueueWorkItem((Item), (Routine), DelayedWorkQueue, (Context))
#define HCD_WORK_ROUTINE(Name) VOID NTAPI Name(PDEVICE_OBJECT workDevice, PVOID context)
#define HCD_WORK_UNUSED_DEVICE() UNREFERENCED_PARAMETER(workDevice)
#else
typedef WORK_QUEUE_ITEM HCD_WORK_ITEM;
#define HcdWorkAllocate(Item, Device) TRUE
#define HcdWorkFree(Item) ((VOID)0)
#define HcdWorkQueue(Item, Routine, Context) do { \
    ExInitializeWorkItem(&(Item), (Routine), (Context)); \
    ExQueueWorkItem(&(Item), DelayedWorkQueue); \
} while (0)
#define HCD_WORK_ROUTINE(Name) VOID NTAPI Name(PVOID context)
#define HCD_WORK_UNUSED_DEVICE() ((VOID)0)
#endif

/* Message-signalled interrupts (design records 15 section 4.3 and 18): the
 * qemu flavour's failed message connection, its switch that keeps the
 * requirements filter from stripping, and its no-line rewrite. */
#define HCD_VALUE_QEMU_MSG_FAIL L"RdcUsbQemuMsgConnectFail"
#define HCD_VALUE_QEMU_NO_STRIP L"RdcUsbQemuMsi86NoStrip"
#define HCD_VALUE_QEMU_NO_LINE  L"RdcUsbQemuMsi86InjNoLine"

/*
 * The processor's time-stamp counter (task 36.21; xhci_xstat.h): the only
 * clock finer than the system time's tick on every target that needs no
 * import - the RDTSC instruction, which a kernel-mode caller may always
 * execute where the processor has it; where it has not (a 486 under Windows
 * 98 or ME) the counts are 0 (issue 0024). MSVC 6.0's
 * assembler predates the mnemonic, so x86 emits its two bytes; amd64 has
 * the compiler's intrinsic through wdm.h (hcd_io.c, HcdTscRead).
 * HcdTscStamp takes the full count and, from CPUID leaf 1, the initial
 * APIC ID of the processor that read it - no processor number is an
 * import on Windows 98 - so an interval is measured only within one
 * processor's clock (XhciXstatInterval). On a processor without an APIC
 * the ID reads 0, which is a uniprocessor's anyway. IRQL: any; below
 * DISPATCH_LEVEL HcdTscStamp raises to it for the ID and the count and
 * then restores the caller's IRQL, so both come from one processor.
 * HcdTscRead alone takes no IRQL step.
 */
VOID HcdTscRead(PULONG lo, PULONG hi);
/*
 * Task 47.30 (design record 13 section 11.10, point 9): how a start reached
 * its event ring, bits 23:16 of the evt.ring note. XhciEventRingTrbs 256
 * asks for the in-block ring (HCD_EVT_ROUTE_VALUE); task 49.35 adds a
 * controller below xHCI 1.0 held there (HCD_EVT_ROUTE_HELD) and the value
 * absent (HCD_EVT_ROUTE_DEFAULT). With the larger ring asked for, the qemu
 * flavour's XhciQemuEventRing 1 keeps the in-block ring
 * (HCD_EVT_ROUTE_TEST), 2 takes the wide block whatever the first one's
 * placement, 3 has both requests read as refused.
 */
#define HCD_EVT_ROUTE_BLOCK     0UL /* the 16 KiB block                  */
#define HCD_EVT_ROUTE_WIDE      1UL /* the 32 KiB block's window         */
#define HCD_EVT_ROUTE_REFUSED   2UL /* no block: the in-block ring       */
#define HCD_EVT_ROUTE_TEST      3UL /* the qemu value's in-block ring    */
#define HCD_EVT_ROUTE_VALUE     4UL /* XhciEventRingTrbs 256             */
#define HCD_EVT_ROUTE_HELD      5UL /* 49.35: the controller below 1.0   */
#define HCD_EVT_ROUTE_DEFAULT   6UL /* 49.35: the value absent           */
#define HCD_EVT_QEMU_NONE       0UL
#define HCD_EVT_QEMU_SMALL      1UL
#define HCD_EVT_QEMU_WIDE       2UL
#define HCD_EVT_QEMU_REFUSE     3UL
VOID HcdTscStamp(PXHCI_XSTAT_STAMP s);

/* One class driver's telemetry (IOCTL_RDCU_TELEMETRY, rdcu_xfer.h):
 * the device it came from (Owner: the device record, compared and never
 * followed, NULL once the record is freed - HcdIoDeviceGone - when State
 * becomes departed), its slot, the sends taken since this device took the
 * record, the counter at the last, and the record as it came. Under the
 * controller lock. */
#define HCD_UAS_TELE_RECORDS    XHCI_SNAPSHOT_HCD_TELE_COUNT
typedef struct _HCD_UAS_TELE {
    PVOID Owner;
    ULONG State;                    /* XHCI_SNAPSHOT_HCD_TELE_S_*         */
    ULONG Slot;
    ULONG Taken;
    ULONG TscLo;
    ULONG TscHi;
    ULONG Word[RDCU_TELE_WORDS];
    /* Issue 26: the same device's last failures (RDCU_FAILURES, its
     * count then its ring), all 0 until one comes; zeroed when another
     * device takes the record. */
    ULONG Fail[RDCU_FAIL_TOTAL_WORDS];
    /* Task 49.39: a version 2 record's times and ATA refusal bits, and the
     * failure count they belong to (0 with a version 1 record). */
    ULONG FailTimeCount;
    ULONG FailTimes[RDCU_FAIL_RECORDS];
    ULONG FailAta;
} HCD_UAS_TELE, *PHCD_UAS_TELE;
XHCI_C_ASSERT(hcd_uas_tele_words,
              RDCU_TELE_WORDS == XHCI_SNAPSHOT_HCD_TELE_BODY_WORDS);
XHCI_C_ASSERT(hcd_uas_fail_words,
              RDCU_FAIL_RECORDS * RDCU_FAIL_WORDS + 1 ==
                  XHCI_SNAPSHOT_HCD_UFAIL_RECORD_WORDS);

#define HCD_KIND_CONTROLLER_FDO 0x43464448UL /* 'HDFC' */
#define HCD_KIND_ROOTHUB_PDO    0x50524448UL /* 'HDRP' */
#define HCD_KIND_ROOTHUB_FDO    0x46524448UL /* 'HDRF' */
#define HCD_KIND_DEVICE_PDO     0x50444448UL /* 'HDDP' */
#define HCD_KIND_HUB_FDO        0x46484448UL /* 'HDHF' (task 33.4)  */
#define HCD_KIND_COMPOSITE_FDO  0x46434448UL /* 'HDCF' (task 36.43) */
/* The boot's DMA ledger record (rdcu_hcd_dma.c; design record 0001,
 * section 6.6): no HCD_COMMON beyond its Kind. */
#define HCD_KIND_LEDGER         0x474C4448UL /* 'HDLG' */
/* The shutdown device of usbstor's keep (rdcu_hcd_ustor.c; design record
 * 0058, section 4): no HCD_COMMON beyond its Kind. */
#define HCD_KIND_USTOR          0x54534448UL /* 'HDST' */

/* The PnP state the dispatch routines gate on. Windows 98 can deliver a
 * REMOVE as the first PnP IRP after START (no SURPRISE_REMOVAL before it;
 * win98-wdm.md), so every state may move straight to HCD_PNP_REMOVED. */
#define HCD_PNP_ADDED            0UL
#define HCD_PNP_STARTED          1UL
#define HCD_PNP_STOP_PENDING     2UL
#define HCD_PNP_STOPPED          3UL
#define HCD_PNP_REMOVE_PENDING   4UL
#define HCD_PNP_SURPRISE_REMOVED 5UL
#define HCD_PNP_REMOVED          6UL

typedef struct _HCD_COMMON {
    ULONG Kind;
    PDEVICE_OBJECT Self;
    ULONG PnpState;
    ULONG PnpStateBeforeQuery;
    DEVICE_POWER_STATE DevicePower;
    SYSTEM_POWER_STATE SystemPower;
    PDEVICE_OBJECT RetiredNext;     /* an orphaned PDO on Windows 98's
                                     * retired list (hcd_pdo.c)          */
} HCD_COMMON, *PHCD_COMMON;

/*
 * The URB transfer path (hcd_io.c, 26-A.5; design record 13 sections 6 and
 * 11.3; design record 0060, section 6). A pipe is one endpoint of one
 * device, with a fixed set of the core's transfer records. A URB is one
 * transfer of this driver's (HCD_URB_XFER, below), submitted through the
 * contract; one that finds every record of its pipe out waits on the
 * adapter's waiting list (rdc-usb-core's xhci_adapt.c).
 */

/* The USBD statuses this driver sets where usbdi.h is not included, a
 * cancelled record's status (HCD_XFER_CANCEL_STATUS), staging's states
 * and kinds, a reserve's kinds and the hold's states are rdc-usb-core's
 * (xhci_rec.h), with the transfer record. */

/* HcdIoSubmit flags. */
#define HCD_IO_IN           0x1UL   /* data moves device to host          */
#define HCD_IO_SHORT_OK     0x2UL   /* USBD_SHORT_TRANSFER_OK              */
#define HCD_IO_ISOCH        0x4UL   /* URB_FUNCTION_ISOCH_TRANSFER         */
#define HCD_IO_ASAP         0x8UL   /* USBD_START_ISO_TRANSFER_ASAP        */

/* One transfer as a URB asks for it (hcd_urb.c, HcdUrbIoRequest): read
 * once, at dispatch, where its transfer is filled (hcd_io.c). */
typedef struct _HCD_IO_REQUEST {
    PVOID Handle;                   /* the pipe; NULL is the default pipe  */
    ULONG Control;                  /* Setup holds the SETUP bytes         */
    UCHAR Setup[8];
    ULONG Flags;                    /* HCD_IO_*                            */
    PVOID Buffer;
    PMDL Mdl;                       /* wins over Buffer                    */
    ULONG Length;
    PULONG LengthOut;               /* the URB's TransferBufferLength      */
} HCD_IO_REQUEST, *PHCD_IO_REQUEST;

/*
 * The window MDLs map at most HCD_STAGE_WINDOW bytes of a client's MDL at
 * a time (staging; HCD_STAGE_TD_SLABS is rdc-usb-core's, xhci_rec.h).
 */
#define HCD_STAGE_WINDOWS   4UL
#define HCD_STAGE_WINDOW    0x10000UL



/* Record 13 section 11.8, point 3: the event budget counts one underrun
 * for each record an isochronous pipe can publish while nothing drains,
 * and one more (section 11.9). */
XHCI_C_ASSERT(hcd_iso_events_over_trbs,
              XHCI_ISO_EVENTS_OVER_TRBS == HCD_ISO_PIPE_XFERS + 1UL);

/* ---- Design record 0060, step W4: the transfer object --------------- */

/*
 * This driver's transfer, one per URB (design record 0060, section 6.2;
 * question 1409): the contract's transfer first, in the xHCI part's form
 * that names each isochronous packet's exact USBD status (rdcuxhc.h,
 * RDCU_XHCI_XFER), so &X.Xfer is what is submitted and its Context names
 * this transfer; then the request's objects. Allocated from the pool at
 * the URB's dispatch with its page list and, for an isochronous URB, its
 * packets and their USBD words after it (hcd_io.c, hcdUxAlloc); freed
 * when its references are gone (Life: the dispatch's, held to the URB's
 * end, and each cancel's while it calls the core). Never in a core
 * record: a record reaches it as its Client (HcdIoUxOfClient).
 *
 * Under XferLock: Link (the controller's list of transfers), Life, State,
 * Latched, CancelOwed and, while it waits behind its device's gate,
 * MapLink on that device's held list; under MapLock, MapLink on the map
 * queue. The rest is written by the one context that owns the transfer at
 * the time (the dispatch, the map's routine, the submit, the callback),
 * which hand it on in that order.
 */
#define HCD_UX_SIGNATURE    0x52465855UL    /* 'UXFR' */

#define HCD_UX_MAPPING      1UL     /* a piece queued for, or in, its map  */
#define HCD_UX_HELD         2UL     /* mapped, held behind its device's
                                     * gate (HcdIoGateClose)                */
#define HCD_UX_CORE         3UL     /* a piece is the core's               */
#define HCD_UX_ENDED        4UL     /* the URB ended                       */

typedef struct _HCD_URB_XFER {
    RDCU_XHCI_XFER X;
    ULONG Signature;
    LIST_ENTRY Link;
    LIST_ENTRY MapLink;
    LIST_ENTRY CancelLink;          /* a PDO's or a pipe's cancel's own list */
    struct _HCD_CONTROLLER *Controller;
    PHCD_USB_DEVICE Device;         /* referenced (Refs) to the URB's end   */
    struct _HCD_DEVICE_PDO *Pdo;    /* counted (UrbsPending) to its end     */
    PIRP Irp;
    PVOID Urb;                      /* PURB; usbdi.h is hcd_io.c's alone   */
    PVOID Handle;                   /* the URB's pipe handle, as it came   */
    PHCD_PIPE Pipe;                 /* the record it named at the dispatch,
                                     * compared only until the core has a
                                     * piece, whose node keeps it          */
    PVOID ParkHandle;               /* the park's identity, compared only  */
    PVOID ParkParent;
    PMDL Mdl;
    ULONG OwnMdl;                   /* built here, freed at the end        */
    PULONG LengthOut;               /* the URB's TransferBufferLength      */
    ULONG Length;                   /* the URB's bytes                     */
    ULONG Flags;                    /* HCD_IO_*                            */
    ULONG Control;
    ULONG Isoch;
    ULONG WideIsoIn;                /* staged wide IN needs its own CPU view */
    ULONG MaxPacket;                /* the pipe's, read at the dispatch    */
    ULONG PipeType;                 /* XHCI_PIPE_XFER_*, read there too    */
    ULONG PumpOk;                   /* own UAS bulk at dispatch, immutable */
    ULONG PipeIn;                   /* the endpoint's direction, as well   */
    ULONG ZeroAsked;                /* the URB asked the zero packet       */
    ULONG Limit;                    /* a piece's page-list room, bytes     */
    ULONG Seq;                      /* the IRP's cancel identity           */
    RDCU_WSVC_XFER_LIFE Life;
    ULONG State;                    /* HCD_UX_*                            */
    ULONG Latched;                  /* a cancel latched on the URB         */
    ULONG CancelOwed;               /* a cancel the gate's opener makes    */
    ULONG CancelListed;             /* on a cancel's list (CancelLink)     */
    PUCHAR Buffer;                  /* the URB's TransferBuffer, or NULL   */
    RDCU_WSVC_SPLIT Split;
    ULONG NextStart;                /* the next piece's first byte         */
    ULONG PieceStart;
    ULONG Piece;
    ULONG Last;
    PVOID MapBase;                  /* the piece's map registers           */
    ULONG MapCount;
    ULONG Mapped;
    PUCHAR Bounce;                  /* a block below 4 GB, or NULL         */
    RDCU_DEVADDR BouncePa;
    ULONG BounceBytes;
    ULONG PieceBounced;             /* the piece went by the block         */
    HCD_WORK_ITEM Work;             /* the block's making and its return   */
    ULONG PageRoom;                 /* entries of Pages                    */
    RDCU_DEVADDR *Pages;
    ULONG PacketRoom;
} HCD_URB_XFER, *PHCD_URB_XFER;

/* A device's host slot holds its request gate, held requests and count
 * of active URBs. The core's slot queue holds deferred configuration
 * tokens (core design record 0080). */
typedef struct _HCD_SLOT_HOST {
    RDCU_WSVC_CALL_GATE Gate;
    LIST_ENTRY Held;
    LONG Urbs;
} HCD_SLOT_HOST, *PHCD_SLOT_HOST;

/* ---- End of step W4's transfer object ------------------------------ */

/* A refill's waits (HCD_REFILL_*), the record a TD belongs to
 * (HcdIoXferOf), the wide entries' count (HCD_WIDE_ENTRIES) and their
 * TRB scratch (HCD_WIDE_SCRATCH_TRBS) are rdc-usb-core's (xhci_rec.h),
 * with the transfer record. */
/*
 * XhciWideMap when the value is absent: off (owner, for 2.2.0.3
 * and 2.3.0.0: regression unlikely but
 * unquantified, a silent-corruption failure mode, no gate-code defect;
 * record 13 section 11.6). 1 in the key opts in. The one constant to
 * flip. Promotion still needs Windows 2000 or later, the
 * adapter's register-free grant (XHCI_XPIPE_FREE_GRANT), the start's
 * register-free check (XhciXferWideWithdraw) and, per URB, a NULL
 * map register base.
 */
#define HCD_WIDE_MAP_DEFAULT 0UL



/* About 13 KiB an entry, about 104 KiB for the eight, on both
 * architectures; the bound the record states (section 11.6, point 3). */
XHCI_C_ASSERT(hcd_wide_entry_bytes, sizeof(HCD_WIDE_ENTRY) <= 14336);


/* The host parts of a device's, a pipe's and a transfer record's
 * (xhci_rec.h's Host members) are the adapter's since design record 0060,
 * step W4 (rdc-usb-core's xhci_adapt.h): this driver keeps nothing in a
 * core record. A device's PDO and request gate are kept by its slot.
 * Queued configuration requests live in the core's queue. A transfer's
 * request objects are kept in HCD_URB_XFER. */

/* Distinct pipe handles a PDO keeps an abort horizon for: more than any
 * configuration opens (31 endpoints and the default pipe). */
#define HCD_PDO_ABORTS 32UL

/* A device PDO (hcd_pdo.c): one per enumerated device, a child of the root
 * hub. Carries its own copies of the descriptors, so it may outlive the
 * device record; Device is the record while the device is present. */
typedef struct _HCD_DEVICE_PDO {
    HCD_COMMON Common;
    struct _HCD_CONTROLLER *Controller;
    struct _HCD_DEVICE_PDO *Next;   /* listed or gone list, PdoListLock    */
    PHCD_USB_DEVICE Device;         /* the record while present (thread)   */
    /* Design record 0060, step W5 (section 7): the device's handle of the
     * contract while Device is set (its record's, RdcuXhciDevHandle), set
     * and cleared with Device; and the generation of the presentation the
     * PDO serves (RDCU_DEV_INFO.Generation, read inside RdcuSvcDevPresent
     * and taken again at a dormant PDO's revival), which names that
     * presentation in a port's cycle or re-presentation this driver asks
     * (HcdEnumCycle, HcdEnumRepresent). Generation stays when Device is
     * cleared: a cycle asked for a PDO whose device left names a
     * presentation no record carries any longer, and does nothing.
     * Written by the thread under PdoListLock, read under it or by the
     * thread. */
    RDCU_DEV *Handle;
    ULONG Generation;
    /* The lifecycle, under PdoListLock (hcd_pdo.c):                         */
    ULONG Listed;                   /* on DevicePdos: in the relations      */
    ULONG Reported;                 /* returned in a BusRelations answer    */
    ULONG MissingReported;          /* omitted from one since it was gone   */
    ULONG RemoveReceived;           /* PnP's IRP_MN_REMOVE_DEVICE seen      */
    ULONG PnpStarted;               /* a START seen: PnP has its devnode, so
                                     * its properties may be asked (the
                                     * door's driver key, hcd_door.c)     */
    ULONG DeletePending;            /* on RemovedPdos, deleted at the next
                                     * relations answer (hcd_pdo.c)       */
    ULONG Dormant;                  /* listed with no device: stopped by PnP
                                     * across a controller stop, revived by
                                     * its device's re-enumeration        */
    ULONG Surprised;                /* IRP_MN_SURPRISE_REMOVAL seen        */
    ULONG ParentLetGo;              /* removed by PnP, then its hub's FDO
                                     * removed too: PnP has forgotten it,
                                     * no answer carries it again, and the
                                     * next hub FDO start cycles its port
                                     * (HcdDevicePdoLetGo, task 33.4)     */
    ULONG RepresentAsked;           /* its cycle asked in this start's
                                     * batch (HcdDevicePdoRepresent)      */
    ULONG Deleted;                 /* IoDeleteDevice called: once only     */
    ULONG Serial;                   /* the name's number; a port waits on it */
    ULONG Closing;                  /* stopping or removed: URBs refused  */
    LONG CancelOut;                 /* 50.26: the controller's CancelOut,
                                     * copied at creation and revival, kept
                                     * by an orphan (HcdUrbOut)           */
    ULONG Ghost;                    /* 98 SE and ME: started after its
                                     * device left, answering from its
                                     * copies (design record 13 section
                                     * 10.5.2); PdoListLock when set     */
    ULONG StopCarry;                /* 98 SE and ME: taken off the bus by
                                     * a containment's drop, so carried in
                                     * the relations while PnP holds it
                                     * stopped, until its next START or
                                     * its REMOVE (design record 17
                                     * section 4.13.10); PdoListLock      */
    ULONG CarryNoted;               /* pdo.carry logged once; PdoListLock */
    volatile LONG UrbsPending;      /* URB IRPs pended here and not yet
                                     * completed; REMOVE waits for 0      */
    volatile LONG CancelsUnserved;  /* waiting IRPs cancelled with no
                                     * controller (hcdWaitCancel)         */
    /* Refusals completed at the next clock tick (HcdIoRefuseLater):
     * the list under the cancel spin lock. RefusedPending counts each
     * refusal and one more while the timer is armed or its DPC runs;
     * REMOVE and the PDO's deletion wait for 0. */
    LIST_ENTRY RefusedIrps;
    KTIMER RefuseTimer;
    KDPC RefuseDpc;
    ULONG RefuseArmed;
    volatile LONG RefusedPending;
    /* URB IRPs of a device that left, held until the client aborts or
     * cancels them or the PDO stops or goes (HcdIoPark, hcd_io.c): the
     * list under the cancel spin lock, each still counted in UrbsPending. */
    LIST_ENTRY ParkedIrps;
    ULONG ParkedCount;
    /* Set once, on 98 SE and ME, by a SELECT_CONFIGURATION reaching the
     * PDO after its device left (HcdIoIsoRelease, design record 13
     * section 18.5), under the cancel spin lock: from then on a departed
     * device's isochronous request is completed CANCELED rather than held.
     * Never cleared: a departed PDO is deleted at its REMOVE. */
    ULONG IsoReleased;
    /* Whether that release applies here - 98 SE or ME - read once at the
     * PDO's creation at PASSIVE_LEVEL (HcdIoRefusedInit), since
     * IoIsWdmVersionAvailable is PASSIVE_LEVEL only and a select may be
     * submitted at DISPATCH_LEVEL. */
    ULONG IsoReleaseOn;
    /* Task 50.28 (design record 13 section 10.5.3): the controller's
     * policy for a departed device's requests, copied at the PDO's
     * creation and at a dormant PDO's revival (XHCI_PIPE_UNPLUG_*), and
     * the mark its report sets once PnP has been asked (HcdIoGoneClaim):
     * from then on a request the drain reaches is not held. Set under the
     * cancel spin lock, never cleared: a PDO reported missing is never
     * listed again. */
    ULONG UnplugAtOnce;
    ULONG GoneNow;
    /* Abort horizons (HcdIoAbortMark, hcd_io.c), under the cancel spin
     * lock: every URB IRP is stamped at its dispatch with the next value
     * of SubmitSeq - a 64-bit count as a Lo/Hi pair; the IRP keeps its low
     * word in DriverContext[0] - and an ABORT_PIPE records the value its
     * own stamp took as its pipe's horizon, or, for a handle it cannot
     * place, every pipe's (AbortAll). A request whose stamp is at or below
     * its pipe's horizon was submitted before an abort of it and is
     * completed CANCELED rather than held (xhci_pipe.h, XhciSeqCovers). A
     * horizon is never cleared or evicted: a table that is full raises
     * AbortAll instead. */
    XHCI_SEQ64 SubmitSeq;
    XHCI_SEQ64 AbortAll;
    ULONG AbortCount;
    PVOID AbortPipe[HCD_PDO_ABORTS];
    XHCI_SEQ64 AbortHorizon[HCD_PDO_ABORTS];
    volatile LONG Busy;             /* dispatches inside hcd_urb.c, raised
                                     * before Controller is read; the
                                     * parent's release waits it out      */
    ULONG Port;                     /* its device's Location: the port
                                     * handshake (hcdPortNotify) names it */
    ULONG InstanceKey;              /* the instance id without a serial id
                                     * (XhciHubInstanceKey): the root port,
                                     * with the route above it behind hubs */
    ULONG Address;                  /* DEVICE_CAPABILITIES Address and
                                     * UINumber: the port on the parent it
                                     * is presented under (XhciHubPdoAddress,
                                     * section 10.11). Fixed at creation  */
    char SerialId[XHCI_SERIAL_ID_BYTES]; /* the instance id's serial (33.2,
                                     * XhciFuncInstanceId) and UniqueID
                                     * TRUE; empty for the location form.
                                     * Fixed at creation, and under
                                     * PdoListLock until listed          */
    char ReadSerialId[XHCI_SERIAL_ID_BYTES]; /* the serial id as read,
                                     * kept when a duplicate empties
                                     * SerialId: what a dormant group
                                     * named by its place is matched on  */
    char KeepSerialId[XHCI_SERIAL_ID_BYTES]; /* task 49.34: the serial its
                                     * device last read, refreshed at a
                                     * revival: what the keeps' twin check
                                     * (hcdSerialTwinLocked) compares, and
                                     * nothing else reads; PdoListLock   */
    ULONG SerialUnread;             /* every serial read failed
                                     * (HCD_SERIAL_FAILED): ReadSerialId
                                     * is unknown, not empty              */
    WCHAR Text[XHCI_TEXT_WCHARS];   /* DeviceTextDescription (33.6,
                                     * HcdDeviceReadText), NUL-terminated;
                                     * empty for "USB Device". Fixed at
                                     * creation, kept by a revived PDO   */
    ULONG RootPort;                 /* its device's Port and Route, fixed */
    ULONG Route;                    /* at creation (GET_TOPOLOGY_ADDRESS) */
    ULONG Speed;
    ULONG SpeedClass;               /* XHCI_SPEED_*, decoded at creation:
                                     * the raw Speed is a PSIV whose
                                     * meaning the port's protocol decides,
                                     * and the PortMap a restart rewrites
                                     * is not read at dispatch            */
    UCHAR DeviceDesc[18];
    PUCHAR Config;
    ULONG ConfigLength;
    /* A function PDO of a split device (26-A.7; design record 13 section
     * 10.9): Config is then the function's filtered configuration
     * descriptor, not the device's, and only the pipes of InterfaceMask's
     * interfaces are its own. Fixed at creation. */
    ULONG Function;
    ULONG InterfaceMask;            /* bit n: bInterfaceNumber n           */
    XHCI_FUNC Func;
    /* The storage transport the bus chose for this PDO's interface
     * (31-A.3; xhci_xport.h), fixed at creation so every id query answers
     * alike. Transport XHCI_XPORT_NONE: section 10.7's ids unchanged. */
    XHCI_XPORT Xport;
    ULONG XportInputs;              /* the XHCI_XPORT_F_* it was decided
                                       under, copied with Xport          */
    /* Every PDO of one device: the serial a port waits on and a cycle
     * names (Group, the first PDO's Serial; a lone device PDO's own), and
     * the chain HcdDevicePdoGone walks when the device leaves (Sibling,
     * written before the PDOs are listed, read only by the thread). */
    ULONG Group;
    struct _HCD_DEVICE_PDO *Sibling;
    /* What Windows XP onward asks (task 28-A.1, hcd_urb.c). IdleIrp: the
     * one IOCTL_INTERNAL_USB_SUBMIT_IDLE_NOTIFICATION held, under the
     * cancel spin lock, until its client cancels it or the PDO stops;
     * IdlePending counts it from acceptance until its completion has
     * returned, and a stop or removal waits for 0. BusifSlot: the
     * USB_BUS_INTERFACE_USBDI context this PDO's clients were given, in
     * hcd_urb.c's static table, which outlives the PDO. PciBus and
     * PciAddress: the controller's location for GET_TOPOLOGY_ADDRESS, read
     * once at PASSIVE_LEVEL (PciRead set after both). */
    PIRP IdleIrp;
    volatile LONG IdlePending;
    PVOID BusifSlot;
    /* What the capability request 0x49104B answers for STATIC_STREAMS
     * (task 43.29; xhci_usbdx.h, XhciUsbdxMaxStreams): the most streams the
     * bus grants an endpoint on this controller, 0 when it does not
     * stream; latched at creation on the thread, so the dispatch reads no
     * register. */
    ULONG UsbdxStreams;
    /* Task 49.45 (design record 13 section 6.13.11; xhci_usbdx.h): the
     * notes of what the client asked, bounded per PDO and zeroed at its
     * IRP_MN_REMOVE_DEVICE. The two tables hold the QUERY_INTERFACE GUIDs
     * (Data1) and the refused internal IOCTL codes already noted, a slot
     * claimed by the interlocked count; the four counts claim the usbdx
     * notes and, at level 3, the per-URB lines of a UAS PDO. OwnClient: a
     * request of the bus's private interface (rdcu_streams.h,
     * rdcu_xfer.h) arrived, so the client is this package's own UAS
     * driver and the per-URB lines are not written. */
    ULONG NoteQi[XHCI_USBDX_NOTE_QI_SLOTS];
    volatile LONG NoteQiUsed;
    ULONG NoteIoctl[XHCI_USBDX_NOTE_IOCTL_SLOTS];
    volatile LONG NoteIoctlUsed;
    volatile LONG NoteV1;
    volatile LONG NoteCap;
    volatile LONG NoteStreams;
    volatile LONG NoteUrbs;
    volatile LONG OwnClient;
    /* Task 50.25 (design record 13 section 6.13.12): GUID_USBD_INTERFACE_V1
     * was answered at version 0x602 on this PDO since its last
     * IRP_MN_REMOVE_DEVICE, so its client runs Windows 8's client contract
     * and a short bulk or interrupt IN completes as a success
     * (XhciUsbdxShortOk). Set by HcdUrbQueryUsbdx, cleared with the notes
     * (hcdPdoNotesReset); interlocked. */
    volatile LONG Usbdx602;
    /* Design record 0011, section 9, item 1: what IOCTL_RDCU_STREAMS_EXT's
     * DECLARE recorded, by the endpoint's DCI: the endpoint pipe and the
     * device record it was made on, and the client's half of Flags
     * (RdcuSextKeep). Written at dispatch, taken by the open of the
     * endpoint's streams (HcdStreamsDeclTake, which uses an entry only
     * while its pipe is still the open one at that DCI of the PDO's
     * device), dropped by the thread after each select this PDO serves
     * (HcdStreamsDeclDrop: a SELECT_CONFIGURATION served, all; a
     * SELECT_INTERFACE served, its interface's, StreamDeclIface; a refused
     * one, those whose pipe it closed), all under the controller lock,
     * and cleared with the notes at IRP_MN_REMOVE_DEVICE
     * (hcdPdoNotesReset). */
    struct _HCD_PIPE *StreamDeclPipe[32];
    PHCD_USB_DEVICE StreamDeclDev[32];
    ULONG StreamDeclIface[32];
    ULONG StreamDeclFlags[32];
    ULONG PciBus;
    ULONG PciAddress;
    volatile ULONG PciRead;
    /* GUID_DEVINTERFACE_USB_DEVICE (task 36.17; hcd_door.c,
     * HcdDoorDeviceStart): the link IoRegisterDeviceInterface gave at the
     * first start, and whether it is enabled. Written on the PnP paths and
     * at the deletion only, all PASSIVE_LEVEL. */
    UNICODE_STRING UsbInterface;
    ULONG UsbInterfaceOn;
    /* GUID_USB_WMI_DEVICE_PERF_INFO (design record 0014, section 2.5;
     * hcd_door.c, HcdDoorDeviceStart): registered with WMI on Vista and
     * later, beside the device interface and on the same PDOs. Written on
     * the PnP paths and at the deletion only, all PASSIVE_LEVEL. */
    ULONG WmiOn;
    /* Where it is presented (task 33.4; design record 13 section 10.11):
     * the Serial of the hub PDO whose FDO's BusRelations carry it, 0 for
     * the root hub's - the nearest hub above it that has a PDO
     * (XhciHubPresentedParent). Fixed at creation. */
    ULONG ParentSerial;
    /* A hub's own PDO (task 33.4): bound to this driver as a hub FDO, which
     * the bus still serves. What the hub FDO's door answers is copied here
     * at creation, so it never reads the thread's hub object: the hub
     * object's index (its ports' locations), its descriptor, whether it is
     * bus-powered, its multi-TT capability and state, and whether it is a
     * USB 3 hub's SuperSpeed half. HubLinked: the hub FDO's door name
     * exists (\DosDevices\RDCUHUB<Serial>), under PdoListLock. */
    ULONG Hub;
    ULONG HubUsb3;
    ULONG HubIndex;
    XHCI_HUB_DESC HubDesc;
    ULONG HubBusPowered;
    ULONG HubMttCapable;
    ULONG HubMttOn;
    ULONG HubLinked;
    /* Selective suspend's slot (design record 14 section 4.1), under the
     * controller lock: the one pended D-IRP, the D-state asked and the one
     * the bus acts on (XHCI_SUSP_D*, PowerDeviceD0..D3), the epoch a
     * pended Dx was accepted in, admission closed, the change count, the
     * hold after a claimed wake, and the WAIT_WAKE held with its stamp.
     * PowerPending counts a D-IRP or WAIT_WAKE from acceptance until its
     * completion returns. Dispatch fills them (36.31); the thread reads
     * and settles them (hcd_susp.c). */
    PIRP PwrIrp;
    ULONG PwrWanted;
    ULONG PwrState;
    ULONG PwrDxEpoch;
    ULONG PwrClosed;
    ULONG PwrSeq;
    ULONG WokeHold;
    PIRP WaitWakeIrp;
    ULONG WakeStamp;
    volatile LONG PowerPending;
    ULONG PwrSwitch;                /* the controller's switch at the PDO's
                                     * creation or last START: what a
                                     * released controller's PDO answers by */
    volatile LONG PwrReport;        /* a test-and-set flag ordering the
                                     * PDO's power reports
                                     * (PoSetPowerState) with its D-IRP
                                     * admission (hcd_susp.c); PASSIVE  */
#if defined(XHCI_FLAVOUR_QEMU)
    /* Record 15 section 7.2.12, leg T3 (qemu only): whether
     * XhciQemuSuspHoldDx's first skip of a pended Dx was noted. The
     * claiming path travels in the IRP (hcd_susp.c, HCD_SUSP_QEMU_MARK). */
    ULONG QemuHoldNoted;
#endif
    /* The idle notification (design record 14 sections 4.4 and 6; task
     * 36.32, hcd_susp.c), under the controller lock: stage A's held IRP
     * (today's stays IdleIrp, above) and its state (XHCI_SUSP_IDLE_*), the
     * callback and its context copied at submission, the batch the PDO is
     * in (0: none), its callback-queue entry with the batch and epoch it
     * was queued in, whether that entry is on the queue and whether it is
     * owned at all (queued, or claimed by the callback thread), and the
     * strongest settlement trigger (XHCI_SUSP_SET_*) that reached the IRP
     * while its callback ran. PwrStarted: started and not torn down since
     * (6.2's "started"). IdleRunning: a callback of the PDO's has not
     * returned; IdleQuarantined: its rundown could not finish, so the
     * object is kept (4.4's quarantine); both read without the lock by
     * the rundown. IdlePending (above) counts this IRP and its entry. */
    PIRP IdleSlot;
    ULONG IdleState;
    PVOID IdleCb;
    PVOID IdleCbContext;
    ULONG IdleBatchCur;
    LIST_ENTRY IdleEntry;
    ULONG IdleQueued;
    ULONG IdleEntryOwned;
    ULONG IdleEntryBatch;
    ULONG IdleEntryEpoch;
    ULONG IdleOwed;
    ULONG PwrStarted;
    volatile ULONG IdleRunning;
    volatile ULONG IdleQuarantined;
    volatile ULONG IdlePinned;      /* its callback was abandoned by a stop
                                     * without the DMA-halt proof         */
    /* A composite device's own PDO (task 36.43; design record 13 section
     * 10.12): the parent of its function PDOs, the group's first PDO, under
     * USB\RDCUXHCI_COMPOSITE, bound to this driver as a composite FDO. Fixed at
     * creation. Presentation only: it carries no pipe and takes no URB. */
    ULONG Composite;
    /* Stage B (design record 14 sections 8.4 and 8.5, 36.38), the thread's
     * alone: FwArmed, its wake functions (bit n: first interface n) the
     * device took SetFeature(FUNCTION_SUSPEND) options 03h for and has not
     * taken options 0 for since; ArmNow, the decision's per-PDO arm intent,
     * copied in the decision's hold for the ARM step. Both cleared at the
     * unlink (HcdSuspUnlinkLocked) and in hcdDormantKeep; never by a STOP,
     * REMOVE or START of a PDO whose device stays linked. */
    ULONG FwArmed;
    ULONG ArmNow;
    /* The Windows 98 SE and ME silent install (task 38.2; design record 13
     * section 6.11.4): 0 or 1, written once by hcdSilentDecide before the
     * PDO is listed, from its final Config, kind and transport and the
     * controller's gate and table; IRP_MN_QUERY_CAPABILITIES copies it. */
    ULONG SilentInstall;
    /* A composite parent's record (task 38.12; design record 13 section
     * 10.14.2): the configuration descriptor its own composite FDO's
     * SELECT_CONFIGURATION carried, or NULL. Swapped under the
     * controller's PdoListLock by the parent's dispatch and its FDO
     * (HcdCompositeForget); read by the thread through a reference taken
     * under the same lock (HcdCompRecordRef). The PDO's deletion drops its
     * reference. */
    struct _HCD_COMP_RECORD *CompRecord;
    /* Design record 0058, section 3, step 4 (a): the children the PnP
     * manager's own BusRelations request carried past this PDO (usbstor's
     * logical units), each referenced, and the image-wide generation they
     * were kept under; NULL and 0 when none. Published and dropped under
     * hcdSerialLock, then the controller's PdoListLock (rdcu_hcd_pdo.c);
     * the pointers are compared, never followed. */
    PDEVICE_OBJECT *UstorList;
    ULONG UstorCount;
    ULONG UstorGeneration;
} HCD_DEVICE_PDO, *PHCD_DEVICE_PDO;

/* A composite record (task 38.12): reference-counted, so a function select
 * on the thread keeps the bytes it reads while the parent's dispatch
 * replaces or forgets the record. Freed at the last reference, at <=
 * DISPATCH_LEVEL. */
typedef struct _HCD_COMP_RECORD {
    volatile LONG Refs;
    ULONG Length;
    UCHAR Bytes[1];
} HCD_COMP_RECORD, *PHCD_COMP_RECORD;

/* A PDO other PDOs are presented under (ParentSerial): a hub's (task 33.4)
 * or a composite device's (task 36.43). */
#define HcdPdoIsParent(pdo) ((pdo)->Hub || (pdo)->Composite)

/* Whether a PDO may use a pipe of its device: a device PDO any, a function
 * PDO the shared EP0 and its own interfaces' (design record 13 section
 * 10.9). Controller lock held, as for any read of a pipe. */
#define HcdPdoOwnsPipe(pdo, dev, pipe)                                       \
    (!(pdo)->Function || (pipe) == &(dev)->Ep0Pipe ||                        \
     ((pipe)->Interface < 32UL &&                                            \
      ((pdo)->InterfaceMask & (1UL << (pipe)->Interface)) != 0))

/* A hub the bus serves, HCD_HUB (hcd_hub.c; design record 13 sections 5.2
 * and 10.3), is the core's record, in its state with the controller's
 * array of them (rdc-usb-core's xhci_core.h, its record 0050's pair 1). */


/* URB functions counted one by one (hcd_urb.c); the Windows 2000 DDK's
 * highest is 0x002A (usbdi.h), and anything at or above this is counted as
 * unknown. */
#define HCD_URB_FUNCTIONS 0x40UL

/*
 * Windows 8's stream URBs (task 43.29, design record 13 section 6.13.2):
 * URB_FUNCTION_OPEN_STATIC_STREAMS with its _URB_OPEN_STATIC_STREAMS and
 * USBD_STREAM_INFORMATION, and URB_FUNCTION_CLOSE_STATIC_STREAMS, which
 * carries a _URB_PIPE_REQUEST. Declared here because neither DDK this tree
 * builds with has them (Microsoft's "_URB_OPEN_STATIC_STREAMS" and
 * "_USBD_STREAM_INFORMATION" pages give the members); the sizes are
 * asserted in hcd_urb.c.
 */
#define HCD_URB_OPEN_STATIC_STREAMS     0x0035
#define HCD_URB_CLOSE_STATIC_STREAMS    0x0036

typedef struct _HCD_STREAM_INFO {
    PVOID PipeHandle;
    ULONG StreamID;
    ULONG MaximumTransferSize;
    ULONG PipeFlags;
} HCD_STREAM_INFO, *PHCD_STREAM_INFO;

typedef struct _HCD_URB_OPEN_STREAMS {
    /* _URB_HEADER, spelled out so this header needs no usbdi.h. */
    USHORT Length;
    USHORT Function;
    LONG Status;
    PVOID UsbdDeviceHandle;
    ULONG UsbdFlags;
    PVOID PipeHandle;
    ULONG NumberOfStreams;
    USHORT StreamInfoVersion;
    USHORT StreamInfoSize;
    PHCD_STREAM_INFO Streams;
} HCD_URB_OPEN_STREAMS, *PHCD_URB_OPEN_STREAMS;



/* ExSetTimerResolution, called only through a pointer: the 32-bit image
 * may not import it (it loads on Windows 98), and the 64-bit image asks
 * MmGetSystemRoutineAddress (design record 15 section 7.2.3). The Windows
 * 2000 DDK's declaration. */
typedef ULONG (NTAPI *HCD_SET_TIMER_RESOLUTION)(ULONG DesiredTime,
                                                BOOLEAN SetResolution);

/*
 * The timer thread's whole world (design record 15 section 7.2.5): one per
 * controller, in its extension, which outlives every stop. Initialised once
 * (HcdTmrInitObjects) and reset at each start under the controller lock,
 * before the poller opens. Under the controller lock: Live, WorkerStop,
 * WantUs and the actual-call counters. Controller policy and its
 * generation are read through RdcuXhciTickRead. The thread's own:
 * State, HeldGen, Looked, Calls, HeldSince. The start's, before the thread
 * runs: Switch, Desired, Routine, Lookable, DelayMs and the thread's object
 * or kept handle, which the stop's join reads after the thread has left.
 */
typedef struct _HCD_TMR {
    KEVENT Event;                   /* synchronization: an input changed  */
    PVOID ThreadObject;             /* referenced at the creation         */
    HANDLE ThreadHandle;            /* kept when the reference failed     */
    ULONG Created;                  /* a thread to join                   */
    HCD_SET_TIMER_RESOLUTION Routine;
    ULONG Lookable;                 /* 32-bit NT 5: the thread's own look */
    ULONG Looked;                   /* that look made in this start       */
    ULONG Switch;                   /* XhciPollFineTimer in effect        */
    ULONG Desired;                  /* XhciPollActiveMs x 10000           */
    ULONG DelayMs;                  /* XhciQemuTmrDelayMs, qemu only      */
    ULONG StartSerial;              /* call-trace start serial            */
    volatile ULONG Live;            /* a thread was created this start    */
    ULONG WorkerStop;              /* worker termination requested       */
    ULONG WantUs;                   /* publication mirror, no reader yet;
                                     * worker reads RdcuXhciTickRead      */
    ULONG State;                    /* XHCI_POLL_TMR_RELEASED or _HELD    */
    ULONG HeldGen;
    ULONG Calls;                    /* the calls made in this start       */
    LARGE_INTEGER HeldSince;
} HCD_TMR, *PHCD_TMR;

/* HCD_DEV_FROZEN, a failed device held from further work, is
 * rdc-usb-core's (xhci_rec.h), with the device record. */

/* The routes' bits of the left wait, HCD_LEAVE_*, are rdc-usb-core's
 * (its xhci_enumctl.h, record 0050, pair 4). */

/* One pipe a port reset's Begin noted (design record 0060, section 17.3):
 * its endpoint descriptor's offset in RdcuDevInfo's Config, its record
 * (HCD_PIPE *, the client's handle) and its contract handle (RDCU_PIPE *),
 * which Restore's open must give again, and the handle that open gave
 * (kept for the trace of a restore that failed on it). */
typedef struct _HCD_RESET_NOTE {
    ULONG Offset;
    PVOID Record;
    PVOID Handle;
    PVOID Opened;
} HCD_RESET_NOTE, *PHCD_RESET_NOTE;

/* What section 17 keeps of a device by its slot, the thread's alone (the
 * slow queue's service and the port reset's upcalls it runs): OpenOffset,
 * each DCI's endpoint descriptor offset in RdcuDevInfo's Config at this
 * driver's last RdcuPipeOpen of it (0: none), read back by a port reset's
 * Begin; and the reset's notes from Begin to End, ResetOpened of them
 * opened again by Restore. */
typedef struct _HCD_CFG_SLOT {
    ULONG OpenOffset[32];
    ULONG ResetNotes;
    ULONG ResetOpened;
    HCD_RESET_NOTE ResetNote[32];
} HCD_CFG_SLOT, *PHCD_CFG_SLOT;

/* Configuration request marshaling scratch, used only by the single
 * work pass while the device gate is closed. */
typedef struct _HCD_CFG_WORK {
    RDCU_XHCI_CFG_OP Op;
    PIRP Irp;
    RDCU_CFGP_SELECT Config;
    RDCU_CFGP_IFSEL Iface;
    XHCI_CFG_SELECT Direct;
    XHCI_CFG_ENTRY First;
    ULONG Offsets[RDCU_XHCI_CFG_ANSWERS];
    ULONG OldOffsets[32];
    PUCHAR Pairs;
    ULONG Endpoint;
    ULONG Walked;
} HCD_CFG_WORK, *PHCD_CFG_WORK;

typedef struct _HCD_SUSP_TAKEN {
    ULONG Count;
    struct _HCD_DEVICE_PDO *Pdo[3 * RDCU_XHCI_SUSP_MAX_FUNCS];
    PIRP Irp[3 * RDCU_XHCI_SUSP_MAX_FUNCS];
    ULONG Kind[3 * RDCU_XHCI_SUSP_MAX_FUNCS];
} HCD_SUSP_TAKEN, *PHCD_SUSP_TAKEN;

#define HCD_SUSP_ITAKE_MAX      (2 * RDCU_XHCI_SUSP_MAX_FUNCS + 4)

typedef struct _HCD_SUSP_ITAKEN {
    ULONG Count;
    struct _HCD_DEVICE_PDO *Pdo[HCD_SUSP_ITAKE_MAX];
    PIRP Irp[HCD_SUSP_ITAKE_MAX];
    NTSTATUS Status[HCD_SUSP_ITAKE_MAX];
} HCD_SUSP_ITAKEN, *PHCD_SUSP_ITAKEN;

typedef struct _HCD_SUSP_BATCH {
    HCD_SUSP_TAKEN Taken;
    HCD_SUSP_ITAKEN Idle;
} HCD_SUSP_BATCH;

typedef struct _HCD_BME_HOP {
    ULONG Bdf;
    UCHAR Header[0x1B];
} HCD_BME_HOP;

/* What the registry gave for the moderation interval, for the report and the
 * counters: the core holds HCD_IMOD_ABSENT as a value read where it gave
 * none (issue 0125). hc is a controller. IRQL: any. */
#define HCD_IMOD_STATUS(hc) \
    ((hc)->ImodAbsent ? (ULONG)MP_STATUS_FAILURE : (hc)->Core->Hc.ImodStatus)
#define HCD_IMOD_REQUESTED(hc) \
    ((hc)->ImodAbsent ? 0UL : (hc)->Core->Hc.ImodRequested)

typedef struct _HCD_CONTROLLER {
    HCD_COMMON Common;
    PDEVICE_OBJECT Pdo;
    PDEVICE_OBJECT LowerDevice;
    /* The core's own state for this controller, allocated apart by the
     * core (rdc-usb-core's xhci_core.h): AddDevice to the removal. */
    struct _XHCI_CORE *Core;
    /* Design record 0060, step W3: the controller's handle of the contract
     * (RdcuCtlCreate at AddDevice, RdcuCtlDestroy at the removal), whose
     * core state Core is (RdcuXhciCore); the cancel word (RDCU_CANCEL_*,
     * set by RdcuSvcWaitCancel, cleared at the release) as two flags that
     * only advance, CancelStop and CancelGone, and its two events, set
     * under DeferLock, or for a word set above DISPATCH_LEVEL by IsrDpc
     * (CancelOwed, through the DPC's own admission): CancelEvent at either
     * value, which ends the contract's waits, GoneEvent at "gone" alone,
     * which ends the stop's and the release's own sleeps (StopWaits); the
     * deferred gate's words under DeferLock (question 1408): DeferRunning
     * while a DPC drains and does its post-drain work, DeferOwed the work
     * asked meanwhile;
     * DeferLock is also the contract events' lock (rdcu_hcd_svc.c), and
     * the innermost of this driver's locks. */
    struct RdcuCtl *Ctl;
    volatile ULONG CancelStop;
    volatile ULONG CancelGone;
    KEVENT CancelEvent;
    KEVENT GoneEvent;
    volatile LONG CancelOwed;
    volatile ULONG StopWaits;   /* inside the contract's stop and release:
                                 * their waits end for "gone" alone */
    KSPIN_LOCK DeferLock;
    ULONG DeferRunning;
    ULONG DeferOwed;
    /* Design record 0060, step W3 (question 1585): the hand-back to the
     * firmware owed at this release (a start that failed after the
     * contract's start), the BAR kept mapped for it until
     * RdcuCtlBiosReturn returns; and the last outcome. */
    ULONG HandBackOwed;
    ULONG HandBackOutcome;
    /* Design record 0261: the start-failure record's step of this
     * start (RDCU_SFR_STEP_*, src/include/rdcu_sfr.h) and its two codes,
     * set where the start fails; the failed starts in a row this
     * device object has had; and, on Windows 98 SE and ME, whether the last start
     * failed, which keeps the door's names for the log alone (section
     * 3). Written by the PnP start's thread alone; StartFailed read by
     * the door's dispatch. */
    ULONG SfrStep;
    ULONG SfrDetail;
    ULONG SfrDetail2;
    ULONG SfrAttempts;
    volatile ULONG StartFailed;

    /* IRPs inside the driver on this object, the remove handler's wait. The
     * IO_REMOVE_LOCK family is absent on Windows 98 SE (the allowlist's
     * [deny]), so this is the count it recommends instead. Starts at 1 and
     * the remove handler drops that bias. */
    LONG OutstandingIo;
    KEVENT RemoveEvent;

    /* Resources (hcd_ctl.c). */
    ULONG HaveMemory;
    ULONG HaveInterrupt;
    PHYSICAL_ADDRESS BarRaw;
    PHYSICAL_ADDRESS BarTranslated;
    ULONG BarLength;
    PVOID BarVa;
    ULONG IntVector;
    KIRQL IntIrql;
    KAFFINITY IntAffinity;
    KINTERRUPT_MODE IntMode;
    BOOLEAN IntShared;
    UCHAR IntShare;             /* the descriptor's ShareDisposition (mode 4) */
    /* The raw list's interrupt resource and the delivery it gives, kept
     * for the routing quirk (task 36.3), which names the IRQ from the raw
     * resource and never from the translated vector. */
    XHCI_PIRQ_IRQ IntRaw;
    ULONG IntDelivery;
    PKINTERRUPT Interrupt;
    KDPC IsrDpc;
    volatile LONG InterruptOwed; /* A claimed interrupt requested the drain. */
    volatile LONG DpcsInFlight;
    volatile ULONG DpcClosed;
    /* A work wake asked above DISPATCH_LEVEL (RdcuSvcWakeWork,
     * HcdThreadWakeRaised), owed by IsrDpc, which sets the work event. */
    volatile LONG WakeOwed;
    ULONG ControllerStarted;
    /* The status a refusal of this host's own at a start's step point
     * (RdcuSvcCtlStep, rdc-usb-core record 0039) gives the PnP manager,
     * the start's own status otherwise; written by the step, read by the
     * start that called the core. */
    NTSTATUS CtlStepStatus;
    /* The kept transfers (rdc-usb-core records 0038 and 0039): KeptTold
     * the notices of this start, KeptDones the starts whose end was told.
     * Whether a start's release ends the kept queue is the core's word
     * (its CtlAdmitted). */
    ULONG KeptTold;
    ULONG KeptDones;
    /* The kept notices against the completion passes are the adapter's
     * since design record 0060, step W4 (rdc-usb-core's xhci_adapt.c, its
     * completion gate and its record 0067's passes). */
    ULONG ResumeFailures;
    ULONG PowerRequestFailures;
    DEVICE_POWER_STATE PowerDirectWant;
    ULONG SuspendedInD0;
    ULONG RestoreBme;            /* this start granted core ownership of BME */
    const char *BmeNote;
    ULONG BmeNoteValue;
    ULONG BmeFence;
    ULONG BmeFenceValid;
    ULONG BmeSet[8];
    ULONG BmeSetCount;
    ULONG BmeFailed;
    ULONG BmeBlocked;           /* unrepairable bridge: BDF and Command */
    HCD_BME_HOP BmeRoute[16];
    ULONG BmeHopCount;
    NTSTATUS LineConnectStatus;  /* the failure that made automatic delivery poll */
    KEVENT PowerGate;
    /* 50.32 (eject wait), design record 13 section 8.8.1: the power gate's
     * releases, counted by HcdPowerGateLeave before it sets the event (the
     * holder alone writes it; read without a lock by the door). Set to 0
     * once with the gate; it wraps. */
    ULONG PowerGateLeaves;
    ULONG WakesWithoutPower;
    /* The system IRP's deferral, and the device IRP's D0 apart from it:
     * the power manager lets one of each be in flight (hcd_power.c). */
    HCD_WORK_ITEM PowerWork;
    PIRP PowerWorkIrp;
    ULONG PowerWorkKind;
    HCD_WORK_ITEM PowerWorkD0;
    PIRP PowerWorkD0Irp;
    PIRP PendingSystemIrp;
    /* Design record 0060, section 18 (questions 1750 to 1752), on VMM: the
     * shutdown's thread, parked from the start (ShutThreadMade) on
     * ShutWake; ShutState (HCD_SHUT_STATE_*, rdcu_hcd_power.c) under
     * ShutLock says whether it is parked, reserved by the shutdown's rule,
     * given ShutIrp to finish by ShutKind, or told to leave, and
     * ShutJoinAsked, a join that found it reserved;
     * ShutThreadExited its last contact with the image, which the stop and
     * the removal join (HcdPowerShutJoin). ShutSystemMs: RdcuSvcClockMs when the shutdown's
     * system IRP reached this driver, ShutSystemSeen 1 from then; the
     * hand-back is begun only within RDCU_S5HB_LATE_MS of it
     * (HandBackBySet, read by hcdRelease). ShutQuiet: set before the
     * shutdown's stop, cleared by the next start; while set,
     * hcdInvalidateFor (rdcu_hcd_pdo.c) asks Plug and Play nothing and
     * counts what it held in ShutQuietHeld. */
    PIRP ShutIrp;
    ULONG ShutKind;
    KSPIN_LOCK ShutLock;
    ULONG ShutState;
    ULONG ShutJoinAsked;
    KEVENT ShutWake;
    KEVENT ShutThreadExited;
    ULONG ShutThreadMade;
    ULONG ShutSystemMs;
    ULONG ShutSystemSeen;
    ULONG HandBackBySet;
    volatile ULONG ShutQuiet;
    volatile LONG ShutQuietHeld;
#if defined(XHCI_FLAVOUR_QEMU)
    /* Record 15 section 8.1 (task 45.27, qemu only): power work items
     * deferred and whose work routine has not begun (interlocked). */
    LONG QemuPowerDeferred;
#endif

    /* The DMA adapter and the common buffer (hcd_dma.c). */
    PDMA_ADAPTER Dma;
    ULONG MapRegisters;
    ULONG MapGrantRaw;              /* IoGetDmaAdapter's grant, before any
                                     * qemu constraint (36.24's gate)     */
    PVOID CommonVa;
    PHYSICAL_ADDRESS CommonPa;
    ULONG CommonBytes;
    ULONG CommonBuffersKept;
    /* The core's notice that it could not prove the controller stopped
     * mastering (RdcuSvcDmaKeep, rdc-usb-core record 0034, step 5): every
     * block of this start kept, with the adapter, for the rest of the run.
     * Set at any IRQL, cleared by HcdDmaOpen, read by its frees. */
    volatile ULONG DmaKept;
    /* The register of the contract's DMA blocks this controller gave
     * (RdcuSvcDmaAlloc, rdcu_hcd_csvc.c; rdc-usb-core's record 0058, step
     * 5), each with its common buffer's device address for the free; set
     * up by HcdDmaInitObjects, emptied by HcdDmaAdapterClose (HcdDmaBlocksRelease).
     * Under DmaBlocksLock. */
    struct _HCD_DMA_BLOCK *DmaBlocks;
    KSPIN_LOCK DmaBlocksLock;
    /* Task 47.30 (design record 13 section 11.10, Part A): the larger event
     * ring's block, as allocated (freed by these), and the window in it the
     * ring uses, NULL and 0 when the start runs the in-block ring; set by
     * HcdDmaOpen, cleared by HcdDmaAdapterClose, read by HcdSvcEventRing. EvtWanted
     * is the value as the start read it (1 the larger ring, 0 the
     * in-block one) and EvtRoute how the start reached its ring
     * (HCD_EVT_ROUTE_*). Task 49.35 (record 13 section 11.10.1): EvtWanted
     * is XhciEventRingPick's answer, EvtPick the answer itself
     * (XHCI_EVT_PICK_*), EvtValueRead how XhciEventRingTrbs read
     * (XHCI_EVT_READ_*) and EvtHciVersion the HCIVERSION it was given
     * (0xFFFF unread). Outside the extension a start zeroes; not
     * serialized. */
    PVOID EvtBlockVa;
    PHYSICAL_ADDRESS EvtBlockPa;
    ULONG EvtBlockBytes;
    PVOID EvtRingVa;
    ULONG EvtRingPa;
    ULONG EvtWanted;
    ULONG EvtValueRaw;
    ULONG EvtRoute;
    ULONG EvtPick;
    ULONG EvtHciVersion;
    ULONG EvtValueRead;         /* XHCI_EVT_READ_*                 */

    /* The service layer (hcd_svc.c). */
    ULONG ConfigLastStatus;
    ULONG ConfigLastInformation;
    KSPIN_LOCK TimerLock;
    /* The one delivery of the core's logical timers (rdc-usb-core record
     * 0034, steps 1 and 3): the kernel timer RdcuSvcDeferAt arms, its DPC,
     * and the bookkeeping every host keeps (XHCI_DEFER, under TimerLock;
     * its count of armed, queued and running deliveries is what the drain
     * waits on, with TimersIdle). The frame sampler, the tolerance clock and
     * staging's two timers are the core's logical timers since its step 3,
     * served by this delivery. TimerTableLock is the core's table lock
     * (HcdTimerLock), innermost. */
    KTIMER DeferTimer;
    KDPC DeferDpc;
    XHCI_DEFER Defer;
    ULONG TimersClosed;
    KSPIN_LOCK TimerTableLock;
    KEVENT TimersIdle;

    /* The controller thread (hcd_ctl.c). */
    PVOID ThreadObject;
    PDEVICE_OBJECT RootHubPdo;
    KSPIN_LOCK PdoListLock;
    /* The firmware tables request (hcd_acpi.c, task 46.21; design record
     * 13 section 8.13): the set held (an HCD_ACPI_SET, NULL for none) and
     * the counts below under AcpiLock alone; AcpiGate lets one request at a
     * time read; AcpiTablesOn is XhciAcpiTables as the start read it. */
    KSPIN_LOCK AcpiLock;
    KEVENT AcpiGate;
    PVOID AcpiSet;
    ULONG AcpiGen;
    ULONG AcpiEpoch;
    ULONG AcpiClosed;       /* stopped: no request admitted until a start */
    ULONG AcpiTablesOn;
    PHCD_DEVICE_PDO DevicePdos;     /* listed: present, in the relations */
    PHCD_DEVICE_PDO GonePdos;       /* unlisted, awaiting their deletion */
    PHCD_DEVICE_PDO RemovedPdos;    /* removed by PnP, deleted at the next
                                     * BusRelations answer (hcd_pdo.c)    */
    /* Design record 0060, step W5 (section 6.1; question 1562): each
     * presented device's first PDO, for a split device its composite
     * parent with the functions on its Sibling chain, by the device's
     * record: DevPdoObj[i] is the PDO of the record DevPdoKey[i], an
     * entry with a NULL key free. This driver's word beside the device's
     * handle, which the record's host part held as Pdo before the adapter
     * laid that part out (HcdDevicePdoOf). Keyed by the record, not by its
     * slot: a resume's keep takes a kept device's slot and gives it
     * another, with no presentation between. One entry a record the core
     * holds, and it holds no more than the controller's slots. Written by
     * the thread alone, at the presentation and the dormant revival (set),
     * at the absence, the dormant keep and the PDO list's release
     * (cleared), each under PdoListLock; read by the thread, or under
     * PdoListLock, or where a reader of the record's Pdo read it before;
     * volatile, so the stores keep the order a reader without the lock
     * relies on (HcdDevicePdoOf). */
    struct _HCD_USB_DEVICE *volatile DevPdoKey[XHCI_MAX_SLOTS + 1];
    PDEVICE_OBJECT volatile DevPdoObj[XHCI_MAX_SLOTS + 1];
    ULONG ThreadReferenceFailures;
    KEVENT ThreadExited;
    KEVENT WorkEvent;

    /* The hubs' records (Hubs) and the enumeration's DMA scratch
     * (ScratchVa, ScratchPa) are the core's (rdc-usb-core's xhci_core.h,
     * its record 0050's pair 1); this host gives the scratch at each start
     * (hcd_dma.c). */

    /* The function-driver contract (hcd_urb.c): what arrived, counted. */
    ULONG UrbCount[HCD_URB_FUNCTIONS];
    ULONG UrbUnknown;
    ULONG IoctlUnknown;
    /* IOCTL_RDCU_STREAMS_EXT (design record 0011, section 9, item 6): the
     * requests answered success, by operation (index RDCU_STREAMS_OP_*,
     * 1 to 3; 0 unused), and those refused; interlocked. */
    ULONG StreamsExtServed[4];
    ULONG StreamsExtRefused;
    /* Windows 8's client contract (task 43.29, design record 13 section
     * 6.13.7): the streams count each new PDO latches (written by the
     * thread at hcdXportFlags). The stream URBs served and refused are
     * counted in Counters since task 49.45 (UsbdxStreamOpens and the two
     * beside it), so the USB Tree's report prints them. */
    ULONG UsbdxMaxStreams;

    /* DoneList (controller lock) holds the records the event DPC retired,
     * completed by the deferred work after the lock's release (hcd_io.c).
     *
     * Task 48.33 (design record 13 section 11.11; hcd_stage.c): staging.
     * StageLock is taken inside the controller lock, never the reverse, and
     * no copy runs under either. StageQueue holds the TDs waiting for
     * staging in arrival order, StageCopyQueue the IN copy-outs that could
     * not map. The shared pool's slabs (StageSlabCount of them, allocated
     * at the start), the control slab, the window MDLs. StageClosed: no
     * admission (set by an unproven stop and at every stop's drain).
     * The core's serialized deferred entry serves the pending staging
     * pass, retry timer and hold poll while the stop joins their work. */
    KSPIN_LOCK StageLock;
    PMDL StageWin[HCD_STAGE_WINDOWS];
    ULONG StageWinBusy[HCD_STAGE_WINDOWS];
    /* Each busy window's mapped address, for its give-back
     * (RdcuSvcXbufUnmap; rdc-usb-core's record 0047, slice 4). */
    PVOID StageWinVa[HCD_STAGE_WINDOWS];
    RDCU_XHCI_STAGE_OPTIONS StageOptions;
    ULONG StageEnabled;             /* effective mode for this I/O lifetime */
    ULONG StageNt;
    ULONG WidePoolsAccounted;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG QemuMapProbe;
    ULONG StageDirectBuffer;
    ULONG StageDirectMdl;
    ULONG StageDirectLow;
    ULONG StageCopyDetached;
#endif
    PMDL *StageProbeMdl;
    PVOID *StageProbeVa;
    ULONG StageProbeMdls;
    volatile LONG StageProbeArmed;
#if defined(XHCI_FLAVOUR_QEMU)
    /* The DMA allocations this controller made, freed and kept, in number
     * and in pages (hcd_dma.c): made equals freed plus kept at the end of
     * HcdDmaAdapterClose. */
    ULONG QemuDmaMade;
    ULONG QemuDmaMadePages;
    ULONG QemuDmaFreed;
    ULONG QemuDmaFreedPages;
    ULONG QemuDmaKept;
    ULONG QemuDmaKeptPages;
#endif
    /* Task 48.33 (record 13 section 11.11.6, step 4): an unproven stop
     * released every child PDO's held requests (HcdIoParkReleaseAll), and
     * none is held again until the next start; read under the cancel spin
     * lock by HcdIoPark. */
    volatile LONG ParkClosed;
    /* The map pump (hcd_dma.c, design record 13 section 11.3; design
     * record 0060, section 6.2): the transfers (HCD_URB_XFER) whose piece
     * waits for map registers, one AllocateAdapterChannel outstanding at a
     * time, restarted from MapDpc; MapLock is innermost and is never held
     * across a DMA_OPERATIONS call. */
    KSPIN_LOCK MapLock;
    LIST_ENTRY MapQueue;
    ULONG MapBusy;
    ULONG MapInCall;
    ULONG MapGrantPump;             /* eligibility copied under MapLock */
    ULONG MapGrantState;             /* eligible grant or DPC continuation */
    ULONG_PTR MapProcessor;
    ULONG MapRefusals;
    /* Where the outstanding channel request is (HCD_MAP_PHASE_*, under
     * MapLock), and the quarantine of a request a fail-closed stop left
     * with the HAL (hcd_dma.c, HcdDmaMapDrain): sticky for the FDO's life,
     * so no start runs on it and its REMOVE keeps the device object. */
    ULONG MapPhase;
    ULONG MapQuarantined;
    ULONG MapsQuarantinedLate;      /* the HAL called a quarantined one  */
    KDPC MapDpc;
    KDPC MapDoneDpc;                /* the execution routine's release   */
    volatile LONG MapDpcsInFlight;
    ULONG MapsSynchronous;          /* execution routine ran inside the call */
    ULONG MapsDeferred;             /* ... or later                          */
    /* Stage 2 (task 36.24). WideSwitch is XhciWideMap as the start read it
     * (HCD_WIDE_MAP_DEFAULT when absent), noted; since design record 0060,
     * step W4 every transfer names its own pages, which the core makes
     * each chunk's list from, so no record is promoted (XhciXferWideWithdraw). */
    ULONG WideSwitch;
    /* Configuration marshaling scratch for the sole work pass. Used
     * only inside the device gate and cleared at each PREPARE. */
    HCD_CFG_WORK CfgWork;
    volatile LONG CancelsRunning;   /* cancel routines past the cancel lock */
    ULONG UrbsCompleted;
    ULONG UrbsGone;
    ULONG UrbsMdlShort;             /* length past the MDL: refused      */
    /* Design record 13 section 10.5.2 (task 47.10): departed PDOs started
     * on 98 SE and ME, the requests their ghosts answered from the copies,
     * and the transfers they held. Interlocked; not serialized. */
    ULONG PdoGhostStarts;
    ULONG PdoGhostAnswers;
    ULONG PdoGhostHeld;
    ULONG CarryArmed;
    /* URBs whose UrbHeader.Length stops short of the fields the bus reads
     * for their function, served all the same (hcd_urb.c, hcdSubmitUrb;
     * owner). Interlocked. */
    ULONG UrbsHeaderShort;
    ULONG EnumCommandBusyDrains;

    ULONG SuspendSleep;             /* the SYSTEM_POWER_STATE the last
                                     * suspend served (hcd_power.c)       */
    PMDL BotWin;                    /* task 49.34: the window over a
                                     * client's MDL a short Bulk-Only
                                     * answer is read through (hcd_stage.c,
                                     * HcdStageCopyHead), with the keep on */
    volatile LONG BotWinBusy;
#if defined(XHCI_FLAVOUR_QEMU)
#endif

    /* Event delivery (design record 15, roadmap-hcd.md 36.6 to 36.8).
     * Delivery, reason and pin are settled at each start (hcdStartBody)
     * and kept outside the zeroed extension, which takes a copy of the
     * delivery; the values are read into the core's copy (PollValues of
     * rdc-usb-core's XHCI_CORE). The poller, its state and its timer are
     * the core's (its record 0034, step 4); PollLock is the contract's
     * poll lock on this host (RdcuSvcPollLock, rdcu_hcd_poll.c), after the
     * controller lock, never before. */
    /* Cached before adapter reset; pushed by the start settings callback. */
    RDCU_XHCI_POLL_INPUT PollInput;
    ULONG PollDelivery;
    ULONG PollReason;
    ULONG PollPinStatus;
    ULONG PollPin;
    KSPIN_LOCK PollLock;

    /* Message-signalled interrupts on Vista and 7 (design record 15
     * section 4.3, task 36.15). The raw list's message descriptors and the
     * MessageCount the first carries (hcdParseResources); where the
     * IoConnectInterruptEx pair came from (HCD_MSI_ROUTINES_*) and the pair;
     * the connection IoConnectInterruptEx made - MsgVersion 0 for none,
     * else the CONNECT_* it returned - with its context, kept for
     * IoDisconnectInterruptEx at the release; the messages connected, the
     * capability read and the connection's status. Settled at each start,
     * outside the zeroed extension. */
    ULONG MsgDescriptors;
    ULONG MsgRawCount;
    ULONG MsgRoutines;
    PVOID MsgConnectEx;
    PVOID MsgDisconnectEx;
    ULONG MsgVersion;
    PVOID MsgContext;
    ULONG MsgConnected;
    ULONG MsgCapability;
    NTSTATUS MsgConnectStatus;
    ULONG QemuMsgFail;

    /* XhciInterruptMode 4 (design record 15 section 4.5, roadmap-usb4
     * task 49.24), settled at each start (hcd_msg4.c):
     * the system class (XHCI_MSG4_SYS_*), the values as read and the
     * claim they ask for; the connection - msi4nt's info block, kept
     * untyped so the header stays in its seam - and the object the
     * readiness flag's writes synchronise on (the KINTERRUPT, also
     * hc->Interrupt); the library's last status; the readiness flag
     * (Msg4Ready, written only under the ISR's exclusion); the bar on
     * re-enabling (Msg4Barred); the lost connection's cause (Msg4Lost,
     * HCD_MSG4_LOST_*, under the controller lock) and whether the
     * thread's half has run; the function's location; the removal mark
     * (a removal Windows reported); whether the stop proved the
     * controller halted; whether the start's No Op came by the message;
     * the stranded-event judge (controller lock) with the events drained
     * at its last look; strategy 1's stray run. */
    ULONG Msg4System;
    ULONG Msg4StrategyRead;
    ULONG Msg4IsaIrqRead;
    ULONG Msg4ShareRead;
    ULONG Msg4PoolsRead;
    ULONG Msg4InputFirstRead;
    ULONG Msg4InputLastRead;
    ULONG Msg4BudgetRead;
    ULONG Msg4Share;
    XHCI_MSG4_CLAIM Msg4Claim;
    PVOID Msg4Info;
    PVOID Msg4SyncObject;
    ULONG Msg4Status;
    ULONG Msg4Kernel;            /* the library's diagnostic at init */
    ULONG Msg4Data;              /* the connected message's data word */
    volatile LONG Msg4Ready;
    ULONG Msg4Barred;
    LONG Msg4Lost;
    ULONG Msg4LostDone;
    ULONG Msg4QueryReleased;
    ULONG Msg4Bdf;
    ULONG Msg4BdfKnown;
    ULONG Msg4Removal;
    ULONG Msg4Gone;                 /* a removal seen: the flag is never
                                     * opened again this start; written
                                     * before the flag's clear, read under
                                     * the ISR's exclusion                */
    ULONG Msg4Halted;
    ULONG Msg4NoOpPassed;
    ULONG Msg4StrayRun;
    /* NT 5 (hcd_msgnt.c): the ISA claim held apart from the connection;
     * whether the function implements Interrupt Disable (read after the
     * connect's arm); strategy 1's brake tripped by the routine for the
     * DPC to latch; the tolerance tick of the last brake look; the qemu flavour's XhciQemuMsg4Fail and the bit in force. */
    ULONG Msg4ClaimHeld;
    ULONG Msg4StrategyCache;    /* the filter's (hcd_msi86.c)            */
    ULONG Msg4IdImplemented;
    volatile LONG Msg4StrayTripped;
    ULONG Msg4LookAt;
    ULONG QemuMsg4Fail;
    volatile LONG Msg4InjectNow;

    /* The requirements filter (design record 18 section 4.2): the mode as
     * read at AddDevice and refreshed at each start (both system-thread
     * contexts), with the qemu switches beside it; the filter's record -
     * its sequence, the list's class and the outcome - with the mode it
     * used copied from that cache; and the last walk and classification.
     * PnP sends one PnP IRP at a time to a devnode, so the filter and the
     * start never run together. */
    ULONG ModeCacheRaw;
    ULONG ModeCacheFound;
    ULONG ModeCacheFrom;            /* HCD_MSI_FROM_*                      */
    ULONG QemuNoStrip;
    ULONG QemuInjNoLine;
    XHCI_MSI_FILTER_RECORD MsiFilter;
    ULONG FilterModeRaw;
    ULONG FilterModeFound;
    ULONG FilterModeFrom;
    ULONG FilterMode;
    XHCI_MSI_WALK FilterWalk;
    XHCI_MSI_CLASSIFY FilterClassify;
    ULONG FilterStripped;           /* descriptors removed by a REPLACED   */
    /* The last filter's received list, bounded (record 18 section 9):
     * HCD_MSI_SNAP_DESCRIPTORS descriptors of HCD_MSI_SNAP_WORDS words -
     * configuration << 16 | index, Option | Type << 8 | ShareDisposition
     * << 16, Flags, and the six words of u raw - and how many there were. */
    ULONG FilterSnapCount;
    ULONG FilterSnap[12][9];

    /* The x86 helper, xhcihlpr.sys (design record 18 sections 3, 4.1 and
     * 15.3 to 15.4): the binding, the last look's detail (its NTSTATUS, or
     * the channel test that refused it), the accepted answer - each
     * service's verdict (XHCI_HLPR_SVC_*) and its routines, NULL unless
     * that service was accepted - and the file object whose reference is
     * held while BOUND. The block is the query sent, in this nonpaged
     * extension. On Vista and 7 the filter and the start look, in the PnP
     * manager's serialisation; on Windows 2000 and XP only the timer
     * thread, between a start and its stop. */
    XHCI_HLPR_BIND HlprBind;
    NTSTATUS HlprStatus;
    ULONG HlprRefusal;
    XHCI_HLPR_QUERY HlprQuery;
    PFILE_OBJECT HlprFile;
    PVOID HlprConnectEx;
    PVOID HlprDisconnectEx;
    PVOID HlprSetTimer;
    ULONG HlprMsiVerdict;
    ULONG HlprTimerVerdict;
    ULONG HlprHelperVersion;
    ULONG HlprHelperMinor;
    ULONG HlprFlags;

    /* A finer system timer while polling (design record 15 section 7.2,
     * task 38.3; hcd_tmr.c). */
    HCD_TMR Tmr;

    /* Task 50.26 (record 13 section 6.15.2): XhciCancelStatus's choice, the
     * status a cancelled URB leaves with (0x00010000 or 0xC0010000),
     * latched at the start; every device PDO takes a copy. */
    LONG CancelOut;
    /* Task 50.28 (record 13 section 10.5.3): XhciUnplugComplete's policy
     * (XhciPipeUnplugPick), latched at the start; every device PDO takes a
     * copy. */
    ULONG UnplugAtOnce;
#if defined(XHCI_FLAVOUR_QEMU)
    /* The qemu flavour's test aids, never in a published image (design
     * record 08). QemuPsiE460 is task 35.4's speed-table override, latched
     * at each start (hcd_ctl.c). The rest is 35-T.9's injection
     * (hcd_inj.c). InjLock supplies the core's independent test leaf and
     * protects the host's QSTOP exercise. */
    ULONG QemuPsiE460;
    /* Task 36.22: XhciQemuMapGrant as the start read it, 0 none; applied
     * to MapRegisters once the adapter has given its grant (hcd_ctl.c). */
    ULONG QemuMapGrant;
    /* Record 13 section 11.10, point 9: XhciQemuEventRing as the start
     * read it, before HcdDmaOpen (HCD_EVT_QEMU_*). */
    ULONG QemuEventRing;
    /* Record 15 section 11's switches, latched at each start: no interrupt
     * resource and pin 0; the HCD's pin read failing; and the dead line,
     * N + 1 in the value (0 off), latched N ms after the start's grant (at
     * once for N = 0, before the connection), from when the ISR queues no
     * drain and its claims are withheld from the watcher (QemuDeadClaims)
     * and every look reads asserted. The dead line's words are the core's
     * (rdc-usb-core's XHCI_CORE, its record 0034, step 4), which the
     * poller reads. */
    ULONG QemuNoInterrupt;
    ULONG QemuPinUnreadable;
    KSPIN_LOCK InjLock;
    ULONG InjWorkDeferred;      /* serialized test work only */
    /* The reader's lifetime and rate remain on the host. Its queue and
     * deduplication state live in the xHCI core (record 0082, T1). */
    volatile LONG InjPollFast;
    volatile LONG InjPollStop;
    ULONG InjPollRunning;
    PVOID InjPollObject;
    KEVENT InjPollKick;
    KEVENT InjPollExited;
    /* Task 50.30 step 3 (record 17 section 4.15.16 E): fault 2D's
     * exercise, under the controller lock and InjLock inside it; InjQsIdle
     * (a notification event, AddDevice) is set exactly while it is IDLE. */
    XHCI_INJ_QSTOP InjQs;
    KEVENT InjQsIdle;
#endif
    /* The door (hcd_door.c, 26-A.8; design record 13 section 8): the
     * FDO's name's number, its \DosDevices name as made (HCD<n> on 98 SE
     * and ME, RDCUXHC<k> on NT; roadmap-usb4 44.81) and its HCD<m> alias
     * on 2000, XP and XP x64, the host controller
     * interface, and the root hub's name GET_ROOT_HUB_NAME returns (under
     * PdoListLock). DoorGate is a synchronization event used as a mutex:
     * held by a start, a stop and a door request that reads the extension
     * or the registers, so a request never meets a half-built extension or
     * an unmapped BAR. Outside Hc, which every start zeroes. */
    ULONG FdoSerial;
    ULONG HcdIndex;
    ULONG HcdLinkMade;
    WCHAR HcdLinkName[40];
    ULONG HcdLinkChars;
    WCHAR HcdAliasName[40];
    ULONG HcdAliasChars;
    ULONG HcdAliasIndex;
    ULONG HcdAliasMade;
    UNICODE_STRING HcInterface;
    ULONG HcInterfaceOn;
    WCHAR RootHubName[24];
    ULONG RootHubNameChars;
    KEVENT DoorGate;
    ULONG DoorRequests;
    ULONG DoorPassThru;
    /* 50.32 (eject wait), record 13 section 8.8.1: whether a snapshot window
     * was last answered busy, and PowerGateLeaves as it read then - the same
     * count and the gate still held is the same hold, answered busy with no
     * grace wait. Door gate held. Set to 0 once with the door gate. */
    ULONG DoorBusyKnown;
    ULONG DoorBusyLeaves;
    /* Task 36.45: GET_DESCRIPTOR_FROM_NODE_CONNECTION requests the cache
     * cannot answer, pended for the thread (hcd_door.c); linked through
     * Tail.Overlay.ListEntry, the device record referenced in
     * DriverContext[0], the door FDO's I/O count and its event in [1] and
     * [2]. Open while the thread runs. Controller lock. */
    LIST_ENTRY DoorIrps;
    ULONG DoorQueueOpen;
    KTIMER DoorTimer;
    KDPC DoorDpc;
    ULONG DoorTimerActive;
    /* Worker power gate, or release after the worker is joined. */
    ULONG DoorReadRetiredCount;
    struct _HCD_DOOR_READ *DoorReadRetired;
    ULONG DoorForwarded;            /* sent to the device                  */
    ULONG DoorForwardFailed;        /* ... and not answered with success   */
    /* Root-hub FDO requests inside this controller (hcd_rh.c): raised under
     * the root-hub PDO's ControllerLock while it still names this
     * controller, and drained by the orphaning before the storage goes. */
    LONG RootHubUsers;
    ULONG RootHubDetachPending; /* root-hub PnP retains the old child PDOs */

    /* The controller lock (hcd_svc.h, HcdSvcControllerLock): created once at
     * AddDevice, outside Hc, which every start zeroes. */
    KSPIN_LOCK ControllerLock;

    ULONG CountersStart;
    /* Each refused device once (31-A.3), by where it sits
     * (XHCI_XPORT_AT_*), and the companion-port requests the 29-A.5 hold
     * did not take - all of them until its executor is wired. */
    ULONG XportRefusedAt[XHCI_XPORT_AT_COUNT];
    ULONG XportHoldsNotTaken;
    ULONG SerialIdsDuplicate;
    /* Task 42-A.17 (hcd_ctl.c hcdReadDword): how many of the start's
     * values were taken from the machine-wide key, zeroed before the
     * delivery's first read and noted as reg.machine after the quirks
     * and the interrupt route. */
    ULONG RegMachineWon;
    /* The driver's controllers, for the machine-wide serial check
     * (hcd_pdo.c, hcdSerialLock). */
    struct _HCD_CONTROLLER *SerialNext;


    /* The root links' warm-reset bound, LinkRecoverTimer, is the core's
     * deadline (rdc-usb-core's xhci_core.h, its record 0050's pair 1). */
    /* The Intel port switchover (tasks 34.3 and 35.5; hcd_ctl.c,
     * xhci_psw.h, design record 16 section 7a). The counts are never
     * zeroed. PswLife.On is set by a start that decided to route, so each
     * return to D0 routes again; PswLife.Written is what those routes
     * wrote, which the stop, a refused start and a shutdown's D3 hand
     * back, and the stop and a refused start clear both. PASSIVE_LEVEL
     * only. */
    ULONG PswRoutes;
    ULONG PswReleases;
    ULONG PswFailures;
    XHCI_PSW_LIFE PswLife;
    /* Task 50.34 (record 16 section 21): the start's record of its
     * decision, XhciIntelPortSwitchResult's words, which the snapshot's
     * HCD region carries, and the NTSTATUS of this start's write of it
     * (XHCI_SNAPSHOT_HCD_NOT_READ where the start wrote none); the
     * first-session guard's session key, open only inside the start's
     * decision; ZwCreateKey once found (amd64 imports it; x86 asks the
     * helper); and the string readers' buffer. Written at the start only,
     * PASSIVE_LEVEL; the door copies the record under the controller
     * lock. */
    ULONG PswRec[XHCI_PSW_REC_WORDS];
    ULONG PswRecWrite;
    HANDLE PswSession;
    PVOID PswCreateKey;
    USHORT PswText[XHCI_PSW_OPTIONS_CHARS];
#if defined(XHCI_FLAVOUR_QEMU)
    /* The qemu flavour's fault 2C argument (XhciQemuInject), read by a
     * start that reaches the port switchover's step (hcd_ctl.c,
     * build-and-test.md "The qemu flavour's test aids"). */
    ULONG QemuPswInject;
#endif
    /* The interrupt routing quirk (task 36.3; hcd_ctl.c, xhci_pirq.h): the
     * start's value and the last run's findings, with counts never zeroed,
     * published whole in the snapshot's HCD region; and the RCBA page a run
     * maps, NULL outside one. PASSIVE_LEVEL only, at the start under the
     * door gate and at a return to D0 under the power gate. */
    XHCI_PIRQ_STATE Pirq;
    PVOID PirqVa;
    /* The chipset-routed GSI offer (task 47.33, part 2; hcd_ctl.c,
     * xhci_pirq.h): XhciIntelNoRouteIrq as AddDevice read it, the offer
     * AddDevice's run made (on 2000, XP and XP x64), whether a filter
     * wrote it into the requirements (1 offered), the last start's
     * classification of its grant (HCD_NOROUTE_GRANT_*), and whether
     * Windows 2000's filter takes the interrupt out of the list (1; record
     * 18 section 16.4). The qemu flavour's injections beside them.
     * PASSIVE_LEVEL, AddDevice, the filter and the start, each a PnP
     * system-thread context. */
    ULONG NoRouteFound;
    ULONG NoRouteValue;
    XHCI_PIRQ_OFFER NoRoute;
    ULONG NoRouteOffered;
    ULONG NoRouteGrant;
    ULONG QemuNoRouteGsi;       /* XHCI_PIRQ_NO_GSI unless injected       */
    ULONG QemuLineConnFail;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG QemuBmeTrace;        /* route the start's debug sink to E9h on VMM */
#endif
    ULONG NoRouteStrip;
    ULONG QemuNoRouteListed;    /* 1: QEMU's controller taken as listed;
                                 * 2: the same, its run ended at a failed
                                 * mapping                                */
    ULONG QemuStripFail;        /* 1 no memory, 2 a refused shape, 3 a
                                 * refused walk                           */
#if defined(XHCI_FLAVOUR_QEMU)
    /* The qemu flavour's XhciQemuPswModel (hcd_ctl.c, hcdPswQemuRead),
     * qemu only, so the release extension's layout is unchanged:
     * latched at each start; QemuPswReg is XUSB2PR, XUSB2PRM, USB3_PSSEN
     * and USB3PRM as the model holds them, set at the device object's first
     * start with the model on. PASSIVE_LEVEL only. */
    ULONG QemuPswModel;
    ULONG QemuPswInit;
    ULONG QemuPswReg[4];
    /* The moment of the routing registers' accesses for their trace lines
     * (HCD_PSW_AT_*, hcd_ctl.c): set around each lifetime call, the
     * model's seed and both shutdown hand-backs, 0 elsewhere. */
    ULONG QemuPswMoment;
#endif
    /* Reserved before the powered work pass, shared across that hold's
     * claims and published after unlocking. */
    HCD_SUSP_BATCH SuspBatch;
    /* The idle notification (section 6, 36.32): the callback queue of PDO
     * entries (IdleEntry), under the controller lock; the callback
     * thread's context, its own allocation (4.4), set by the start while
     * the switch is on and cleared by the stop's handoff. Its counts are
     * in Counters (36.33). */
    LIST_ENTRY IdleQueue;
    struct _HCD_SUSP_CB *SuspCb;
    /* The thread's claimed IRPs, completed by a pool of parked workers
     * (hcd_susp.c, hcdSuspDefer; record 14 section 3.12): the workers'
     * contexts and the pending IRPs, under SuspDoneLock; provisioned by
     * the start, grown by the grower only when every one is held, joined
     * by the stop.
     * Initialized by each start. */
    ULONG SuspFound;               /* suspend setting's read class       */
    ULONG SuspValue;               /* suspend setting's DWORD            */
    ULONG SuspHostReady;           /* completion workers provisioned     */
    KSPIN_LOCK SuspDoneLock;
    LIST_ENTRY SuspDoneList;        /* every worker                      */
    LIST_ENTRY SuspDonePending;     /* claimed IRPs awaiting a worker     */
    ULONG SuspDoneCount;            /* workers on SuspDoneList            */
    ULONG SuspDoneIdle;             /* of them, parked                    */
    ULONG SuspDoneStop;             /* the stop: leave once none pending  */
    ULONG SuspDoneStalled;          /* the grower's stall watch ...       */
    ULONG SuspDoneStallSince;       /* ... from (system time low word)    */
    struct _HCD_SUSP_DONE *SuspGrower;  /* the thread that makes workers  */
    ULONG SuspGrowStop;
    /* Design record 0060, section 18.2: no worker made from the shutdown's
     * hand-back on (HcdSuspDoneShutBar), and the creations under way. */
    ULONG SuspGrowBarred;
    ULONG SuspDoneCreating;
    volatile LONG SuspDoneHolds;    /* settles between claim and hand-off */
    volatile LONG SuspDoneClosed;   /* the stop's drain: no more of them  */
    HCD_UAS_TELE UasTele[HCD_UAS_TELE_RECORDS];
    /* Task 45.63: USBSTS read HCHalted on a decoding window right after a
     * suspend's halt, with the function still in D0 (hcdSuspendSettled);
     * cleared by every resume. The transfer flush's proof when a D0 the
     * bus fails leaves the function unreadable. Power gate. */
    ULONG SuspendHaltProven;
    ULONG D0Refusals;               /* D0s the bus below failed            */
    /* The Windows 98 SE and ME silent install (task 38.2; design record 13
     * section 6.11.3): the gate XhciSilentInstall (0 or 1), the
     * SilentClasses table and the query's status, written by each start's
     * hcdReadSilent while no controller thread exists, read with no lock
     * by the thread's hcdSilentDecide. On NT the gate stays 0 and the table
     * empty. Outside Hc, so the snapshot's dump layout is untouched. */
    ULONG SilentGate;
    NTSTATUS SilentStatus;
    XHCI_SILENT Silent;
    /* Linux's quirks (task 38.10, design record 20; xhci_quirk.h). The
     * controller's PCI identity as this FDO last read it - at AddDevice
     * after the attach on NT 6, and before each start's delivery is
     * settled - kept for the FDO's lifetime, since the device does not
     * change within it (section 4.1); and XhciMsiAvoid as read with the
     * mode's cache, for the requirements filter, which reads no registry.
     * PnP sends one PnP IRP at a time, so the filter and the start never
     * run together. The rest of the quirks' state is the extension's
     * (Hc.Quirk), zeroed with it at each start. */
    ULONG QuirkIdentity;
    ULONG QuirkIdentityValid;
    ULONG MsiAvoidCacheRaw;
    ULONG MsiAvoidCacheFound;       /* XHCI_QK_FOUND_*                     */
    ULONG MsiAvoidFilterStrips;     /* message descriptors the last filter
                                     * stripped at XhciMsiAvoid's asking  */
    /* The shutdown's log flush (section 6.4): the D3 path advances Wanted
     * and waits, bounded, for the thread to publish it as Acked after an
     * HcdLogFlush it began after capturing it; Sink is whether that flush
     * had the DebugView sink on. ShutFlushDone is set by the thread after
     * each publication. */
    LONG ShutFlushWanted;
    LONG ShutFlushAcked;
    ULONG ShutFlushSink;
    KEVENT ShutFlushDone;

    /* Record 17 section 4.13.6 (task 45.35): xhcicm.sys's isolation
     * statement for a controller behind a USB4 tunnel, taken at the start
     * before the thread runs and released after the thread is joined
     * (hcdIsoAcquire, HcdCtlIsoRelease); the thread's alone in between.
     * IsoIsolated NULL when none is held. */
    PVOID IsoContext;
    PINTERFACE_DEREFERENCE IsoDeref;
    ULONG (*IsoIsolated)(PVOID Context);
    ULONG IsoHeldStarts;    /* starts that took the interface              */
    ULONG IsoAsks;          /* the statement asked (hcdContainProof)       */
    ULONG IsoProofs;        /* ... and it was the proof                    */

    /* Design record 0060, step W4 (section 6): the transfers alive
     * (HCD_URB_XFER, linked by Link), each device's part kept by its slot
     * (HCD_SLOT_HOST), both under XferLock and Urbs (interlocked); XferSeq numbers each transfer's
     * cancel identity, interlocked. XferLock is taken with no other lock
     * held but the cancel spin lock, which a cancel routine holds before
     * it, and the controller lock is never taken under it; nothing of the
     * core is called under it. Set up at AddDevice
     * (HcdIoInitObjects). */
    KSPIN_LOCK XferLock;
    LIST_ENTRY Xfers;
    LONG XferSeq;
    ULONG UxAllocFailed;    /* a transfer the pool refused                 */
    ULONG UxBounced;        /* a piece that went by a bounce block         */
    HCD_PERF Perf;
    ULONG PerfEnabled;
    ULONG UasMapPump;                 /* set at start before admission */
    HCD_PERF_STAGES PerfStages;     /* XferLock, except start's initialization */
    volatile LONG PerfActivity;
    HCD_PERF_CADENCE PerfCadence;
    ULONG PerfSeq;
    ULONG UxPieces;         /* pieces submitted past a URB's first         */
    LONG UxWorkInFlight;    /* bounce work items queued, interlocked; the
                             * stop's map drain waits them out             */
    HCD_SLOT_HOST SlotHost[XHCI_MAX_SLOTS + 1];
    HCD_CFG_SLOT CfgSlot[XHCI_MAX_SLOTS + 1];
    ULONG ImodAbsent;       /* no RdcUsbXhciImodInterval250ns at the start:
                             * the core was given HCD_IMOD_ABSENT          */
} HCD_CONTROLLER, *PHCD_CONTROLLER;

/* A device's slot part (HCD_SLOT_HOST; design record 0060, section 6.1).
 * IRQL: any; takes no lock. */
#define HcdSlotHost(hc, dev) (&(hc)->SlotHost[(dev)->SlotId])

/* A device's part of section 17's notes (HCD_CFG_SLOT). IRQL: any; takes
 * no lock. */
#define HcdCfgSlot(hc, dev) (&(hc)->CfgSlot[(dev)->SlotId])

/* The root hub's PDO, created by the controller FDO (hcd_rh.c; design record
 * 13 sections 5.2 and 8.6). Deleted only by the controller's remove, or once
 * reported missing. */
typedef struct _HCD_ROOTHUB_PDO {
    HCD_COMMON Common;
    PHCD_CONTROLLER Controller;     /* NULL once orphaned (hcd_rh.c)      */
    KSPIN_LOCK ControllerLock;      /* Controller and RootHubUsers' raise  */
    ULONG ReportedMissing;
    ULONG Started;
    ULONG RemoveReceived;
    ULONG Reported;                 /* returned in a BusRelations answer    */
    ULONG Deleted;                  /* IoDeleteDevice called: once only     */
    ULONG Serial;                   /* \Device\RDCURH<Serial>              */
} HCD_ROOTHUB_PDO, *PHCD_ROOTHUB_PDO;

/* The root hub's FDO, this driver's second role, attached over the root-hub
 * PDO by AddDevice. Its BusRelations are the bus's device PDOs (26-A.4). */
typedef struct _HCD_ROOTHUB_FDO {
    HCD_COMMON Common;
    PDEVICE_OBJECT Pdo;
    PDEVICE_OBJECT LowerDevice;
    LONG OutstandingIo;
    KEVENT RemoveEvent;
    /* The door (hcd_door.c): \DosDevices\RDCURH<n> and the hub
     * interface. */
    ULONG LinkMade;
    UNICODE_STRING Interface;
    ULONG InterfaceOn;
    /* Task 33.3: the first BusRelations answer since the start waits for
     * the settle generation the start asked for. */
    ULONG SettlePending;
    ULONG SettleTarget;
} HCD_ROOTHUB_FDO, *PHCD_ROOTHUB_FDO;

/* An external hub's FDO, this driver's third role (task 33.4; design record
 * 13 section 10.11), attached over a hub's device PDO by AddDevice. Its
 * BusRelations are the PDOs presented under that hub; it reaches the
 * controller only through the PDO (HcdHubFdoController), never by a copy.
 * The same extension serves a composite device's FDO, the fourth role
 * (task 36.43, section 10.12; Common.Kind HCD_KIND_COMPOSITE_FDO): its
 * BusRelations are the device's function PDOs, and it has no door. */
typedef struct _HCD_HUB_FDO {
    HCD_COMMON Common;
    PDEVICE_OBJECT Pdo;
    PDEVICE_OBJECT LowerDevice;
    LONG OutstandingIo;
    KEVENT RemoveEvent;
    /* The door (hcd_door.c): \DosDevices\RDCUHUB<serial> and the hub
     * interface. */
    ULONG LinkMade;
    UNICODE_STRING Interface;
    ULONG InterfaceOn;
    /* Hub IOCTLs admitted: opened by a START that succeeded, closed
     * before a STOP or SURPRISE_REMOVAL goes down, so none can keep the
     * PDO's Busy raised while its quiesce waits for it. */
    volatile LONG DoorOpen;
    /* Task 33.3: the first BusRelations answer since the start waits for
     * the settle generation the start asked for. */
    ULONG SettlePending;
    ULONG SettleTarget;
    /* System power (design record 13 section 10.12): the system IRP held
     * while the device IRP it asked for runs, and the work item that
     * completes it at PASSIVE_LEVEL when that IRP finished above it. One
     * system IRP at a time - the power manager serializes them. One item
     * is enough, unlike the controller's pair (hcdPowerDefer): a device
     * D0 that overlaps the system IRP completes in its own completion
     * routine (hcdHubD0Done), which needs no PASSIVE_LEVEL, so only the
     * system IRP ever queues it. */
    PIRP PendingSystemIrp;
    HCD_WORK_ITEM PowerWork;
} HCD_HUB_FDO, *PHCD_HUB_FDO;

#define HcdControllerFromExt(ext) \
    ((PHCD_CONTROLLER)CONTAINING_RECORD((ext), XHCI_CORE, Hc)->Host)

/* IoSetCompletionRoutine without the ASSERT the checked DDK wraps it in,
 * which would import RtlAssert into the checked qemu build - a pair with
 * no Windows 98 evidence. Same three fields. */
#define HCD_SET_COMPLETION_ALWAYS(irp, routine, context)                     \
    do {                                                                     \
        PIO_STACK_LOCATION hcdNext_ = IoGetNextIrpStackLocation(irp);        \
        hcdNext_->CompletionRoutine = (routine);                             \
        hcdNext_->Context = (context);                                       \
        hcdNext_->Control = SL_INVOKE_ON_SUCCESS | SL_INVOKE_ON_ERROR |      \
                            SL_INVOKE_ON_CANCEL;                             \
    } while (0)

/* hcd_rh.c */
NTSTATUS HcdRootHubCreatePdo(PHCD_CONTROLLER hc);
VOID HcdRootHubDeletePdo(PHCD_CONTROLLER hc);
NTSTATUS HcdControllerBusRelations(PHCD_CONTROLLER hc, PIRP irp);
NTSTATUS HcdRootHubPdoPnp(PHCD_ROOTHUB_PDO pdo, PIRP irp);
NTSTATUS HcdRootHubPdoPower(PHCD_ROOTHUB_PDO pdo, PIRP irp);
NTSTATUS HcdRootHubAddDevice(PDRIVER_OBJECT driver, PDEVICE_OBJECT pdo);
NTSTATUS HcdRootHubFdoPnp(PHCD_ROOTHUB_FDO fdo, PIRP irp);
NTSTATUS HcdRootHubFdoPower(PHCD_ROOTHUB_FDO fdo, PIRP irp);
NTSTATUS HcdRootHubFdoDeviceControl(PHCD_ROOTHUB_FDO fdo, PIRP irp);
NTSTATUS HcdRootHubFdoSystemControl(PHCD_ROOTHUB_FDO fdo, PIRP irp);

/* hcd_entry.c */
extern PDRIVER_OBJECT HcdDriverObject;
/* Task 50.32 (design record 25 section 27 item 4): the system time at this
 * image's DriverEntry, its two words as KeQuerySystemTime returned them,
 * served in the recovery-status answer's lifetime part. Written once,
 * before any device is added; read with no lock. */
extern ULONG HcdImageTimeLow;
extern ULONG HcdImageTimeHigh;
ULONG HcdIoEnter(PHCD_CONTROLLER hc);
VOID HcdIoLeave(PHCD_CONTROLLER hc);
NTSTATUS HcdPassDown(PHCD_CONTROLLER hc, PIRP irp);
NTSTATUS HcdCompleteIrp(PIRP irp, NTSTATUS status, ULONG_PTR information);
#if defined(XHCI_FLAVOUR_QEMU)
/* Task 49.29 (record 13 section 11.11.12), qemu only: the per-request log
 * of the URB IRPs sent to a device PDO (hcd_urb.c), on while any start
 * has read XhciQemuStageFault bit 3, and its two totals. */
extern volatile LONG HcdQemuUrbLog;
extern volatile LONG HcdQemuUrbsIn;
extern volatile LONG HcdQemuUrbsOut;
VOID HcdQemuUrbIn(PIRP irp);
VOID HcdQemuUrbOut(PIRP irp);
/* Task 50.28 (record 13 section 10.5.3, point 11), qemu only: one line of
 * the same log, in its sequence, for each step that decides who owns a held
 * request of a departed device - its hold, its claim, its release, its
 * client's cancel - and for the steps the seeded delays fall between, so a
 * leg reads which path completed each IRP and in what order. `irp` is
 * printed, never read (NULL for a step that names none); `serial` is the
 * PDO's. Written under the cancel spin lock where the decision is taken.
 * IRQL: <= DISPATCH_LEVEL. */
VOID HcdQemuUrbEvent(PIRP irp, ULONG event, ULONG serial);
#define HCD_QEMU_URB_EVENT(irp, event, serial)                              \
    HcdQemuUrbEvent((irp), (event), (serial))
/* XhciQemuStageFault bit 22 (hcd_io.c): the every-pipe horizon at the PDO's
 * latest submission. IRQL: <= DISPATCH_LEVEL, no spin lock held. */
VOID HcdIoQemuHorizon(struct _HCD_DEVICE_PDO *pdo);
#else
#define HCD_QEMU_URB_EVENT(irp, event, serial)
#endif
/* The steps HCD_QEMU_URB_EVENT names (qemu only; the numbers are the log's).
 * 01 an abort's horizon recorded (irp: the ABORT_PIPE); 02 the abort's
 * seeded delay ended, its release next (irp: the ABORT_PIPE); 03 a report's
 * relations request issued, its seeded delay next; 04 the claim marked the
 * PDO; 05 the forced drain between a report's relations request and its
 * claim (XhciQemuStageFault bit 21); 06 the forced every-pipe horizon (bit
 * 22). 10 held by the drain, which a report
 * ends; 11 held, another hold; 12 not held, the PDO marked: its caller
 * completes it DEVICE_GONE; 13 completed CANCELED at the hold; 14 declined,
 * its caller completes it. 20 claimed DEVICE_GONE; 21 claimed CANCELED; 22
 * left by the claim. 30 released by an abort; 31 released by a closing; 32
 * cancelled by its client; 33 released by an unproven stop; 34 released by
 * a departed PDO's select (98 SE and ME). */
#define HCD_QEMU_EV_HORIZON      0x01UL
#define HCD_QEMU_EV_ABORT_GAP    0x02UL
#define HCD_QEMU_EV_SWEEP_GAP    0x03UL
#define HCD_QEMU_EV_CLAIM        0x04UL
#define HCD_QEMU_EV_GAP_DRAIN    0x05UL
#define HCD_QEMU_EV_HORIZON_QEMU 0x06UL
#define HCD_QEMU_EV_HELD_DRAIN   0x10UL
#define HCD_QEMU_EV_HELD         0x11UL
#define HCD_QEMU_EV_NOT_HELD     0x12UL
#define HCD_QEMU_EV_HOLD_CANCEL  0x13UL
#define HCD_QEMU_EV_DECLINED     0x14UL
#define HCD_QEMU_EV_CLAIM_GONE   0x20UL
#define HCD_QEMU_EV_CLAIM_CANCEL 0x21UL
#define HCD_QEMU_EV_CLAIM_LEFT   0x22UL
#define HCD_QEMU_EV_REL_ABORT    0x30UL
#define HCD_QEMU_EV_REL_CLOSE    0x31UL
#define HCD_QEMU_EV_CANCELLED    0x32UL
#define HCD_QEMU_EV_REL_STOP     0x33UL
#define HCD_QEMU_EV_REL_ISO      0x34UL
/* Task 50.26 (record 13 section 6.15.3): every flavour, just before each
 * IoCompleteRequest that can complete a URB IRP of a device PDO - a new
 * such site must call it too. With `ours` 1 - the completion's own path
 * wrote the URB's header and, for an isochronous URB, its packets - it
 * gives the URB the status a cancellation leaves with (the PDO's
 * CancelOut); HcdCompleteIrp passes 0, so a refusal or answer at the
 * dispatch leaves a client's own fields alone. Then, in the qemu flavour,
 * the per-request log's out line. IRQL: <= DISPATCH_LEVEL; the IRP is
 * still this driver's. */
VOID HcdUrbOut(PIRP irp, ULONG ours);
#define HCD_URB_OUT(irp) HcdUrbOut((irp), 1UL)

/* hcd_pnp.c */
NTSTATUS HcdControllerPnp(PHCD_CONTROLLER hc, PIRP irp);
NTSTATUS HcdForwardStart(PDEVICE_OBJECT lower, PIRP irp);
NTSTATUS HcdForwardAndWait(PHCD_CONTROLLER hc, PIRP irp);

/* hcd_power.c */
NTSTATUS HcdControllerPower(PHCD_CONTROLLER hc, PIRP irp);
VOID HcdPowerShutPark(PHCD_CONTROLLER hc);
VOID HcdPowerShutJoin(PHCD_CONTROLLER hc);

/* hcd_ctl.c */
NTSTATUS HcdStartController(PHCD_CONTROLLER hc, PIRP irp);
VOID HcdStopController(PHCD_CONTROLLER hc);
/* The shutdown's IRP finished by its route (hcd_power.c), called by
 * HcdCtlShutHandBack right after the stop and the hand-back. */
typedef VOID (*HCD_SHUT_FINISH)(PHCD_CONTROLLER hc);
VOID HcdCtlShutHandBack(PHCD_CONTROLLER hc, HCD_SHUT_FINISH finish);
VOID HcdControllerInitObjects(PHCD_CONTROLLER hc);
/* Design record 0060, step W3: the deferred gate every DPC runs the
 * contract's deferred entry through (rdcu_hcd_ctl.c). IRQL:
 * DISPATCH_LEVEL. */
VOID HcdCancelInit(PHCD_CONTROLLER hc);
VOID HcdCancelClear(PHCD_CONTROLLER hc);
VOID HcdCancelSignal(PHCD_CONTROLLER hc);
VOID HcdCtlDeferredRun(PHCD_CONTROLLER hc, ULONG Work);
VOID HcdThreadWake(PHCD_CONTROLLER hc);
VOID HcdThreadWakeRaised(PHCD_CONTROLLER hc);
VOID HcdCancelRaised(PHCD_CONTROLLER hc);
ULONG HcdCtlProveDmaStopped(PXHCI_EXTENSION ext);
/* Record 17 section 4.13.6: the isolation statement's interface released,
 * idempotently, once the controller thread is joined (or never ran).
 * IRQL: PASSIVE_LEVEL. */
VOID HcdCtlIsoRelease(PHCD_CONTROLLER hc);
ULONG HcdPowerGateWorkerEnter(PHCD_CONTROLLER hc);
VOID HcdPowerGateEnter(PHCD_CONTROLLER hc);
VOID HcdPowerGateLeave(PHCD_CONTROLLER hc);
/* 50.32 (eject wait): the power gate if it is free or comes free within
 * `milliseconds` (0: no wait); 1 held - leave it with HcdPowerGateLeave - 0
 * not held, nothing to release. IRQL: PASSIVE_LEVEL. */
ULONG HcdPowerGateTry(PHCD_CONTROLLER hc, ULONG milliseconds);
ULONG HcdCtlForceBulkOnly(PHCD_CONTROLLER hc);
ULONG HcdCtlBulkOnlyOwnId(PHCD_CONTROLLER hc);
ULONG HcdDrainPending(PHCD_CONTROLLER hc);
ULONG HcdCommandDrain(PHCD_CONTROLLER hc);
VOID HcdPswRoute(PHCD_CONTROLLER hc);
VOID HcdPswRelease(PHCD_CONTROLLER hc);
/* The qemu flavour's trace of every access to the routing registers, D0h
 * to DCh, the model's and configuration space's (hcd_ctl.c
 * HcdPswQemuAccess, hcd_svc.c; build-and-test.md): the operation, and the
 * moment the access belongs to, kept in QemuPswMoment. 0 to 2 are the
 * model's accesses, 3 its seed, 4 and 5 configuration space's, 6 and 7
 * configuration reads that are not the switchover's, 8 and 9 the message
 * library's (hcd_msgnt.c); HCD_PSW_ACC_FAILED is added to 4 to 9 for an
 * IRP whose status is a failure. */
#define HCD_PSW_ACC_READ        0UL
#define HCD_PSW_ACC_WRITE       1UL
#define HCD_PSW_ACC_REFUSED     2UL     /* a write to another offset        */
#define HCD_PSW_ACC_SEED        3UL     /* the model's first value          */
#define HCD_PSW_ACC_PCI_READ    4UL     /* a read by the IRP (hcd_svc.c)    */
#define HCD_PSW_ACC_PCI_WRITE   5UL
#define HCD_PSW_ACC_DIAG        6UL     /* the door's configuration dump    */
#define HCD_PSW_ACC_SCAN        7UL     /* the message capability's read    */
#define HCD_PSW_ACC_MSG_READ    8UL     /* the message library's read       */
#define HCD_PSW_ACC_MSG_WRITE   9UL     /* the message library's write      */
#define HCD_PSW_ACC_FAILED      0x10UL  /* added: the IRP failed            */
#define HCD_PSW_AT_NONE         0UL
#define HCD_PSW_AT_START        1UL     /* the start's decision and route   */
#define HCD_PSW_AT_RESUME       2UL     /* a return to D0's route           */
#define HCD_PSW_AT_RELEASE      3UL     /* the shutdown D3's release        */
#define HCD_PSW_AT_END          4UL     /* a stop's or refused start's end  */
#define HCD_PSW_AT_SHUTDOWN     5UL     /* the shutdown hand-back's model   */
#define HCD_PSW_AT_SEED         6UL     /* the model's first start          */
#define HCD_PSW_AT_QUIRK        7UL     /* the shutdown hand-back, real     */
#if defined(XHCI_FLAVOUR_QEMU)
VOID HcdPswQemuAccess(PHCD_CONTROLLER hc, ULONG op, ULONG offset,
                      ULONG value);
#define HCD_PSW_MOMENT(hc, m)   ((hc)->QemuPswMoment = (m))
#else
#define HCD_PSW_MOMENT(hc, m)   ((VOID)0)
#endif
VOID HcdPirqResume(PHCD_CONTROLLER hc);
VOID HcdPirqStartAttempt(PHCD_CONTROLLER hc);
VOID HcdNoRouteAddDevice(PHCD_CONTROLLER hc);

/* The start's classification of the grant against the offer (task
 * 47.33, part 2; the note noroute.grant). */
#define HCD_NOROUTE_GRANT_NONE      0UL     /* memory alone                */
#define HCD_NOROUTE_GRANT_OFFERED   1UL     /* the offered GSI             */
#define HCD_NOROUTE_GRANT_OTHER     2UL     /* another line (the lower
                                             * configuration's, mostly)   */
ULONG HcdCtlDrainAdmitted(PHCD_CONTROLLER hc);

/* rdcu_hcd_poll.c (design record 15). The poller's entries are
 * rdc-usb-core's (its record 0034, step 4: xhci_poller.h, which declares
 * them on the core's state and the interim calls this host answers). */
VOID HcdPollInitObjects(PHCD_CONTROLLER hc);

/* The settle clock supplied by the core adapter. */
ULONG HcdEnumSettleClock(VOID);
/* The enumeration is rdc-usb-core's, taking the core's state (its
 * xhci_enumctl.c, record 0050, pairs 2 and 4): its service pass and the
 * entries this host calls, the command and endpoint 0 layer, the scratch's
 * layout, the left command's and the control transfer's outcomes, the
 * settle's answers, and the serial and text reads. RdcuSvcDevClientState
 * in rdcu_hcd_enum.c supplies the resume keep's client observation. */
#include "xhci_enumctl.h"


/* The two hub classes are rdc-usb-core's, taking the core's state (its
 * xhci_hubctl.c and xhci_sshubctl.c, record 0050, pair 3): their functions
 * and HcdHubPort, a hub's port object. */
#include "xhci_hubctl.h"
#include "xhci_sshubctl.h"

/* hcd_bot.c (task 49.34, design record 20 section 4.3.4). The slow
 * requests' events, as HcdBotSlowEnd takes them. */
#define HCD_BOT_EV_SELECT_CONFIG    1UL
#define HCD_BOT_EV_SELECT_IFACE     2UL
#define HCD_BOT_EV_ABORT            3UL
#define HCD_BOT_EV_RESET_CLEAR      4UL /* RESET_PIPE, SYNC_CLEAR_STALL  */
#define HCD_BOT_EV_RESET_HOST       5UL /* SYNC_RESET_PIPE: host only    */
#define HCD_BOT_EV_RESET_PORT       6UL
/* A transfer admitted to the device (HcdIoSubmit): the latch cleared and
 * a Bulk-Only pipe's submission fed. Controller lock held. */
/* A URB's end, before it is written (hcd_io.c, the transfer's callback):
 * its pipe, its transfer, the bytes moved and its USBD status. No lock
 * held; IRQL <= DISPATCH_LEVEL. */
VOID HcdBotXferEnd(PHCD_CONTROLLER hc, PHCD_PIPE pipe,
                   const HCD_URB_XFER *u, ULONG moved, LONG status);
/* A slow request's end (the thread's dispatcher). Thread only. */
/* BotXfer retired or drained. Controller lock held. */
/* The restore's Bulk-Only part: the replay held paused and the medium
 * check; then, after the port's last look, the locked reopening. Each 0
 * for the drop. Thread, powered. */
/* Whether no request of a client is taken or waiting on any pipe of the
 * device (hcd_io.c), or queued for the thread (hcd_cfg.c). Controller lock
 * held. */
ULONG HcdIoDeviceIdleLocked(PHCD_USB_DEVICE dev);

/* Strict mode's check, HCD_STRICT_SNAP and its four entries
 * (HcdStrictBefore, HcdStrictAfter, HcdStrictForgetSlots, HcdStrictStart),
 * moved to rdc-usb-core: xhci_strictchk.h, included above. */

/* hcd_dev.c */
/* The device layer's functions this host calls are rdc-usb-core's, taking
 * the core's state (xhci_devev.c): HcdDevRetryReplay, HcdTraceLocked,
 * HcdTrace, HcdTraceCapture, HcdDevStopSettle. */
#include "xhci_devev.h"

/* hcd_inj.c and hcd_ctl.c's qemu half: the qemu flavour only, nothing in
 * release (design record 17 section 5; xhci_inj.h). */
#if defined(XHCI_FLAVOUR_QEMU)
NTSTATUS HcdCtlQemuReadDword(PHCD_CONTROLLER hc, PCWSTR name, PULONG value);
NTSTATUS HcdCtlQemuReadMachineDword(PCWSTR name, PULONG value);
VOID HcdInjStart(PHCD_CONTROLLER hc);
VOID HcdInjReaderStart(PHCD_CONTROLLER hc);
VOID HcdInjReaderStop(PHCD_CONTROLLER hc);
/* Task 50.30 step 3 (design record 17 section 4.15.16 E): fault 2D's
 * step, once a turn of the controller thread (hcdPoll, beside
 * HcdMsg4Look); and the bracket of every real request that could overlap
 * it (hcd_pnp.c, hcd_power.c): entered at the dispatch's entry with the
 * request's kind (HCD_INJ_REAL_*), `terminal` for a stop, a surprise
 * removal, a removal or a START of a started controller, and left where
 * the driver's own handling of it ends. */
VOID HcdInjExercise(PHCD_CONTROLLER hc);
VOID HcdInjRealEnter(PHCD_CONTROLLER hc, ULONG kind, ULONG terminal);
VOID HcdInjRealLeave(PHCD_CONTROLLER hc);
/* The kinds noted by qemu.inj.qstop.real: a PnP minor as itself, below
 * these. */
#define HCD_INJ_REAL_DEVICE  0x40UL  /* | the device power state      */
#define HCD_INJ_REAL_SYSTEM  0x50UL  /* | the system power state      */
#define HCD_INJ_REAL_DIRECT  0x60UL  /* the power work item's direct   */
#define HCD_INJ_REAL_SHUT    0x61UL  /* ... and its shutdown branch    */
/* Task 50.20: fault 33 read at the controller's start. */
VOID HcdInjStreamStart(PHCD_CONTROLLER hc);
ULONG HcdInjPswStep(PHCD_CONTROLLER hc);
#endif

/* hcd_cfg.c */
NTSTATUS HcdCfgQueue(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                     struct _HCD_DEVICE_PDO *pdo, PIRP irp);
/* The port reset's upcalls' bodies (design record 0060, section 17.3),
 * which rdcu_hcd_csvc.c's RdcuSvcDevReset* call, and a pipe's endpoint
 * descriptor in the configuration RdcuDevInfo gives. IRQL: PASSIVE_LEVEL,
 * the controller thread. */
ULONG HcdCfgPipeOffset(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                       const RDCU_DEV_INFO *info, struct _HCD_PIPE *pipe,
                       PULONG offset);
VOID HcdCfgResetBegin(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                      RDCU_DEV *rdev);
RDCU_STATUS HcdCfgResetRestore(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                               RDCU_DEV *rdev);
VOID HcdCfgResetEnd(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                    RDCU_STATUS status);
/* The shutdown latch's flush of the queued commands (37.3, record 13
 * section 5.8); returns how many it completed. IRQL: PASSIVE_LEVEL, the
 * power gate held. */
ULONG HcdCfgShutFlush(PHCD_CONTROLLER hc);

/* hcd_pdo.c */
/* Design record 0060, step W5 (section 7): the presentation's host side,
 * which the contract's upcalls rest on (rdcu_hcd_csvc.c: RdcuSvcDevPresent,
 * RdcuSvcDevAbsent, RdcuSvcDevAbsentDone, RdcuSvcDevRefunction,
 * RdcuSvcDevDormantAll); the core calls them by the contract's names alone,
 * the interim names being the adapter's. None writes the device record's
 * presence word or group (Presented, PdoGroup), the core's. HcdPdoPresent answers HCD_PRESENT_MADE when it presented the
 * device (PDOs made and listed, or a dormant group revived),
 * HCD_PRESENT_DEFERRED when it presented nothing and the device stays
 * enumerated (sent back to USB 2.0, its hold queued), HCD_PRESENT_FAILED
 * otherwise; `handle` and `generation` are the device's handle and its
 * presentation's generation. HcdPdoAbsent answers the PDO group the
 * withdrawal waits on, 0 for none; HcdPdoGroupHeld whether a PDO of that
 * group still holds its port. Thread only (the presentation, the absence,
 * the refunction, the dormant keep), PASSIVE_LEVEL, no lock held;
 * HcdPdoGroupHeld <= DISPATCH_LEVEL, PdoListLock not held. */
#define HCD_PRESENT_MADE        0UL
#define HCD_PRESENT_DEFERRED    1UL
#define HCD_PRESENT_FAILED      2UL
ULONG HcdPdoPresent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev, RDCU_DEV *handle,
                    ULONG generation);
ULONG HcdPdoAbsent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdPdoDormantAll(PHCD_CONTROLLER hc);
ULONG HcdPdoGroupHeld(PHCD_CONTROLLER hc, ULONG serial);
ULONG HcdPdoRefunction(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
/* The device's first PDO (DevPdoKey, DevPdoObj), NULL when it has none: what the
 * record's host part answered as Pdo before the adapter laid it out.
 * IRQL: any up to DISPATCH_LEVEL; takes no lock; the caller reads it
 * where it read the host part's Pdo before (the thread, or a hold that
 * keeps the device's PDOs listed). */
PDEVICE_OBJECT HcdDevicePdoOf(PHCD_USB_DEVICE dev);
/* A departed device's class driver records let go (rdcu_hcd_io.c, design
 * record 0060, step W4), called by HcdPdoAbsent. IRQL: <= DISPATCH_LEVEL;
 * takes the controller lock. */
VOID HcdIoTeleDeparted(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
PDEVICE_RELATIONS HcdDevicePdoRelations(PHCD_CONTROLLER hc,
                                        PDEVICE_RELATIONS old, ULONG parent);
VOID HcdRelationsGiveBack(PDEVICE_RELATIONS old);
VOID HcdDevicePdoReleaseAll(PHCD_CONTROLLER hc);
ULONG HcdDevicePdoLetGo(PHCD_CONTROLLER hc, ULONG hubSerial);
ULONG HcdDevicePdoRepresent(PHCD_CONTROLLER hc, ULONG hubSerial);
ULONG HcdDevicePdoRepresentAsk(PHCD_CONTROLLER hc, ULONG parentSerial);
VOID HcdPdoRetireInit(VOID);
VOID HcdSerialInit(VOID);
/* Task 49.34 (design record 20 section 4.3.4, M4): whether no other device
 * record's listed PDO group, on any controller of this driver, carries
 * dev's vendor and product id and its serial as read. HcdSerialHold takes
 * hcdSerialLock and leaves it held, for a reopening made under it (the
 * order hcdSerialLock, then the controller lock), released by
 * HcdSerialUnhold; HcdSerialUnique takes and releases it. Neither with a
 * PdoListLock or the controller lock held. IRQL: <= DISPATCH_LEVEL. */
ULONG HcdSerialHold(PHCD_USB_DEVICE dev, PKIRQL serialIrql);
VOID HcdSerialUnhold(KIRQL serialIrql);
ULONG HcdSerialUnique(PHCD_USB_DEVICE dev);
VOID HcdSerialControllerAdd(PHCD_CONTROLLER hc);
VOID HcdSerialControllerRemove(PHCD_CONTROLLER hc);
/* Design record 0058 (rdcu_hcd_pdo.c): the match of the system disk's PDO
 * `target` over every live device PDO's kept list, under hcdSerialLock and
 * each controller's PdoListLock in turn (`m` a RDCU_USTOR_MATCH,
 * rdcu_ustor.h); and a PDO's kept list dropped, its references released.
 * Neither with a spin lock held. IRQL: PASSIVE_LEVEL. */
VOID HcdUstorMatchAll(PDEVICE_OBJECT target, PVOID m);
VOID HcdUstorListDrop(struct _HCD_DEVICE_PDO *pdo);
/* rdcu_hcd_ustor.c (design record 0058): the image's state at
 * DriverEntry; a controller's successful start and its removal (after
 * HcdSerialControllerRemove); the shutdown device's IRP; the image's unload
 * (its thread joined). IRQL: PASSIVE_LEVEL, no lock held. */
VOID HcdUstorInit(PDRIVER_OBJECT driver);
ULONG HcdUstorSystemFits(VOID);
VOID HcdUstorControllerStart(PHCD_CONTROLLER hc);
VOID HcdUstorControllerRemove(PHCD_CONTROLLER hc);
NTSTATUS HcdUstorDispatch(PIRP irp);
VOID HcdUstorUnload(VOID);
ULONG HcdPdoRetire(PDEVICE_OBJECT obj);
VOID HcdPdoReapRetired(VOID);
NTSTATUS HcdDevicePdoPnp(PHCD_DEVICE_PDO pdo, PIRP irp);
NTSTATUS HcdDevicePdoPower(PHCD_DEVICE_PDO pdo, PIRP irp);

/* hcd_urb.c */
NTSTATUS HcdDevicePdoInternalIoctl(PHCD_DEVICE_PDO pdo, PIRP irp);
NTSTATUS HcdCompositePdoInternalIoctl(PHCD_DEVICE_PDO pdo, PIRP irp);
VOID HcdCompositeForget(PHCD_DEVICE_PDO pdo);
VOID HcdCompositeSelectDown(PDEVICE_OBJECT lower, PHCD_DEVICE_PDO parent,
                            ULONG unconfigure);
PHCD_COMP_RECORD HcdCompRecordRef(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdCompRecordRelease(PHCD_COMP_RECORD rec);
LONG HcdUrbIoRequest(PVOID urb, PHCD_IO_REQUEST req);
ULONG HcdUrbIsUsbdiQuery(const GUID *guid);
NTSTATUS HcdUrbQueryInterface(PHCD_DEVICE_PDO pdo, PIRP irp);
ULONG HcdUrbIsUsbdxQuery(const GUID *guid);
/* Task 49.45: the frees refused as not the bus's, image-wide (the door's
 * UsbdxForeignFrees word). IRQL: any. */
ULONG HcdUrbUsbdxForeignFrees(VOID);
NTSTATUS HcdUrbQueryUsbdx(PHCD_DEVICE_PDO pdo, PIRP irp);
VOID HcdUrbIdleDrain(PHCD_DEVICE_PDO pdo);
VOID HcdUrbBusifRelease(PHCD_DEVICE_PDO pdo);
VOID HcdUrbInit(VOID);
/* IOCTL_RDCU_STREAMS_EXT's declarations (design record 0011, section 9,
 * items 1 and 2), for rdcu_hcd_cfg.c's thread. IRQL: <= DISPATCH_LEVEL;
 * no spin lock held on entry: each takes the controller lock inside. */
ULONG HcdStreamsDeclTake(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo,
                         PHCD_USB_DEVICE dev, PVOID handle);
VOID HcdStreamsDeclDrop(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo,
                        PHCD_USB_DEVICE dev, ULONG config, ULONG served,
                        ULONG iface);

/* hcd_io.c */
NTSTATUS HcdIoSubmit(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                     struct _HCD_DEVICE_PDO *pdo, PIRP irp, PVOID urb,
                     const HCD_IO_REQUEST *req, ULONG pumpCandidate,
                     const XHCI_XSTAT_STAMP *dispatch);
VOID HcdIoCancelPdo(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                    struct _HCD_DEVICE_PDO *pdo);
/* Design record 0060, step W4: the transfer object's objects at AddDevice;
 * the transfer a record's Client is, or NULL for one not this driver's; a
 * device's gate around the thread's service of its slow IRPs, and the
 * pipe's own transfers latched cancelled before its abort (hcd_cfg.c);
 * whether a device has URBs alive (the Bulk-Only keep). The completion
 * pass (HcdIoDeferred) is the adapter's (rdc-usb-core's xhci_adapt.c). */
VOID HcdIoInitObjects(PHCD_CONTROLLER hc);
PHCD_URB_XFER HcdIoUxOfClient(RDCU_XFER *t);
#define HCD_IO_UX_MEASURED(u) \
    ((u)->Controller->PerfEnabled && (u)->PipeType == XHCI_PIPE_XFER_BULK && \
     !(u)->Control && !(u)->Isoch)
HCD_PERF_URB *HcdIoUxPerf(PHCD_URB_XFER u);
#if defined(_M_AMD64)
VOID HcdIoUxReleaseKeptWork(PHCD_CONTROLLER hc);
#endif
VOID HcdIoGateClose(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdIoGateOpen(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdIoPipeLatch(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev, PHCD_PIPE pipe);
ULONG HcdIoUrbsIdle(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
/* The map's half of a piece (hcd_dma.c): its pages ready, the piece is
 * submitted. IRQL: DISPATCH_LEVEL, no lock held. */
VOID HcdIoUxMapped(PHCD_URB_XFER u, ULONG ok);
/* Every child PDO's held requests released at an unproven stop (formerly
 * HcdIoParkCloseAll, which the adapter answers 0 for a contract host). */
ULONG HcdIoParkReleaseAll(PHCD_CONTROLLER hc);
VOID HcdIoDeferred(PHCD_CONTROLLER hc);
/* The pipe engine is rdc-usb-core's, taking the core's state
 * (xhci_xferio.c): HcdIoDrainPipe, HcdIoPipeRelease, HcdIoPipePause,
 * HcdIoPipeResume, HcdIoPipeUnpauseLocked, HcdIoPipePauseLocked,
 * HcdIoPipeCancelAll, HcdIoPipeMarkAll, HcdIoPipeWaitCancelled,
 * HcdIoPipeWaitCancelledFor, HcdIoMapped, HcdIoRetired, HcdIoRemoved,
 * HcdIoRefillFlush, HcdIoWideStop, HcdIoTruncating, HcdIoDeviceDrain,
 * HcdIoShutFlush, HcdIoWaitPipe; and the calls it makes to this host. */
#include "xhci_xferio.h"
NTSTATUS HcdIoRefuseLater(struct _HCD_DEVICE_PDO *pdo, PIRP irp, PVOID urb,
                          LONG usbd);
VOID HcdIoRefusedInit(struct _HCD_DEVICE_PDO *pdo);
/* `kind` XHCI_PARK_KIND_* (xhci_pipe.h); `contained` the controller's
 * containment as the caller read it under the controller lock before the
 * call (task 50.28, design record 13 section 10.5.3, point 5). */
ULONG HcdIoPark(struct _HCD_DEVICE_PDO *pdo, PIRP irp, PVOID urb,
                PVOID handle, PVOID endpoint, ULONG kind, ULONG contained);
/* Task 50.28 (record 13 section 10.5.3, point 6, steps 4 and 5): at a
 * PDO's report, once PnP has been asked, mark it and claim the drain's
 * holds onto `mine`, counting in *left those it leaves held; then complete
 * them, no lock held. */
ULONG HcdIoGoneClaim(struct _HCD_DEVICE_PDO *pdo, ULONG contained,
                     PLIST_ENTRY mine, PULONG left);
ULONG HcdIoGoneFinish(PLIST_ENTRY mine);
/* Section 10.5.3's isochronous fallback (point 8): 1 keeps a departed
 * device's isochronous requests held on 2000 and later too. Off. */
#define HCD_UNPLUG_ISO_KEEP 0UL
ULONG HcdIoParkedRelease(struct _HCD_DEVICE_PDO *pdo, ULONG aborted);
ULONG HcdIoIsoRelease(struct _HCD_DEVICE_PDO *pdo);
/* HcdIoPark's endpoint for a request whose endpoint cannot be named any
 * more (35-T.6): an abort of any pipe of the PDO covers it. */
#define HCD_IO_ENDPOINT_ANY ((PVOID)(ULONG_PTR)1)
NTSTATUS HcdIoHoldUnreadable(struct _HCD_DEVICE_PDO *pdo, PIRP irp,
                             PVOID urb, PVOID handle, PVOID endpoint);
VOID HcdIoStamp(struct _HCD_DEVICE_PDO *pdo, PIRP irp);
VOID HcdIoAbortMark(struct _HCD_DEVICE_PDO *pdo, PIRP abortIrp,
                    PVOID handle, ULONG known);
VOID HcdIoRefusedDrain(struct _HCD_DEVICE_PDO *pdo);
VOID HcdIoIsoRefused(PVOID urb, LONG usbd);

/* hcd_dma.c */
NTSTATUS HcdDmaOpen(PHCD_CONTROLLER hc);
VOID HcdDmaAdapterClose(PHCD_CONTROLLER hc);
VOID HcdDmaInitObjects(PHCD_CONTROLLER hc);
/* The map pump (design record 13 section 11.3; design record 0060, section
 * 6.2): a transfer's piece queued for its map registers, its pages made
 * into the transfer's page list, or a bounce block where they do not fit;
 * HcdIoUxMapped follows. The piece's end gives them back (HcdDmaUxUnmap).
 * IRQL: <= DISPATCH_LEVEL, no lock held. */
VOID HcdDmaUxQueue(PHCD_CONTROLLER hc, PHCD_URB_XFER u);
VOID HcdDmaUxUnmap(PHCD_CONTROLLER hc, PHCD_URB_XFER u);
#define HCD_MAP_PHASE_IDLE      0UL     /* no channel request outstanding  */
#define HCD_MAP_PHASE_ASKED     1UL     /* asked, its routine not entered  */
#define HCD_MAP_PHASE_ROUTINE   2UL     /* entered, its release DPC owed   */
VOID HcdDmaMapKick(PHCD_CONTROLLER hc);
VOID HcdDmaMapDrain(PHCD_CONTROLLER hc);
VOID HcdDmaWideAccount(PHCD_CONTROLLER hc);
/* Every common buffer after the controller's block: charged to the boot
 * ledger first, checked whole below 4 GB, NULL when either refuses; freed,
 * or kept and its charge turned kept while the controller may still be
 * mastering (CommonBufferPinned). HcdDmaBlockKeep keeps one a caller
 * cannot free. IRQL: PASSIVE_LEVEL. */
PVOID HcdDmaBlockAlloc(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR *pa);
VOID HcdDmaBlockFree(PHCD_CONTROLLER hc, ULONG bytes, RDCU_DEVADDR pa,
                      PVOID va);
VOID HcdDmaBlockKeep(PHCD_CONTROLLER hc, ULONG bytes);
/* The contract's DMA blocks still in the register at the release, kept for
 * the run and charged kept once (rdcu_hcd_csvc.c). IRQL: PASSIVE_LEVEL. */
BOOLEAN HcdDmaBlocksRelease(PHCD_CONTROLLER hc);
/* The boot ledger (Q-STG.3; record 13 section 11.11.6), from DriverEntry:
 * the image's share, joined to the boot's ledger at its first controller's
 * start (design record 0001, section 6.6). IRQL: PASSIVE_LEVEL. */
VOID HcdDmaLedgerInit(PDRIVER_OBJECT driver);
/* The requests the boot ledger's device gets: an open from kernel mode,
 * its close and cleanup. IRQL: PASSIVE_LEVEL. No lock held. */
NTSTATUS HcdDmaLedgerDispatch(PIRP irp);
/* The image kept for the boot (DriverUnload cleared under the ledger's
 * lock): mode 4's refusal table outlives every device object (design
 * record 15 section 4.5.4). IRQL: <= DISPATCH_LEVEL. */
VOID HcdDmaKeepImage(VOID);

/* hcd_msg4.c: XhciInterruptMode 4's lifetime, common to both systems
 * (design record 15 sections 4.5.3 to 4.5.9 and 4.5.16). */
/* Msg4Lost's causes (section 4.5.9). */
#define HCD_MSG4_LOST_NONE          0L
#define HCD_MSG4_LOST_BRAKED        1L
#define HCD_MSG4_LOST_STRANDED      2L
#define HCD_MSG4_LOST_REARM         3L
#define HCD_MSG4_LOST_RECONNECT     4L
/* Statuses of this driver's own, kept in Msg4Status beside the library's
 * (0 to 14): the quiet step's refusal (the step in 7:0),
 * the function's location not established (the matches in 7:0), and a
 * system this build does not connect. */
#define HCD_MSG4_ST_QUIET           0x0100UL
#define HCD_MSG4_ST_LOCATION        0x0200UL
#define HCD_MSG4_ST_NOT_BUILT       0x0300UL
#define HCD_MSG4_ST_READY           0x0400UL    /* the flag could not be set */
/* IRQL: PASSIVE_LEVEL, DriverEntry. */
VOID HcdMsg4Init(VOID);
/* The system class (XHCI_MSG4_SYS_*). IRQL: PASSIVE_LEVEL. */
ULONG HcdMsg4SystemClass(VOID);
/* Whether the refusal table refuses this function's start, any mode;
 * reads the location only when the table holds something. IRQL:
 * PASSIVE_LEVEL. */
ULONG HcdMsg4StartRefused(PHCD_CONTROLLER hc);
/* The connection at the start, from hcdConnect: the quiet step, the
 * seam's connect, the outcome. IRQL: PASSIVE_LEVEL. */
NTSTATUS HcdMsg4Connect(PHCD_CONTROLLER hc);
/* The saved NT 5 mode-4 notes after the extension reset. IRQL: PASSIVE_LEVEL. */
VOID HcdMsg4NoteStart(PHCD_CONTROLLER hc);
/* Whether a mode-4 connection is live on this controller. IRQL: any. */
ULONG HcdMsg4Live(PHCD_CONTROLLER hc);
/* The readiness flag set (and the bar lifted, XHCI_EXT_FLAG_INTERRUPTS
 * set) or cleared (and the bar set, the flag cleared), under the ISR's
 * exclusion. IRQL: PASSIVE_LEVEL. */
ULONG HcdMsg4Open(PHCD_CONTROLLER hc);
VOID HcdMsg4Close(PHCD_CONTROLLER hc);
/* Every start's reset of the lifetime's state, whatever the mode, before
 * anything reads it; and the judge's fresh count at an in-place recovery.
 * IRQL: PASSIVE_LEVEL. */
VOID HcdMsg4StartReset(PHCD_CONTROLLER hc);
/* The start's No Op by interrupt, after the interrupter is on and before
 * the thread runs: STATUS_SUCCESS or the start refused (reason 31).
 * IRQL: PASSIVE_LEVEL. */
NTSTATUS HcdMsg4NoOpSeen(PHCD_CONTROLLER hc);
/* A start refused after the connect with a status of this driver's own:
 * the delivery none, the reason and the status published as every
 * refusal's are. IRQL: PASSIVE_LEVEL. */
NTSTATUS HcdMsg4RefuseStart(PHCD_CONTROLLER hc, ULONG reason, ULONG status);
/* The release (section 4.5.4 and 4.5.7), from hcdRelease before the DPC
 * drain: the flag cleared, the disconnect, the quarantine or the
 * no-hardware form, the refusal table. IRQL: PASSIVE_LEVEL. */
VOID HcdMsg4Release(PHCD_CONTROLLER hc);
/* The D0 step (power work item, the power gate held): the re-arm, then
 * the flag and the interrupter's flag for the resume; 1 when it failed
 * and the connection is lost. IRQL: PASSIVE_LEVEL. */
ULONG HcdMsg4Resume(PHCD_CONTROLLER hc);
/* The way to D3: the flag cleared, the bar set (causes masked by the
 * suspend). IRQL: <= DISPATCH_LEVEL on NT, PASSIVE on 98 SE and ME. */
VOID HcdMsg4Suspend(PHCD_CONTROLLER hc);
/* A connection lost while running (section 4.5.4): the latch, up to
 * DISPATCH_LEVEL, under no lock of the caller's; the thread's half at
 * PASSIVE_LEVEL from the controller thread. */
VOID HcdMsg4LostLatch(PHCD_CONTROLLER hc, LONG cause);
VOID HcdMsg4LostThread(PHCD_CONTROLLER hc);
/* The watchdog (section 4.5.6): the backstop's caller asks whether the
 * judge watches this controller now (controller lock held), and reports
 * a stranded drain; the DPC reports a drain's events; the tick asks the
 * judge's deadline. IRQL: DISPATCH_LEVEL. */
ULONG HcdMsg4WatchedLocked(PHCD_CONTROLLER hc);
ULONG HcdMsg4ServedLocked(PHCD_CONTROLLER hc);
VOID HcdMsg4Gone(PHCD_CONTROLLER hc, ULONG surprise);
/* hcd_ctl.c: the routine the seam's trampoline calls, message 0 only,
 * gated by the readiness flag (section 4.5.5); the capability read; the
 * function's location (NT: the properties; 98 SE and ME: the match walk).
 * IRQL: the routine at its delivery's; the others PASSIVE_LEVEL. */
BOOLEAN HcdCtlMsg4Isr(PHCD_CONTROLLER hc, ULONG messageId);
ULONG HcdCtlMsgCapability(PHCD_CONTROLLER hc);
ULONG HcdCtlMsg4Location(PHCD_CONTROLLER hc, PULONG bdf, PULONG matches);
typedef enum {
    HcdBmeRefuse,
    HcdBmeRepair,
    HcdBmeRepairOrContinue
} HCD_BME_MODE;
/* IRQL: PASSIVE_LEVEL. Door or power gate held, no spin lock. */
NTSTATUS HcdBmeCheck(PHCD_CONTROLLER hc, PULONG refused, HCD_BME_MODE mode);
VOID HcdBmeNotes(PHCD_CONTROLLER hc);
ULONG HcdCtlLineShared(PHCD_CONTROLLER hc, PULONG bdf, PULONG id,
                       PULONG functions);
/* hcd_msg4.c for the seam: the refusal table's entry with the image kept,
 * and Bus Master Enable cleared before a quarantine. IRQL:
 * PASSIVE_LEVEL. */
VOID HcdMsg4EnterRefusal(PHCD_CONTROLLER hc);
/* NT 5's query-stop and its cancel (section 4.5.4), from hcd_pnp.c in the
 * PnP IRP's thread; the controller thread's brake look (section 4.5.6);
 * the DPC's latch of strategy 1's brake; whether Windows is to be told the
 * device failed. IRQL: PASSIVE_LEVEL but HcdMsg4DpcBrake (DISPATCH). */
NTSTATUS HcdMsg4QueryStop(PHCD_CONTROLLER hc);
VOID HcdMsg4CancelStop(PHCD_CONTROLLER hc);
VOID HcdMsg4Look(PHCD_CONTROLLER hc);
VOID HcdMsg4DpcBrake(PHCD_CONTROLLER hc);
ULONG HcdMsg4Failed(PHCD_CONTROLLER hc);
/* Task 50.4 (section 4.5.20): XhciMode4Refusal written for a start mode 4
 * refused, cleared by any other start; NT only. From HcdStartController
 * after the start, outside the door gate. IRQL: PASSIVE_LEVEL. */
VOID HcdMsg4RecordStart(PHCD_CONTROLLER hc, NTSTATUS status);
/* Design record 0261: the start-failure record, RdcUsbStartFailure, in
 * the controller's driver key: written for a start that failed, with
 * hc->SfrStep and its codes, and rewritten as cleared for a start that
 * succeeded where a failure record is there. IRQL: PASSIVE_LEVEL, the PnP
 * start's thread, before the IRP completes; no lock held (registry
 * calls). */
VOID HcdCtlSfrRecord(PHCD_CONTROLLER hc, NTSTATUS status);
/* hcd_msgnt.c: msi4nt's seam, 2000 to XP x64 (sections 4.5.3, 4.5.4 and
 * 4.5.21; HcdMsgNtEnd from DriverUnload alone). Each returns an
 * MSGIRQ_STATUS_* value (or HCD_MSG4_ST_*). IRQL: PASSIVE_LEVEL, but
 * HcdMsgNtSync (<= DISPATCH_LEVEL). */
VOID HcdMsgNtInit(PUNICODE_STRING registryPath);
/* A kernel routine by name through the helper's routine service, under
 * the library's lock, for the port switchover's guard (task 50.34); NULL
 * where the helper does not answer. IRQL: PASSIVE_LEVEL. */
PVOID HcdMsgNtFindRoutine(PHCD_CONTROLLER hc, PCWSTR name);
ULONG HcdMsgNtConnect(PHCD_CONTROLLER hc, ULONG reconnect, PULONG reason);
ULONG HcdMsgNtSync(PHCD_CONTROLLER hc, LONG ready);
ULONG HcdMsgNtReArm(PHCD_CONTROLLER hc);
ULONG HcdMsgNtDisconnect(PHCD_CONTROLLER hc, ULONG flags, ULONG injectBit);
VOID HcdMsgNtRelease(PHCD_CONTROLLER hc, ULONG silent);
VOID HcdMsgNtReleaseClaim(PHCD_CONTROLLER hc);
ULONG HcdMsgNtLook(PHCD_CONTROLLER hc);
VOID HcdMsgNtReportFailed(PHCD_CONTROLLER hc);
VOID HcdMsgNtEnd(VOID);
/* hcd_stage.c (task 48.33; design record 13 section 11.11) */
/* The qemu flavour's switches (exempt from the registry rule):
 * XhciQemuStagePool, the shared pool's slabs at most (absent: the
 * value's); XhciQemuStageFault, bit 0 every stop's quiesce reported not
 * proven, bits 15:8 window mappings failed (255 all of them);
 * XhciQemuStageMapProbe, the first window copy first maps its span through
 * that many window MDLs of the probe's own without unmapping, stopping at
 * the first failure, reports the count on the 0xE9 channel and unmaps them
 * (at most the cap below); XhciQemuStageFault bit 1, on Windows 98 and ME
 * only, an MDL's copy through a window even when the MDL has a system
 * address, so that MmMapLockedPages and the probe are reached there. */
#define HCD_STAGE_QEMU_PROBE_MAX 0x8000UL
#define HCD_STAGE_QEMU_UNPROVEN  0x00000001UL
#define HCD_STAGE_QEMU_WINDOW98  0x00000002UL
/* Bit 3, the per-request log. */
#define HCD_STAGE_QEMU_URBLOG    0x00000008UL
/* Task 50.28 (record 13 section 10.5.3, point 11), the qemu flavour only:
 * bit 4 waits HCD_STAGE_QEMU_ABORT_GAP_MS between a departed PDO's abort
 * mark and its release (at PASSIVE_LEVEL), bit 5 HCD_STAGE_QEMU_SWEEP_GAP_MS
 * between a report's relations request and its claim, so a leg can land an
 * abort, a cancel, a closing or a drain between them. */
#define HCD_STAGE_QEMU_ABORTGAP  0x00000010UL
#define HCD_STAGE_QEMU_SWEEPGAP  0x00000020UL
#define HCD_STAGE_QEMU_ABORT_GAP_MS 500UL
#define HCD_STAGE_QEMU_SWEEP_GAP_MS 3000UL
/* Task 50.28, the qemu flavour only, so a leg can choose the interleaving
 * rather than wait for it: bit 6 makes bit 4's delay
 * HCD_STAGE_QEMU_ABORT_LONG_MS, longer than bit 5's, so an abort that lands
 * in a report's delay is still between its mark and its release when the
 * claim runs; bit 7 makes bit 5's delay HCD_STAGE_QEMU_SWEEP_LONG_MS,
 * longer than a storage client's own time-out, so the client's cancel of a
 * held request lands between the relations request and the claim. Bit 20:
 * an invalidation's drop (hcd_enum.c, hcdInvalidate) does not drain every
 * device first, so each device's requests reach their hold only after its
 * report - at its record's free, after the claim marked the PDO; with bit
 * 21 too, between its relations request and its claim instead. HCRST has
 * taken every slot by then, so no drain there is earlier than the
 * hardware's release. */
#define HCD_STAGE_QEMU_ABORTLONG 0x00000040UL
#define HCD_STAGE_QEMU_SWEEPLONG 0x00000080UL
#define HCD_STAGE_QEMU_ABORT_LONG_MS 6000UL
#define HCD_STAGE_QEMU_SWEEP_LONG_MS 75000UL
/* Bit 20, HCD_STAGE_QEMU_DRAINLATE, is rdc-usb-core's (its
 * xhci_enumctl.h): the invalidation that reads it moved there. */
/* Bit 22: a report records an every-pipe abort horizon on each PDO it
 * reports, after the relations request and before bit 5's delay - as an
 * ABORT_PIPE whose handle cannot be placed records one (HcdIoAbortMark) -
 * and once the claim has run releases what that horizon covers
 * (HcdIoParkedRelease), as that abort's release would: a claim made after
 * a horizon, for a system whose clients send no abort in that window. */
#define HCD_STAGE_QEMU_ABORTFORCE 0x00400000UL
VOID HcdStageInitObjects(PHCD_CONTROLLER hc);
NTSTATUS HcdStageOpen(PHCD_CONTROLLER hc);
VOID HcdStageClose(PHCD_CONTROLLER hc);
/* A client MDL's system address, mapped into the MDL by the rules of the
 * staging windows' own mapping where it has none; NULL when it will not
 * map (design record 0060, step W4: a bounce block's copies). IRQL:
 * <= DISPATCH_LEVEL, no lock held. */
PUCHAR HcdStageMdlVa(PHCD_CONTROLLER hc, PMDL mdl);
/* Staging's admission, pool and pipes are rdc-usb-core's, taking the
 * core's state (xhci_staging.c): HcdStageCloseAdmission, HcdStagePipeOpen,
 * HcdStagePipeClose, HcdStageStreamsOpen, HcdStageStreamsClose,
 * HcdStageMulti, HcdStageSubmit, HcdStageIsoFill, HcdStageComplete,
 * HcdStageCancelLocked, HcdStagePublishedLocked. */
#include "xhci_staging.h"
VOID HcdStageNotes(PHCD_CONTROLLER hc);

/* hcd_svc.c (the services themselves are in hcd_svc.h) */
VOID HcdRelativeMs(PLARGE_INTEGER due, ULONG milliseconds);
/* hcd_ctl.c (task 50.27): a new thread's object from its handle on NT, the
 * reference retried until had (fail-closed: never given up), `label`
 * logged at the first failure, the handle closed; the failed attempts.
 * `inject` names the qemu flavour's forcing value (ignored otherwise).
 * IRQL: PASSIVE_LEVEL, the creator. */
ULONG HcdThreadReference(PHCD_CONTROLLER hc, HANDLE handle, PVOID *object,
                         const char *label, PCWSTR inject);
NTSTATUS HcdWaitYield(PKEVENT event, PLARGE_INTEGER due);
/* 0 waits until satisfied; a gate's bound, in unsatisfied returns. */
ULONG HcdWaitEvent(PKEVENT event, ULONG bound);
#define HCD_PNP_WAIT_SLICE_MS 100UL
ULONG HcdWaitEventBounded(PKEVENT event, ULONG ms, const char *trace);

#if defined(_M_IX86)
/* hcd_ctl.c (record 15 section 4.5.22): a thread's end on 98 SE and ME,
 * the event set (KeSetEvent) or the flag set to 1 (InterlockedExchange),
 * exactly one given, by a call chained into PsTerminateSystemThread, so
 * that nothing of the image runs after the signal. `who` names the thread
 * in the qemu flavour's trace. Never returns. IRQL: PASSIVE_LEVEL, the
 * ending thread. */
#define HCD_END9X_CONTROLLER    1UL
#define HCD_END9X_CALLBACK      2UL
#define HCD_END9X_WORKER        3UL
#define HCD_END9X_SHUT          5UL     /* design record 0060, section 18 */
#if defined(XHCI_FLAVOUR_QEMU)
#define HCD_END9X_READER        4UL     /* task 50.38, hcd_inj.c */
#endif
VOID HcdThreadEnd9x(ULONG who, PKEVENT event, PLONG flag);
#endif
#define HCD_GATE_WAIT_BOUND 100UL
VOID HcdTimersInit(PHCD_CONTROLLER hc);
VOID HcdTimersDrain(PHCD_CONTROLLER hc);
VOID HcdTimersEnd(PHCD_CONTROLLER hc);
VOID HcdTimersOpen(PHCD_CONTROLLER hc);
ULONG HcdTolNow(PHCD_CONTROLLER hc);
/* hcd_retry.c (task 50.31, design record 38): a controller stopped after
 * repeated failures, tried again. Each function says its context. The
 * entries that reach the extension alone are rdc-usb-core's, declared in
 * xhci_retryctl.h (roadmap task 2.11). */
ULONG HcdRetryResumeLatched(PHCD_CONTROLLER hc);

/* hcd_door.c */
VOID HcdDoorInit(VOID);
VOID HcdDoorGateEnter(PHCD_CONTROLLER hc);
VOID HcdDoorGateLeave(PHCD_CONTROLLER hc);
VOID HcdDoorControllerStart(PHCD_CONTROLLER hc);
/* Design record 0261, section 3: on Windows 98 SE and ME, the door's
 * names after a start that failed, so the USB Tree can read the log.
 * IRQL: PASSIVE_LEVEL; no lock held. */
VOID HcdDoorControllerFailed(PHCD_CONTROLLER hc);
VOID HcdDoorControllerStop(PHCD_CONTROLLER hc);
/* hcd_acpi.c (task 46.21; design record 13 section 8.13): HcdAcpiInit at
 * AddDevice; HcdAcpiForget at the stop, surprise removal and removal;
 * HcdAcpiRequest for IOCTL_RDCU_ACPI at PASSIVE_LEVEL. */
VOID HcdAcpiInit(PHCD_CONTROLLER hc);
VOID HcdAcpiForget(PHCD_CONTROLLER hc);
VOID HcdAcpiOpen(PHCD_CONTROLLER hc);
NTSTATUS HcdAcpiRequest(PHCD_CONTROLLER hc, PUCHAR buf, ULONG inLen,
                        ULONG outLen, PULONG_PTR info);
VOID HcdDoorControllerRemove(PHCD_CONTROLLER hc);
VOID HcdDoorRootHubStart(PHCD_ROOTHUB_FDO fdo, PHCD_CONTROLLER hc);
VOID HcdDoorRootHubStop(PHCD_ROOTHUB_FDO fdo);
VOID HcdDoorRootHubRemove(PHCD_ROOTHUB_FDO fdo, PHCD_CONTROLLER hc);
NTSTATUS HcdDoorCreateClose(PIRP irp);
NTSTATUS HcdDoorControllerIoctl(PHCD_CONTROLLER hc, PIRP irp);
NTSTATUS HcdDoorRootHubIoctl(PHCD_CONTROLLER hc, PIRP irp, PLONG io,
                             PKEVENT ioDone);
VOID HcdDoorHubStart(PHCD_HUB_FDO fdo, PHCD_CONTROLLER hc);
VOID HcdDoorHubStop(PHCD_HUB_FDO fdo);
VOID HcdDoorHubRemove(PHCD_HUB_FDO fdo, PHCD_CONTROLLER hc);
NTSTATUS HcdDoorHubIoctl(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO hub, PIRP irp,
                         PLONG io, PKEVENT ioDone);
VOID HcdDoorService(PHCD_CONTROLLER hc, ULONG serve);
VOID HcdDoorReadRelease(PHCD_CONTROLLER hc);
VOID HcdDoorFlushDevice(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev);
VOID HcdDoorQueueInit(PHCD_CONTROLLER hc);
VOID HcdDoorQueueOpen(PHCD_CONTROLLER hc);
VOID HcdDoorQueueClose(PHCD_CONTROLLER hc);
VOID HcdDoorCleanup(PHCD_CONTROLLER hc, PIRP irp);
NTSTATUS HcdRootHubFdoCleanup(PHCD_ROOTHUB_FDO fdo, PIRP irp);
NTSTATUS HcdHubFdoCleanup(PHCD_HUB_FDO fdo, PIRP irp);
VOID HcdDoorDeviceStart(PHCD_DEVICE_PDO pdo);
VOID HcdDoorDeviceStop(PHCD_DEVICE_PDO pdo, ULONG release);
NTSTATUS HcdDoorDeviceWmi(PHCD_DEVICE_PDO pdo, PIRP irp);

/* hcd_hubfdo.c (task 33.4) */
NTSTATUS HcdHubAddDevice(PDRIVER_OBJECT driver, PDEVICE_OBJECT pdo);
NTSTATUS HcdHubFdoPnp(PHCD_HUB_FDO fdo, PIRP irp);
NTSTATUS HcdHubFdoPower(PHCD_HUB_FDO fdo, PIRP irp);
NTSTATUS HcdHubFdoDeviceControl(PHCD_HUB_FDO fdo, PIRP irp);
NTSTATUS HcdHubFdoSystemControl(PHCD_HUB_FDO fdo, PIRP irp);
/* hcd_log.c */
ULONG HcdLogFlush(PHCD_CONTROLLER hc, ULONG reason, ULONG counters);
VOID HcdCountersStart(PHCD_CONTROLLER hc);
VOID HcdCountersHostTrace(PHCD_CONTROLLER hc);

NTSTATUS HcdReadValueDword(PHCD_CONTROLLER hc, PCWSTR name, PULONG value);

/* hcd_quirk.c: Linux's xHCI controller quirks, the FDO's half (task 38.10,
 * design record 20). IRQL as each function's comment there says. The
 * entries that reach the extension's quirk state alone are rdc-usb-core's,
 * declared in xhci_quirkctl.h (roadmap task 2.11). */
VOID HcdQuirkAddDevice(PHCD_CONTROLLER hc);
ULONG HcdQuirkFilterAvoid(PHCD_CONTROLLER hc);
ULONG HcdQuirkMsiAvoid(PHCD_CONTROLLER hc, ULONG interruptMode);
VOID HcdQuirkStart(PHCD_CONTROLLER hc);
VOID HcdQuirkSuspend(PHCD_CONTROLLER hc);
ULONG HcdQuirkShutdown(PHCD_CONTROLLER hc);
VOID HcdQuirkShutdownFlush(PHCD_CONTROLLER hc);
VOID HcdQuirkFlushAck(PHCD_CONTROLLER hc, LONG ticket, ULONG emitted);

/* hcd_msi86.c: message-signalled interrupts' kernel half (design records
 * 15 section 4.3 and 18). */
#define HCD_MSI_ROUTINES_NONE       0UL     /* not looked for, or not NT 6 */
#define HCD_MSI_ROUTINES_SYSTEM     1UL     /* amd64: MmGetSystemRoutineAddress */
#define HCD_MSI_ROUTINES_HELPER     2UL     /* x86: the helper's answer    */
#define HCD_MSI_ROUTINES_NOT_FOUND  3UL     /* looked for, not found       */
#define HCD_MSI_ROUTINES_MSI4NT     4UL     /* mode 4: msi4nt's connection */
/* 5 belonged to an unreleased build and is not produced. */

#define HCD_MSI_FROM_NONE           0UL
#define HCD_MSI_FROM_ADDDEVICE      1UL
#define HCD_MSI_FROM_START          2UL

/* The x86 seam's routine types, WDK 7.1's (wdm.h), restated here because
 * the Windows 2000 DDK has none of them. */
#define HCD_CONNECT_LINE_BASED      2UL
#define HCD_CONNECT_MESSAGE_BASED   3UL

typedef BOOLEAN (NTAPI *HCD_MESSAGE_SERVICE_ROUTINE)(PKINTERRUPT Interrupt,
                                                     PVOID Context,
                                                     ULONG MessageId);

typedef struct _HCD_IO_CONNECT_MESSAGE_BASED {
    PDEVICE_OBJECT PhysicalDeviceObject;
    PVOID *ConnectionContext;
    HCD_MESSAGE_SERVICE_ROUTINE MessageServiceRoutine;
    PVOID ServiceContext;
    PKSPIN_LOCK SpinLock;
    KIRQL SynchronizeIrql;
    BOOLEAN FloatingSave;
    PKSERVICE_ROUTINE FallBackServiceRoutine;
} HCD_IO_CONNECT_MESSAGE_BASED;

/* IO_CONNECT_INTERRUPT_FULLY_SPECIFIED_PARAMETERS, the union's largest
 * member, so the whole union's size is WDK 7.1's. */
typedef struct _HCD_IO_CONNECT_FULLY_SPECIFIED {
    PDEVICE_OBJECT PhysicalDeviceObject;
    PKINTERRUPT *InterruptObject;
    PKSERVICE_ROUTINE ServiceRoutine;
    PVOID ServiceContext;
    PKSPIN_LOCK SpinLock;
    KIRQL SynchronizeIrql;
    BOOLEAN FloatingSave;
    BOOLEAN ShareVector;
    ULONG Vector;
    KIRQL Irql;
    KINTERRUPT_MODE InterruptMode;
    KAFFINITY ProcessorEnableMask;
    USHORT Group;
} HCD_IO_CONNECT_FULLY_SPECIFIED;

typedef struct _HCD_IO_CONNECT_PARAMETERS {
    ULONG Version;
    union {
        HCD_IO_CONNECT_FULLY_SPECIFIED FullySpecified;
        HCD_IO_CONNECT_MESSAGE_BASED MessageBased;
    } u;
} HCD_IO_CONNECT_PARAMETERS, *PHCD_IO_CONNECT_PARAMETERS;

typedef struct _HCD_IO_DISCONNECT_PARAMETERS {
    ULONG Version;
    PVOID ConnectionContext;
} HCD_IO_DISCONNECT_PARAMETERS, *PHCD_IO_DISCONNECT_PARAMETERS;

typedef struct _HCD_IO_MESSAGE_INFO_ENTRY {
    PHYSICAL_ADDRESS MessageAddress;
    KAFFINITY TargetProcessorSet;
    PKINTERRUPT InterruptObject;
    ULONG MessageData;
    ULONG Vector;
    KIRQL Irql;
    ULONG Mode;
    ULONG Polarity;
} HCD_IO_MESSAGE_INFO_ENTRY;

typedef struct _HCD_IO_MESSAGE_INFO {
    KIRQL UnifiedIrql;
    ULONG MessageCount;
    HCD_IO_MESSAGE_INFO_ENTRY MessageInfo[1];
} HCD_IO_MESSAGE_INFO, *PHCD_IO_MESSAGE_INFO;

typedef NTSTATUS (NTAPI *HCD_CONNECT_EX)(PHCD_IO_CONNECT_PARAMETERS p);
typedef VOID (NTAPI *HCD_DISCONNECT_EX)(PHCD_IO_DISCONNECT_PARAMETERS p);

VOID HcdMsiAddDevice(PHCD_CONTROLLER hc);
VOID HcdMsiStartValues(PHCD_CONTROLLER hc, ULONG modeFound, ULONG mode);
NTSTATUS HcdMsiFilter(PHCD_CONTROLLER hc, PIRP irp);
VOID HcdMsiStartLook(PHCD_CONTROLLER hc);
PVOID HcdHlprTimerRoutine(PHCD_CONTROLLER hc, ULONG look);
ULONG HcdMsiRoutines(PHCD_CONTROLLER hc, PVOID *connect, PVOID *disconnect);
ULONG HcdMsiNoLineOffered(PHCD_CONTROLLER hc);
ULONG HcdMsiSystem(VOID);
/* The name lookup for mode 4 (record 18 section 15.16): amd64
 * MmGetSystemRoutineAddress; x86 the helper's minor-1 routine, fetched by
 * HcdMsiFindRoutineLook (1 when it was). IRQL: PASSIVE_LEVEL. */
ULONG HcdMsiFindRoutineLook(PHCD_CONTROLLER hc);
PVOID HcdMsiResolve(PCWSTR name);
VOID HcdMsiRemove(PHCD_CONTROLLER hc);
VOID HcdMsiCountersStart(PHCD_CONTROLLER hc);
VOID HcdMsiTraceStart(PHCD_CONTROLLER hc, ULONG grant, NTSTATUS status);
VOID HcdMsiTraceLife(PHCD_CONTROLLER hc, ULONG event, ULONG a, ULONG b);

/* The lifecycle events' codes (record 18 section 9, kind L). */
#define HCD_MSI_LIFE_LOOK           1UL
#define HCD_MSI_LIFE_BIND           2UL
#define HCD_MSI_LIFE_REFUSE         3UL
#define HCD_MSI_LIFE_ROUTINES       4UL
#define HCD_MSI_LIFE_CONNECT        5UL
#define HCD_MSI_LIFE_DISCONNECT     6UL
#define HCD_MSI_LIFE_DROP           7UL
#define HCD_MSI_LIFE_REMOVE         8UL
#define HCD_MSI_LIFE_FILTER         9UL

/* hcd_tmr.c: a finer system timer while polling (design record 15 section
 * 7.2, task 38.3). The producers' calls hold the controller lock. */
VOID HcdTmrInitObjects(PHCD_CONTROLLER hc);
VOID HcdTmrStartReset(PHCD_CONTROLLER hc);
VOID HcdTmrCreate(PHCD_CONTROLLER hc);
VOID HcdTmrStopEarly(PHCD_CONTROLLER hc);
VOID HcdTmrJoin(PHCD_CONTROLLER hc);

/* hcd_susp.c (task 36.30; design record 14 section 3.10) */
ULONG HcdSuspDoorServes(PHCD_USB_DEVICE dev);
/* 36.38, stage B (design record 14 section 8) */
/* 36.31, dispatch's half (design record 14 section 3.11) */
typedef struct _HCD_SUSP_SETTLE {
    struct _HCD_DEVICE_PDO *Pdo;
    PIRP Pwr;
    ULONG PwrD0;
    PIRP Wake;
    PIRP Idle;                      /* 36.32: completed CANCELLED        */
    ULONG IdleEntry;                /* a queued entry's reference to drop */
} HCD_SUSP_SETTLE, *PHCD_SUSP_SETTLE;
ULONG HcdSuspPdoSetPower(struct _HCD_DEVICE_PDO *pdo, PIRP irp,
                         NTSTATUS *status);
ULONG HcdSuspPdoWaitWake(struct _HCD_DEVICE_PDO *pdo, PIRP irp,
                         NTSTATUS *status);
VOID HcdSuspPdoCaps(struct _HCD_DEVICE_PDO *pdo, PDEVICE_CAPABILITIES caps);
VOID HcdSuspPdoClose(struct _HCD_DEVICE_PDO *pdo, ULONG removal);
VOID HcdSuspPdoRundown(struct _HCD_DEVICE_PDO *pdo);
ULONG HcdSuspPdoReopen(PHCD_CONTROLLER hc, struct _HCD_DEVICE_PDO *pdo);
ULONG HcdSuspUnlinkLocked(PHCD_CONTROLLER hc, struct _HCD_DEVICE_PDO *pdo,
                          PHCD_SUSP_SETTLE out);
VOID HcdSuspUnlinkFinish(PHCD_CONTROLLER hc, PHCD_SUSP_SETTLE s);
VOID HcdSuspDoneDrain(PHCD_CONTROLLER hc);
ULONG HcdSuspDoneShutBar(PHCD_CONTROLLER hc);
ULONG HcdSuspDoneStart(PHCD_CONTROLLER hc);
#if defined(XHCI_FLAVOUR_QEMU)
VOID HcdSuspQemuStopNote(PHCD_CONTROLLER hc);
#endif
VOID HcdSuspSettleStale(PHCD_CONTROLLER hc);
VOID HcdSuspSettleLatched(PHCD_CONTROLLER hc);
/* 36.32, the idle notification (design record 14 sections 4.4, 6, 3.12) */
ULONG HcdSuspIdleSubmit(struct _HCD_DEVICE_PDO *pdo, PHCD_CONTROLLER hc,
                        PIRP irp, PVOID callback, PVOID context,
                        NTSTATUS *status);
ULONG HcdSuspIdleSystem(struct _HCD_DEVICE_PDO *pdo, SYSTEM_POWER_STATE state);
ULONG HcdSuspIdleRundown(struct _HCD_DEVICE_PDO *pdo, ULONG mayWaitCallback);
NTSTATUS HcdSuspCbStart(PHCD_CONTROLLER hc);
VOID HcdSuspCbStop(PHCD_CONTROLLER hc);
VOID HcdSuspDriverInit(VOID);
VOID HcdSuspDriverUnload(VOID);
/* hcd_cfg.c's half of 3.3's deferral */
VOID HcdCfgFlushPdoDeferred(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                            struct _HCD_DEVICE_PDO *pdo);

/* hcd_pool.c */
VOID HcdPoolInit(PUNICODE_STRING RegistryPath);
/* NT major from CurrentVersion, or zero if unread. IRQL: any; no lock. */
ULONG HcdPoolNtMajor(VOID);
ULONG HcdPoolPageVersion(PULONG major, PULONG minor);
/* 1 on NT 3.1 to 4.0 by CurrentVersion or by the NT host's registry path
 * (RdcuCoexLegacyNt), as HcdPoolInit found it at DriverEntry, whatever WDM
 * level is answered; 0 on Windows 95, 98, ME and 2000 and later. The NT 6
 * gates (RdcuCoexNt6) read it. IRQL: any; takes no lock. */
ULONG HcdPoolLegacyNt(VOID);
PVOID HcdPoolAlloc(ULONG bytes);
PVOID HcdPoolAllocRequirements(ULONG bytes);
VOID HcdPoolFree(PVOID p);
PMDL HcdPoolWindowMdl(ULONG bytes);
VOID HcdPoolWindowMdlFree(PMDL mdl);
/* Task 49.34 (hcd_stage.c): the first `n` bytes (at most
 * HCD_BOT_COPY_BYTES) of a client's locked MDL copied to `to` through the
 * controller's own window, never the client's MDL changed; 0 when it is
 * not open, busy or will not map. IRQL: <= DISPATCH_LEVEL. */
#define HCD_BOT_COPY_BYTES  32UL
ULONG HcdStageCopyHead(PHCD_CONTROLLER hc, PMDL client, PUCHAR to, ULONG n);
ULONG HcdPoolOutstandingCount(VOID);
PVOID HcdPoolAllocHandedOff(ULONG bytes);

/* IRP_MN_QUERY_BUS_INFORMATION for a root hub, hub, device (`function` 0)
 * or function PDO (hcd_pdo.c, task 48.13). PASSIVE_LEVEL. */
NTSTATUS HcdPdoBusInformation(PIRP irp, ULONG function);
VOID HcdPoolFreeForeign(PVOID p);
PVOID HcdPoolAllocClient(ULONG bytes);
VOID HcdPoolFreeClient(PVOID p);
PVOID HcdPoolAllocAcpi(ULONG bytes);
VOID HcdPoolFreeAcpi(PVOID p);
ULONG HcdPoolClientCount(VOID);
VOID HcdPoolMdlFree(PMDL mdl);
PMDL HcdPoolMdlBuild(PVOID va, ULONG bytes);

#endif /* HCD_H */
