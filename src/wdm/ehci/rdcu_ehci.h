/*
 * rdcu_ehci.h - rdcuehci.sys, the EHCI driver for Windows 98 SE, ME and
 * 32-bit 2000 and XP (design record 0015), its first image: a host of
 * rdc-usb-core's host contract (rdcuhost.h; rdc-usb-core design record
 * 0056, step 9) on the kernel calls Windows 98 first edition exports, the
 * controller FDO, the root hub's PDO and FDO (roadmap Phase 24, task 24.4),
 * and the device layer's tree: hubs, composite devices and devices as
 * devnodes of this driver (task 24.5; design record 0016).
 *
 * The core is built for the contract (RDCU_ON_CONTRACT, sources): usbnt.h
 * is included for the shared layer's pure units this host calls as they
 * stand (UsbLog, UsbNextDesc, UsbMemSet; rdc-usb-core record 0056, section
 * 6.3) and the constants of USB, never for the interim seam's entries,
 * which the link would refuse.
 *
 * ntddk.h comes first, so the core's rdcutypes.h keeps the kit's types.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#ifndef RDCU_EHCI_H
#define RDCU_EHCI_H

#include <ntddk.h>
#include "usbnt.h"
#include "rdcu_ehci_pure.h"
#include "rdcuclock.h"

#if !defined(RDCU_ON_CONTRACT)
#error rdcuehci.sys is a host of the host contract: build it with RDCU_ON_CONTRACT (sources).
#endif

/* The controllers this image serves at once, and the devices it keeps a
   record of across them: the interim seam's numbers, which the tables of
   this image were sized by. */
#define RDCU_EHCI_HC_MAX        USB_MAX_HC
#define RDCU_EHCI_DEV_MAX       USB_MAX_DEVICES

/* The host's state of one controller (RDCU_HOST; rdcuhost.h): the handle
   the core is given at RdcuCtlCreate and passes back to every service.
   Made by the controller FDO's start with the core's state, kept with it
   until RdcuCtlDestroy (rdcu_ehci_pnp.c). State, the lifecycle's step
   reached (RDCU_EHCI_HS_*), and the work fields are changed under the
   core's mutex; Cancel, InDeferred and WorkOwed are interlocked. */
#define RDCU_EHCI_HS_CREATED    0   /* RdcuCtlCreate made it; nothing started */
#define RDCU_EHCI_HS_RUNNING    1   /* RdcuCtlStart answered RDCU_OK */
#define RDCU_EHCI_HS_STOPPED    2   /* the stop's steps 1 to 3 made (RdcuCtlStop,
                                       or a resume that answered RDCU_E_LOST or
                                       RDCU_E_FAILED); RdcuCtlClose made */
#define RDCU_EHCI_HS_RELEASED   3   /* RdcuCtlRelease made: a start, the hand-back
                                       or the destroy may follow */

struct _RDCU_EHCI_EXT;
struct _DOOR_HUB_READ;

struct RdcuHost {
    struct _RDCU_EHCI_EXT *Fdo;         /* its controller FDO */
    RDCU_CTL           *Ctl;            /* RdcuCtlCreate's, until RdcuCtlDestroy */
    ULONG               State;          /* RDCU_EHCI_HS_* */
    ULONG               Number;         /* its row of the FDOs' table: the
                                           controller's number in this image */
    KSPIN_LOCK          Lock;           /* the controller lock */
    volatile LONG       Cancel;         /* the cancel word, RDCU_CANCEL_* */
    volatile LONG       InDeferred;     /* a deferred run of it in progress */
    volatile LONG       WorkOwed;       /* RdcuSvcWakeWork since its last work call */
    /* Detached client EP0 reads, under CoreMutex. */
    struct _DOOR_HUB_READ *DoorHubActive;
    ULONG DoorHubRetiredCount;
    struct _DOOR_HUB_READ *DoorHubRetired;
    ULONG               WorkAt;         /* RdcuSvcClockMs at its last work call */
    ULONG               WorkPeriodMs;   /* RDCU_STARTED's */
    UCHAR               Bus, Dev, Fn;
    BOOLEAN             DmaKept;        /* RdcuSvcDmaKeep made for it */
    PVOID               Window;         /* the mapped memory window; NULL for ports */
    ULONG               WindowLen;
    ULONG               Ports;          /* its root hub's ports, as the host read
                                           them at the start (question 1354) */
    RDCU_SETTING        Settings[RDCU_SET_COUNT];
    ULONG               XportFlags;     /* a storage drive's transport inputs
                                           (RdcuEhciXportFlags), latched at
                                           its start (design record 0079) */
};

/* A device the core presented (RdcuSvcDevPresent), or a hub above one (the
   core presents no hub; question 1353): the host's copy of what RdcuDevInfo
   answers (P1) and of what it read itself, by the names usbdi.c, the tree
   and the door read the interim seam's USB_DEV by. Changed and read under
   the core's mutex (rdcu_ehci_tree.c); Handle is valid while Live. */
typedef struct _RDCU_EHCI_DEV {
    RDCU_DEV           *Handle;         /* the core's handle */
    struct RdcuHost    *Host;           /* its controller */
    struct _RDCU_EHCI_DEV *Parent;      /* the hub it is on; NULL at a root port */
    BOOLEAN             Live;           /* presented, or a hub with Users, and not absent */
    BOOLEAN             IsHub;          /* a hub's record, not presented (question 1353) */
    BOOLEAN             Gone;           /* absent: kept only as a dormant function's key */
    UCHAR               Index;          /* its row of the table */
    ULONG               Gen;            /* its attach: never the same twice in the run */
    ULONG               Users;          /* a hub's: presented devices below it */
    UCHAR               Port;           /* its port on Parent, or its root port */
    UCHAR               RootPort;
    UCHAR               Depth;          /* the hubs above it */
    UCHAR               Speed;          /* usbnt.h's USB_SPEED_*, from RDCU_SPEED_* */
    UCHAR               ConfigValue;    /* the active configuration's bConfigurationValue */
    UCHAR               ConfigIndex;    /* its index, read by the host (question 1356) */
    UCHAR               HubMtt;         /* a hub's: the core runs its translators apart */
    UCHAR               CfgChosen;      /* a client's RdcuDevSelectConfig stands: the active
                                           configuration is the client's, not the core's
                                           enumeration choice (record 0016, section 15);
                                           cleared by RowFill at an enumeration */
    ULONG               NativeIf;       /* 0: no interface is this image's own driver's */
    ULONG               HubPorts;       /* a hub's: its ports, from its hub descriptor */
    ULONG               MaxControl;     /* RDCU_DEV_INFO.MaxControl for client EP0 */
    ULONG               MaxXfer;        /* RDCU_DEV_INFO.MaxTransfer: the core's largest
                                           transfer (P9) */
    const UCHAR        *Config;         /* RdcuDevInfo's, the core's, while Live */
    ULONG               ConfigLen;
    UCHAR               AltNow[32];     /* the alternate RdcuDevSelectAlt last set */
    ULONG               AltKnown;       /* bit n: AltNow[n] is the alternate the core and
                                           the device both hold; clear after a
                                           SET_CONFIGURATION the core did not make
                                           (usbdi.c, SetConfig) */
    UCHAR               DevDesc[18];
    UCHAR               Pad2[2];
    char                Serial[32];     /* ASCII, as the interim seam's core read it */
    char                Product[48];
    char                Mfg[32];
} RDCU_EHCI_DEV;

/* The table of devices (rdcu_ehci_tree.c). */
extern RDCU_EHCI_DEV RdcuEhciDevs[RDCU_EHCI_DEV_MAX];

/* The pool tag of every allocation of this image ('RdEh' in a pool dump). */
#define RDCU_EHCI_TAG       'hEdR'

/* The device objects of this driver, told apart by the first field of each
   extension (Kind). */
#define RDCU_EHCI_KIND_FDO      1   /* an EHCI controller's function device */
#define RDCU_EHCI_KIND_RH_PDO   2   /* the root hub this driver enumerates */
#define RDCU_EHCI_KIND_RH_FDO   3   /* this driver again over that PDO */
#define RDCU_EHCI_KIND_DEV_PDO  4   /* a device or function for Windows' drivers */
#define RDCU_EHCI_KIND_HUB_PDO  5   /* a hub the core serves, as a devnode */
#define RDCU_EHCI_KIND_COMP_PDO 6   /* a composite device's parent */
#define RDCU_EHCI_KIND_NODE_FDO 7   /* this driver again over a hub's or a
                                       composite's PDO */

typedef struct _RDCU_EHCI_EXT {
    ULONG               Kind;
    PDEVICE_OBJECT      Self;
    PDEVICE_OBJECT      Lower;          /* FDO kinds: the device below */
    PDEVICE_OBJECT      Pdo;            /* FDO kinds: the stack's PDO */

    /* The controller FDO. Its fields are changed under the core's mutex
       (RdcuEhciCoreEnter) by the PnP dispatch, at PASSIVE_LEVEL. */
    BOOLEAN             Started;        /* also a node FDO's: a start that
                                           succeeded, no stop or removal
                                           since (question 414) */
    /* Record 0081: 0 idle, 1 waiting, 2 cancelled, 3 failed or cancelled
       and reported, 4 preparing the decision and door, 5 worker claimed.
       Gate held except the power dispatch's atomic 4/1 -> 2. */
    LONG                TakeOverPending;
    LONG                PciWriteActive;  /* interlocked; PDO completion at <= DISPATCH_LEVEL */
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
    ULONG               TakeOverHold;  /* snapshot at this FDO's start */
#endif
    BOOLEAN             Removed;
    UCHAR               Pad[2];
    ULONG               Slot;           /* its row of the owned table + 1, 0 none */
    ULONG               MmioRaw;        /* its register window, bus-relative:
                                           the memory resource, or a UHCI's
                                           port resource (WinKind) */
    ULONG               MmioLen;
    PHYSICAL_ADDRESS    MmioTranslated;
    ULONG               WinKind;        /* RDCU_WINDOW_MEMORY or RDCU_WINDOW_IO
                                           (design record 0052, section 5.3) */
    ULONG               HcType;         /* RDCU_EHCI_HC_*: its function's
                                           type once found, else its window's
                                           (section 5.8; question 1213); a
                                           root hub's PDO: its controller's */
    PDEVICE_OBJECT      RootHub;        /* its root hub's PDO, NULL none */
    struct RdcuHost    *Host;           /* its controller's host state and
                                           the core's, from RdcuCtlCreate to
                                           RdcuCtlDestroy; NULL none */
    /* Its power (design record 0015, section 5.4): changed under the
       core's mutex in the power path's work items, but where a completion
       routine or a callback says otherwise; each request's continuation
       runs after the step before it, so no two touch a field at once. */
    ULONG               DevState[RDCU_EHCI_S_MAX]; /* the PCI PDO's
                                           DeviceState, RDCU_EHCI_D_* */
    ULONG               DState;         /* the device state set last */
    ULONG               SuspendFlags;   /* RDCU_EHCI_F_* of the last suspend */
    BOOLEAN             Suspended;      /* asleep with its devices kept */
    BOOLEAN             SleepStopped;   /* stopped and released for a sleep
                                           (question 298) */
    BOOLEAN             ShutStopped;    /* stopped for a shutdown */
    BOOLEAN             PowerFailed;    /* reported failed: PNP_DEVICE_FAILED */
    BOOLEAN             PciKnown;       /* PciBus, PciDev, PciFn found */
    UCHAR               PciBus;
    UCHAR               PciDev;
    UCHAR               PciFn;
    ULONG               StartBar0;      /* the window's base address
                                           register at the start, BAR0, or
                                           for a UHCI the one at 20h
                                           (question 293; design record
                                           0052, section 5.8) */
    BOOLEAN             StartHeaderValid;
    ULONG               StartCmd;       /* the command register at the start */
    ULONG               PmCap;          /* its power management capability's
                                           offset, 0 none */
    ULONG               HcsParams;      /* HCSPARAMS at the start, all ones
                                           when not read (section 5.3.1) */
    ULONG               PciId;          /* its vendor and device ids (dword 00h) */
    ULONG               PciClass;       /* its class code, RDCU_PCI_ID's form */
    ULONG               PciRev;         /* its revision */
    ULONG               FirstCmd;       /* its Command register as first read,
                                           before any start (RDCU_START.PciCommand) */
    BOOLEAN             FirstCmdValid;
    UCHAR               Pad3[3];
    ULONG               SfrAttempts;    /* failed starts of this FDO in a
                                           row, for the start-failure
                                           record (design record 0261) */
    /* Grant and policy survive a lost sleep. CoreMutex serializes the
       interrupt object's use and teardown outside the ISR. */
    BOOLEAN             IntGranted;
    BOOLEAN             IntMessage;
    ULONG               IntVector;
    KIRQL               IntIrql;
    KAFFINITY           IntAffinity;
    KINTERRUPT_MODE     IntMode;
    BOOLEAN             IntShared;
    ULONG               IrqPreference;
    NTSTATUS            IntConnectFailure;
    BOOLEAN             IntLineRequired;
    PKINTERRUPT         Interrupt;
    volatile LONG       IntArmed;       /* opened at BEFORE_ENABLE, closed before disconnect */
    RDCU_CTL           *IntCtl;         /* published before connect, cleared after disconnect */
    volatile LONG       IntClaims;
    ULONG               IntLookMs;
    ULONG               IntContainmentMs;
    ULONG               IntSampleMs;
    ULONG               IntSampleClaims;
    RDCU_EHCI_IRQ_STALE IntStale;
    BOOLEAN             IntPowerBusy;   /* the core can stop inside a power entry */
    BOOLEAN             IntSilent;      /* silent-line observation already logged */
    BOOLEAN             IntDxDropped;   /* Reapply line policy after a successful D0 */
    BOOLEAN             IntLineRefused; /* Poll until the next PnP start */
    BOOLEAN             IntRestoreOwed;  /* Explicit LINE restoration after power return */
    BOOLEAN             IntSnapshotFailed;
    BOOLEAN             IntContainmentDeferred;
    volatile LONG       IntPolled;      /* the core has handed delivery back to polling */
    ULONG               SfrIntFlags;    /* grant saved for deferred CoreAdd */
    ULONG               SfrIntLevel;    /* raw level or message count */
    ULONG               SfrIntVector;   /* translated vector */
    PIRP                SysIrp;         /* the system request held */
    PIRP                DevIrp;         /* the device request pended */
    LONG                SysPath;        /* RDCU_EHCI_PATH_* of each */
    LONG                DevPath;
    ULONG               SysStage;       /* what each work item does next */
    ULONG               DevStage;
    ULONG               SysState;       /* the held system state */
    ULONG               DevTarget;      /* the device state of the request */
    NTSTATUS            SysStatus;      /* the lower drivers' answer to S0 */
    WORK_QUEUE_ITEM     SysItem;        /* the two work items (section 5.4.2) */
    WORK_QUEUE_ITEM     DevItem;
    /* An FDO's power rundown (question 417): the power requests in
       progress, biased by 1 from AddDevice to IRP_MN_REMOVE_DEVICE, which
       waits for PowerIdle. Interlocked. */
    LONG                PowerRefs;
    KEVENT              PowerIdle;

    /* The root hub's PDO. */
    struct _RDCU_EHCI_EXT *Controller;  /* NULL once the controller's remove
                                           orphaned it */
    BOOLEAN             Reported;       /* given in BusRelations */
    BOOLEAN             RemoveReceived; /* PnP sent it IRP_MN_REMOVE_DEVICE */
    BOOLEAN             EverStarted;    /* the root hub's PDO: PnP started it
                                           once (issue 0029) */
    volatile BOOLEAN    Deleted;        /* PDO delete claimed, readable
                                           while an object reference remains */
    BOOLEAN             SurpriseReceived; /* the root hub's PDO:
                                           IRP_MN_SURPRISE_REMOVAL seen, no
                                           start since (issue 0029) */
    UCHAR               Pad2[3];
    ULONG               Number;         /* the controller's number, its
                                           instance id */

    /* A devnode of the tree (rdcu_ehci_tree.c; design record 0016, section
       2): the device, hub and composite PDOs. Changed and read under the
       core's mutex. Reported and RemoveReceived above serve them too. */
    struct _RDCU_EHCI_EXT *NextNode;
    PDEVICE_OBJECT      Parent;         /* its parent's PDO (a root hub's, a
                                           hub's or a composite's); NULL
                                           while unplaced or orphaned */
    struct _UD_FUNC    *Func;           /* a device PDO's function (usbdi.c) */
    BOOLEAN             Present;        /* its device holds the same attach */
    BOOLEAN             PnpStarted;     /* IRP_MN_START_DEVICE seen, no stop
                                           or remove since */
    BOOLEAN             Whole;          /* a device PDO: the whole device */
    UCHAR               Port;           /* its port on its parent */
    UCHAR               DevIndex;       /* RDCU_EHCI_DEV.Index */
    ULONG               PnpBusy;        /* PnP dispatches using this PDO
                                           with the core's mutex let go */
    BOOLEAN             Missing;        /* omitted from its parent's relations
                                           or orphaned by parent removal */
    BOOLEAN             FinalRemove;   /* PnP policy at the first REMOVE */
    BOOLEAN             DeferDelete;    /* wait for later BusRelations */
    BOOLEAN             DeleteAfterPnp; /* REMOVE or parent drop won deletion
                                           while a PnP dispatch held the PDO */
    BOOLEAN             PnpStopped;     /* a hub PDO: IRP_MN_STOP_DEVICE
                                           seen, no start or remove since */
    BOOLEAN             Dormant;        /* a hub PDO: its device away since
                                           PnP stopped it, kept listed for
                                           the same hub found again (issue
                                           0018; record 0016, section 14) */
    BOOLEAN             Retired;        /* a hub PDO: dormant no longer and
                                           never again (RdcuEhciHubKeep) */
    ULONG               Gen;            /* RDCU_EHCI_DEV.Gen */
    UCHAR               DevDesc[18];    /* hub and composite PDOs: their ids */
    UCHAR               Pad4[2];
    char                Serial[32];     /* the serial number string, ASCII */
    RDCU_EHCI_PLACE     Place;          /* its device's controller and port
                                           path (issue 0018) */

    /* The user-mode door (design record 0020; rdcu_ehci_door.c). Gate:
       every FDO's door count, under DoorLock (sections 4.1 and 6.3);
       DoorIdle set by the last leave once the remove closed it. */
    KSPIN_LOCK          DoorLock;
    RDCU_EHCI_GATE      Gate;
    KEVENT              DoorIdle;
    /* The controller FDO: its device object's serial (\Device\RDCUEHC<s>),
       its \DosDevices names (section 3.1), and the root hub's name for
       GET_ROOT_HUB_NAME, under DoorLock, set at the root hub FDO's start
       and cleared at its remove (section 3.2). */
    ULONG               FdoSerial;
    BOOLEAN             LinkMade;
    BOOLEAN             AliasMade;
    BOOLEAN             HubLinked;      /* a hub PDO: its FDO made its name
                                           (section 3.2); under the core's
                                           mutex */
    BOOLEAN             DoorNamed;      /* the root hub's or a hub's FDO:
                                           its \DosDevices name made */
    ULONG               LinkIndex;
    ULONG               AliasIndex;
    ULONG               LinkChars;
    ULONG               RootHubChars;
    WCHAR               LinkName[40];
    WCHAR               AliasName[40];
    WCHAR               RootHubName[24];
    /* The device interface this device object registers (section 7.1):
       the controller FDO's and a hub FDO's on their PDOs, a whole device's
       and a composite's on themselves. */
    UNICODE_STRING      Iface;
    ULONG               IfaceOn;
    /* The controller FDO: its forwarded and queued requests' contexts,
       under DoorLock (section 6.3). A hub's FDO: its hub descriptor as
       read at its start (section 5.1), under DoorLock; HubDescState 0 not
       yet read, 1 read, 2 the read failed. */
    LIST_ENTRY          DoorFwd;
    RDCU_EHCI_HUBDESC   HubDesc;
    ULONG               HubDescState;
} RDCU_EHCI_EXT, *PRDCU_EHCI_EXT;

/* rdcu_ehci_pnp.c: the core's mutex, which serialises the core and the
   tree (design record 0016, section 7), and the controller FDO that holds
   a core controller (design record 0052, section 5.8). IRQL:
   PASSIVE_LEVEL. */
BOOLEAN RdcuEhciCoreEnter(void);
void    RdcuEhciCoreEnterRundown(void);
void    RdcuEhciCoreLeave(void);
PRDCU_EHCI_EXT RdcuEhciFdoOf(struct RdcuHost *Host);

/* rdcu_ehci_tree.c: the device layer's tree (design record 0016). */
void    RdcuEhciTreeInit(void);
void    RdcuEhciTreeKick(void);
void    RdcuEhciTreeService(void);
NTSTATUS RdcuEhciTreeRelations(PDEVICE_OBJECT ParentPdo, PIRP Irp);
void    RdcuEhciTreeDropChildren(PDEVICE_OBJECT ParentPdo);
NTSTATUS RdcuEhciTreePdoPnp(PRDCU_EHCI_EXT Ext, PIRP Irp);
NTSTATUS RdcuEhciTreePdoPower(PRDCU_EHCI_EXT Ext, PIRP Irp);
NTSTATUS RdcuEhciTreePdoInternal(PRDCU_EHCI_EXT Ext, PIRP Irp);
ULONG   RdcuEhciTreeCount(void);
/* The device a hub's or a composite's PDO stands for while it holds the
   same attach, NULL once gone; the devnode that stands for a device's
   connection (its hub PDO, its composite's PDO or its whole device's PDO),
   NULL when the tree has none yet (design record 0020, section 5.2).
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
RDCU_EHCI_DEV *RdcuEhciTreeNodeDev(PRDCU_EHCI_EXT Ext);
PRDCU_EHCI_EXT RdcuEhciTreeConnNode(RDCU_EHCI_DEV *Dev);
/* A live function of a device (a whole device's, or any of a split
   composite's) and its PDO; NULL when none (record 0020, section 6.3).
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
struct _UD_FUNC *RdcuEhciTreeLiveFunc(RDCU_EHCI_DEV *Dev, PDEVICE_OBJECT *Pdo);
/* The row's configuration refreshed from a new RdcuDevInfo (P1), after an
   RdcuDevSelectConfig of the device whatever its answer (record 0016,
   section 15): the core may have freed the buffer Config points at. IRQL:
   PASSIVE_LEVEL (the worker); the core's mutex held. */
void    RdcuEhciDevCfgRefresh(RDCU_EHCI_DEV *Dev);

/* rdcu_ehci_door.c: the user-mode door (design record 0020). */
void    RdcuEhciDoorInit(BOOLEAN OnNt);
void    RdcuEhciDoorFdoInit(PRDCU_EHCI_EXT Ext);
NTSTATUS RdcuEhciDoorCtrlName(ULONG Serial, PUNICODE_STRING Name, PWCHAR Buf, ULONG Cap);
void    RdcuEhciDoorCtrlStart(PRDCU_EHCI_EXT Ext);
void    RdcuEhciDoorCtrlFailed(PRDCU_EHCI_EXT Ext);
void    RdcuEhciDoorCtrlStop(PRDCU_EHCI_EXT Ext);
void    RdcuEhciDoorCtrlRemove(PRDCU_EHCI_EXT Ext);
NTSTATUS RdcuEhciDoorHubStart(PRDCU_EHCI_EXT Ext);
void    RdcuEhciDoorHubStop(PRDCU_EHCI_EXT Ext);
void    RdcuEhciDoorHubRemove(PRDCU_EHCI_EXT Ext);
void    RdcuEhciDoorDevStart(PRDCU_EHCI_EXT Ext);
void    RdcuEhciDoorDevStop(PRDCU_EHCI_EXT Ext, BOOLEAN Release);
NTSTATUS NTAPI RdcuEhciDoorCreateClose(PDEVICE_OBJECT Dev, PIRP Irp);
NTSTATUS NTAPI RdcuEhciDoorCleanup(PDEVICE_OBJECT Dev, PIRP Irp);
NTSTATUS NTAPI RdcuEhciDoorControl(PDEVICE_OBJECT Dev, PIRP Irp);
void    RdcuEhciDoorService(PRDCU_EHCI_EXT Ctrl);
void    RdcuEhciDoorEndHubRead(PRDCU_EHCI_EXT Ctrl, PRDCU_EHCI_EXT Recv,
                               NTSTATUS Status, BOOLEAN Cancel);
void    RdcuEhciDoorEndReceiverReads(PRDCU_EHCI_EXT Recv);
void    RdcuEhciDoorRelease(struct RdcuHost *Host);

/* rdcu_ehci_pnp.c: every running controller's deferred entry run once,
   but one whose run is in progress (the worker's pass, the waits of
   rdcu_ehci_os.c, question 1352; and the polls in a DPC, design record
   0023). IRQL: <= DISPATCH_LEVEL; the core's mutex (its gate) held. */
void    RdcuEhciPollAll(void);
/* Whether the calling thread is inside a deferred run of the core (one
   RdcuEhciPollAll made), where work entries may not be called. IRQL:
   any. */
BOOLEAN RdcuEhciInDeferred(void);

/* rdcu_ehci_os.c: the contract host's own state */

/* The driver object, for the root hub's PDO. */
extern PDRIVER_OBJECT RdcuEhciDriver;
/* The unload drains system worker jobs and PCI write completions. */
extern LONG RdcuEhciJobs;
/* The worker thread's wake (RdcuSvcKick, RdcuSvcWakeWork). */
extern KEVENT RdcuEhciWorkerEvent;
extern volatile LONG RdcuEhciWorkerWakeOwed;

int     RdcuEhciOsInit(void);
/* The settings read again for a starting controller (each from its driver
   key, else the key for every controller); one of them as read, Default
   where absent; a starting controller's table of RDCU_START.Settings
   from them. IRQL: PASSIVE_LEVEL; the core's mutex held. */
void    RdcuEhciOsReadConfig(PDEVICE_OBJECT Pdo);
/* The start-failure record, RdcUsbStartFailure, in the controller's
   driver key (design record 0261): Step a RDCU_SFR_STEP_* of
   src/include/rdcu_sfr.h, written with Status and Detail and Win, the
   register window the start picked or refused (NULL none);
   RDCU_SFR_STEP_NONE writes the cleared record, and only over a failure
   record. IRQL: PASSIVE_LEVEL; no spin lock held (registry calls); the
   core's mutex may be held, as for the settings' read. */
void    RdcuEhciOsStartRecord(PRDCU_EHCI_EXT Ext, ULONG Step, ULONG Status, ULONG Detail,
                              const RDCU_EHCI_RES *Win);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
/* Last configuration read; IRQL: PASSIVE_LEVEL; CoreMutex held. */
extern ULONG RdcuEhciQemuTakeOverHold;
#define RDCU_EHCI_TAKE_OVER_HOLD(Ext) ((Ext)->TakeOverHold)
#else
#define RDCU_EHCI_TAKE_OVER_HOLD(Ext) 0
#endif
ULONG   RdcuEhciOsSetting(const char *Name, ULONG Default);
#if defined(RDCU_EHCI_FLAVOUR_QEMU)
/* RdcUsbQemuStartFailLate, the test build's forced failed start (design
   record 0261, section 6): its value from the machine-wide key alone,
   0 where absent. IRQL: PASSIVE_LEVEL; no lock held. */
ULONG   RdcuEhciOsQemuStartFailLate(void);
/* Test build only. IRQL: PASSIVE_LEVEL; CoreMutex held. */
ULONG   RdcuEhciOsQemuCoreFail(void);
#endif
/* The installer's RdcUsbEhciSystemOwn value (record 0015, section 6.4),
   read once at a controller's start and logged once where it is 1.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
void    RdcuEhciOsReadOwn(void);
/* IRQL: PASSIVE_LEVEL; no lock held. */
ULONG   RdcuEhciOsInitState(void);
ULONG   RdcuEhciOsIrqPreference(ULONG Type);
void    RdcuEhciOsStartSettings(struct RdcuHost *Host);
/* Keep an unproven window out of reach until it is verified or removed.
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
void    RdcuEhciOsWindowClose(struct RdcuHost *Host, BOOLEAN Closed);
/* RdcuSvcClockMs's resolution, whole milliseconds rounded up. IRQL: any. */
ULONG   RdcuEhciClockResolutionMs(void);
/* The table of the started controllers whose port windows the core's
   port I/O may reach (RdcuSvcIoIn16 and its kin take no host handle). */
ULONG   RdcuEhciOwnedJoin(ULONG Raw, ULONG Len, PHYSICAL_ADDRESS Translated, ULONG Kind);
void    RdcuEhciOwnedLeaveSlot(ULONG Slot);
void    RdcuEhciOwnedSweepAll(void);
/* The bus, device and function of the controller whose window of kind Kind
   (RDCU_WINDOW_*) is at the bus address Raw, and its type
   (RDCU_EHCI_HC_*; rdcu_ehci_os.c). IRQL: PASSIVE_LEVEL; no lock held. */
BOOLEAN RdcuEhciLocate(ULONG Raw, ULONG Kind, UCHAR *Bus, UCHAR *Dev, UCHAR *Fn, ULONG *Type);
/* A function's configuration header through the HAL, from offset 0: the
   bytes read (rdcu_ehci_os.c). IRQL: <= DISPATCH_LEVEL; no lock held. */
ULONG   RdcuEhciCfgHeader(UCHAR Bus, UCHAR Dev, UCHAR Fn, UCHAR *Buf, ULONG Len);
/* Write the controller's own header at D0 (record 0015, section 5.4.4).
   IRQL: PASSIVE_LEVEL; CoreMutex held. */
void    RdcuEhciCfgWrite(PRDCU_EHCI_EXT Fdo, ULONG Off, ULONG Val, ULONG Size);
/* Every contiguous block the core was given, freed at the unload unless a
   controller kept its memory. */
void    RdcuEhciDmaKeepForever(void);
/* TRUE once a controller's halt was not proven: no memory the core or a
   transfer was given is freed for the rest of the run (rdc-usb-core record
   0015). IRQL: any. */
BOOLEAN RdcuEhciDmaKept(void);
ULONG   RdcuEhciDmaFreeAll(void);

#endif
