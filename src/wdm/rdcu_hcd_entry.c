/*
 * rdcu_hcd_entry.c - DriverEntry, AddDevice and the dispatch table of
 * rdcuxhci.sys, the host controller bus driver. One driver object serves
 * every role: the controller's FDO, the root hub's FDO over the PDO the
 * controller creates, an external hub's FDO and a composite device's FDO;
 * AddDevice tells them apart by the PDO it is given.
 *
 * The image carries two strings read once in DriverEntry so the linker keeps
 * them: the flavour marker, RDCUXHCI_FLAVOUR_*, so that an image's flavour
 * can be read out of its bytes, and the version string.
 *
 * IRQL: DriverEntry, AddDevice, Unload and the PnP dispatch run at
 * PASSIVE_LEVEL. The power dispatch runs at PASSIVE_LEVEL because every object
 * this driver creates is DO_POWER_PAGABLE. HcdIoEnter, HcdIoLeave and
 * HcdCompleteIrp are callable at <= DISPATCH_LEVEL.
 *
 * Lock statements: a lock here is a spin lock or a lock of the contract. The
 * power gate (the controller thread's work pass) and the door gate (start and
 * stop) are events: a caller may hold one across a call that says no lock is
 * held, and a function says where it must run under one or outside it.
 */

#include "rdcu_hcd.h"
#include "rdcu_coex.h"
#include "rdcu_version.h"
#include "rdcuplatp.h"

#if defined(XHCI_FLAVOUR_QEMU)
#define HCD_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_QEMU"
#elif defined(XHCI_FLAVOUR_RELEASE)
#define HCD_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_RELEASE"
#else
#error "no build flavour was defined. src/sources derives XHCI_FLAVOUR_RELEASE or _QEMU from BUILD_ALT_DIR (the debug flavour was retired with task 45.45); build through scripts\build-driver.cmd."
#endif

static volatile const char HcdFlavourMarker[] = HCD_FLAVOUR_NAME;

static volatile const char HcdVersionString[] = "rdcuxhci " XHCI_VER_STR;

PDRIVER_OBJECT HcdDriverObject;
ULONG HcdImageTimeLow;
ULONG HcdImageTimeHigh;

static LONG hcdFdoSerial;

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath);
static NTSTATUS NTAPI hcdAddDevice(PDRIVER_OBJECT DriverObject,
                                   PDEVICE_OBJECT Pdo);
static VOID NTAPI hcdUnload(PDRIVER_OBJECT DriverObject);
static NTSTATUS NTAPI hcdDispatchPnp(PDEVICE_OBJECT DeviceObject, PIRP Irp);
static NTSTATUS NTAPI hcdDispatchPower(PDEVICE_OBJECT DeviceObject, PIRP Irp);
static NTSTATUS NTAPI hcdDispatchOther(PDEVICE_OBJECT DeviceObject, PIRP Irp);

/* Takes the outstanding-I/O count; refuses at a removed controller. IRQL:
 * <= DISPATCH_LEVEL; takes no lock of its own, and the caller's lock state does not
 * matter (an interlocked count, and the event set only when the count falls
 * to 0). */
ULONG HcdIoEnter(PHCD_CONTROLLER hc)
{
    (VOID)InterlockedIncrement(&hc->OutstandingIo);
    if (hc->Common.PnpState == HCD_PNP_REMOVED) {
        HcdIoLeave(hc);
        return 0;
    }
    return 1;
}

/* Lets go the outstanding-I/O count. IRQL: <= DISPATCH_LEVEL; takes no
 * lock, and any the caller holds stays held (an interlocked count, and an
 * event set that never waits). */
VOID HcdIoLeave(PHCD_CONTROLLER hc)
{
    if (InterlockedDecrement(&hc->OutstandingIo) == 0) {
        (VOID)KeSetEvent(&hc->RemoveEvent, IO_NO_INCREMENT, FALSE);
    }
}

/* Completes an IRP with the given status. IRQL: <= DISPATCH_LEVEL
 * (IoCompleteRequest's limit); takes no lock of its own, HcdUrbOut's leaf
 * lock of the qemu flavour aside; the completion routines above this driver
 * run inside the call. */
NTSTATUS HcdCompleteIrp(PIRP irp, NTSTATUS status, ULONG_PTR information)
{
    irp->IoStatus.Status = status;
    irp->IoStatus.Information = information;
    /* Every URB this completes was refused or answered at the dispatch,
     * its header written with another status or not at all and its packets
     * never, so a USBD_STATUS_CANCELED of 0x00010000 here is the client's
     * own, left in a URB it reuses, and keeps its value: the cancelled
     * status is rewritten to the chosen one only in fields the completing
     * path wrote itself (HcdUrbOut, passed 0 here). */
    HcdUrbOut(irp, 0UL);
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return status;
}

/* Passes an IRP to the lower driver. IRQL: <= DISPATCH_LEVEL; takes no lock
 * of its own, and the lower driver's dispatch runs inside the call. */
NTSTATUS HcdPassDown(PHCD_CONTROLLER hc, PIRP irp)
{
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(hc->LowerDevice, irp);
}

/* IRQL: PASSIVE_LEVEL (the system's load of the image); takes no lock of its own and
 * holds no spin lock on entry: it only initialises this image's locks and state. */
NTSTATUS
DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    LARGE_INTEGER now;
    ULONG i;

    /* The platform's facts first (design record 0025, section 9.2): with
     * no path too (0 and 0), so a 64-bit image is NT's whatever the path. */
    RDCU_PLAT_INIT_PATH(RegistryPath);
    /* Every two-way flag of the image is the platform answer's now, and
     * several have on one side a path made for one kernel alone (the 9x
     * Plug and Play order of the carry and the late delete, the thread's
     * object waited for on NT, NT's machine-wide key): an answer
     * neither VMM nor NT refuses the load, before anything is held, as
     * rdcucm.sys and rdcuehci.sys do (design record 0025, section 9.4). */
    if (!RdcuPlatIsVmm() && !RdcuPlatIsNt()) {
        return STATUS_UNSUCCESSFUL;
    }

    if (HcdFlavourMarker[0] != 'R' || HcdVersionString[0] != 'r') {
        return STATUS_UNSUCCESSFUL;
    }

    HcdDriverObject = DriverObject;
    /* The image's start time for the query's lifetime part (rdcu_qry.h),
     * its two words copied, no arithmetic: two answers whose words differ
     * were made by different starts. */
    KeQuerySystemTime(&now);
    HcdImageTimeLow = now.LowPart;
    HcdImageTimeHigh = (ULONG)now.HighPart;
    HcdPoolInit(RegistryPath);
    /* The boot ledger of the DMA memory controllers could name
     * (rdcu_hcd_dma.c), before any controller is added: one for the image,
     * since a controller removed and found again is a new FDO. */
    HcdDmaLedgerInit(DriverObject);
    /* Task 49.24: XhciInterruptMode 4's image-wide state (hcd_msg4.c);
     * the library and the core wait for the first mode-4 start. */
    HcdMsg4Init();
    HcdMsgNtInit(RegistryPath);
    HcdUrbInit();
    HcdPdoRetireInit();
    HcdSuspDriverInit();
    HcdSerialInit();
    /* Design record 0058: its state only; nothing is registered here. */
    HcdUstorInit(DriverObject);
    HcdDoorInit();
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) {
        DriverObject->MajorFunction[i] = hcdDispatchOther;
    }
    DriverObject->MajorFunction[IRP_MJ_PNP] = hcdDispatchPnp;
    DriverObject->MajorFunction[IRP_MJ_POWER] = hcdDispatchPower;
    DriverObject->DriverExtension->AddDevice = hcdAddDevice;
    DriverObject->DriverUnload = hcdUnload;
    return STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL; takes no lock of its own and holds no spin lock while it
 * waits for the idle callback threads and the shutdown device's thread to
 * leave (the callees take their own locks and let them go before they wait). */
static VOID NTAPI hcdUnload(PDRIVER_OBJECT DriverObject)
{
    UNREFERENCED_PARAMETER(DriverObject);
    /* An idle callback thread a stop abandoned inside a client's callback
     * still runs in this image: the unload waits for each such thread to
     * leave before the image goes (rdcu_hcd_susp.c). */
    HcdSuspDriverUnload();
    /* Design record 0058: its thread's end waited for, before the image
     * goes. */
    HcdUstorUnload();
    /* Task 50.27 (record 15 section 4.5.21): the library's copy ended
     * last, once nothing of the driver can call it. */
    HcdMsgNtEnd();
}

/* IRQL: PASSIVE_LEVEL (the PnP manager's system thread); takes no lock of
 * its own and holds no spin lock on entry: it creates the FDO and initialises its
 * extension; callees take their own locks briefly (TimerTableLock and
 * DeferLock in HcdControllerInitObjects, hcdSerialLock in
 * HcdSerialControllerAdd). */
static NTSTATUS NTAPI hcdAddDevice(PDRIVER_OBJECT DriverObject,
                                   PDEVICE_OBJECT Pdo)
{
    PDEVICE_OBJECT fdo;
    PHCD_CONTROLLER hc;
    NTSTATUS status;
    UNICODE_STRING name;
    WCHAR nameBuffer[32];
    ULONG serial;
    ULONG fdoSerial;
    ULONG n;
    ULONG d;
    WCHAR digits[12];
    static const WCHAR prefix[] = L"\\Device\\RDCUXHC";

    /* A PDO of this driver's own is the root hub's: the second role. */
    if (Pdo->DriverObject == DriverObject) {
        /* Or an external hub's: the third role; or a composite device's:
         * the fourth. */
        if (((PHCD_COMMON)Pdo->DeviceExtension)->Kind == HCD_KIND_DEVICE_PDO) {
            return HcdHubAddDevice(DriverObject, Pdo);
        }
        return HcdRootHubAddDevice(DriverObject, Pdo);
    }

    /* Named, because the controller's \DosDevices name (HCD<n> on 98 SE
     * and ME, RDCUXHC<k> on NT) must point at a name (rdcu_hcd_door.c);
     * usbport names its FDO \Device\USBFDO-<n> for its \DosDevices\HCD<n>. */
    /* One read of the counter for the name and FdoSerial both: a second
     * controller's AddDevice may bump it in between, and the door's link
     * must name this FDO (rdcu_hcd_door.c). */
    fdoSerial = (ULONG)InterlockedIncrement(&hcdFdoSerial);
    serial = fdoSerial;
    n = 0;
    for (d = 0; prefix[d] != 0; d++) {
        nameBuffer[n++] = prefix[d];
    }
    d = 0;
    do {
        digits[d++] = (WCHAR)(L'0' + (serial % 10UL));
        serial /= 10UL;
    } while (serial != 0 && d < 11);
    while (d > 0) {
        nameBuffer[n++] = digits[--d];
    }
    nameBuffer[n] = 0;
    RtlInitUnicodeString(&name, nameBuffer);
    status = IoCreateDevice(DriverObject, sizeof(HCD_CONTROLLER), &name,
                            FILE_DEVICE_CONTROLLER, 0, FALSE, &fdo);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    /* IoCreateDevice zeroes the extension; no RtlZeroMemory, which the DDK
     * spells as memset and which would arrive as an unlisted import. */
    hc = (PHCD_CONTROLLER)fdo->DeviceExtension;
    /* The core's state first: every later step may touch its fields. Made
     * through the contract (design record 0060, step W3): the front picks
     * the xHCI core by the class, the only one this driver's INFs bind;
     * the vendor, device and revision are not read before the stack below
     * exists, so the identity carries the class alone (question 1526). */
    {
        RDCU_PCI_ID id;

        id.Vendor = 0;
        id.Device = 0;
        id.Class = RDCU_PCI_CLASS_XHCI;
        id.Revision = 0;
        hc->Ctl = NULL;
        /* The contract events' lock before the create, whose core sets an
         * event of its own (rdcu_hcd_svc.c, RdcuSvcEventSet). */
        KeInitializeSpinLock(&hc->DeferLock);
        if (RdcuCtlCreate((RDCU_HOST *)hc, &id, &hc->Ctl) != RDCU_OK ||
            hc->Ctl == NULL) {
            IoDeleteDevice(fdo);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        hc->Core = RdcuXhciCore(hc->Ctl);
    }
    hc->Common.Kind = HCD_KIND_CONTROLLER_FDO;
    hc->Common.Self = fdo;
    hc->Common.PnpState = HCD_PNP_ADDED;
    hc->Common.DevicePower = PowerDeviceD3;
    hc->Common.SystemPower = PowerSystemWorking;
    hc->Pdo = Pdo;
    hc->FdoSerial = fdoSerial;
    hc->OutstandingIo = 1;
    KeInitializeEvent(&hc->RemoveEvent, NotificationEvent, FALSE);
    HcdControllerInitObjects(hc);
    /* The requirements filter's mode, read here in AddDevice's system
     * thread, so that this FDO's first IRP_MN_FILTER_RESOURCE_REQUIREMENTS,
     * which PnP sends before the first start, has it. */
    HcdMsiAddDevice(hc);

    if (!HcdWorkAllocate(hc->PowerWork, fdo) ||
        !HcdWorkAllocate(hc->PowerWorkD0, fdo)) {
        status = STATUS_INSUFFICIENT_RESOURCES;
        goto fail;
    }
    hc->LowerDevice = IoAttachDeviceToDeviceStack(fdo, Pdo);
    if (hc->LowerDevice == NULL) {
        status = STATUS_NO_SUCH_DEVICE;
        goto fail;
    }

    /* On NT 6 the controller's identity and RdcUsbXhciMsiAvoid (Linux's
     * XHCI_BROKEN_MSI quirk) for this FDO's first requirements filter,
     * read through the PCI PDO now that the stack exists. */
    HcdQuirkAddDevice(hc);
    /* On 64-bit XP and Server 2003 the offer of the interrupt input the
     * chipset routes the controller's pin to (its GSI), for this FDO's
     * requirements filters, read now that the stack exists. */
    HcdNoRouteAddDevice(hc);
    HcdSerialControllerAdd(hc);
    fdo->Flags |= DO_POWER_PAGABLE;
    fdo->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;

fail:
    HcdWorkFree(hc->PowerWorkD0);
    HcdWorkFree(hc->PowerWork);
    RdcuCtlDestroy(hc->Ctl);
    hc->Ctl = NULL;
    hc->Core = NULL;
    IoDeleteDevice(fdo);
    return status;
}

/* IRQL: PASSIVE_LEVEL; takes no lock of its own and holds no spin lock on entry:
 * the handler its kind names takes what it needs. */
static NTSTATUS NTAPI hcdDispatchPnp(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PHCD_COMMON common;

    common = (PHCD_COMMON)DeviceObject->DeviceExtension;
    if (common->Kind == HCD_KIND_CONTROLLER_FDO) {
        return HcdControllerPnp((PHCD_CONTROLLER)common, Irp);
    }
    if (common->Kind == HCD_KIND_ROOTHUB_PDO) {
        return HcdRootHubPdoPnp((PHCD_ROOTHUB_PDO)common, Irp);
    }
    if (common->Kind == HCD_KIND_ROOTHUB_FDO) {
        return HcdRootHubFdoPnp((PHCD_ROOTHUB_FDO)common, Irp);
    }
    if (common->Kind == HCD_KIND_DEVICE_PDO) {
        return HcdDevicePdoPnp((PHCD_DEVICE_PDO)common, Irp);
    }
    /* A composite device's FDO is the hub FDO's code. */
    if (common->Kind == HCD_KIND_HUB_FDO ||
        common->Kind == HCD_KIND_COMPOSITE_FDO) {
        return HcdHubFdoPnp((PHCD_HUB_FDO)common, Irp);
    }
    return HcdCompleteIrp(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
}

/* IRQL: PASSIVE_LEVEL (every object of this driver is DO_POWER_PAGABLE, so
 * the power manager calls it there); takes no lock of its own and holds
 * none on entry: the handler its kind names takes what it needs. */
static NTSTATUS NTAPI hcdDispatchPower(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PHCD_COMMON common;

    common = (PHCD_COMMON)DeviceObject->DeviceExtension;
    if (common->Kind == HCD_KIND_CONTROLLER_FDO) {
        return HcdControllerPower((PHCD_CONTROLLER)common, Irp);
    }
    if (common->Kind == HCD_KIND_ROOTHUB_PDO) {
        return HcdRootHubPdoPower((PHCD_ROOTHUB_PDO)common, Irp);
    }
    if (common->Kind == HCD_KIND_ROOTHUB_FDO) {
        return HcdRootHubFdoPower((PHCD_ROOTHUB_FDO)common, Irp);
    }
    if (common->Kind == HCD_KIND_DEVICE_PDO) {
        return HcdDevicePdoPower((PHCD_DEVICE_PDO)common, Irp);
    }
    if (common->Kind == HCD_KIND_HUB_FDO ||
        common->Kind == HCD_KIND_COMPOSITE_FDO) {
        return HcdHubFdoPower((PHCD_HUB_FDO)common, Irp);
    }
    PoStartNextPowerIrp(Irp);
    return HcdCompleteIrp(Irp, Irp->IoStatus.Status, Irp->IoStatus.Information);
}

/* Everything that is neither PnP nor power. The door (rdcu_hcd_door.c)
 * takes CREATE, CLOSE, CLEANUP and DEVICE_CONTROL on both FDOs; the
 * controller FDO forwards the rest to the PCI stack (IRP_MJ_SYSTEM_CONTROL is
 * the one that arrives there); IRP_MJ_SYSTEM_CONTROL on the other kinds is
 * passed down by an FDO and completed untouched by a PDO, a device PDO's
 * own WMI block excepted.
 * IRQL: <= DISPATCH_LEVEL, since a function driver may send an internal
 * device control at DISPATCH_LEVEL (rdcu_hcd_urb.c); the door's requests
 * arrive at PASSIVE_LEVEL. Takes no lock of its own and holds no spin lock on
 * entry; for the controller's FDO it takes the outstanding-I/O count, not a
 * lock, around the door's ioctl or the pass down. */
static NTSTATUS NTAPI hcdDispatchOther(PDEVICE_OBJECT DeviceObject, PIRP Irp)
{
    PHCD_COMMON common;
    PHCD_CONTROLLER hc;
    NTSTATUS status;
    UCHAR major;

    common = (PHCD_COMMON)DeviceObject->DeviceExtension;
    major = IoGetCurrentIrpStackLocation(Irp)->MajorFunction;
    /* The boot's DMA ledger record carries only its Kind of HCD_COMMON. */
    if (common->Kind == HCD_KIND_LEDGER) {
        return HcdDmaLedgerDispatch(Irp);
    }
    /* Design record 0058, section 4: the shutdown device carries only its
     * Kind too. */
    if (common->Kind == HCD_KIND_USTOR) {
        return HcdUstorDispatch(Irp);
    }
    if (common->Kind == HCD_KIND_DEVICE_PDO &&
        major == IRP_MJ_INTERNAL_DEVICE_CONTROL) {
#if defined(XHCI_FLAVOUR_QEMU)
        /* The test build's per-request log: the arrival, before any
         * branch, so every request is logged whichever path ends it. */
        HcdQemuUrbIn(Irp);
#endif
        /* A hub's PDO takes no URB: the bus owns the hub, and nothing
         * above its FDO sends one. A composite parent's takes only its own
         * FDO's descriptor reads and SELECT_CONFIGURATION, sent down the
         * composite devnode's stack as Microsoft's composite parent sends
         * them, so a lower filter there sees them; its functions' PDOs
         * carry the device's traffic. */
        if (((PHCD_DEVICE_PDO)common)->Composite) {
            return HcdCompositePdoInternalIoctl((PHCD_DEVICE_PDO)common, Irp);
        }
        if (HcdPdoIsParent((PHCD_DEVICE_PDO)common)) {
            return HcdCompleteIrp(Irp, STATUS_NOT_SUPPORTED, 0);
        }
        /* The function-driver contract (rdcu_hcd_urb.c). */
        return HcdDevicePdoInternalIoctl((PHCD_DEVICE_PDO)common, Irp);
    }
    /* A hub door's CLEANUP cancels what its closing handle has queued. */
    if (common->Kind == HCD_KIND_ROOTHUB_FDO && major == IRP_MJ_CLEANUP) {
        return HcdRootHubFdoCleanup((PHCD_ROOTHUB_FDO)common, Irp);
    }
    if (common->Kind == HCD_KIND_HUB_FDO && major == IRP_MJ_CLEANUP) {
        return HcdHubFdoCleanup((PHCD_HUB_FDO)common, Irp);
    }
    if ((common->Kind == HCD_KIND_CONTROLLER_FDO ||
         common->Kind == HCD_KIND_ROOTHUB_FDO ||
         common->Kind == HCD_KIND_HUB_FDO) &&
        (major == IRP_MJ_CREATE || major == IRP_MJ_CLOSE ||
         major == IRP_MJ_CLEANUP)) {
        return HcdDoorCreateClose(Irp);
    }
    /* NT 3.1 to 4.0: a hub's name is its PDO's, and an open that asks for
     * no access comes here and not to the FDO above (issue 0123). */
    if (RdcuCoexHubOpens(HcdPoolLegacyNt() ? 1U : 0U,
                         (common->Kind == HCD_KIND_ROOTHUB_PDO ||
                          (common->Kind == HCD_KIND_DEVICE_PDO &&
                           ((PHCD_DEVICE_PDO)common)->Hub)) ? 1U : 0U,
                         major)) {
        return HcdDoorCreateClose(Irp);
    }
    /* WMI: no FDO of this driver is a WMI provider, so its FDOs pass
     * IRP_MJ_SYSTEM_CONTROL down - the controller's below, with the rest -
     * and its PDOs complete it with the status it came with, but for a
     * device PDO's own block (rdcu_hcd_door.c, HcdDoorDeviceWmi). Driver
     * Verifier's started-stack WMI test stops with C9 0x220 when an FDO
     * completes it instead. */
    if (major == IRP_MJ_SYSTEM_CONTROL) {
        if (common->Kind == HCD_KIND_ROOTHUB_FDO) {
            return HcdRootHubFdoSystemControl((PHCD_ROOTHUB_FDO)common, Irp);
        }
        /* A composite FDO is rdcu_hcd_hubfdo.c's code too and no
         * WMI provider either: down to the composite parent's PDO. */
        if (common->Kind == HCD_KIND_HUB_FDO ||
            common->Kind == HCD_KIND_COMPOSITE_FDO) {
            return HcdHubFdoSystemControl((PHCD_HUB_FDO)common, Irp);
        }
        /* A device PDO answers its own WMI block on Vista and later
         * (design record 0014) and completes the rest untouched. */
        if (common->Kind == HCD_KIND_DEVICE_PDO) {
            return HcdDoorDeviceWmi((PHCD_DEVICE_PDO)common, Irp);
        }
        if (common->Kind == HCD_KIND_ROOTHUB_PDO) {
            return HcdCompleteIrp(Irp, Irp->IoStatus.Status,
                                  Irp->IoStatus.Information);
        }
    }
    if (common->Kind == HCD_KIND_ROOTHUB_FDO &&
        major == IRP_MJ_DEVICE_CONTROL) {
        return HcdRootHubFdoDeviceControl((PHCD_ROOTHUB_FDO)common, Irp);
    }
    if (common->Kind == HCD_KIND_HUB_FDO &&
        major == IRP_MJ_DEVICE_CONTROL) {
        return HcdHubFdoDeviceControl((PHCD_HUB_FDO)common, Irp);
    }
    if (common->Kind != HCD_KIND_CONTROLLER_FDO) {
        return HcdCompleteIrp(Irp, STATUS_NOT_SUPPORTED, 0);
    }
    hc = (PHCD_CONTROLLER)common;
    if (!HcdIoEnter(hc)) {
        return HcdCompleteIrp(Irp, STATUS_DELETE_PENDING, 0);
    }
    if (major == IRP_MJ_DEVICE_CONTROL) {
        status = HcdDoorControllerIoctl(hc, Irp);
    } else {
        status = HcdPassDown(hc, Irp);
    }
    HcdIoLeave(hc);
    return status;
}
