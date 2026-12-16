/*
 * rdcu_ehci_door.c - rdcuehci.sys's user-mode door (design record 0020):
 * the names user programs open, the device interfaces, and the requests
 * Device Manager's pages, the USB Tree, USBView and other programs send the
 * controller, the root hub and each hub.
 *
 *   The controller FDO   \Device\RDCUEHC<s>; HCD<n> on 98 SE and ME,
 *                        RDCUEHC<k> and the alias HCD<m> on 2000 and XP
 *                        (rdcu_dname.h's rules, src/wdm/rdcu_dname.c built
 *                        by path); the host controller interface;
 *                        GET_HCD_DRIVERKEY_NAME and GET_ROOT_HUB_NAME.
 *   The root hub's FDO   \DosDevices\RDCUEHRH<n> to its PDO's name; the hub
 *   and each hub's FDO   interface; \DosDevices\RDCUEHUB<n> for a hub; the
 *                        hub requests of section 4.3.
 *   A whole device's     the device interface (section 7.1).
 *   and a composite's
 *   PDO
 *
 * Every code it answers is METHOD_BUFFERED; a code of any other transfer
 * type is refused before its function is read (RdcuEhciDoorRoute), so no
 * byte outside the system buffer is touched, and a request is answered
 * alike whatever its requestor's mode (section 4.1). The controller and the
 * hubs are reached by their names and by their interfaces, so a gateway
 * that opens a device by interface and sends METHOD_BUFFERED requests
 * serves them unchanged.
 *
 * The answers' bytes and decisions are rdcu_ehci_pure.c's, held by
 * test_ehci; this file reads the core and the tree under the core's mutex
 * and makes the system calls.
 *
 * A descriptor the copies cannot answer is read from the device (section
 * 6): through usbdi.c's door entry (UsbdiDoorControl) for a device with a
 * live function, as a forwarded request whose context the controller FDO
 * lists (section 6.3, driven by rdcu_ehci_pure.c's RdcuEhciFwd* machine);
 * for a hub, queued to the worker, which submits it on the hub's default
 * pipe (record 0110). Each hub's own class descriptor is read through
 * RdcuDevControl at its FDO's start (sections 5.1 and 6.4).
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#include "rdcu_ehci_usbdi.h"
#include "rdcu_dname.h"
#include "rdcu_lgx.h"

/* The export's code as the pure half routes it, held to rdculogx.h's. */
typedef char DoorLogxCode[(RDCU_EHCI_IOCTL_LOGX == RDCU_LGX_IOCTL) ? 1 : -1];

/* The interfaces (usbiodef.h; record 0014's rule, record 0020, section 7.1). */
static const GUID DoorGuidHostController = {
    0x3ABF6F2DUL, 0x71C4, 0x462A,
    { 0x8A, 0x92, 0x1E, 0x68, 0x61, 0xE6, 0xAF, 0x27 }
};
static const GUID DoorGuidHub = {
    0xF18A0E88UL, 0xC30C, 0x11D0,
    { 0x88, 0x15, 0x00, 0xA0, 0xC9, 0x06, 0xBE, 0xD8 }
};
static const GUID DoorGuidUsbDevice = {
    0xA5DCBF10UL, 0x6530, 0x11D2,
    { 0x90, 0x1F, 0x00, 0xC0, 0x4F, 0xB9, 0x51, 0xED }
};

/* The cleanup's mark on a hub door's file object (FsContext2), as
   rdcu_hcd_door.c's HcdDoorCleanup marks it (section 6.3). */
static const ULONG DoorCleanedMark = 0x4C434552UL;

/* The \DosDevices numbers this driver's controllers hold, one record per
   stem, under DoorNameLock (rdcu_dname.h). */
static KSPIN_LOCK DoorNameLock;
static ULONG DoorNameTaken[XHCI_DNAME_WORDS];
static ULONG DoorAliasTaken[XHCI_DNAME_WORDS];
static ULONG DoorNt;
static ULONG DoorAlias;
static const char *DoorStem;

/* The longest driver key read, in characters with its NUL. */
#define DOOR_KEY_CHARS  200

/* The walkers that have acted on a context (DOOR_FWD.Seen), so that a
   walk that collects in rounds acts once on each. */
#define DOOR_SEEN_TIMEOUT   0x01UL
#define DOOR_SEEN_CLEANUP   0x02UL
#define DOOR_SEEN_REMOVE    0x04UL
#define DOOR_SEEN_HUBREMOVE 0x08UL
#define DOOR_SEEN_WORKER    0x10UL

static NTSTATUS DoorComplete(PIRP Irp, NTSTATUS Status, ULONG_PTR Information);
static NTSTATUS DoorEnter(PRDCU_EHCI_EXT Ext);
static void DoorLeave(PRDCU_EHCI_EXT Ext);
static void DoorWalk(PRDCU_EHCI_EXT Ctrl, ULONG Seen, PRDCU_EHCI_EXT Recv, PFILE_OBJECT File, NTSTATUS Answer);
static void DoorQueueHubDesc(PRDCU_EHCI_EXT Fdo, PRDCU_EHCI_EXT Ctrl);

/* OnNt is DriverEntry's own answer, not 98 SE or ME, so that the driver
   asks the kernel once (scripts/platform/wdm-version.allow).
   IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
void RdcuEhciDoorInit(BOOLEAN OnNt)
{
    KeInitializeSpinLock(&DoorNameLock);
    XhciDnameInit(DoorNameTaken);
    XhciDnameInit(DoorAliasTaken);
    DoorNt = OnNt ? 1UL : 0UL;
    DoorStem = XhciDnameForm(DoorNt) == XHCI_DNAME_FORM_PROJECT ? "RDCUEHC" : "HCD";
    /* 2000 and XP; this driver installs on nothing from Vista on (record
       0015, section 6.2) */
    DoorAlias = XhciDnameAlias(DoorNt, 0);
}

/* Each FDO's door state, at its AddDevice, before it is published: closed
   until its first successful start. IRQL: PASSIVE_LEVEL; no lock held. */
void RdcuEhciDoorFdoInit(PRDCU_EHCI_EXT Ext)
{
    KeInitializeSpinLock(&Ext->DoorLock);
    RdcuEhciGateInit(&Ext->Gate);
    KeInitializeEvent(&Ext->DoorIdle, NotificationEvent, FALSE);
    InitializeListHead(&Ext->DoorFwd);
}

/* ------------------------------------------------------------------ */
/* Names, SymbolicName, interfaces                                      */
/* ------------------------------------------------------------------ */

/* The controller FDO's own name, \Device\RDCUEHC<Serial> (section 3.1), in
   Buf of Cap characters. IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS RdcuEhciDoorCtrlName(ULONG Serial, PUNICODE_STRING Name, PWCHAR Buf, ULONG Cap)
{
    if (RdcuEhciDoorFormat((RDCU_EHCI_U16 *)Buf, Cap, "\\Device\\", "RDCUEHC", Serial) == 0) {
        return STATUS_BUFFER_TOO_SMALL;
    }
    RtlInitUnicodeString(Name, Buf);
    return STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS DoorLink(const WCHAR *Link, const WCHAR *Target)
{
    UNICODE_STRING l;
    UNICODE_STRING t;

    RtlInitUnicodeString(&l, Link);
    if (Target == NULL) {
        return IoDeleteSymbolicLink(&l);
    }
    RtlInitUnicodeString(&t, Target);
    return IoCreateSymbolicLink(&l, &t);
}

/* REG_SZ SymbolicName on a devnode's hardware key, which the 98 to XP
   pages read and rewrite to \\.\ before they open the device (section 3.1).
   Best effort: a page without it is a missing tab. IRQL: PASSIVE_LEVEL; no
   lock held. */
static void DoorSymbolicName(PDEVICE_OBJECT Pdo, const WCHAR *Value, ULONG Chars)
{
    UNICODE_STRING name;
    HANDLE key;

    if (!NT_SUCCESS(IoOpenDeviceRegistryKey(Pdo, PLUGPLAY_REGKEY_DEVICE, KEY_WRITE, &key))) {
        return;
    }
    RtlInitUnicodeString(&name, L"SymbolicName");
    (void)ZwSetValueKey(key, &name, 0, REG_SZ, (PVOID)Value, (Chars + 1) * (ULONG)sizeof(WCHAR));
    (void)ZwClose(key);
}

/* Registered once, enabled at every successful start; best effort, a
   failure a missing interface and not a failed device (section 7.1). IRQL:
   PASSIVE_LEVEL; no lock held. */
static void DoorIfaceOn(PDEVICE_OBJECT Pdo, const GUID *Guid, PRDCU_EHCI_EXT Ext)
{
    if (Ext->Iface.Buffer == NULL) {
        if (!NT_SUCCESS(IoRegisterDeviceInterface(Pdo, (GUID *)Guid, NULL, &Ext->Iface))) {
            Ext->Iface.Buffer = NULL;
            return;
        }
    }
    if (!Ext->IfaceOn && NT_SUCCESS(IoSetDeviceInterfaceState(&Ext->Iface, TRUE))) {
        Ext->IfaceOn = 1;
    }
}

/* Disabled at a stop, a surprise removal and a removal (once); with
   Release the link string freed, before the device object is deleted.
   IRQL: PASSIVE_LEVEL; no lock held. */
static void DoorIfaceOff(PRDCU_EHCI_EXT Ext, BOOLEAN Release)
{
    if (Ext->IfaceOn) {
        (void)IoSetDeviceInterfaceState(&Ext->Iface, FALSE);
        Ext->IfaceOn = 0;
    }
    if (Release && Ext->Iface.Buffer != NULL) {
        ExFreePool(Ext->Iface.Buffer);
        Ext->Iface.Buffer = NULL;
        Ext->Iface.Length = 0;
        Ext->Iface.MaximumLength = 0;
    }
}

/* IRQL: PASSIVE_LEVEL; no lock held (the name lock is taken). */
static ULONG DoorNameClaim(ULONG *Taken, BOOLEAN Down, ULONG From)
{
    KIRQL irql;
    ULONG n;

    KeAcquireSpinLock(&DoorNameLock, &irql);
    n = Down ? XhciDnameClaimDown(Taken, From) : XhciDnameClaim(Taken, From);
    KeReleaseSpinLock(&DoorNameLock, irql);
    return n;
}

/* IRQL: PASSIVE_LEVEL; no lock held (the name lock is taken). */
static void DoorNameRelease(ULONG *Taken, ULONG N)
{
    KIRQL irql;

    KeAcquireSpinLock(&DoorNameLock, &irql);
    XhciDnameRelease(Taken, N);
    KeReleaseSpinLock(&DoorNameLock, irql);
}

/* On 2000 and XP, whether anything answers to Link before it is created: a
   create over an existing link leaves a reference on that link
   (rdcu_dname.h), so a name that opens, or fails in any way but "not
   found", is passed over; IoGetDeviceObjectPointer, as rdcu_hcd_door.c
   probes, since Windows 98 registers no ZwOpenSymbolicLinkObject. On 98 SE
   and ME a name is created and a create that fails passed over. IRQL:
   PASSIVE_LEVEL; no lock held. */
static BOOLEAN DoorNameFree(const WCHAR *Link)
{
    UNICODE_STRING l;
    PFILE_OBJECT file = NULL;
    PDEVICE_OBJECT dev = NULL;
    NTSTATUS st;

    if (!DoorNt) {
        return TRUE;
    }
    RtlInitUnicodeString(&l, (PWSTR)Link);
    st = IoGetDeviceObjectPointer(&l, FILE_READ_ATTRIBUTES, &file, &dev);
    if (NT_SUCCESS(st)) {
        ObDereferenceObject(file);
    }
    return (BOOLEAN)XhciDnameProbeFree((ULONG)st);
}

/* \DosDevices\<Stem><n> to Target at the first number Taken does not hold
   and nothing answers to: from 0 up, or with Down from HCD9 down
   (rdcu_dname.h). A number whose probe or create fails is given back and
   the next tried. TRUE with the name, its length and its number. IRQL:
   PASSIVE_LEVEL; no lock held. */
static BOOLEAN DoorNameMake(ULONG *Taken, BOOLEAN Down, const char *Stem, const WCHAR *Target,
                            PWCHAR Name, PULONG Chars, PULONG Index)
{
    WCHAR link[40];
    ULONG len;
    ULONG n;
    NTSTATUS st;

    n = DoorNameClaim(Taken, Down, Down ? XHCI_DNAME_ALIAS_TOP : 0);
    while (n < XHCI_DNAME_MAX) {
        len = RdcuEhciDoorFormat((RDCU_EHCI_U16 *)link, 40, "\\DosDevices\\", Stem, n);
        if (len != 0 && DoorNameFree(link)) {
            st = DoorLink(link, Target);
            if (NT_SUCCESS(st)) {
                RtlCopyMemory(Name, link, (len + 1) * sizeof(WCHAR));
                *Chars = len;
                *Index = n;
                return TRUE;
            }
            UsbLog(LOG_INFO, "door: %s%u not made (%x), passed over\n", Stem, n, st);
        }
        DoorNameRelease(Taken, n);
        if (Down) {
            n = (n == 0) ? XHCI_DNAME_MAX : DoorNameClaim(Taken, TRUE, n - 1);
        } else {
            n = DoorNameClaim(Taken, FALSE, n + 1);
        }
    }
    return FALSE;
}

/* A name DoorNameMake made, deleted once; its number given back only when
   the delete succeeded or the name is gone (rdcu_dname.h). IRQL:
   PASSIVE_LEVEL; no lock held. */
static void DoorNameDelete(ULONG *Taken, const WCHAR *Name, ULONG Index, BOOLEAN *Made)
{
    NTSTATUS st;

    if (!*Made) {
        return;
    }
    *Made = FALSE;
    st = DoorLink(Name, NULL);
    if (XhciDnameDeleteReleases((ULONG)st)) {
        DoorNameRelease(Taken, Index);
    }
}

/* Each controller name is made once and kept to the remove (a disable
   on 98 is a stop with no remove). IRQL: PASSIVE_LEVEL; no lock held. */
static void DoorCtrlNames(PRDCU_EHCI_EXT Ext)
{
    WCHAR target[40];
    WCHAR door[40];

    if (!Ext->LinkMade &&
        RdcuEhciDoorFormat((RDCU_EHCI_U16 *)target, 40, "\\Device\\", "RDCUEHC", Ext->FdoSerial) != 0) {
        Ext->LinkMade = DoorNameMake(DoorNameTaken, FALSE, DoorStem, target, Ext->LinkName,
                                     &Ext->LinkChars, &Ext->LinkIndex);
    }
    if (DoorAlias && Ext->LinkMade && !Ext->AliasMade &&
        RdcuEhciDoorFormat((RDCU_EHCI_U16 *)door, 40, "\\DosDevices\\", DoorStem, Ext->LinkIndex) != 0) {
        ULONG chars;

        /* the alias names the door's link, not the FDO (rdcu_dname.h) */
        Ext->AliasMade = DoorNameMake(DoorAliasTaken, TRUE, "HCD", door, Ext->AliasName, &chars,
                                      &Ext->AliasIndex);
    }
}

/* Publish SymbolicName and open the named door so the Tree can read the
   log even after a failed start. IRQL: PASSIVE_LEVEL; no lock held
   (the door lock is taken). */
static void DoorCtrlOpen(PRDCU_EHCI_EXT Ext)
{
    KIRQL irql;

    if (Ext->LinkMade) {
        DoorSymbolicName(Ext->Pdo, Ext->LinkName, Ext->LinkChars);
    }
    UsbLog(LOG_INFO, "door: controller %u named %s%u, alias %d (HCD%u), interface %u\n", Ext->FdoSerial,
           DoorStem, Ext->LinkMade ? Ext->LinkIndex : 0xFFFFFFFFUL, (int)Ext->AliasMade,
           Ext->AliasMade ? Ext->AliasIndex : 0xFFFFFFFFUL, Ext->IfaceOn);
    KeAcquireSpinLock(&Ext->DoorLock, &irql);
    RdcuEhciGateOpen(&Ext->Gate);
    KeReleaseSpinLock(&Ext->DoorLock, irql);
}

/* A successful start also exposes the host controller interface
   (sections 3.1 and 7.1). IRQL: PASSIVE_LEVEL; no lock held. */
void RdcuEhciDoorCtrlStart(PRDCU_EHCI_EXT Ext)
{
    DoorCtrlNames(Ext);
    DoorIfaceOn(Ext->Pdo, &DoorGuidHostController, Ext);
    DoorCtrlOpen(Ext);
}

/* Windows 98 SE and ME keep the FDO after a failed start. The Tree
   needs the door for the log, while there is no controller to expose
   through the interface. IRQL: PASSIVE_LEVEL; no lock held. */
void RdcuEhciDoorCtrlFailed(PRDCU_EHCI_EXT Ext)
{
    DoorCtrlNames(Ext);
    DoorCtrlOpen(Ext);
}

/* A stop or a surprise removal: the interface off; the names stay. IRQL:
   PASSIVE_LEVEL; no lock held. */
void RdcuEhciDoorCtrlStop(PRDCU_EHCI_EXT Ext)
{
    DoorIfaceOff(Ext, FALSE);
}

/* The door closed: new requests refused; TRUE when nothing is held.
   IRQL: PASSIVE_LEVEL; no lock held (the door lock is taken). */
static BOOLEAN DoorClose(PRDCU_EHCI_EXT Ext)
{
    KIRQL irql;
    int idle;

    KeAcquireSpinLock(&Ext->DoorLock, &irql);
    idle = RdcuEhciGateClose(&Ext->Gate);
    KeReleaseSpinLock(&Ext->DoorLock, irql);
    return (BOOLEAN)idle;
}

/* The wait, holding no lock and not the core's mutex, until every request
   and context counted has left (sections 4.1 and 6.3). IRQL:
   PASSIVE_LEVEL; no lock held. */
static void DoorDrain(PRDCU_EHCI_EXT Ext, BOOLEAN Idle)
{
    if (!Idle) {
        (void)KeWaitForSingleObject(&Ext->DoorIdle, Executive, KernelMode, FALSE, NULL);
    }
}

/* The controller's remove, before the root hub is orphaned and the FDO
   deleted: the names first (the alias, then the door's), the interface
   off and freed, the door closed, every listed context's outer request
   completed STATUS_DEVICE_NOT_CONNECTED where this path takes it and its
   inner request cancelled as its state allows, then the wait for the
   door count to drain (section 6.3). IRQL: PASSIVE_LEVEL; no lock held. */
void RdcuEhciDoorCtrlRemove(PRDCU_EHCI_EXT Ext)
{
    BOOLEAN idle;

    DoorNameDelete(DoorAliasTaken, Ext->AliasName, Ext->AliasIndex, &Ext->AliasMade);
    DoorNameDelete(DoorNameTaken, Ext->LinkName, Ext->LinkIndex, &Ext->LinkMade);
    DoorIfaceOff(Ext, TRUE);
    idle = DoorClose(Ext);
    DoorWalk(Ext, DOOR_SEEN_REMOVE, NULL, NULL, STATUS_DEVICE_NOT_CONNECTED);
    RdcuEhciCoreEnterRundown();
    RdcuEhciDoorEndHubRead(Ext, NULL, STATUS_DEVICE_NOT_CONNECTED, FALSE);
    RdcuEhciCoreLeave();
    DoorDrain(Ext, idle);
}

/* The controller FDO of a root hub's or a hub's FDO, by the one route of
   section 6.3: from its PDO up the tree's Parent links to the root hub's
   PDO, whose Controller names it. NULL for an orphan (a cleared Parent or
   Controller) or a composite. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static PRDCU_EHCI_EXT DoorController(PRDCU_EHCI_EXT Fdo)
{
    PRDCU_EHCI_EXT p = (PRDCU_EHCI_EXT)Fdo->Pdo->DeviceExtension;
    ULONG depth;

    /* a hub chain is at most five hubs deep (USB 2.0, section 4.1.1) */
    for (depth = 0; depth < 8; depth++) {
        if (p->Kind == RDCU_EHCI_KIND_RH_PDO) {
            return p->Controller;
        }
        if (p->Kind != RDCU_EHCI_KIND_HUB_PDO || p->Parent == NULL) {
            return NULL;
        }
        p = (PRDCU_EHCI_EXT)p->Parent->DeviceExtension;
    }
    return NULL;
}

/* Whether a node FDO is a hub's (else a composite's). IRQL: any; no lock
   held. */
static BOOLEAN DoorIsHubFdo(PRDCU_EHCI_EXT Ext)
{
    ULONG below;

    if (Ext->Kind == RDCU_EHCI_KIND_RH_FDO) {
        return TRUE;
    }
    if (Ext->Kind != RDCU_EHCI_KIND_NODE_FDO) {
        return FALSE;
    }
    below = ((PRDCU_EHCI_EXT)Ext->Pdo->DeviceExtension)->Kind;
    return (BOOLEAN)(below == RDCU_EHCI_KIND_HUB_PDO);
}

/* The root hub's or a hub's names at its FDO's start (section 3.2): its
   \DosDevices name to its PDO's own name, the hub interface, SymbolicName;
   the root hub's name kept for its controller's GET_ROOT_HUB_NAME, a hub's
   marked for its parent's GET_NODE_CONNECTION_NAME; the door opened.
   IRQL: PASSIVE_LEVEL; no lock held (the core's mutex is taken). */
NTSTATUS RdcuEhciDoorHubStart(PRDCU_EHCI_EXT Ext)
{
    PRDCU_EHCI_EXT pdo = (PRDCU_EHCI_EXT)Ext->Pdo->DeviceExtension;
    BOOLEAN root = (BOOLEAN)(Ext->Kind == RDCU_EHCI_KIND_RH_FDO);
    const char *stem = root ? "RDCUEHRH" : "RDCUEHUB";
    WCHAR link[40];
    WCHAR target[40];
    WCHAR bare[24];
    PRDCU_EHCI_EXT ctrl;
    KIRQL irql;
    ULONG chars;
    ULONG bareChars;
    ULONG i;
    BOOLEAN named = FALSE;

    if (!DoorIsHubFdo(Ext)) {
        return STATUS_SUCCESS;
    }
    chars = RdcuEhciDoorFormat((RDCU_EHCI_U16 *)link, 40, "\\DosDevices\\", stem, pdo->Number);
    bareChars = RdcuEhciDoorFormat((RDCU_EHCI_U16 *)bare, 24, "", stem, pdo->Number);
    if (chars == 0 || bareChars == 0 ||
        RdcuEhciDoorFormat((RDCU_EHCI_U16 *)target, 40, "\\Device\\", root ? "RDCUEHRH" : "RDCUEHD",
                           pdo->Number) == 0) {
        return STATUS_SUCCESS;
    }
    if (!Ext->DoorNamed && NT_SUCCESS(DoorLink(link, target))) {
        Ext->DoorNamed = TRUE;
        named = TRUE;
    }
    if (!RdcuEhciCoreEnter()) {
        if (named) {
            (void)DoorLink(link, NULL);
            Ext->DoorNamed = FALSE;
        }
        return STATUS_IO_TIMEOUT;
    }
    if (Ext->DoorNamed) {
        if (root) {
            ctrl = DoorController(Ext);
            if (ctrl != NULL) {
                KeAcquireSpinLock(&ctrl->DoorLock, &irql);
                for (i = 0; i <= bareChars; i++) {
                    ctrl->RootHubName[i] = bare[i];
                }
                ctrl->RootHubChars = bareChars;
                KeReleaseSpinLock(&ctrl->DoorLock, irql);
            }
        } else {
            pdo->HubLinked = TRUE;
        }
    }
    KeAcquireSpinLock(&Ext->DoorLock, &irql);
    RdcuEhciGateOpen(&Ext->Gate);
    KeReleaseSpinLock(&Ext->DoorLock, irql);
    if (!root) {
        /* its own hub descriptor, read by the worker (section 5.1) */
        ctrl = DoorController(Ext);
        if (ctrl != NULL) {
            DoorQueueHubDesc(Ext, ctrl);
        }
    }
    RdcuEhciCoreLeave();
    DoorIfaceOn(Ext->Pdo, &DoorGuidHub, Ext);
    if (Ext->DoorNamed) {
        DoorSymbolicName(Ext->Pdo, link, chars);
    }
    return STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL; no lock held. */
void RdcuEhciDoorHubStop(PRDCU_EHCI_EXT Ext)
{
    if (DoorIsHubFdo(Ext)) {
        DoorIfaceOff(Ext, FALSE);
    }
}

/* The root hub's or a hub's FDO removed: its door closed, its name
   unmarked and deleted, the interface off and freed; the contexts whose
   outer request it received completed STATUS_DEVICE_NOT_CONNECTED where
   this path takes them and cancelled as their state allows, walked under
   a door count of their controller's; then the wait for its own count,
   which each such context holds (section 6.3). IRQL: PASSIVE_LEVEL; no
   lock held (the core's mutex is taken). */
void RdcuEhciDoorHubRemove(PRDCU_EHCI_EXT Ext)
{
    PRDCU_EHCI_EXT pdo = (PRDCU_EHCI_EXT)Ext->Pdo->DeviceExtension;
    BOOLEAN root = (BOOLEAN)(Ext->Kind == RDCU_EHCI_KIND_RH_FDO);
    PRDCU_EHCI_EXT ctrl;
    PRDCU_EHCI_EXT held = NULL;
    WCHAR link[40];
    KIRQL irql;
    BOOLEAN idle;

    if (!DoorIsHubFdo(Ext)) {
        return;
    }
    idle = DoorClose(Ext);
    RdcuEhciCoreEnterRundown();
    ctrl = DoorController(Ext);
    if (ctrl != NULL) {
        KeAcquireSpinLock(&ctrl->DoorLock, &irql);
        if (root) {
            ctrl->RootHubChars = 0;
            ctrl->RootHubName[0] = 0;
        }
        if (RdcuEhciGateEnter(&ctrl->Gate) == RDCU_EHCI_ST_SUCCESS) {
            held = ctrl;
        }
        KeReleaseSpinLock(&ctrl->DoorLock, irql);
    }
    if (!root) {
        pdo->HubLinked = FALSE;
    }
    RdcuEhciDoorEndReceiverReads(Ext);
    RdcuEhciCoreLeave();
    if (held != NULL) {
        DoorWalk(held, DOOR_SEEN_HUBREMOVE, Ext, NULL, STATUS_DEVICE_NOT_CONNECTED);
        DoorLeave(held);
    }
    if (Ext->DoorNamed &&
        RdcuEhciDoorFormat((RDCU_EHCI_U16 *)link, 40, "\\DosDevices\\", root ? "RDCUEHRH" : "RDCUEHUB",
                           pdo->Number) != 0) {
        (void)DoorLink(link, NULL);
    }
    Ext->DoorNamed = FALSE;
    DoorIfaceOff(Ext, TRUE);
    DoorDrain(Ext, idle);
}

/* A whole device's PDO or a composite's PDO started: the device interface
   on it (section 7.1); none on a function of a split composite or a hub.
   IRQL: PASSIVE_LEVEL; no lock held. */
void RdcuEhciDoorDevStart(PRDCU_EHCI_EXT Ext)
{
    if (Ext->Kind == RDCU_EHCI_KIND_COMP_PDO || (Ext->Kind == RDCU_EHCI_KIND_DEV_PDO && Ext->Whole)) {
        DoorIfaceOn(Ext->Self, &DoorGuidUsbDevice, Ext);
    }
}

/* Its stop, surprise removal or removal: the interface off; with Release
   (the device object about to be deleted) its link string freed. IRQL:
   PASSIVE_LEVEL; no lock held, or the core's mutex held with Release and
   the interface already off. */
void RdcuEhciDoorDevStop(PRDCU_EHCI_EXT Ext, BOOLEAN Release)
{
    DoorIfaceOff(Ext, Release);
}

/* ------------------------------------------------------------------ */
/* Dispatch                                                             */
/* ------------------------------------------------------------------ */

/* IRQL: <= DISPATCH_LEVEL; no lock held. */
static NTSTATUS DoorComplete(PIRP Irp, NTSTATUS Status, ULONG_PTR Information)
{
    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

/* Whether a device object is one of this driver's PDOs, whose requests
   are completed as they came, as before this record. IRQL: any. */
static BOOLEAN DoorIsPdo(PRDCU_EHCI_EXT Ext)
{
    return (BOOLEAN)(Ext->Kind == RDCU_EHCI_KIND_RH_PDO || Ext->Kind == RDCU_EHCI_KIND_DEV_PDO ||
                     Ext->Kind == RDCU_EHCI_KIND_HUB_PDO || Ext->Kind == RDCU_EHCI_KIND_COMP_PDO);
}

/* IRP_MJ_CREATE and IRP_MJ_CLOSE: every FDO completes them with success,
   not passed down (section 4.1). IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS NTAPI RdcuEhciDoorCreateClose(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Dev->DeviceExtension;

    if (DoorIsPdo(ext)) {
        return DoorComplete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
    return DoorComplete(Irp, STATUS_SUCCESS, 0);
}

/* IRP_MJ_CLEANUP: counted on the receiving FDO's door first (section
   4.1), held to its end; a hub door's file object then marked under its
   controller's list lock, so that nothing more is linked or queued for it
   (section 6.3, the cleanup's barrier), and that handle's contexts
   walked: each outer request this path takes completed STATUS_CANCELLED,
   each inner request cancelled as its state allows. A hub whose door is
   closed admits no new context, and one whose controller is gone or
   closing has none to walk. IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS NTAPI RdcuEhciDoorCleanup(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Dev->DeviceExtension;
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PFILE_OBJECT file = stack->FileObject;
    PRDCU_EHCI_EXT ctrl;
    PRDCU_EHCI_EXT held = NULL;
    KIRQL irql;

    if (DoorIsPdo(ext)) {
        return DoorComplete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
    if (!DoorIsHubFdo(ext) || file == NULL) {
        return DoorComplete(Irp, STATUS_SUCCESS, 0);
    }
    if (!NT_SUCCESS(DoorEnter(ext))) {
        /* its remove has closed the door: no context can be linked for
           this handle any more, and the remove walks those there are */
        return DoorComplete(Irp, STATUS_SUCCESS, 0);
    }
    RdcuEhciCoreEnterRundown();
    ctrl = DoorController(ext);
    if (ctrl != NULL) {
        KeAcquireSpinLock(&ctrl->DoorLock, &irql);
        file->FsContext2 = (PVOID)&DoorCleanedMark;
        if (RdcuEhciGateEnter(&ctrl->Gate) == RDCU_EHCI_ST_SUCCESS) {
            held = ctrl;
        }
        KeReleaseSpinLock(&ctrl->DoorLock, irql);
    } else {
        file->FsContext2 = (PVOID)&DoorCleanedMark;
    }
    RdcuEhciCoreLeave();
    if (held != NULL) {
        DoorWalk(held, DOOR_SEEN_CLEANUP, ext, file, STATUS_CANCELLED);
        DoorLeave(held);
    }
    DoorLeave(ext);
    return DoorComplete(Irp, STATUS_SUCCESS, 0);
}



/* One count on an FDO's door: SUCCESS while open. IRQL: <= DISPATCH_LEVEL;
   the FDO's door lock is taken. */
static NTSTATUS DoorEnter(PRDCU_EHCI_EXT Ext)
{
    KIRQL irql;
    RDCU_EHCI_U32 st;

    KeAcquireSpinLock(&Ext->DoorLock, &irql);
    st = RdcuEhciGateEnter(&Ext->Gate);
    KeReleaseSpinLock(&Ext->DoorLock, irql);
    return (NTSTATUS)st;
}

/* The count given back; the remove's event set by the last once the door
   is closed. IRQL: <= DISPATCH_LEVEL; the FDO's door lock is taken. */
static void DoorLeave(PRDCU_EHCI_EXT Ext)
{
    KIRQL irql;
    int last;

    KeAcquireSpinLock(&Ext->DoorLock, &irql);
    last = RdcuEhciGateLeave(&Ext->Gate);
    KeReleaseSpinLock(&Ext->DoorLock, irql);
    if (last) {
        (void)KeSetEvent(&Ext->DoorIdle, IO_NO_INCREMENT, FALSE);
    }
}

/* A devnode's driver key, exactly, as the pages match it against
   CM_DRP_DRIVER (sections 4.2 and 4.3), into Out of DOOR_KEY_CHARS; the
   characters before its NUL. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS DoorDriverKey(PDEVICE_OBJECT Pdo, PWCHAR Out, PULONG Chars)
{
    ULONG bytes = 0;
    NTSTATUS st;

    st = IoGetDeviceProperty(Pdo, DevicePropertyDriverKeyName, (DOOR_KEY_CHARS - 1) * sizeof(WCHAR), Out, &bytes);
    if (!NT_SUCCESS(st)) {
        return st;
    }
    Out[DOOR_KEY_CHARS - 1] = 0;
    *Chars = 0;
    while (*Chars < DOOR_KEY_CHARS - 1 && Out[*Chars] != 0) {
        (*Chars)++;
    }
    return STATUS_SUCCESS;
}

/* The controller's requests (section 4.2). IRQL: PASSIVE_LEVEL; no lock
   held; the request counted on the controller's door. */
static NTSTATUS DoorCtrlRequest(PRDCU_EHCI_EXT Ext, RDCU_EHCI_U32 What, PUCHAR Buf, ULONG OutLen,
                                ULONG_PTR *Info)
{
    WCHAR name[DOOR_KEY_CHARS];
    RDCU_EHCI_U32 info = 0;
    RDCU_EHCI_U32 st;
    ULONG chars = 0;
    KIRQL irql;
    NTSTATUS nst;

    *Info = 0;
    switch (What) {
    case RDCU_EHCI_DR_HCD_KEY:
        nst = DoorDriverKey(Ext->Pdo, name, &chars);
        if (!NT_SUCCESS(nst)) {
            return nst;
        }
        break;
    case RDCU_EHCI_DR_ROOT_NAME:
        KeAcquireSpinLock(&Ext->DoorLock, &irql);
        chars = Ext->RootHubChars;
        RtlCopyMemory(name, Ext->RootHubName, (chars + 1) * sizeof(WCHAR));
        KeReleaseSpinLock(&Ext->DoorLock, irql);
        if (chars == 0) {
            /* the root hub's FDO has not started */
            return STATUS_UNSUCCESSFUL;
        }
        break;
    default:
        return STATUS_INVALID_DEVICE_REQUEST;
    }
    st = RdcuEhciDoorName((RDCU_EHCI_U8 *)Buf, OutLen, 4, (const RDCU_EHCI_U16 *)name, chars, &info);
    *Info = info;
    return (NTSTATUS)st;
}

/* IOCTL_RDCU_LOGX (rdculogx.h; design record 0064, section 4.3): the
   image's text ring and this controller's identity, by rdc-usb-core's
   RdcuLogExport into the system buffer, which is nonpaged. The input is
   copied into the ask before the export writes (the input and the output
   are one buffer). Under the core's mutex, which every start and stop of a
   controller holds (HcStart, HcStop), so that no export names a
   controller whose start or stop runs (rdcuhost.h, RdcuLogExport;
   rdc-usb-core's record 0060, section 6); the controller is named from its
   RdcuCtlCreate to its RdcuCtlDestroy, while Host is set, and the answer
   is the text ring's alone outside that. IRQL: PASSIVE_LEVEL; no lock
   held; the request counted on the controller's door; takes the core's
   mutex and, inside RdcuLogExport, the controller lock. */
static NTSTATUS DoorCtrlLogx(PRDCU_EHCI_EXT Ext, PUCHAR Buf, ULONG InLen, ULONG OutLen,
                             ULONG_PTR *Info)
{
    RDCU_LGX_ASK ask;
    RDCU_SIZE bytes = 0;
    RDCU_STATUS st = RDCU_E_FAILED;
    RDCU_CTL *ctl;
    RDCU_U32 n;
    RDCU_U32 r;

    *Info = 0;
    if (!RdcuEhciCoreEnter()) {
        return STATUS_IO_TIMEOUT;
    }
    ctl = (Ext->Host != NULL) ? Ext->Host->Ctl : (RDCU_CTL *)NULL;
    r = RdcuLgxMake(&ask, (const unsigned char *)Buf, (RDCU_U32)InLen, (RDCU_U32)OutLen, ctl);
    if (r == RDCU_LGX_ASK_OK) {
        st = RdcuLogExport(&ask.Ask, Buf, (RDCU_SIZE)OutLen, &bytes);
    }
    RdcuEhciCoreLeave();
    if (r == RDCU_LGX_ASK_SMALL) {
        return STATUS_BUFFER_TOO_SMALL;
    }
    if (r != RDCU_LGX_ASK_OK) {
        return STATUS_INVALID_PARAMETER;
    }
    switch (RdcuLgxAnswer(st, bytes, (RDCU_U32)OutLen, &n)) {
    case RDCU_LGX_ANS_OK:
        *Info = (ULONG_PTR)n;
        return STATUS_SUCCESS;
    case RDCU_LGX_ANS_PARAM:
        return STATUS_INVALID_PARAMETER;
    case RDCU_LGX_ANS_NOT_SUP:
        return STATUS_NOT_SUPPORTED;
    default:
        return STATUS_UNSUCCESSFUL;
    }
}

/* The node a hub request reaches, read under the core's mutex. */
typedef struct _DOOR_NODE {
    struct RdcuHost *Host;
    RDCU_EHCI_DEV  *Hub;            /* NULL for the root hub */
    ULONG           Ports;
    BOOLEAN         Root;
} DOOR_NODE;

/* The device with a row on a port of the node: a presented device, or a
   hub above one (rdcu_ehci_tree.c; question 1353); NULL for none, among
   them a root port whose device went to its companion (question 526).
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
static RDCU_EHCI_DEV *DoorPortDevice(const DOOR_NODE *N, ULONG Port)
{
    RDCU_EHCI_DEV *d;
    ULONG i;

    if (Port == 0 || Port > N->Ports) {
        return NULL;
    }
    for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
        d = &RdcuEhciDevs[i];
        if (d->Live && d->Host == N->Host && d->Parent == N->Hub && d->Port == Port) {
            return d;
        }
    }
    return NULL;
}

/* usbnt.h's speed as the door's. IRQL: any. */
static RDCU_EHCI_U32 DoorSpeed(UCHAR Speed)
{
    if (Speed == USB_SPEED_LOW) {
        return RDCU_EHCI_SPD_LOW;
    }
    if (Speed == USB_SPEED_FULL) {
        return RDCU_EHCI_SPD_FULL;
    }
    return RDCU_EHCI_SPD_HIGH;
}

/* A device's configuration bmAttributes, from the copy the core chose
   (USB 2.0, section 9.6.3), 0 when it holds none. IRQL: any; the core's
   mutex held. */
static ULONG DoorConfigAttributes(RDCU_EHCI_DEV *D)
{
    if (D->Config == NULL || D->ConfigLen < 9) {
        return 0;
    }
    return D->Config[7];
}

/* IRQL: any; no lock needed. The caller supplies the core's EP0 limit. */
static NTSTATUS DoorDescLength(ULONG Length, ULONG MaxControl)
{
    /* WINUSB 1.4, usbdi.c Control: room for the data stage in 64 KiB. */
    if (Length > 0x10000UL - 64 || Length > MaxControl) {
        return STATUS_INVALID_PARAMETER;
    }
    return STATUS_SUCCESS;
}

/* What a descriptor request to forward names (section 6.1): DOOR_K_FUNC
   through a live function, DOOR_K_HUB a hub's by the worker. */
#define DOOR_K_FUNC     1
#define DOOR_K_HUB      2
#define DOOR_K_HUBDESC  3   /* a hub's own hub descriptor, no outer request */

typedef struct _DOOR_FWDREQ {
    ULONG           Kind;
    RDCU_EHCI_DPLAN Plan;
    UCHAR           DevIndex;
    ULONG           DevGen;
} DOOR_FWDREQ;

/* A hub's requests (section 4.3), the node read and answered in one hold
   of the core's mutex; a driver key read after it, on a referenced PDO.
   STATUS_PENDING with *Fwd filled for a descriptor read from the device
   (section 6.1), which the caller forwards. IRQL: PASSIVE_LEVEL; no lock
   held; the request counted on the hub's and the controller's doors. */
static NTSTATUS DoorHubRequest(PRDCU_EHCI_EXT Fdo, PRDCU_EHCI_EXT Ctrl, RDCU_EHCI_U32 What, PUCHAR Buf,
                               ULONG InLen, ULONG OutLen, ULONG_PTR *Info, DOOR_FWDREQ *Fwd)
{
    DOOR_NODE node;
    RDCU_EHCI_HUBDESC desc;
    RDCU_EHCI_CONN conn;
    RDCU_EHCI_DPLAN plan;
    RDCU_EHCI_U32 info = 0;
    RDCU_EHCI_U32 st = RDCU_EHCI_ST_SUCCESS;
    RDCU_EHCI_U32 port;
    WCHAR name[DOOR_KEY_CHARS];
    PDEVICE_OBJECT keyPdo = NULL;
    PDEVICE_OBJECT fpdo;
    PRDCU_EHCI_EXT cn;
    RDCU_EHCI_DEV *d;
    ULONG chars;
    ULONG i;
    KIRQL irql;
    NTSTATUS nst;

    *Info = 0;
    RtlZeroMemory(&node, sizeof(node));
    if (!RdcuEhciCoreEnter()) {
        return STATUS_IO_TIMEOUT;
    }
    node.Root = (BOOLEAN)(Fdo->Kind == RDCU_EHCI_KIND_RH_FDO);
    node.Host = Ctrl->Host;
    if (node.Host == NULL || node.Host->State != RDCU_EHCI_HS_RUNNING) {
        /* the controller stopped (a disable on 98 is a stop), not gone */
        RdcuEhciCoreLeave();
        return STATUS_DEVICE_NOT_READY;
    }
    if (node.Root) {
        node.Ports = node.Host->Ports;
    } else {
        node.Hub = RdcuEhciTreeNodeDev((PRDCU_EHCI_EXT)Fdo->Pdo->DeviceExtension);
        if (node.Hub == NULL) {
            RdcuEhciCoreLeave();
            return STATUS_DEVICE_NOT_CONNECTED;
        }
        node.Ports = node.Hub->HubPorts;
    }
    port = RdcuEhciDoorPort(Buf, InLen);

    switch (What) {
    case RDCU_EHCI_DR_NODE_INFO:
        if (node.Root) {
            RdcuEhciRootHubDesc(node.Ports, &desc);
            st = RdcuEhciNodeInfo(Buf, OutLen, &desc, 0, &info);
        } else {
            /* its own hub descriptor as read at its FDO's start; until
               then, or when the read failed, its port count and zeros
               (section 5.1) */
            KeAcquireSpinLock(&Fdo->DoorLock, &irql);
            if (Fdo->HubDescState == 1) {
                desc = Fdo->HubDesc;
            } else {
                (void)RdcuEhciHubDescParse(NULL, 0, node.Ports, &desc);
            }
            KeReleaseSpinLock(&Fdo->DoorLock, irql);
            st = RdcuEhciNodeInfo(Buf, OutLen, &desc, RdcuEhciBusPowered(DoorConfigAttributes(node.Hub)), &info);
        }
        break;

    case RDCU_EHCI_DR_CONN_INFO:
    case RDCU_EHCI_DR_CONN_EX:
        if (InLen < 4) {
            st = RDCU_EHCI_ST_BUFFER_TOO_SMALL;
            break;
        }
        if (port == 0 || port > node.Ports) {
            st = RDCU_EHCI_ST_INVALID_PARAMETER;
            break;
        }
        RtlZeroMemory(&conn, sizeof(conn));
        conn.Status = RDCU_EHCI_CONN_NONE;
        d = DoorPortDevice(&node, port);
        if (d != NULL) {
            conn.Status = RDCU_EHCI_CONN_CONNECTED;
            for (i = 0; i < 18; i++) {
                conn.DevDesc[i] = d->DevDesc[i];
            }
            conn.ConfigValue = d->ConfigValue;
            conn.Speed = DoorSpeed(d->Speed);
            conn.Address = 0;             /* the contract gives no address (question 1354) */
            cn = RdcuEhciTreeConnNode(d);
            conn.IsHub = (cn != NULL && cn->Kind == RDCU_EHCI_KIND_HUB_PDO && cn->HubLinked) ? 1 : 0;
            /* the open pipes of its functions in usbdi.c (section 5.2) */
            conn.Pipes = UsbdiOpenPipes(d, conn.Pipe, RDCU_EHCI_CONN_PIPES);
        }
        st = RdcuEhciConnInfo(Buf, InLen, OutLen, What == RDCU_EHCI_DR_CONN_EX, &conn, &info);
        break;

    case RDCU_EHCI_DR_CONN_ATTR:
        if (InLen < 4) {
            st = RDCU_EHCI_ST_BUFFER_TOO_SMALL;
            break;
        }
        if (port == 0 || port > node.Ports) {
            st = RDCU_EHCI_ST_INVALID_PARAMETER;
            break;
        }
        st = RdcuEhciConnAttr(Buf, InLen, OutLen,
                              DoorPortDevice(&node, port) != NULL ? RDCU_EHCI_CONN_CONNECTED : RDCU_EHCI_CONN_NONE,
                              &info);
        break;

    case RDCU_EHCI_DR_CONN_NAME:
        if (InLen < 4) {
            st = RDCU_EHCI_ST_BUFFER_TOO_SMALL;
            break;
        }
        if (port == 0 || port > node.Ports) {
            st = RDCU_EHCI_ST_INVALID_PARAMETER;
            break;
        }
        chars = 0;
        d = DoorPortDevice(&node, port);
        cn = (d != NULL) ? RdcuEhciTreeConnNode(d) : NULL;
        if (cn != NULL && cn->Kind == RDCU_EHCI_KIND_HUB_PDO && cn->HubLinked) {
            chars = RdcuEhciDoorFormat((RDCU_EHCI_U16 *)name, DOOR_KEY_CHARS, "", "RDCUEHUB", cn->Number);
        }
        /* a connection that is not a named hub: the empty name, success */
        st = RdcuEhciDoorName((RDCU_EHCI_U8 *)Buf, OutLen, 8, (const RDCU_EHCI_U16 *)name, chars, &info);
        break;

    case RDCU_EHCI_DR_CONN_KEY:
        if (InLen < 4) {
            st = RDCU_EHCI_ST_BUFFER_TOO_SMALL;
            break;
        }
        d = (port != 0 && port <= node.Ports) ? DoorPortDevice(&node, port) : NULL;
        cn = (d != NULL) ? RdcuEhciTreeConnNode(d) : NULL;
        if (cn == NULL || !cn->PnpStarted) {
            /* no devnode PnP has started on it yet */
            st = RDCU_EHCI_ST_INVALID_PARAMETER;
            break;
        }
        keyPdo = cn->Self;
        ObReferenceObject(keyPdo);
        break;

    case RDCU_EHCI_DR_HUB_CAPS:
        /* a root hub by its controller's type: a UHCI's or an OHCI's is not
           USB 2.0 capable (design record 0052, section 5.8) */
        st = RdcuEhciDoorUlong(Buf, OutLen,
                               RdcuEhciHubCaps(node.Root ? RdcuEhciRootKind(Ctrl->HcType) : RDCU_EHCI_ROOT_NONE,
                                               node.Root ? RDCU_EHCI_SPD_HIGH : DoorSpeed(node.Hub->Speed)),
                               &info);
        break;

    case RDCU_EHCI_DR_HUB_CAPS_EX:
        /* a hub's multiple-TT capability from its device descriptor's
           bDeviceProtocol 2 (USB 2.0, section 11.23.1) */
        st = RdcuEhciDoorUlong(Buf, OutLen,
                               RdcuEhciHubCapsEx(node.Root ? RdcuEhciRootKind(Ctrl->HcType) : RDCU_EHCI_ROOT_NONE,
                                                 node.Root ? RDCU_EHCI_SPD_HIGH : DoorSpeed(node.Hub->Speed),
                                                 node.Root ? 0 : (node.Hub->DevDesc[6] == 2),
                                                 node.Root ? 0 : (node.Hub->HubMtt != 0)),
                               &info);
        break;

    case RDCU_EHCI_DR_DESCRIPTOR:
        st = RdcuEhciDescPlan(Buf, InLen, OutLen, &plan);
        if (st != RDCU_EHCI_ST_SUCCESS) {
            break;
        }
        d = (plan.Port != 0 && plan.Port <= node.Ports) ? DoorPortDevice(&node, plan.Port) : NULL;
        if (d == NULL) {
            st = RDCU_EHCI_ST_INVALID_PARAMETER;
            break;
        }
        switch (RdcuEhciDescRoute(plan.Value, d->ConfigIndex,
                                  RDCU_EHCI_DHAS_DEVICE |
                                      (d->Config != NULL && !d->CfgChosen ? RDCU_EHCI_DHAS_CONFIG : 0) |
                                      (d->IsHub ? RDCU_EHCI_DHAS_HUB : 0) |
                                      (RdcuEhciTreeLiveFunc(d, &fpdo) != NULL ? RDCU_EHCI_DHAS_FUNC : 0))) {
        case RDCU_EHCI_DSRC_DEVDESC:
            chars = (plan.Length < 18) ? plan.Length : 18;
            RtlCopyMemory(Buf + RDCU_EHCI_DESC_REQ_BYTES, d->DevDesc, chars);
            info = RdcuEhciDescInfo(&plan, chars);
            break;
        case RDCU_EHCI_DSRC_CONFIG:
            chars = (plan.Length < d->ConfigLen) ? plan.Length : d->ConfigLen;
            RtlCopyMemory(Buf + RDCU_EHCI_DESC_REQ_BYTES, d->Config, chars);
            info = RdcuEhciDescInfo(&plan, chars);
            break;
        case RDCU_EHCI_DSRC_FUNC:
        case RDCU_EHCI_DSRC_HUB:
            if (Ctrl->Suspended) {
                /* not held across the controller's sleep (section 6.5) */
                st = (RDCU_EHCI_U32)STATUS_DEVICE_NOT_READY;
                break;
            }
            st = (RDCU_EHCI_U32)DoorDescLength(plan.Length, d->MaxControl);
            if (st != RDCU_EHCI_ST_SUCCESS) {
                break;
            }
            Fwd->Kind = d->IsHub ? DOOR_K_HUB : DOOR_K_FUNC;
            Fwd->Plan = plan;
            Fwd->DevIndex = d->Index;
            Fwd->DevGen = d->Gen;
            st = (RDCU_EHCI_U32)STATUS_PENDING;
            break;
        default:
            /* neither a live function nor a hub's default pipe */
            st = RDCU_EHCI_ST_NOT_CONNECTED;
            break;
        }
        break;

    default:
        st = RDCU_EHCI_ST_INVALID_REQUEST;
        break;
    }
    RdcuEhciCoreLeave();

    if (keyPdo != NULL) {
        nst = DoorDriverKey(keyPdo, name, &chars);
        ObDereferenceObject(keyPdo);
        if (!NT_SUCCESS(nst)) {
            return nst;
        }
        st = RdcuEhciDoorName((RDCU_EHCI_U8 *)Buf, OutLen, 8, (const RDCU_EHCI_U16 *)name, chars, &info);
    }
    *Info = info;
    return (NTSTATUS)st;
}

/* ------------------------------------------------------------------ */
/* Descriptors read from a device (section 6)                           */
/* ------------------------------------------------------------------ */

/* A forwarded or queued request's context (section 6.3), nonpaged, listed
   on its controller FDO's DoorFwd. Fwd and Seen and the link are changed
   under the controller's DoorLock, Fwd's state, flag and routine also
   under the cancel spin lock, by rdcu_ehci_pure.c's machine; it holds one
   count of its controller's door and one of the receiving FDO's from its
   link to its last release. */
typedef struct _DOOR_FWD {
    LIST_ENTRY      Link;
    RDCU_EHCI_FWD   Fwd;
    ULONG           Kind;           /* DOOR_K_* */
    ULONG           Seen;           /* DOOR_SEEN_* */
    PIRP            Outer;          /* the user's request; NULL for DOOR_K_HUBDESC */
    PIRP            Inner;          /* DOOR_K_FUNC: the door's own, carrying Urb */
    PURB            Urb;
    PUCHAR          Bounce;         /* the data, never the outer request's buffer */
    PRDCU_EHCI_EXT  Ctrl;
    PRDCU_EHCI_EXT  Recv;           /* the FDO that received the outer request */
    PDEVICE_OBJECT  Pdo;            /* DOOR_K_FUNC: the function's PDO, referenced */
    PFILE_OBJECT    File;
    ULONG           Deadline;       /* OsTimeMs at which the timeout pass cancels */
    RDCU_EHCI_DPLAN Plan;
    UCHAR           DevIndex;       /* the device sent to */
    ULONG           DevGen;
    NTSTATUS        Status;         /* the inner request's answer */
    ULONG           Received;
} DOOR_FWD;

/* At least 5 s, as usbhub of 98 SE, 2000 SP4 and XP SP3 waits (section
   6.3), and as the core's synchronous entry waited for hub requests. */
#define DOOR_FWD_TIMEOUT_MS     5000UL
/* A hub descriptor's longest form (USB 2.0, section 11.23.2.1). */
#define DOOR_HUBDESC_BYTES      71

/* A reference dropped under the controller's list lock; the last unlinks
   the context in the same hold, and after the lock frees what it holds,
   the counts given back last (section 6.3, "The last release"). IRQL: <=
   DISPATCH_LEVEL; no lock held (the list lock is taken). */
static void DoorDrop(DOOR_FWD *C)
{
    PRDCU_EHCI_EXT ctrl = C->Ctrl;
    PRDCU_EHCI_EXT recv = C->Recv;
    KIRQL irql;
    int last;

    KeAcquireSpinLock(&ctrl->DoorLock, &irql);
    last = RdcuEhciFwdDrop(&C->Fwd);
    if (last) {
        RemoveEntryList(&C->Link);
    }
    KeReleaseSpinLock(&ctrl->DoorLock, irql);
    if (!last) {
        return;
    }
    if (C->Inner != NULL) {
        IoFreeIrp(C->Inner);
    }
    if (C->Urb != NULL) {
        ExFreePool(C->Urb);
    }
    if (C->Bounce != NULL) {
        ExFreePool(C->Bounce);
    }
    if (C->Pdo != NULL) {
        ObDereferenceObject(C->Pdo);
    }
    ExFreePool(C);
    DoorLeave(recv);
    DoorLeave(ctrl);
}

/* Any path but the cancel routine taking the outer request: the machine's
   routine flag and the request's own cancel routine cleared together.
   IRQL: DISPATCH_LEVEL; the cancel spin lock held. */
static BOOLEAN DoorTakeOuter(DOOR_FWD *C)
{
    if (C->Outer == NULL || !RdcuEhciFwdTakeOuter(&C->Fwd)) {
        return FALSE;
    }
    (void)IoSetCancelRoutine(C->Outer, NULL);
    return TRUE;
}

/* The outer request completed with the data received (section 6.5):
   Information 12 and the bytes, never past wLength. IRQL: <=
   DISPATCH_LEVEL; no lock held; the caller took the outer request. */
static void DoorAnswer(DOOR_FWD *C, NTSTATUS Status, ULONG Received)
{
    PIRP irp = C->Outer;
    ULONG n = (Received < C->Plan.Length) ? Received : C->Plan.Length;

    if (!NT_SUCCESS(Status)) {
        (void)DoorComplete(irp, Status, 0);
        return;
    }
    if (n != 0) {
        RtlCopyMemory((PUCHAR)irp->AssociatedIrp.SystemBuffer + RDCU_EHCI_DESC_REQ_BYTES, C->Bounce, n);
    }
    (void)DoorComplete(irp, Status, RdcuEhciDescInfo(&C->Plan, n));
}

/* The outer request's cancel routine: it owns the request, completes it
   STATUS_CANCELLED, cancels the inner request as the state allows and
   drops the owner's reference. IRQL: DISPATCH_LEVEL; called with the
   cancel spin lock held, which it lets go. */
static VOID NTAPI DoorOuterCancel(PDEVICE_OBJECT Dev, PIRP Irp)
{
    DOOR_FWD *c = (DOOR_FWD *)Irp->Tail.Overlay.DriverContext[0];
    RDCU_EHCI_U32 act = RDCU_EHCI_FWDC_NONE;

    (void)Dev;
    RdcuEhciFwdCancelRoutine(&c->Fwd);
    if (c->Kind == DOOR_K_FUNC) {
        act = RdcuEhciFwdAskCancel(&c->Fwd);
    }
    IoReleaseCancelSpinLock(Irp->CancelIrql);
    (void)DoorComplete(Irp, STATUS_CANCELLED, 0);
    if (act == RDCU_EHCI_FWDC_NOW) {
        (void)IoCancelIrp(c->Inner);
    } else if (c->Kind == DOOR_K_HUB) {
        (void)KeSetEvent(&RdcuEhciWorkerEvent, IO_NO_INCREMENT, FALSE);
    }
    DoorDrop(c);
}

/* The inner request's completion: its status and length kept, the outer
   request answered if this path takes it, the inner reference dropped;
   the inner IRP is the door's to free. It may run in the worker with the
   core's mutex held or inside the door's own submission, so it takes no
   mutex and waits for nothing: the cancel spin lock, then the list's.
   IRQL: <= DISPATCH_LEVEL; no lock held. */
static NTSTATUS NTAPI DoorInnerDone(PDEVICE_OBJECT Dev, PIRP Irp, PVOID Context)
{
    DOOR_FWD *c = (DOOR_FWD *)Context;
    KIRQL ci;
    BOOLEAN took;

    (void)Dev;
    c->Status = Irp->IoStatus.Status;
    c->Received = c->Urb->UrbControlDescriptorRequest.TransferBufferLength;
    IoAcquireCancelSpinLock(&ci);
    took = (BOOLEAN)RdcuEhciFwdInnerDone(&c->Fwd);
    if (took) {
        (void)IoSetCancelRoutine(c->Outer, NULL);
    }
    IoReleaseCancelSpinLock(ci);
    if (took) {
        DoorAnswer(c, c->Status, c->Received);
        DoorDrop(c);
    }
    DoorDrop(c);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* A context published: linked on its controller's list with its three
   references only while the controller's door and the receiving FDO's are
   both open and the handle's file object is unmarked by its cleanup
   (section 6.3, the cleanup's barrier), and in the same hold its outer
   request (Irp, NULL for none) pended with DriverContext and its cancel
   routine set, so that no walker or worker finds a context whose outer
   request is not ready. A request already cancelled is taken back here,
   *Cancelled TRUE, this path then owning it as its cancel routine would.
   The cancel spin lock, then the receiving FDO's door lock, then the
   controller's list lock. SUCCESS, else the refusal with nothing published
   and the request not marked pending. IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS DoorFwdLink(DOOR_FWD *C, PIRP Irp, BOOLEAN *Cancelled)
{
    KIRQL ci;
    KIRQL ri;
    KIRQL li;
    RDCU_EHCI_U32 st;

    *Cancelled = FALSE;
    IoAcquireCancelSpinLock(&ci);
    KeAcquireSpinLock(&C->Recv->DoorLock, &ri);
    KeAcquireSpinLock(&C->Ctrl->DoorLock, &li);
    st = RdcuEhciGateLink(&C->Ctrl->Gate, &C->Recv->Gate,
                          C->File != NULL && C->File->FsContext2 == (PVOID)&DoorCleanedMark);
    if (st == RDCU_EHCI_ST_SUCCESS) {
        RdcuEhciFwdInit(&C->Fwd);
        InsertTailList(&C->Ctrl->DoorFwd, &C->Link);
        if (Irp != NULL) {
            IoMarkIrpPending(Irp);
            Irp->Tail.Overlay.DriverContext[0] = C;
            (void)IoSetCancelRoutine(Irp, DoorOuterCancel);
            if (Irp->Cancel && IoSetCancelRoutine(Irp, NULL) != NULL) {
                RdcuEhciFwdCancelRoutine(&C->Fwd);
                (void)RdcuEhciFwdAskCancel(&C->Fwd);
                *Cancelled = TRUE;
            }
        }
    }
    KeReleaseSpinLock(&C->Ctrl->DoorLock, li);
    KeReleaseSpinLock(&C->Recv->DoorLock, ri);
    IoReleaseCancelSpinLock(ci);
    return (NTSTATUS)st;
}

/* A descriptor request read from the device (sections 6.1 to 6.4). The
   context made and linked first; the outer request pended with its cancel
   routine (Building); for a hub, queued to the worker; for a device, the
   inner IRP, the URB and the bounce buffer made, then the function chosen
   and the request submitted through usbdi.c's entry in one hold of the
   core's mutex (Submitting), and the state moved on when the entry
   returns. STATUS_PENDING once linked, the request's two door counts then
   the context's; any other status before that, the caller completing the
   request and giving its counts back. IRQL: PASSIVE_LEVEL; no lock held;
   the request counted on both doors. */
static NTSTATUS DoorForward(PRDCU_EHCI_EXT Fdo, PRDCU_EHCI_EXT Ctrl, PIRP Irp, const DOOR_FWDREQ *Req)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PIO_STACK_LOCATION sl;
    DOOR_FWD *c;
    struct _UD_FUNC *f = NULL;
    PDEVICE_OBJECT pdo = NULL;
    RDCU_EHCI_DEV *d;
    NTSTATUS fail = STATUS_SUCCESS;
    NTSTATUS st;
    RDCU_EHCI_U32 act;
    KIRQL ci;
    BOOLEAN cancelled = FALSE;
    BOOLEAN took;

    c = (DOOR_FWD *)ExAllocatePoolWithTag(NonPagedPool, sizeof(DOOR_FWD), RDCU_EHCI_TAG);
    if (c == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    RtlZeroMemory(c, sizeof(*c));
    c->Kind = Req->Kind;
    c->Outer = Irp;
    c->Ctrl = Ctrl;
    c->Recv = Fdo;
    c->File = stack->FileObject;
    c->Plan = Req->Plan;
    c->DevIndex = Req->DevIndex;
    c->DevGen = Req->DevGen;
    c->Deadline = OsTimeMs() + DOOR_FWD_TIMEOUT_MS;
    /* the bounce buffer before the link, so that a queued hub request,
       once published, has nothing left to fail */
    c->Bounce = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, c->Plan.Length != 0 ? c->Plan.Length : 1,
                                              RDCU_EHCI_TAG);
    if (c->Bounce == NULL) {
        ExFreePool(c);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    /* Building: the outer request pended, its cancel routine set before
       the inner request exists, in the hold that publishes the context */
    st = DoorFwdLink(c, Irp, &cancelled);
    if (!NT_SUCCESS(st)) {
        /* never linked, seen by no other path: freed here, the one
           exception to the last-release rule */
        ExFreePool(c->Bounce);
        ExFreePool(c);
        return st;
    }
    if (cancelled) {
        (void)DoorComplete(Irp, STATUS_CANCELLED, 0);
        DoorDrop(c);
    }

    if (c->Kind == DOOR_K_HUB) {

        /* the worker sends it, one per pass; the inner reference is its
           job's (section 6.4) */
        IoAcquireCancelSpinLock(&ci);
        RdcuEhciFwdSubmitting(&c->Fwd);
        (void)RdcuEhciFwdSubmitDone(&c->Fwd);
        IoReleaseCancelSpinLock(ci);
        (void)KeSetEvent(&RdcuEhciWorkerEvent, IO_NO_INCREMENT, FALSE);
        DoorDrop(c);
        return STATUS_PENDING;
    } else {
        c->Inner = IoAllocateIrp(2, FALSE);
        c->Urb = (PURB)ExAllocatePoolWithTag(NonPagedPool, sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST),
                                            RDCU_EHCI_TAG);
        if (c->Inner == NULL || c->Urb == NULL) {
            fail = STATUS_INSUFFICIENT_RESOURCES;
        }
    }

    if (fail == STATUS_SUCCESS && !RdcuEhciCoreEnter()) {
        fail = STATUS_IO_TIMEOUT;
    }
    if (fail == STATUS_SUCCESS) {
        RtlZeroMemory(c->Urb, sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST));
        c->Urb->UrbHeader.Length = (USHORT)sizeof(struct _URB_CONTROL_DESCRIPTOR_REQUEST);
        c->Urb->UrbHeader.Function = URB_FUNCTION_GET_DESCRIPTOR_FROM_DEVICE;
        c->Urb->UrbControlDescriptorRequest.TransferBuffer = c->Bounce;
        c->Urb->UrbControlDescriptorRequest.TransferBufferLength = c->Plan.Length;
        c->Urb->UrbControlDescriptorRequest.Index = (UCHAR)(c->Plan.Value & 0xFF);
        c->Urb->UrbControlDescriptorRequest.DescriptorType = (UCHAR)(c->Plan.Value >> 8);
        c->Urb->UrbControlDescriptorRequest.LanguageId = (USHORT)c->Plan.Index;
        /* the upper location the door's, its completion routine set in the
           lower, which is made current naming the function's PDO, as a
           class driver's request would reach usbdi.c */
        IoSetNextIrpStackLocation(c->Inner);
        IoGetCurrentIrpStackLocation(c->Inner)->DeviceObject = Fdo->Self;
        sl = IoGetNextIrpStackLocation(c->Inner);
        sl->MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
        sl->Parameters.DeviceIoControl.IoControlCode = IOCTL_INTERNAL_USB_SUBMIT_URB;
        sl->Parameters.Others.Argument1 = c->Urb;
        IoSetCompletionRoutine(c->Inner, DoorInnerDone, c, TRUE, TRUE, TRUE);
        c->Inner->IoStatus.Status = STATUS_NOT_SUPPORTED;

        d = (c->DevIndex < RDCU_EHCI_DEV_MAX) ? &RdcuEhciDevs[c->DevIndex] : NULL;
        if (d != NULL && d->Live && d->Gen == c->DevGen) {
            f = RdcuEhciTreeLiveFunc(d, &pdo);
        }
        if (f == NULL) {
            fail = STATUS_DEVICE_NOT_CONNECTED;
        } else {
            ObReferenceObject(pdo);
            c->Pdo = pdo;
            IoSetNextIrpStackLocation(c->Inner);
            IoGetCurrentIrpStackLocation(c->Inner)->DeviceObject = pdo;
            IoAcquireCancelSpinLock(&ci);
            RdcuEhciFwdSubmitting(&c->Fwd);
            IoReleaseCancelSpinLock(ci);
            /* queued, never waited for: Queue returns STATUS_PENDING, or
               the request completes inside (Fail, a cancelled IRP) */
            (void)UsbdiDoorControl(f, c->Inner, c->Urb);
        }
        RdcuEhciCoreLeave();
    }

    if (fail != STATUS_SUCCESS) {
        /* nothing handed to usbdi.c: the inner reference dropped unused,
           the outer request completed if this path takes it, the
           submitter's reference last; the one teardown frees what was
           made */
        IoAcquireCancelSpinLock(&ci);
        took = (BOOLEAN)RdcuEhciFwdBuildFailed(&c->Fwd);
        if (took) {
            (void)IoSetCancelRoutine(Irp, NULL);
        }
        IoReleaseCancelSpinLock(ci);
        DoorDrop(c);
        if (took) {
            (void)DoorComplete(Irp, fail, 0);
            DoorDrop(c);
        }
        DoorDrop(c);
        return STATUS_PENDING;
    }

    IoAcquireCancelSpinLock(&ci);
    act = RdcuEhciFwdSubmitDone(&c->Fwd);
    IoReleaseCancelSpinLock(ci);
    if (act == RDCU_EHCI_FWDC_NOW) {
        (void)IoCancelIrp(c->Inner);
    }
    DoorDrop(c);
    return STATUS_PENDING;
}

/* A walker of a controller's list (section 6.3): the controller's remove
   (Recv NULL, every context), a hub FDO's remove (its contexts) or a
   handle's cleanup (its contexts); each context it has not acted on is
   referenced under the list lock, then its outer request completed with
   Answer if this path takes it and its inner request cancelled as its
   state allows, the reference dropped last. In rounds of a few, the mark
   in Seen keeping each to one action. IRQL: PASSIVE_LEVEL; no lock held;
   the caller holds a door count of Ctrl's or runs its remove. */
static void DoorWalk(PRDCU_EHCI_EXT Ctrl, ULONG Seen, PRDCU_EHCI_EXT Recv, PFILE_OBJECT File, NTSTATUS Answer)
{
    DOOR_FWD *got[8];
    BOOLEAN job[8];
    PLIST_ENTRY e;
    ULONG n;
    ULONG i;
    KIRQL irql;
    KIRQL ci;
    RDCU_EHCI_U32 act;
    BOOLEAN took;

    do {
        n = 0;
        KeAcquireSpinLock(&Ctrl->DoorLock, &irql);
        for (e = Ctrl->DoorFwd.Flink; e != &Ctrl->DoorFwd && n < 8; e = e->Flink) {
            DOOR_FWD *c = CONTAINING_RECORD(e, DOOR_FWD, Link);

            if ((c->Seen & Seen) != 0 || (Recv != NULL && c->Recv != Recv) || (File != NULL && c->File != File)) {
                continue;
            }
            if (RdcuEhciFwdRef(&c->Fwd)) {
                c->Seen |= Seen;
                /* a queued hub request or read the worker has not taken:
                   this walker takes its job, so that a closed door, which
                   the worker no longer serves, still drains */
                job[n] = (BOOLEAN)(c->Kind != DOOR_K_FUNC && (c->Seen & DOOR_SEEN_WORKER) == 0);
                if (job[n]) {
                    c->Seen |= DOOR_SEEN_WORKER;
                }
                got[n++] = c;
            }
        }
        KeReleaseSpinLock(&Ctrl->DoorLock, irql);
        for (i = 0; i < n; i++) {
            IoAcquireCancelSpinLock(&ci);
            took = DoorTakeOuter(got[i]);
            act = (got[i]->Kind == DOOR_K_FUNC) ? RdcuEhciFwdAskCancel(&got[i]->Fwd) : RDCU_EHCI_FWDC_NONE;
            IoReleaseCancelSpinLock(ci);
            if (took) {
                (void)DoorComplete(got[i]->Outer, Answer, 0);
                DoorDrop(got[i]);
            }
            if (act == RDCU_EHCI_FWDC_NOW) {
                (void)IoCancelIrp(got[i]->Inner);
            }
            if (job[i]) {
                DoorDrop(got[i]);
            } else if (took && got[i]->Kind == DOOR_K_HUB) {
                (void)KeSetEvent(&RdcuEhciWorkerEvent, IO_NO_INCREMENT, FALSE);
            }
            DoorDrop(got[i]);
        }
    } while (n == 8);

}

/* A hub's own hub descriptor queued for the worker (section 5.1): a
   context with no outer request, holding the hub FDO's and the
   controller's door counts until the worker has read it. Best effort: a
   hub whose read is not queued answers its port count and zeros. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
static void DoorQueueHubDesc(PRDCU_EHCI_EXT Fdo, PRDCU_EHCI_EXT Ctrl)
{
    PRDCU_EHCI_EXT pdo = (PRDCU_EHCI_EXT)Fdo->Pdo->DeviceExtension;
    DOOR_FWD *c;
    KIRQL irql;
    KIRQL ci;
    BOOLEAN entered;
    BOOLEAN cancelled;

    c = (DOOR_FWD *)ExAllocatePoolWithTag(NonPagedPool, sizeof(DOOR_FWD), RDCU_EHCI_TAG);
    if (c == NULL) {
        return;
    }
    RtlZeroMemory(c, sizeof(*c));
    c->Bounce = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, DOOR_HUBDESC_BYTES, RDCU_EHCI_TAG);
    if (c->Bounce == NULL) {
        ExFreePool(c);
        return;
    }
    c->Kind = DOOR_K_HUBDESC;
    c->Ctrl = Ctrl;
    c->Recv = Fdo;
    c->DevIndex = pdo->DevIndex;
    c->DevGen = pdo->Gen;
    KeAcquireSpinLock(&Fdo->DoorLock, &irql);
    entered = (BOOLEAN)(RdcuEhciGateEnter(&Fdo->Gate) == RDCU_EHCI_ST_SUCCESS);
    KeReleaseSpinLock(&Fdo->DoorLock, irql);
    if (entered) {
        KeAcquireSpinLock(&Ctrl->DoorLock, &irql);
        entered = (BOOLEAN)(RdcuEhciGateEnter(&Ctrl->Gate) == RDCU_EHCI_ST_SUCCESS);
        KeReleaseSpinLock(&Ctrl->DoorLock, irql);
        if (!entered) {
            DoorLeave(Fdo);
        }
    }
    if (!entered || !NT_SUCCESS(DoorFwdLink(c, NULL, &cancelled))) {
        if (entered) {
            DoorLeave(Ctrl);
            DoorLeave(Fdo);
        }
        ExFreePool(c->Bounce);
        ExFreePool(c);
        return;
    }
    /* no outer request: the owner's reference given up at once, and the
       submitter's; the worker's job holds the inner one */
    IoAcquireCancelSpinLock(&ci);
    (void)RdcuEhciFwdTakeOuter(&c->Fwd);
    RdcuEhciFwdSubmitting(&c->Fwd);
    (void)RdcuEhciFwdSubmitDone(&c->Fwd);
    IoReleaseCancelSpinLock(ci);
    DoorDrop(c);
    DoorDrop(c);
    (void)KeSetEvent(&RdcuEhciWorkerEvent, IO_NO_INCREMENT, FALSE);
}

/* The hub FDO's fixed-size class descriptor probe. IRQL: PASSIVE_LEVEL;
   the core's mutex held. */
static int DoorReadHubDesc(RDCU_EHCI_DEV *Dev, PUCHAR Buf, ULONG *Actual)
{
    RDCU_U8 setup[8];
    RDCU_U32 got = 0;
    RDCU_U32 r;

    *Actual = 0;
    setup[0] = 0xA0;
    setup[1] = USB_REQ_GET_DESCRIPTOR;
    setup[2] = 0;
    setup[3] = 0x29;
    setup[4] = 0;
    setup[5] = 0;
    setup[6] = DOOR_HUBDESC_BYTES;
    setup[7] = 0;
    r = RdcuDevControl(Dev->Handle, setup, DOOR_HUBDESC_BYTES, RDCU_CTL_POLICY_RECOVER, &got);
    if (r == RDCU_CTL_NOT_SENT) {
        /* not sent: gone only where the row says so; the default pipe
           busy, the deadline or the reset's gate are not an absence */
        return Dev->Live ? USB_ERR_IO : USB_ERR_NODEV;
    }
    if (r != RDCU_CTL_DONE) {
        return USB_ERR_IO;
    }
    *Actual = RdcuDevControlData(Dev->Handle, Buf, DOOR_HUBDESC_BYTES);
    return USB_OK;
}

typedef struct _DOOR_HUB_READ {
    struct _DOOR_HUB_READ *Next;
    RDCU_XFER Xfer;
    DOOR_FWD *Job;
    ULONG Deadline;
    ULONG CompletedAt;
    BOOLEAN Done;
} DOOR_HUB_READ;

/* Completion runs within a poll or core work entry. IRQL: <= DISPATCH_LEVEL;
   the host's core mutex held, no contract lock held. */
static void DoorHubDone(RDCU_XFER *Xfer)
{
    DOOR_HUB_READ *read = (DOOR_HUB_READ *)Xfer->Context;

    read->CompletedAt = RdcuSvcClockMs();
    read->Done = TRUE;
    (void)KeSetEvent(&RdcuEhciWorkerEvent, IO_NO_INCREMENT, FALSE);
}

/* Free a refused or retired transfer. The allocator honors a kept
   controller halt. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void DoorHubFree(struct RdcuHost *Host, DOOR_HUB_READ *Read)
{
    RdcuSvcDmaFree(Host, Read->Xfer.Buffer, Read->Xfer.Length);
    ExFreePool(Read);
}

/* Keep the record and DMA across later reads and callbacks.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void DoorHubRetire(struct RdcuHost *Host, DOOR_HUB_READ *Read)
{
    Read->Next = Host->DoorHubRetired;
    Host->DoorHubRetired = Read;
    Host->DoorHubRetiredCount++;
}

/* An EHCI cancellation callback can follow an unproven unlink. Keep its
   contiguous DMA until release even after the callback. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
static BOOLEAN DoorHubHoldDma(struct RdcuHost *Host, DOOR_HUB_READ *Read)
{
    return (BOOLEAN)(Read->Xfer.Status == RDCU_E_KEPT ||
                     (Read->Xfer.Status == RDCU_E_CANCELLED &&
                      Host->Fdo->HcType == RDCU_EHCI_HC_EHCI));
}

/* Reap after callbacks have returned. IRQL: PASSIVE_LEVEL;
   the core's mutex held. */
static void DoorHubReap(struct RdcuHost *Host)
{
    DOOR_HUB_READ **link = &Host->DoorHubRetired;

    while (*link != NULL) {
        DOOR_HUB_READ *read = *link;

        if (read->Done && !DoorHubHoldDma(Host, read)) {
            *link = read->Next;
            Host->DoorHubRetiredCount--;
            DoorHubFree(Host, read);
        } else {
            link = &read->Next;
        }
    }
}

/* RdcuCtlRelease has ended this start's callbacks. The allocator keeps
   DMA pinned if the halt was unproven. A transfer explicitly kept by the
   core stays its own, including the record. IRQL: PASSIVE_LEVEL;
   the core's mutex held. */
void RdcuEhciDoorRelease(struct RdcuHost *Host)
{
    DOOR_HUB_READ *read;

    while ((read = Host->DoorHubRetired) != NULL) {
        Host->DoorHubRetired = read->Next;
        Host->DoorHubRetiredCount--;
        if (read->Xfer.Status != RDCU_E_KEPT) {
            DoorHubFree(Host, read);
        }
    }
}

/* Map the client EP0 result to the door's status. IRQL: any; no lock needed. */
static NTSTATUS DoorHubStatus(RDCU_STATUS Status)
{
    switch (Status) {
    case RDCU_OK:
        return STATUS_SUCCESS;
    case RDCU_E_GONE:
        return STATUS_DEVICE_NOT_CONNECTED;
    case RDCU_E_PARAM:
        return STATUS_INVALID_PARAMETER;
    case RDCU_E_NOMEM:
        return STATUS_INSUFFICIENT_RESOURCES;
    default:
        return STATUS_UNSUCCESSFUL;
    }
}

/* The slot is borrowed only under the core gate. Never cancel through a
   pipe saved by a read after the slot was retired or reused.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
static RDCU_EHCI_DEV *DoorHubDevice(DOOR_FWD *Job)
{
    RDCU_EHCI_DEV *dev;

    if (Job->DevIndex >= RDCU_EHCI_DEV_MAX) {
        return NULL;
    }
    dev = &RdcuEhciDevs[Job->DevIndex];
    return dev->Live && dev->Gen == Job->DevGen && dev->Host == Job->Ctrl->Host ?
           dev : NULL;
}

/* Submit on client EP0. The transfer record and its DMA can outlive the
   door context. Publish the active record before submit for an inline
   callback. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static NTSTATUS DoorReadHubRequest(RDCU_EHCI_DEV *Dev, DOOR_FWD *Job)
{
    struct RdcuHost *host = Dev->Host;
    DOOR_HUB_READ *read;
    RDCU_XFER *x;
    RDCU_STATUS st;
    NTSTATUS status;
    const RDCU_EHCI_DPLAN *plan = &Job->Plan;
    ULONG len = plan->Length;

    status = DoorDescLength(len, Dev->MaxControl);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    /* The active record can become one additional retired record. */
    if (host->DoorHubRetiredCount >= 4) {
        return STATUS_DEVICE_NOT_READY;
    }
    read = (DOOR_HUB_READ *)ExAllocatePoolWithTag(NonPagedPool, sizeof(*read), RDCU_EHCI_TAG);
    if (read == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    RtlZeroMemory(read, sizeof(*read));
    x = &read->Xfer;
    if (len != 0) {
        x->Buffer = RdcuSvcDmaAlloc(host, len, RDCU_PAGE_SIZE, 0, &x->DevAddr);
        if (x->Buffer == NULL) {
            ExFreePool(read);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
    }
    x->Pipe = RdcuDevPipe0(Dev->Handle);
    x->Length = len;
    x->Direction = RDCU_DIR_IN;
    x->Flags = RDCU_XFER_SHORT_OK;
    x->Setup[0] = 0x80;
    x->Setup[1] = USB_REQ_GET_DESCRIPTOR;
    x->Setup[2] = (RDCU_U8)plan->Value;
    x->Setup[3] = (RDCU_U8)(plan->Value >> 8);
    x->Setup[4] = (RDCU_U8)plan->Index;
    x->Setup[5] = (RDCU_U8)(plan->Index >> 8);
    x->Setup[6] = (RDCU_U8)len;
    x->Setup[7] = (RDCU_U8)(len >> 8);
    x->Complete = DoorHubDone;
    x->Context = read;
    read->Job = Job;
    read->Deadline = RdcuSvcClockMs() + DOOR_FWD_TIMEOUT_MS;
    host->DoorHubActive = read;

    st = RdcuXferSubmit(x->Pipe, x);
    if (st != RDCU_OK) {
        host->DoorHubActive = NULL;
        DoorHubFree(host, read);
        if ((st == RDCU_E_REFUSED || st == RDCU_E_BUSY) &&
            RdcuSvcWaitCancelled(host) == RDCU_CANCEL_GONE) {
            st = RDCU_E_GONE;
        }
        return DoorHubStatus(st);
    }
    return STATUS_PENDING;
}

/* Take the outer request, if still available, before copying its data.
   IRQL: PASSIVE_LEVEL; the core's mutex held, takes the cancel spin lock. */
static void DoorHubAnswer(DOOR_FWD *Job, NTSTATUS Status, ULONG Actual)
{
    KIRQL ci;
    BOOLEAN took;

    IoAcquireCancelSpinLock(&ci);
    took = DoorTakeOuter(Job);
    IoReleaseCancelSpinLock(ci);
    if (took) {
        DoorAnswer(Job, Status, Actual);
        DoorDrop(Job);
    }
}

/* End the active job without waiting on the transfer. After this point
   the completion can only reach the transfer record, never the door.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void DoorHubFinish(struct RdcuHost *Host, RDCU_EHCI_DEV *Dev,
                          NTSTATUS Status, ULONG Actual)
{
    DOOR_HUB_READ *read = Host->DoorHubActive;
    DOOR_FWD *job = read->Job;
    RDCU_XFER *x = &read->Xfer;

    Host->DoorHubActive = NULL;
    read->Job = NULL;
    if (!read->Done && Dev != NULL && RdcuDevPipe0(Dev->Handle) == x->Pipe) {
        (void)RdcuXferCancelOne(x->Pipe, x);
    }
    if (!read->Done || DoorHubHoldDma(Host, read)) {
        DoorHubRetire(Host, read);
    } else {
        DoorHubFree(Host, read);
    }
    DoorHubAnswer(job, Status, Actual);
    DoorDrop(job);                 /* the job's reference */
}

/* Advances an outstanding read without waiting for either its callback
   or another work pass. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void DoorHubProgress(struct RdcuHost *Host)
{
    DOOR_HUB_READ *read = Host->DoorHubActive;
    DOOR_FWD *job = read->Job;
    RDCU_XFER *x = &read->Xfer;
    RDCU_EHCI_DEV *dev = DoorHubDevice(job);
    KIRQL ci;
    BOOLEAN waiting;
    NTSTATUS status;
    RDCU_U32 cancel = RdcuSvcWaitCancelled(Host);
    ULONG actual = 0;

    IoAcquireCancelSpinLock(&ci);
    waiting = (BOOLEAN)(job->Fwd.Routine != 0);
    IoReleaseCancelSpinLock(ci);

    if (cancel != RDCU_CANCEL_NONE) {
        dev = NULL;
        status = cancel == RDCU_CANCEL_GONE ? STATUS_DEVICE_NOT_CONNECTED : STATUS_DEVICE_NOT_READY;
    } else if (!waiting) {
        status = STATUS_CANCELLED;
    } else if (dev == NULL) {
        status = STATUS_DEVICE_NOT_CONNECTED;
    } else if (read->Done && (LONG)(read->CompletedAt - read->Deadline) <= 0) {
        status = DoorHubStatus(x->Status);
        if (NT_SUCCESS(status) && x->Actual != 0) {
            if (x->Actual > x->Length) {
                status = STATUS_UNSUCCESSFUL;
            } else {
                actual = (ULONG)x->Actual;
                RtlCopyMemory(job->Bounce, x->Buffer, actual);
            }
        }
    } else if ((LONG)(RdcuSvcClockMs() - read->Deadline) >= 0) {
        status = STATUS_UNSUCCESSFUL;
    } else {
        return;
    }
    DoorHubFinish(Host, dev, status, actual);
}

/* Close, stop and suspend can finish the active read without the worker.
   Controller transitions let the core retire the transfer with its other
   work, without scheduling an unlink on a gone or unpowered controller.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
void RdcuEhciDoorEndHubRead(PRDCU_EHCI_EXT Ctrl, PRDCU_EHCI_EXT Recv,
                           NTSTATUS Status, BOOLEAN Cancel)
{
    struct RdcuHost *host = Ctrl->Host;
    DOOR_HUB_READ *read;

    if (host != NULL && (read = host->DoorHubActive) != NULL &&
        (Recv == NULL || read->Job->Recv == Recv)) {
        RDCU_EHCI_DEV *dev = NULL;

        if (Cancel && RdcuSvcWaitCancelled(host) == RDCU_CANCEL_NONE) {
            dev = DoorHubDevice(read->Job);
        }
        DoorHubFinish(host, dev, Status, 0);
    }
}

/* TRUE transfers the job reference to an accepted read, which can finish
   inline if the callback already ran. FALSE leaves the reference for the
   caller to drop. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static BOOLEAN DoorHubJob(DOOR_FWD *C)
{
    RDCU_EHCI_DEV *d = DoorHubDevice(C);
    BOOLEAN live = (BOOLEAN)(d != NULL);
    RDCU_EHCI_HUBDESC desc;
    ULONG actual = 0;
    KIRQL ci;
    KIRQL irql;
    NTSTATUS st;
    BOOLEAN open;
    BOOLEAN waiting;
    int r;

    KeAcquireSpinLock(&C->Recv->DoorLock, &irql);
    open = (BOOLEAN)(C->Recv->Gate.Open != 0);
    KeReleaseSpinLock(&C->Recv->DoorLock, irql);
    if (!open) {
        DoorHubAnswer(C, STATUS_DEVICE_NOT_CONNECTED, 0);
        return FALSE;
    }
    if (C->Kind == DOOR_K_HUBDESC) {
        r = live ? DoorReadHubDesc(d, C->Bounce, &actual) : USB_ERR_NODEV;
        KeAcquireSpinLock(&C->Recv->DoorLock, &irql);
        if (r == USB_OK && RdcuEhciHubDescParse(C->Bounce, actual, live ? d->HubPorts : 0, &desc)) {
            C->Recv->HubDesc = desc;
            C->Recv->HubDescState = 1;
        } else {
            C->Recv->HubDescState = 2;
        }
        KeReleaseSpinLock(&C->Recv->DoorLock, irql);
        if (r != USB_OK) {
            UsbLog(LOG_INFO, "door: hub %u: its hub descriptor not read (%d)\n", C->DevIndex, r);
        }
        return FALSE;
    }
    IoAcquireCancelSpinLock(&ci);
    waiting = (BOOLEAN)(C->Fwd.Routine != 0);
    IoReleaseCancelSpinLock(ci);
    if (!waiting) {
        return FALSE;
    }
    if (!live) {
        st = STATUS_DEVICE_NOT_CONNECTED;
    } else if (C->Ctrl->Suspended || d->Host->State != RDCU_EHCI_HS_RUNNING) {
        st = STATUS_DEVICE_NOT_READY;
    } else {
        st = DoorReadHubRequest(d, C);
        if (st == STATUS_PENDING) {
            DoorHubProgress(d->Host);
            return TRUE;
        }
    }
    DoorHubAnswer(C, st, 0);
    return FALSE;
}

/* The worker's pass for one controller (sections 6.3 and 6.4), under a
   door count of its own: each forwarded request past its deadline
   cancelled as its state allows (once), then at most one queued hub
   request or hub descriptor read sent. Active retirement runs even after
   admission closes. IRQL: PASSIVE_LEVEL; the core's mutex
   held (the worker's pass). */
void RdcuEhciDoorService(PRDCU_EHCI_EXT Ctrl)
{
    DOOR_FWD *got[8];
    DOOR_FWD *job = NULL;
    PLIST_ENTRY e;
    struct RdcuHost *host = Ctrl->Host;
    ULONG now = OsTimeMs();
    ULONG n = 0;
    ULONG i;
    KIRQL irql;
    KIRQL ci;
    RDCU_EHCI_U32 act;

    /* Closing admission must not prevent an existing reference leaving. */
    if (host != NULL) {
        DoorHubReap(host);
        if (host->DoorHubActive != NULL) {
            DoorHubProgress(host);
        }
    }
    KeAcquireSpinLock(&Ctrl->DoorLock, &irql);
    if (RdcuEhciGateEnter(&Ctrl->Gate) != RDCU_EHCI_ST_SUCCESS) {
        KeReleaseSpinLock(&Ctrl->DoorLock, irql);
        return;
    }
    for (e = Ctrl->DoorFwd.Flink; e != &Ctrl->DoorFwd; e = e->Flink) {
        DOOR_FWD *c = CONTAINING_RECORD(e, DOOR_FWD, Link);

        if (c->Kind == DOOR_K_FUNC) {
            if (n < 8 && (c->Seen & DOOR_SEEN_TIMEOUT) == 0 && (LONG)(now - c->Deadline) >= 0 &&
                RdcuEhciFwdRef(&c->Fwd)) {
                c->Seen |= DOOR_SEEN_TIMEOUT;
                got[n++] = c;
            }
        } else if (job == NULL && (host == NULL || host->DoorHubActive == NULL) &&
                   (c->Seen & DOOR_SEEN_WORKER) == 0 && RdcuEhciFwdRef(&c->Fwd)) {
            c->Seen |= DOOR_SEEN_WORKER;
            job = c;
        }
    }
    KeReleaseSpinLock(&Ctrl->DoorLock, irql);
    for (i = 0; i < n; i++) {
        IoAcquireCancelSpinLock(&ci);
        act = RdcuEhciFwdAskCancel(&got[i]->Fwd);
        IoReleaseCancelSpinLock(ci);
        if (act == RDCU_EHCI_FWDC_NOW) {
            /* usbdi.c's cancel routine takes its own lock and completes
               nothing inline, so this is safe under the core's mutex */
            (void)IoCancelIrp(got[i]->Inner);
        }
        DoorDrop(got[i]);
    }
    if (job != NULL) {
        if (!DoorHubJob(job)) {
            DoorDrop(job);          /* the job's */
        }
        DoorDrop(job);              /* this pass's */
        (void)KeSetEvent(&RdcuEhciWorkerEvent, IO_NO_INCREMENT, FALSE);
    }
    DoorLeave(Ctrl);
}

/* IRP_MJ_DEVICE_CONTROL (section 4): the method bits first, then the code

   on its door; the controller's requests counted on its door, a hub's on
   its own and its controller's (section 6.3), the controller found under
   the core's mutex. A composite's FDO answers none. The requestor's mode
   does not enter. IRQL: PASSIVE_LEVEL; no lock held. */
NTSTATUS NTAPI RdcuEhciDoorControl(PDEVICE_OBJECT Dev, PIRP Irp)
{
    PRDCU_EHCI_EXT ext = (PRDCU_EHCI_EXT)Dev->DeviceExtension;
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    ULONG code = stack->Parameters.DeviceIoControl.IoControlCode;
    ULONG inLen = stack->Parameters.DeviceIoControl.InputBufferLength;
    ULONG outLen = stack->Parameters.DeviceIoControl.OutputBufferLength;
    PUCHAR buf = (PUCHAR)Irp->AssociatedIrp.SystemBuffer;
    PRDCU_EHCI_EXT ctrl;
    DOOR_FWDREQ fwd;
    RDCU_EHCI_U32 what;
    ULONG_PTR info = 0;
    KIRQL irql;
    NTSTATUS st;

    if (DoorIsPdo(ext)) {
        return DoorComplete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
    if (ext->Kind == RDCU_EHCI_KIND_FDO) {
        what = RdcuEhciDoorRoute(RDCU_EHCI_DOOR_CTRL, code);
    } else if (DoorIsHubFdo(ext)) {
        what = RdcuEhciDoorRoute(RDCU_EHCI_DOOR_HUB, code);
    } else {
        what = RdcuEhciDoorRoute(RDCU_EHCI_DOOR_COMP, code);
    }
    if (what == RDCU_EHCI_DR_REFUSE) {
        return DoorComplete(Irp, STATUS_INVALID_DEVICE_REQUEST, 0);
    }
    if (buf == NULL) {
        return DoorComplete(Irp, STATUS_BUFFER_TOO_SMALL, 0);
    }

    if (ext->Kind == RDCU_EHCI_KIND_FDO) {
        st = DoorEnter(ext);
        if (!NT_SUCCESS(st)) {
            return DoorComplete(Irp, st, 0);
        }
        if (what == RDCU_EHCI_DR_LOGX) {
            st = DoorCtrlLogx(ext, buf, inLen, outLen, &info);
        } else {
            st = DoorCtrlRequest(ext, what, buf, outLen, &info);
        }
        DoorLeave(ext);
        return DoorComplete(Irp, st, NT_SUCCESS(st) ? info : 0);
    }

    st = DoorEnter(ext);
    if (!NT_SUCCESS(st)) {
        return DoorComplete(Irp, st, 0);
    }
    if (!RdcuEhciCoreEnter()) {
        DoorLeave(ext);
        return DoorComplete(Irp, STATUS_IO_TIMEOUT, 0);
    }
    ctrl = DoorController(ext);
    st = STATUS_DEVICE_NOT_CONNECTED;
    if (ctrl != NULL) {
        KeAcquireSpinLock(&ctrl->DoorLock, &irql);
        st = (NTSTATUS)RdcuEhciGateEnter(&ctrl->Gate);
        KeReleaseSpinLock(&ctrl->DoorLock, irql);
    }
    RdcuEhciCoreLeave();
    if (!NT_SUCCESS(st)) {
        /* an orphaned root hub or hub, or a controller being removed */
        DoorLeave(ext);
        return DoorComplete(Irp, STATUS_DEVICE_NOT_CONNECTED, 0);
    }
    fwd.Kind = 0;
    st = DoorHubRequest(ext, ctrl, what, buf, inLen, outLen, &info, &fwd);
    if (st == STATUS_PENDING) {
        /* the two counts go to the context when it is linked */
        st = DoorForward(ext, ctrl, Irp, &fwd);
        if (st == STATUS_PENDING) {
            return STATUS_PENDING;
        }
        info = 0;
    }
    DoorLeave(ctrl);
    DoorLeave(ext);

    /* BUFFER_TOO_SMALL with no bytes; a two-call name's first answer is a
       success with its header */
    return DoorComplete(Irp, st, NT_SUCCESS(st) ? info : 0);
}
