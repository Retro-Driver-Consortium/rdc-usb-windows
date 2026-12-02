/*
 * rdcu_ehci_tree.c - rdcuehci.sys's device layer, its tree (design record
 * 0016, section 2; roadmap task 24.5, question 168): what Windows sees
 * behind each root hub, as Windows' own stack and rdcuxhci.sys lay it out:
 *
 *   the root hub (rdcu_ehci_pnp.c)
 *     a hub the core serves           USB\RDCUEHCI_HUB, this driver again
 *       a device                      Windows' hub ids, Windows' class driver
 *     a composite device              USB\RDCUEHCI_COMPOSITE, this driver again
 *       its functions                 Windows' hub ids with &MI_nn
 *
 * The devices and functions are usbdi.c's (WINUSB 1.4's URB layer, arrived):
 * it decides which go to Windows and serves their requests; this file makes
 * a PDO for each, places it under its parent, and lists it in the parent's
 * relations while its device holds the same attach. The hubs are the
 * core's (src/common/usbhub.c) and the composites usbdi.c's split
 * (XhciFuncSplit): each is a devnode here with no function of usbdi.c's.
 *
 * Every devnode is made, placed and dropped by the worker
 * (RdcuEhciTreeService), and every list is read and changed under the
 * core's mutex. A parent's FDO answers its BusRelations from the list. A
 * devnode leaves the relations when its device goes; the PnP manager then
 * removes it and the remove deletes it. One removed while still listed (a
 * disable) is kept, as the WDM bus rule asks; one whose parent's FDO is
 * removed is deleted then, or orphaned to delete itself at its own remove.
 * One whose device goes while PnP has it stopped (98 SE's and ME's
 * disable of the controller, a rebalance) stays listed, dormant, and is
 * given the same device found again at the same place; its START waits
 * for that, up to a bound (issue 0018; record 0016, section 14).
 * Its structure follows WINUSB 1.4's wdmtree.c (a hub node's FDO answering the
 * relations of what is on its ports); no line of it is taken (record 0016,
 * section 3).
 *
 * The devices are the core's presentation upcalls' (rdcuhost.h,
 * RdcuSvcDevPresent and RdcuSvcDevAbsent; rdc-usb-core design record 0056,
 * step 9), each kept here as a row of the host's (RDCU_EHCI_DEV) filled
 * from RdcuDevInfo (P1): an absence calls usbdi.c's detach hook, and each
 * upcall wakes the worker for a pass. The core presents no hub, so a hub
 * has a row, and a devnode, while a device below it is presented (question
 * 1353).
 *
 * Written new for this repository.
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 */

#include "rdcu_ehci_usbdi.h"
#include "rdcu_coexk.h"
#include "xhci_func.h"

/* usbdi.c's detach hook, set by UsbdiInit (rdcu_ehci_usbdi.h). */
void (*UsbDetachHook)(RDCU_EHCI_DEV *Dev);

/* The devnodes of the tree, under the core's mutex. */
static PRDCU_EHCI_EXT Nodes;
static ULONG NodeCount;
static LONG NodeSerial;
/* A known NT version class never changes. Leave it unread until the
   SOFTWARE hive can answer, since it may be absent early in boot. */
enum { PnpVersionUnread, PnpVersionLegacy, PnpVersionFinalRemove };
static volatile LONG PnpVersion;
/* Something changed in the core's devices since the last pass. */
static volatile LONG Kick;

static const WCHAR HubText[] = L"USB 2.0 Hub (RDC)";
static const WCHAR CompositeText[] = L"USB Composite Device (RDC)";

/* ------------------------------------------------------------------ */
/* The devices the core presents (rdc-usb-core record 0056, step 9)     */
/* ------------------------------------------------------------------ */

/* rdcu_ehci.h: the table of devices, under the core's mutex. A row is
   Live from the presentation of its device (RdcuSvcDevPresent), or of the
   first device below its hub, to the absence of its device, or of the last
   device below its hub; Gen tells it from the row's next device. */
RDCU_EHCI_DEV RdcuEhciDevs[RDCU_EHCI_DEV_MAX];
/* The attach count every row's Gen is taken from: never 0, never the same
   twice in the run. */
static ULONG DevGen;

/* The contract's values this file reads are rdcu_ehci_pure.h's. */
OS_ASSERT(EhciSpeedSeamLowIsContract, RDCU_SPEED_LOW == 0 && RDCU_SPEED_HIGH == 2 && RDCU_SPEED_SUPER == 3);

/* A hub descriptor's room (USB 2.0, section 11.23.2.1: 7 bytes and two
   bitmaps of up to 32 bytes each). */
#define TREE_HUBDESC_BYTES  71

/* One control transfer of the core's own form on Dev's default pipe,
   its data copied into Buf (rdcuhost.h, RdcuDevControl and
   RdcuDevControlData); the bytes that came, 0 on any failure. IRQL:
   PASSIVE_LEVEL (the controller's work sequence); the core's mutex held. */
static ULONG ControlIn(RDCU_DEV *Dev, UCHAR Type, UCHAR Req, USHORT Value, USHORT Index, UCHAR *Buf, ULONG Len)
{
    RDCU_U8 setup[8];
    RDCU_U32 got = 0;

    setup[0] = Type;
    setup[1] = Req;
    setup[2] = (RDCU_U8)Value;
    setup[3] = (RDCU_U8)(Value >> 8);
    setup[4] = (RDCU_U8)Index;
    setup[5] = (RDCU_U8)(Index >> 8);
    setup[6] = (RDCU_U8)Len;
    setup[7] = (RDCU_U8)(Len >> 8);
    if (RdcuDevControl(Dev, setup, Len, RDCU_CTL_POLICY_RECOVER, &got) != RDCU_CTL_DONE || got == 0) {
        return 0;
    }
    return RdcuDevControlData(Dev, Buf, Len);
}

/* The manufacturer's and the product's strings, which the contract does
   not give (RDCU_DEV_INFO holds the serial number's alone), read as the
   interim seam's core read them at the enumeration (usbenum.c,
   ReadStrings): string 0 for the language, then each string the device
   descriptor names, made ASCII as that core made them (question 1355).
   IRQL: PASSIVE_LEVEL, inside RdcuSvcDevPresent; the core's mutex held. */
static void ReadText(RDCU_EHCI_DEV *R)
{
    UCHAR buf[128];
    ULONG got;
    ULONG lang;

    R->Mfg[0] = 0;
    R->Product[0] = 0;
    if (R->DevDesc[14] == 0 && R->DevDesc[15] == 0) {
        return;
    }
    got = ControlIn(R->Handle, 0x80, USB_REQ_GET_DESCRIPTOR, (USHORT)(USB_DT_STRING << 8), 0, buf, 32);
    lang = RdcuEhciLangPick(buf, got, got >= 4);
    if (R->DevDesc[14] != 0) {
        got = ControlIn(R->Handle, 0x80, USB_REQ_GET_DESCRIPTOR, (USHORT)((USB_DT_STRING << 8) | R->DevDesc[14]),
                        (USHORT)lang, buf, sizeof(buf));
        (void)RdcuEhciStringAscii(buf, got, R->Mfg, sizeof(R->Mfg));
    }
    if (R->DevDesc[15] != 0) {
        got = ControlIn(R->Handle, 0x80, USB_REQ_GET_DESCRIPTOR, (USHORT)((USB_DT_STRING << 8) | R->DevDesc[15]),
                        (USHORT)lang, buf, sizeof(buf));
        (void)RdcuEhciStringAscii(buf, got, R->Product, sizeof(R->Product));
    }
}

/* The index of the configuration the core chose, which the contract does
   not give (RDCU_DEV_INFO holds the configuration alone): 0 for a device
   with one, else the first index whose configuration header carries the
   active configuration's value, read from the device (question 1356); 0
   when none does. usbdi.c answers a whole device's GET_DESCRIPTOR of
   configuration 0 from the active one where it is not 0, and the door's
   copy serves that index alone, as on the seam. IRQL: PASSIVE_LEVEL,
   inside RdcuSvcDevPresent; the core's mutex held. */
static void ReadConfigIndex(RDCU_EHCI_DEV *R)
{
    UCHAR buf[9];
    ULONG got;
    UCHAR i;

    R->ConfigIndex = 0;
    if (R->DevDesc[17] <= 1 || R->ConfigLen < 9) {
        return;
    }
    for (i = 0; i < R->DevDesc[17]; i++) {
        got = ControlIn(R->Handle, 0x80, USB_REQ_GET_DESCRIPTOR, (USHORT)((USB_DT_CONFIG << 8) | i), 0, buf,
                        sizeof(buf));
        if (got >= 9 && buf[1] == USB_DT_CONFIG && buf[5] == R->ConfigValue) {
            R->ConfigIndex = i;
            return;
        }
    }
}

/* A free row, NULL when every row is in use. IRQL: PASSIVE_LEVEL; the
   core's mutex held. */
static RDCU_EHCI_DEV *RowFree(void)
{
    ULONG i;

    for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
        if (!RdcuEhciDevs[i].Live) {
            return &RdcuEhciDevs[i];
        }
    }
    return NULL;
}

/* The live row of a handle of the controller Host, a presented device's
   or a hub's as Hub asks; NULL when none. IRQL: PASSIVE_LEVEL; the core's
   mutex held. */
static RDCU_EHCI_DEV *RowOf(struct RdcuHost *Host, RDCU_DEV *Handle, BOOLEAN Hub)
{
    ULONG i;

    for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
        RDCU_EHCI_DEV *r = &RdcuEhciDevs[i];

        if (r->Live && r->Host == Host && r->Handle == Handle && r->IsHub == Hub) {
            return r;
        }
    }
    return NULL;
}

/* A row filled from RdcuDevInfo's answer (P1), under its parent's row:
   what usbdi.c, the tree and the door read of the interim seam's USB_DEV,
   by the same names. Live is left to the caller. IRQL: PASSIVE_LEVEL; the
   core's mutex held. */
static void RowFill(RDCU_EHCI_DEV *R, struct RdcuHost *Host, RDCU_DEV *Handle, const RDCU_DEV_INFO *Info,
                    RDCU_EHCI_DEV *Parent, BOOLEAN Hub)
{
    UCHAR index = R->Index;

    RtlZeroMemory(R, sizeof(*R));
    R->Index = index;
    R->Handle = Handle;
    R->Host = Host;
    R->Parent = Parent;
    R->IsHub = Hub;
    if (++DevGen == 0) {
        DevGen = 1;
    }
    R->Gen = DevGen;
    R->Port = (UCHAR)Info->Port;
    R->RootPort = (Parent != NULL) ? Parent->RootPort : (UCHAR)Info->Port;
    R->Depth = (Parent != NULL) ? (UCHAR)(Parent->Depth + 1) : 0;
    R->Speed = RdcuEhciSpeedSeam(Info->Speed);
    R->MaxXfer = Info->MaxTransfer;
    R->MaxControl = Info->MaxControl;
    R->AltKnown = 0xFFFFFFFFUL;         /* every interface at alternate 0 */
    RtlCopyMemory(R->DevDesc, Info->Device, sizeof(R->DevDesc));
    R->Config = Info->Config;
    R->ConfigLen = (Info->Config != NULL) ? Info->ConfigLength : 0;
    R->ConfigValue = (R->ConfigLen >= 9) ? R->Config[5] : 0;
    (void)RdcuEhciStringAscii(Info->Serial, Info->Serial != NULL ? Info->SerialLength : 0, R->Serial,
                              sizeof(R->Serial));
}

/* The row's configuration refreshed from a new RdcuDevInfo's answer (P1),
   after an RdcuDevSelectConfig of the device whatever its answer (record
   0016, section 15): the core may have freed the buffer the row's Config
   points at, and after a select only the answer of a new RdcuDevInfo is
   valid (rdcuhost.h, RdcuDevSelectConfig). Only on RdcuDevInfo's RDCU_OK;
   on RDCU_E_GONE the device has left and the row is about to be dropped.
   IRQL: PASSIVE_LEVEL (the worker); the core's mutex held. */
void RdcuEhciDevCfgRefresh(RDCU_EHCI_DEV *R)
{
    RDCU_DEV_INFO info;

    if (RdcuDevInfo(R->Handle, &info) == RDCU_OK) {
        R->Config = info.Config;
        R->ConfigLen = (info.Config != NULL) ? info.ConfigLength : 0;
        R->ConfigValue = (R->ConfigLen >= 9) ? R->Config[5] : 0;
    }
}

static void RowDrop(RDCU_EHCI_DEV *R);

/* One device fewer below the hub of row Up (NULL: a root port), its row
   given up with the last. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void HubUnuse(RDCU_EHCI_DEV *Up)
{
    if (Up != NULL && Up->Users != 0 && --Up->Users == 0) {
        RowDrop(Up);
    }
}

/* A row given up: its device absent, or the last device below its hub;
   the hub above it then has one device fewer below it. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
static void RowDrop(RDCU_EHCI_DEV *R)
{
    R->Live = FALSE;
    R->Gone = TRUE;
    if (R->IsHub) {
        UsbLog(LOG_INFO, "device %u: a hub, no device below it presented: its row given up\n", R->Index);
    }
    HubUnuse(R->Parent);
    RdcuEhciTreeKick();
}

/* The row of the hub Handle, one more device below it: found live, or
   made from RdcuDevInfo of its handle, with its own hub above it, its
   hub descriptor read for its port count, and whether the core runs its
   translators apart as the core decides it at the hub's attach (usbhub.c:
   a high-speed hub whose device protocol is 2, RdcUsbHubMultiTt 1).
   NULL at a root port, and when no row is free or the hub is gone. The
   core presents no hub (rdc-usb-core src/common/rdcudev.c, UsbDlArrival:
   "a hub is the core's own"), so a hub's row lives while a device below
   it is presented (question 1353). IRQL: PASSIVE_LEVEL, inside
   RdcuSvcDevPresent; the core's mutex held. */
static RDCU_EHCI_DEV *HubRow(struct RdcuHost *Host, RDCU_DEV *Handle, BOOLEAN *Failed)
{
    RDCU_DEV_INFO info;
    RDCU_EHCI_DEV *r;
    RDCU_EHCI_DEV *up;
    UCHAR desc[TREE_HUBDESC_BYTES];
    ULONG got;

    if (Handle == NULL) {
        return NULL;
    }
    r = RowOf(Host, Handle, TRUE);
    if (r != NULL) {
        r->Users++;
        return r;
    }
    if (RdcuDevInfo(Handle, &info) != RDCU_OK) {
        *Failed = TRUE;
        return NULL;
    }
    up = HubRow(Host, info.Parent, Failed);
    if (*Failed) {
        return NULL;
    }
    r = RowFree();
    if (r == NULL) {
        HubUnuse(up);
        *Failed = TRUE;
        return NULL;
    }
    RowFill(r, Host, Handle, &info, up, TRUE);
    got = ControlIn(Handle, 0xA0, USB_REQ_GET_DESCRIPTOR, 0x2900, 0, desc, sizeof(desc));
    r->HubPorts = (got >= 3) ? desc[2] : 0;
    r->HubMtt = (UCHAR)(r->Speed == USB_SPEED_HIGH && r->DevDesc[6] == 2 &&
                        Host->Settings[RDCU_SET_HUB_MULTI_TT].Value == 1);
    r->Users = 1;
    r->Live = TRUE;
    UsbLog(LOG_INFO, "device %u: a hub of %u ports, above a device presented\n", r->Index, r->HubPorts);
    return r;
}

/* A device is ready for its driver (rdcuhost.h, the presentation upcalls):
   its row made, under its hub's, its strings read, and the worker woken
   for a pass that plans its functions (usbdi.c, UsbdiService) and makes
   their devnodes. IRQL: PASSIVE_LEVEL (work context: inside RdcuCtlWork,
   RdcuCtlStart or RdcuCtlResume, each called with the core's mutex held);
   no lock of the contract held. */
RDCU_STATUS RdcuSvcDevPresent(RDCU_HOST *Host, RDCU_DEV *Dev)
{
    RDCU_DEV_INFO info;
    RDCU_EHCI_DEV *r;
    RDCU_EHCI_DEV *up;
    BOOLEAN failed = FALSE;

    if (RdcuDevInfo(Dev, &info) != RDCU_OK) {
        return RDCU_E_GONE;
    }
    up = HubRow(Host, info.Parent, &failed);
    if (failed) {
        UsbLog(LOG_ERR, "a device on port %u: its hub has no row (%u rows)\n", info.Port, (ULONG)RDCU_EHCI_DEV_MAX);
        return RDCU_E_NOMEM;
    }
    r = RowFree();
    if (r == NULL) {
        HubUnuse(up);
        UsbLog(LOG_ERR, "a device on port %u: no row free (%u rows)\n", info.Port, (ULONG)RDCU_EHCI_DEV_MAX);
        return RDCU_E_NOMEM;
    }
    RowFill(r, Host, Dev, &info, up, FALSE);
    ReadText(r);
    ReadConfigIndex(r);
    r->Live = TRUE;
    UsbLog(LOG_INFO, "device %u (%04x:%04x) presented, port %u, depth %u\n", r->Index,
           (ULONG)r->DevDesc[8] | ((ULONG)r->DevDesc[9] << 8), (ULONG)r->DevDesc[10] | ((ULONG)r->DevDesc[11] << 8),
           r->Port, r->Depth);
    RdcuEhciTreeKick();
    return RDCU_OK;
}

/* The device left or is dropped: its requests end and its pipes are left
   to the core, which closes them after this upcall (usbdi.c's Detach;
   rdc-usb-core question 1163), then its row given up. Nothing is left to
   wait for. IRQL: PASSIVE_LEVEL (work context, the stop's among it); the
   core's mutex held. */
RDCU_U32 RdcuSvcDevAbsent(RDCU_HOST *Host, RDCU_DEV *Dev)
{
    RDCU_EHCI_DEV *r = RowOf(Host, Dev, FALSE);

    if (r == NULL) {
        return 0;
    }
    /* not live from here, so that usbdi.c's detach leaves the pipes to
       the core */
    r->Live = FALSE;
    if (UsbDetachHook != NULL) {
        UsbDetachHook(r);
    }
    RowDrop(r);
    return 0;
}

/* No ticket is ever given (RdcuSvcDevAbsent answers 0). IRQL: any. */
RDCU_BOOL RdcuSvcDevAbsentDone(RDCU_HOST *Host, RDCU_U32 Ticket)
{
    (void)Host;
    (void)Ticket;
    return RDCU_TRUE;
}

/* EHCI does not use xHCI resume keep. IRQL: PASSIVE_LEVEL on serialized
   work, no spin or contract lock held or taken. */
RDCU_U32 RdcuSvcDevClientState(RDCU_HOST *Host, RDCU_DEV *Dev)
{
    (void)Host;
    (void)Dev;
    return 0;
}

/* This host has no Bulk-Only keep observer. Conservatively refuse its
   optional idle observation. IRQL: <= DISPATCH_LEVEL; controller lock
   held; takes no lock, never waits or invokes the core. */
RDCU_BOOL RdcuSvcDevRequestsIdle(RDCU_HOST *Host, RDCU_DEV *Dev)
{
    (void)Host;
    (void)Dev;
    return RDCU_FALSE;
}

/* Only native NT 5+ PnP sends a final REMOVE after omitting a PDO
   that was removed while still listed. Retry a missing version when
   another REMOVE arrives. IRQL: PASSIVE_LEVEL; no lock held. */
static BOOLEAN ReadPnpHasFinalRemove(void)
{
    ULONG major;
    LONG version;

    if (!RdcuPlatIsNt()) {
        return FALSE;
    }
    if (PnpVersion == PnpVersionUnread) {
        if (RdcuCoexNtMajor(&major)) {
            version = major >= 5 ? PnpVersionFinalRemove : PnpVersionLegacy;
            if (InterlockedCompareExchange((LONG *)&PnpVersion, version, PnpVersionUnread) == PnpVersionUnread) {
                UsbLog(LOG_INFO, "tree PDO PnP: NT major %lu, final REMOVE %d\n",
                       major, version == PnpVersionFinalRemove);
            }
        } else {
            UsbLog(LOG_INFO, "tree PDO PnP: NT version unavailable, deferring deletion\n");
        }
    }
    return (BOOLEAN)(PnpVersion == PnpVersionFinalRemove);
}

/* DriverEntry, before any controller starts. IRQL: PASSIVE_LEVEL; no lock
   held. */
void RdcuEhciTreeInit(void)
{
    ULONG i;

    for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
        RdcuEhciDevs[i].Index = (UCHAR)i;
    }
    UsbdiInit();
}

/* A pass is due: the worker is woken. IRQL: <= DISPATCH_LEVEL; any lock
   may be held. */
void RdcuEhciTreeKick(void)
{
    InterlockedExchange((PLONG)&Kick, 1);
    KeSetEvent(&RdcuEhciWorkerEvent, 0, FALSE);
}

/* ------------------------------------------------------------------ */
/* Helpers                                                              */
/* ------------------------------------------------------------------ */

/* IRQL: <= DISPATCH_LEVEL; no lock held. */
static NTSTATUS Complete(PIRP Irp, NTSTATUS Status, ULONG_PTR Information)
{
    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return Status;
}

/* An ASCII multi-string of Bytes bytes (every NUL counted) in paged pool
   as the PnP manager frees it; NULL when out of memory. IRQL:
   PASSIVE_LEVEL; no lock held. */
static PWCHAR Widen(const char *S, ULONG Bytes)
{
    PWCHAR out = (PWCHAR)ExAllocatePoolWithTag(PagedPool, Bytes * sizeof(WCHAR), RDCU_EHCI_TAG);
    ULONG i;

    if (out != NULL) {
        for (i = 0; i < Bytes; i++) {
            out[i] = (WCHAR)(UCHAR)S[i];
        }
    }
    return out;
}

/* A copy of a wide string in paged pool; NULL when out of memory. IRQL:
   PASSIVE_LEVEL; no lock held. */
static PWCHAR CopyText(const WCHAR *S)
{
    ULONG n = 0;
    PWCHAR out;

    while (S[n] != 0) {
        n++;
    }
    out = (PWCHAR)ExAllocatePoolWithTag(PagedPool, (n + 1) * sizeof(WCHAR), RDCU_EHCI_TAG);
    if (out != NULL) {
        RtlCopyMemory(out, S, (n + 1) * sizeof(WCHAR));
    }
    return out;
}

/* Whether S is a serial number an instance id may carry, as usbdi.c's
   SerialOk reads it. IRQL: any; no lock held. */
static BOOLEAN SerialOk(const char *S)
{
    ULONG n = 0;

    for (; *S != 0; S++, n++) {
        if (*S <= ' ' || *S > '~' || *S == ',' || *S == '\\' || *S == '&') {
            return FALSE;
        }
    }
    return (BOOLEAN)(n > 0);
}

/* The device in row Index while it holds attach Gen; NULL once it has
   gone. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static RDCU_EHCI_DEV *DeviceAt(UCHAR Index, ULONG Gen)
{
    RDCU_EHCI_DEV *d;

    if (Index >= RDCU_EHCI_DEV_MAX) {
        return NULL;
    }
    d = &RdcuEhciDevs[Index];
    if (!d->Live || d->Gen != Gen) {
        return NULL;
    }
    return d;
}

/* The devnode of a kind for a device's attach; NULL when none. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
static PRDCU_EHCI_EXT NodeOf(ULONG Kind, UCHAR Index, ULONG Gen)
{
    PRDCU_EHCI_EXT n;

    for (n = Nodes; n != NULL; n = n->NextNode) {
        if (n->Kind == Kind && n->DevIndex == Index && n->Gen == Gen) {
            return n;
        }
    }
    return NULL;
}

/* A new PDO of a kind, named "\Device\RDCUEHDn" since PDOs are named on NT
   and FILE_AUTOGENERATED_DEVICE_NAME is no Windows 98 promise (as the root
   hub's, rdcu_ehci_pnp.c), linked into the tree unplaced. NULL when it
   could not be made. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static PRDCU_EHCI_EXT NodeCreate(ULONG Kind, RDCU_EHCI_DEV *Dev, ULONG Gen)
{
    static const WCHAR prefix[] = L"\\Device\\RDCUEHD";
    WCHAR buf[40];
    WCHAR digits[12];
    UNICODE_STRING name;
    PDEVICE_OBJECT pdo;
    PRDCU_EHCI_EXT ext;
    ULONG serial = (ULONG)InterlockedIncrement(&NodeSerial);
    ULONG number = serial;
    ULONG n = 0;
    ULONG d = 0;
    NTSTATUS st;

    while (prefix[n] != 0) {
        buf[n] = prefix[n];
        n++;
    }
    do {
        digits[d++] = (WCHAR)(L'0' + serial % 10UL);
        serial /= 10UL;
    } while (serial != 0 && d < 11);
    while (d > 0) {
        buf[n++] = digits[--d];
    }
    buf[n] = 0;
    RtlInitUnicodeString(&name, buf);
    st = IoCreateDevice(RdcuEhciDriver, sizeof(RDCU_EHCI_EXT), &name,
                        Kind == RDCU_EHCI_KIND_DEV_PDO ? FILE_DEVICE_UNKNOWN : FILE_DEVICE_BUS_EXTENDER,
                        0, FALSE, &pdo);
    if (!NT_SUCCESS(st)) {
        UsbLog(LOG_ERR, "device %u: its devnode could not be made (%x)\n", Dev->Index, st);
        return NULL;
    }
    ext = (PRDCU_EHCI_EXT)pdo->DeviceExtension;
    RtlZeroMemory(ext, sizeof(*ext));
    ext->Kind = Kind;
    ext->Self = pdo;
    /* its serial, for a hub's \DosDevices\RDCUEHUB<n> (design record
       0020, section 3.2) */
    ext->Number = number;
    ext->Present = TRUE;
    ext->DevIndex = Dev->Index;
    ext->Gen = Gen;
    ext->Port = Dev->Port;
    RtlCopyMemory(ext->DevDesc, Dev->DevDesc, sizeof(ext->DevDesc));
    RtlCopyMemory(ext->Serial, Dev->Serial, sizeof(ext->Serial));
    ext->Serial[sizeof(ext->Serial) - 1] = 0;
    RdcuEhciPlaceOf(Dev, &ext->Place);
    ext->NextNode = Nodes;
    Nodes = ext;
    NodeCount++;
    pdo->Flags |= DO_POWER_PAGABLE;
    pdo->Flags &= ~DO_DEVICE_INITIALIZING;
    return ext;
}

/* Claim deletion before touching the tree or the function. PnP's object
   reference keeps Deleted readable after IoDeleteDevice. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
static void NodeDelete(PRDCU_EHCI_EXT Ext)
{
    PRDCU_EHCI_EXT *pp;

    if (Ext->Deleted) {
        return;
    }
    Ext->Deleted = TRUE;
    for (pp = &Nodes; *pp != NULL; pp = &(*pp)->NextNode) {
        if (*pp == Ext) {
            *pp = Ext->NextNode;
            NodeCount--;
            break;
        }
    }
    if (Ext->Func != NULL) {
        UsbdiFreeFunc(Ext->Func);   /* runs at once: the mutex is this thread's */
        Ext->Func = NULL;
    }
    /* the device interface's link string (design record 0020, section
       7.1), turned off at its stop or removal */
    RdcuEhciDoorDevStop(Ext, TRUE);
    IoDeleteDevice(Ext->Self);
    /* The old instance held up planning for its replacement. */
    RdcuEhciTreeKick();
}

static RDCU_EHCI_DEV *NodeDevice(PRDCU_EHCI_EXT Ext);

/* IRQL: PASSIVE_LEVEL; the core's mutex held. */
RDCU_EHCI_DEV *RdcuEhciTreeNodeDev(PRDCU_EHCI_EXT Ext)
{
    return NodeDevice(Ext);
}

/* IRQL: PASSIVE_LEVEL; the core's mutex held. */
struct _UD_FUNC *RdcuEhciTreeLiveFunc(RDCU_EHCI_DEV *Dev, PDEVICE_OBJECT *Pdo)
{
    PRDCU_EHCI_EXT n;

    for (n = Nodes; n != NULL; n = n->NextNode) {
        if (n->Kind == RDCU_EHCI_KIND_DEV_PDO && n->DevIndex == Dev->Index && n->Gen == Dev->Gen &&
            n->Func != NULL && UsbdiWanted(n->Func) && NodeDevice(n) == Dev) {
            *Pdo = n->Self;
            return n->Func;
        }
    }
    return NULL;
}

/* IRQL: PASSIVE_LEVEL; the core's mutex held. */
PRDCU_EHCI_EXT RdcuEhciTreeConnNode(RDCU_EHCI_DEV *Dev)
{
    PRDCU_EHCI_EXT n;

    for (n = Nodes; n != NULL; n = n->NextNode) {
        if (n->DevIndex != Dev->Index || n->Gen != Dev->Gen) {
            continue;
        }
        if (n->Kind == RDCU_EHCI_KIND_HUB_PDO || n->Kind == RDCU_EHCI_KIND_COMP_PDO ||
            (n->Kind == RDCU_EHCI_KIND_DEV_PDO && n->Whole)) {
            return n;
        }
    }
    return NULL;
}

/* The PDO a device's devnode goes under (record 0016, section 2; held by
   test_ehci through RdcuEhciParentKind): a function's composite, else the
   devnode of its parent hub, else the root hub of its controller's FDO,
   found by the controller's host state, whatever its type (design record
   0052, section 5.8).
   NULL when that parent's devnode does not exist yet. IRQL: PASSIVE_LEVEL;
   the core's mutex held. */
static PDEVICE_OBJECT ParentOf(PRDCU_EHCI_EXT Ext, RDCU_EHCI_DEV *Dev)
{
    PRDCU_EHCI_EXT p;
    PRDCU_EHCI_EXT fdo;

    switch (RdcuEhciParentKind(Ext->Kind == RDCU_EHCI_KIND_DEV_PDO && !Ext->Whole, Dev->Parent != NULL)) {
    case RDCU_EHCI_PARENT_COMPOSITE:
        p = NodeOf(RDCU_EHCI_KIND_COMP_PDO, Ext->DevIndex, Ext->Gen);
        return p != NULL ? p->Self : NULL;
    case RDCU_EHCI_PARENT_HUB:
        p = NodeOf(RDCU_EHCI_KIND_HUB_PDO, Dev->Parent->Index, Dev->Parent->Gen);
        return p != NULL ? p->Self : NULL;
    default:
        fdo = RdcuEhciFdoOf(Dev->Host);
        return fdo != NULL ? fdo->RootHub : NULL;
    }
}

/* The device a devnode stands for, while it holds the same attach; NULL
   once it has gone or, for a device PDO, once usbdi.c's function is dead.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
static RDCU_EHCI_DEV *NodeDevice(PRDCU_EHCI_EXT Ext)
{
    if (Ext->Kind == RDCU_EHCI_KIND_DEV_PDO) {
        ULONG gen;
        BOOLEAN whole;
        RDCU_EHCI_DEV *d;

        if (Ext->Func == NULL || !UsbdiWanted(Ext->Func)) {
            return NULL;
        }
        d = UsbdiFuncDevice(Ext->Func, &gen, &whole);
        return (d != NULL && DeviceAt(d->Index, gen) == d) ? d : NULL;
    }
    return DeviceAt(Ext->DevIndex, Ext->Gen);
}

/* ------------------------------------------------------------------ */
/* Devnodes kept across the controller's stop (issue 0018)              */
/* ------------------------------------------------------------------ */

/* A device devnode whose function usbdi.c gave its device back (Covered,
   Revive) takes that device's attach as its own, and so does its
   composite, which its other functions then find under the same attach.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void PassRekey(void)
{
    PRDCU_EHCI_EXT n;

    for (n = Nodes; n != NULL; n = n->NextNode) {
        ULONG gen;
        BOOLEAN whole;
        RDCU_EHCI_DEV *d;
        PRDCU_EHCI_EXT c;

        if (n->Kind != RDCU_EHCI_KIND_DEV_PDO || n->Func == NULL) {
            continue;
        }
        d = UsbdiFuncDevice(n->Func, &gen, &whole);
        if (d == NULL || (d->Index == n->DevIndex && gen == n->Gen)) {
            continue;
        }
        if (!n->Whole) {
            c = NodeOf(RDCU_EHCI_KIND_COMP_PDO, n->DevIndex, n->Gen);
            if (c != NULL) {
                c->DevIndex = d->Index;
                c->Gen = gen;
                c->Port = d->Port;
            }
        }
        UsbLog(LOG_INFO, "device %u: its stopped devnode given back (was device %u)\n", d->Index, n->DevIndex);
        n->DevIndex = d->Index;
        n->Gen = gen;
        n->Port = d->Port;
    }
}

/* rdcu_ehci_usbdi.h. IRQL: PASSIVE_LEVEL; the core's mutex held. */
void RdcuEhciPlaceOf(RDCU_EHCI_DEV *Dev, RDCU_EHCI_PLACE *Place)
{
    UCHAR rev[RDCU_EHCI_PATH_MAX];
    RDCU_EHCI_DEV *d;
    ULONG n = 0;
    ULONG i;

    RtlZeroMemory(Place, sizeof(*Place));
    Place->Pci = ((ULONG)Dev->Host->Bus << 16) | ((ULONG)Dev->Host->Dev << 8) | Dev->Host->Fn;
    for (d = Dev; d != NULL && n < RDCU_EHCI_PATH_MAX; d = d->Parent) {
        rev[n++] = d->Port;
    }
    if (d != NULL) {
        return;                             /* deeper than USB allows: no place */
    }
    Place->Ports = n;
    for (i = 0; i < n; i++) {
        Place->Path[i] = rev[n - 1 - i];
    }
}

/* A devnode of the tree by its PDO; NULL when none. IRQL: PASSIVE_LEVEL;
   the core's mutex held. */
static PRDCU_EHCI_EXT NodeBySelf(PDEVICE_OBJECT Pdo)
{
    PRDCU_EHCI_EXT n;

    for (n = Nodes; n != NULL && Pdo != NULL; n = n->NextNode) {
        if (n->Self == Pdo) {
            return n;
        }
    }
    return NULL;
}

/* rdcu_ehci_usbdi.h: a function of a composite answers for its
   composite's devnode, whose parent the device decides. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
int RdcuEhciTreeParentCheck(PDEVICE_OBJECT Pdo, RDCU_EHCI_DEV *Dev)
{
    PRDCU_EHCI_EXT n = NodeBySelf(Pdo);
    PDEVICE_OBJECT want;

    if (n != NULL && n->Kind == RDCU_EHCI_KIND_DEV_PDO && !n->Whole) {
        n = NodeOf(RDCU_EHCI_KIND_COMP_PDO, n->DevIndex, n->Gen);
    }
    if (n == NULL || n->Parent == NULL) {
        return RDCU_EHCI_PARENT_OTHER;
    }
    want = ParentOf(n, Dev);
    if (want == NULL) {
        return RDCU_EHCI_PARENT_WAIT;
    }
    return want == n->Parent ? RDCU_EHCI_PARENT_OK : RDCU_EHCI_PARENT_OTHER;
}

/* Whether S is a serial number an instance id may carry, both alike
   without case (usbdi.c's SameInstance). IRQL: any; no lock held. */
static BOOLEAN SameSerial(const char *A, const char *B)
{
    ULONG i;

    for (i = 0; i < 32; i++) {
        UCHAR a = (UCHAR)A[i], b = (UCHAR)B[i];

        if (a >= 'a' && a <= 'z') a -= 'a' - 'A';
        if (b >= 'a' && b <= 'z') b -= 'a' - 'A';
        if (a != b) {
            return FALSE;
        }
        if (a == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

/* A hub the core serves while another hub devnode with its instance id is
   still in the tree (RdcuEhciHubSameInstance): no devnode is made for it
   until that one's remove deletes it, as usbdi.c's barrier has every
   device wait; a dormant one is retired now, its device not this. TRUE
   while one stands. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static BOOLEAN HubBlocked(RDCU_EHCI_DEV *Dev)
{
    RDCU_EHCI_PLACE p, pa, pb;
    PRDCU_EHCI_EXT n;
    BOOLEAN blocked = FALSE;

    RdcuEhciPlaceOf(Dev, &p);
    for (n = Nodes; n != NULL; n = n->NextNode) {
        BOOLEAN sameParent, samePort;

        if (n->Kind != RDCU_EHCI_KIND_HUB_PDO || (n->DevIndex == Dev->Index && n->Gen == Dev->Gen)) {
            continue;
        }
        pa = n->Place;
        pb = p;
        samePort = (BOOLEAN)(pa.Ports != 0 && pb.Ports != 0 && pa.Path[pa.Ports - 1] == pb.Path[pb.Ports - 1]);
        if (pa.Ports > 1 && pb.Ports > 1) {
            pa.Ports--;
            pb.Ports--;
            sameParent = (BOOLEAN)RdcuEhciSamePlace(&pa, &pb);
        } else {
            sameParent = (BOOLEAN)(pa.Ports == 1 && pb.Ports == 1 && pa.Pci == pb.Pci);
        }
        if (!RdcuEhciHubSameInstance(SerialOk(n->Serial), SerialOk(Dev->Serial), SameSerial(n->Serial, Dev->Serial),
                                     sameParent, samePort)) {
            continue;
        }
        if (n->Dormant && !(RdcuEhciSamePlace(&n->Place, &p) && SameSerial(n->Serial, Dev->Serial) &&
                            RtlCompareMemory(n->DevDesc, Dev->DevDesc, 18) == 18)) {
            /* not the hub it kept: retired; the same hub waits for its
               parent devnode to be given back (HubRevive) */
            n->Dormant = FALSE;
            n->Retired = TRUE;
            UsbLog(LOG_INFO, "device %u: another hub where a dormant hub devnode stood; it goes\n", Dev->Index);
        }
        blocked = TRUE;
    }
    return blocked;
}

/* A hub the core serves with no devnode of its attach: a dormant hub
   devnode at the same place (its controller's PCI location and port path),
   under the parent devnode the hub goes under, with the same device
   descriptor and serial number, given it. TRUE when one was. IRQL:
   PASSIVE_LEVEL; the core's mutex held. */
static BOOLEAN HubRevive(RDCU_EHCI_DEV *Dev)
{
    RDCU_EHCI_PLACE p;
    PRDCU_EHCI_EXT n;

    RdcuEhciPlaceOf(Dev, &p);
    for (n = Nodes; n != NULL; n = n->NextNode) {
        RDCU_EHCI_DEVID kept, found;

        if (n->Kind != RDCU_EHCI_KIND_HUB_PDO || !n->Dormant || !RdcuEhciSamePlace(&n->Place, &p) ||
            n->Parent == NULL || ParentOf(n, Dev) != n->Parent) {
            continue;
        }
        kept.DevDesc = n->DevDesc;
        kept.Config = NULL;
        kept.ConfigLen = 0;
        kept.ConfigValue = 0;
        kept.Speed = 0;
        kept.Product = NULL;
        kept.Serial = n->Serial;
        kept.Mfg = NULL;
        found = kept;
        found.DevDesc = Dev->DevDesc;
        found.Serial = Dev->Serial;
        if (!RdcuEhciSameDevice(&kept, &found)) {
            continue;
        }
        n->DevIndex = Dev->Index;
        n->Gen = Dev->Gen;
        n->Dormant = FALSE;
        UsbLog(LOG_INFO, "device %u: a hub, its stopped devnode given back\n", Dev->Index);
        return TRUE;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* The worker's pass                                                    */
/* ------------------------------------------------------------------ */

/* The parents whose relations changed in one pass: room for every parent
   there can be (a root hub per controller, a hub's and a composite's
   devnode per device), so the set does not fill; should it, the pass
   invalidates every parent it knows instead (DirtyOverflow). Static, not
   on the worker's stack: only the pass uses it, under the core's mutex. */
#define TREE_DIRTY_MAX  (2 * RDCU_EHCI_DEV_MAX + RDCU_EHCI_OWNED_MAX)

static void *DirtySet[TREE_DIRTY_MAX];
static ULONG DirtyCount;
static BOOLEAN DirtyOverflow;

/* A parent whose relations changed, remembered once (RdcuEhciDirtyAdd).
   IRQL: any; the core's mutex held. */
static void Dirty(PDEVICE_OBJECT Parent)
{
    if (!RdcuEhciDirtyAdd(DirtySet, &DirtyCount, TREE_DIRTY_MAX, Parent)) {
        DirtyOverflow = TRUE;
    }
}

/* A changed parent's relations invalidated. A parent PnP has not been given
   yet (a hub's or a composite's devnode not yet reported) is no devnode of
   the system's, and its relations are read when it is; it is left. Every
   parent is one of this driver's PDOs: the root hub's or a tree devnode's,
   whose Reported is the extension's. IRQL: PASSIVE_LEVEL; the core's mutex
   held. */
static void PassInvalidate(void *Ctx, void *Parent)
{
    PDEVICE_OBJECT pdo = (PDEVICE_OBJECT)Parent;

    (void)Ctx;
    if (((PRDCU_EHCI_EXT)pdo->DeviceExtension)->Reported) {
        IoInvalidateDeviceRelations(pdo, BusRelations);
    }
}

/* A set that filled lost a parent: every parent of every devnode
   invalidated, while each devnode still names its parent (a repeat is
   harmless: the relations are read again). IRQL: PASSIVE_LEVEL; the core's
   mutex held. */
static void PassInvalidateAll(void *Ctx)
{
    PRDCU_EHCI_EXT n;

    for (n = Nodes; n != NULL; n = n->NextNode) {
        if (n->Parent != NULL) {
            PassInvalidate(Ctx, n->Parent);
        }
    }
}

/* Reap never-reported PDOs and PDOs released by the later relations answer.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
static void PassDeleteDue(void *Ctx)
{
    PRDCU_EHCI_EXT n = Nodes;

    (void)Ctx;
    while (n != NULL) {
        PRDCU_EHCI_EXT next = n->NextNode;

        if (!n->DeferDelete &&
            RdcuEhciNodeDeletable(n->Present, n->Reported, n->Missing, n->RemoveReceived,
                                 n->PnpBusy != 0, n->FinalRemove, RDCU_EHCI_DELETE_PASS)) {
            NodeDelete(n);
        }
        n = next;
    }
}

/* Each worker pass (rdcu_ehci_pnp.c), after usbdi.c's service: the new
   functions usbdi.c planned given PDOs, a hub's devnode made for each hub
   the core serves, every devnode's presence read again, the unplaced
   placed, and the relations of every parent that changed invalidated.
   IRQL: PASSIVE_LEVEL; the core's mutex held. */
void RdcuEhciTreeService(void)
{
    struct _UD_FUNC *f;
    PRDCU_EHCI_EXT n;
    ULONG i;

    InterlockedExchange((PLONG)&Kick, 0);
    DirtyCount = 0;
    DirtyOverflow = FALSE;

    /* the functions usbdi.c planned since the last pass */
    while ((f = UsbdiNewFunc()) != NULL) {
        ULONG gen;
        BOOLEAN whole;
        RDCU_EHCI_DEV *d = UsbdiFuncDevice(f, &gen, &whole);

        if (d == NULL) {
            UsbdiFreeFunc(f);
            continue;
        }
        if (!whole && NodeOf(RDCU_EHCI_KIND_COMP_PDO, d->Index, gen) == NULL) {
            if (NodeCreate(RDCU_EHCI_KIND_COMP_PDO, d, gen) == NULL) {
                UsbdiFreeFunc(f);
                continue;
            }
            UsbLog(LOG_INFO, "device %u: a composite device, its functions under it\n", d->Index);
        }
        n = NodeCreate(RDCU_EHCI_KIND_DEV_PDO, d, gen);
        if (n == NULL) {
            UsbdiFreeFunc(f);
            continue;
        }
        n->Func = f;
        n->Whole = whole;
        UsbdiBind(f, n->Self);
    }

    /* the devnodes usbdi.c's service gave their devices back */
    PassRekey();

    /* a devnode for each hub with a row, which a hub has while a device
       below it is presented (question 1353): a dormant one given back,
       else a new one */
    for (i = 0; i < RDCU_EHCI_DEV_MAX; i++) {
        RDCU_EHCI_DEV *d = &RdcuEhciDevs[i];

        if (d->Live && d->IsHub &&
            NodeOf(RDCU_EHCI_KIND_HUB_PDO, d->Index, d->Gen) == NULL && !HubRevive(d) && !HubBlocked(d) &&
            NodeCreate(RDCU_EHCI_KIND_HUB_PDO, d, d->Gen) != NULL) {
            UsbLog(LOG_INFO, "device %u: a hub of %u ports, as a devnode\n", d->Index, d->HubPorts);
        }
    }

    /* presence: devices and hubs first, then the composites by their
       functions; a dormant devnode stays listed */
    for (n = Nodes; n != NULL; n = n->NextNode) {
        BOOLEAN present;

        if (n->Kind == RDCU_EHCI_KIND_COMP_PDO) {
            continue;
        }
        present = (BOOLEAN)(n->Present && NodeDevice(n) != NULL);
        if (n->Present && !present) {
            if (n->Kind == RDCU_EHCI_KIND_DEV_PDO && UsbdiDormant(n->Func)) {
                continue;
            }
            if (n->Kind == RDCU_EHCI_KIND_HUB_PDO &&
                RdcuEhciHubKeep(n->Dormant, n->Retired, n->Reported, n->PnpStopped, n->RemoveReceived)) {
                if (!n->Dormant) {
                    n->Dormant = TRUE;
                    UsbLog(LOG_INFO, "device %u: a hub, left while stopped: its devnode kept dormant\n",
                           n->DevIndex);
                }
                continue;
            }
            n->Present = FALSE;
            Dirty(n->Parent);
        }
    }
    for (n = Nodes; n != NULL; n = n->NextNode) {
        PRDCU_EHCI_EXT c;
        BOOLEAN present = FALSE;

        if (n->Kind != RDCU_EHCI_KIND_COMP_PDO || !n->Present) {
            continue;
        }
        for (c = Nodes; c != NULL && !present; c = c->NextNode) {
            present = (BOOLEAN)(c->Kind == RDCU_EHCI_KIND_DEV_PDO && c->Present && !c->Whole &&
                                c->DevIndex == n->DevIndex && c->Gen == n->Gen);
        }
        if (!present) {
            n->Present = FALSE;
            Dirty(n->Parent);
        }
    }

    /* placement: hubs before what is behind them, composites before their
       functions; a devnode whose parent's devnode is not there yet waits */
    for (i = 0; i < 3; i++) {
        for (n = Nodes; n != NULL; n = n->NextNode) {
            RDCU_EHCI_DEV *d;

            if (n->Parent != NULL || !n->Present) {
                continue;
            }
            d = DeviceAt(n->DevIndex, n->Gen);
            if (d == NULL) {
                continue;
            }
            n->Parent = ParentOf(n, d);
            Dirty(n->Parent);
        }
    }

    /* the parents invalidated first, every one still alive, and only then
       the devnodes due deleted, a parent among them (RdcuEhciPassEnd) */
    if (DirtyOverflow) {
        UsbLog(LOG_INFO, "tree: more changed parents than the set holds; every parent invalidated\n");
    }
    RdcuEhciPassEnd(DirtySet, DirtyCount, DirtyOverflow, PassInvalidateAll, PassInvalidate,
                    PassDeleteDue, NULL);
}

/* ------------------------------------------------------------------ */
/* A parent's relations                                                 */
/* ------------------------------------------------------------------ */

/* BusRelations of the root hub, a hub or a composite, answered by its FDO
   (rdcu_ehci_pnp.c): whatever a filter above put there, then each devnode
   listed under ParentPdo, every one referenced. A successful answer
   records omissions and releases older deletion deferrals. This driver's PDO
   below the caller preserves the answer. IRQL: PASSIVE_LEVEL; no lock
   held (the core's mutex is taken). */
NTSTATUS RdcuEhciTreeRelations(PDEVICE_OBJECT ParentPdo, PIRP Irp)
{
    PDEVICE_RELATIONS old = (PDEVICE_RELATIONS)Irp->IoStatus.Information;
    PDEVICE_RELATIONS rel;
    PRDCU_EHCI_EXT n;
    ULONG count = 0;
    ULONG have = (old != NULL) ? old->Count : 0;
    ULONG i;
    BOOLEAN ask = FALSE;

    if (!RdcuEhciCoreEnter()) {
        return STATUS_IO_TIMEOUT;
    }
    for (n = Nodes; n != NULL; n = n->NextNode) {
        if (n->Parent == ParentPdo && n->Present) {
            count++;
        }
    }
    rel = (PDEVICE_RELATIONS)ExAllocatePoolWithTag(PagedPool,
            sizeof(DEVICE_RELATIONS) + (have + count) * sizeof(PDEVICE_OBJECT), RDCU_EHCI_TAG);
    if (rel == NULL) {
        RdcuEhciCoreLeave();
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    for (i = 0; i < have; i++) {
        rel->Objects[i] = old->Objects[i];
    }
    for (n = Nodes; n != NULL; n = n->NextNode) {
        if (n->Parent != ParentPdo && n->Parent != NULL) {
            continue;
        }
        if (n->DeferDelete && n->PnpBusy == 0) {
            n->DeferDelete = FALSE;
            RdcuEhciTreeKick();
        }
        if (n->Parent != ParentPdo) {
            continue;
        }
        if (n->Present) {
            rel->Objects[i++] = n->Self;
            ObReferenceObject(n->Self);
            n->Reported = TRUE;
        } else if (n->Reported && !n->Missing) {
            ULONG j;

            /* A filter's incoming reference can still carry this PDO. */
            for (j = 0; j < have && rel->Objects[j] != n->Self; j++) {
            }
            if (j == have) {
                n->Missing = TRUE;
                if (!n->FinalRemove && n->RemoveReceived) {
                    n->DeferDelete = TRUE;
                    ask = TRUE;
                }
            }
        }
    }
    rel->Count = i;
    if (ask) {
        PassInvalidate(NULL, ParentPdo);
    }
    RdcuEhciCoreLeave();
    if (old != NULL) {
        ExFreePool(old);
    }
    Irp->IoStatus.Information = (ULONG_PTR)rel;
    Irp->IoStatus.Status = STATUS_SUCCESS;
    return STATUS_SUCCESS;
}

/* Parent removal is an implicit omission. PnP still owns reported
   orphans that have yet to receive REMOVE. IRQL: PASSIVE_LEVEL; no lock
   held (the core's mutex is taken). */
void RdcuEhciTreeDropChildren(PDEVICE_OBJECT ParentPdo)
{
    PRDCU_EHCI_EXT n;

    RdcuEhciCoreEnterRundown();
    n = Nodes;
    while (n != NULL) {
        PRDCU_EHCI_EXT next = n->NextNode;

        if (n->Parent == ParentPdo) {
            n->Parent = NULL;
            n->Present = FALSE;
            n->Missing = TRUE;
            if (RdcuEhciNodeDeletable(FALSE, n->Reported, TRUE, n->RemoveReceived,
                                     FALSE, FALSE, RDCU_EHCI_DELETE_PARENT)) {
                if (n->PnpBusy == 0) {
                    NodeDelete(n);
                } else {
                    n->DeleteAfterPnp = TRUE;
                }
            }
        }
        n = next;
    }
    RdcuEhciCoreLeave();
}

/* The devnodes in the tree, for the unload's log. IRQL: PASSIVE_LEVEL; no
   lock held. */
ULONG RdcuEhciTreeCount(void)
{
    return NodeCount;
}

/* ------------------------------------------------------------------ */
/* A hub's or a composite's PDO                                         */
/* ------------------------------------------------------------------ */

/* IRQL: PASSIVE_LEVEL; no lock held. */
static NTSTATUS NodeCapabilities(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PDEVICE_CAPABILITIES caps = stack->Parameters.DeviceCapabilities.Capabilities;
    ULONG i;

    /* Windows 98 SE's hidclass.sys sets neither Version nor Size (as the
       root hub's answer, rdcu_ehci_pnp.c) */
    if (!(caps->Version == 0 && caps->Size == 0) &&
        (caps->Version < 1 || caps->Size < FIELD_OFFSET(DEVICE_CAPABILITIES, D1Latency))) {
        return Complete(Irp, STATUS_UNSUCCESSFUL, 0);
    }
    caps->DeviceD1 = FALSE;
    caps->DeviceD2 = FALSE;
    caps->LockSupported = FALSE;
    caps->EjectSupported = FALSE;
    caps->Removable = TRUE;
    caps->DockDevice = FALSE;
    caps->UniqueID = SerialOk(Ext->Serial);
    caps->SilentInstall = FALSE;
    caps->RawDeviceOK = FALSE;
    caps->SurpriseRemovalOK = TRUE;
    caps->Address = Ext->Port;
    caps->UINumber = Ext->Port;
    caps->DeviceState[PowerSystemWorking] = PowerDeviceD0;
    for (i = PowerSystemSleeping1; i < PowerSystemMaximum; i++) {
        caps->DeviceState[i] = PowerDeviceD3;
    }
    caps->SystemWake = PowerSystemUnspecified;
    caps->DeviceWake = PowerDeviceUnspecified;
    return Complete(Irp, STATUS_SUCCESS, 0);
}

/* The ids of a hub's or a composite's PDO (RdcuEhciNodeId; its instance id
   XhciFuncInstanceId's, the serial number else the port). IRQL:
   PASSIVE_LEVEL; no lock held. */
static NTSTATUS NodeQueryId(PRDCU_EHCI_EXT Ext, PIRP Irp, BUS_QUERY_ID_TYPE Type)
{
    char text[XHCI_INSTANCE_ID_BYTES > 160 ? XHCI_INSTANCE_ID_BYTES : 160];
    ULONG used = 0;
    PWCHAR out;
    int node = (Ext->Kind == RDCU_EHCI_KIND_HUB_PDO) ? RDCU_EHCI_NODE_HUB : RDCU_EHCI_NODE_COMPOSITE;

    switch (Type) {
    case BusQueryDeviceID:
    case BusQueryHardwareIDs:
        if (RdcuEhciNodeId(node, Type == BusQueryDeviceID ? RDCU_EHCI_ID_DEVICE : RDCU_EHCI_ID_HARDWARE,
                           Ext->DevDesc, text, sizeof(text), &used) != RDCU_EHCI_ID_OK) {
            return Complete(Irp, STATUS_UNSUCCESSFUL, 0);
        }
        break;
    case BusQueryInstanceID:
        if (XhciFuncInstanceId(SerialOk(Ext->Serial) ? Ext->Serial : NULL, Ext->Port, XHCI_INSTANCE_NO_MI, 0,
                               text, sizeof(text), &used) != XHCI_FUNC_OK) {
            return Complete(Irp, STATUS_UNSUCCESSFUL, 0);
        }
        break;
    default:
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
    out = Widen(text, used);
    if (out == NULL) {
        return Complete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    return Complete(Irp, STATUS_SUCCESS, (ULONG_PTR)out);
}

/* Whether a devnode is dormant: a device PDO's function, a hub's own
   mark. IRQL: PASSIVE_LEVEL; the core's mutex held. */
static BOOLEAN NodeDormant(PRDCU_EHCI_EXT Ext)
{
    if (Ext->Kind == RDCU_EHCI_KIND_DEV_PDO) {
        return UsbdiDormant(Ext->Func);
    }
    return (BOOLEAN)(Ext->Kind == RDCU_EHCI_KIND_HUB_PDO && Ext->Dormant);
}

/* The START of a dormant devnode waits for its device to be given back,
   the core's mutex let go while it sleeps so that the worker can find the
   device again; at the bound the devnode ends as a departed device's and
   the START is answered as one's (RdcuEhciDormantStart; issue 0018). The
   caller has marked the devnode busy (PnpBusy), so the pass does not
   delete it meanwhile. IRQL: PASSIVE_LEVEL; the core's mutex held, let go
   and taken again. */
static void DormantWait(PRDCU_EHCI_EXT Ext)
{
    ULONG start = OsTimeMs();
    ULONG waited = 0;
    int act;

    for (;;) {
        act = RdcuEhciDormantStart(NodeDormant(Ext), waited, RDCU_EHCI_DORMANT_BOUND_MS);
        if (act != RDCU_EHCI_DSTART_WAIT) {
            break;
        }
        RdcuEhciCoreLeave();
        {
            LARGE_INTEGER t;

            t.QuadPart = -(LONGLONG)RDCU_EHCI_DORMANT_STEP_MS * 10000;
            (void)KeDelayExecutionThread(KernelMode, FALSE, &t);
        }
        RdcuEhciCoreEnterRundown();
        waited = OsTimeMs() - start;
    }
    if (act == RDCU_EHCI_DSTART_EXPIRE) {
        if (Ext->Kind == RDCU_EHCI_KIND_DEV_PDO) {
            UsbdiDormantEnd(Ext->Func);
        } else {
            Ext->Dormant = FALSE;
            Ext->Retired = TRUE;
            UsbLog(LOG_INFO, "device %u: a hub, not found again: its dormant devnode goes\n", Ext->DevIndex);
        }
        RdcuEhciTreeKick();
    } else if (waited != 0) {
        UsbLog(LOG_INFO, "device %u: its START waited %u ms for its device\n", Ext->DevIndex, waited);
    }
}

/* Hub or composite PnP. IRQL: PASSIVE_LEVEL; the caller holds the
   core's mutex and pins the PDO. Releases the mutex before reply. */
static NTSTATUS NodePnp(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    PWCHAR text;

    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
        DormantWait(Ext);
        Ext->PnpStarted = TRUE;
        Ext->PnpStopped = FALSE;
        break;
    case IRP_MN_STOP_DEVICE:
        Ext->PnpStarted = FALSE;
        Ext->PnpStopped = TRUE;
        break;
    case IRP_MN_REMOVE_DEVICE:
        Ext->PnpStarted = FALSE;
        Ext->PnpStopped = FALSE;
        Ext->Dormant = FALSE;
        break;
    }
    RdcuEhciCoreLeave();

    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
        /* a composite's device interface (design record 0020, section
           7.1) */
        RdcuEhciDoorDevStart(Ext);
        return Complete(Irp, STATUS_SUCCESS, 0);

    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
        return Complete(Irp, STATUS_SUCCESS, 0);

    case IRP_MN_SURPRISE_REMOVAL:
    case IRP_MN_STOP_DEVICE:
    case IRP_MN_REMOVE_DEVICE:
        RdcuEhciDoorDevStop(Ext, FALSE);
        return Complete(Irp, STATUS_SUCCESS, 0);

    case IRP_MN_QUERY_ID:
        return NodeQueryId(Ext, Irp, stack->Parameters.QueryId.IdType);

    case IRP_MN_QUERY_DEVICE_TEXT:
        if (stack->Parameters.QueryDeviceText.DeviceTextType == DeviceTextDescription) {
            /* Names approved by the maintainers (roadmap questions 30 and 174). */
            text = CopyText(Ext->Kind == RDCU_EHCI_KIND_HUB_PDO ? HubText : CompositeText);
            if (text == NULL) {
                return Complete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
            }
            return Complete(Irp, STATUS_SUCCESS, (ULONG_PTR)text);
        }
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);

    case IRP_MN_QUERY_CAPABILITIES:
        return NodeCapabilities(Ext, Irp);

    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (stack->Parameters.QueryDeviceRelations.Type == TargetDeviceRelation) {
            PDEVICE_RELATIONS rel = (PDEVICE_RELATIONS)ExAllocatePoolWithTag(PagedPool, sizeof(DEVICE_RELATIONS), RDCU_EHCI_TAG);

            if (rel == NULL) {
                return Complete(Irp, STATUS_INSUFFICIENT_RESOURCES, 0);
            }
            rel->Count = 1;
            rel->Objects[0] = Ext->Self;
            ObReferenceObject(Ext->Self);
            return Complete(Irp, STATUS_SUCCESS, (ULONG_PTR)rel);
        }
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);

    default:
        return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
    }
}

/* Reply to a PDO with no function or one already deleted. IRQL:
   PASSIVE_LEVEL; no lock held. */
static NTSTATUS DeletedPnp(PIRP Irp, UCHAR Minor)
{
    if (Minor == IRP_MN_REMOVE_DEVICE || Minor == IRP_MN_SURPRISE_REMOVAL) {
        return Complete(Irp, STATUS_SUCCESS, 0);
    }
    return Complete(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
}

/* Device PnP. IRQL: PASSIVE_LEVEL; the caller holds the core's mutex
   and pins the PDO and Func with PnpBusy. Releases the mutex before
   UsbdiPnp, which takes it where needed. */
static NTSTATUS DevPnp(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    UCHAR minor = IoGetCurrentIrpStackLocation(Irp)->MinorFunction;
    struct _UD_FUNC *f = Ext->Func;
    NTSTATUS st;

    if (minor == IRP_MN_START_DEVICE && f != NULL) {
        DormantWait(Ext);
        Ext->PnpStarted = TRUE;
    } else if (minor == IRP_MN_STOP_DEVICE || minor == IRP_MN_REMOVE_DEVICE) {
        Ext->PnpStarted = FALSE;
    }
    RdcuEhciCoreLeave();

    if (minor == IRP_MN_STOP_DEVICE || minor == IRP_MN_SURPRISE_REMOVAL || minor == IRP_MN_REMOVE_DEVICE) {
        RdcuEhciDoorDevStop(Ext, FALSE);
    }
    if (f == NULL) {
        return DeletedPnp(Irp, minor);
    }

    st = UsbdiPnp(f, Irp);
    if (minor == IRP_MN_START_DEVICE && NT_SUCCESS(st)) {
        RdcuEhciDoorDevStart(Ext);
    }
    return st;
}

/* Pin the PDO for the whole reply, including the part after completion.
   Sample Missing before the REMOVE is answered, since an omission during
   this dispatch cannot qualify that REMOVE as the final one. IRQL:
   PASSIVE_LEVEL; no lock held, the core's mutex taken and released. */
NTSTATUS RdcuEhciTreePdoPnp(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    UCHAR minor = IoGetCurrentIrpStackLocation(Irp)->MinorFunction;
    BOOLEAN dev;
    BOOLEAN finalRemove = FALSE;
    NTSTATUS st;

    if (Ext->Deleted) {
        return DeletedPnp(Irp, minor);
    }
    if (minor == IRP_MN_REMOVE_DEVICE) {
        finalRemove = ReadPnpHasFinalRemove();
    }
    dev = (BOOLEAN)(Ext->Kind == RDCU_EHCI_KIND_DEV_PDO);
    if (minor == IRP_MN_STOP_DEVICE || minor == IRP_MN_SURPRISE_REMOVAL || minor == IRP_MN_REMOVE_DEVICE) {
        RdcuEhciCoreEnterRundown();
    } else if (!RdcuEhciCoreEnter()) {
        if (Ext->Deleted) {
            return DeletedPnp(Irp, minor);
        }
        /* The corresponding queries leave no stop or remove state to undo. */
        if (minor == IRP_MN_CANCEL_STOP_DEVICE || minor == IRP_MN_CANCEL_REMOVE_DEVICE) {
            return Complete(Irp, STATUS_SUCCESS, Irp->IoStatus.Information);
        }
        return Complete(Irp, STATUS_IO_TIMEOUT, 0);
    }
    if (Ext->Deleted) {
        RdcuEhciCoreLeave();
        return DeletedPnp(Irp, minor);
    }

    Ext->PnpBusy++;
    if (minor == IRP_MN_START_DEVICE && !Ext->Missing) {
        Ext->RemoveReceived = FALSE;
    } else if (minor == IRP_MN_REMOVE_DEVICE) {
        /* Keep the first REMOVE's policy even if the version becomes
           readable while this PDO is awaiting a later answer. */
        if (!Ext->RemoveReceived) {
            Ext->FinalRemove = finalRemove;
        }
        Ext->RemoveReceived = TRUE;
        if (RdcuEhciNodeDeletable(Ext->Present, Ext->Reported, Ext->Missing, TRUE, FALSE,
                                 Ext->FinalRemove, RDCU_EHCI_DELETE_REMOVE)) {
            Ext->DeleteAfterPnp = TRUE;
        } else if (!Ext->FinalRemove && Ext->Missing) {
            /* CONFIGMG can issue further IRPs in this removal pass. */
            Ext->DeferDelete = TRUE;
        }
    }
    st = dev ? DevPnp(Ext, Irp) : NodePnp(Ext, Irp);

    RdcuEhciCoreEnterRundown();
    Ext->PnpBusy--;
    if (Ext->PnpBusy == 0) {
        if (Ext->DeleteAfterPnp) {
            NodeDelete(Ext);
        } else if (Ext->DeferDelete && Ext->Parent != NULL) {
            PassInvalidate(NULL, Ext->Parent);
        } else if (RdcuEhciNodeDeletable(Ext->Present, Ext->Reported, Ext->Missing, Ext->RemoveReceived,
                                        FALSE, Ext->FinalRemove, RDCU_EHCI_DELETE_PASS)) {
            RdcuEhciTreeKick();
        }
    }
    RdcuEhciCoreLeave();
    return st;
}

/* IRP_MJ_POWER of a tree PDO: a device's to usbdi.c; a hub's or a
   composite's answered, its state recorded. A deleted PDO preserves
   the incoming status. IRQL: PASSIVE_LEVEL (DO_POWER_PAGABLE); no lock
   held. */
NTSTATUS RdcuEhciTreePdoPower(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS st = Irp->IoStatus.Status;

    if (Ext->Deleted) {
        PoStartNextPowerIrp(Irp);
        return Complete(Irp, st, Irp->IoStatus.Information);
    }
    if (Ext->Kind == RDCU_EHCI_KIND_DEV_PDO && Ext->Func != NULL) {
        return UsbdiPower(Ext->Func, Irp);
    }
    if (stack->MinorFunction == IRP_MN_SET_POWER) {
        if (stack->Parameters.Power.Type == DevicePowerState) {
            (void)PoSetPowerState(Ext->Self, DevicePowerState, stack->Parameters.Power.State);
        }
        st = STATUS_SUCCESS;
    } else if (stack->MinorFunction == IRP_MN_QUERY_POWER) {
        st = STATUS_SUCCESS;
    } else if (stack->MinorFunction == IRP_MN_WAIT_WAKE) {
        st = STATUS_NOT_SUPPORTED;
    }
    PoStartNextPowerIrp(Irp);
    return Complete(Irp, st, Irp->IoStatus.Information);
}

/* IRP_MJ_INTERNAL_DEVICE_CONTROL of a tree PDO: a device's URBs and port
   requests to usbdi.c; a hub's or a composite's PDO has no driver above it
   that sends them, and completes them as they came. IRQL: <=
   DISPATCH_LEVEL; no lock held. */
NTSTATUS RdcuEhciTreePdoInternal(PRDCU_EHCI_EXT Ext, PIRP Irp)
{
    if (Ext->Kind == RDCU_EHCI_KIND_DEV_PDO && Ext->Func != NULL) {
        return UsbdiInternal(Ext->Func, Irp);
    }
    return Complete(Irp, Ext->Kind == RDCU_EHCI_KIND_DEV_PDO ? STATUS_NO_SUCH_DEVICE : Irp->IoStatus.Status,
                    Irp->IoStatus.Information);
}
