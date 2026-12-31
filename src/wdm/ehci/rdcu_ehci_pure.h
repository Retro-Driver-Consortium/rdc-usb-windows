/*
 * rdcu_ehci_pure.h - the parts of rdcuehci.sys's host of rdc-usb-core's
 * interim seam that need no kernel: which PCI functions the core may see,
 * what a function kept from it answers, and the SMBus revision the
 * host answers the core (section 3.5). Built into the driver and
 * into the host tests (tests/host/test_ehci.c), so it includes nothing of
 * a kit; the shared window helper uses contract types, its other types
 * are its own, the same widths as the kits' (ULONG 32 bits, as rdcutypes.h asserts for the core).
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#ifndef RDCU_EHCI_PURE_H
#define RDCU_EHCI_PURE_H

#include "rdcuhcwin.h"

typedef unsigned long  RDCU_EHCI_U32;
typedef unsigned char  RDCU_EHCI_U8;

/* Read-only MMIO window identity checks (record 0052). IRQL: any;
   no lock required. */
int RdcuEhciOhciRevisionOk(RDCU_EHCI_U32 Revision);
int RdcuEhciOhciPortsOk(RDCU_EHCI_U32 RhDescriptorA);
int RdcuEhciCapsOk(RDCU_EHCI_U32 CapHeader);
int RdcuEhciHcsParamsOk(RDCU_EHCI_U32 HcsParams);

typedef RDCU_EHCI_U32 (*RDCU_EHCI_READ32)(void *Window, RDCU_EHCI_U32 Offset);
/* Probe a mapped OHCI or EHCI window. PciId is the PCI header dword 00h
   (vendor low, device high). On failure Report holds the value of the
   register that was refused, zero for a short window, or 480000xxh for
   the last OHCI descriptor's port count xxh. IRQL and locking follow the read callback. */
int RdcuEhciProbeWindow(RDCU_EHCI_U32 Type, RDCU_EHCI_U32 PciId, void *Window,
                       RDCU_EHCI_U32 Length, RDCU_EHCI_READ32 Read, RDCU_EHCI_U32 *Report);

/* Record 0081: unsigned VMM lifecycle order, not a bit test. IRQL: any;
   no lock required. NT never waits for the VMM lifecycle. Hold is the
   QEMU-only override; the release caller always passes zero. */
int RdcuEhciTakeOverWait(RDCU_EHCI_U32 Vmm, RDCU_EHCI_U32 InitState, RDCU_EHCI_U32 Hold);
RDCU_EHCI_U32 RdcuEhciQuietPace(int Pending, RDCU_EHCI_U32 NormalMs);

/* The class code of an EHCI controller, the top three bytes of the dword
   at offset 08h of its configuration header (PCI Local Bus 2.x, the Class
   Code register; EHCI 1.0, section 2.1.2: class 0Ch, subclass 03h,
   programming interface 20h). */
#define RDCU_EHCI_CLASS     0x0C0320UL

/* The identity a function the host keeps from the core answers (rdc-usb-core
   usbos.h, OS_PCI_ID_HIDDEN; its design record 0014): vendor FFFFh, device
   0001h. Repeated here so this file needs nothing of the core; the
   driver's build holds the two equal (rdcu_ehci_os.c, OS_ASSERT). */
#define RDCU_EHCI_ID_HIDDEN 0x0001FFFFUL

/* The offset of the header type byte, which a kept function answers as it
   has it (usbos.h: discovery visits a device's other functions by it). */
#define RDCU_EHCI_HDR_TYPE  0x0EUL

/*
 * Whether a function is one of the EHCI controllers whose FDO has started:
 * its class code is EHCI's, its first base address register (offset 10h)
 * decodes memory, and that address is one of Owned[0..Count-1], the raw
 * (bus-relative) start of each started FDO's memory resource. An entry of
 * 0 is a free slot and matches nothing. ClassReg is the dword at 08h, Bar0
 * the dword at 10h. IRQL: any; no lock held (a pure function of its
 * arguments).
 */
int RdcuEhciIsOwned(RDCU_EHCI_U32 ClassReg, RDCU_EHCI_U32 Bar0,
                    const RDCU_EHCI_U32 *Owned, RDCU_EHCI_U32 Count);

/*
 * What a read of Size bytes (1, 2 or 4) at offset Off answers for a function
 * kept from the core (usbos.h, OS_PCI_ID_HIDDEN): bytes 0 to 3 those of
 * RDCU_EHCI_ID_HIDDEN, byte 0Eh the function's own header type, HdrType,
 * every other byte FFh; a function that is not there (Present 0) answers all
 * ones throughout, as the bus does. The value is little-endian, as a
 * configuration read returns it. IRQL: any; no lock held.
 */
RDCU_EHCI_U32 RdcuEhciHiddenRead(RDCU_EHCI_U32 Off, int Size, int Present,
                                 RDCU_EHCI_U8 HdrType);

/*
 * The controllers the core may reach: one row per started FDO, by the raw
 * start of its memory resource. A row leaving (its FDO stopping or gone)
 * stays reachable, its configuration space not kept from the core, until
 * the core's stop and the fence of its DMA have finished (UsbStopController,
 * UsbReleaseController, UsbRemoveController, OsPciBusMasterOff; rdc-usb-core
 * record 0041, section 8); only then is it swept out and
 * the controller hidden. Hidden at once, the fence would read the hidden
 * Command register as all ones and report bus mastering off without having
 * touched the function. The caller serializes every call on one table.
 */
#define RDCU_EHCI_OWNED_MAX     16
#define RDCU_EHCI_ROW_FREE      0
#define RDCU_EHCI_ROW_OWNED     1   /* started: reachable, discovered */
#define RDCU_EHCI_ROW_LEAVING   2   /* stopping: reachable until the sweep */

typedef struct _RDCU_EHCI_OWNED {
    RDCU_EHCI_U32   Raw[RDCU_EHCI_OWNED_MAX];
    RDCU_EHCI_U8    State[RDCU_EHCI_OWNED_MAX];
    RDCU_EHCI_U8    Kind[RDCU_EHCI_OWNED_MAX];  /* RDCU_WINDOW_*;
                                                   record 0052, section 5.1 */
} RDCU_EHCI_OWNED;

/* A started controller's row + 1, or 0 when the table is full or Raw is 0.
   IRQL: any; the caller serializes. */
RDCU_EHCI_U32 RdcuEhciOwnedAdd(RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 Raw);
/* Its FDO stopping: the row leaves, still reachable. IRQL: any. */
void RdcuEhciOwnedLeave(RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 Slot);
/* After the core's stop: every leaving row freed. IRQL: any. */
void RdcuEhciOwnedSweep(RDCU_EHCI_OWNED *T);
/* The rows started and not leaving, those discovery runs over. IRQL: any. */
RDCU_EHCI_U32 RdcuEhciOwnedCount(const RDCU_EHCI_OWNED *T);
/* The raw addresses the core may reach (started or leaving), 0 for the
   others, into Out[RDCU_EHCI_OWNED_MAX]. IRQL: any. */
void RdcuEhciOwnedReachable(const RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 *Out);

/*
 * The bus, device and function of the EHCI controller whose memory window
 * an FDO's start was given, for rdc-usb-core's UsbAddController (its record
 * 0041, section 8; design record 0015, section 5.4.12; roadmap question
 * 411): the first function, in the walk RdcuEhciSmbusRev takes below, whose
 * class code is EHCI's and whose first base address register decodes memory
 * at Raw (RdcuEhciIsOwned with Raw alone). Read as RdcuEhciSmbusRev's Read,
 * at least RDCU_EHCI_FIND_HDR_LEN bytes from offset 0. 1 with *Bus, *Dev and
 * *Fn set; 0 when no function matches, Raw is 0, or bus 0 cannot be read.
 * IRQL: as Read needs; no lock held by this function.
 */
#define RDCU_EHCI_FIND_HDR_LEN      0x14UL

/*
 * The answer this host gives the EHCI core's RdcUsbAmdSmbusRev (rdc-usb-core
 * record 0040, section 3; design record 0015, section 3.5): the revision
 * byte (offset 08h) of the SMBus function of the AMD SB600 and SB700
 * (1002:4385), which the core reads to decide whether a 1002:4396 needs its
 * async park fix (hcehci.c, EhciSmbusRev and EhciChipFixes; its record
 * 0020). The host keeps that function from the core like every function but
 * its controllers, so it reads it itself, in the order the core's own scan
 * takes: bus 0 to MaxBus, device 0 to 31, function 0 to 7, functions 1 to 7
 * of a device only when its function 0 is there and its header type has
 * bit 7 set; the first function of that identity answers.
 *
 * Read is the host's configuration read of a header from offset 0, as
 * HalGetBusData reads one: it fills up to Len bytes of Buf and returns how
 * many it read, 0 when the bus is not there, fewer than 4, or a vendor of
 * FFFFh, when the function is not.
 *
 * The result: the revision, 00h to FFh; 0 when no such function is there;
 * RDCU_EHCI_SMBUS_UNKNOWN when the system cannot tell (bus 0 itself not
 * readable, or the function found and its revision not read), which the
 * host leaves as the core's default, so that the core's own scan stands.
 * IRQL: as Read needs; no lock held by this function.
 */
#define RDCU_EHCI_SMBUS_ID          0x43851002UL
#define RDCU_EHCI_SMBUS_UNKNOWN     0xFFFFFFFFUL
#define RDCU_EHCI_SMBUS_REV         0x08UL
#define RDCU_EHCI_SMBUS_HDR_LEN     0x10UL

typedef RDCU_EHCI_U32 (*RDCU_EHCI_CFG_READ)(void *Ctx, RDCU_EHCI_U32 Bus,
                                            RDCU_EHCI_U32 Dev, RDCU_EHCI_U32 Fn,
                                            RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 Len);

RDCU_EHCI_U32 RdcuEhciSmbusRev(RDCU_EHCI_CFG_READ Read, void *Ctx, RDCU_EHCI_U32 MaxBus);

int RdcuEhciFindController(RDCU_EHCI_CFG_READ Read, void *Ctx, RDCU_EHCI_U32 MaxBus,
                           RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 *Bus, RDCU_EHCI_U32 *Dev,
                           RDCU_EHCI_U32 *Fn);


/*
 * The device layer's tree (design record 0016, section 2).
 *
 * The ids of a hub's and a composite device's devnode, project-owned so
 * that no system INF names them and only rdcuehci.inf binds them, after
 * rdcuxhci.sys's composite parent (XhciFuncParentId) with this driver's
 * prefix: the device id PREFIX&VID_vvvv&PID_pppp; the hardware ids that
 * with &REV_rrrr, then without, then PREFIX alone, as a multi-string. No
 * compatible id, so neither Windows' hub driver nor its composite driver
 * binds over a devnode this driver serves. Upper-case hex from the 18-byte
 * device descriptor Desc. *Used is the whole length, every NUL included
 * (the second NUL closing a multi-string), even when it did not fit.
 */
#define RDCU_EHCI_NODE_HUB          0
#define RDCU_EHCI_NODE_COMPOSITE    1
#define RDCU_EHCI_ID_DEVICE         0
#define RDCU_EHCI_ID_HARDWARE       1

#define RDCU_EHCI_ID_OK             0
#define RDCU_EHCI_ID_TOO_SMALL      1
#define RDCU_EHCI_ID_BAD_PARAM      2

#define RDCU_EHCI_ID_ROOT_HUB       "USB\\RDCUEHCI_ROOT_HUB"
#define RDCU_EHCI_ID_HUB            "USB\\RDCUEHCI_HUB"
#define RDCU_EHCI_ID_COMPOSITE      "USB\\RDCUEHCI_COMPOSITE"

/* IRQL: any. */
int RdcuEhciNodeId(int Node, int Which, const RDCU_EHCI_U8 *Desc, char *Out,
                   RDCU_EHCI_U32 Capacity, RDCU_EHCI_U32 *Used);

/*
 * Whose child a devnode is: a function of a composite device is its
 * composite's; any other devnode is its parent hub's when its device has
 * one, else the root hub's (record 0016, section 2). IRQL: any.
 */
#define RDCU_EHCI_PARENT_ROOT       0
#define RDCU_EHCI_PARENT_HUB        1
#define RDCU_EHCI_PARENT_COMPOSITE  2

int RdcuEhciParentKind(int Function, int HasParentHub);

/* Deletion decisions for tree PDOs (record 0147). Parent removal is an
 * implicit omission. FinalRemove is true for native NT 5+ PnP, which
 * sends a final REMOVE after omission. IRQL: any; no lock needed. */
#define RDCU_EHCI_DELETE_PASS    0
#define RDCU_EHCI_DELETE_REMOVE  1
#define RDCU_EHCI_DELETE_PARENT  2
int RdcuEhciNodeDeletable(int Present, int Reported, int Missing, int RemoveReceived,
                         int PnpBusy, int FinalRemove, int Caller);

/*
 * Whether the controller's removal deletes its root hub's PDO
 * (rdcu_ehci_pnp.c, RootHubDrop): when PnP removed it or never learned of
 * it, as before; and on Windows 2000 and XP (Nt) when it never started and
 * was not surprise-removed: Windows 2000 sent a root hub devnode with no
 * driver installed no IRP_MN_REMOVE_DEVICE at its controller's removal, and
 * the PDO kept for that request stayed with the image (issue 0029; design
 * record 0015, section 5.3.2). A PDO that started, or was surprise-removed,
 * and still awaits its REMOVE is kept for it, on every system. IRQL: any.
 */
int RdcuEhciRootHubDropDeletes(int Reported, int RemoveReceived, int EverStarted,
                               int SurpriseReceived, int Nt);

/*
 * The kernel DriverEntry takes from the platform answer (rdcuplat.h's
 * RdcuPlatIsVmm and RdcuPlatIsNt, given here as Vmm and Nt; design record
 * 0025, section 9.3): RDCU_EHCI_PLAT_NT or RDCU_EHCI_PLAT_VMM when exactly
 * that one is sure, else RDCU_EHCI_PLAT_REFUSE, the load refused: unsure,
 * the driver's two-way flag would take the 98 SE and ME side on NT
 * (question 1335). IRQL: any.
 */
#define RDCU_EHCI_PLAT_REFUSE   0
#define RDCU_EHCI_PLAT_NT       1
#define RDCU_EHCI_PLAT_VMM      2
int RdcuEhciPlatSide(int Vmm, int Nt);

/*
 * The core's gate (design record 0023, section 3.2; question 660): the
 * serialisation CoreMutex gave, which a thread waits for and a DPC only
 * tries. Held: a thread or a DPC is inside it. Missed: a DPC tried it while
 * it was held, so the release owes one poll. Each operation is made under
 * the gate's spin lock and answers what its caller does after letting the
 * lock go. IRQL: any; the caller holds the gate's spin lock.
 *
 * Threads that wait stand in a queue, each by its own record (design record
 * 0291). While one waits, a free gate is reserved for the first: a thread
 * that is not queued may pass it RDCU_EHCI_CGATE_PASSES times, then it
 * queues. A first waiter that was woken and has not come for
 * RDCU_EHCI_CGATE_LATE ticks goes to the end of the queue. A waiter that was woken (Woken) and comes to a free gate takes it
 * wherever it stands. A DPC is turned away from a free gate only once the
 * first waiter has come RDCU_EHCI_CGATE_LOST times and found a DPC inside,
 * and at most until the tick after the first one turned away (Refused). A record is on
 * the queue from the Enter that answers WAIT to the one that answers TAKEN,
 * or to GiveUp; its storage is the waiter's.
 */
typedef struct RdcuEhciCoreWaiter {
    struct RdcuEhciCoreWaiter *Next;
    int Queued;
    int Woken;              /* its wake was set and it has not looked since */
} RDCU_EHCI_CWAITER;

typedef struct RdcuEhciCoreGate {
    int Held;
    int Missed;
    RDCU_EHCI_CWAITER *First;
    RDCU_EHCI_CWAITER *Last;
    int Passes;             /* threads that passed First */
    int ByDpc;              /* Held by a DPC */
    int Lost;               /* times First came and found a DPC inside */
    int Refused;            /* a DPC was turned away from the free gate */
    int Late;               /* ticks since First was woken and has not come */
    unsigned int Turns;     /* times a thread took it; wraps */
} RDCU_EHCI_CGATE;

#define RDCU_EHCI_CGATE_PASSES   2
#define RDCU_EHCI_CGATE_LOST     8
#define RDCU_EHCI_CGATE_LATE     3

#define RDCU_EHCI_CGATE_WAIT     0   /* Enter: queued; wait on the own wake, then try again */
#define RDCU_EHCI_CGATE_TAKEN    1   /* Enter and Try: the caller holds the gate */
#define RDCU_EHCI_CGATE_MARKED   2   /* Try: held, or First is due (Lost); Missed set */
int RdcuEhciCoreGateEnter(RDCU_EHCI_CGATE *G, RDCU_EHCI_CWAITER *W);
int RdcuEhciCoreGateTry(RDCU_EHCI_CGATE *G);

#define RDCU_EHCI_CGATE_WAKE     0x1 /* Leave, GiveUp and Tick: set First's wake */
#define RDCU_EHCI_CGATE_QUEUE    0x2 /* Leave and GiveUp: queue the poll DPC once */
int RdcuEhciCoreGateLeave(RDCU_EHCI_CGATE *G);
int RdcuEhciCoreGateGiveUp(RDCU_EHCI_CGATE *G, RDCU_EHCI_CWAITER *W);
int RdcuEhciCoreGateTick(RDCU_EHCI_CGATE *G);

/*
 * The timer's poll (design record 0023, section 6; question 662): nonzero
 * when the worker last ended a pass (PassAt, read before Now) more than
 * StallMs before Now, on the millisecond clock, which wraps. IRQL: any; no
 * lock held or needed.
 */
int RdcuEhciTimerPolls(RDCU_EHCI_U32 Now, RDCU_EHCI_U32 PassAt, RDCU_EHCI_U32 StallMs);

/*
 * The set of parents whose relations changed in one pass of the tree:
 * Item added to Set[0..*Count) unless it is there already. 1 when it is in
 * the set afterwards; 0 when the set was full and it was not added, which
 * the caller keeps as an overflow and answers by invalidating every parent
 * it knows, so that no change is lost. A NULL Item is no parent: 1. IRQL:
 * any.
 */
int RdcuEhciDirtyAdd(void **Set, RDCU_EHCI_U32 *Count, RDCU_EHCI_U32 Max, void *Item);

/*
 * The end of a pass of the tree, in its order: on an overflow every parent
 * invalidated (InvalidateAll), then each parent of the set (Invalidate),
 * and only then the devnodes due deleted (DeleteDue). A parent in the set
 * holds no reference and may itself be a devnode the deletes free, so
 * every invalidation comes while each parent is still alive. IRQL: as the
 * callbacks'.
 */
typedef void (*RDCU_EHCI_PASS_ONE)(void *Ctx, void *Parent);
typedef void (*RDCU_EHCI_PASS_ALL)(void *Ctx);

void RdcuEhciPassEnd(void **Set, RDCU_EHCI_U32 Count, int Overflow,
                     RDCU_EHCI_PASS_ALL InvalidateAll, RDCU_EHCI_PASS_ONE Invalidate,
                     RDCU_EHCI_PASS_ALL DeleteDue, void *Ctx);

/*
 * A URB request queued while its IRP may be cancelled (usbdi.c, Queue):
 * the request is inserted and the cancel routine set under the queue's
 * lock, then the IRP's Cancel flag read. Not cancelled: it stays queued.
 * Cancelled and the routine taken back by this thread (RoutineTakenBack):
 * no cancel routine will run, so the request is taken off the queue again
 * and completed here as cancelled. Cancelled and the routine already taken
 * by IoCancelIrp: the routine runs once the lock is let go and finds the
 * request on its queue, so it is left there for it. IRQL: any.
 */
#define RDCU_EHCI_QUEUE_KEEP        0
#define RDCU_EHCI_QUEUE_UNDO        1
#define RDCU_EHCI_QUEUE_LEAVE       2

int RdcuEhciQueueCancel(int Cancel, int RoutineTakenBack);

/*
 * A doubly linked list entry laid out as the kit's LIST_ENTRY (Flink, then
 * Blink; usbdi.c checks the layout when it is built), and every entry of
 * From appended to To in order, From left empty (issue 0022). Each entry is
 * taken off into a variable of its own before it is put on: the Windows
 * 2000 DDK's InsertTailList is a macro that names its entry argument four
 * times (its ntddk.h), so an entry given as RemoveHeadList(...) is taken
 * off four times, the list head among them. IRQL: any; the caller holds
 * what guards both lists.
 */
typedef struct _RDCU_EHCI_LINK {
    struct _RDCU_EHCI_LINK *Flink;
    struct _RDCU_EHCI_LINK *Blink;
} RDCU_EHCI_LINK;

void RdcuEhciLinkAppendAll(RDCU_EHCI_LINK *To, RDCU_EHCI_LINK *From);

/*
 * A devnode kept across its controller's stop (issue 0018; design record
 * 0016, section 14). Windows 98 SE and ME disable a controller by stopping
 * every devnode beneath it with no remove, then start the same devnodes at
 * the enable; any system stops them so at a rebalance. The device behind
 * such a devnode is detached at the controller's stop and enumerated again
 * at its start as a new attach. A devnode whose device leaves while PnP has
 * it stopped (Reported, PnpStopped, no remove since) is kept dormant: still
 * listed, its requests failed as a departed device's, until the same device
 * is found again at the same place and given back to it, or its START has
 * waited the bound for that. Any other devnode whose device leaves goes, as
 * before. IRQL: any.
 */
int RdcuEhciDormantKeep(int Reported, int PnpStopped, int RemoveReceived);

/*
 * Whether a hub's devnode whose hub has left stays listed: dormant
 * already, or kept by RdcuEhciDormantKeep; never once retired (another
 * hub found at its instance id, or its START's bound reached), which no
 * later pass undoes, though the devnode is still stopped and not yet
 * removed (issue 0018). IRQL: any.
 */
int RdcuEhciHubKeep(int Dormant, int Retired, int Reported, int PnpStopped, int RemoveReceived);

/*
 * What a device found again makes of a dormant devnode: none when it is not
 * at the dormant devnode's instance id (its serial number, else its place);
 * given back when it is, RdcuEhciSameDevice holds, RdcuEhciSamePlace holds
 * and the devnode's parent devnode is the one the device found goes under
 * (Parent RDCU_EHCI_PARENT_OK); left for a later pass while that parent
 * devnode has no attach yet (RDCU_EHCI_PARENT_WAIT: a dormant hub not yet
 * given back); replaced otherwise: the dormant devnode then goes as a
 * departed device's, and the device found waits for its remove, as the
 * instance-id barrier of usbdi.c's Covered has every device wait. IRQL:
 * any.
 */
#define RDCU_EHCI_FOUND_NONE        0
#define RDCU_EHCI_FOUND_REVIVE      1
#define RDCU_EHCI_FOUND_REPLACED    2
#define RDCU_EHCI_FOUND_WAIT        3

#define RDCU_EHCI_PARENT_OK         0
#define RDCU_EHCI_PARENT_WAIT       1
#define RDCU_EHCI_PARENT_OTHER      2

int RdcuEhciDormantFound(int SameInstance, int SameDevice, int SamePlace, int Parent);

/*
 * Where a device is, in terms that survive its controller's stop and
 * start: the controller's PCI location (bus << 16 | device << 8 |
 * function), not the core's controller index, which a restart can change;
 * and every port from the root port to the device, Depth + 1 of them.
 * The same place when both are equal (issue 0018). A path longer than
 * RDCU_EHCI_PATH_MAX is no place: never the same. IRQL: any.
 */
#define RDCU_EHCI_PATH_MAX          8

typedef struct _RDCU_EHCI_PLACE {
    RDCU_EHCI_U32 Pci;
    RDCU_EHCI_U32 Ports;                /* the entries of Path used */
    RDCU_EHCI_U8 Path[RDCU_EHCI_PATH_MAX];
} RDCU_EHCI_PLACE;

int RdcuEhciSamePlace(const RDCU_EHCI_PLACE *A, const RDCU_EHCI_PLACE *B);

/*
 * Two hub devnodes that would answer the same instance id (RdcuEhciNodeId,
 * XhciFuncInstanceId): both with a usable serial number and the two equal,
 * without case; or neither with one, under the same parent devnode at the
 * same port. A hub found while another hub devnode with its instance id is
 * still in the tree waits for that devnode's remove before its own is made
 * (issue 0018). IRQL: any.
 */
int RdcuEhciHubSameInstance(int SerialA, int SerialB, int SerialsEqual, int SameParent, int SamePort);

/*
 * A configuration descriptor's walk, for a ghost's answers (below): the
 * offset of the interface descriptor with interface number Num and
 * alternate setting Alt in Cfg[0..Len), RDCU_EHCI_CFG_NONE when it has
 * none; and from an interface descriptor at Offset, the offset of its
 * endpoint descriptor number Which (0 based), RDCU_EHCI_CFG_NONE when it
 * has fewer. A descriptor of length 0, or one that leaves the bytes,
 * ends the walk. IRQL: any.
 */
#define RDCU_EHCI_CFG_NONE          0xFFFFFFFFUL

RDCU_EHCI_U32 RdcuEhciCfgFindIface(const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 Len, RDCU_EHCI_U32 Num,
                                   RDCU_EHCI_U32 Alt);
RDCU_EHCI_U32 RdcuEhciCfgEndpoint(const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 Len, RDCU_EHCI_U32 Offset,
                                  RDCU_EHCI_U32 Which);

/*
 * A whole device's SELECT_CONFIGURATION, its pure half (rdc-usb-core record
 * 0071, section 10; design record 0016, section 15): the client's
 * configuration descriptor and its interface entries walked and judged
 * before anything is changed, and the pairs the core's RdcuDevSelectConfig
 * takes built in the client's order. Config[0..Length) is the descriptor,
 * List[0..ListBytes) the URB's interface entries in the kit's
 * USBD_INTERFACE_INFORMATION layout, Fixed the bytes before an entry's
 * Pipes and PipeBytes the bytes of one USBD_PIPE_INFORMATION, both as the
 * kit lays them out on this architecture (the driver passes the kit's own;
 * the host suite holds them on x86 and amd64). Verdict OK: Total the
 * descriptor's wTotalLength, Value its bConfigurationValue, Pairs[0..2*Count)
 * the interface and alternate of each entry, in the client's order, at most
 * RDCU_EHCI_SEL_PAIRS_MAX; REFUSED, nothing built, for a descriptor shorter
 * than its fixed part, of another type, whose wTotalLength is not Length or
 * above RDCU_EHCI_SEL_TOTAL_MAX, an entry too short for its fixed part or
 * for its alternate's endpoints, an interface of 32 or
 * more, an interface or alternate the descriptor does not have, and a
 * RDCU_EHCI_SEL_PAIRS_MAX+1-th entry, or an endpoint address named twice.
 * A terminator entry (Length 0) ends the walk. IRQL: any; no lock held.
 */
#define RDCU_EHCI_SEL_TOTAL_MAX   0xFFFFUL
#define RDCU_EHCI_SEL_PAIRS_MAX   255
#define RDCU_EHCI_SEL_OK          0UL
#define RDCU_EHCI_SEL_REFUSED     1UL

typedef struct _RDCU_EHCI_SEL {
    RDCU_EHCI_U32   Total;          /* the descriptor's wTotalLength */
    RDCU_EHCI_U32   Value;          /* bConfigurationValue, Config[5] */
    RDCU_EHCI_U8    Pairs[2 * RDCU_EHCI_SEL_PAIRS_MAX];  /* interface, alternate */
    RDCU_EHCI_U32   Count;
    RDCU_EHCI_U32   Verdict;        /* RDCU_EHCI_SEL_* */
} RDCU_EHCI_SEL;

RDCU_EHCI_U32 RdcuEhciSelectWalk(RDCU_EHCI_SEL *S, const RDCU_EHCI_U8 *Config,
                                 RDCU_EHCI_U32 Length,
                                 const RDCU_EHCI_U8 *List, RDCU_EHCI_U32 ListBytes,
                                 RDCU_EHCI_U32 Fixed, RDCU_EHCI_U32 PipeBytes);

/*
 * A ghost (issue 0018; question 564 as revised): the START of a device or
 * function devnode whose device has left is answered as rdcuxhci.sys
 * answers it (src/wdm/rdcu_hcd_pdo.c, hcdPdoGhostStart; the rule
 * XhciFuncGhostStart): success on 98 SE and ME, the devnode a ghost, for
 * one with no REMOVE since it was last started; refused otherwise, as
 * Windows 2000's hub driver refuses a departed device's START. A ghost's
 * requests (RdcuEhciGhostUrb): SELECT_CONFIGURATION answered from the
 * copy of the configuration, nothing configured; a bulk, interrupt or
 * isochronous transfer held until it is cancelled, aborted or the devnode
 * removed, so a stack that started on a ghost pends rather than spinning
 * on a refusal; ABORT_PIPE and the pipe resets answered, the held
 * transfers ended as cancelled; a control request for the device or
 * configuration descriptor at index 0 answered from the copies
 * (XhciFuncGhostDescriptor); every other request refused as a departed
 * device's. IRQL: any.
 */
#define RDCU_EHCI_GHOST_REFUSE      0
#define RDCU_EHCI_GHOST_SELECT      1
#define RDCU_EHCI_GHOST_HOLD        2
#define RDCU_EHCI_GHOST_ABORT       3
#define RDCU_EHCI_GHOST_CONTROL     4

int RdcuEhciGhostUrb(RDCU_EHCI_U32 Function);

/*
 * The identity a dormant devnode keeps of its device and the one the core
 * reads at the enumeration after: the device descriptor (18 bytes), the
 * configuration descriptor of the configuration the core chose, whole,
 * with its value, the speed, and the three strings the core read (ASCII,
 * each ended by a NUL within RDCU_EHCI_TEXT_MAX bytes or cut there; NULL
 * reads as empty). A NULL Config with ConfigLen 0 is a devnode that keeps
 * none (a hub's). The same device when every part is equal, the
 * configuration byte for byte: a class driver above a devnode given back
 * runs on what it read from the first. IRQL: any.
 */
#define RDCU_EHCI_TEXT_MAX          64

typedef struct _RDCU_EHCI_DEVID {
    const RDCU_EHCI_U8 *DevDesc;
    const RDCU_EHCI_U8 *Config;
    RDCU_EHCI_U32 ConfigLen;
    RDCU_EHCI_U32 ConfigValue;
    RDCU_EHCI_U32 Speed;
    const char *Product;
    const char *Serial;
    const char *Mfg;
} RDCU_EHCI_DEVID;

int RdcuEhciSameDevice(const RDCU_EHCI_DEVID *Kept, const RDCU_EHCI_DEVID *Found);

/*
 * A START sent to a dormant devnode (rdcu_ehci_tree.c): it waits, polling,
 * for the device to be given back, up to Bound ms; answered at once when
 * the devnode is not dormant (never was, given back, or ended meanwhile);
 * expired at the bound, when the devnode is ended as a departed device's
 * and the START answered as one's. Waited is the time already waited.
 * The bound is rdcuxhci.sys's for the same wait (src/wdm/rdcu_hcd_pdo.c,
 * issue 0011, step 4). IRQL: any.
 */
#define RDCU_EHCI_DORMANT_BOUND_MS  10000UL
#define RDCU_EHCI_DORMANT_STEP_MS   50UL

#define RDCU_EHCI_DSTART_ANSWER     0
#define RDCU_EHCI_DSTART_WAIT       1
#define RDCU_EHCI_DSTART_EXPIRE     2

int RdcuEhciDormantStart(int Dormant, RDCU_EHCI_U32 Waited, RDCU_EHCI_U32 Bound);


/*
 * The controller FDO's power path (design record 0015, section 5.4;
 * roadmap questions 290 to 298), its decisions taken apart from the kernel
 * so that the host suite holds them. The values are the kits' (the system
 * states of SYSTEM_POWER_STATE, the device states of DEVICE_POWER_STATE,
 * the minor functions of IRP_MJ_POWER, the two POWER_STATE_TYPEs) and
 * rdc-usb-core's statuses (usbnt.h); rdcu_ehci_pnp.c holds each equal to
 * the kit's or the core's by OS_ASSERT.
 */
#define RDCU_EHCI_S_UNSPEC          0
#define RDCU_EHCI_S_WORKING         1
#define RDCU_EHCI_S_SLEEP1          2
#define RDCU_EHCI_S_SLEEP3          4
#define RDCU_EHCI_S_HIBERNATE       5
#define RDCU_EHCI_S_SHUTDOWN        6
#define RDCU_EHCI_S_MAX             7

#define RDCU_EHCI_D_UNSPEC          0
#define RDCU_EHCI_D0                1
#define RDCU_EHCI_D1                2
#define RDCU_EHCI_D2                3
#define RDCU_EHCI_D3                4

#define RDCU_EHCI_MN_WAIT_WAKE      0
#define RDCU_EHCI_MN_SEQUENCE       1
#define RDCU_EHCI_MN_SET            2
#define RDCU_EHCI_MN_QUERY          3

#define RDCU_EHCI_T_SYSTEM          0
#define RDCU_EHCI_T_DEVICE          1

#define RDCU_EHCI_R_OK              0
#define RDCU_EHCI_R_IO              (-2)
#define RDCU_EHCI_R_NODEV           (-5)
#define RDCU_EHCI_R_BUSY            (-9)
#define RDCU_EHCI_R_DMAKEPT         (-10)
#define RDCU_EHCI_R_NOT_SUPPLIED    (-11)
#define RDCU_EHCI_R_LOST            (-12)

/*
 * The device state requested of the FDO's own stack for a system state
 * (section 5.4.2; question 290): D0 at S0; at S1 to S5 the state the PCI
 * PDO's DEVICE_CAPABILITIES.DeviceState gives for it (DeviceState, indexed
 * by RDCU_EHCI_S_*, RDCU_EHCI_S_MAX entries) when that is D1, D2 or D3,
 * and D3 where it reads unspecified, D0 or a value out of range; D3 for a
 * system state out of range. IRQL: any.
 */
RDCU_EHCI_U32 RdcuEhciSleepDState(RDCU_EHCI_U32 System, const RDCU_EHCI_U32 *DeviceState);

/*
 * What the controller FDO does with a power request (section 5.4.2's
 * first table), by whether it is started (and not stopped for a shutdown),
 * the device state it holds, and the request. Every action but PASS and
 * RECORD pends the request and makes its waits in a work item at
 * PASSIVE_LEVEL (RdcuEhciPowerPends). IRQL: any.
 *
 *  PASS      passed down unchanged: a device query, a system query for S0
 *            or to a FDO not started, a wait-wake or power sequence
 *            request, a system request to a FDO not started, a state out
 *            of range
 *  QUERY     a system query for S1 to S5 to a started FDO, its power
 *            policy owner: held, the device query for the device state
 *            that system state maps to requested of its own stack, and
 *            the system query passed down when that succeeds or completed
 *            with its failure (question 414)
 *  RECORD    PoSetPowerState with the device state, then passed down: a
 *            device request to a FDO not started, one equal to the state
 *            held, or from one low state to another
 *  SLEEP     S1 to S4: held, the device state for it requested, the
 *            system request passed down from that request's callback
 *  SHUTDOWN  S5: held, the device state for it requested as for SLEEP; the
 *            core's stop made at that device request, in place of the
 *            suspend (RdcuEhciPowerActionHeld; questions 413 and 416)
 *  WAKE      S0: passed down with a completion routine, D0 requested there
 *  SUSPEND   D1, D2 or D3 from D0: the suspend in the device work item,
 *            then the state lowered
 *  RESUME    D0 from D1 to D3: passed down with a completion routine, the
 *            resume in the device work item
 */
#define RDCU_EHCI_PA_PASS           1
#define RDCU_EHCI_PA_RECORD         2
#define RDCU_EHCI_PA_SLEEP          3
#define RDCU_EHCI_PA_SHUTDOWN       4
#define RDCU_EHCI_PA_WAKE           5
#define RDCU_EHCI_PA_SUSPEND        6
#define RDCU_EHCI_PA_RESUME         7
#define RDCU_EHCI_PA_QUERY          8
#define RDCU_EHCI_PA_SHUTSTOP       9
#define RDCU_EHCI_PA_SHUTGONE       10

int RdcuEhciPowerAction(int Started, RDCU_EHCI_U32 DState, RDCU_EHCI_U32 Minor,
                        RDCU_EHCI_U32 Type, RDCU_EHCI_U32 State);
/*
 * The same, while the FDO holds a system request (HeldS5 1 when it is S5;
 * questions 413 and 416): a device request to D1, D2 or D3 to a started
 * FDO is then the S5 stop whatever device state it holds: SHUTSTOP from
 * D0 (the core's stop, which writes CONFIGFLAG 0, then the state lowered),
 * SHUTGONE from D1 to D3 (the function is not in D0, so the core's stop
 * as gone, which reaches no register: rdc-usb-core record 0042, section
 * 4; question 415). Every other request as RdcuEhciPowerAction answers.
 * IRQL: any.
 */
/*
 * What the root hub's, a hub's or a composite's FDO does with a system
 * request or query (section 5.4.9; questions 295 and 414), by whether it is
 * started (a start that succeeded, no stop, surprise removal or remove
 * since): NODE_D3, a set or a query for S1 to S4 to a started FDO, D3 (or
 * its query) requested of its own stack; NODE_WAKE, a set to S0 to a
 * started FDO, passed down with D0 requested from its completion; NODE_PASS
 * otherwise (S5, S0's query, a state out of range, any request to an FDO
 * not started), passed down unchanged. IRQL: any.
 */
#define RDCU_EHCI_NODE_PASS         1
#define RDCU_EHCI_NODE_D3           2
#define RDCU_EHCI_NODE_WAKE         3

int RdcuEhciNodeSysAction(int Started, RDCU_EHCI_U32 Minor, RDCU_EHCI_U32 State);

int RdcuEhciPowerActionHeld(int Started, RDCU_EHCI_U32 DState, int HeldS5, RDCU_EHCI_U32 Minor,
                            RDCU_EHCI_U32 Type, RDCU_EHCI_U32 State);

/* 1 when the action pends its request (every action but PASS and RECORD).
   IRQL: any. */
int RdcuEhciPowerPends(int Action);

/*
 * Whether a stop of the controller is made as the stop of one gone
 * (UsbStopController's Gone): when the caller says so, and whenever the
 * function is not in D0 to its bus driver (DState D1 to D3, or unknown),
 * since the core's ordinary stop reaches its registers (rdc-usb-core
 * record 0042, section 4: a sleeping controller is stopped from D0 unless
 * gone; question 415). IRQL: any.
 */
int RdcuEhciStopGone(int Gone, RDCU_EHCI_U32 DState);

/*
 * 1 when the system set request State asks for no device request: the
 * shutdown's on a VMM system (Vmm: Windows 95, 98 and ME). On 98 SE the
 * completion of a device D3 asked for with PoRequestPowerIrp makes Windows'
 * PCI driver write 0 to every address register of the function and set
 * D3hot, whether the request was passed down or not (read in a guest,
 * issue 0129). MS-DOS mode and the Windows start after it come without a
 * pass of the firmware, and a controller that is reset at its return to D0
 * then has no resources at all (Code 29). Windows' own USB drivers leave
 * theirs in D0 there. rdcuxhci.sys has the same rule, RdcuS5NoDevice.
 * IRQL: any.
 */
int RdcuEhciShutNoDevice(int Vmm, RDCU_EHCI_U32 State);

/*
 * Where the controller is given back to its firmware (rdc-usb-core record
 * 0043, UsbBiosReturn; design record 0015, section 5.3.1, questions 590 and
 * 591): 1 at S5, at the remove of a present controller and after a failed
 * start, each only where the stop was not made as gone and the controller
 * has no companions (HCSPARAMS N_CC, bits 15:12, 0; EHCI 1.0, section
 * 2.2.3), a read of all ones counting as companions present, since at each
 * of them Windows still runs the companions' own drivers; 0 at a
 * rebalance's stop, a surprise removal, or any stop made as gone. IRQL:
 * any; no lock held by this function, none asked of its caller.
 */
#define RDCU_EHCI_HB_S5             1   /* the S5 stop (ShutStop) */
#define RDCU_EHCI_HB_REMOVE         2   /* IRP_MN_REMOVE_DEVICE, not surprise */
#define RDCU_EHCI_HB_START_FAILED   3   /* the core's start failed (CoreAdd) */
#define RDCU_EHCI_HB_STOP           4   /* IRP_MN_STOP_DEVICE (a rebalance) */
#define RDCU_EHCI_HB_SURPRISE       5   /* IRP_MN_SURPRISE_REMOVAL */
int RdcuEhciHandBack(int Point, int Gone, RDCU_EHCI_U32 HcsParams);

/*
 * The FDO's power rundown (question 417): a count biased by 1 at AddDevice,
 * raised as each power request enters the FDO and lowered at that
 * request's last step, the bias dropped at IRP_MN_REMOVE_DEVICE, which
 * then waits for an event set when the count reaches 0, before the FDO is
 * detached and deleted. 1 when NewCount, the count after a decrement, is
 * the one that sets the event. IRQL: any.
 */
int RdcuEhciRundownDrop(long NewCount);

/*
 * The one caller of PoStartNextPowerIrp on each path (section 5.4.2's
 * second table): 1 when the place named is the path's owner, so that the
 * driver calls it exactly there. A request has one path, set as it goes
 * (a held S0 request becomes NOD0 where no D0 is requested).
 *
 *  PATH_PASS         a request passed down with nothing done, a recorded
 *                    device state: DISPATCH, before PoCallDriver
 *  PATH_SX           S1 to S5, the held request, its device request made:
 *                    the device request's callback (DCALLBACK)
 *  PATH_S14_NOREQ    S1 to S4, PoRequestPowerIrp failed: the synchronous
 *                    failure continuation in DispatchPower (DISPATCH_FAIL)
 *  PATH_S5_NOREQ     S5, PoRequestPowerIrp failed: the synchronous failure
 *                    continuation in DispatchPower (DISPATCH_FAIL), before
 *                    it queues the system work item that stops the
 *                    controller and passes the request down (question 413)
 *  PATH_S0           S0, D0 requested: the D0 request's callback (DCALLBACK)
 *  PATH_S0_NOD0      S0, the lower drivers failed, PoRequestPowerIrp for D0
 *                    failed, or no D0 requested (SleepStopped): the system
 *                    request's completion routine (SCOMPLETION)
 *  PATH_SUSPEND      D1 to D3 from D0, every outcome: the device work item
 *                    (DEV_ITEM), before PoCallDriver
 *  PATH_RESUME       D0 from D1 to D3, every outcome: the device request's
 *                    completion routine (DCOMPLETION); the work item calls
 *                    none
 *  PATH_SQ           a system query held, its device query made: the
 *                    device query's callback (DCALLBACK; question 414)
 *  PATH_SQ_NOREQ     a system query, PoRequestPowerIrp failed: the
 *                    synchronous failure continuation (DISPATCH_FAIL), the
 *                    query passed down there
 *  The S5 stop's device request (SHUTSTOP, SHUTGONE) takes PATH_SUSPEND.
 */
#define RDCU_EHCI_PATH_PASS         1
#define RDCU_EHCI_PATH_SX           2
#define RDCU_EHCI_PATH_S14_NOREQ    3
#define RDCU_EHCI_PATH_S5_NOREQ     4
#define RDCU_EHCI_PATH_S0           5
#define RDCU_EHCI_PATH_S0_NOD0      6
#define RDCU_EHCI_PATH_SUSPEND      7
#define RDCU_EHCI_PATH_RESUME       8
#define RDCU_EHCI_PATH_SQ           9
#define RDCU_EHCI_PATH_SQ_NOREQ     10

#define RDCU_EHCI_AT_DISPATCH       1
#define RDCU_EHCI_AT_DISPATCH_FAIL  2
#define RDCU_EHCI_AT_SYS_ITEM       3
#define RDCU_EHCI_AT_DCALLBACK      4
#define RDCU_EHCI_AT_SCOMPLETION    5
#define RDCU_EHCI_AT_DEV_ITEM       6
#define RDCU_EHCI_AT_DCOMPLETION    7

int RdcuEhciStartNextHere(int Path, int Place);

/*
 * The steps the host takes after an answer of the core (section 5.4.6), in
 * their order, into Steps[0..Max) with their count returned, and what is
 * kept for later in *Flags. IRQL: any.
 *
 *  STEP_SYNC        KeSynchronizeExecution with the FDO's interrupt, where
 *                   one is connected
 *  STEP_DROP_LINE   mask and disconnect a connected line before lowering
 *  STEP_LOG         the answer logged as unexpected
 *  STEP_STOP_GONE   HcStop as gone, including the interrupt disconnect
 *  STEP_RELEASE     HcRelease after disconnect and close; the core's memory
 *                   kept unless it answers USB_OK
 *  STEP_LOWER       PoSetPowerState with the low state, PoStartNextPowerIrp,
 *                   the request passed down: the state lowered
 *
 *  F_NORESUME       the wake makes no resume
 *  F_REPORT         the FDO reported failed (at the wake, after a suspend;
 *                   after the request completes, after a resume), unless a
 *                   surprise removal has come
 *  F_KEEP           the core's memory kept until Windows restarts whatever
 *                   the release answers
 *  F_RESTART        the restart after USB_ERR_LOST (RdcuEhciRestartStep)
 *  F_LOG            a restart's answer logged as unexpected
 */
#define RDCU_EHCI_STEP_SYNC         1
#define RDCU_EHCI_STEP_LOG          2
#define RDCU_EHCI_STEP_STOP_GONE    3
#define RDCU_EHCI_STEP_DROP_LINE   4
#define RDCU_EHCI_STEP_RELEASE      5
#define RDCU_EHCI_STEP_LOWER        6

#define RDCU_EHCI_F_NORESUME        0x01UL
#define RDCU_EHCI_F_REPORT          0x02UL
#define RDCU_EHCI_F_KEEP            0x04UL
#define RDCU_EHCI_F_RESTART         0x08UL
#define RDCU_EHCI_F_LOG             0x10UL

#define RDCU_EHCI_STEPS_MAX         8

/* At a device request to D1, D2 or D3, by UsbSuspendController's answer
   (section 5.4.3): the state is lowered last on every path. */
int RdcuEhciSuspendPlan(int Status, RDCU_EHCI_U8 *Steps, int Max, RDCU_EHCI_U32 *Flags);

/* By UsbResumeController's answer (section 5.4.4, steps 5 and 6); its
   USB_ERR_LOST answers F_RESTART alone, the restart made by
   RdcuEhciRestartStep. */
int RdcuEhciResumePlan(int Status, RDCU_EHCI_U8 *Steps, int Max, RDCU_EHCI_U32 *Flags);

/* The stop of a suspended controller as gone, with no register read: at a
   D0 or S0 request failed below, a D0 that cannot be requested, or a
   header still different after its write (sections 5.4.2 and 5.4.4). */
int RdcuEhciGonePlan(RDCU_EHCI_U8 *Steps, int Max, RDCU_EHCI_U32 *Flags);

/*
 * The wake's gate (section 5.4.4, step 2; sections 5.4.2 and 5.4.6, the
 * rows of D0 or S0 failed below and of a power request that cannot be
 * made): what is done to the controller once the lower drivers have
 * answered, by whether they succeeded (LowerOk), whether the controller
 * was suspended with its devices kept (Suspended: its suspend answered
 * USB_OK) and whether it was stopped for the sleep (SleepStopped, question
 * 298), with the suspend's flags (SuspendFlags). IRQL: any.
 *
 *  WAKE_RESUME   the header checked, then UsbResumeController
 *  WAKE_START    the header checked, then the restart's start and interrupt
 *                (a controller stopped and released for the sleep)
 *  WAKE_GONE     no register read: the controller stopped as gone
 *                (STEP_STOP_GONE), disconnected, released, memory kept,
 *                reported failed
 *  WAKE_REPORT   nothing done to the core; reported failed
 *  WAKE_NONE     nothing done, nothing reported
 */
#define RDCU_EHCI_WAKE_RESUME       1
#define RDCU_EHCI_WAKE_START        2
#define RDCU_EHCI_WAKE_GONE         3
#define RDCU_EHCI_WAKE_REPORT       4
#define RDCU_EHCI_WAKE_NONE         5
#define RDCU_EHCI_WAKE_STOP         6

int RdcuEhciWakeGate(int LowerOk, int Suspended, int SleepStopped, RDCU_EHCI_U32 SuspendFlags);

/*
 * The configuration header at D0 (section 5.4.4; question 293): Base
 * Address Register 0 (offset 10h) and the command register's Memory Space
 * Enable (offset 04h, bit 1) compared with what they read at the start.
 * HDR_SAME: nothing to write. HDR_WRITE: *WriteBar is the start's BAR0 and
 * *WriteCmd the command as it reads now with Memory Space Enable set, bus
 * mastering left as it is (the core's resume turns it on). Called again
 * after the write, HDR_WRITE means still different: the controller stopped
 * as gone. IRQL: any.
 */
#define RDCU_EHCI_HDR_SAME          0
#define RDCU_EHCI_HDR_WRITE         1
#define RDCU_EHCI_CMD_MSE           0x0002UL

int RdcuEhciHeaderCheck(RDCU_EHCI_U32 StartBar, RDCU_EHCI_U32 StartCmd, RDCU_EHCI_U32 NowBar,
                        RDCU_EHCI_U32 NowCmd, RDCU_EHCI_U32 *WriteBar, RDCU_EHCI_U32 *WriteCmd);

/*
 * The restart after USB_ERR_LOST, or of a controller stopped for the sleep
 * (section 5.4.4, step 6; question 294): the next stage after a stage's
 * answer, the flags of its outcome added to *Flags. Result is the
 * controller's status for the release and the start.
 *
 *  RS_RELEASE     HcRelease after disconnect and close: USB_OK, then START; USB_ERR_DMAKEPT,
 *                 DONE with F_KEEP and F_REPORT; any other answer (not
 *                 expected after a stop), DONE with F_LOG, F_KEEP and
 *                 F_REPORT
 *  RS_START       HcStart connects first where possible. On failure it
 *                 handles the disconnect and close, then DONE with F_REPORT
 *                 (the caller reads DmaKept). On success, DONE.
 *  RS_DONE        the end
 */
#define RDCU_EHCI_RS_RELEASE        2
#define RDCU_EHCI_RS_START          3
#define RDCU_EHCI_RS_DONE           6

int RdcuEhciRestartStep(int Stage, int Result, RDCU_EHCI_U32 *Flags);

/*
 * The PCI power management capability's offset in a function's header
 * (PCI Bus Power Management Interface Specification 1.1, sections 3.1 and
 * 3.2: Capabilities List bit 4 of the status register at 06h, the pointer
 * at 34h, capability ID 01h, PMCSR at the capability + 4, its bits 1:0 the
 * power state), from Len bytes of the header read from offset 0; 0 when
 * there is none or the list leaves the bytes read or loops. Logged at the
 * start and at each device request, so that a reading says which state the
 * function entered (section 5.4.10). IRQL: any.
 */
RDCU_EHCI_U32 RdcuEhciPmCap(const RDCU_EHCI_U8 *Hdr, RDCU_EHCI_U32 Len);

/*
 * The settings this host reads from the registry and answers the core's
 * OsGetConfig with (record 0015, section 8), in one list, so that the
 * registry reads (rdcu_ehci_os.c) and the answer below name the same rows;
 * each is written by rdcuehci.inf and documented in
 * docs/using/settings-ehci.md. RdcUsbHubMultiTt is the shared hub class's,
 * asked at the attach of each high-speed hub that reports multiple TTs
 * (rdc-usb-core record 0046, sections 3.4 and 13.4). RdcUsbOhciOutPackets
 * is the OHCI core's (hcohci.c, read at its start; rdc-usb-core record
 * 0009), read on every system since the image reads its one list on each
 * (design record 0052, section 5.4). Not here, and so
 * answered with the core's own default: RdcUsbMaxPciBus. The host uses
 * RdcUsbInterruptMode to choose RDCU_START.IrqMode. RdcUsbAmdSmbusRev is
 * answered from the machine, not the registry (section 3.5).
 * RdcUsbForceBulkOnly and RdcUsbBulkOnlyOwnId are this host's own, never
 * asked by the core: the inputs of a storage drive's transport (design
 * record 0079, section 2; RdcuEhciXportFlags), read as the other rows but
 * row 0 are, the driver key first, and latched into each controller's host
 * state at its start.
 */
#define RDCU_EHCI_SETTING_NAMES(X)  \
    X("RdcUsbLogVerbosity")         \
    X("RdcUsbVendorConfig")         \
    X("RdcUsbDisableControllers")   \
    X("RdcUsbUsb3Hubs")             \
    X("RdcUsbHubMultiTt")           \
    X("RdcUsbOhciOutPackets")       \
    X("RdcUsbForceBulkOnly")        \
    X("RdcUsbBulkOnlyOwnId")        \
    X("RdcUsbInterruptMode")        \
    X("RdcUsbIsoBeforeInterrupt")
#define RDCU_EHCI_SETTING_COUNT     10

/*
 * Row 0, RdcUsbLogVerbosity, is a level of the one logging scale
 * (src/include/rdculvl.h; design record 0064, section 9.3), read as
 * rdcuxhci.sys reads it: the key for every controller first, then the
 * driver key (question 1639). The core asks it as RdcUsbDebugLevel, its
 * shared layer's UsbDebugLevel: the answer is the level's UsbDebugLevel
 * from the scale's table, absent the default level's, a value above 2 read
 * as 2 (RdcuEhciDebugLevel).
 */
#define RDCU_EHCI_ROW_LOG           0
#define RDCU_EHCI_ROW_INTERRUPT_MODE 8

/* The WDM interrupt descriptor values, checked against the kit in pnp.c. */
#define RDCU_EHCI_INT_LATCHED      1U
#define RDCU_EHCI_INT_SHARE_SHARED 3U

/* Record 0023, section 13.10. */
#define RDCU_EHCI_IRQ_LOOK_MS 100UL

typedef struct {
    unsigned Looks;
    RDCU_EHCI_U32 FirstMs;
    RDCU_EHCI_U32 FirstDone;
    RDCU_EHCI_U32 PrevDone;
} RDCU_EHCI_IRQ_STALE;

/* IRQL: any; no lock required. */
RDCU_EHCI_U32 RdcuEhciIrqDefault(int Present, RDCU_EHCI_U32 Value,
                              RDCU_EHCI_U32 Type);
RDCU_EHCI_U32 RdcuEhciIrqMode(RDCU_EHCI_U32 Preference, int Granted, int Message);
void RdcuEhciIrqParameters(unsigned Flags, unsigned Share, int *Latched, int *Shared);
RDCU_EHCI_U32 RdcuEhciIrqStartMode(int Connected);
int RdcuEhciIrqArmAt(RDCU_EHCI_U32 Step, int Connected);
int RdcuEhciIrqSyncNeeded(int Connected);
int RdcuEhciIrqDisconnectOwed(int Connected, int Polled);
int RdcuEhciIrqLineActive(int Connected, int Polled, int Suspended, int Cancelled);

/* IRQL: any; caller serializes access to Look. */
int RdcuEhciIrqStale(RDCU_EHCI_IRQ_STALE *Look, RDCU_EHCI_U32 PrevClaims,
                    RDCU_EHCI_U32 Claims, int HaveDone, RDCU_EHCI_U32 Done,
                    RDCU_EHCI_U32 NowMs);

/* The UsbDebugLevel for row 0 as read: Present 0 the default level's.
 * IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDebugLevel(RDCU_EHCI_U32 Value, RDCU_EHCI_U8 Present);

/*
 * The answer to OsGetConfig(Name, Default) from the settings as last read:
 * for the row of RDCU_EHCI_SETTING_NAMES that is Name, Values[row] where
 * Present[row] is not 0, else Default; Default for a name not in the list;
 * for RdcUsbDebugLevel, the core's name for row 0, RdcuEhciDebugLevel's
 * answer.
 * The value is passed as read, unchecked: what a value means is the core's
 * (record 0046, section 3.4: any RdcUsbHubMultiTt but 1 is taken as 0).
 * IRQL: any; no lock held by this function.
 */
RDCU_EHCI_U32 RdcuEhciSettingAnswer(const char *Name, RDCU_EHCI_U32 Default,
                                    const RDCU_EHCI_U32 *Values,
                                    const RDCU_EHCI_U8 *Present);

/*
 * The service-pack check's log (record 0015, section 6.4, "Both families";
 * question 1778): 1 when the installer's RdcUsbEhciSystemOwn value, read at
 * the start, says the system's own EHCI driver is now installed (Present
 * not 0 and Value 1, the installer's reading that the system INF names
 * PCI\CC_0C0320 with the service usbehci), and it has not been logged yet
 * this start (Logged 0). The value is written by the installer, not the INF.
 * IRQL: any.
 */
int RdcuEhciSystemOwnLog(RDCU_EHCI_U32 Value, RDCU_EHCI_U8 Present, int Logged);

/*
 * The UHCI and OHCI controllers on NT 3.1 to 4.0 and Windows 95 (design
 * record 0052, sections 5.1 to 5.3): the pure parts of its step 1, not yet
 * called by the driver (step 2 takes them into the gate, the port I/O and
 * the start).
 *
 * The class codes, the top three bytes of the dword at 08h (UHCI: class
 * 0Ch, subclass 03h, interface 00h; OHCI: interface 10h), and the two kinds
 * of register window: memory from the base address register at 10h (OHCI,
 * EHCI), I/O ports from the one at 20h (UHCI), each read as rdc-usb-core's
 * discovery reads it (usbdisc.c, AddControllerAt).
 */
#define RDCU_EHCI_CLASS_UHCI    0x0C0300UL
#define RDCU_EHCI_CLASS_OHCI    0x0C0310UL
/* A port above this is not an x86 I/O port. */
#define RDCU_EHCI_PORT_LAST     0xFFFFUL

/*
 * RdcuEhciIsOwned for the three types: the function's window (RdcuHcWindow) is
 * one of the Count rows of Owned[] with the same kind in Kinds[]; a row of
 * address 0 or kind RDCU_WINDOW_NONE matches nothing. An EHCI's answer
 * equals RdcuEhciIsOwned's where every row's kind is memory. IRQL: any.
 */
int RdcuEhciHcIsOwned(RDCU_EHCI_U32 ClassReg, RDCU_EHCI_U32 Bar0, RDCU_EHCI_U32 Bar4,
                      const RDCU_EHCI_U32 *Owned, const RDCU_EHCI_U8 *Kinds,
                      RDCU_EHCI_U32 Count);

/*
 * Whether Size bytes (1, 2 or 4) at Port lie wholly inside one of the
 * Count port rows (Kinds[i] RDCU_WINDOW_IO, Starts[i] not 0, Lens[i]
 * bytes): the only ports the core's OsIn* and OsOut* may reach (record
 * 0052, section 5.2). 0 for any other size, a memory row, a free row or a
 * row shorter than Size. IRQL: any.
 */
RDCU_EHCI_U32 RdcuEhciPackPortWindow(RDCU_EHCI_U32 Base, RDCU_EHCI_U32 Length);
int RdcuEhciPackedPortContains(RDCU_EHCI_U32 Row, RDCU_EHCI_U32 Port, RDCU_EHCI_U32 Size);
int RdcuEhciPortInWindow(RDCU_EHCI_U32 Port, RDCU_EHCI_U32 Size,
                         const RDCU_EHCI_U32 *Starts, const RDCU_EHCI_U32 *Lens,
                         const RDCU_EHCI_U8 *Kinds, RDCU_EHCI_U32 Count);

/*
 * One partial resource descriptor of a start, as much of it as the choice
 * below reads: Kind RDCU_WINDOW_MEMORY for CmResourceTypeMemory,
 * RDCU_WINDOW_IO for CmResourceTypePort, RDCU_WINDOW_NONE for any
 * other; the start's low and high dwords and the length.
 */
typedef struct _RDCU_EHCI_RES {
    RDCU_EHCI_U8    Kind;
    RDCU_EHCI_U32   Low;
    RDCU_EHCI_U32   High;
    RDCU_EHCI_U32   Length;
} RDCU_EHCI_RES;

#define RDCU_EHCI_PICK_OK           0
#define RDCU_EHCI_PICK_NONE         1   /* no memory and no port window */
#define RDCU_EHCI_PICK_HIGH         2   /* the memory window at 4 GB or above, or at 0 */
#define RDCU_EHCI_PICK_PORT_XLATE   3   /* the port not translated to itself */
#define RDCU_EHCI_PICK_PORT_RANGE   4   /* the port at 0, of no length, or past FFFFh */

/*
 * The controller FDO's choice of its register window from its start's raw
 * and translated lists, Count descriptors each, paired by index (record
 * 0052, section 5.3): the first index whose two descriptors are both
 * memory, refused when its raw start is at or above 4 GB or 0, or its
 * translated start is at or above 4 GB on VMM; else the first index whose
 * raw descriptor is a port,
 * refused unless its translated descriptor is a port at the same address
 * and the port lies inside 1 to FFFFh with its length. *Index and *Kind
 * the window chosen (also on a refusal of that window); RDCU_EHCI_PICK_NONE
 * with *Kind RDCU_WINDOW_NONE where there is neither. IRQL: any; no lock held.
 */
RDCU_EHCI_U32 RdcuEhciPickWindow(const RDCU_EHCI_RES *Raw, const RDCU_EHCI_RES *Tr,
                                 RDCU_EHCI_U32 Count, RDCU_EHCI_U32 Vmm,
                                 RDCU_EHCI_U32 *Index, RDCU_EHCI_U32 *Kind);

/*
 * Design record 0052, steps 2 and 3: what the host learns of a
 * controller's type (section 5.8) and the root hub ids (section 5.6).
 *
 * The types, rdc-usb-core's HC_UHCI, HC_OHCI and HC_EHCI (usbnt.h; the
 * driver's build holds them equal, rdcu_ehci_os.c), and RDCU_EHCI_HC_NONE
 * for a class code that is none of the three.
 */
#define RDCU_EHCI_HC_UHCI       0UL
#define RDCU_EHCI_HC_OHCI       1UL
#define RDCU_EHCI_HC_EHCI       2UL
#define RDCU_EHCI_HC_NONE       0xFFUL

/* The type of a function by its class register, the dword at 08h. IRQL:
   any. */
RDCU_EHCI_U32 RdcuEhciHcType(RDCU_EHCI_U32 ClassReg);

/* The type an FDO is taken for until its function is found, and when it is
   not (question 1213): a port window's a UHCI, a memory window's an EHCI,
   as every FDO was before this record; RDCU_EHCI_HC_NONE for no window.
   IRQL: any. */
RDCU_EHCI_U32 RdcuEhciWindowType(RDCU_EHCI_U32 Kind);

/*
 * A started controller's row with its window's kind (section 5.1): as
 * RdcuEhciOwnedAdd, the kind kept beside the raw start from the add to the
 * sweep, so that a port window and a memory window of the same number are
 * never taken for each other. 0 for a kind that is neither memory nor
 * port. RdcuEhciOwnedAdd(T, Raw) is this with RDCU_WINDOW_MEMORY. IRQL:
 * any; the caller serializes.
 */
RDCU_EHCI_U32 RdcuEhciOwnedAddKind(RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 Kind);

/* RdcuEhciOwnedReachable, each row's kind into Kinds[RDCU_EHCI_OWNED_MAX]
   beside it, RDCU_WINDOW_NONE for a free row. IRQL: any; the caller
   serializes. */
void RdcuEhciOwnedReachableKinds(const RDCU_EHCI_OWNED *T, RDCU_EHCI_U32 *Out,
                                 RDCU_EHCI_U8 *Kinds);

/*
 * RdcuEhciFindController for the three types (section 5.8, the function's
 * lookup at the start): the first function, in the same walk, whose window
 * (RdcuHcWindow) is of kind Kind at Raw; *ClassReg its class register,
 * whose type the FDO takes. Read as RdcuEhciSmbusRev's Read, at least
 * RDCU_EHCI_FIND_HC_HDR_LEN bytes from offset 0, so that a UHCI's register
 * at 20h is read; a function read shorter does not match. 1 with *Bus,
 * *Dev, *Fn and *ClassReg set; 0 when none matches, Raw is 0, Kind is
 * neither memory nor port, or bus 0 cannot be read. IRQL: as Read needs; no
 * lock held by this function.
 */
#define RDCU_EHCI_FIND_HC_HDR_LEN   0x24UL

int RdcuEhciFindHc(RDCU_EHCI_CFG_READ Read, void *Ctx, RDCU_EHCI_U32 MaxBus,
                   RDCU_EHCI_U32 Raw, RDCU_EHCI_U32 Kind, RDCU_EHCI_U32 *Bus,
                   RDCU_EHCI_U32 *Dev, RDCU_EHCI_U32 *Fn, RDCU_EHCI_U32 *ClassReg);

/*
 * The configuration header at D0 by the window's kind (section 5.8): the
 * register the start saves and the D0 check compares and restores, at 10h
 * for a memory window and at 20h for a UHCI's port window
 * (RdcuEhciHeaderBar), and the enable checked, Memory Space Enable
 * (Command bit 1) or I/O Space Enable (bit 0). Otherwise as
 * RdcuEhciHeaderCheck, which is this with RDCU_WINDOW_MEMORY. IRQL: any.
 */
#define RDCU_EHCI_CMD_IOSE          0x0001UL

RDCU_EHCI_U32 RdcuEhciHeaderBar(RDCU_EHCI_U32 Kind);
int RdcuEhciHeaderCheckKind(RDCU_EHCI_U32 Kind, RDCU_EHCI_U32 StartBar, RDCU_EHCI_U32 StartCmd,
                            RDCU_EHCI_U32 NowBar, RDCU_EHCI_U32 NowCmd,
                            RDCU_EHCI_U32 *WriteBar, RDCU_EHCI_U32 *WriteCmd);

/*
 * The hand-back to the firmware by the controller's type (section 5.8;
 * question 1212): an EHCI's as RdcuEhciHandBack, by its companions
 * (HCSPARAMS); a UHCI's or an OHCI's at the same points and never after a
 * stop made as gone, HcsParams neither read nor used, what is given back
 * then decided by the core's own preflight (UsbBiosReturn; rdc-usb-core
 * record 0043). Any other type is taken as an EHCI. IRQL: any; no lock
 * held by this function, none asked of its caller.
 */
int RdcuEhciHandBackHc(int Point, int Gone, RDCU_EHCI_U32 Type, RDCU_EHCI_U32 HcsParams);

/*
 * Which root hub a hub request reaches, for the capabilities answers
 * (RdcuEhciHubCaps, RdcuEhciHubCapsEx; section 5.8): none, an EHCI's, or a
 * UHCI's or an OHCI's, whose root hub is not USB 2.0 capable. The value of
 * a root hub before this record, 1, is an EHCI's. IRQL: any.
 */
#define RDCU_EHCI_ROOT_NONE         0
#define RDCU_EHCI_ROOT_USB2         1
#define RDCU_EHCI_ROOT_USB1         2

int RdcuEhciRootKind(RDCU_EHCI_U32 Type);

/*
 * The root hub's ids by its controller's type (section 5.6; question
 * 1055): USB\RDCUUHCI_ROOT_HUB, USB\RDCUOHCI_ROOT_HUB, and
 * USB\RDCUEHCI_ROOT_HUB for an EHCI and any other type; and the name it
 * gives Windows, approved by the maintainers (roadmap question 30):
 * "USB Root Hub (RDC)" for a UHCI's and an OHCI's,
 * "USB 2.0 Root Hub (RDC)" for the others, as before. IRQL: any.
 */
#define RDCU_EHCI_ID_ROOT_HUB_UHCI  "USB\\RDCUUHCI_ROOT_HUB"
#define RDCU_EHCI_ID_ROOT_HUB_OHCI  "USB\\RDCUOHCI_ROOT_HUB"
#define RDCU_EHCI_TEXT_ROOT_HUB     "USB 2.0 Root Hub (RDC)"
#define RDCU_EHCI_TEXT_ROOT_HUB_1X  "USB Root Hub (RDC)"

const char *RdcuEhciRootHubId(RDCU_EHCI_U32 Type);
const char *RdcuEhciRootHubText(RDCU_EHCI_U32 Type);

/* ------------------------------------------------------------------ */
/* The user-mode door (design record 0020)                             */
/* ------------------------------------------------------------------ */

typedef unsigned short RDCU_EHCI_U16;

/* The NTSTATUS values the door's pure parts answer (ntstatus.h). */
#define RDCU_EHCI_ST_SUCCESS            0x00000000UL
#define RDCU_EHCI_ST_UNSUCCESSFUL       0xC0000001UL
#define RDCU_EHCI_ST_INVALID_PARAMETER  0xC000000DUL
#define RDCU_EHCI_ST_INVALID_REQUEST    0xC0000010UL    /* STATUS_INVALID_DEVICE_REQUEST */
#define RDCU_EHCI_ST_BUFFER_TOO_SMALL   0xC0000023UL
#define RDCU_EHCI_ST_CANCELLED          0xC0000120UL
#define RDCU_EHCI_ST_NO_RESOURCES       0xC000009AUL    /* STATUS_INSUFFICIENT_RESOURCES */
#define RDCU_EHCI_ST_NOT_READY          0xC00000A3UL    /* STATUS_DEVICE_NOT_READY */
#define RDCU_EHCI_ST_NOT_CONNECTED      0xC000009DUL    /* STATUS_DEVICE_NOT_CONNECTED */

/* The codes the door answers (usbioctl.h; record 0020, sections 4.2 and
   4.3): FILE_DEVICE_USB (22h), FILE_ANY_ACCESS, METHOD_BUFFERED. 0x220408
   is the root hub's name on the controller and node information on a
   hub. */
#define RDCU_EHCI_IOCTL_ROOT_HUB_NAME   0x220408UL
#define RDCU_EHCI_IOCTL_NODE_INFO       0x220408UL
#define RDCU_EHCI_IOCTL_CONN_INFO       0x22040CUL
#define RDCU_EHCI_IOCTL_DESCRIPTOR      0x220410UL
#define RDCU_EHCI_IOCTL_CONN_NAME       0x220414UL
#define RDCU_EHCI_IOCTL_CONN_KEY        0x220420UL
#define RDCU_EHCI_IOCTL_HCD_KEY         0x220424UL
#define RDCU_EHCI_IOCTL_HUB_CAPS        0x22043CUL
#define RDCU_EHCI_IOCTL_CONN_ATTR       0x220440UL
#define RDCU_EHCI_IOCTL_CONN_INFO_EX    0x220448UL
#define RDCU_EHCI_IOCTL_HUB_CAPS_EX     0x220450UL

/* The log's combined export on the controller (design record 0064;
   rdculogx.h's RDCU_LGX_IOCTL, which rdcu_ehci_door.c holds it to):
   FILE_DEVICE_UNKNOWN (22h), function 0xA4C, METHOD_BUFFERED,
   FILE_ANY_ACCESS, as rdcuxhci.sys answers it. */
#define RDCU_EHCI_IOCTL_LOGX            0x222930UL

/* Which door a request reached. */
#define RDCU_EHCI_DOOR_CTRL     0   /* the controller FDO */
#define RDCU_EHCI_DOOR_HUB      1   /* the root hub's FDO or a hub's */
#define RDCU_EHCI_DOOR_COMP     2   /* a composite's FDO: nothing answered */

/* What a code does (RdcuEhciDoorRoute). */
#define RDCU_EHCI_DR_REFUSE     0   /* STATUS_INVALID_DEVICE_REQUEST */
#define RDCU_EHCI_DR_HCD_KEY    1
#define RDCU_EHCI_DR_ROOT_NAME  2
#define RDCU_EHCI_DR_NODE_INFO  3
#define RDCU_EHCI_DR_CONN_INFO  4
#define RDCU_EHCI_DR_CONN_EX    5
#define RDCU_EHCI_DR_DESCRIPTOR 6
#define RDCU_EHCI_DR_CONN_NAME  7
#define RDCU_EHCI_DR_CONN_KEY   8
#define RDCU_EHCI_DR_HUB_CAPS   9
#define RDCU_EHCI_DR_CONN_ATTR  10
#define RDCU_EHCI_DR_HUB_CAPS_EX 11
#define RDCU_EHCI_DR_LOGX       12

/*
 * The route of a device control on a door (record 0020, sections 4.1 to
 * 4.3): a code whose transfer type is not METHOD_BUFFERED is refused
 * before its function is read (section 4.1); on the controller the two
 * name requests and the log's export (design record 0064); on a hub the ten requests of section 4.3; anything else,
 * and everything on a composite's FDO, refused. The requestor's mode does
 * not enter. IRQL: any.
 */
RDCU_EHCI_U32 RdcuEhciDoorRoute(RDCU_EHCI_U32 Door, RDCU_EHCI_U32 Code);

/*
 * usbport's and usbhub's two-call name answer: Out of OutLen bytes holds
 * Header bytes (the last four ActualLength) and then the name. A buffer
 * that cannot hold the header and one character is TOO_SMALL; one that
 * holds them gets ActualLength (Header plus the name and its NUL) and
 * success, with the name when it all fits, else an empty name. *Info the
 * bytes written. Chars excludes the NUL. IRQL: any.
 */
RDCU_EHCI_U32 RdcuEhciDoorName(RDCU_EHCI_U8 *Out, RDCU_EHCI_U32 OutLen, RDCU_EHCI_U32 Header,
                               const RDCU_EHCI_U16 *Name, RDCU_EHCI_U32 Chars,
                               RDCU_EHCI_U32 *Info);

/* Prefix, stem and decimal N into Out of Cap characters, NUL-terminated;
   the characters before the NUL, 0 when it does not fit. IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorFormat(RDCU_EHCI_U16 *Out, RDCU_EHCI_U32 Cap, const char *Prefix,
                                 const char *Stem, RDCU_EHCI_U32 N);

/* The hub descriptor's fields the node information carries (usb100.h's
   USB_HUB_DESCRIPTOR; USB 2.0, section 11.23.2.1). */
typedef struct _RDCU_EHCI_HUBDESC {
    RDCU_EHCI_U32   Ports;          /* bNbrPorts */
    RDCU_EHCI_U32   Characteristics;/* wHubCharacteristics */
    RDCU_EHCI_U32   PowerGood;      /* bPwrOn2PwrGood, in its 2 ms units */
    RDCU_EHCI_U32   Current;        /* bHubContrCurrent */
} RDCU_EHCI_HUBDESC;

/* The root hub's (record 0020, section 5.1): Ports root ports,
   wHubCharacteristics 0009h, bPwrOn2PwrGood 10, as rdcuxhci.sys answers
   its root hub. IRQL: any. */
void RdcuEhciRootHubDesc(RDCU_EHCI_U32 Ports, RDCU_EHCI_HUBDESC *D);

/* A hub descriptor read from a hub (type 29h, at least 7 bytes and no
   longer than its own bLength says): 1 and *D its fields; else 0 and *D
   with Ports Fallback (USB_DEV.HubPorts) and every other field 0 (section
   5.1). IRQL: any. */
int RdcuEhciHubDescParse(const RDCU_EHCI_U8 *Data, RDCU_EHCI_U32 Len, RDCU_EHCI_U32 Fallback,
                         RDCU_EHCI_HUBDESC *D);

/* Whether a hub is bus-powered: its configuration descriptor's
   bmAttributes with the self-powered bit (40h) clear (USB 2.0, section
   9.6.3). IRQL: any. */
int RdcuEhciBusPowered(RDCU_EHCI_U32 Attributes);

/* IOCTL_USB_GET_NODE_INFORMATION's 4Ch bytes (usbioctl.h, pack(1)):
   NodeType UsbHub, the hub descriptor, HubIsBusPowered at byte 75; every
   removable and power-mask bit 0. TOO_SMALL below 4Ch. IRQL: any. */
#define RDCU_EHCI_NODE_INFO_BYTES   0x4CUL
RDCU_EHCI_U32 RdcuEhciNodeInfo(RDCU_EHCI_U8 *Out, RDCU_EHCI_U32 OutLen, const RDCU_EHCI_HUBDESC *D,
                               int BusPowered, RDCU_EHCI_U32 *Info);

/* A connection's status (usbioctl.h's USB_CONNECTION_STATUS). */
#define RDCU_EHCI_CONN_NONE         0   /* NoDeviceConnected */
#define RDCU_EHCI_CONN_CONNECTED    1   /* DeviceConnected */
#define RDCU_EHCI_CONN_FAILED       2   /* DeviceFailedEnumeration */

/* The speed classes the door reads, its own so this file needs nothing of
   the core (the driver maps usbnt.h's USB_SPEED_*). */
#define RDCU_EHCI_SPD_LOW           0
#define RDCU_EHCI_SPD_FULL          1
#define RDCU_EHCI_SPD_HIGH          2

/* The pipes listed in a connection answer: at most 30 (section 5.2). */
#define RDCU_EHCI_CONN_PIPES        30
#define RDCU_EHCI_CONN_INFO_BYTES   35UL    /* the fixed part */
#define RDCU_EHCI_PIPE_INFO_BYTES   11UL    /* USB_PIPE_INFO */

typedef struct _RDCU_EHCI_CONN {
    RDCU_EHCI_U32   Status;         /* RDCU_EHCI_CONN_* */
    RDCU_EHCI_U8    DevDesc[18];
    RDCU_EHCI_U32   ConfigValue;
    RDCU_EHCI_U32   Speed;          /* RDCU_EHCI_SPD_* */
    RDCU_EHCI_U32   IsHub;          /* a hub whose name was made */
    RDCU_EHCI_U32   Address;
    RDCU_EHCI_U32   Pipes;          /* open pipes, however many fit */
    RDCU_EHCI_U8    Pipe[RDCU_EHCI_CONN_PIPES][7];  /* endpoint descriptors */
} RDCU_EHCI_CONN;

/*
 * USB_NODE_CONNECTION_INFORMATION and its _EX form (Ex) written over the
 * request in Buf (record 0020, section 5.2): ConnectionIndex kept, the
 * device descriptor, CurrentConfigurationValue, byte 23 LowSpeed (plain)
 * or Speed 0 low, 1 full, 2 high (_EX), DeviceIsHub, DeviceAddress,
 * NumberOfOpenPipes the device's count, ConnectionStatus, then as many
 * pipe records as fit, ScheduleOffset 0. A connection not connected reads
 * Speed 0. TOO_SMALL for an input below 4 bytes or an output below the
 * fixed part. *Info the bytes written. IRQL: any.
 */
RDCU_EHCI_U32 RdcuEhciConnInfo(RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen, RDCU_EHCI_U32 OutLen,
                               int Ex, const RDCU_EHCI_CONN *C, RDCU_EHCI_U32 *Info);

/* The port a request names (its first ULONG), 0 when the input is short.
   IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorPort(const RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen);

/* USB_NODE_CONNECTION_ATTRIBUTES (12 bytes): ConnectionIndex kept,
   ConnectionStatus, PortAttributes 0. TOO_SMALL for an input below 4
   bytes or an output below 12. IRQL: any. */
#define RDCU_EHCI_CONN_ATTR_BYTES   12UL
RDCU_EHCI_U32 RdcuEhciConnAttr(RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen, RDCU_EHCI_U32 OutLen,
                               RDCU_EHCI_U32 Status, RDCU_EHCI_U32 *Info);

/* USB_HUB_CAPABILITIES (a ULONG, HubIs2xCapable bit 0): 1 for an EHCI's
   root hub and a high-speed hub, 0 for a UHCI's or an OHCI's root hub
   (Root RDCU_EHCI_ROOT_USB1; design record 0052, section 5.8) and a
   full-speed hub. Root is RDCU_EHCI_ROOT_*; Speed is read for a hub alone.
   IRQL: any. */
RDCU_EHCI_U32 RdcuEhciHubCaps(int Root, RDCU_EHCI_U32 Speed);

/* USB_HUB_CAPABILITIES_EX's flags: an EHCI's root hub high-speed capable,
   high speed and root (13h), no multiple TT; a UHCI's or an OHCI's root
   hub root alone (10h; record 0052, section 5.8); a hub high-speed capable and high
   speed when it is (3h), multiple TT capable from its descriptors (4h),
   multiple TT on (8h) only when the core selected the hub's multiple-TT
   setting (USB_DEV.HubMtt, rdc-usb-core record 0046; question 1158).
   IRQL: any. */
RDCU_EHCI_U32 RdcuEhciHubCapsEx(int Root, RDCU_EHCI_U32 Speed, int MttCapable, int MttOn);

/* A ULONG answer (the two capabilities requests) into Out: TOO_SMALL below
   4 bytes. IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDoorUlong(RDCU_EHCI_U8 *Out, RDCU_EHCI_U32 OutLen, RDCU_EHCI_U32 V,
                                RDCU_EHCI_U32 *Info);

/*
 * IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION (record 0020, sections 6.1
 * and 6.5): the 12-byte request (ConnectionIndex, bmRequest, bRequest,
 * wValue, wIndex, wLength) and its data after it.
 */
#define RDCU_EHCI_DESC_REQ_BYTES    12UL

typedef struct _RDCU_EHCI_DPLAN {
    RDCU_EHCI_U32   Port;
    RDCU_EHCI_U32   Value;          /* wValue: type << 8 | index */
    RDCU_EHCI_U32   Index;          /* wIndex */
    RDCU_EHCI_U32   Length;         /* wLength, within the output's room */
} RDCU_EHCI_DPLAN;

/* The request's own checks, usbhub's: TOO_SMALL for an input or an output
   shorter than the request, or a wLength above the output's room; else
   SUCCESS and *P. bmRequest and bRequest are not read. IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDescPlan(const RDCU_EHCI_U8 *Buf, RDCU_EHCI_U32 InLen, RDCU_EHCI_U32 OutLen,
                               RDCU_EHCI_DPLAN *P);

/* Where a descriptor comes from (section 6.1). */
#define RDCU_EHCI_DSRC_NONE         0   /* no device there: STATUS_INVALID_PARAMETER */
#define RDCU_EHCI_DSRC_DEVDESC      1   /* USB_DEV.DevDesc */
#define RDCU_EHCI_DSRC_CONFIG       2   /* USB_DEV.Config, the chosen index */
#define RDCU_EHCI_DSRC_FUNC         3   /* the device, through usbdi.c's entry */
#define RDCU_EHCI_DSRC_HUB          4   /* the device, by the core's UsbControl */
#define RDCU_EHCI_DSRC_GONE         5   /* neither a live function nor a hub's
                                           EP0: STATUS_DEVICE_NOT_CONNECTED */

/* What the connection holds, for the route. */
#define RDCU_EHCI_DHAS_DEVICE       0x1UL   /* a device the core holds */
#define RDCU_EHCI_DHAS_CONFIG       0x2UL   /* its copy of the chosen configuration */
#define RDCU_EHCI_DHAS_FUNC         0x4UL   /* a live function in usbdi.c */
#define RDCU_EHCI_DHAS_HUB          0x8UL   /* a hub, its EP0 the core's */

/* The route of section 6.1: the device descriptor (0100h) a copy; a
   configuration descriptor at the chosen index (ConfigIndex) the copy when
   held; anything else from the device, a hub's by UsbControl and any other
   device's through a live function. IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDescRoute(RDCU_EHCI_U32 Value, RDCU_EHCI_U32 ConfigIndex, RDCU_EHCI_U32 Has);

/* IoStatus.Information for an answer of Received bytes: the request and
   the bytes, never more than wLength. IRQL: any. */
RDCU_EHCI_U32 RdcuEhciDescInfo(const RDCU_EHCI_DPLAN *P, RDCU_EHCI_U32 Received);

/*
 * A forwarded request's ownership (record 0020, section 6.3), as a pure
 * machine the door drives under its locks: the state word, the deferred
 * cancel and the outer request's cancel routine under the cancel spin
 * lock, the reference count and the link under the controller's list spin
 * lock. Each event returns what its caller does next. IRQL: any; the
 * caller holds the lock each field names.
 */
#define RDCU_EHCI_FWD_BUILDING      0
#define RDCU_EHCI_FWD_SUBMITTING    1
#define RDCU_EHCI_FWD_SUBMITTED     2
#define RDCU_EHCI_FWD_COMPLETED     3

typedef struct _RDCU_EHCI_FWD {
    RDCU_EHCI_U32   State;          /* RDCU_EHCI_FWD_* */
    RDCU_EHCI_U32   CancelPending;  /* a cancel asked before Submitted */
    RDCU_EHCI_U32   Routine;        /* the outer request's cancel routine still set */
    RDCU_EHCI_U32   Refs;           /* inner, owner, submitter; walkers' */
    RDCU_EHCI_U32   Linked;         /* on the controller's list */
} RDCU_EHCI_FWD;

/* What a cancel asks (RdcuEhciFwdAskCancel, RdcuEhciFwdSubmitDone). */
#define RDCU_EHCI_FWDC_NONE         0   /* nothing: completed already */
#define RDCU_EHCI_FWDC_DEFER        1   /* the flag set: the submitter cancels */
#define RDCU_EHCI_FWDC_NOW          2   /* IoCancelIrp on the inner request now */

/* A context linked with its three references, Building, the outer
   request pended with its cancel routine set. */
void RdcuEhciFwdInit(RDCU_EHCI_FWD *F);

/* Building done, the entry about to be called: Submitting. */
void RdcuEhciFwdSubmitting(RDCU_EHCI_FWD *F);

/* The entry returned: Submitted unless the inner request already
   completed; NOW when a cancel was deferred and the state is Submitted,
   the flag then cleared; else NONE. */
RDCU_EHCI_U32 RdcuEhciFwdSubmitDone(RDCU_EHCI_FWD *F);

/* A cancel asked by the outer cancel, the cleanup, a remove, the device
   gone or the timeout: NOW in Submitted, DEFER (flag set) before it,
   NONE once completed. */
RDCU_EHCI_U32 RdcuEhciFwdAskCancel(RDCU_EHCI_FWD *F);

/* Any path but the cancel routine taking the outer request: 1 when the
   routine was still set (now cleared; the caller completes the outer
   request and drops the owner's reference), 0 when it was already
   cleared (the cancel routine, or an earlier taker, owns it). */
int RdcuEhciFwdTakeOuter(RDCU_EHCI_FWD *F);

/* The outer cancel routine ran (its routine already cleared by the I/O
   manager): it owns the outer request. */
void RdcuEhciFwdCancelRoutine(RDCU_EHCI_FWD *F);

/* The inner completion routine: Completed; returns RdcuEhciFwdTakeOuter's
   answer. The caller then drops the inner reference. */
int RdcuEhciFwdInnerDone(RDCU_EHCI_FWD *F);

/* A step of Building failed: Completed; returns RdcuEhciFwdTakeOuter's
   answer. The caller drops the inner request's reference (no inner
   request will run), the owner's when it took the outer request, and its
   own last. */
int RdcuEhciFwdBuildFailed(RDCU_EHCI_FWD *F);

/* A walker's reference: 1 and taken on a linked context, 0 otherwise. */
int RdcuEhciFwdRef(RDCU_EHCI_FWD *F);

/* A reference dropped: 1 when it was the last, the context then unlinked
   in the same step and freed by the caller after its lock; 0 otherwise.
   A drop on a context with no reference is ignored and answers 0. */
int RdcuEhciFwdDrop(RDCU_EHCI_FWD *F);

/*
 * An FDO's door count (record 0020, sections 4.1 and 6.3): open from the
 * FDO's first successful start, closed by its remove; every request in
 * dispatch or pended, and every forwarded request's context from its link
 * to its last release, holds one count. The remove closes the door and
 * then waits, holding no lock, until the count drains, the last leave
 * telling it. IRQL: any; the caller holds the FDO's list spin lock.
 */
typedef struct _RDCU_EHCI_GATE {
    RDCU_EHCI_U32   Open;           /* new requests admitted */
    RDCU_EHCI_U32   Count;          /* requests and contexts held */
} RDCU_EHCI_GATE;

/* Closed, nothing held: the door before the first start. */
void RdcuEhciGateInit(RDCU_EHCI_GATE *G);

/* The first successful start: open. A start after a stop finds it open. */
void RdcuEhciGateOpen(RDCU_EHCI_GATE *G);

/* A request arrives: SUCCESS and one count taken while the door is open;
   NOT_CONNECTED and nothing taken once it is closed. */
RDCU_EHCI_U32 RdcuEhciGateEnter(RDCU_EHCI_GATE *G);

/* A count given back: 1 when it was the last and the door is closed (the
   caller sets the remove's event after its lock), else 0. A leave with no
   count held is ignored and answers 0. */
int RdcuEhciGateLeave(RDCU_EHCI_GATE *G);

/* The remove closes the door: 1 when nothing is held (no wait), 0 when
   the remove waits for the last leave. */
int RdcuEhciGateClose(RDCU_EHCI_GATE *G);

/* A forwarded request's context, or a queued hub request, published
   (section 6.3, the cleanup's barrier): SUCCESS while the controller's
   door (G) and the receiving FDO's (Recv, NULL when none) are open and
   the handle's file object not yet marked by its cleanup; CANCELLED for a
   marked file object (the dispatch frees what it made, nothing
   published); NOT_CONNECTED for either door closed, so that a dispatch
   delayed across a hub FDO's remove is refused. Checked under both doors'
   locks, the controller's the one the cleanup marks under. */
RDCU_EHCI_U32 RdcuEhciGateLink(const RDCU_EHCI_GATE *G, const RDCU_EHCI_GATE *Recv, int FileMarked);


/*
 * The host of the host contract (rdc-usb-core design record 0056, step 9;
 * rdcuhost.h): the pure parts of its start, of its record of a device and
 * of its statuses. Each value of the contract repeated here is held equal
 * to the contract's by the driver's build (rdcu_ehci_os.c, rdcu_ehci_pnp.c
 * and rdcu_ehci_tree.c, OS_ASSERT), so this file still needs nothing of the
 * core.
 */

/* The contract's table of settings (rdcuhost.h, RDCU_SET_*, table version
   7) by index, and an entry's state. */
#define RDCU_EHCI_SET_XHCI_TIMEOUT  0
#define RDCU_EHCI_SET_OHCI_OUT      1
#define RDCU_EHCI_SET_DEBUG         2
#define RDCU_EHCI_SET_MTT           3
#define RDCU_EHCI_SET_USB3          4
#define RDCU_EHCI_SET_VENDOR        5
#define RDCU_EHCI_SET_SMBUS         6
#define RDCU_EHCI_SET_MAX_BUS       7
#define RDCU_EHCI_SET_EXTENDED_TBC  8
#define RDCU_EHCI_SET_ISO_QUEUE_MS  9
#define RDCU_EHCI_ISO_QUEUE_MS_DEFAULT 0UL
#define RDCU_EHCI_SET_PACKET_ALIGN  10
#define RDCU_EHCI_SET_DOORBELL_READBACK 11
#define RDCU_EHCI_PACKET_ALIGN_DEFAULT 1UL
#define RDCU_EHCI_DOORBELL_READBACK_DEFAULT 1UL
#define RDCU_EHCI_SET_ISO_BEFORE_INTERRUPT 12
#define RDCU_EHCI_ISO_BEFORE_INTERRUPT_DEFAULT 1UL
#define RDCU_EHCI_SET_COUNT         13
#define RDCU_EHCI_SET_VERSION       7
#define RDCU_EHCI_SET_ABSENT        0
#define RDCU_EHCI_SET_FOUND         1

/*
 * The table a start gives (RDCU_START.Settings), from the settings as read
 * (Values and Present, by the rows of RDCU_EHCI_SETTING_NAMES): each entry
 * the row of its setting where Present, else the default the interim
 * seam's core gave at its own read of it (OsGetConfig's second argument at
 * each call: RdcUsbOhciOutPackets 0, RdcUsbDebugLevel (row 0, always
 * found: RdcuEhciDebugLevel, the scale's default level), RdcUsbHubMultiTt 0,
 * RdcUsbUsb3Hubs 1, RdcUsbVendorConfig 1, RdcUsbIsoBeforeInterrupt 1
 * (rdc-usb-core record 0129), and RdcUsbMaxPciBus 255 and the
 * xHCI command timeout of 5,000 ms, which this host reads from no row);
 * RdcUsbAmdSmbusRev is Smbus, FOUND when it is an answer (0 to FFh), else
 * RDCU_EHCI_SMBUS_UNKNOWN and ABSENT. The isochronous queue entry is
 * always ABSENT with its default, as are the xHCI packet alignment and
 * doorbell read-back entries. Out[i] and State[i] for i below
 * RDCU_EHCI_SET_COUNT.
 */
void RdcuEhciStartSettings(const RDCU_EHCI_U32 *Values, const RDCU_EHCI_U8 *Present,
                           RDCU_EHCI_U32 Smbus, RDCU_EHCI_U32 *Out, RDCU_EHCI_U8 *State);

/*
 * Whether RdcUsbDisableControllers (Disable) leaves a controller of Type
 * (RDCU_EHCI_HC_*) alone: its bits as the interim seam's discovery read
 * them (rdc-usb-core usbdisc.c, ControllerWanted): 1 UHCI, 2 OHCI, 4 EHCI.
 */
int RdcuEhciTypeDisabled(RDCU_EHCI_U32 Type, RDCU_EHCI_U32 Disable);

/*
 * A string descriptor's text as the interim seam's core made it ASCII
 * (rdc-usb-core usbenum.c, ReadString), for the device's serial number,
 * manufacturer and product (question 1355): at most Got bytes of Desc,
 * none past its bLength; each 16-bit character in order up to a 0, leading
 * blanks skipped, U+2122 as 99h, U+2013 and U+2014 as '-', U+2018 and
 * U+2019 as an apostrophe, 20h to 7Eh and A0h to FFh as themselves, any
 * other as '?'; trailing blanks dropped; at most Size - 1 characters and a
 * 0. Returns 1, or 0 (Out empty) for no descriptor of the string type at
 * least 4 bytes long.
 */
int RdcuEhciStringAscii(const RDCU_EHCI_U8 *Desc, RDCU_EHCI_U32 Got, char *Out, RDCU_EHCI_U32 Size);

/*
 * The language the strings are read in, as that core chose it
 * (usbenum.c, ReadStrings): from string descriptor 0 as read (Got bytes,
 * Ok when its read succeeded), 0409h when it lists that language, else its
 * first; 0409h when it was not read or is shorter than 4 bytes.
 */
RDCU_EHCI_U32 RdcuEhciLangPick(const RDCU_EHCI_U8 *Desc, RDCU_EHCI_U32 Got, int Ok);

/* The contract's speeds (RDCU_SPEED_*: low 0, full 1, high 2, super 3,
   super plus 4) as the interim seam's (usbnt.h, USB_SPEED_*: full 0, low
   1, high 2, super 3), which usbdi.c, the tree and the door compare. */
#define RDCU_EHCI_SEAM_FULL     0
#define RDCU_EHCI_SEAM_LOW      1
#define RDCU_EHCI_SEAM_HIGH     2
#define RDCU_EHCI_SEAM_SUPER    3
RDCU_EHCI_U8 RdcuEhciSpeedSeam(RDCU_EHCI_U32 Speed);

/*
 * A status of the contract (rdcuhost.h, RDCU_E_*) as the interim seam's
 * value that the power path's plans read (RDCU_EHCI_R_*; RdcuEhciSuspendPlan,
 * RdcuEhciResumePlan, RdcuEhciRestartStep): 0 and -1 to -9 as they are
 * (the same on both); RDCU_E_LOST (-16) as RDCU_EHCI_R_LOST; RDCU_E_FAILED
 * (-13) as RDCU_EHCI_R_DMAKEPT when Kept (the core called RdcuSvcDmaKeep),
 * else RDCU_EHCI_R_IO; RDCU_E_REFUSED (-10) and RDCU_E_NOT_SUPPLIED (-11)
 * as RDCU_EHCI_R_BUSY; any other as RDCU_EHCI_R_IO.
 */
int RdcuEhciSeamStatus(long Status, int Kept);

/*
 * A storage drive's transport (design record 0079, section 1; question
 * 1900): the inputs of the core's pure policy (src/xhci/xhci_xport.h,
 * XhciXportChoose) from the two values as last read (section 2; question
 * 1901), each read as rdcuxhci.sys reads it, any value but 0 on:
 * XHCI_XPORT_F_FORCE_BOT for RdcUsbForceBulkOnly, XHCI_XPORT_F_BOT_OWN_ID
 * for RdcUsbBulkOnlyOwnId. Never XHCI_XPORT_F_SUPERSPEED or
 * XHCI_XPORT_F_HC_STREAMS: no device of an EHCI, UHCI or OHCI controller
 * has a SuperSpeed link, so UAS is always usable, streamless. IRQL: any.
 */
RDCU_EHCI_U32 RdcuEhciXportFlags(RDCU_EHCI_U32 ForceBulkOnly, RDCU_EHCI_U32 BulkOnlyOwnId);

/*
 * The transport of one function the bus makes, decided as rdcuxhci.sys's
 * hcdXportDecide decides it (src/wdm/rdcu_hcd_pdo.c): for a whole device
 * (Whole not 0) whose device class, DevDesc[4], is 0 and whose
 * configuration Cfg[0..CfgLen) has exactly one alternate-0 interface
 * (XhciXportSingleInterface), that interface; for a function of a split
 * composite device, its interface First where it has one interface
 * (IfCount 1) and no association (IadOffset 0). Cfg is the device's whole
 * configuration either way: XhciXportChoose reads only the interface's own
 * alternates. *Out (the core's XHCI_XPORT) is XhciXportChoose's answer under
 * Flags with every bit but the two of RdcuEhciXportFlags cleared; anything
 * else, a malformed descriptor included, leaves it XHCI_XPORT_NONE with
 * the reason XHCI_XPORT_WHY_NOT_UAS, a zero triple, ShortHardwareId 1 and
 * OwnId 0, and the function's ids are the ordinary ones. IRQL: any.
 */
struct _XHCI_XPORT;
void RdcuEhciXportDecide(const RDCU_EHCI_U8 *DevDesc, const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 CfgLen,
                         int Whole, RDCU_EHCI_U32 First, RDCU_EHCI_U32 IfCount, RDCU_EHCI_U32 IadOffset,
                         RDCU_EHCI_U32 Flags, struct _XHCI_XPORT *Out);

/*
 * A configuration a whole device's client selects on a High Speed link,
 * fitted to High Speed before the core is given it (design record 0079,
 * section 4; question 1903): Cfg[0..Len) the client's descriptor, Len its
 * wTotalLength. Copied into Out[0..Cap) with each SuperSpeed endpoint
 * companion (descriptor type 30h) and SuperSpeedPlus isochronous endpoint
 * companion (31h) left out, each bulk endpoint's wMaxPacketSize above 512
 * given as 512 (USB 2.0, section 5.8.3), and wTotalLength the fitted
 * length, which is returned. 0, Out unwritten beyond what it held, where
 * there is nothing to fit, and for a descriptor that is not sound (a
 * header shorter than 9 bytes or of another type, a wTotalLength that is
 * not Len, a descriptor whose bLength is below 2 or runs past Len) or an
 * Out shorter than Len: the caller then gives the client's descriptor as
 * it is, for the core to judge. IRQL: any; no lock held.
 */
#define RDCU_EHCI_DT_SS_COMPANION   0x30
#define RDCU_EHCI_DT_SSP_ISO_COMP   0x31
#define RDCU_EHCI_HS_BULK_MAX       512UL
RDCU_EHCI_U32 RdcuEhciFitHigh(const RDCU_EHCI_U8 *Cfg, RDCU_EHCI_U32 Len, RDCU_EHCI_U8 *Out,
                              RDCU_EHCI_U32 Cap);

#endif
