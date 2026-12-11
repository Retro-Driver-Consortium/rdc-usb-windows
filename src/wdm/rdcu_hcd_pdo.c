/*
 * rdcu_hcd_pdo.c - the device PDOs of rdcuxhci.sys: one per device the bus
 * has enumerated, every one a child of the root hub.
 *
 * Created by the controller thread when a port's machine reaches Present
 * (rdcu_hcd_enum.c), listed on the controller under PdoListLock - the bus's
 * middle lock, outside the controller lock, needed because the PDO lists are
 * the one part of the topology the controller thread is not the only writer
 * of; held only to link, unlink or copy the list - and reported through the
 * root hub's BusRelations. When the device leaves, its PDO is unlinked and
 * the root hub's relations invalidated; the PnP manager then removes it and
 * the remove deletes it. A PDO the PnP manager removes while it is still
 * listed (a disable of the device) stays, as the WDM bus rule requires.
 *
 * The ids: USB\VID_vvvv&PID_pppp with USB\VID_vvvv&PID_pppp&REV_rrrr ahead
 * of it, and the USB\Class_ compatible ids from the device descriptor
 * or, when bDeviceClass is 0 and there is one interface, from it - or, for
 * a device of class 02 on the NT family, from its first interface, as
 * Windows' hub names it there (rdcu_usbid.h; design record 0251). The
 * instance id is the device's serial number string when it has a usable one
 * (HcdDeviceReadSerial, XhciFuncSerialId), with UniqueID TRUE, as usbhub
 * answers - so a device moved to another port keeps its devnode - and
 * otherwise the device's place: the root port, with the Route String above
 * it for a device behind hubs (XhciHubInstanceKey). A function adds its
 * MI_nn to either (XhciFuncInstanceId), and the Bulk-Only form of a device
 * that offers UAS too adds &BOT (RdcUsbBulkOnlyOwnId), so that form does not
 * inherit the devnode installed for the UAS form. A serial a listed PDO of
 * the same VID and PID already carries is not used again
 * (hcdSerialTakenLocked).
 *
 * Hubs. The bus serves every hub itself (xhci_hubctl.c), and also presents
 * each as a devnode: a PDO here with Hub set and the project-owned ids
 * USB\RDCUXHCI_HUB or USB\RDCUXHCI_HUB30, bound to this driver as a hub FDO
 * (rdcu_hcd_hubfdo.c). Every PDO names the parent it is presented under
 * (ParentSerial: 0 the root hub, else a hub PDO's Serial), and a relations
 * answer carries only its own parent's. A gone PDO under a hub PnP has let
 * go of is missing whichever parent answers (hcdAncestorGoneLocked), and a
 * change is announced to the parent's PDO once PnP has started it, else to
 * the root hub (hcdInvalidateFor).
 *
 * A storage interface offering UAS gets one transport, chosen at creation
 * (xhci_xport.h, hcdXportDecide), and its hardware and compatible ids follow
 * it: only that transport's class ids. A device with no transport it can
 * run shows the project-owned RDCUXHCI_NOXPORT hardware and device ids and
 * no compatible id - the device id too, as Windows 98 SE and ME match INF
 * lines against it (xhci_xport.h) - and on a companion-paired root port is
 * offered to the hold that sends a device back to USB 2.0
 * (hcdXportRefusal, HcdHoldRequestUsb2).
 *
 * A composite device the bus splits gets one function PDO per function,
 * each an HCD_DEVICE_PDO with Function set, its ids carrying &MI_nn
 * (xhci_func.c), all sharing the one device record and created, listed and
 * unlisted together (the Group). The group starts with the device's own
 * PDO, Composite set, under the project-owned USB\RDCUXHCI_COMPOSITE, bound
 * to this driver as a composite FDO (rdcu_hcd_hubfdo.c) whose BusRelations
 * are the functions: their ParentSerial is its Serial, as a hub's
 * children's is the hub PDO's, and every parent rule above reads "a hub or
 * a composite" (HcdPdoIsParent). Its disable and enable re-present the
 * functions in place (HcdPdoRefunction) rather than cycle the port.
 *
 * The presentation is rdc-usb-core's through the contract (design record
 * 0060, step W5; section 7): the core's work entry calls RdcuSvcDevPresent,
 * RdcuSvcDevAbsent, RdcuSvcDevAbsentDone, RdcuSvcDevRefunction and
 * RdcuSvcDevDormantAll (rdcu_hcd_csvc.c), which rest on HcdPdoPresent,
 * HcdPdoAbsent, HcdPdoGroupHeld, HcdPdoRefunction and HcdPdoDormantAll
 * here. The presentation's lifecycle here writes neither the device
 * record's presence word nor its group (Presented, PdoGroup), which the
 * core sets from the upcalls' answers, and reaches no member of the
 * record's host part, which the adapter lays out. A device's PDOs are
 * found from its record by the controller's table of records
 * (DevPdoKey, DevPdoObj; HcdDevicePdoOf), and a presentation is named to the core's cycles by its generation
 * (Generation), not by the PDO group, which stays this driver's own name
 * of a group and the absence's ticket.
 *
 * The URB contract is in rdcu_hcd_urb.c (IRP_MJ_INTERNAL_DEVICE_CONTROL
 * reaches it), and the transfers are rdcu_hcd_io.c's.
 *
 * IRQL: PASSIVE_LEVEL, except where a function says otherwise.
 */

#include "rdcu_hcd.h"
#include "rdcu_usbdx.h"
#include "xhci_hw.h"
#include "xhci_dbg.h"
#include "rdcu_ustor.h"
#include "rdcu_usbid.h"

static LONG hcdDevicePdoSerial;

/* ----------------------------------------------------------------------- */
/* Strings                                                                  */
/* ----------------------------------------------------------------------- */

static const WCHAR hcdHex[] = L"0123456789ABCDEF";

/* Append `s` to `out` at *n.
 * IRQL: no requirement of its own (it touches only its arguments). Takes no
 * lock.
 */
static VOID hcdPut(PWCHAR out, PULONG n, const WCHAR *s)
{
    while (*s != 0) {
        out[(*n)++] = *s++;
    }
}

/* Append `digits` hex digits of `value`.
 * IRQL: no requirement of its own (it touches only its arguments). Takes no
 * lock.
 */
static VOID hcdPutHex(PWCHAR out, PULONG n, ULONG value, ULONG digits)
{
    while (digits > 0) {
        digits--;
        out[(*n)++] = hcdHex[(value >> (digits * 4UL)) & 0xFUL];
    }
}

/*
 * IRQL: no requirement of its own (it touches only its arguments). Takes no
 * lock.
 */
static VOID hcdPutDecimal(PWCHAR out, PULONG n, ULONG value)
{
    WCHAR digits[12];
    ULONG d;

    d = 0;
    do {
        digits[d++] = (WCHAR)(L'0' + (value % 10UL));
        value /= 10UL;
    } while (value != 0 && d < 11);
    while (d > 0) {
        out[(*n)++] = digits[--d];
    }
}

/* A handed-off copy of `count` WCHARs.
 * IRQL: <= DISPATCH_LEVEL (HcdPoolAllocHandedOff's nonpaged pool); its
 * callers, the PnP handlers, run at PASSIVE_LEVEL. Takes no lock; the
 * callers hold no spin lock.
 */
static PWCHAR hcdHandOff(const WCHAR *s, ULONG count)
{
    PWCHAR out;
    ULONG i;

    out = (PWCHAR)HcdPoolAllocHandedOff(count * sizeof(WCHAR));
    if (out == NULL) {
        return NULL;
    }
    for (i = 0; i < count; i++) {
        out[i] = s[i];
    }
    return out;
}

/* The class triple a device PDO's compatible ids carry: the device
 * descriptor's, or, when bDeviceClass is 0 and the configuration has
 * exactly one interface, that interface's.
 * IRQL: no requirement of its own (it touches only its arguments). Takes no
 * lock: the descriptor copies it reads are final once the PDO is made.
 */
static VOID hcdClassTriple(PHCD_DEVICE_PDO pdo, PULONG cls, PULONG sub,
                           PULONG prot)
{
    ULONG found;
    ULONG count;
    ULONG at;
    ULONG len;

    *cls = pdo->DeviceDesc[4];
    *sub = pdo->DeviceDesc[5];
    *prot = pdo->DeviceDesc[6];
    if (*cls != 0) {
        return;
    }
    found = 0;
    count = 0;
    at = 0;
    while (at + 2 <= pdo->ConfigLength) {
        len = pdo->Config[at];
        if (len < 2 || at + len > pdo->ConfigLength) {
            break;
        }
        if (pdo->Config[at + 1] == 4 && len >= 9 && pdo->Config[at + 3] == 0) {
            if (count++ == 0) {
                found = at;
            }
        }
        at += len;
    }
    /* A device the bus did not split keeps its own (zero) class when it
     * has several interfaces: the first one's id would bind a class driver
     * to the whole device, which Windows 2000's usbaudio.sys survives only
     * as a function: bound to the whole device it stops with STOP 0x1E. */
    if (count == 1) {
        *cls = pdo->Config[found + 5];
        *sub = pdo->Config[found + 6];
        *prot = pdo->Config[found + 7];
    }
}

/* A function PDO's ids, xhci_func.c's ASCII widened.
 * IRQL: PASSIVE_LEVEL (IRP_MN_QUERY_ID, from HcdDevicePdoPnp). The caller
 * holds no spin lock; takes no lock.
 */
static NTSTATUS hcdFunctionQueryId(PHCD_DEVICE_PDO pdo, PIRP irp,
                                   BUS_QUERY_ID_TYPE type)
{
    char text[128];
    WCHAR buf[128];
    PWCHAR out;
    ULONG which;
    ULONG used;
    ULONG i;

    switch (type) {
    case BusQueryDeviceID:
        which = XHCI_FUNC_ID_DEVICE;
        break;
    case BusQueryHardwareIDs:
        which = XHCI_FUNC_ID_HARDWARE;
        break;
    case BusQueryCompatibleIDs:
        which = XHCI_FUNC_ID_COMPATIBLE;
        break;
    default:
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);
    }
    used = 0;
    if (XhciFuncId(pdo->DeviceDesc, &pdo->Func, pdo->InstanceKey, which, text,
                   sizeof(text), &used) != XHCI_FUNC_OK) {
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    for (i = 0; i < used; i++) {
        buf[i] = (WCHAR)(UCHAR)text[i];
    }
    out = hcdHandOff(buf, used);
    if (out == NULL) {
        return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)out);
}

/* The hardware or compatible ids of a PDO whose storage transport the bus
 * chose (xhci_xport.c): only that transport's class ids, and no VID/PID-only
 * hardware id under UAS. A refused interface answers its compatible-id query
 * with none, as an id type the PDO does not handle, and its device id here
 * too, in the USB\RDCUXHCI_NOXPORT form, as Windows 98 SE and ME match INF
 * lines against the device id.
 * IRQL: PASSIVE_LEVEL (IRP_MN_QUERY_ID, from HcdDevicePdoPnp). The caller
 * holds no spin lock; takes no lock.
 */
static NTSTATUS hcdXportQueryId(PHCD_DEVICE_PDO pdo, PIRP irp, ULONG which)
{
    char text[160];
    WCHAR buf[160];
    PWCHAR out;
    ULONG used;
    ULONG answer;
    ULONG i;

    used = 0;
    answer = XhciXportId(pdo->DeviceDesc, &pdo->Xport,
                         pdo->Function ? pdo->Func.FirstInterface
                                       : XHCI_XPORT_NO_MI,
                         which, text, sizeof(text), &used);
    if (answer == XHCI_XPORT_NO_IDS) {
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);
    }
    if (answer != XHCI_XPORT_OK) {
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    for (i = 0; i < used; i++) {
        buf[i] = (WCHAR)(UCHAR)text[i];
    }
    out = hcdHandOff(buf, used);
    if (out == NULL) {
        return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)out);
}

/* A hub PDO's device and hardware ids: USB\RDCUXHCI_HUB or
 * USB\RDCUXHCI_HUB30, project-owned so no OS hub INF matches, and no
 * compatible id - the query keeps the status it arrived with. Its instance
 * id is any PDO's (hcdInstanceQueryId).
 * IRQL: PASSIVE_LEVEL (IRP_MN_QUERY_ID, from HcdDevicePdoPnp). The caller
 * holds no spin lock; takes no lock.
 */
static NTSTATUS hcdHubQueryId(PHCD_DEVICE_PDO pdo, PIRP irp,
                              BUS_QUERY_ID_TYPE type)
{
    char text[128];
    WCHAR buf[128];
    PWCHAR out;
    ULONG which;
    ULONG used;
    ULONG i;

    switch (type) {
    case BusQueryDeviceID:
        which = XHCI_HUBPDO_ID_DEVICE;
        break;
    case BusQueryHardwareIDs:
        which = XHCI_HUBPDO_ID_HARDWARE;
        break;
    default:
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);
    }
    used = 0;
    if (XhciHubPdoId(pdo->DeviceDesc, pdo->HubUsb3, pdo->InstanceKey, which,
                     text, sizeof(text), &used) != XHCI_HUBPDO_OK) {
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    for (i = 0; i < used; i++) {
        buf[i] = (WCHAR)(UCHAR)text[i];
    }
    out = hcdHandOff(buf, used);
    if (out == NULL) {
        return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)out);
}

/* A composite-parent PDO's device and hardware ids: USB\RDCUXHCI_COMPOSITE
 * with the device's VID, PID and REV, project-owned so no OS composite
 * parent or vendor whole-device INF matches, and no compatible id - the
 * query keeps the status it arrived with. Its instance id is any PDO's
 * (hcdInstanceQueryId).
 * IRQL: PASSIVE_LEVEL (IRP_MN_QUERY_ID, from HcdDevicePdoPnp). The caller
 * holds no spin lock; takes no lock.
 */
static NTSTATUS hcdCompositeQueryId(PHCD_DEVICE_PDO pdo, PIRP irp,
                                    BUS_QUERY_ID_TYPE type)
{
    char text[128];
    WCHAR buf[128];
    PWCHAR out;
    ULONG which;
    ULONG used;
    ULONG i;

    switch (type) {
    case BusQueryDeviceID:
        which = XHCI_FUNC_ID_DEVICE;
        break;
    case BusQueryHardwareIDs:
        which = XHCI_FUNC_ID_HARDWARE;
        break;
    default:
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);
    }
    used = 0;
    if (XhciFuncParentId(pdo->DeviceDesc, which, text, sizeof(text), &used) !=
        XHCI_FUNC_OK) {
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    for (i = 0; i < used; i++) {
        buf[i] = (WCHAR)(UCHAR)text[i];
    }
    out = hcdHandOff(buf, used);
    if (out == NULL) {
        return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)out);
}

/* Any PDO's instance id (xhci_func.c): its serial id, a function's with &nn,
 * or the location form - "303" for port 3's MI_03 - and &BOT after either
 * for the Bulk-Only form of a device that offers UAS too, RdcUsbBulkOnlyOwnId
 * on (Xport.OwnId, fixed at creation).
 * IRQL: PASSIVE_LEVEL (IRP_MN_QUERY_ID, from HcdDevicePdoPnp). The caller
 * holds no spin lock; takes no lock.
 */
static NTSTATUS hcdInstanceQueryId(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    char text[XHCI_INSTANCE_ID_BYTES];
    WCHAR buf[XHCI_INSTANCE_ID_BYTES];
    PWCHAR out;
    ULONG used;
    ULONG i;

    used = 0;
    if (XhciFuncInstanceId(pdo->SerialId, pdo->InstanceKey,
                           pdo->Function ? pdo->Func.FirstInterface
                                         : XHCI_INSTANCE_NO_MI,
                           pdo->Xport.OwnId, text, sizeof(text),
                           &used) != XHCI_FUNC_OK) {
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    for (i = 0; i < used; i++) {
        buf[i] = (WCHAR)(UCHAR)text[i];
    }
    out = hcdHandOff(buf, used);
    if (out == NULL) {
        return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)out);
}

/*
 * IRQL: PASSIVE_LEVEL (IRP_MN_QUERY_ID, from HcdDevicePdoPnp). The caller
 * holds no spin lock; takes no lock.
 */
static NTSTATUS hcdDeviceQueryId(PHCD_DEVICE_PDO pdo, PIRP irp,
                                 BUS_QUERY_ID_TYPE type)
{
    WCHAR buf[200];
    ULONG n;
    ULONG vid;
    ULONG pid;
    ULONG rev;
    ULONG cls;
    ULONG sub;
    ULONG prot;
    UCHAR cdc[3];
    PWCHAR out;
    const WCHAR *prefix;

    if (type == BusQueryInstanceID) {
        return hcdInstanceQueryId(pdo, irp);
    }
    if (pdo->Hub) {
        return hcdHubQueryId(pdo, irp, type);
    }
    if (pdo->Composite) {
        return hcdCompositeQueryId(pdo, irp, type);
    }
    if (pdo->Xport.Transport != XHCI_XPORT_NONE) {
        if (type == BusQueryHardwareIDs) {
            return hcdXportQueryId(pdo, irp, XHCI_XPORT_ID_HARDWARE);
        }
        if (type == BusQueryCompatibleIDs) {
            return hcdXportQueryId(pdo, irp, XHCI_XPORT_ID_COMPATIBLE);
        }
        if (type == BusQueryDeviceID &&
            pdo->Xport.Transport == XHCI_XPORT_REFUSED) {
            return hcdXportQueryId(pdo, irp, XHCI_XPORT_ID_DEVICE);
        }
    }
    if (pdo->Function) {
        return hcdFunctionQueryId(pdo, irp, type);
    }
    prefix = L"USB\\VID_";
    vid = (ULONG)pdo->DeviceDesc[8] | ((ULONG)pdo->DeviceDesc[9] << 8);
    pid = (ULONG)pdo->DeviceDesc[10] | ((ULONG)pdo->DeviceDesc[11] << 8);
    rev = (ULONG)pdo->DeviceDesc[12] | ((ULONG)pdo->DeviceDesc[13] << 8);
    n = 0;

    switch (type) {
    case BusQueryDeviceID:
        hcdPut(buf, &n, prefix);
        hcdPutHex(buf, &n, vid, 4);
        hcdPut(buf, &n, L"&PID_");
        hcdPutHex(buf, &n, pid, 4);
        buf[n++] = 0;
        break;

    case BusQueryHardwareIDs:
        hcdPut(buf, &n, prefix);
        hcdPutHex(buf, &n, vid, 4);
        hcdPut(buf, &n, L"&PID_");
        hcdPutHex(buf, &n, pid, 4);
        hcdPut(buf, &n, L"&REV_");
        hcdPutHex(buf, &n, rev, 4);
        buf[n++] = 0;
        hcdPut(buf, &n, prefix);
        hcdPutHex(buf, &n, vid, 4);
        hcdPut(buf, &n, L"&PID_");
        hcdPutHex(buf, &n, pid, 4);
        buf[n++] = 0;
        buf[n++] = 0;
        break;

    case BusQueryCompatibleIDs:
        hcdClassTriple(pdo, &cls, &sub, &prot);
        /* A CDC device on the NT family: its first interface's triple, as
         * Windows' hub gives it (rdcu_usbid.h; design record 0251). */
        if (RdcuUsbIdCdc(RdcuPlatIsNt() ? 1UL : 0UL, pdo->DeviceDesc,
                         pdo->Config, pdo->ConfigLength, cdc) ==
            RDCU_USBID_CDC) {
            cls = cdc[0];
            sub = cdc[1];
            prot = cdc[2];
        }
        hcdPut(buf, &n, L"USB\\Class_");
        hcdPutHex(buf, &n, cls, 2);
        hcdPut(buf, &n, L"&SubClass_");
        hcdPutHex(buf, &n, sub, 2);
        hcdPut(buf, &n, L"&Prot_");
        hcdPutHex(buf, &n, prot, 2);
        buf[n++] = 0;
        hcdPut(buf, &n, L"USB\\Class_");
        hcdPutHex(buf, &n, cls, 2);
        hcdPut(buf, &n, L"&SubClass_");
        hcdPutHex(buf, &n, sub, 2);
        buf[n++] = 0;
        if (XhciFuncCompatCount(cls, sub, prot) == 3) {
            hcdPut(buf, &n, L"USB\\Class_");
            hcdPutHex(buf, &n, cls, 2);
            buf[n++] = 0;
        }
        buf[n++] = 0;
        break;

    default:
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);
    }

    out = hcdHandOff(buf, n);
    if (out == NULL) {
        return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)out);
}

/* ----------------------------------------------------------------------- */
/* Creation, listing and loss - the controller thread's side               */
/* ----------------------------------------------------------------------- */

/*
 * THE LIFECYCLE.
 * Only the controller thread lists and unlists a PDO; BusRelations answers
 * mark it, under PdoListLock, in the same hold that copies the list. A PDO is
 *
 *   listed    - on DevicePdos while its device is present; every relations
 *               answer carries it and sets Reported;
 *   gone      - on GonePdos once its device left; the next relations answer
 *               omits it and sets MissingReported, and from then on its
 *               port waits for it no longer (HcdPdoGroupHeld): the
 *               place re-enumerates a new device with a new PDO while
 *               this one waits for its REMOVE apart, as usbport's children
 *               do. Windows ME may never send that REMOVE - a device pulled
 *               while its install was under way was seen started
 *               (refused, below), stopped and left with none - and a port
 *               held until it came would be dead for good;
 *   removed   - its own IRP_MN_REMOVE_DEVICE came once it was gone and
 *               either reported missing or never reported at all - or came
 *               first, and the relations answer that omits it follows
 *               (below): it leaves GonePdos for RemovedPdos, its port is
 *               told PDO_REMOVED, and it is deleted at the next
 *               BusRelations answer (HcdDevicePdoRelations), not at the
 *               REMOVE;
 *   deleted   - at that answer; by the thread at once when it leaves before
 *               PnP ever saw it; or by its parent's removal when PnP has
 *               already removed it;
 *   dormant   - listed with no device: the controller stopped while PnP
 *               had this PDO (and every sibling of its group) stopped, not
 *               removed or surprise-removed - Windows 98 SE's and ME's
 *               disable of the controller, which STOPs the whole tree and
 *               STARTs it again at the enable, expecting the same devnodes
 *               back (HcdPdoDormantAll). Its device's re-enumeration
 *               at the same place with the same descriptors revives it
 *               (HcdPdoPresent); its START waits for that, and if it
 *               does not come, or a different device comes, the PDO is
 *               reported gone. A new PDO beside a stopped one at the same
 *               instance id wedges ME's configuration manager (seen: START
 *               refused on the stale PDOs, new PDOs never started, the
 *               shell hung);
 *   carried   - 98 SE and ME: gone in a containment's drop and stopped by
 *               PnP since, so every relations answer still carries it
 *               until its next START (a ghost's, or refused) or its
 *               REMOVE: ME stops a device whose start failed, and its
 *               hidusb.sys holds the REMOVE an answer without it brings;
 *   orphaned  - when its parent goes first while it still awaits a REMOVE
 *               (a surprise removal with handles open): it leaves both lists,
 *               forgets the controller, and is deleted after that REMOVE:
 *               at once on Windows 2000 and later, at the next relations
 *               answer of any of this driver's buses on Windows 98
 *               (HcdPdoRetire, below).
 *
 * Why not at the REMOVE: Windows 98 SE's configuration manager sends the
 * removed PDO more IRPs after its REMOVE has completed - a
 * QUERY_DEVICE_RELATIONS (BusRelations) and a QUERY_ID, in
 * the same removal pass (a build that kept the PDO saw REMOVE, then minor 7
 * type 0 and minor 0x13, on every unplug of a bound usb-audio). Deleted at
 * the REMOVE, those IRPs reach a freed device object, and once its memory
 * is reused - a device whose audio stack had opened it, its devnode
 * installed at an earlier boot - the system takes fatal exception 0E right
 * after the REMOVE. The next
 * relations answer comes from a later pass of the configuration manager,
 * which runs one at a time; Windows 2000 sends nothing after a REMOVE, so
 * the deferral only holds the object a little longer there. Until it is
 * deleted the PDO answers as before: QUERY_ID from its own descriptor
 * copies (Config is freed only by hcdDeletePdo), a BusRelations query
 * with the status it came with.
 *
 * A REMOVE while still listed (a disable of the device) keeps the PDO, the
 * WDM bus rule. If its device then leaves, or the REMOVE reached it gone
 * but not yet reported missing, the relations answer that omits it moves
 * it to RemovedPdos itself: Windows 98 SE sends such a PDO no second REMOVE
 * (a usb-audio behind a hub, its New Hardware wizard cancelled - REMOVE
 * while listed - then the hub unplugged: left on GonePdos, the PDO stays
 * there for good, its port waits on it, and a hub plugged into the same
 * root port is never enumerated). Windows 2000 does send one, after
 * that answer and before the next; it finds DeletePending and does nothing
 * more. A deletion is fed back to the port's machine as PDO_REMOVED
 * (the port bit PortPdoRemoved), and a start as PDO_STARTED, so the machine
 * waits in Gone for the PDO it reported and reaches Bound (the enumeration
 * state machine, rdcu_hcd_enum.c).
 *
 * A REMOVE while listed is a disable only while the parent's devnode
 * stays. When the hub's own devnode is disabled, PnP removes the children
 * and then the hub's FDO, and forgets the children's devnodes with it:
 * reported again to the next FDO, the same PDOs are never started (seen on
 * Windows 2000). So the hub FDO's remove
 * lets them go (HcdDevicePdoLetGo, ParentLetGo): no answer carries them
 * again, and the next hub FDO start cycles their ports, so each device
 * comes back as new PDOs at its old instance id (HcdDevicePdoRepresent).
 */

/* A port's handshake bit, under the controller lock. IRQL: <= DISPATCH. */
static VOID hcdPortNotify(PHCD_CONTROLLER hc, PULONG bits, ULONG port)
{
    KIRQL oldIrql;

    if (port == 0 || port > HCD_PORT_COUNT) {
        return;
    }
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    bits[(port - 1) / 32UL] |= 1UL << ((port - 1) % 32UL);
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    HcdThreadWake(hc);
}

#define HCD_DEV_PDO_ENTRIES (XHCI_MAX_SLOTS + 1UL)

/*
 * Design record 0060, step W5 (question 1562): a device's first PDO from
 * its record, by the controller's table of records (DevPdoKey and
 * DevPdoObj; the record's Controller is this driver's controller, as the
 * core gives it). Keyed by the record itself, never by its slot, which a
 * resume's keep takes and gives again without a presentation. The PDO
 * answered is one whose Device is the record. NULL for a record with no
 * PDO. An entry is published object first, key last, and withdrawn key
 * first, so a reader that finds the key reads the object it was set with.
 * IRQL: <= DISPATCH_LEVEL; takes no lock; read where the record's host
 * part's Pdo was read before (the thread, or a hold that keeps the
 * device's PDOs listed), whose writer is the thread.
 */
PDEVICE_OBJECT HcdDevicePdoOf(PHCD_USB_DEVICE dev)
{
    PHCD_CONTROLLER hc;
    PDEVICE_OBJECT obj;
    ULONG i;

    if (dev == NULL) {
        return NULL;
    }
    hc = dev->Controller;
    if (hc == NULL) {
        return NULL;
    }
    for (i = 0; i < HCD_DEV_PDO_ENTRIES; i++) {
        if (hc->DevPdoKey[i] == dev) {
            obj = hc->DevPdoObj[i];
            if (obj == NULL ||
                ((PHCD_DEVICE_PDO)obj->DeviceExtension)->Device != dev) {
                return NULL;
            }
            return obj;
        }
    }
    return NULL;
}

/*
 * The device's first PDO set, or cleared with NULL (DevPdoKey, DevPdoObj).
 * A set takes the record's own entry, else a free one; the table holds an
 * entry for each record the core holds, which is never more than the
 * controller's slots, so it finds one, and answers 0 only if it does not,
 * nothing changed. A clear answers 1. Thread only, PdoListLock held.
 * IRQL: DISPATCH_LEVEL (the lock's).
 */
static ULONG hcdDevPdoSetLocked(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                                PDEVICE_OBJECT obj)
{
    ULONG i;
    ULONG at;

    at = HCD_DEV_PDO_ENTRIES;
    for (i = 0; i < HCD_DEV_PDO_ENTRIES; i++) {
        if (hc->DevPdoKey[i] == dev) {
            at = i;
            break;
        }
    }
    if (obj == NULL) {
        if (at < HCD_DEV_PDO_ENTRIES) {
            hc->DevPdoKey[at] = NULL;
            hc->DevPdoObj[at] = NULL;
        }
        return 1;
    }
    if (at < HCD_DEV_PDO_ENTRIES) {
        hc->DevPdoObj[at] = obj;
        return 1;
    }
    for (i = 0; i < HCD_DEV_PDO_ENTRIES; i++) {
        if (hc->DevPdoKey[i] == NULL) {
            hc->DevPdoObj[i] = obj;
            hc->DevPdoKey[i] = dev;
            return 1;
        }
    }
    XHCI_DBG_VALUE("hcd: no free entry for a device's PDO, port", dev->Port);
    return 0;
}

/* The one IoDeleteDevice of a PDO. Deleted stays readable while a reference
 * keeps the object, so a later REMOVE completes and deletes nothing again,
 * and touches no controller.
 * IRQL: PASSIVE_LEVEL (IoDeleteDevice). No spin lock is held by any caller
 * and none is taken here itself; the calls it makes take their own and let
 * them go.
 */
static VOID hcdDeletePdo(PHCD_DEVICE_PDO pdo)
{
    ULONG keep;

    /* Its refusal timer and DPC live in the extension (rdcu_hcd_io.c), as
     * do the IRPs a departed device left held. */
    pdo->Closing = 1;
    (VOID)HcdIoParkedRelease(pdo, 0);
    HcdIoRefusedDrain(pdo);
    HcdUrbIdleDrain(pdo);
    /* The idle rundown, never waiting on a callback here
     * (rdcu_hcd_susp.c): a client's idle callback may wait, as the Windows
     * idle-callback contract lets it, for cancelled URBs that never
     * complete, so one still owed is the quarantine, and the object is kept
     * with its records. */
    keep = !HcdSuspIdleRundown(pdo, 0);
    /* Its interface context forgets it before the extension goes, and no
     * interface call is inside it then. */
    HcdUrbBusifRelease(pdo);
    /* Its USB device interface off and its link freed: the one place every
     * deletion passes, before the object goes. */
    HcdDoorDeviceStop(pdo, 1);
    /* A composite parent's record: its own reference dropped;
     * a select still holding one keeps the bytes until it is done. */
    HcdCompositeForget(pdo);
    /* Design record 0058: a list still kept, its references given back. */
    HcdUstorListDrop(pdo);
    pdo->Deleted = 1;
    pdo->Controller = NULL;
    if (keep) {
        return;
    }
    HcdPoolFree(pdo->Config);
    pdo->Config = NULL;
    IoDeleteDevice(pdo->Common.Self);
}

/*
 * The decision kept on the device record, for a PDO whose interface the
 * policy answered for as mass storage: keyed by the interface, so a
 * function made again replaces its own entry, and the lowest-numbered
 * interface's decision is the one kept. Thread only, PASSIVE_LEVEL; takes
 * the controller lock, under which the door reads it.
 * IRQL: PASSIVE_LEVEL (the thread).
 */
static VOID hcdXportKeep(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    PHCD_USB_DEVICE dev;
    ULONG iface;
    ULONG bit;
    KIRQL oldIrql;

    dev = pdo->Device;
    /* A refused interface exposes no triple (XhciXportChoose), and is
     * kept all the same. */
    if (dev == NULL || (pdo->Xport.Class != XHCI_XPORT_CLASS_STORAGE &&
                        pdo->Xport.Transport != XHCI_XPORT_REFUSED)) {
        return;
    }
    iface = pdo->Function ? (pdo->Func.FirstInterface & 0xFFUL) : 0xFFUL;
    bit = (iface < 31) ? (1UL << iface) : 0x80000000UL;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    if ((dev->XportSeen & bit) == 0) {
        dev->XportSeen |= bit;
        dev->XportCount++;
    }
    if (dev->XportCount == 1 || iface <= dev->XportIface) {
        dev->XportIface = iface;
        dev->XportTransport = pdo->Xport.Transport;
        dev->XportWhy = pdo->Xport.Why;
        dev->XportAlternate = pdo->Xport.Alternate;
        dev->XportInputs = pdo->XportInputs;
        dev->XportTriple = (pdo->Xport.Class & 0xFFUL) |
                           ((pdo->Xport.SubClass & 0xFFUL) << 8) |
                           ((pdo->Xport.Protocol & 0xFFUL) << 16);
    }
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/*
 * IRQL: PASSIVE_LEVEL (the thread, from hcdXportDecide). Takes no lock:
 * plain increments of the counters.
 */
static VOID hcdXportCount(PHCD_CONTROLLER hc, ULONG why)
{
    switch (why) {
    case XHCI_XPORT_WHY_UAS:
        hc->Core->Counters.XportUas++;
        break;
    case XHCI_XPORT_WHY_UAS_ONLY:
        hc->Core->Counters.XportUasOnly++;
        break;
    case XHCI_XPORT_WHY_UAS_ONLY_FORCED:
        hc->Core->Counters.XportUasOnlyForced++;
        break;
    case XHCI_XPORT_WHY_BOT_FORCED:
        hc->Core->Counters.XportBotForced++;
        break;
    case XHCI_XPORT_WHY_BOT_NO_STREAMS:
        hc->Core->Counters.XportBotNoStreams++;
        break;
    case XHCI_XPORT_WHY_NO_STREAMS:
        hc->Core->Counters.XportNoStreams++;
        break;
    default:
        break;
    }
}

/*
 * The storage transport for a new PDO (xhci_xport.h), decided once from its
 * own configuration copy: a device PDO's one interface when the device's
 * class is its interfaces', or a function's one interface when no IAD
 * groups it. Anything else keeps the ordinary ids (XHCI_XPORT_NONE). Each
 * branch but NOT_UAS is counted and traced, and a mass-storage decision is
 * kept on the device record (hcdXportKeep).
 * Thread only, PASSIVE_LEVEL.
 * IRQL: PASSIVE_LEVEL (the thread). The caller holds no spin lock (the
 * controller thread holds the power gate); takes none
 * itself (hcdXportKeep takes the controller lock inside).
 */
static VOID hcdXportDecide(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo,
                           ULONG flags)
{
    ULONG iface;

    pdo->Xport.Transport = XHCI_XPORT_NONE;
    pdo->Xport.Why = XHCI_XPORT_WHY_NOT_UAS;
    pdo->Xport.Class = 0;
    if (pdo->Function) {
        if (pdo->Func.InterfaceCount != 1 || pdo->Func.IadOffset != 0) {
            return;
        }
        iface = pdo->Func.FirstInterface;
    } else if (pdo->DeviceDesc[4] != 0 ||
               !XhciXportSingleInterface(pdo->Config, pdo->ConfigLength,
                                         &iface)) {
        return;
    }
    if (pdo->SpeedClass >= XHCI_SPEED_SUPER) {
        flags |= XHCI_XPORT_F_SUPERSPEED;
    }
    pdo->XportInputs = flags;
    if (XhciXportChoose(pdo->Config, pdo->ConfigLength, iface, flags,
                        &pdo->Xport) != XHCI_XPORT_OK) {
        pdo->Xport.Transport = XHCI_XPORT_NONE;
        pdo->Xport.Why = XHCI_XPORT_WHY_NOT_UAS;
        pdo->Xport.Class = 0;
        return;
    }
    hcdXportKeep(hc, pdo);
    if (pdo->Xport.Why == XHCI_XPORT_WHY_NOT_UAS) {
        return;
    }
    hcdXportCount(hc, pdo->Xport.Why);
    XHCI_DBG_VALUE("hcd: storage transport, port/transport/why/alternate",
                   (pdo->Port << 16) | (pdo->Xport.Transport << 12) |
                       (pdo->Xport.Why << 8) | (pdo->Xport.Alternate & 0xFFUL));
}

/*
 * The Windows 98 SE and ME silent install: the one writer of
 * pdo->SilentInstall, from the PDO alone - its Config, its kind (Composite
 * || Function) and its final transport - and the controller's gate and
 * table, which this start's hcdReadSilent wrote before the thread existed.
 * Called once the PDO's fields are final and before it is listed: on both
 * of hcdPdoNew's paths (HcdPdoPresent, HcdPdoRefunction).
 * A PDO presented UAS or refused answers 0 whatever the list says: its
 * Bulk-Only alternate would match the list's storage entry, and a drive
 * presented as UAS where the UAS driver was never installed would be
 * installed silently with no driver. With the gate on, each
 * decision is noted as silent.pdo: (RootPort << 24) | (first interface, or
 * 0xFF for a whole device or a parent, << 16) | (reason << 8) | answer.
 * Thread only, PASSIVE_LEVEL, no spin lock held (the thread's power gate, an
 * event, may be): the gate and table are written
 * only while no thread exists, and the PDO is not yet listed.
 * IRQL: PASSIVE_LEVEL (the thread).
 */
static VOID hcdSilentDecide(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    ULONG composite;
    ULONG barred;
    ULONG reason;
    ULONG iface;

    composite = (pdo->Composite || pdo->Function) ? 1UL : 0UL;
    barred = (pdo->Xport.Transport == XHCI_XPORT_UAS ||
              pdo->Xport.Transport == XHCI_XPORT_REFUSED)
                 ? 1UL
                 : 0UL;
    reason = XhciSilentPdo(hc->SilentGate,
                           (const UCHAR (*)[4])hc->Silent.Entry,
                           hc->Silent.Count, pdo->Config, pdo->ConfigLength,
                           composite, barred);
    pdo->SilentInstall = (reason == XHCI_SILENT_MATCH) ? 1UL : 0UL;
    if (hc->SilentGate) {
        iface = pdo->Function ? (pdo->Func.FirstInterface & 0xFFUL) : 0xFFUL;
        XhciLogNote(&hc->Core->Hc, "silent.pdo",
                    ((pdo->RootPort & 0xFFUL) << 24) | (iface << 16) |
                        ((reason & 0xFFUL) << 8) | pdo->SilentInstall);
    }
}

/*
 * A device one of whose PDOs has no transport (UAS-only at SuperSpeed on a
 * controller that does not stream), once per device, before any PDO is
 * listed. Where it sits decides (XhciXportRefusedAt): on a companion-paired
 * root port the hold is asked to send it back to USB 2.0
 * (HcdHoldRequestUsb2); on a root port with no companion, behind a
 * SuperSpeed hub, or when the hold is not taken, it is refused in place -
 * its PDOs list with the RDCUXHCI_NOXPORT hardware and device ids and no
 * compatible ids (xhci_xport.h), its hub port and siblings untouched; and
 * so is the connection that followed a send-back which timed out there
 * (HcdHoldToRefuse).
 * Each place is counted. Returns
 * nonzero when the hold request was accepted - queued for the thread's next
 * pass, which reads the device's identity on the SuperSpeed port, writes PED
 * and feeds the port a disconnect. Thread only, at DISPATCH_LEVEL under
 * hcdSerialLock (HcdPdoPresent); it takes the controller lock inside
 * HcdHoldRequestUsb2 and nothing that waits.
 * IRQL: DISPATCH_LEVEL (hcdSerialLock's, a spin lock the caller holds).
 */
static ULONG hcdXportRefusal(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                             PHCD_DEVICE_PDO first)
{
    PHCD_DEVICE_PDO pdo;
    ULONG companion;
    ULONG at;

    for (pdo = first; pdo != NULL; pdo = pdo->Sibling) {
        if (pdo->Xport.Transport == XHCI_XPORT_REFUSED) {
            break;
        }
    }
    if (pdo == NULL) {
        return 0;
    }
    companion = 0;
    if (dev->Route == 0 && dev->Port >= 1 &&
        dev->Port <= XHCI_MAX_ROOT_PORTS) {
        companion = (ULONG)hc->Core->Hc.PortMap.Companion[dev->Port - 1];
    }
    at = XhciXportRefusedAt(dev->Route, companion);
    hc->XportRefusedAt[at]++;
    XHCI_DBG_VALUE("hcd: UAS-only at SuperSpeed without streams, port/where",
                   (dev->Port << 16) | at);
    if (at != XHCI_XPORT_AT_ROOT_COMPANION) {
        return 0;
    }
    if (HcdHoldToRefuse(hc->Core, dev)) {
        /* The connection that followed a send-back which never reached
         * USB 2.0, timed out and re-armed: refused in place, never held
         * again, since a drive that does not connect on the companion is
         * invisible at both ports for as long as the hold lasts. */
        hc->XportHoldsNotTaken++;
        return 0;
    }
    if (dev->HoldRefused ||
        hc->Core->Ports[dev->Location - 1].HoldRecoverFails != 0) {
        /* Asked once and refused late (rdcu_hcd_enum.c, hcdHoldResolve), or
         * a device on a port whose refused send-back's PDOs could not be
         * created: refused in place, not asked again. */
        hc->XportHoldsNotTaken++;
        return 0;
    }
    if (HcdHoldRequestUsb2(hc->Core, dev, HCD_HOLD_REASON_UAS_NO_STREAMS)) {
        return 1;
    }
    hc->XportHoldsNotTaken++;
    return 0;
}

/*
 * The hub PDO a new PDO of `dev` is presented under: the nearest hub above
 * the device's port that has a PDO, by that PDO's Serial, or 0 for the root
 * hub (XhciHubPresentedParent over the live hub objects). *onParentHub is
 * 1 when that parent is the hub whose port the device is on, so its door
 * serves the device at that port (XhciHubPdoAddress). Thread only: the hub
 * objects and the table of records' PDOs (HcdDevicePdoOf) are its own.
 * PASSIVE_LEVEL.
 * IRQL: PASSIVE_LEVEL (the thread). The caller holds no spin lock; takes no lock.
 */
static ULONG hcdPresentedParent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                                PULONG onParentHub)
{
    ULONG parent[HCD_MAX_HUBS];
    ULONG serial[HCD_MAX_HUBS];
    PDEVICE_OBJECT obj;
    PHCD_HUB hub;
    PHCD_PORT u;
    PHCD_PORT q;
    ULONG i;

    for (i = 0; i < HCD_MAX_HUBS; i++) {
        hub = &hc->Core->Hubs[i];
        u = hub->Upstream;
        parent[i] = XHCI_HUB_DETACHED;
        serial[i] = 0;
        if (!hub->Used || hub->Draining || hub->Device == NULL || u == NULL) {
            continue;
        }
        parent[i] = (u->Hub == NULL) ? XHCI_HUB_NO_PARENT : u->Hub->Index;
        obj = HcdDevicePdoOf(hub->Device);
        if (obj != NULL) {
            serial[i] = ((PHCD_DEVICE_PDO)obj->DeviceExtension)->Serial;
        }
    }
    *onParentHub = 0;
    if (dev->Location == 0 || dev->Location > HCD_PORT_COUNT) {
        return 0;
    }
    q = &hc->Core->Ports[dev->Location - 1];
    if (q->Hub != NULL && q->Hub->Index < HCD_MAX_HUBS &&
        serial[q->Hub->Index] != 0) {
        *onParentHub = 1;
    }
    return XhciHubPresentedParent(parent, serial, HCD_MAX_HUBS,
                                  (q->Hub == NULL) ? XHCI_HUB_NO_PARENT
                                                   : q->Hub->Index);
}

/* One PDO, not yet listed: the device's (func NULL) with the whole
 * configuration, or a function's with its filtered one. The descriptors are
 * copied into the PDO, which outlives the device record. IoCreateDevice
 * zeroes the extension.
 * IRQL: PASSIVE_LEVEL (the thread; IoCreateDevice). The caller holds no
 * spin lock (the thread's power gate, an event, is held across the work pass
 * that runs this); takes no lock itself (hcdXportDecide's keep takes the
 * controller lock inside).
 */
static NTSTATUS hcdPdoNew(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                          const XHCI_FUNC *func, ULONG xportFlags,
                          PHCD_DEVICE_PDO *made)
{
    WCHAR nameBuffer[40];
    UNICODE_STRING name;
    PDEVICE_OBJECT obj;
    PHCD_DEVICE_PDO pdo;
    NTSTATUS status;
    ULONG serial;
    ULONG length;
    ULONG onParentHub;
    ULONG n;
    ULONG i;

    *made = NULL;
    length = dev->ConfigLength;
    if (func != NULL &&
        XhciFuncConfig(dev->Config, dev->ConfigLength, func, NULL, 0,
                       &length) != XHCI_FUNC_OK) {
        return STATUS_UNSUCCESSFUL;
    }

    serial = (ULONG)InterlockedIncrement(&hcdDevicePdoSerial);
    if (serial == 0) {
        serial = (ULONG)InterlockedIncrement(&hcdDevicePdoSerial);
    }
    n = 0;
    hcdPut(nameBuffer, &n, L"\\Device\\RDCUDEV");
    hcdPutDecimal(nameBuffer, &n, serial);
    nameBuffer[n] = 0;
    RtlInitUnicodeString(&name, nameBuffer);
    status = IoCreateDevice(HcdDriverObject, sizeof(HCD_DEVICE_PDO), &name,
                            FILE_DEVICE_UNKNOWN, 0, FALSE, &obj);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    pdo = (PHCD_DEVICE_PDO)obj->DeviceExtension;
    pdo->Config = (PUCHAR)HcdPoolAlloc(length);
    if (pdo->Config == NULL) {
        /* Without the configuration the compatible ids would be wrong for
         * a device whose class is its interfaces'. */
        IoDeleteDevice(obj);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    if (func == NULL) {
        for (i = 0; i < length; i++) {
            pdo->Config[i] = dev->Config[i];
        }
    } else {
        (VOID)XhciFuncConfig(dev->Config, dev->ConfigLength, func,
                             pdo->Config, length, &length);
        pdo->Function = 1;
        pdo->Func = *func;
        pdo->InterfaceMask = func->InterfaceMask;
    }
    pdo->ConfigLength = length;
    pdo->Common.Kind = HCD_KIND_DEVICE_PDO;
    pdo->Common.Self = obj;
    HcdIoRefusedInit(pdo);
    pdo->Common.PnpState = HCD_PNP_ADDED;
    pdo->Common.DevicePower = PowerDeviceD0;
    pdo->Common.SystemPower = PowerSystemWorking;
    pdo->Controller = hc;
    pdo->Device = dev;
    /* This start's cancelled status, kept by the PDO itself so an orphan,
     * whose Controller is NULL, still encodes (HcdUrbOut). */
    pdo->CancelOut = hc->CancelOut;
    /* This start's policy for its requests when its device leaves. */
    pdo->UnplugAtOnce = hc->UnplugAtOnce;
    /* Selective suspend's slot: D0 asked and acted on; the rest of it zero
     * with the extension. */
    pdo->PwrWanted = XHCI_SUSP_D0;
    pdo->PwrState = XHCI_SUSP_D0;
    pdo->PwrSwitch = hc->Core->SuspOn;
    pdo->Serial = serial;
    pdo->Port = dev->Location;
    pdo->InstanceKey = XhciHubInstanceKey(dev->Port, dev->Route);
    pdo->RootPort = dev->Port;
    pdo->Route = dev->Route;
    pdo->Speed = dev->Speed;
    pdo->SpeedClass = HcdDeviceSpeedClass(hc->Core, dev);
    for (i = 0; i < sizeof(pdo->DeviceDesc); i++) {
        pdo->DeviceDesc[i] = dev->DeviceDesc[i];
    }
    pdo->SerialId[0] = 0;
    pdo->ReadSerialId[0] = 0;
    pdo->KeepSerialId[0] = 0;
    pdo->SerialUnread = (dev->SerialState == HCD_SERIAL_FAILED) ? 1 : 0;
    if (dev->SerialState == HCD_SERIAL_OK) {
        for (i = 0; i < sizeof(pdo->SerialId); i++) {
            pdo->SerialId[i] = dev->SerialId[i];
            pdo->ReadSerialId[i] = dev->SerialId[i];
            pdo->KeepSerialId[i] = dev->SerialId[i];
        }
    }
    pdo->Group = serial;
    pdo->ParentSerial = hcdPresentedParent(hc, dev, &onParentHub);
    pdo->Address = XhciHubPdoAddress(dev->Port, dev->Route, onParentHub);
    if (dev->Hub != NULL) {
        /* What the hub FDO's door answers, copied now so it never reads
         * the thread's hub object. A hub refused as too deep
         * was never described: no ports. */
        pdo->Hub = 1;
        pdo->HubUsb3 = dev->Hub->SpeedClass == XHCI_SPEED_SUPER;
        pdo->HubIndex = dev->Hub->Index;
        pdo->HubDesc = dev->Hub->Desc;
        pdo->HubBusPowered =
            (length >= 9 && (pdo->Config[7] & 0x40) == 0) ? 1UL : 0UL;
        pdo->HubMttCapable = pdo->DeviceDesc[6] == XHCI_HUB_PROTOCOL_MULTI_TT;
        pdo->HubMttOn = dev->Hub->Alternate == 1;
    }
    hcdXportDecide(hc, pdo, xportFlags);
    pdo->UsbdxStreams = (xportFlags & XHCI_XPORT_F_HC_STREAMS)
                            ? hc->UsbdxMaxStreams
                            : 0;

    obj->Flags |= DO_POWER_PAGABLE;
    obj->Flags &= ~DO_DEVICE_INITIALIZING;
    *made = pdo;
    return STATUS_SUCCESS;
}

/* ----------------------------------------------------------------------- */
/* Parents: the root hub, or a hub's own PDO                                */
/* ----------------------------------------------------------------------- */

/* The parent PDO - a hub's, or a composite device's - named
 * `serial`, on any of the three lists, or NULL once it is deleted.
 * PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static PHCD_DEVICE_PDO hcdHubFindLocked(PHCD_CONTROLLER hc, ULONG serial)
{
    PHCD_DEVICE_PDO pdo;

    for (pdo = hc->DevicePdos; pdo != NULL; pdo = pdo->Next) {
        if (HcdPdoIsParent(pdo) && pdo->Serial == serial) {
            return pdo;
        }
    }
    for (pdo = hc->GonePdos; pdo != NULL; pdo = pdo->Next) {
        if (HcdPdoIsParent(pdo) && pdo->Serial == serial) {
            return pdo;
        }
    }
    for (pdo = hc->RemovedPdos; pdo != NULL; pdo = pdo->Next) {
        if (HcdPdoIsParent(pdo) && pdo->Serial == serial) {
            return pdo;
        }
    }
    return NULL;
}

/*
 * Whether some hub PDO above `pdo` has left PnP's view, taking `pdo` with
 * it (the ancestor rule): reported missing,
 * removed by PnP (which removes a devnode's children first, so each child
 * has had its own REMOVE), on its way to deletion, or deleted already. A
 * gone PDO under such a parent is missing whichever relations answer looks
 * at it, since its parent's FDO answers nothing more. 0 for a child of the
 * root hub. PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static ULONG hcdAncestorGoneLocked(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    PHCD_DEVICE_PDO up;
    ULONG serial;
    ULONG depth;

    serial = pdo->ParentSerial;
    for (depth = 0; serial != 0 && depth <= HCD_MAX_HUBS; depth++) {
        up = hcdHubFindLocked(hc, serial);
        if (up == NULL || up->MissingReported || up->DeletePending ||
            up->Deleted || up->Common.PnpState == HCD_PNP_REMOVED) {
            return 1;
        }
        serial = up->ParentSerial;
    }
    return 0;
}

/*
 * IoInvalidateDeviceRelations for the parent a change of PDOs is presented
 * under: the root-hub PDO for serial 0, otherwise that hub's PDO - only when
 * PnP has started it (a START and no STOP or REMOVE since), because a PDO
 * PnP has not yet made a devnode of may not be named (a fatal PnP error on
 * NT), and PnP asks a hub FDO for its relations after it starts anyway.
 * Otherwise the root hub's relations are asked for, whose answer runs the
 * ancestor rule over every gone PDO. During the shutdown's stop on VMM
 * (ShutQuiet; design record 0060, section 18.3, question 1752) nothing is
 * asked, so that no relations work is queued while the system goes down;
 * each request held is counted. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes PdoListLock for the hub's lookup and lets
 * it go before IoInvalidateDeviceRelations.
 */
static VOID hcdInvalidateFor(PHCD_CONTROLLER hc, ULONG serial)
{
    PHCD_DEVICE_PDO hub;
    PDEVICE_OBJECT obj;
    KIRQL oldIrql;

    if (hc->ShutQuiet) {
        (VOID)InterlockedIncrement((PLONG)&hc->ShutQuietHeld);
        return;
    }
    obj = NULL;
    if (serial != 0) {
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
        for (hub = hc->DevicePdos; hub != NULL; hub = hub->Next) {
            if (HcdPdoIsParent(hub) && hub->Serial == serial) {
                break;
            }
        }
        if (hub != NULL && hub->Listed && hub->Reported && !hub->Deleted &&
            hub->Common.PnpState == HCD_PNP_STARTED) {
            obj = hub->Common.Self;
            ObReferenceObject(obj);
        }
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    }
    if (obj != NULL) {
        IoInvalidateDeviceRelations(obj, BusRelations);
        ObDereferenceObject(obj);
        return;
    }
    if (hc->RootHubPdo != NULL) {
        IoInvalidateDeviceRelations(hc->RootHubPdo, BusRelations);
    }
}

/* ----------------------------------------------------------------------- */
/* Dormant PDOs: kept across a controller stop PnP stopped them for         */
/* ----------------------------------------------------------------------- */

/* IRQL: no requirement of its own (it touches only its arguments). Takes no
 * lock. */
static ULONG hcdBytesEqual(const UCHAR *a, const UCHAR *b, ULONG n)
{
    ULONG i;

    for (i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

/* Whether PDO `old` stands for the same device as the freshly built `nu`,
 * its instance id aside (hcdDormantFindLocked weighs that): the device
 * descriptor, the (filtered) configuration, the function, the speed and
 * the transport decision, its instance form (Xport.OwnId) included. The
 * parent too - except a function's, which is its own group's composite
 * parent: the old one names the
 * dormant parent, which a revival keeps, the new one a parent never
 * listed, so the chains' first PDOs compare it for the group. PdoListLock
 * held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static ULONG hcdDormantSame(PHCD_DEVICE_PDO old, PHCD_DEVICE_PDO nu)
{
    return (old->Function || old->ParentSerial == nu->ParentSerial) &&
           old->Hub == nu->Hub && old->Composite == nu->Composite &&
           old->HubUsb3 == nu->HubUsb3 &&
           old->Function == nu->Function &&
           old->InterfaceMask == nu->InterfaceMask &&
           old->ConfigLength == nu->ConfigLength &&
           old->Speed == nu->Speed &&
           hcdBytesEqual(old->DeviceDesc, nu->DeviceDesc,
                         sizeof(old->DeviceDesc)) &&
           hcdBytesEqual(old->Config, nu->Config, old->ConfigLength) &&
           hcdBytesEqual((const UCHAR *)&old->Xport, (const UCHAR *)&nu->Xport,
                         sizeof(old->Xport));
}

/* One device's PDO group kept dormant, or not (HcdPdoDormantAll); `obj` its
 * first PDO. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes PdoListLock and lets it go before the
 * trace.
 */
static VOID hcdDormantKeep(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                           PDEVICE_OBJECT obj)
{
    PHCD_DEVICE_PDO first;
    PHCD_DEVICE_PDO pdo;
    PHCD_DEVICE_PDO up;
    KIRQL oldIrql;
    ULONG keep;

    first = (PHCD_DEVICE_PDO)obj->DeviceExtension;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    keep = 1;
    for (pdo = first; pdo != NULL; pdo = pdo->Sibling) {
        if (!pdo->Listed || pdo->Surprised || pdo->UrbsPending != 0 ||
            pdo->ParentLetGo) {
            /* Let go of with its hub's removed FDO (HcdDevicePdoLetGo):
             * PnP has no devnode to revive it into, and a revived let-go
             * PDO would wait for a cycle its hub's start may have asked
             * before the revival, and lost. Dropped, it is missing at once
             * and comes back as new PDOs, as a re-enabled hub needs. */
            keep = 0;
        } else if (pdo->RemoveReceived) {
            /* Disabled in Device Manager and still present (the WDM rule
             * keeps it listed). Behind a hub it is kept with its group and
             * revived still disabled: dropped, it would wait as gone for an
             * answer only its dormant hub's FDO could give, and that hub
             * cannot be enumerated again while a port below it waits - nor
             * may the PDO be taken for absent, since PnP still holds it
             * present. Under the root hub the root's own answer settles it.
             * A function's parent is its composite parent, dormant with it,
             * so a disabled function is kept as behind a hub; the parent
             * itself disabled under the root hub is not. */
            if (pdo->ParentSerial == 0) {
                keep = 0;
            }
        } else if (pdo->Common.PnpState != HCD_PNP_STOPPED) {
            keep = 0;
        }
    }
    /* Behind a hub, only under a hub PDO kept too, so a revived
     * hub is the parent its revived children name. */
    if (keep && first->ParentSerial != 0) {
        up = hcdHubFindLocked(hc, first->ParentSerial);
        if (up == NULL || !up->Listed || !up->Dormant) {
            keep = 0;
        }
    }
    if (keep) {
        for (pdo = first; pdo != NULL; pdo = pdo->Sibling) {
            pdo->Device = NULL;
            pdo->Handle = NULL;
            pdo->Dormant = 1;
            /* The SuperSpeed Function Wake arming does not survive the
             * device: the enum thread has exited, so nothing else writes
             * these. */
            pdo->FwArmed = 0;
            pdo->ArmNow = 0;
        }
        /* The core's presence word is the core's to clear, at the
         * absence notice its drop makes for every device still presented,
         * kept or not (contract 0.21, RdcuSvcDevDormantAll in rdcuhost.h);
         * this driver lets go of the record alone, so that notice finds no
         * PDO and answers 0. */
        (VOID)hcdDevPdoSetLocked(hc, dev, NULL);
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (keep) {
        XHCI_DBG_VALUE("hcd: stopped PDOs kept dormant, port", dev->Port);
    }
}

/*
 * The controller stops (HcdEnumDrop, the thread stopped): every device
 * whose PDOs PnP has all stopped - not removed, not surprise-removed, still
 * listed - keeps them listed with no device, Dormant, and lets go of them
 * (the record's entry cleared), so the drop that follows reports nothing
 * gone and leaves the port Empty for the restart's rescan; a kept group's
 * PDOs keep no record and no handle of it. A group not kept stays
 * presented, and the drop's absence notice withdraws it (RdcuSvcDevAbsent,
 * HcdPdoAbsent), as before the contract: its answer is 0 when nothing is
 * left to wait for, otherwise the group, whose PDOs hold the port until a
 * relations answer reports them missing; a kept device's notice answers 0
 * (contract 0.21: the core tells every device still presented absent at the
 * drop, kept or not, and clears its presence word then; design record 0060,
 * question 1561). Only on the controller's
 * orderly PnP STOP (StopPreserve). Windows 2000 onward remove the children
 * before a controller disable, so nothing goes dormant there, and a PnP
 * stop of the controller alone (a rebalance) leaves the children started,
 * which are dropped and reported gone. Matched by the instance
 * id the dormant PDOs answer, and descriptors (hcdDormantFindLocked): a
 * group named by its place by a device at that place, one named by its
 * serial id by a device with that id wherever it comes back; so two
 * identical units without a serial id swapped while disabled are taken for
 * each other. IRQL: PASSIVE_LEVEL.
 * The caller (RdcuSvcDevDormantAll) holds no spin lock; takes none itself
 * (hcdDormantKeep takes PdoListLock inside).
 */
VOID HcdPdoDormantAll(PHCD_CONTROLLER hc)
{
    PHCD_USB_DEVICE dev;
    PDEVICE_OBJECT obj;
    ULONG tier;
    ULONG i;

    /* Tier by tier from the root ports: every hub is decided
     * before the devices behind it. */
    for (tier = 0; tier <= XHCI_TOPO_MAX_TIER + 1UL; tier++) {
        for (i = 1; i <= XHCI_MAX_SLOTS; i++) {
            dev = hc->Core->SlotDevice[i];
            obj = HcdDevicePdoOf(dev);
            if (obj == NULL) {
                continue;
            }
            if (dev->Tier == tier ||
                (tier == XHCI_TOPO_MAX_TIER + 1UL && dev->Tier > tier)) {
                hcdDormantKeep(hc, dev, obj);
            }
        }
    }
}

/* Every dormant PDO of `group` when that is not 0 (`place` then unread),
 * else of the group named by the place of the new PDO `place` - its
 * instance key under its parent (XhciFuncRetireByPlace: a group named by a
 * serial id is not its place's, and the key alone names no hub)
 * - unlisted onto GonePdos, its siblings with it, for the next relations
 * answer to report missing. Returns how many. PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static ULONG hcdDormantRetireLocked(PHCD_CONTROLLER hc,
                                   PHCD_DEVICE_PDO place, ULONG group)
{
    PHCD_DEVICE_PDO *at;
    PHCD_DEVICE_PDO pdo;
    ULONG n;

    n = 0;
    at = &hc->DevicePdos;
    while (*at != NULL) {
        pdo = *at;
        if (!pdo->Dormant ||
            (group != 0 ? pdo->Group != group
                        : !XhciFuncRetireByPlace(pdo->SerialId,
                                                 pdo->InstanceKey,
                                                 pdo->ParentSerial,
                                                 place->InstanceKey,
                                                 place->ParentSerial))) {
            at = &pdo->Next;
            continue;
        }
        *at = pdo->Next;
        pdo->Dormant = 0;
        pdo->Listed = 0;
        pdo->Sibling = NULL;
        pdo->Next = hc->GonePdos;
        hc->GonePdos = pdo;
        n++;
    }
    /* A dormant group behind a hub whose own dormant PDO has just gone
     * goes with it: no device can revive it under a parent PnP is
     * removing. Repeated for each tier below. A composite's functions are
     * retired with their parent this way when they are not of the group
     * retired above. */
    for (;;) {
        at = &hc->DevicePdos;
        while (*at != NULL) {
            pdo = *at;
            if (pdo->Dormant && pdo->ParentSerial != 0) {
                PHCD_DEVICE_PDO up;

                for (up = hc->DevicePdos; up != NULL; up = up->Next) {
                    if (HcdPdoIsParent(up) &&
                        up->Serial == pdo->ParentSerial) {
                        break;
                    }
                }
                if (up == NULL) {
                    break;
                }
            }
            at = &pdo->Next;
        }
        if (*at == NULL) {
            break;
        }
        pdo = *at;
        *at = pdo->Next;
        pdo->Dormant = 0;
        pdo->Listed = 0;
        pdo->Sibling = NULL;
        pdo->Next = hc->GonePdos;
        hc->GonePdos = pdo;
        n++;
    }
    return n;
}

static ULONG hcdCarriedLocked(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo);

/*
 * IRQL: no requirement of its own (it touches only its arguments). Takes no
 * lock: the descriptor copies it compares are final once the PDOs are made.
 */
static ULONG hcdSameVidPid(PHCD_DEVICE_PDO a, PHCD_DEVICE_PDO b)
{
    return hcdBytesEqual(a->DeviceDesc + 8, b->DeviceDesc + 8, 4);
}

/* Whether a listed PDO of `hc` of `pdo`'s vendor and product id carries
 * its serial id, case aside (XhciFuncSerialSame) - a dormant one only when
 * `dormantToo`. One already unlisted - gone, its missing report or its
 * REMOVE pending - does not count, as usbhub's check counts only its
 * ports' present devices: a device moved from one port to another keeps
 * its id even when the move beats PnP's next relations query. `hc`'s
 * PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static ULONG hcdSerialTakenLocked(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo,
                                  ULONG dormantToo)
{
    PHCD_DEVICE_PDO other;

    /* A group's first PDO holds its serial id: a function's
     * ParentSerial names its own composite parent, new at each plug, so a
     * function compared under "another parent" below would take every
     * quickly moved composite device for a duplicate. */
    for (other = hc->DevicePdos; other != NULL; other = other->Next) {
        if (other->Group != other->Serial || !hcdSameVidPid(other, pdo) ||
            !XhciFuncSerialSame(other->SerialId, pdo->SerialId)) {
            continue;
        }
        /* A dormant PDO under another parent can never be revived by this
         * device (hcdDormantSame), and PnP holds it present. */
        if (dormantToo || !other->Dormant ||
            other->ParentSerial != pdo->ParentSerial) {
            return 1;
        }
    }
    /* Under another parent, a gone PDO PnP has not yet been told is
     * missing holds the id too: the parent that will report it absent is
     * not the one that reports the newcomer, so the two answers could
     * present one instance id twice. Under the same parent one answer does
     * both, as the move between root ports above relies on - but not for a
     * PDO carried while stopped, which that answer carries too. */
    for (other = hc->GonePdos; other != NULL; other = other->Next) {
        if (!other->MissingReported && other->Group == other->Serial &&
            (other->ParentSerial != pdo->ParentSerial ||
             hcdCarriedLocked(hc, other)) &&
            hcdSameVidPid(other, pdo) &&
            XhciFuncSerialSame(other->SerialId, pdo->SerialId)) {
            return 1;
        }
    }
    return 0;
}

/*
 * The serial ids' reach is the machine, not one root hub: an instance id
 * with UniqueID TRUE names one devnode wherever its parent is. Every
 * controller of this driver is linked here, from AddDevice to its remove,
 * through SerialNext under hcdSerialLock. The order is hcdSerialLock, then
 * one PdoListLock at a time (another controller's in
 * hcdSerialTakenElsewhere, released before this controller's is taken in
 * hcdDormantRevive, at the listing and at the text reads' preview), or
 * the controller lock inside
 * hcdXportRefusal; hcdSerialLock is never taken under either.
 */
static KSPIN_LOCK hcdSerialLock;
static PHCD_CONTROLLER hcdSerialControllers;

/* IRQL: PASSIVE_LEVEL (DriverEntry).
 * Takes no lock; it initialises hcdSerialLock.
 */
VOID HcdSerialInit(VOID)
{
    KeInitializeSpinLock(&hcdSerialLock);
    hcdSerialControllers = NULL;
}

/* IRQL: PASSIVE_LEVEL (AddDevice), its PdoListLock initialised.
 * The caller holds no spin lock; takes hcdSerialLock and lets it go.
 */
VOID HcdSerialControllerAdd(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

    KeAcquireSpinLock(&hcdSerialLock, &oldIrql);
    hc->SerialNext = hcdSerialControllers;
    hcdSerialControllers = hc;
    KeReleaseSpinLock(&hcdSerialLock, oldIrql);
}

/* IRQL: PASSIVE_LEVEL (the controller's remove, before its deletion).
 * The caller holds no spin lock; takes hcdSerialLock and lets it go.
 */
VOID HcdSerialControllerRemove(PHCD_CONTROLLER hc)
{
    PHCD_CONTROLLER *at;
    KIRQL oldIrql;

    KeAcquireSpinLock(&hcdSerialLock, &oldIrql);
    for (at = &hcdSerialControllers; *at != NULL; at = &(*at)->SerialNext) {
        if (*at == hc) {
            *at = hc->SerialNext;
            break;
        }
    }
    hc->SerialNext = NULL;
    KeReleaseSpinLock(&hcdSerialLock, oldIrql);
}

/* Whether a PDO of another controller carries `pdo`'s serial id for its
 * vendor and product id while PnP still holds it as present: listed,
 * present or dormant, or gone and not yet omitted from a relations answer.
 * Another root hub's answer is
 * not ordered with this one's, so a device moved between controllers
 * faster than that answer takes the location form for that plug rather
 * than reuse an instance id PnP may still see present. hcdSerialLock
 * held, no PdoListLock.
 * IRQL: DISPATCH_LEVEL (hcdSerialLock's, a spin lock the caller holds).
 */
static ULONG hcdSerialTakenElsewhere(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER other;
    PHCD_DEVICE_PDO gone;
    KIRQL oldIrql;
    ULONG taken;

    taken = 0;
    for (other = hcdSerialControllers; other != NULL && !taken;
         other = other->SerialNext) {
        if (other == hc) {
            continue;
        }
        KeAcquireSpinLock(&other->PdoListLock, &oldIrql);
        taken = hcdSerialTakenLocked(other, pdo, 1);
        for (gone = other->GonePdos; gone != NULL && !taken;
             gone = gone->Next) {
            if (gone->Reported && !gone->MissingReported &&
                hcdSameVidPid(gone, pdo) &&
                XhciFuncSerialSame(gone->SerialId, pdo->SerialId)) {
                taken = 1;
            }
        }
        KeReleaseSpinLock(&other->PdoListLock, oldIrql);
    }
    return taken;
}

/*
 * A twin of `dev` among `other`'s listed PDO groups, present or dormant, for
 * the keep of a Bulk-Only drive across a resume that re-initializes the
 * controller, which holds a drive only by a serial no other device
 * shares: the same vendor and
 * product id and the same serial, as its device record read it at this
 * enumeration (SerialId, which the duplicate rule never empties and a
 * revival does not leave stale) or as its PDO kept it (KeepSerialId,
 * refreshed at each revival) -
 * either source counts. `other`'s PdoListLock held, which keeps a record
 * its PDO names alive.
 * IRQL: DISPATCH_LEVEL (the spin locks the caller holds).
 */
static ULONG hcdSerialTwinLocked(PHCD_CONTROLLER other, PHCD_USB_DEVICE dev)
{
    PHCD_DEVICE_PDO pdo;
    PHCD_USB_DEVICE holder;

    for (pdo = other->DevicePdos; pdo != NULL; pdo = pdo->Next) {
        if (pdo->Group != pdo->Serial) {
            continue;
        }
        holder = pdo->Device;
        if (holder == dev) {
            continue;
        }
        /* Either source counts, so neither a record mid-reread (its
         * SerialId emptied by HcdThreadSameIdentity's read) nor a PDO
         * whose serial was unread at its creation hides a twin. */
        if (holder != NULL && holder->SerialState == HCD_SERIAL_OK &&
            hcdBytesEqual(holder->DeviceDesc + 8, dev->DeviceDesc + 8, 4) &&
            XhciFuncSerialSame(holder->SerialId, dev->SerialId)) {
            return 1;
        }
        if ((holder != NULL || pdo->Dormant) &&
            hcdBytesEqual(pdo->DeviceDesc + 8, dev->DeviceDesc + 8, 4) &&
            XhciFuncSerialSame(pdo->KeepSerialId, dev->SerialId)) {
            return 1;
        }
    }
    return 0;
}

/*
 * Whether no listed PDO group of any controller of this driver carries
 * `dev`'s vendor id, product id and serial id: 1 when none does. IRQL: <=
 * DISPATCH_LEVEL on entry, DISPATCH_LEVEL on return. The caller holds no
 * spin lock; takes hcdSerialLock and leaves it held (the IRQL it found goes
 * to *serialIrql, for HcdSerialUnhold), taking each controller's PdoListLock
 * inside it in turn and letting it go.
 */
ULONG HcdSerialHold(PHCD_USB_DEVICE dev, PKIRQL serialIrql)
{
    PHCD_CONTROLLER other;
    KIRQL oldIrql;
    ULONG twin;

    twin = 0;
    KeAcquireSpinLock(&hcdSerialLock, serialIrql);
    for (other = hcdSerialControllers; other != NULL && !twin;
         other = other->SerialNext) {
        KeAcquireSpinLock(&other->PdoListLock, &oldIrql);
        twin = hcdSerialTwinLocked(other, dev);
        KeReleaseSpinLock(&other->PdoListLock, oldIrql);
    }
    return twin ? 0UL : 1UL;
}

/*
 * Lets go of the lock HcdSerialHold left held. IRQL: DISPATCH_LEVEL on
 * entry, serialIrql on return. The caller holds hcdSerialLock; takes no
 * lock.
 */
VOID HcdSerialUnhold(KIRQL serialIrql)
{
    KeReleaseSpinLock(&hcdSerialLock, serialIrql);
}

/*
 * Whether HcdSerialHold finds no twin, the hold let go at once. IRQL: <=
 * DISPATCH_LEVEL. The caller holds no spin lock; takes hcdSerialLock (and
 * the PdoListLocks inside it) and lets them go.
 */
ULONG HcdSerialUnique(PHCD_USB_DEVICE dev)
{
    KIRQL serialIrql;
    ULONG unique;

    unique = HcdSerialHold(dev, &serialIrql);
    HcdSerialUnhold(serialIrql);
    return unique;
}

/*
 * Design record 0058, section 3, step 4: each device PDO keeps the children
 * the PnP manager's own BusRelations request carried past it, so that the
 * system disk's PDO can be shown to be a child of exactly one of this
 * driver's devices by its identity. A list is published and dropped under
 * hcdSerialLock, then the PDO's controller's PdoListLock (the order above),
 * so no list appears, changes or goes while HcdUstorMatchAll holds
 * hcdSerialLock. Allocation, references and their release are made with no
 * spin lock held. The generation is image-wide: a list kept again is never
 * taken for the one it replaced.
 */
static LONG hcdUstorGeneration;

/* `pdo`'s list swapped for `list` (NULL for none), under the two locks; the
 * list it held handed back for release. IRQL: <= DISPATCH_LEVEL; the
 * caller holds no spin lock; takes hcdSerialLock, then the PDO's
 * controller's PdoListLock, and lets both go. */
static VOID hcdUstorListSwap(PHCD_DEVICE_PDO pdo, PDEVICE_OBJECT *list,
                             ULONG count, PDEVICE_OBJECT **oldList,
                             PULONG oldCount)
{
    PHCD_CONTROLLER hc;
    KIRQL serialIrql;
    KIRQL oldIrql;

    KeAcquireSpinLock(&hcdSerialLock, &serialIrql);
    hc = pdo->Controller;
    if (hc != NULL) {
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    }
    *oldList = pdo->UstorList;
    *oldCount = pdo->UstorCount;
    pdo->UstorList = list;
    pdo->UstorCount = (list != NULL) ? count : 0;
    pdo->UstorGeneration =
        (list != NULL) ? (ULONG)InterlockedIncrement(&hcdUstorGeneration) : 0;
    if (hc != NULL) {
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    }
    KeReleaseSpinLock(&hcdSerialLock, serialIrql);
}

/* A list given back: each reference released, the array freed. IRQL:
 * PASSIVE_LEVEL, no spin lock held. */
static VOID hcdUstorListRelease(PDEVICE_OBJECT *list, ULONG count)
{
    ULONG i;

    if (list == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        if (list[i] != NULL) {
            ObDereferenceObject(list[i]);
        }
    }
    HcdPoolFree(list);
}

/* `pdo`'s list dropped, if any. IRQL: PASSIVE_LEVEL (its PnP IRPs, its
 * deletion); no spin lock held; takes hcdSerialLock and the PdoListLock. */
VOID HcdUstorListDrop(PHCD_DEVICE_PDO pdo)
{
    PDEVICE_OBJECT *old;
    ULONG oldCount;

    if (pdo->UstorList == NULL) {
        return;
    }
    hcdUstorListSwap(pdo, NULL, 0, &old, &oldCount);
    hcdUstorListRelease(old, oldCount);
#if defined(XHCI_FLAVOUR_QEMU)
    XHCI_DBG_VALUE("ustor: list dropped, count", oldCount);
#endif
}

/* IRP_MN_QUERY_DEVICE_RELATIONS (BusRelations) at a device PDO, as it
 * arrived: a success status and a non-null list of 1 to
 * RDCU_USTOR_LIST_MAX objects is copied and kept; anything else drops what
 * was kept. The IRP itself is not touched. On NT while design record 0058
 * applies (HcdUstorSystemFits). IRQL: PASSIVE_LEVEL (PnP); the caller
 * holds no spin lock; takes the two locks through hcdUstorListSwap. */
static VOID hcdUstorListKeep(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    PDEVICE_RELATIONS rel;
    PDEVICE_OBJECT *list;
    PDEVICE_OBJECT *old;
    ULONG oldCount;
    ULONG count;
    ULONG i;

    if (!HcdUstorSystemFits()) {
        return;
    }
    /* Information is a relations list only when the status is a success:
     * not read otherwise. */
    rel = NULL;
    count = 0;
    if (NT_SUCCESS(irp->IoStatus.Status)) {
        rel = (PDEVICE_RELATIONS)irp->IoStatus.Information;
        count = (rel != NULL) ? rel->Count : 0;
    }
    list = NULL;
    if (RdcuUstorListKept(NT_SUCCESS(irp->IoStatus.Status) ? 1UL : 0UL,
                          (rel != NULL) ? 1UL : 0UL, count)) {
        list = (PDEVICE_OBJECT *)HcdPoolAlloc(count * sizeof(PDEVICE_OBJECT));
        if (list != NULL) {
            for (i = 0; i < count; i++) {
                list[i] = rel->Objects[i];
                if (list[i] != NULL) {
                    ObReferenceObject(list[i]);
                }
            }
        }
    }
#if defined(XHCI_FLAVOUR_QEMU)
    XHCI_DBG_VALUE("ustor: BusRelations at a device PDO, status",
                   irp->IoStatus.Status);
    XHCI_DBG_VALUE("ustor: its count (kept when the list is)", count);
    XHCI_DBG_VALUE("ustor: list kept", (list != NULL) ? 1UL : 0UL);
#endif
    if (list == NULL && pdo->UstorList == NULL) {
        return;
    }
    hcdUstorListSwap(pdo, list, count, &old, &oldCount);
    hcdUstorListRelease(old, oldCount);
}

/* The match of `target` (compared, never followed) over every controller's
 * listed device PDOs, `match` a RDCU_USTOR_MATCH. IRQL: PASSIVE_LEVEL (the
 * look); no spin lock held at entry; holds hcdSerialLock throughout and
 * each PdoListLock in turn inside it. */
VOID HcdUstorMatchAll(PDEVICE_OBJECT target, PVOID match)
{
    RDCU_USTOR_MATCH *m;
    RDCU_USTOR_OWNER o;
    PHCD_CONTROLLER hc;
    PHCD_DEVICE_PDO pdo;
    KIRQL serialIrql;
    KIRQL oldIrql;

    m = (RDCU_USTOR_MATCH *)match;
    RdcuUstorMatchInit(m);
    KeAcquireSpinLock(&hcdSerialLock, &serialIrql);
    for (hc = hcdSerialControllers; hc != NULL; hc = hc->SerialNext) {
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
        for (pdo = hc->DevicePdos; pdo != NULL; pdo = pdo->Next) {
            o.Listed = pdo->Listed;
            o.PnpStarted = pdo->PnpStarted;
            o.RemoveReceived = pdo->RemoveReceived;
            o.Surprised = pdo->Surprised;
            o.Closing = pdo->Closing;
            o.Deleted = pdo->Deleted;
            o.Dormant = pdo->Dormant;
            o.Ghost = pdo->Ghost;
            o.Generation = pdo->UstorGeneration;
            o.Count = pdo->UstorCount;
            o.Objects = (const void * const *)pdo->UstorList;
            o.Self = pdo->Common.Self;
            RdcuUstorMatchStep(m, &o, target);
        }
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    }
    KeReleaseSpinLock(&hcdSerialLock, serialIrql);
}

/*
 * Identity across a re-enumeration: a device serial-named at a root port is
 * not renamed there by a read that fails, since a changed instance id makes
 * a new devnode (XP keeps a network adapter's TCP/IP settings under its
 * devnode, so the new one comes up with DHCP). Every listing or revival
 * writes the identity it answers to the log - the location, the read's
 * outcome (HCD_SERIAL_*), whether a duplicate cleared the serial id, and
 * the form - and, for a
 * non-hub group of a device attached directly to a root port or to a
 * hub's port, its place's record (HcdIdPlace, taken behind a hub): the
 * ids and whether `first`, the group's effective first PDO, answers the
 * serial form. Any group listed there, a hub's included, clears the
 * place's deferral latch (a hub's listing takes no entry of its own).
 * Thread only, after the locks are let go; `first` is listed.
 * IRQL: PASSIVE_LEVEL (the thread).
 */
static VOID hcdIdRemember(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                          PHCD_DEVICE_PDO first, ULONG duplicate)
{
    PXHCI_ID_PLACE place;
    PHCD_PORT p;
    ULONG serial;

    serial = (first->SerialId[0] != 0) ? 1UL : 0UL;
    XhciLogNote(&hc->Core->Hc, "id.form",
                (dev->Location << 16) | ((dev->SerialState & 0xFFUL) << 8) |
                    ((duplicate ? 1UL : 0UL) << 4) | serial);
    if (dev->Location == 0 || dev->Location > HCD_PORT_COUNT) {
        return;
    }
    p = &hc->Core->Ports[dev->Location - 1];
    if (p->Device != dev) {
        return;
    }
    place = HcdIdPlace(hc->Core, p, first->Hub ? 0UL : 1UL);
    if (place == NULL) {
        return;
    }
    /* Any listing at the place ends a bypass, a hub's too; only a non-hub
     * group is remembered. */
    place->Latch = XHCI_FUNC_LATCH_NONE;
    if (!first->Hub) {
        place->VidPid = HcdDeviceVidPid(dev);
        place->Serial = serial;
    }
}

/* A device left on the location form because its serial id was taken:
 * counted and traced once the locks are let go.
 * IRQL: PASSIVE_LEVEL (the thread).
 */
static VOID hcdSerialDuplicateCount(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                                    ULONG duplicate)
{
    if (duplicate) {
        hc->SerialIdsDuplicate++;
        XHCI_DBG_VALUE("hcd: serial already in use, location id, port",
                       dev->Port);
    }
}

/* Every dormant group of `first`'s vendor and product id and serial id,
 * case aside, retired as hcdDormantRetireLocked retires one (its device
 * came back and did not revive it). PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static VOID hcdDormantRetireSerialLocked(PHCD_CONTROLLER hc,
                                         PHCD_DEVICE_PDO first)
{
    PHCD_DEVICE_PDO old;

    if (first->SerialId[0] == 0) {
        return;
    }
    do {
        for (old = hc->DevicePdos; old != NULL; old = old->Next) {
            if (old->Dormant && hcdSameVidPid(old, first) &&
                XhciFuncSerialSame(old->SerialId, first->SerialId)) {
                break;
            }
        }
        if (old != NULL) {
            (VOID)hcdDormantRetireLocked(hc, NULL, old->Group);
        }
    } while (old != NULL);
}

/* The dormant group, by its first PDO, that the device built as `first`
 * revives: every PDO matching the dormant one in the same position, and
 * the group named by `first`'s place (`byPlace`: a group without a serial
 * id whose device read the same serial id as `first`, or none, so a unit
 * on the location form for a duplicate keeps its own and never takes a
 * different unit's; when every read of `first`'s failed its serial
 * is unknown, not different, and the place and descriptors decide;
 * likewise when every read of the group's failed and `first` answers the
 * location form too; XhciFuncReviveByPlace) or by
 * `first`'s serial id, exactly. `asLocation`: by place as if `first`
 * answered the location form, as it does once a duplicate's serial id is
 * cleared. NULL for none. PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static PHCD_DEVICE_PDO hcdDormantFindLocked(PHCD_CONTROLLER hc,
                                            PHCD_DEVICE_PDO first,
                                            ULONG byPlace, ULONG asLocation)
{
    PHCD_DEVICE_PDO old;
    PHCD_DEVICE_PDO a;
    PHCD_DEVICE_PDO b;
    ULONG same;

    for (old = hc->DevicePdos; old != NULL; old = old->Next) {
        if (!old->Dormant || old->Group != old->Serial) {
            continue;
        }
        if (byPlace ? (old->InstanceKey != first->InstanceKey ||
                       !XhciFuncReviveByPlace(old->SerialId,
                                              old->ReadSerialId,
                                              old->SerialUnread,
                                              first->ReadSerialId,
                                              first->SerialUnread,
                                              asLocation ||
                                                  first->SerialId[0] == 0))
                    : !XhciFuncReviveBySerial(old->SerialId,
                                              first->SerialId)) {
            continue;
        }
        same = 1;
        for (a = old, b = first; a != NULL || b != NULL;
             a = a->Sibling, b = b->Sibling) {
            if (a == NULL || b == NULL || !a->Dormant || a->IdleQuarantined ||
                !hcdDormantSame(a, b)) {
                same = 0;
                break;
            }
        }
        if (same) {
            return old;
        }
    }
    return NULL;
}

/* hcdDormantRevive's choice, changing nothing: the dormant group `first`
 * revives, or NULL; *clear set when `first`'s serial id is a duplicate
 * (`takenElsewhere`, or a present PDO of this controller carries it) and
 * is to be cleared, whether or not a group is then found on the location
 * form. Also the preview HcdPdoPresent takes before its text reads.
 * PdoListLock held, under hcdSerialLock for `takenElsewhere` to hold.
 * IRQL: DISPATCH_LEVEL (the spin locks the caller holds).
 */
static PHCD_DEVICE_PDO hcdDormantChooseLocked(PHCD_CONTROLLER hc,
                                              PHCD_DEVICE_PDO first,
                                              ULONG takenElsewhere,
                                              PULONG clear)
{
    PHCD_DEVICE_PDO old;

    *clear = 0;
    old = hcdDormantFindLocked(hc, first, 1, 0);
    if (old == NULL && !takenElsewhere) {
        old = hcdDormantFindLocked(hc, first, 0, 0);
    }
    if (old == NULL && first->SerialId[0] != 0 &&
        (takenElsewhere || hcdSerialTakenLocked(hc, first, 0))) {
        *clear = 1;
        /* On the location form: a group at this place whose own reads
         * failed answers the same id. */
        old = hcdDormantFindLocked(hc, first, 1, 1);
    }
    return old;
}

/*
 * The instance id a device built as `first` (its PDOs not listed) will
 * answer, and the dormant group it revives, decided in one hold of
 * PdoListLock under hcdSerialLock. A dormant group named by
 * this place comes first - it is what PnP kept here, and a group a
 * duplicate or a failed read left on the location form keeps that form -
 * then one named by this device's serial id, wherever it was; the serial
 * id is not looked for when another controller carries it
 * (`takenElsewhere`). With no revival, a serial id another controller or
 * a present PDO of this one carries is cleared from every new PDO, which
 * then answer the location form (*duplicate set); a dormant group with it
 * is not a holder, and is retired at the listing. When a group is found,
 * it gets the device back - the record's entry names it, each PDO names the record,
 * its handle, this presentation's generation, its new port object and its
 * place, as the new PDOs carry them - and 1 is returned for the caller to
 * delete the new ones; the instance id each answers is unchanged. Thread
 * only, hcdSerialLock held.
 * IRQL: DISPATCH_LEVEL on entry (hcdSerialLock's, a spin lock the caller
 * holds).
 */
static ULONG hcdDormantRevive(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev,
                              PHCD_DEVICE_PDO first, ULONG takenElsewhere,
                              PULONG duplicate)
{
    PHCD_DEVICE_PDO old;
    PHCD_DEVICE_PDO a;
    PHCD_DEVICE_PDO b;
    KIRQL oldIrql;
    ULONG clear;
    ULONG same;
    ULONG k;

    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    old = hcdDormantChooseLocked(hc, first, takenElsewhere, &clear);
    if (clear) {
        for (a = first; a != NULL; a = a->Sibling) {
            a->SerialId[0] = 0;
        }
        *duplicate = 1;
    }
    /* No entry for the record (never, by the table's size): no revival,
     * and the listing that follows fails the same way. */
    same = (old != NULL) && hcdDevPdoSetLocked(hc, dev, old->Common.Self);
    if (same) {
        for (a = old, b = first; a != NULL && b != NULL;
             a = a->Sibling, b = b->Sibling) {
            a->Device = dev;
            a->Handle = b->Handle;
            /* The generation is taken again: the core names this
             * presentation by it, not the one before the stop. */
            a->Generation = b->Generation;
            /* The twin check's serial is the reviving device's as read,
             * whatever identity the group keeps. */
            if (dev->SerialState == HCD_SERIAL_OK) {
                for (k = 0; k < sizeof(a->KeepSerialId); k++) {
                    a->KeepSerialId[k] = dev->SerialId[k];
                }
            }
            a->Port = dev->Location;
            a->RootPort = dev->Port;
            a->Route = dev->Route;
            a->InstanceKey = b->InstanceKey;
            a->Address = b->Address;
            /* A revived hub's object may sit at another index now, its
             * ports at other locations. */
            a->HubIndex = b->HubIndex;
            a->HubDesc = b->HubDesc;
            a->HubMttOn = b->HubMttOn;
            /* Zero since hcdDormantKeep; made so again rather than trusted,
             * so a revived PDO never carries an old device's arm into the
             * new one. */
            a->FwArmed = 0;
            a->ArmNow = 0;
            /* The start that revives it decides its URBs' cancelled status
             * from here on. */
            a->CancelOut = hc->CancelOut;
            /* And the policy for its requests when its device
             * leaves. A dormant PDO has none pending (hcdDormantKeep) and
             * was never reported, so no mark is reset here. */
            a->UnplugAtOnce = hc->UnplugAtOnce;
            a->Dormant = 0;
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    return same;
}

/* The parent `pdo`'s group is presented under: its first PDO's. A
 * function's own ParentSerial names its composite parent, which
 * a retirement of the group takes away with it, so the answer that reports
 * the group missing is the first PDO's parent's. PdoListLock held, before
 * the group is retired (the first PDO is still listed). IRQL:
 * DISPATCH_LEVEL (the lock's). */
static ULONG hcdGroupParentLocked(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    PHCD_DEVICE_PDO head;

    if (pdo->Group == pdo->Serial) {
        return pdo->ParentSerial;
    }
    for (head = hc->DevicePdos; head != NULL; head = head->Next) {
        if (head->Serial == pdo->Group) {
            return head->ParentSerial;
        }
    }
    return pdo->ParentSerial;
}

/* REMOVE on a dormant PDO: its group reported gone. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes PdoListLock and lets it go before
 * hcdInvalidateFor.
 */
static VOID hcdDormantRemoved(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG retired;
    ULONG parent;

    hc = pdo->Controller;
    if (hc == NULL) {
        return;
    }
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    parent = hcdGroupParentLocked(hc, pdo);
    retired = pdo->Dormant ? hcdDormantRetireLocked(hc, NULL, pdo->Group) : 0;
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (retired != 0) {
        hcdInvalidateFor(hc, parent);
    }
}

#define HCD_DORMANT_WAIT_MS 10000UL

/*
 * START on a dormant PDO (Windows 98 SE and ME start the tree again right
 * after the root hub, before the restarted controller has rescanned): waits
 * up to HCD_DORMANT_WAIT_MS for the device to come back to it. If it does
 * not - unplugged meanwhile, or another device there - the group is
 * reported gone and the START is refused as any departed PDO's is. IRQL:
 * PASSIVE_LEVEL.
 * The caller holds no spin lock; the wait holds none; takes PdoListLock after it
 * and lets it go before hcdInvalidateFor.
 */
static VOID hcdDormantWait(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    KIRQL oldIrql;
    ULONG waited;
    ULONG retired;
    ULONG parent;

    hc = pdo->Controller;
    if (hc == NULL) {
        return;
    }
    HcdThreadWake(hc);
    for (waited = 0; waited < HCD_DORMANT_WAIT_MS && pdo->Dormant &&
                     pdo->Controller != NULL;
         waited += 50) {
        HcdRelativeMs(&due, 50);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    retired = 0;
    if (pdo->Controller == NULL) {
        /* Orphaned meanwhile: the parent's release settled it. */
        return;
    }
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    parent = hcdGroupParentLocked(hc, pdo);
    if (pdo->Dormant) {
        retired = hcdDormantRetireLocked(hc, NULL, pdo->Group);
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (retired != 0) {
        XHCI_DBG_VALUE("hcd: dormant PDO not revived, reported gone, port",
                       pdo->Port);
        hcdInvalidateFor(hc, parent);
    }
}

/* The transport inputs that are the controller's: whether it streams, the
 * force value and RdcUsbBulkOnlyOwnId, read at each PDO's creation so a
 * change takes effect at the next enumeration. Thread only.
 * IRQL: PASSIVE_LEVEL (the thread). The callers (HcdPdoPresent,
 * HcdPdoRefunction) hold no spin lock (the thread's power gate, an event, is
 * held across the work pass); takes no lock.
 */
static ULONG hcdXportFlags(PHCD_CONTROLLER hc)
{
    ULONG xportFlags;
    ULONG entries;

    xportFlags = 0;
    /* RdcUsbXhciStreamsOff: a listed controller reads as streamless here
     * and at OPEN_STREAMS alike. */
    entries = XhciStreamHcEntries(XhciQuirkStreamsHcc1(
        XhciQuirkOn(&hc->Core->Hc.Quirk, XHCI_QK_STREAMS_OFF),
        XhciBarReader(&hc->Core->Hc, XHCI_CAP_HCCPARAMS1)));
    if (entries != 0) {
        xportFlags |= XHCI_XPORT_F_HC_STREAMS;
    }
    /* What 0x49104B answers for STATIC_STREAMS on the PDOs this pass
     * creates (hcdPdoNew latches it). */
    hc->UsbdxMaxStreams = XhciUsbdxMaxStreams(entries);
    if (HcdCtlForceBulkOnly(hc)) {
        xportFlags |= XHCI_XPORT_F_FORCE_BOT;
    }
    if (HcdCtlBulkOnlyOwnId(hc)) {
        xportFlags |= XHCI_XPORT_F_BOT_OWN_ID;
    }
    return xportFlags;
}

/*
 * The PDO(s) for an enumerated device: one device PDO, or - for a device the
 * bus splits (xhci_func.c) - the device configured by the bus, its
 * composite-parent PDO and one function PDO per function beneath it, the
 * parent first on
 * the chain, all created before any is listed, listed in one hold of
 * PdoListLock, and announced by one relations invalidation of the parent's
 * own parent, so PnP meets them together. On a failure nothing is listed
 * and the port's machine fails; a device the bus already configured stays
 * so until the slot is disabled. Thread only (the bus's configure is a
 * thread control transfer), inside the contract's presentation upcall
 * (RdcuSvcDevPresent, rdcu_hcd_csvc.c; design record 0060, step W5), which
 * gives the device's handle and its presentation's generation. Answers
 * HCD_PRESENT_MADE, HCD_PRESENT_DEFERRED for a device sent back to USB 2.0
 * with no PDO, or HCD_PRESENT_FAILED; the core sets its presence word and
 * its group from the upcall's answer, so neither is written here.
 * IRQL: PASSIVE_LEVEL (the contract's work context). The caller holds no
 * spin lock (the controller thread's power gate, an event, is held across the
 * work pass that runs this). Takes hcdSerialLock and, inside it, the controller's PdoListLock,
 * and lets both go before it returns or deletes a PDO; hcdXportRefusal takes
 * the controller lock inside hcdSerialLock, as the lock order has it.
 */
ULONG HcdPdoPresent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev, RDCU_DEV *handle,
                    ULONG generation)
{
    XHCI_FUNC_SET set;
    HCD_TEXT_READ textRead;
    PHCD_DEVICE_PDO first;
    PHCD_DEVICE_PDO last;
    PHCD_DEVICE_PDO pdo;
    KIRQL oldIrql;
    KIRQL serialIrql;
    NTSTATUS status;
    ULONG outcome;
    ULONG indexes[XHCI_TEXT_PICKS];
    ULONG textFlags;
    ULONG picks;
    ULONG xportFlags;
    ULONG elsewhere;
    ULONG duplicate;
    ULONG skipText;
    ULONG clear;
    ULONG count;
    ULONG i;

    if (hc->RootHubPdo == NULL || !hc->Core->RootHubStarted ||
        dev->ConfigLength == 0 || dev->Config == NULL) {
        return HCD_PRESENT_FAILED;
    }
    /* The instance id's serial, before anything is configured; a read
     * that timed out leaves the device to the reset it requested. */
    if (!HcdDeviceReadSerial(hc->Core, dev)) {
        return HCD_PRESENT_FAILED;
    }
    /* A device that was serial-named at its root port is not renamed there
     * by a read that fails - read again in place, or no PDO
     * (rdcu_hcd_enum.c) - so it keeps its devnode and that devnode's
     * settings. Before anything is configured, so a composite device's
     * group goes as one. */
    if (HcdDeviceSerialDefer(hc->Core, dev) != HCD_SDEFER_GO) {
        return HCD_PRESENT_FAILED;
    }
    if (XhciFuncSplit(dev->DeviceDesc, dev->Config, dev->ConfigLength,
                      &set) != XHCI_FUNC_OK) {
        set.Count = 0;
    }
    if (set.Count != 0 && !HcdCfgParentConfigure(hc->Core, dev)) {
        XHCI_DBG_VALUE("hcd: split device not configured, port", dev->Port);
        return HCD_PRESENT_FAILED;
    }
    xportFlags = hcdXportFlags(hc);
    /* A split device's PDOs are its parent and then its functions:
     * position 0 the parent, position i the function i - 1. */
    count = (set.Count != 0) ? set.Count + 1 : 1;
    first = NULL;
    last = NULL;
    outcome = HCD_PRESENT_FAILED;
    textRead.LangidRead = 0;
    textRead.Langid = 0;
    for (i = 0; i < 8; i++) {
        textRead.Failed[i] = 0;
    }
    /* Windows 98 and ME keep the description in the ANSI devnode, made
     * from this text by a conversion this project has not read; ASCII
     * passes any. Under VMM alone (the platform answer, rdcuplat.h; design
     * record 0025, section 9.4). */
    textFlags = RdcuPlatIsVmm() ? XHCI_TEXT_FOLD_ASCII : 0;
    for (i = 0; i < count; i++) {
        status = hcdPdoNew(hc, dev,
                           (set.Count != 0 && i != 0) ? &set.Func[i - 1]
                                                      : NULL,
                           xportFlags, &pdo);
        if (!NT_SUCCESS(status)) {
            goto cleanup;
        }
        if (first == NULL) {
            first = pdo;
            pdo->Composite = (set.Count != 0) ? 1UL : 0UL;
        } else {
            /* A function: its parent is the group's own first PDO, the
             * composite parent, wherever that is presented. */
            pdo->Group = first->Group;
            pdo->ParentSerial = first->Serial;
            last->Sibling = pdo;
        }
        /* The device's handle and this presentation's generation, on
         * every PDO of the group, before any is listed. */
        pdo->Handle = handle;
        pdo->Generation = generation;
        last = pdo;
    }
    /* The silent install: every PDO's kind and transport are final here,
     * and none is listed yet. */
    for (pdo = first; pdo != NULL; pdo = pdo->Sibling) {
        hcdSilentDecide(hc, pdo);
    }
    /* Their names, read now, while the device is here - but not for a
     * hub, whose PDO answers a fixed name, nor for a
     * group set to revive a dormant one on Windows 98 SE or ME, which
     * keeps the name it had and deletes these: a read there costs time
     * against the dormant START's wait, and a timeout's reset would report
     * the device gone before its revival is tried. The revival's own
     * choice, taken now under the same locks and changing nothing, is a
     * preview only - the locks are let go for the reads - so the decision
     * below stays the one that counts: should a dormant group come or go
     * in between, the new PDOs answer "USB Device" for this plug, or the
     * reads ran for nothing; the identity is the decision's either
     * way. */
    skipText = first->Hub;
    if (!skipText) {
        KeAcquireSpinLock(&hcdSerialLock, &serialIrql);
        elsewhere = first->SerialId[0] != 0 &&
                    hcdSerialTakenElsewhere(hc, first);
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
        skipText = hcdDormantChooseLocked(hc, first, elsewhere,
                                          &clear) != NULL;
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
        KeReleaseSpinLock(&hcdSerialLock, serialIrql);
    }
    /* Each PDO's strings by its own function, none for a device PDO or a
     * composite parent, never by its place on the chain. */
    for (pdo = first; pdo != NULL && !skipText; pdo = pdo->Sibling) {
        picks = XhciFuncTextIndexes(dev->DeviceDesc,
                                    pdo->Function ? &pdo->Func : NULL,
                                    dev->Config, dev->ConfigLength, indexes);
        if (!HcdDeviceReadText(hc->Core, dev, indexes, picks, textFlags, &textRead,
                               pdo->Text)) {
            outcome = HCD_PRESENT_FAILED;
            goto cleanup;
        }
    }
    /* One hold of hcdSerialLock from the identity's choice to the listing,
     * so no other controller lists the same serial id in between. */
    duplicate = 0;
    KeAcquireSpinLock(&hcdSerialLock, &serialIrql);
    elsewhere = first->SerialId[0] != 0 && hcdSerialTakenElsewhere(hc, first);
    if (hcdDormantRevive(hc, dev, first, elsewhere, &duplicate)) {
        KeReleaseSpinLock(&hcdSerialLock, serialIrql);
        hcdSerialDuplicateCount(hc, dev, duplicate);
        hcdIdRemember(hc, dev,
                      (PHCD_DEVICE_PDO)HcdDevicePdoOf(dev)->DeviceExtension,
                      duplicate);
        /* The device came back to the PDOs PnP kept across the controller
         * stop: they are its own again, and the new ones, never listed,
         * go. Nothing changes in the relations. */
        while (first != NULL) {
            pdo = first;
            first = first->Sibling;
            hcdDeletePdo(pdo);
        }
        XHCI_DBG_VALUE("hcd: stopped PDOs revived, port", dev->Port);
        return HCD_PRESENT_MADE;
    }
    if (hcdXportRefusal(hc, dev, first)) {
        KeReleaseSpinLock(&hcdSerialLock, serialIrql);
        /* The hold is queued: the device stays enumerated, with
         * no PDO, until the hold service's PED write and disconnect on the
         * thread's next pass, whose identity read still finds it on its
         * port. Its PDOs were never listed, so PnP never saw them and they
         * go now; nothing is reported and then removed. Not a failure: the
         * port's machine waits in Present (rdcu_hcd_enum.c) for the hold
         * service, whose disconnect takes it from there like an unplug or
         * whose refusal brings it back here, refused in place.
         * HcdHoldRequestUsb2 set HoldAsked. The contract's deferred
         * success (RDCU_PRESENT_DEFERRED): the core leaves its presence
         * word clear, so its hold runs, and owes no absence notice. */
        XHCI_DBG_VALUE("hcd: sent back to USB 2.0, no PDO, port", dev->Port);
        outcome = HCD_PRESENT_DEFERRED;
        goto cleanup;
    }

    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    if (!hcdDevPdoSetLocked(hc, dev, first->Common.Self)) {
        /* No entry for the record (never, by the table's size): nothing
         * listed, a failure. */
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
        KeReleaseSpinLock(&hcdSerialLock, serialIrql);
        outcome = HCD_PRESENT_FAILED;
        goto cleanup;
    }
    /* A dormant group this device did not revive is reported gone in the
     * same hold, so the relations answer that brings the new PDOs omits
     * it: one named by this place - this key under this parent, so the
     * one parent invalidated below is the one whose answer omits it - or
     * one with the serial id these PDOs keep (hcdDormantRevive left it
     * only if no present PDO carries it, nor a dormant one under another
     * parent: hcdSerialTakenLocked).
     * A dormant group named by its serial is not retired for its old
     * place: its device may come back elsewhere, and if it does not, its
     * START's wait retires it (hcdDormantWait). */
    hcdDormantRetireLocked(hc, first, 0);
    hcdDormantRetireSerialLocked(hc, first);
    for (pdo = first; pdo != NULL; pdo = pdo->Sibling) {
        pdo->Next = hc->DevicePdos;
        hc->DevicePdos = pdo;
        pdo->Listed = 1;
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    KeReleaseSpinLock(&hcdSerialLock, serialIrql);
    hcdSerialDuplicateCount(hc, dev, duplicate);
    hcdIdRemember(hc, dev, first, duplicate);

    XHCI_DBG_VALUE("hcd: device PDOs created, port/count",
                   (dev->Port << 16) | count);
    if (first->Composite) {
        hc->Core->Counters.CompositeParents++;
        XHCI_DBG_VALUE("hcd: composite parent PDO, port/functions",
                       (dev->Port << 16) | set.Count);
    }
    /* Traced so a run can read the grouping off these: how real units
     * number their interfaces has not been read. */
    for (i = 0; i < set.Count; i++) {
        XHCI_DBG_VALUE("hcd: function PDO, port/MI",
                       (dev->Port << 16) | set.Func[i].FirstInterface);
        XHCI_DBG_VALUE("hcd: function PDO, interface mask",
                       set.Func[i].InterfaceMask);
        XHCI_DBG_VALUE("hcd: function PDO, class/subclass/protocol",
                       (set.Func[i].Class << 16) |
                           (set.Func[i].SubClass << 8) |
                           set.Func[i].Protocol);
    }
    hcdInvalidateFor(hc, first->ParentSerial);
    return HCD_PRESENT_MADE;

cleanup:
    while (first != NULL) {
        pdo = first;
        first = first->Sibling;
        hcdDeletePdo(pdo);
    }
    return outcome;
}

/*
 * The PDOs a report has just taken out of the relations, and asked PnP
 * about where it is to be asked, each referenced by the report: on 2000 and
 * later each is marked and its drain's holds claimed and completed, no lock
 * held, then its reference dropped. The containment is read under the
 * controller lock it is set under; the report runs on the controller
 * thread, where the containment also runs, or at the stop. In the qemu
 * flavour only, RdcUsbQemuStageFault bit 5 waits first, so a test can land
 * an abort, a cancel, a closing or a drain between the relations request
 * and the claim (bit 22 records an abort's horizon before it, and that
 * abort's release after the claim); and a PDO whose claim took or left
 * anything gets one trace line: its serial, then how many it claimed
 * DEVICE_GONE, claimed CANCELED and left held for its closing. IRQL:
 * PASSIVE_LEVEL.
 */
static VOID hcdGoneSweep(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO *told,
                         ULONG tells)
{
    LIST_ENTRY mine;
    KIRQL oldIrql;
    ULONG contained;
    ULONG claimed;
    ULONG left;
    ULONG done;
    ULONG i;
#if defined(XHCI_DBG_TRACE)
    ULONG w[4];
#endif
#if defined(XHCI_FLAVOUR_QEMU)
    LARGE_INTEGER due;

    if ((hc->StageOptions.QemuFault & HCD_STAGE_QEMU_ABORTFORCE) != 0) {
        for (i = 0; i < tells; i++) {
            HcdIoQemuHorizon(told[i]);
        }
    }
    if (tells != 0 && (hc->StageOptions.QemuFault & HCD_STAGE_QEMU_SWEEPGAP) != 0) {
        XhciLogNote(&hc->Core->Hc, "qemu.sweep.gap", told[0]->Serial);
        HCD_QEMU_URB_EVENT(NULL, HCD_QEMU_EV_SWEEP_GAP, told[0]->Serial);
        HcdRelativeMs(&due, (hc->StageOptions.QemuFault & HCD_STAGE_QEMU_SWEEPLONG) != 0
                                ? HCD_STAGE_QEMU_SWEEP_LONG_MS
                                : HCD_STAGE_QEMU_SWEEP_GAP_MS);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
#endif

    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    contained = hc->Core->Hc.Tol.Unreadable != 0 ? 1UL : 0UL;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    for (i = 0; i < tells; i++) {
        InitializeListHead(&mine);
        claimed = HcdIoGoneClaim(told[i], contained, &mine, &left);
        done = HcdIoGoneFinish(&mine);
#if defined(XHCI_DBG_TRACE)
        if (claimed != 0 || left != 0) {
            w[0] = told[i]->Serial;
            w[1] = (done >> 8) & 0xFFUL;
            w[2] = done & 0xFFUL;
            w[3] = left;
            XHCI_DBG_WORDS(
                "hcd: departed PDO reported: serial, gone, cancelled, left",
                w, 4);
        }
#endif
#if defined(XHCI_FLAVOUR_QEMU)
        if ((hc->StageOptions.QemuFault & HCD_STAGE_QEMU_ABORTFORCE) != 0) {
            (VOID)HcdIoParkedRelease(told[i], 1);
        }
#endif
        ObDereferenceObject(told[i]->Common.Self);
    }
}

/*
 * Takes `pdo` off the list at *head, if it is on it. IRQL: DISPATCH_LEVEL
 * (PdoListLock's, a spin lock the caller holds). The caller holds the
 * PdoListLock of the controller whose list *head is; takes no lock itself.
 */
static VOID hcdUnlinkLocked(PHCD_DEVICE_PDO *head, PHCD_DEVICE_PDO pdo)
{
    PHCD_DEVICE_PDO *at;

    for (at = head; *at != NULL; at = &(*at)->Next) {
        if (*at == pdo) {
            *at = pdo->Next;
            pdo->Next = NULL;
            return;
        }
    }
}

/*
 * The device left. Every PDO of it - one device PDO, or every function PDO
 * of a split device - leaves the relations in one hold of PdoListLock, so the
 * next relations answer omits them all together; a PDO PnP never saw is
 * deleted here and now. Returns 0 when nothing remains for the port to wait
 * for (no PDO, or every one deleted at once), otherwise the group serial
 * the port must wait on until the relations answer that omits them
 * (HcdPdoGroupHeld; the PortPdoRemoved bit only says when to look): the
 * ticket of the contract's absence notice (RdcuSvcDevAbsent,
 * rdcu_hcd_csvc.c; design record 0060, step W5), which the core keeps for
 * its wait. The device record goes with the slot; the PDOs keep nothing of
 * it, neither its record nor its handle; each keeps its generation. The
 * core clears its own presence word before it asks. Thread, or the stop.
 * IRQL: PASSIVE_LEVEL (the controller's work context, or the stop's). The
 * caller holds no spin lock; takes PdoListLock and lets it go before the
 * deletions, the relations request and the sweep.
 */
ULONG HcdPdoAbsent(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    PDEVICE_OBJECT obj;
    PHCD_DEVICE_PDO pdo;
    PHCD_DEVICE_PDO next;
    PHCD_DEVICE_PDO doomed;
    /* A split device's chain is its composite parent and up to
     * XHCI_FUNC_MAX functions. */
    HCD_SUSP_SETTLE settle[XHCI_FUNC_MAX + 1];
    /* The PDOs reported to PnP here, referenced across the sweep
     * (hcdGoneSweep). */
    PHCD_DEVICE_PDO told[XHCI_FUNC_MAX + 1];
    KIRQL oldIrql;
    ULONG tells;
    ULONG settles;
    ULONG waits;
    ULONG group;
    ULONG parent;
    ULONG carry;
    ULONG i;

    if (dev == NULL) {
        return 0;
    }
    /* Its class driver records said departed (rdcu_hcd_io.c), whether or
     * not a PDO is left to withdraw: a device kept dormant leaves none and
     * is told absent at the stop's drop (design record 0060, steps W4 and
     * W5; question 1561, answered by contract 0.21). */
    HcdIoTeleDeparted(hc, dev);
    obj = HcdDevicePdoOf(dev);
    if (obj == NULL) {
        return 0;
    }
    /* A containment's drop marks what it takes off the bus, on 98 SE and
     * ME alone, for the carry (hcdCarrySelfLocked): the platform answer
     * VMM (rdcuplat.h; design record 0025, section 9.4). */
    carry = (hc->Core->ContainDropping && RdcuPlatIsVmm())
                ? 1UL
                : 0UL;
    settles = 0;
    tells = 0;
    pdo = (PHCD_DEVICE_PDO)obj->DeviceExtension;
    group = pdo->Group;
    parent = pdo->ParentSerial;
    doomed = NULL;
    waits = 0;

    /* The chain is whole here: every PDO on it is still listed, and a
     * listed PDO is never deleted by its own REMOVE (hcdPdoRemoved); the
     * parent's release, the one other deleter, clears the record's entry
     * first. */
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    (VOID)hcdDevPdoSetLocked(hc, dev, NULL);
    for (; pdo != NULL; pdo = next) {
        next = pdo->Sibling;
        /* Selective suspend's slot settled at the unlink, never at a
         * REMOVE. */
        if (settles < XHCI_FUNC_MAX + 1 &&
            HcdSuspUnlinkLocked(hc, pdo, &settle[settles])) {
            settles++;
        }
        pdo->Sibling = NULL;
        hcdUnlinkLocked(&hc->DevicePdos, pdo);
        pdo->Listed = 0;
        pdo->Device = NULL;
        pdo->Handle = NULL;
        if (pdo->Reported && tells < XHCI_FUNC_MAX + 1) {
            /* Kept readable past this lock whatever PnP does meanwhile
             * (hcdDeletePdo's rule), for the sweep after the relations
             * request. */
            ObReferenceObject(pdo->Common.Self);
            told[tells++] = pdo;
        }
        if (!pdo->Reported) {
            pdo->Next = doomed;
            doomed = pdo;
        } else if (pdo->ParentLetGo || hcdAncestorGoneLocked(hc, pdo)) {
            /* Under a hub PnP has let go of: missing now, since no answer
             * of its parent's FDO can come first, and its port must not
             * wait for one. A PDO
             * let go of with its hub's removed FDO (HcdDevicePdoLetGo) is
             * one PnP has forgotten the same way. */
            pdo->MissingReported = 1;
            if (pdo->RemoveReceived) {
                pdo->DeletePending = 1;
                pdo->Next = hc->RemovedPdos;
                hc->RemovedPdos = pdo;
            } else {
                pdo->Next = hc->GonePdos;
                hc->GonePdos = pdo;
            }
        } else {
            pdo->Next = hc->GonePdos;
            hc->GonePdos = pdo;
            waits = 1;
            if (carry) {
                pdo->StopCarry = 1;
                hc->CarryArmed = 1;
            }
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    for (i = 0; i < settles; i++) {
        HcdSuspUnlinkFinish(hc, &settle[i]);
    }

    while (doomed != NULL) {
        pdo = doomed;
        doomed = pdo->Next;
        pdo->Next = NULL;
        hcdDeletePdo(pdo);
    }
    /* PnP is asked first, then the reported PDOs are marked and their
     * drain's holds completed, so no request of the departed device
     * completes before the relations request is issued. A PDO under a
     * parent PnP has let go of is missing to PnP without one. */
    if (waits) {
        hcdInvalidateFor(hc, parent);
    }
#if defined(XHCI_FLAVOUR_QEMU)
    /* RdcUsbQemuStageFault bits 20 and 21 (rdcu_hcd.h): an invalidation's
     * drop that has not drained this device yet drains it here, between
     * the relations request and the claim, as a drain on another processor
     * could land; HCRST has taken its slot. */
    if (tells != 0 && RdcuXhciStageDrainGap(hc->Ctl)) {
        HCD_QEMU_URB_EVENT(NULL, HCD_QEMU_EV_GAP_DRAIN, told[0]->Serial);
        (VOID)HcdIoDeviceDrain(hc->Core, dev);
    }
#endif
    hcdGoneSweep(hc, told, tells);
    return waits ? group : 0;
}

/* Whether any PDO of that group still holds its port: listed, or gone and
 * not yet reported missing (the lifecycle above; one reported missing, on
 * GonePdos or RemovedPdos, waits for its REMOVE without its port). A lone
 * device PDO's group is its own serial. 0 for serial 0. The inverse of the
 * contract's RdcuSvcDevAbsentDone for the absence's ticket
 * (rdcu_hcd_csvc.c). IRQL: <= DISPATCH_LEVEL. Takes PdoListLock and lets
 * it go; the caller holds no lock of the contract and not PdoListLock
 * (RdcuSvcDevAbsentDone's rule). */
ULONG HcdPdoGroupHeld(PHCD_CONTROLLER hc, ULONG serial)
{
    PHCD_DEVICE_PDO pdo;
    KIRQL oldIrql;
    ULONG found;

    if (serial == 0) {
        return 0;
    }
    found = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    for (pdo = hc->GonePdos; pdo != NULL && !found; pdo = pdo->Next) {
        found = pdo->Group == serial && !pdo->MissingReported;
    }
    for (pdo = hc->DevicePdos; pdo != NULL && !found; pdo = pdo->Next) {
        found = pdo->Group == serial;
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    return found;
}

/* Until no dispatch is inside the PDO's internal-IOCTL entry. IRQL:
 * PASSIVE_LEVEL.
 * The caller holds no spin lock; takes none.
 */
static VOID hcdWaitBusy(PHCD_DEVICE_PDO pdo)
{
    LARGE_INTEGER due;

    while (pdo->Busy != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}

/* The PDOs removed before this answer, already detached from RemovedPdos,
 * deleted: their removal passes are over (the lifecycle above). IRQL:
 * PASSIVE_LEVEL.
 * The caller holds no spin lock (the chain is detached); takes none itself.
 */
static VOID hcdDeleteChain(PHCD_DEVICE_PDO pdo)
{
    PHCD_DEVICE_PDO next;

    for (; pdo != NULL; pdo = next) {
        next = pdo->Next;
        pdo->Next = NULL;
        hcdWaitBusy(pdo);
        hcdDeletePdo(pdo);
    }
}

/*
 * ORPHANS ON WINDOWS 98. An orphan - a device PDO, or the root-hub PDO,
 * whose parent went first while it still awaited its REMOVE - has no
 * controller left to hold it for the next relations answer, so deleting it
 * inside its REMOVE would be the same use after free the lifecycle above
 * avoids for an attached PDO. On a system whose configuration manager may
 * send a removed PDO more IRPs (a WDM below 1.10: Windows 98 SE and ME) it
 * is retired to this driver-wide list instead and deleted at the next
 * BusRelations answer of any of this driver's controllers or root hubs - a
 * later pass, as the lifecycle's rule has it - or kept for good, a bounded
 * leak, when none comes. Windows 2000 and later send nothing after a
 * REMOVE, and there it is deleted at once, so the image can still unload.
 */
static KSPIN_LOCK hcdRetiredLock;
static PDEVICE_OBJECT hcdRetired;       /* linked through RetiredNext */
static ULONG hcdRetireDefers;

/* IRQL: PASSIVE_LEVEL (DriverEntry).
 * Takes no lock; it initialises hcdRetiredLock.
 */
VOID HcdPdoRetireInit(VOID)
{
    KeInitializeSpinLock(&hcdRetiredLock);
    hcdRetired = NULL;
    /* The 9x order, under VMM alone (the platform answer, rdcuplat.h;
     * design record 0025, section 9.4). */
    hcdRetireDefers = RdcuPlatIsVmm() ? 1UL : 0UL;
}

/* An orphan's REMOVE, already completed: 1 when it is kept for a later
 * relations answer to delete (always, on Windows 98: the list is linked
 * through the extension, so it never fills), 0 when the caller deletes it
 * now. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes hcdRetiredLock and lets it go.
 */
ULONG HcdPdoRetire(PDEVICE_OBJECT obj)
{
    PHCD_COMMON common;
    KIRQL oldIrql;

    if (!hcdRetireDefers) {
        return 0;
    }
    common = (PHCD_COMMON)obj->DeviceExtension;
    KeAcquireSpinLock(&hcdRetiredLock, &oldIrql);
    common->RetiredNext = hcdRetired;
    hcdRetired = obj;
    KeReleaseSpinLock(&hcdRetiredLock, oldIrql);
    return 1;
}

/* Every retired orphan deleted. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes hcdRetiredLock, lets it go before the
 * deletions.
 */
VOID HcdPdoReapRetired(VOID)
{
    PDEVICE_OBJECT obj;
    PDEVICE_OBJECT next;
    PHCD_COMMON common;
    KIRQL oldIrql;

    KeAcquireSpinLock(&hcdRetiredLock, &oldIrql);
    obj = hcdRetired;
    hcdRetired = NULL;
    KeReleaseSpinLock(&hcdRetiredLock, oldIrql);
    for (; obj != NULL; obj = next) {
        common = (PHCD_COMMON)obj->DeviceExtension;
        next = common->RetiredNext;
        common->RetiredNext = NULL;
        if (common->Kind == HCD_KIND_DEVICE_PDO) {
            hcdWaitBusy((PHCD_DEVICE_PDO)common);
            hcdDeletePdo((PHCD_DEVICE_PDO)common);
        } else {
            IoDeleteDevice(obj);
        }
    }
}

/*
 * A relations list from above, on an IRP this driver fails: PnP reads no
 * list from a failed IRP, so the list and the references it carries are
 * this driver's to give back. NULL is no list. IRQL: <= DISPATCH_LEVEL.
 * Takes no lock; its callers run at PASSIVE_LEVEL and hold no spin lock.
 */
VOID HcdRelationsGiveBack(PDEVICE_RELATIONS old)
{
    ULONG i;

    if (old == NULL) {
        return;
    }
    for (i = 0; i < old->Count; i++) {
        ObDereferenceObject(old->Objects[i]);
    }
    HcdPoolFreeForeign(old);
}

/* The first carries one relations answer logs; one past them is noted at
 * a later answer. */
#define HCD_CARRY_NOTES 8UL

/*
 * A gone PDO a containment's drop marked (HcdPdoAbsent, 98 SE and ME
 * alone) is carried in its parent's answers while PnP holds it stopped: ME
 * stops a device whose start failed - the containment failing its class
 * driver's start requests - and its hidusb.sys then holds the REMOVE an
 * answer without it would bring, for good. Its own carry: marked,
 * stopped, no REMOVE, not reported missing, no parent gone from PnP's
 * view. PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static ULONG hcdCarrySelfLocked(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    if (pdo->Listed || pdo->DeletePending || pdo->Deleted) {
        return 0;
    }
    return XhciEnumStopCarry(pdo->StopCarry,
                             (pdo->Common.PnpState == HCD_PNP_STOPPED &&
                              !pdo->Surprised)
                                 ? 1UL
                                 : 0UL,
                             pdo->RemoveReceived, pdo->MissingReported) &&
           !hcdAncestorGoneLocked(hc, pdo);
}

/* Whether the gone PDO `pdo` is carried: its own carry, or a hub or
 * composite parent PDO, itself gone and not yet missing or removed, above
 * a PDO carried on its own - PnP removes a devnode's children with it.
 * 0 at once on a controller that never marked a PDO. PdoListLock held.
 * IRQL: DISPATCH_LEVEL (PdoListLock's, a spin lock the caller holds).
 */
static ULONG hcdCarriedLocked(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    PHCD_DEVICE_PDO q;
    PHCD_DEVICE_PDO up;
    ULONG serial;
    ULONG depth;

    if (!hc->CarryArmed || pdo->Listed || pdo->MissingReported ||
        pdo->RemoveReceived || pdo->DeletePending || pdo->Deleted) {
        return 0;
    }
    if (hcdCarrySelfLocked(hc, pdo)) {
        return 1;
    }
    if (!HcdPdoIsParent(pdo)) {
        return 0;
    }
    for (q = hc->GonePdos; q != NULL; q = q->Next) {
        if (q == pdo || !hcdCarrySelfLocked(hc, q)) {
            continue;
        }
        serial = q->ParentSerial;
        for (depth = 0; serial != 0 && depth <= HCD_MAX_HUBS; depth++) {
            up = hcdHubFindLocked(hc, serial);
            if (up == NULL) {
                break;
            }
            if (up == pdo) {
                return 1;
            }
            serial = up->ParentSerial;
        }
    }
    return 0;
}

/*
 * A parent's BusRelations - the root hub's (`parent` 0) or a hub FDO's (the
 * Serial of its hub PDO): whatever the list already held, then
 * every listed PDO presented under that parent, referenced and marked
 * Reported. A gone PDO is marked MissingReported when this answer omits it -
 * it was this parent's - or when the ancestor rule says a hub above it has
 * left PnP's view (hcdAncestorGoneLocked), whichever parent answers; and a
 * gone PDO so marked whose REMOVE has already come moves to RemovedPdos,
 * its port told PDO_REMOVED (the lifecycle above). The marking repeats until
 * nothing more moves, since a hub marked in one sweep frees its children in
 * the next. One hold of PdoListLock for the count, the allocation, the copy
 * and the moves; the PDOs removed before this answer
 * are detached in the same hold, so one moved now waits for the next
 * answer. NULL when the pool has nothing, and then nothing moves. On 98
 * SE and ME a gone PDO carried (hcdCarriedLocked) is in the list as a
 * listed one is, and is neither marked missing nor moved. IRQL:
 * PASSIVE_LEVEL (the allocation is
 * NonPagedPool, so it is legal under the spin lock).
 */
PDEVICE_RELATIONS HcdDevicePdoRelations(PHCD_CONTROLLER hc,
                                        PDEVICE_RELATIONS old, ULONG parent)
{
    PDEVICE_RELATIONS rel;
    PHCD_DEVICE_PDO pdo;
    PHCD_DEVICE_PDO *at;
    PHCD_DEVICE_PDO reap;
    ULONG ports[HCD_PORT_WORDS];
    ULONG notedSerial[HCD_CARRY_NOTES];
    KIRQL oldIrql;
    ULONG listed;
    ULONG count;
    ULONG moved;
    ULONG sweeps;
    ULONG noted;
    ULONG i;

    for (i = 0; i < HCD_PORT_WORDS; i++) {
        ports[i] = 0;
    }
    noted = 0;
    count = (old != NULL) ? old->Count : 0;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    reap = hc->RemovedPdos;
    hc->RemovedPdos = NULL;
    listed = 0;
    for (pdo = hc->DevicePdos; pdo != NULL; pdo = pdo->Next) {
        if (XhciEnumAnswerCarries(pdo->ParentSerial, parent,
                                  pdo->ParentLetGo)) {
            listed++;
        }
    }
    for (pdo = hc->GonePdos; pdo != NULL; pdo = pdo->Next) {
        if (XhciEnumAnswerCarries(pdo->ParentSerial, parent,
                                  pdo->ParentLetGo) &&
            hcdCarriedLocked(hc, pdo)) {
            listed++;
        }
    }
    rel = (PDEVICE_RELATIONS)HcdPoolAllocHandedOff(
        sizeof(DEVICE_RELATIONS) + (count + listed) * sizeof(PDEVICE_OBJECT));
    if (rel != NULL) {
        for (i = 0; i < count; i++) {
            rel->Objects[i] = old->Objects[i];
        }
        for (pdo = hc->DevicePdos; pdo != NULL; pdo = pdo->Next) {
            if (!XhciEnumAnswerCarries(pdo->ParentSerial, parent,
                                       pdo->ParentLetGo)) {
                continue;
            }
            rel->Objects[i++] = pdo->Common.Self;
            ObReferenceObject(pdo->Common.Self);
            pdo->Reported = 1;
        }
        for (pdo = hc->GonePdos; pdo != NULL; pdo = pdo->Next) {
            if (!XhciEnumAnswerCarries(pdo->ParentSerial, parent,
                                       pdo->ParentLetGo) ||
                !hcdCarriedLocked(hc, pdo)) {
                continue;
            }
            rel->Objects[i++] = pdo->Common.Self;
            ObReferenceObject(pdo->Common.Self);
            if (!pdo->CarryNoted && noted < HCD_CARRY_NOTES) {
                pdo->CarryNoted = 1;
                notedSerial[noted++] = pdo->Serial;
            }
        }
        rel->Count = i;
        for (sweeps = 0; sweeps <= HCD_MAX_HUBS + 1UL; sweeps++) {
            moved = 0;
            at = &hc->GonePdos;
            while (*at != NULL) {
                pdo = *at;
                if (pdo->ParentSerial != parent && !pdo->ParentLetGo &&
                    !hcdAncestorGoneLocked(hc, pdo)) {
                    at = &pdo->Next;
                    continue;
                }
                if (hcdCarriedLocked(hc, pdo)) {
                    at = &pdo->Next;
                    continue;
                }
                if (!pdo->MissingReported) {
                    moved = 1;
                    if (pdo->Port != 0 && pdo->Port <= HCD_PORT_COUNT) {
                        /* Reported missing now: its port waits for it no
                         * longer (HcdPdoGroupHeld). */
                        ports[(pdo->Port - 1) / 32UL] |=
                            1UL << ((pdo->Port - 1) % 32UL);
                    }
                }
                pdo->MissingReported = 1;
                if (!pdo->RemoveReceived) {
                    at = &pdo->Next;
                    continue;
                }
                moved = 1;
                *at = pdo->Next;
                pdo->DeletePending = 1;
                pdo->Next = hc->RemovedPdos;
                hc->RemovedPdos = pdo;
                if (pdo->Port != 0 && pdo->Port <= HCD_PORT_COUNT) {
                    ports[(pdo->Port - 1) / 32UL] |=
                        1UL << ((pdo->Port - 1) % 32UL);
                }
            }
            if (!moved) {
                break;
            }
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    for (i = 0; i < noted; i++) {
        XhciLogNote(&hc->Core->Hc, "pdo.carry", notedSerial[i]);
        XHCI_DBG_VALUE("hcd: gone PDO carried while stopped, serial",
                       notedSerial[i]);
    }
    hcdDeleteChain(reap);
    HcdPdoReapRetired();
    for (i = 0; i < HCD_PORT_COUNT; i++) {
        if ((ports[i / 32UL] & (1UL << (i % 32UL))) != 0) {
            hcdPortNotify(hc, hc->Core->PortPdoRemoved, i + 1);
        }
    }
    return rel;
}

/*
 * A hub's FDO is being removed (rdcu_hcd_hubfdo.c) - its devnode disabled,
 * or the tree it is in removed. PnP removes a devnode's children before the
 * devnode, and with the hub's devnode it forgets theirs: a child PDO that
 * PnP was shown and has removed, still listed because its device is still
 * here (the WDM bus rule), is one PnP will not take back from the next FDO
 * on this hub PDO - Windows 2000 starts nothing when the same PDOs are
 * reported again. Each is marked
 * ParentLetGo (XhciEnumLetGo): no answer carries it again, and once it is
 * gone it is missing at once, as under a hub PDO PnP has let go of. The
 * device keeps running; the next start of a hub FDO on this PDO cycles its
 * port (HcdDevicePdoRepresent). A child PnP never saw stays as it is, for
 * the next answer. Returns how many. IRQL: <= DISPATCH_LEVEL.
 * The caller (a hub FDO's remove) holds no spin lock; takes PdoListLock and lets
 * it go.
 */
ULONG HcdDevicePdoLetGo(PHCD_CONTROLLER hc, ULONG hubSerial)
{
    PHCD_DEVICE_PDO pdo;
    KIRQL oldIrql;
    ULONG n;

    if (hubSerial == 0) {
        return 0;
    }
    n = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    for (pdo = hc->DevicePdos; pdo != NULL; pdo = pdo->Next) {
        if (pdo->ParentSerial == hubSerial && !pdo->ParentLetGo &&
            XhciEnumLetGo(pdo->Listed, pdo->Reported, pdo->RemoveReceived)) {
            pdo->ParentLetGo = 1;
            n++;
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (n != 0) {
        XHCI_DBG_VALUE("hcd: hub FDO removed, children let go, serial/count",
                       (hubSerial << 16) | (n & 0xFFFFUL));
    }
    return n;
}

#define HCD_REPRESENT_BATCH 16UL

/*
 * A hub FDO starts on the PDO `hubSerial` (rdcu_hcd_hubfdo.c): every child PnP
 * let go of with an earlier FDO (HcdDevicePdoLetGo) has its port cycled
 * (HcdEnumCycle, CYCLE_PORT's path, the presentation named by its
 * generation, which the core compares with its own): its PDOs leave, missing at once and
 * deleted at the next relations answer, and the device enumerates afresh
 * as new PDOs with the same instance id - its serial id, or its place
 * under the same hub devnode - so PnP finds the devnode it had. Called
 * before the start asks its settle generation, so the first answer waits
 * for those enumerations. In batches, the
 * cycle taking the controller lock outside PdoListLock. Returns how many
 * PDOs were asked for. IRQL: <= DISPATCH_LEVEL.
 */
ULONG HcdDevicePdoRepresent(PHCD_CONTROLLER hc, ULONG hubSerial)
{
    PHCD_DEVICE_PDO pdo;
    KIRQL oldIrql;
    ULONG ports[HCD_REPRESENT_BATCH];
    ULONG groups[HCD_REPRESENT_BATCH];
    ULONG total;
    ULONG n;
    ULONG i;

    if (hubSerial == 0) {
        return 0;
    }
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    for (pdo = hc->DevicePdos; pdo != NULL; pdo = pdo->Next) {
        if (pdo->ParentSerial == hubSerial) {
            pdo->RepresentAsked = 0;
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    total = 0;
    for (;;) {
        n = 0;
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
        for (pdo = hc->DevicePdos; pdo != NULL && n < HCD_REPRESENT_BATCH;
             pdo = pdo->Next) {
            if (pdo->ParentSerial == hubSerial && pdo->ParentLetGo &&
                !pdo->RepresentAsked) {
                pdo->RepresentAsked = 1;
                ports[n] = pdo->Port;
                groups[n] = pdo->Generation;
                n++;
            }
        }
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
        if (n == 0) {
            break;
        }
        for (i = 0; i < n; i++) {
            HcdEnumCycle(hc->Core, ports[i], groups[i]);
        }
        total += n;
    }
    if (total != 0) {
        XHCI_DBG_VALUE("hcd: hub FDO started, let-go PDOs cycled, serial/count",
                       (hubSerial << 16) | (total & 0xFFFFUL));
    }
    return total;
}

/*
 * A composite FDO starts on the parent PDO `parentSerial`
 * (rdcu_hcd_hubfdo.c): when PnP let go of any of its functions with an
 * earlier FDO (HcdDevicePdoLetGo), the thread is asked to re-present them
 * in place (HcdEnumRepresent, by the parent's port
 * and its presentation's generation, so a request that outlives its
 * device does nothing), not
 * to cycle the port, which would take the parent PnP has just started
 * away. Called before the start asks its settle generation, so the first
 * answer waits for the re-presentation. Returns how many functions were
 * let go. IRQL: <= DISPATCH_LEVEL.
 * The caller holds no spin lock; takes PdoListLock and lets it go before
 * HcdEnumRepresent.
 */
ULONG HcdDevicePdoRepresentAsk(PHCD_CONTROLLER hc, ULONG parentSerial)
{
    PHCD_DEVICE_PDO parent;
    PHCD_DEVICE_PDO pdo;
    KIRQL oldIrql;
    ULONG port;
    ULONG group;
    ULONG n;

    if (parentSerial == 0) {
        return 0;
    }
    n = 0;
    port = 0;
    group = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    for (parent = hc->DevicePdos; parent != NULL; parent = parent->Next) {
        if (parent->Composite && parent->Serial == parentSerial) {
            break;
        }
    }
    if (parent != NULL) {
        port = parent->Port;
        group = parent->Generation;
        for (pdo = hc->DevicePdos; pdo != NULL; pdo = pdo->Next) {
            if (pdo->ParentSerial == parentSerial && pdo->ParentLetGo) {
                n++;
            }
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (n != 0) {
        HcdEnumRepresent(hc->Core, port, group);
        XHCI_DBG_VALUE("hcd: composite FDO started, let-go functions, "
                       "serial/count", (parentSerial << 16) | (n & 0xFFFFUL));
    }
    return n;
}

/*
 * The thread's half of HcdDevicePdoRepresentAsk (rdcu_hcd_enum.c, the
 * represent service): each function PDO of `dev`'s composite parent that
 * PnP let go of with the parent's removed FDO is replaced by a new function
 * PDO for the same function - the same ids, text, serial id, instance key,
 * Address, transport and parent - so PnP, which forgot the old object with
 * the parent's devnode and would never start it again, finds the instance
 * id it had on a new one. The device is not touched: still configured,
 * each old function's REMOVE having queued the release of its endpoints
 * and alternates (HcdCfgReleaseFunction), which the
 * release-before-reconfigure order of XhciCfgService runs ahead of the new
 * function's select when its driver loads. The new
 * PDOs are built first, outside the lock; then, in one hold of PdoListLock,
 * each takes its old PDO's place on the group's chain and the list, and
 * the old one - removed by PnP already - is missing at once and goes to
 * RemovedPdos, deleted inside the next relations answer before PnP
 * receives it, though that answer may be the first to carry its
 * successor. A function whose new PDO cannot be made stays let
 * go, absent until the next composite FDO start on the parent (a disable
 * and enable) or the device's next plug, and is traced. Returns how
 * many were re-presented. Thread only (the chain's writer), PASSIVE_LEVEL,
 * inside the contract's refunction upcall (RdcuSvcDevRefunction,
 * rdcu_hcd_csvc.c; design record 0060, step W5). The new PDOs carry the
 * parent's handle and generation: the presentation is the same one.
 * IRQL: PASSIVE_LEVEL.
 */
ULONG HcdPdoRefunction(PHCD_CONTROLLER hc, PHCD_USB_DEVICE dev)
{
    PDEVICE_OBJECT obj;
    XHCI_FUNC_SET set;
    PHCD_DEVICE_PDO olds[XHCI_FUNC_MAX];
    PHCD_DEVICE_PDO made[XHCI_FUNC_MAX];
    HCD_SUSP_SETTLE settle[XHCI_FUNC_MAX];
    PHCD_DEVICE_PDO parent;
    PHCD_DEVICE_PDO prev;
    PHCD_DEVICE_PDO pdo;
    PHCD_DEVICE_PDO nu;
    NTSTATUS status;
    KIRQL oldIrql;
    KIRQL ctlIrql;
    ULONG xportFlags;
    ULONG settles;
    ULONG done;
    ULONG n;
    ULONG i;
    ULONG k;

    obj = HcdDevicePdoOf(dev);
    if (obj == NULL || dev->Config == NULL || dev->Gone) {
        return 0;
    }
    parent = (PHCD_DEVICE_PDO)obj->DeviceExtension;
    if (!parent->Composite ||
        XhciFuncSplit(dev->DeviceDesc, dev->Config, dev->ConfigLength,
                      &set) != XHCI_FUNC_OK) {
        return 0;
    }
    n = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    for (pdo = parent->Sibling; pdo != NULL && n < XHCI_FUNC_MAX;
         pdo = pdo->Sibling) {
        if (pdo->Listed && pdo->ParentLetGo) {
            olds[n++] = pdo;
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (n == 0) {
        return 0;
    }
    xportFlags = hcdXportFlags(hc);
    for (i = 0; i < n; i++) {
        made[i] = NULL;
        for (k = 0; k < set.Count; k++) {
            if (set.Func[k].FirstInterface == olds[i]->Func.FirstInterface &&
                set.Func[k].InterfaceMask == olds[i]->InterfaceMask) {
                break;
            }
        }
        if (k == set.Count) {
            continue;
        }
        status = hcdPdoNew(hc, dev, &set.Func[k], xportFlags, &nu);
        if (!NT_SUCCESS(status)) {
            continue;
        }
        /* Its identity is the old PDO's, field for field, so every query
         * answers as PnP knew the devnode. */
        nu->Group = olds[i]->Group;
        nu->Handle = parent->Handle;
        nu->Generation = parent->Generation;
        nu->ParentSerial = olds[i]->ParentSerial;
        nu->Address = olds[i]->Address;
        nu->InstanceKey = olds[i]->InstanceKey;
        nu->SerialUnread = olds[i]->SerialUnread;
        nu->Xport = olds[i]->Xport;
        nu->XportInputs = olds[i]->XportInputs;
        /* The device record keeps the final PDO's decision. */
        hcdXportKeep(hc, nu);
        for (k = 0; k < sizeof(nu->SerialId); k++) {
            nu->SerialId[k] = olds[i]->SerialId[k];
            nu->ReadSerialId[k] = olds[i]->ReadSerialId[k];
            nu->KeepSerialId[k] = olds[i]->KeepSerialId[k];
        }
        for (k = 0; k < XHCI_TEXT_WCHARS; k++) {
            nu->Text[k] = olds[i]->Text[k];
        }
        /* The device is kept, and selective suspend may hold its link
         * down: hcdPdoNew's D0 would then be a function in D0 on a
         * suspended device, and its START (HcdSuspPdoReopen) leaves the
         * state alone off ACTIVE, so no resume would ever be asked and
         * its first request would wait in the deferred configuration queue for good. Off
         * ACTIVE it starts at D3 with D0 wanted, so the decision resumes
         * the link and writes D0 at ACTIVE (XhciSuspDecide's WantD0).
         * The thread is the link machine's, so the state cannot move
         * under this read. */
        if (!XhciSuspLinkActive(dev)) {
            nu->PwrState = XHCI_SUSP_D3;
            nu->PwrWanted = XHCI_SUSP_D0;
        }
        /* Decided again over the copied transport, not copied, so the
         * helper stays the field's one writer. */
        hcdSilentDecide(hc, nu);
        made[i] = nu;
    }
    done = 0;
    settles = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    for (i = 0; i < n; i++) {
        nu = made[i];
        pdo = olds[i];
        if (nu == NULL || !pdo->Listed || !pdo->ParentLetGo) {
            continue;
        }
        for (prev = parent; prev->Sibling != NULL && prev->Sibling != pdo;
             prev = prev->Sibling) {
        }
        if (prev->Sibling != pdo) {
            continue;
        }
        /* Off the chain, so selective suspend's slot is settled now, as
         * HcdPdoAbsent settles it; the old PDO had its REMOVE, so
         * normally nothing is owed. The SuperSpeed armed functions
         * (FwArmed) go to the replacement first: the device stays
         * configured, so a function the device took FUNCTION_SUSPEND
         * options 03h for is still armed, and the resume's DISARM must
         * still see it; the unlink clears only the old PDO's copy. Same
         * interface mask, so the same ownership. */
        XhciControllerLockAcquire(&hc->Core->Hc, &ctlIrql);
        nu->FwArmed = pdo->FwArmed;
        XhciControllerLockRelease(&hc->Core->Hc, ctlIrql);
        if (settles < XHCI_FUNC_MAX &&
            HcdSuspUnlinkLocked(hc, pdo, &settle[settles])) {
            settles++;
        }
        nu->Sibling = pdo->Sibling;
        prev->Sibling = nu;
        pdo->Sibling = NULL;
        hcdUnlinkLocked(&hc->DevicePdos, pdo);
        pdo->Listed = 0;
        pdo->Device = NULL;
        pdo->Handle = NULL;
        pdo->MissingReported = 1;
        if (pdo->RemoveReceived) {
            pdo->DeletePending = 1;
            pdo->Next = hc->RemovedPdos;
            hc->RemovedPdos = pdo;
        } else {
            pdo->Next = hc->GonePdos;
            hc->GonePdos = pdo;
        }
        nu->Next = hc->DevicePdos;
        hc->DevicePdos = nu;
        nu->Listed = 1;
        made[i] = NULL;
        done++;
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    for (i = 0; i < settles; i++) {
        HcdSuspUnlinkFinish(hc, &settle[i]);
    }
    for (i = 0; i < n; i++) {
        if (made[i] != NULL) {
            hcdDeletePdo(made[i]);
        }
    }
    hc->Core->Counters.CompositeRepresented += done;
    XHCI_DBG_VALUE("hcd: composite functions re-presented, port/done/let-go",
                   (dev->Port << 16) | ((done & 0xFFUL) << 8) |
                       (n & 0xFFUL));
    if (done != 0) {
        hcdInvalidateFor(hc, parent->Serial);
    }
    return done;
}

/*
 * The parent is going (the root hub's remove, or the controller's): every PDO
 * left on either list is settled - deleted when PnP has removed it or never
 * knew it, orphaned when it still awaits its REMOVE. The thread has detached
 * the bus first, so nothing lists more PDOs meanwhile. No device record is
 * read or written here (design record 0060, step W5; section 7): the
 * table of records' PDOs is emptied whole, and each PDO lets go of its
 * record and its handle, which the core's own words do not depend on. IRQL:
 * PASSIVE_LEVEL.
 * The callers hold no lock; takes PdoListLock repeatedly, letting it go
 * before each wait or deletion.
 */
VOID HcdDevicePdoReleaseAll(PHCD_CONTROLLER hc)
{
    PHCD_DEVICE_PDO pdo;
    KIRQL oldIrql;
    ULONG deleteIt;
    ULONG i;

    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    for (i = 0; i < HCD_DEV_PDO_ENTRIES; i++) {
        hc->DevPdoKey[i] = NULL;
        hc->DevPdoObj[i] = NULL;
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    for (;;) {
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
        pdo = hc->DevicePdos;
        if (pdo != NULL) {
            hc->DevicePdos = pdo->Next;
        } else if (hc->GonePdos != NULL) {
            pdo = hc->GonePdos;
            hc->GonePdos = pdo->Next;
        } else {
            pdo = hc->RemovedPdos;
            if (pdo != NULL) {
                hc->RemovedPdos = pdo->Next;
            }
        }
        deleteIt = 0;
        if (pdo != NULL) {
            pdo->Next = NULL;
            pdo->Listed = 0;
            pdo->Device = NULL;
            pdo->Handle = NULL;
            deleteIt = pdo->RemoveReceived || !pdo->Reported;
            pdo->Controller = NULL;
        }
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
        if (pdo == NULL) {
            break;
        }
        /* A dispatch that read the controller before the line above is
         * still inside rdcu_hcd_urb.c; the controller's storage outlives
         * it. */
        hcdWaitBusy(pdo);
        if (deleteIt) {
            hcdDeletePdo(pdo);
        }
    }
}

/* ----------------------------------------------------------------------- */
/* The device PDO's PnP and power                                           */
/* ----------------------------------------------------------------------- */

/* The refusals pended here (rdcu_hcd_io.c, HcdIoRefuseLater), at a REMOVE
 * only: each completes at a clock tick, but a client may resubmit from its
 * completion routine until its own stack hears of the stop, so a STOP or
 * SURPRISE_REMOVAL that waited for them might never return.
 * A REMOVE comes after every driver
 * above has handled it and stopped submitting. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes none.
 */
static VOID hcdPdoRefusalsWait(PHCD_DEVICE_PDO pdo, ULONG removing)
{
    if (removing) {
        HcdIoRefusedDrain(pdo);
    }
}

/*
 * Before a stop or a removal completes, every URB this PDO's stack has
 * pended here completes: a client driver unloads once its REMOVE is done,
 * and a completion arriving after that runs code that is gone (seen on
 * Windows 2000: bugcheck 0xCE in hidusb on an unplug, its interrupt read
 * completed by the device-gone drain after the REMOVE). A device
 * still present has its pipes aborted by the thread (AbortAll); a gone one
 * is drained by the thread's free. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock (it waits); takes PdoListLock for the device's
 * reference and the controller lock for AbortAll, each let go at once.
 */
static VOID hcdPdoQuiesce(PHCD_DEVICE_PDO pdo, ULONG removing)
{
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    LARGE_INTEGER due;
    KIRQL oldIrql;

    /* Admission closes first and the dispatches already inside are
     * waited out, so every URB this stack will ever pend here is counted
     * before the count is read. */
    pdo->Closing = 1;
    while (pdo->Busy != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    /* Selective suspend's admission closed and the slot's IRPs settled. */
    HcdSuspPdoClose(pdo, removing || pdo->Surprised);
    /* A held idle notification (rdcu_hcd_urb.c) is no URB: it completes
     * here (selective suspend's own with the slot, above), and its
     * completion has returned, before the client's stop or removal goes
     * on - waited for after the URBs below, since a callback may wait on
     * them. */
    HcdUrbIdleDrain(pdo);
    /* What a departed device left held here completes now, CANCELED; with
     * Closing set nothing more is held (rdcu_hcd_io.c, HcdIoPark). */
    (VOID)HcdIoParkedRelease(pdo, 0);
    if (pdo->UrbsPending == 0) {
        (VOID)HcdSuspIdleRundown(pdo, 1);
        hcdPdoRefusalsWait(pdo, removing);
        return;
    }
    hc = pdo->Controller;
    if (hc != NULL) {
        /* Referenced while the PDO still names it, as a URB's dispatch
         * does, so the record cannot be freed under the flag. */
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
        dev = pdo->Device;
        if (dev != NULL) {
            (VOID)InterlockedIncrement((PLONG)&dev->Refs);
        }
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
        if (dev != NULL) {
            /* What selective suspend deferred for this PDO behind a
             * suspended link (rdcu_hcd_cfg.c). */
            HcdCfgFlushPdoDeferred(hc, dev, pdo);
            if (pdo->Function) {
                /* Its own requests only, EP0's included: its siblings
                 * share the device and keep running. Its endpoints stay
                 * enabled with nothing on them until its next
                 * SELECT_CONFIGURATION, or the release a REMOVE queues
                 * (hcdPdoFunctionRelease). */
                HcdIoCancelPdo(hc, dev, pdo);
            } else {
                XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
                dev->AbortAll = 1;
                hc->Core->CancelWork = 1;
                XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
                HcdThreadWake(hc);
            }
            (VOID)InterlockedDecrement((PLONG)&dev->Refs);
        }
    }
    /* Waited for even when the controller may still be mastering - its
     * requests complete then too, the controller naming only this
     * driver's staging memory. With RdcUsbDmaStaging 0 the controller may
     * still name the clients' own buffers, so they stay pending then, and
     * are not waited for. */
    while (pdo->UrbsPending != 0 &&
           !(hc != NULL && hc->Core->CommonBufferPinned && !hc->Core->Staging)) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    /* The idle rundown, or the quarantine without the DMA-halt proof
     * (rdcu_hcd_susp.c). */
    (VOID)HcdSuspIdleRundown(pdo, 1);
    hcdPdoRefusalsWait(pdo, removing);
}

/* A removed function's endpoints and alternates handed back while its
 * siblings run on (rdcu_hcd_cfg.c, HcdCfgReleaseFunction): a REMOVE without
 * a prior unconfigure would otherwise leave an audio function's periodic
 * bandwidth reserved for as long as the device stays. After
 * hcdPdoQuiesce, so its URBs are
 * complete. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes PdoListLock for the device's reference and
 * lets it go before the release.
 */
static VOID hcdPdoFunctionRelease(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    PHCD_USB_DEVICE dev;
    KIRQL oldIrql;

    hc = pdo->Controller;
    if (!pdo->Function || hc == NULL) {
        return;
    }
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    dev = pdo->Device;
    if (dev != NULL) {
        (VOID)InterlockedIncrement((PLONG)&dev->Refs);
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (dev != NULL) {
        HcdCfgReleaseFunction(hc->Core, dev, pdo->InterfaceMask);
        (VOID)InterlockedDecrement((PLONG)&dev->Refs);
    }
}

/*
 * A start after a remove (an enable after a disable) makes the PDO PnP's
 * again, so the remove it received no longer lets a parent's release delete
 * it. Then PDO_STARTED for the port's machine. Returns 0, and changes
 * nothing, for an orphan or a PDO whose device has left: its START is
 * failed STATUS_UNSUCCESSFUL, the status Windows 2000's hub driver fails
 * a departed device's START with (USBHUB20.SYS 5.00.2195.6655, 0x142E8,
 * static; it fails only one already removed, and lets a START with no
 * prior REMOVE succeed, which is the case refused here). Windows ME has
 * been seen to start a mouse PDO whose slot had gone during its install,
 * stop it, and never remove it: its port waited on it for good and the
 * shell wedged; a start that fails is one the configuration manager tears
 * down. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes PdoListLock and lets it go before the
 * reopen.
 */
static ULONG hcdPdoStarted(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG listed;

    hc = pdo->Controller;
    if (hc == NULL) {
        return 0;
    }
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    /* PnP sends a START only to a devnode it has built, so from here on
     * IoGetDeviceProperty may be asked of this PDO; before, on Windows
     * 2000, it is a bugcheck (0xCA, parameter 1 = 2), and the PDO is
     * listed well before PnP's relations answer reaches it. Kept once set:
     * the devnode stays while the object does. */
    pdo->PnpStarted = 1;
    listed = pdo->Listed;
    if (listed) {
        /* A listed PDO is never a ghost (hcdPdoGhostStart). */
        pdo->Ghost = 0;
        pdo->RemoveReceived = 0;
        /* PnP started it again, so it has not forgotten it after all: it
         * is carried again, and a cycle already asked takes it as an
         * unplug that waits for its answer. */
        pdo->ParentLetGo = 0;
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (!listed) {
        return 0;
    }
    /* Selective suspend's admission reopened, unless the device left since
     * the check above. */
    if (!HcdSuspPdoReopen(hc, pdo)) {
        return 0;
    }
    pdo->Closing = 0;
    /* A hub's port machine was told at once that its PDO started: the bus
     * serves a hub whether PnP has started it or not. */
    if (!pdo->Hub) {
        hcdPortNotify(hc, hc->Core->PortPdoStarted, pdo->Port);
    }
    return 1;
}

/*
 * On 98 SE and ME, a START hcdPdoStarted refused because the device has
 * left - read again here, under the lock, so a device that left after
 * hcdPdoStarted's own read is taken too - is answered success for a device
 * or function PDO with a controller, no REMOVE since it was last listed or
 * started and no selective suspend quarantine (rdcu_hcd_susp.c, never
 * started again). ME stops a stack whose start failed, and its hidusb.sys
 * then waits at the REMOVE for good, its STOP having skipped what the
 * REMOVE waits for; a start that succeeds lets the class driver's stack
 * reach the started state its STOP and REMOVE expect. The PDO becomes a
 * ghost: its URB admission reopened (a STOP before it closed it), no device
 * interface, no port notice, no selective suspend; rdcu_hcd_urb.c answers
 * its class driver's first requests from the copies. Returns 1 for a
 * ghost; 0 changes nothing. IRQL: PASSIVE_LEVEL.
 */
static ULONG hcdPdoGhostStart(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG nt;
    ULONG ghost;

    hc = pdo->Controller;
    if (hc == NULL) {
        return 0;
    }
    /* The 9x ghost start under VMM alone (the platform answer, rdcuplat.h;
     * design record 0025, section 9.4). */
    nt = RdcuPlatIsVmm() ? 0UL : 1UL;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    ghost = XhciFuncGhostStart(nt, 0, pdo->Listed,
                               (pdo->Hub || pdo->Composite) ? 1UL : 0UL,
                               pdo->RemoveReceived,
                               pdo->IdleQuarantined ? 1UL : 0UL);
    if (ghost) {
        pdo->Ghost = 1;
        pdo->PnpStarted = 1;
        pdo->Closing = 0;
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (ghost) {
        (VOID)InterlockedIncrement((PLONG)&hc->PdoGhostStarts);
        XhciLogNote(&hc->Core->Hc, "pdo.ghost", pdo->Serial);
    }
    return ghost;
}

/*
 * A START ends the carry
 * of a PDO a containment's drop marked, whatever its answer - a ghost's
 * success or the refusal (hcdPdoStartIrp) - so the relations of its
 * parent, asked again once the START is answered (hcdInvalidateFor), omit
 * it, and its removal follows. Returns 1 when a mark was cleared. IRQL:
 * PASSIVE_LEVEL.
 * The caller holds no spin lock; takes PdoListLock and lets it go.
 */
static ULONG hcdCarryEnd(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG ended;
    ULONG noted;

    hc = pdo->Controller;
    if (hc == NULL) {
        return 0;
    }
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    ended = pdo->StopCarry;
    noted = pdo->CarryNoted;
    pdo->StopCarry = 0;
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (ended && noted) {
        XhciLogNote(&hc->Core->Hc, "pdo.carry.end", pdo->Serial);
        XHCI_DBG_VALUE("hcd: carried PDO started, carry ended, serial",
                       pdo->Serial);
    }
    return ended;
}

/*
 * After a START that ended a carry: the relations asked again of each gone
 * hub or composite ancestor whose FDO PnP has started - hcdInvalidateFor
 * names listed parents alone, and a carried parent is gone - and then as
 * hcdInvalidateFor asks them for its parent (the root hub's, for a gone
 * one), whose answer runs the ancestor rule over the ancestors no longer
 * carried. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes PdoListLock and lets it go before the
 * relations requests.
 */
static VOID hcdCarryAsk(PHCD_CONTROLLER hc, PHCD_DEVICE_PDO pdo)
{
    PDEVICE_OBJECT objs[HCD_MAX_HUBS + 1];
    PHCD_DEVICE_PDO up;
    KIRQL oldIrql;
    ULONG serial;
    ULONG depth;
    ULONG n;
    ULONG i;

    n = 0;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    serial = pdo->ParentSerial;
    for (depth = 0; serial != 0 && depth <= HCD_MAX_HUBS; depth++) {
        up = hcdHubFindLocked(hc, serial);
        if (up == NULL) {
            break;
        }
        if (!up->Listed && up->Reported && !up->MissingReported &&
            !up->DeletePending && !up->Deleted &&
            up->Common.PnpState == HCD_PNP_STARTED) {
            objs[n] = up->Common.Self;
            ObReferenceObject(objs[n]);
            n++;
        }
        serial = up->ParentSerial;
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    for (i = 0; i < n; i++) {
        IoInvalidateDeviceRelations(objs[i], BusRelations);
        ObDereferenceObject(objs[i]);
    }
    hcdInvalidateFor(hc, pdo->ParentSerial);
}

/* IRP_MN_START_DEVICE of a device PDO (HcdDevicePdoPnp). IRQL:
 * PASSIVE_LEVEL.
 * The caller holds no spin lock; takes none itself (hcdDormantWait, hcdPdoStarted
 * and hcdPdoGhostStart take PdoListLock inside and let it go).
 */
static NTSTATUS hcdPdoStartIrp(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    if (pdo->Dormant) {
        hcdDormantWait(pdo);
    }
    if (!hcdPdoStarted(pdo)) {
        if (hcdPdoGhostStart(pdo)) {
            XHCI_DBG_VALUE("hcd: START answered, device gone (ghost), "
                           "port",
                           pdo->Port);
            pdo->Common.PnpState = HCD_PNP_STARTED;
            return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
        }
        XHCI_DBG_VALUE("hcd: START refused, device gone, port", pdo->Port);
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    pdo->Common.PnpState = HCD_PNP_STARTED;
    HcdDoorDeviceStart(pdo);
    return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
}

/* An orphan's REMOVE: retired on Windows 98 (above), deleted now
 * elsewhere. DeletePending makes a REMOVE again a no-op either way. IRQL:
 * PASSIVE_LEVEL.
 * The caller holds no spin lock; takes none itself (HcdPdoRetire takes
 * hcdRetiredLock).
 */
static VOID hcdPdoOrphanRemoved(PHCD_DEVICE_PDO pdo)
{
    pdo->DeletePending = 1;
    if (!HcdPdoRetire(pdo->Common.Self)) {
        hcdDeletePdo(pdo);
    }
}

/*
 * IRP_MN_REMOVE_DEVICE, before the IRP completes and inside the dispatch's
 * Busy pin (HcdDevicePdoPnp). The lifecycle above decides: an orphan is
 * deleted by the dispatch once the IRP is complete (this returns 1); a
 * gone PDO that PnP has seen reported missing (or never saw) moves to
 * RemovedPdos, once, for the next relations answer to delete, and its
 * port is told PDO_REMOVED; a listed PDO stays (a disable), as does a
 * gone one whose absence PnP has not yet been told - the relations answer
 * that omits it moves it to RemovedPdos, since this REMOVE has come
 * (HcdDevicePdoRelations), or the parent's release deletes it.
 * Nothing here reads the PDO once it is on RemovedPdos but the port's
 * number, taken before: on Windows 2000 a relations answer on another
 * thread may delete it from then on, once the pin is let go.
 *
 * IRQL: PASSIVE_LEVEL, inside the dispatch's Busy pin. The caller holds no
 * spin lock; takes PdoListLock and lets it go before the port notice.
 */
static ULONG hcdPdoRemoved(PHCD_DEVICE_PDO pdo)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG deleteIt;
    ULONG port;

    if (pdo->Deleted || pdo->DeletePending) {
        /* A REMOVE again while a reference keeps the object: already
         * deleted or to be, and the controller may be gone. */
        return 0;
    }
    hc = pdo->Controller;
    if (hc == NULL) {
        return 1;
    }
    deleteIt = 0;
    port = pdo->Port;
    KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
    if (pdo->Controller == NULL) {
        deleteIt = 2;
    } else if (pdo->DeletePending) {
        /* A relations answer moved it since the test above (a REMOVE
         * again, on Windows 2000): it is RemovedPdos' already. */
    } else {
        pdo->RemoveReceived = 1;
        /* No answer carries it again; the next one moves it to
         * RemovedPdos, as for any gone PDO whose REMOVE came first. */
        pdo->StopCarry = 0;
        if (!pdo->Listed && (pdo->MissingReported || !pdo->Reported ||
                             pdo->ParentLetGo ||
                             hcdAncestorGoneLocked(hc, pdo))) {
            /* Gone under a hub PnP has let go of: its parent's
             * FDO answers no more, and this REMOVE is the subtree's. */
            hcdUnlinkLocked(&hc->GonePdos, pdo);
            pdo->DeletePending = 1;
            pdo->Next = hc->RemovedPdos;
            hc->RemovedPdos = pdo;
            deleteIt = 1;
        }
    }
    KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    if (deleteIt == 2) {
        return 1;
    }
    if (deleteIt == 1) {
        hcdPortNotify(hc, hc->Core->PortPdoRemoved, port);
    }
    return 0;
}

/*
 * IRP_MN_QUERY_CAPABILITIES. IRQL: PASSIVE_LEVEL (a PnP IRP, from
 * HcdDevicePdoPnp). The caller holds no spin lock; takes none.
 */
static NTSTATUS hcdDeviceCapabilities(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    PDEVICE_CAPABILITIES caps;
    ULONG i;

    stack = IoGetCurrentIrpStackLocation(irp);
    caps = stack->Parameters.DeviceCapabilities.Capabilities;
    /*
     * Every field written here precedes D1Latency, so a structure at least
     * that long is enough. Windows 98 SE's hidclass.sys sends a shorter
     * DEVICE_CAPABILITIES than the Windows 2000 DDK's (inferred: its start
     * failed without ever reaching this PDO), and a refusal here fails the
     * client's start - Code 10.
     */
    XHCI_DBG_VALUE("hcd: capabilities query, version/size",
                   ((ULONG)caps->Version << 16) | caps->Size);
    /* Windows 98 SE's hidclass.sys sends Version 0 and Size 0 - the fields
     * left unset - in the query its start depends on (measured: every
     * query from the PnP manager read version 1 size 0x40, hidclass's read
     * 0/0, and refusing it was the Code 10). A
     * caller that sets nothing still passes a whole structure, and every
     * field written here is in its fixed prefix; only a caller that states
     * a size too short for them is refused. */
    if (!(caps->Version == 0 && caps->Size == 0) &&
        (caps->Version < 1 ||
         caps->Size < FIELD_OFFSET(DEVICE_CAPABILITIES, D1Latency))) {
        return HcdCompleteIrp(irp, STATUS_UNSUCCESSFUL, 0);
    }
    caps->DeviceD1 = FALSE;
    caps->DeviceD2 = FALSE;
    caps->LockSupported = FALSE;
    caps->EjectSupported = FALSE;
    caps->Removable = TRUE;
    caps->DockDevice = FALSE;
    /* TRUE exactly when the instance id is the serial id, as usbhub
     * answers; the location form is unique only under the root hub, and
     * PnP qualifies it. */
    caps->UniqueID = (pdo->SerialId[0] != 0) ? TRUE : FALSE;
    /* Windows 98 SE and ME only, and off by default: hcdSilentDecide's
     * answer, 0 on NT. */
    caps->SilentInstall = pdo->SilentInstall ? TRUE : FALSE;
    caps->RawDeviceOK = FALSE;
    /* FALSE, as Windows 2000's usbhub reports a device PDO: the hot-plug
     * applet lists a removable device only when it is FALSE. A split
     * function keeps TRUE: stopping one function does not make the shared
     * connector safe to pull while its siblings run, and no relations tie
     * them for the applet. */
    caps->SurpriseRemovalOK = pdo->Function ? TRUE : FALSE;
    /* A hub too, so the hot-plug applet offers the devices behind it
     * rather than the hub itself; the applet's rule is unread. And a
     * composite parent, so the applet lists no composite device. */
    if (HcdPdoIsParent(pdo)) {
        caps->SurpriseRemovalOK = TRUE;
    }
    /* The port on the parent it is presented under, as usbhub reports
     * Address: a tool that asks that parent's door for this connection
     * index (hidusbf's Setup.exe on XP) finds the device there. UINumber
     * alike, for the Location line NT's Device Manager builds from it;
     * usbhub's is 0 on XP and -1 on 7. */
    caps->Address = pdo->Address;
    caps->UINumber = pdo->Address;
    XHCI_DBG_VALUE("hcd: capabilities, address/parent serial",
                   (pdo->Address << 16) | (pdo->ParentSerial & 0xFFFFUL));
    caps->DeviceState[PowerSystemWorking] = PowerDeviceD0;
    for (i = PowerSystemSleeping1; i < PowerSystemMaximum; i++) {
        caps->DeviceState[i] = PowerDeviceD3;
    }
    caps->SystemWake = PowerSystemUnspecified;
    caps->DeviceWake = PowerDeviceUnspecified;
    /* The PDO's selective suspend power capabilities, with the switch on;
     * the values above otherwise. */
    HcdSuspPdoCaps(pdo, caps);
    return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
}

/*
 * A QUERY_INTERFACE no PDO answers (USBDI's is answered in rdcu_hcd_urb.c),
 * traced once per interface GUID by its first ULONG,
 * so a run shows what a class driver looked for. Past the table's room
 * every query is traced. PnP IRPs come one at a time per device; two devices
 * at once can at worst trace one GUID twice.
 * IRQL: PASSIVE_LEVEL (a PnP IRP). The caller holds no spin lock; takes none: the
 * table's slot is claimed by an interlocked count.
 */
static VOID hcdQueryInterfaceTrace(PIO_STACK_LOCATION stack)
{
#ifdef XHCI_DBG_TRACE
    static ULONG seen[8];
    static LONG count;
    ULONG data1;
    ULONG limit;
    LONG slot;
    ULONG i;

    if (stack->Parameters.QueryInterface.InterfaceType == NULL) {
        return;
    }
    data1 = stack->Parameters.QueryInterface.InterfaceType->Data1;
    /* The slot is claimed interlocked: two PDOs' queries on two
     * processors share the table. */
    limit = (ULONG)count;
    if (limit > 8) {
        limit = 8;
    }
    for (i = 0; i < limit; i++) {
        if (seen[i] == data1) {
            return;
        }
    }
    if (count < 8) {
        /* Reserved only while the table has room, so the count stops a
         * little past 8 rather than wrapping. */
        slot = InterlockedIncrement(&count) - 1;
        if (slot >= 0 && slot < 8) {
            seen[slot] = data1;
        }
    }
    XHCI_DBG_VALUE("hcd: QUERY_INTERFACE not answered, GUID Data1", data1);
    XHCI_DBG_VALUE("hcd: QUERY_INTERFACE not answered, version/size",
                   ((ULONG)stack->Parameters.QueryInterface.Version << 16) |
                       stack->Parameters.QueryInterface.Size);
#else
    UNREFERENCED_PARAMETER(stack);
#endif
}

/*
 * A QUERY_INTERFACE this device PDO does not answer, in the shipping log
 * (level 2) once per GUID per PDO, its first XHCI_USBDX_NOTE_QI_SLOTS
 * GUIDs: pdo.qi with the GUID's Data1, pdo.qi.vs with the location,
 * version and size (XhciUsbdxNoteQiVs).
 * Every one is counted. The IRP is answered with the status it came
 * with. A slot is claimed by the interlocked count, so a race can at
 * worst note one GUID twice and never more than the table's room. Zeroed
 * at the PDO's REMOVE (hcdPdoNotesReset). The pair under one hold of the
 * controller lock, so no other note falls between them. IRQL:
 * PASSIVE_LEVEL; called with no lock held.
 */
static VOID hcdQueryInterfaceNote(PHCD_DEVICE_PDO pdo,
                                  PIO_STACK_LOCATION stack)
{
    PHCD_CONTROLLER hc;
    KIRQL oldIrql;
    ULONG data1;
    ULONG vs;
    LONG slot;

    hc = pdo->Controller;
    if (hc == NULL || pdo->Deleted || pdo->DeletePending ||
        stack->Parameters.QueryInterface.InterfaceType == NULL) {
        return;
    }
    (VOID)InterlockedIncrement((PLONG)&hc->Core->Counters.PdoQiUnanswered);
    data1 = stack->Parameters.QueryInterface.InterfaceType->Data1;
    if (XhciUsbdxNoteSeen(pdo->NoteQi, (ULONG)pdo->NoteQiUsed,
                          XHCI_USBDX_NOTE_QI_SLOTS, data1) ||
        pdo->NoteQiUsed >= (LONG)XHCI_USBDX_NOTE_QI_SLOTS) {
        return;
    }
    slot = InterlockedIncrement((PLONG)&pdo->NoteQiUsed) - 1;
    if (slot < 0 || slot >= (LONG)XHCI_USBDX_NOTE_QI_SLOTS) {
        return;
    }
    pdo->NoteQi[slot] = data1;
    vs = XhciUsbdxNoteQiVs(pdo->Port, stack->Parameters.QueryInterface.Version,
                           stack->Parameters.QueryInterface.Size);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    XhciLogNoteLocked(&hc->Core->Hc, "pdo.qi", data1);
    XhciLogNoteLocked(&hc->Core->Hc, "pdo.qi.vs", vs);
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/* The notes' per-PDO bounds start again for the next driver loaded on the
 * device (each count and table of rdcu_hcd.h's NoteQi group, OwnClient and
 * Usbdx602), and so do IOCTL_RDCU_STREAMS_EXT's declarations (StreamDeclPipe
 * and the arrays beside it; design record 0011, section 5.2: a removal
 * ends them; plain stores, as the quiesce before this has waited out every
 * request of the PDO). At IRP_MN_REMOVE_DEVICE, which no other request of the PDO
 * overlaps in the PnP manager's order; a request a racing client sends
 * still only notes within the table's room. IRQL: PASSIVE_LEVEL.
 * The caller holds no spin lock; takes none (interlocked stores).
 */
static VOID hcdPdoNotesReset(PHCD_DEVICE_PDO pdo)
{
    ULONG i;

    for (i = 0; i < XHCI_USBDX_NOTE_QI_SLOTS; i++) {
        pdo->NoteQi[i] = 0;
    }
    for (i = 0; i < XHCI_USBDX_NOTE_IOCTL_SLOTS; i++) {
        pdo->NoteIoctl[i] = 0;
    }
    (VOID)InterlockedExchange((PLONG)&pdo->NoteQiUsed, 0);
    (VOID)InterlockedExchange((PLONG)&pdo->NoteIoctlUsed, 0);
    (VOID)InterlockedExchange((PLONG)&pdo->NoteV1, 0);
    (VOID)InterlockedExchange((PLONG)&pdo->NoteCap, 0);
    (VOID)InterlockedExchange((PLONG)&pdo->NoteStreams, 0);
    (VOID)InterlockedExchange((PLONG)&pdo->NoteUrbs, 0);
    (VOID)InterlockedExchange((PLONG)&pdo->OwnClient, 0);
    (VOID)InterlockedExchange((PLONG)&pdo->Usbdx602, 0);
    for (i = 0; i < 32; i++) {
        pdo->StreamDeclPipe[i] = NULL;
        pdo->StreamDeclDev[i] = NULL;
        pdo->StreamDeclIface[i] = 0;
        pdo->StreamDeclFlags[i] = 0;
    }
}

/*
 * A stop, query-remove, remove, cancel or surprise removal a device PDO
 * receives goes into the shipping log (level 2), so a Save Report taken
 * after a Safely Remove shows which devices the PnP manager stopped:
 * location << 16 | minor << 8 | listed << 2 | hub << 1 | function, the
 * location being the device's (hc->Ports' 1-based index: a root port up to
 * the root port count, a hub's port above it). Read before the IRP is
 * handled; the controller pointer as hcdPdoRemoved reads it. IRQL:
 * PASSIVE_LEVEL.
 * The caller holds no spin lock; takes none itself.
 */
static VOID hcdPdoPnpNote(PHCD_DEVICE_PDO pdo, UCHAR minor)
{
    PHCD_CONTROLLER hc;

    switch (minor) {
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_REMOVE_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
    case IRP_MN_STOP_DEVICE:
    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
        break;
    default:
        return;
    }
    hc = pdo->Controller;
    if (hc == NULL || pdo->Deleted || pdo->DeletePending) {
        return;
    }
    XhciLogNote(&hc->Core->Hc, "pnp.pdo",
                ((pdo->Port & 0xFFFFUL) << 16) | ((ULONG)minor << 8) |
                    ((pdo->Listed ? 1UL : 0UL) << 2) |
                    ((pdo->Hub ? 1UL : 0UL) << 1) |
                    (pdo->Function ? 1UL : 0UL));
}

/*
 * IRP_MN_QUERY_BUS_INFORMATION,
 * whose answer the PnP manager keeps as the devnode's BusTypeGuid,
 * LegacyBusType and BusNumber. Windows' own stacks were read at run time on
 * 2000, XP, 7 and 10: every root hub, hub and device PDO, a composite
 * device's included, answers GUID_BUS_TYPE_USB, PNPBus and bus number 0,
 * and so does a composite device's function PDO from XP on; on 2000 that
 * function PDO answers nothing. `function` asks for that one difference:
 * a function PDO answers only where WDM 1.20 (XP) is available, so on 98,
 * ME and 2000 the IRP keeps its status. IRQL: PASSIVE_LEVEL.
 */
static const GUID hcdGuidBusTypeUsb = {
    0x9D7DEBBCL, 0xC85D, 0x11D1,
    { 0x9E, 0xB4, 0x00, 0x60, 0x08, 0xC3, 0xA1, 0x9A }
};

/*
 * IRQL: PASSIVE_LEVEL (a PnP IRP). The caller holds no spin lock; takes none.
 */
NTSTATUS HcdPdoBusInformation(PIRP irp, ULONG function)
{
    PPNP_BUS_INFORMATION info;

    if (function && !(RdcuPlatIsNt() && IoIsWdmVersionAvailable(1, 0x20))) {
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);
    }
    info = (PPNP_BUS_INFORMATION)HcdPoolAllocHandedOff(
        sizeof(PNP_BUS_INFORMATION));
    if (info == NULL) {
        return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    }
    info->BusTypeGuid = hcdGuidBusTypeUsb;
    info->LegacyBusType = PNPBus;
    info->BusNumber = 0;
    return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)info);
}

/*
 * IRP_MJ_PNP at a device PDO (hcdDispatchPnp). IRQL: PASSIVE_LEVEL. The
 * caller holds no spin lock; takes none itself: each case's helper takes
 * PdoListLock or the controller lock and lets it go, and the Busy pin of a
 * REMOVE is a count, not a lock.
 */
NTSTATUS HcdDevicePdoPnp(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    PDEVICE_RELATIONS rel;
    NTSTATUS status;
    PWCHAR text;
    ULONG carried;
    ULONG orphan;
    ULONG n;

    stack = IoGetCurrentIrpStackLocation(irp);
    XHCI_DBG_VALUE("hcd: device PDO PnP minor", stack->MinorFunction);
    hcdPdoPnpNote(pdo, stack->MinorFunction);

    /* A hub's own name: the INF's model text replaces it once
     * the hub is installed. */
    if (pdo->Hub && stack->MinorFunction == IRP_MN_QUERY_DEVICE_TEXT &&
        stack->Parameters.QueryDeviceText.DeviceTextType ==
            DeviceTextDescription) {
        text = pdo->HubUsb3 ? hcdHandOff(L"USB 3 Hub (RDC)", 16)
                            : hcdHandOff(L"USB Hub (RDC)", 14);
        if (text == NULL) {
            return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
        }
        return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)text);
    }

    switch (stack->MinorFunction) {
    case IRP_MN_START_DEVICE:
        /* PnP holds the devnode across its own START, so the PDO and its
         * controller outlive the IRP's completion here. */
        carried = hcdCarryEnd(pdo);
        status = hcdPdoStartIrp(pdo, irp);
        if (carried && pdo->Controller != NULL) {
            hcdCarryAsk(pdo->Controller, pdo);
        }
        return status;

    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_QUERY_REMOVE_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_CANCEL_REMOVE_DEVICE:
        return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);

    case IRP_MN_STOP_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
        if (stack->MinorFunction == IRP_MN_SURPRISE_REMOVAL) {
            pdo->Surprised = 1;
        }
        pdo->Common.PnpState = HCD_PNP_STOPPED;
        /* Design record 0058: a list kept for this binding vouches for
         * nothing past it. */
        HcdUstorListDrop(pdo);
        HcdDoorDeviceStop(pdo, 0);
        hcdPdoQuiesce(pdo, 0);
        return HcdCompleteIrp(irp, STATUS_SUCCESS, 0);

    case IRP_MN_REMOVE_DEVICE:
        if (pdo->Dormant) {
            /* Removed while its controller was stopped: no device will
             * come back to it. Reported gone, then handled as any gone
             * PDO's REMOVE (hcdPdoRemoved). */
            hcdDormantRemoved(pdo);
        }
        pdo->Common.PnpState = HCD_PNP_REMOVED;
        HcdUstorListDrop(pdo);
        HcdDoorDeviceStop(pdo, 0);
        hcdPdoQuiesce(pdo, 1);
        hcdPdoNotesReset(pdo);
        pdo->Ghost = 0;
        HcdSuspPdoRundown(pdo);
        hcdPdoFunctionRelease(pdo);
        /*
         * The bookkeeping that reads the controller before the IRP
         * completes, and both inside a Busy pin taken once the quiesce has
         * waited Busy out: the completion may let PnP go on to a parent's
         * removal on another thread - an upper driver can complete a
         * pended REMOVE from a worker - whose release (HcdDevicePdoReleaseAll)
         * or a relations answer's deletion waits the pin out before it
         * clears Controller or deletes this PDO. Past the pin nothing reads
         * the PDO but an orphan's own deletion, which no other path owns
         * (its parent's release found no REMOVE received and left it).
         */
        (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
        orphan = hcdPdoRemoved(pdo);
        HcdCompleteIrp(irp, STATUS_SUCCESS, 0);
        (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
        if (orphan) {
            hcdPdoOrphanRemoved(pdo);
        }
        return STATUS_SUCCESS;

    case IRP_MN_QUERY_ID:
        return hcdDeviceQueryId(pdo, irp, stack->Parameters.QueryId.IdType);

    case IRP_MN_QUERY_DEVICE_TEXT:
        if (stack->Parameters.QueryDeviceText.DeviceTextType ==
            DeviceTextDescription) {
            /* Its product, function or interface string, else a generic
             * name. */
            for (n = 0; n < XHCI_TEXT_CHARS && pdo->Text[n] != 0; n++) {
            }
            if (n != 0) {
                text = hcdHandOff(pdo->Text, n + 1);
            } else if (pdo->Composite) {
                /* The name Microsoft's own INFs give the parent. */
                text = hcdHandOff(L"USB Composite Device", 21);
            } else {
                text = hcdHandOff(L"USB Device", 11);
            }
            if (text == NULL) {
                return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
            }
            return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)text);
        }
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);

    case IRP_MN_QUERY_CAPABILITIES:
        return hcdDeviceCapabilities(pdo, irp);

    case IRP_MN_QUERY_BUS_INFORMATION:
        return HcdPdoBusInformation(irp, pdo->Function ? 1UL : 0UL);

    case IRP_MN_QUERY_PNP_DEVICE_STATE:
        return HcdCompleteIrp(irp, STATUS_SUCCESS,
                              irp->IoStatus.Information);

    case IRP_MN_QUERY_DEVICE_RELATIONS:
        if (stack->Parameters.QueryDeviceRelations.Type ==
            TargetDeviceRelation) {
            rel = (PDEVICE_RELATIONS)HcdPoolAllocHandedOff(
                sizeof(DEVICE_RELATIONS));
            if (rel == NULL) {
                return HcdCompleteIrp(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
            }
            rel->Count = 1;
            rel->Objects[0] = pdo->Common.Self;
            ObReferenceObject(pdo->Common.Self);
            return HcdCompleteIrp(irp, STATUS_SUCCESS, (ULONG_PTR)rel);
        }
        /* Design record 0058, section 3, step 4 (a): the list the upper
         * stack made, copied as it arrived; the IRP completed as it
         * came. */
        if (stack->Parameters.QueryDeviceRelations.Type == BusRelations) {
            hcdUstorListKeep(pdo, irp);
        }
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);

    case IRP_MN_QUERY_INTERFACE:
        /* A composite parent is not on the data path: no client sits
         * above its FDO to call the bus interface. */
        if (!pdo->Composite &&
            HcdUrbIsUsbdiQuery(
                stack->Parameters.QueryInterface.InterfaceType)) {
            return HcdUrbQueryInterface(pdo, irp);
        }
        /* Windows 8's usbdex clients: no client on 98 SE to 7 asks it. */
        if (!pdo->Composite &&
            HcdUrbIsUsbdxQuery(
                stack->Parameters.QueryInterface.InterfaceType)) {
            return HcdUrbQueryUsbdx(pdo, irp);
        }
        hcdQueryInterfaceTrace(stack);
        hcdQueryInterfaceNote(pdo, stack);
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);

    default:
        return HcdCompleteIrp(irp, irp->IoStatus.Status,
                              irp->IoStatus.Information);
    }
}

/* The dispatch under the PDO's Busy count, raised before its Controller is
 * read and dropped once the IRP is completed or pended: the controller's
 * release and the PDO's STOP and REMOVE wait it out. IRQL:
 * PASSIVE_LEVEL. */
static NTSTATUS hcdDevicePdoPowerBusy(PHCD_DEVICE_PDO pdo, PIRP irp);

/*
 * IRP_MJ_POWER at a device PDO (hcdDispatchPower). IRQL: PASSIVE_LEVEL (the
 * PDO is DO_POWER_PAGABLE, hcdPdoNew). The caller holds no spin lock; takes none
 * itself (the Busy count is not a lock).
 */
NTSTATUS HcdDevicePdoPower(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    NTSTATUS status;

    (VOID)InterlockedIncrement((PLONG)&pdo->Busy);
    status = hcdDevicePdoPowerBusy(pdo, irp);
    (VOID)InterlockedDecrement((PLONG)&pdo->Busy);
    return status;
}

/*
 * The power dispatch's body, inside HcdDevicePdoPower's Busy count. IRQL:
 * PASSIVE_LEVEL. The caller holds no spin lock; takes none itself (the selective
 * suspend functions it calls take the controller lock and let it go).
 */
static NTSTATUS hcdDevicePdoPowerBusy(PHCD_DEVICE_PDO pdo, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    NTSTATUS status;

    stack = IoGetCurrentIrpStackLocation(irp);
    status = irp->IoStatus.Status;
    /* Selective suspend (rdcu_hcd_susp.c): the PDO's D-IRP and WAIT_WAKE,
     * with the switch on. Otherwise the answers below. */
    if (stack->MinorFunction == IRP_MN_SET_POWER &&
        stack->Parameters.Power.Type == DevicePowerState &&
        HcdSuspPdoSetPower(pdo, irp, &status)) {
        return status;
    }
    if (stack->MinorFunction == IRP_MN_WAIT_WAKE &&
        HcdSuspPdoWaitWake(pdo, irp, &status)) {
        return status;
    }
    if (stack->MinorFunction == IRP_MN_SET_POWER) {
        if (stack->Parameters.Power.Type == DevicePowerState) {
            pdo->Common.DevicePower =
                stack->Parameters.Power.State.DeviceState;
            (VOID)PoSetPowerState(pdo->Common.Self, DevicePowerState,
                                  stack->Parameters.Power.State);
        } else {
            /* A system state other than S0 settles a selective suspend
             * idle IRP and ends its episode; the state is published in the
             * same controller-lock hold (rdcu_hcd_susp.c). */
            if (!HcdSuspIdleSystem(pdo,
                                   stack->Parameters.Power.State.SystemState)) {
                pdo->Common.SystemPower =
                    stack->Parameters.Power.State.SystemState;
            }
        }
        status = STATUS_SUCCESS;
    } else if (stack->MinorFunction == IRP_MN_QUERY_POWER) {
        status = STATUS_SUCCESS;
    } else if (stack->MinorFunction == IRP_MN_WAIT_WAKE) {
        status = STATUS_NOT_SUPPORTED;
    }
    PoStartNextPowerIrp(irp);
    return HcdCompleteIrp(irp, status, irp->IoStatus.Information);
}
