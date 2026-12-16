/*
 * cm_entry.c - DriverEntry, AddDevice and the dispatch table of
 * rdcucm.sys (cm.h has its roles and other kinds of device object).
 *
 * The image carries the flavour marker RDCUXHCI_FLAVOUR_* that
 * scripts\check-flavour-marker.ps1 and make-packages.ps1 read out of the
 * bytes, from the define src\cm\sources derives from BUILD_ALT_DIR as
 * src\sources does for rdcuxhci.sys, and the package version string.
 *
 * IRQL: DriverEntry, AddDevice, Unload, the PnP and power dispatch,
 * CmForwardSync, CmWaitEvent and CmWaitEventMs at PASSIVE_LEVEL;
 * CmCompleteIrp, CmZero, CmRelativeMs and the other dispatch routines at
 * <= DISPATCH_LEVEL.
 */

#include "rdcu_cm.h"
#if defined(_X86_)
#define RDCU_READ_9X_VERSION
#include "../net/ndis5/rdcu_n5_fe.h"
#endif
#include "../rdcu_version.h"
#include "../rdcu_coex.h"
#include "rdcu_cm_nvlink.h"
#include "cm_ports.h"
#include "cm_oscp.h"

#if defined(XHCI_FLAVOUR_QEMU)
#define CM_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_QEMU"
#elif defined(XHCI_FLAVOUR_RELEASE)
#define CM_FLAVOUR_NAME "RDCUXHCI_FLAVOUR_RELEASE"
#else
#error "no build flavour was defined. src/cm/sources derives XHCI_FLAVOUR_RELEASE or _QEMU from BUILD_ALT_DIR (the debug flavour was retired with task 45.45); build through scripts\build-driver.cmd."
#endif

static volatile const char CmFlavourMarker[] = CM_FLAVOUR_NAME;
static volatile const char CmVersionString[] = "rdcucm " XHCI_VER_STR;

PDRIVER_OBJECT CmDriverObject;
PDEVICE_OBJECT CmResidentObject;

/* ---- the kept child's driver-wide part (design record 31 section 4.10,
 * task 48.29): the system, the detach owner and the callback ---- */

ULONG CmKeptOn;
BOOLEAN CmVmmHosted;
BOOLEAN CmWin98Fe;
static FAST_IO_DISPATCH cmFastIo;
static KSPIN_LOCK cmDetachLock;

/* IRQL: PASSIVE_LEVEL in DriverEntry after pool initialization. No locks.
 * The answers are fixed before dispatch is installed. */
static VOID cmRead9xPlatform(VOID)
{
#if defined(_X86_)
    RDCU_N5_VERSION version = { 0, 0, 0 };
    ULONG vmmVersion;

    if (RdcuPlatIsVmm()) {
        vmmVersion = CmVmmVersion();
        /* The hosted naming rule applies only to Windows 95. */
        CmVmmHosted = (BOOLEAN)(vmmVersion == 0x0400UL && CmVmmHasHost());
        RdcuRead9xVersion(&version, vmmVersion);
        CmWin98Fe = (BOOLEAN)RdcuPlatIs98Fe(version.Major, version.Minor,
                                          version.Build, vmmVersion);
    }
#endif
}

/* IRQL: <= DISPATCH_LEVEL (KeInitializeEvent); called by each AddDevice
 * that makes an attached object (cm_filt.c, cm_nhi.c, cm_oscnt.c,
 * cm_reenum.c) on its new extension, which no other path reaches yet, so
 * no lock is needed or held. */
VOID CmCommonInit(PCM_COMMON common)
{
    common->Detach = CM_DETACH_NONE;
    KeInitializeEvent(&common->DetachDone, NotificationEvent, FALSE);
}

/* IRQL: PASSIVE_LEVEL, since with `wait` (every caller passes TRUE) it
 * waits on DetachDone. Called with no spin lock held: by cm_filt.c (its
 * removal and CmFilterDetachCb), by the removals of cm_nhi.c and
 * cm_oscnt.c, and by cmFastIoDetach; it takes cmDetachLock itself and
 * releases it before IoDetachDevice and before the wait. */
BOOLEAN CmDetachOnce(PCM_COMMON common, BOOLEAN wait)
{
    KIRQL irql;
    ULONG was;

    KeAcquireSpinLock(&cmDetachLock, &irql);
    was = common->Detach;
    if (was == CM_DETACH_NONE) {
        common->Detach = CM_DETACH_CLAIMED;
    }
    KeReleaseSpinLock(&cmDetachLock, irql);
    if (was == CM_DETACH_NONE) {
        IoDetachDevice(common->Lower);
        KeAcquireSpinLock(&cmDetachLock, &irql);
        common->Detach = CM_DETACH_DONE;
        KeReleaseSpinLock(&cmDetachLock, irql);
        KeSetEvent(&common->DetachDone, IO_NO_INCREMENT, FALSE);
        return TRUE;
    }
    if (wait) {
        (VOID)CmWaitEvent(&common->DetachDone, 0);
    }
    return FALSE;
}

/*
 * The I/O manager's notice that the object below one of this driver's
 * attached objects is being deleted (FastIoDetachDevice; set only with
 * CmKeptOn): the filters and children are cm_filt.c's; the NHI's and a
 * mailbox member's object is detached here, and its removal in progress
 * (the object below deleted inside its forwarded removal) skips its own
 * detach and deletes it. The I/O manager calls it from IoDeleteDevice,
 * at PASSIVE_LEVEL.
 * IRQL: PASSIVE_LEVEL; no lock of this driver held by its caller, the I/O
 * manager.
 */
static VOID cmFastIoDetach(PDEVICE_OBJECT source, PDEVICE_OBJECT target)
{
    PCM_COMMON common;

    if (source == NULL || source->DriverObject != CmDriverObject) {
        return;
    }
    common = (PCM_COMMON)source->DeviceExtension;
    if (common->Kind == CM_KIND_FILTER || common->Kind == CM_KIND_CHILD) {
        CmFilterDetachCb((PCM_FILTER)common, target);
        return;
    }
    if ((common->Kind == CM_KIND_NHI || common->Kind == CM_KIND_MEMBER) &&
        common->Lower == target) {
        /* Detached when this returns, whoever claimed it (K6). */
        (VOID)CmDetachOnce(common, TRUE);
    }
}

/* The hardware id list IoGetDeviceProperty returns for a PCI function:
 * four or five ids of about 50 characters each. A longer list is read as
 * no list (CM_ROLE_NONE). */
#define CM_ID_CHARS 512

/* IRQL: any; it touches only the bytes it is given and takes no lock, so it
 * may be called with any lock held (its callers' locks are theirs). */
VOID CmZero(PVOID p, ULONG n)
{
    PUCHAR b;
    ULONG i;

    b = (PUCHAR)p;
    for (i = 0; i < n; i++) {
        b[i] = 0;
    }
}

/* IRQL: <= DISPATCH_LEVEL (IoCompleteRequest). It takes no lock, and its
 * callers, in eight files, hold no spin lock at the call: each gives back
 * the locks it took before it completes the IRP. */
NTSTATUS CmCompleteIrp(PIRP irp, NTSTATUS status, ULONG_PTR information)
{
    irp->IoStatus.Status = status;
    irp->IoStatus.Information = information;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return status;
}

/* CmForwardSync's completion routine. IRQL: <= DISPATCH_LEVEL, as the I/O
 * manager calls completion routines; no lock of this driver held. */
static NTSTATUS cmSignal(PDEVICE_OBJECT device, PIRP irp, PVOID context)
{
    UNREFERENCED_PARAMETER(device);
    UNREFERENCED_PARAMETER(irp);
    KeSetEvent((PKEVENT)context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* The IRP passed down and waited for; the caller completes it. IRQL:
 * PASSIVE_LEVEL (it waits); called from PnP dispatch paths with no spin
 * lock held, as the wait requires. */
NTSTATUS CmForwardSync(PCM_COMMON common, PIRP irp)
{
    KEVENT done;

    KeInitializeEvent(&done, NotificationEvent, FALSE);
    IoCopyCurrentIrpStackLocationToNext(irp);
    CM_SET_COMPLETION_ALWAYS(irp, cmSignal, &done);
    (VOID)IoCallDriver(common->Lower, irp);
    (VOID)CmWaitEvent(&done, 0);
    return irp->IoStatus.Status;
}

/* hcd_svc.c's HcdRelativeMs, for this image. IRQL: any; it touches only
 * its arguments and takes no lock, so it may be called with any lock held. */
VOID CmRelativeMs(PLARGE_INTEGER due, ULONG ms)
{
    ULONG ticks;

    if (ms > 400000UL) {
        ms = 400000UL;
    }
    ticks = ms * CM_CLOCK_UNITS_PER_MS;
    due->LowPart = 0UL - ticks;
    due->HighPart = (ticks == 0) ? 0 : -1;
}

/*
 * hcd_svc.c's HcdWaitEvent, for this image. Windows 98 can end
 * KeWaitForSingleObject with an undocumented 0xFFFFFFFF and the event
 * unsignalled (win98-wdm.md, "Win98/98 SE status"); a caller that went on
 * from there would leave a stack event for a completion routine to set in
 * a dead frame, free an IRP still below it, free or delete what a thread,
 * a DPC or a dispatch still uses, or enter a gate another party holds. A
 * 1 ms delay follows each unsatisfied return, so a wait that keeps ending
 * at once yields the processor rather than spinning.
 *
 * `bound` 0 waits until the event is satisfied: for an event a completion
 * routine, a leaving thread or a draining count is owed to set, any return
 * before that is worse than waiting on. A gate passes CM_GATE_WAIT_BOUND,
 * because win98-wdm.md knows no remedy for the nested-block case and warns
 * against an unbounded retry there, which would wedge the gate's every
 * later caller too; after `bound` unsatisfied returns in a row the wait is
 * abandoned, and the caller, which does not hold the gate then, neither
 * enters nor releases it.
 * IRQL: PASSIVE_LEVEL (an unbounded KeWaitForSingleObject and
 * KeDelayExecutionThread); a caller holds no spin lock, as the wait
 * requires.
 */
ULONG CmWaitEvent(PKEVENT event, ULONG bound)
{
    LARGE_INTEGER due;
    ULONG missed;

    missed = 0;
    while (KeWaitForSingleObject(event, Executive, KernelMode, FALSE,
                                 NULL) != STATUS_SUCCESS) {
        missed++;
        if (bound != 0 && missed >= bound) {
            break;
        }
        CmRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    return missed;
}

/*
 * A timed wait whose time is the clock's, not the count of its returns:
 * an unsatisfied return before the time is up (Windows 98's, above) is
 * followed by a 1 ms delay and a wait for what is left, so it neither
 * ends the wait early nor spins.
 * IRQL: PASSIVE_LEVEL (a timed KeWaitForSingleObject and
 * KeDelayExecutionThread); a caller holds no spin lock, as the wait
 * requires.
 */
BOOLEAN CmWaitEventMs(PKEVENT event, ULONG ms)
{
    LARGE_INTEGER due;
    LARGE_INTEGER from;
    LARGE_INTEGER now;
    ULONG tickUs;
    ULONG ticks;
    ULONG spent;
    ULONG left;
    NTSTATUS status;

    if (ms > 400000UL) {
        ms = 400000UL;
    }
    tickUs = KeQueryTimeIncrement() / 10UL;
    if (tickUs == 0) {
        tickUs = 1;
    }
    KeQueryTickCount(&from);
    for (;;) {
        KeQueryTickCount(&now);
        ticks = now.LowPart - from.LowPart;
        if (ticks >= 0xFFFFFFFFUL / tickUs) {
            spent = ms;
        } else {
            spent = ticks * tickUs / 1000UL;
        }
        left = (spent < ms) ? ms - spent : 0;
        CmRelativeMs(&due, left);
        status = KeWaitForSingleObject(event, Executive, KernelMode, FALSE,
                                       &due);
        if (status == STATUS_SUCCESS) {
            return TRUE;
        }
        if (status == STATUS_TIMEOUT || left == 0) {
            return FALSE;
        }
        CmRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
}

/* TRUE when a bridge filter of this driver is already on the PDO's stack:
 * a bridge the filter INF names and whose LowerFilters value the mark
 * service wrote calls AddDevice twice, once as a lower and once as an
 * upper filter. Until task 45.12 the first object served both (decision
 * M15); since then the lower call is the child (CmRolePlace, design record
 * 33 section 4.4) and this guards the upper one against a second bridge
 * filter. The stack is being built by the PnP manager, which is this
 * call's caller, so it holds still. PASSIVE_LEVEL. IRQL:
 * PASSIVE_LEVEL, called by cmAddDevice; no lock held. */
static BOOLEAN cmBridgeOnStack(PDEVICE_OBJECT pdo)
{
    PDEVICE_OBJECT walk;
    ULONG n;

    n = 0;
    for (walk = pdo->AttachedDevice; walk != NULL && n < 16;
         walk = walk->AttachedDevice) {
        if (walk->DriverObject == CmDriverObject &&
            ((PCM_COMMON)walk->DeviceExtension)->Kind == CM_KIND_FILTER) {
            return TRUE;
        }
        n++;
    }
    return FALSE;
}

/* TRUE when a device of the PCI driver (the PDO's own driver, which is a
 * bridge's function driver too) is already above the PDO: this AddDevice
 * is an upper filter's, made after the FDO (design record 33 section 4.4).
 * The stack is being built by the PnP manager, this call's caller, so it
 * holds still. PASSIVE_LEVEL. IRQL: PASSIVE_LEVEL, called by cmAddDevice;
 * no lock held. */
static BOOLEAN cmPciAbove(PDEVICE_OBJECT pdo)
{
    PDEVICE_OBJECT walk;
    ULONG n;

    n = 0;
    for (walk = pdo->AttachedDevice; walk != NULL && n < 16;
         walk = walk->AttachedDevice) {
        if (walk->DriverObject == pdo->DriverObject) {
            return TRUE;
        }
        n++;
    }
    return FALSE;
}

/*
 * Which role this PDO is (record 21 section 3.2; since task 42-A.5,
 * section 7.4 revision 3's CmRoleDecide). Windows 98 SE and ME
 * (RdcuPlatIsVmm, design record 0025) have the NHI role alone: no
 * INF of this driver that their engine reads names a bridge, no mark
 * service runs there, and a WDM driver on a bridge devnode there breaks
 * the bridge (section 6.1), so the ids are not read. On the NT targets the
 * ids decide, and every PDO that is neither an NHI nor a filter INF's
 * bridge is the LowerFilters child, which never fails AddDevice. Since
 * task 45.12 a filter INF's bridge is the bridge filter only above the
 * PCI driver's FDO (its UpperFilters) and the child below it (its
 * LowerFilters bridge mark), CmRolePlace.
 * IRQL: PASSIVE_LEVEL, as the PnP manager calls AddDevice; no lock held.
 */
static NTSTATUS cmAddDevice(PDRIVER_OBJECT driver, PDEVICE_OBJECT pdo)
{
    WCHAR ids[CM_ID_CHARS];
    ULONG bytes;
    CM_IDS idsSeen;
    NTSTATUS status;
    ULONG role;
    ULONG member;
    ULONG pciAbove;

    CmZero(&idsSeen, sizeof(idsSeen));
    if (RdcuPlatIsVmm()) {
        idsSeen.Role = CM_ROLE_NHI;
        return CmNhiAddDevice(driver, pdo, &idsSeen);
    }
    bytes = 0;
    status = IoGetDeviceProperty(pdo, DevicePropertyHardwareID,
                                 sizeof(ids) - 2 * sizeof(WCHAR), ids,
                                 &bytes);
    if (NT_SUCCESS(status) && bytes <= sizeof(ids) - 2 * sizeof(WCHAR)) {
        /* Two terminators past what was returned, so a list the bus did
         * not end with an empty string still ends here. */
        ids[bytes / sizeof(WCHAR)] = 0;
        ids[bytes / sizeof(WCHAR) + 1] = 0;
        (VOID)CmClassifyIds(ids, bytes / sizeof(WCHAR) + 2, &idsSeen);
    }
    pciAbove = (ULONG)cmPciAbove(pdo);
    /* Record 32 section 12.8.15.7: the ASM4242's upstream port above the
     * PCI driver and its xHCI above its function driver are the mailbox's
     * members, objects of their own (cm_oscnt.c); its downstream ports are
     * bridge filters with a member half. */
    member = CmOscpMemberRole(idsSeen.Vendor, idsSeen.Device,
                              (BOOLEAN)(idsSeen.Role == CM_ROLE_FILTER),
                              (BOOLEAN)(pciAbove != 0),
                              (BOOLEAN)(pdo->AttachedDevice != NULL));
    if (member == CM_OSCP_R_USP || member == CM_OSCP_R_XHCI) {
        return CmOscmAddDevice(driver, pdo, member);
    }
    role = CmRoleDecide(&idsSeen,
                        (ULONG)CmPortsFilterId(CM_PORTS_ID(idsSeen.Vendor,
                                                           idsSeen.Device)));
    /* Since task 45.12 (design record 33 section 4.4): a listed bridge's
     * LowerFilters registration, made before the PCI driver's FDO, is the
     * child; the NHI's answer stands whatever is above its PDO. */
    role = CmRolePlace(role, pciAbove, (ULONG)(CmBreqGate != 0));
    if (role == CM_ROLE_FILTER) {
        if (cmBridgeOnStack(pdo)) {
            return STATUS_SUCCESS;
        }
        return CmFilterAddDevice(driver, pdo,
                                 CM_PORTS_ID(idsSeen.Vendor, idsSeen.Device),
                                 member == CM_OSCP_R_DSP ? member : 0);
    }
    if (role == CM_ROLE_NHI) {
        return CmNhiAddDevice(driver, pdo, &idsSeen);
    }
    return CmChildAddDevice(driver, pdo);
}

/* IRQL: PASSIVE_LEVEL, as the I/O manager calls an unload routine; no lock
 * held. Each NHI's final REMOVE has reclaimed its DMA before device deletion
 * (record 0155). The unload routine runs after the last device is removed. */
static VOID cmUnload(PDRIVER_OBJECT driver)
{
    UNREFERENCED_PARAMETER(driver);
    /* Installed on NT alone (DriverEntry), where no CONFIGMG worker runs,
     * and CmCfgwkStart clears it where one starts: the drain is for a
     * driver that never started one (cm_cfgwk.c), and finds none. */
    CmCfgwkDrain();
    CmNvlinkUnload();
    /* Task 50.27 (record 21 section 4.5.19): the library's copy ended
     * last, a defensive step; an image that asked it for a claim, or that
     * published the link-state table, never unloads. */
    CmRirqNtEnd();
}

/*
 * Design record 21 section 7.9 (task 50.40): on 98 SE and ME an image with
 * no DriverUnload is still unloaded once its driver object has no device
 * object left (runs/run-46.md, "46.20 follow-up"), which the removal of the
 * last NHI brings about; and this image must stay for the boot there - the
 * link-state proof key's handler (cm_nvlinkos.c), the CONFIGMG worker a
 * stop leaves inside a call (cm_cfgwk.c), the call workers and their late
 * takers (cm_callwk.c) run its code after their NHI is gone. So
 * DriverEntry makes one device object there that nothing ever deletes:
 * unnamed, in no stack, reported to nobody. PASSIVE_LEVEL, DriverEntry.
 * IRQL: PASSIVE_LEVEL, called by DriverEntry alone; no lock held.
 */
static NTSTATUS cmResidentCreate(PDRIVER_OBJECT driver)
{
    PDEVICE_OBJECT self;
    PCM_COMMON common;
    NTSTATUS status;

    status = IoCreateDevice(driver, sizeof(CM_COMMON), NULL,
                            FILE_DEVICE_UNKNOWN, 0, FALSE, &self);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    common = (PCM_COMMON)self->DeviceExtension;
    CmZero(common, sizeof(CM_COMMON));
    common->Kind = CM_KIND_RESIDENT;
    common->Self = self;
    self->Flags &= ~DO_DEVICE_INITIALIZING;
    CmResidentObject = self;
    return STATUS_SUCCESS;
}

/* No request is expected at the resident object (no name, no stack); any
 * that comes is refused. <= DISPATCH_LEVEL. IRQL: <= DISPATCH_LEVEL, called
 * by the three dispatch routines below; no lock held. */
static NTSTATUS cmResidentDispatch(PDEVICE_OBJECT device, PIRP irp)
{
    UNREFERENCED_PARAMETER(device);
    if (IoGetCurrentIrpStackLocation(irp)->MajorFunction == IRP_MJ_POWER) {
        PoStartNextPowerIrp(irp);
    }
    return CmCompleteIrp(irp, STATUS_INVALID_DEVICE_REQUEST, 0);
}

/* Every dispatch routine tells the resident object and the query device
 * (CM_KIND_QUERY, cm_qryos.c) from the PnP roles first: neither has a
 * lower object. IRQL: PASSIVE_LEVEL, as PnP IRPs are sent; no lock held. */
static NTSTATUS cmDispatchPnp(PDEVICE_OBJECT device, PIRP irp)
{
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_RESIDENT) {
        return cmResidentDispatch(device, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_QUERY) {
        return CmQueryDispatch(device, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_NETPDO) {
        return CmNetPdoPnp((PCM_NETPDO)device->DeviceExtension, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_NHI) {
        return CmNhiPnp((PCM_NHI)device->DeviceExtension, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_MEMBER) {
        return CmOscmPnp((PCM_MEMBER)device->DeviceExtension, irp);
    }
    if (((PCM_FILTER)device->DeviceExtension)->Kept) {
        return CmKeptDispatch((PCM_FILTER)device->DeviceExtension, irp);
    }
    return CmFilterPnp((PCM_FILTER)device->DeviceExtension, irp);
}

/* IRQL: <= DISPATCH_LEVEL (a power IRP may come at DISPATCH_LEVEL to an
 * object without DO_POWER_PAGABLE); no lock of this driver held. */
static NTSTATUS cmDispatchPower(PDEVICE_OBJECT device, PIRP irp)
{
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_RESIDENT) {
        return cmResidentDispatch(device, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_QUERY) {
        return CmQueryDispatch(device, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_NETPDO) {
        return CmNetPdoPower((PCM_NETPDO)device->DeviceExtension, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_NHI) {
        return CmNhiPower((PCM_NHI)device->DeviceExtension, irp);
    }
    if (((PCM_COMMON)device->DeviceExtension)->Kind == CM_KIND_MEMBER) {
        return CmOscmPower((PCM_MEMBER)device->DeviceExtension, irp);
    }
    if (((PCM_FILTER)device->DeviceExtension)->Kept) {
        return CmKeptDispatch((PCM_FILTER)device->DeviceExtension, irp);
    }
    return CmFilterPower((PCM_FILTER)device->DeviceExtension, irp);
}

/* Every other request, on any PnP role, goes down unchanged: the NHI's
 * interface is the query device's, and the filters add nothing to their
 * device.
 * The PnP and power dispatch send both filter kinds (CM_KIND_FILTER and
 * CM_KIND_CHILD) to cm_filt.c. IRQL: <= DISPATCH_LEVEL, as the I/O manager
 * sends other requests; no lock of this driver held. */
static NTSTATUS cmDispatchOther(PDEVICE_OBJECT device, PIRP irp)
{
    PCM_COMMON common;

    common = (PCM_COMMON)device->DeviceExtension;
    if (common->Kind == CM_KIND_RESIDENT) {
        return cmResidentDispatch(device, irp);
    }
    if (common->Kind == CM_KIND_QUERY) {
        return CmQueryDispatch(device, irp);
    }
    if (common->Kind == CM_KIND_NETPDO) {
        /* The network PDO has no lower object (cm_net.c). */
        return CmNetPdoOther((PCM_NETPDO)common, irp);
    }
    if (common->Kind == CM_KIND_CHILD && ((PCM_FILTER)common)->Kept) {
        return CmKeptDispatch((PCM_FILTER)common, irp);
    }
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(common->Lower, irp);
}

/* IRQL: PASSIVE_LEVEL, as the I/O manager calls DriverEntry; no lock held. */
NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    NTSTATUS status;
    ULONG i;
    ULONG pageMajor;
    ULONG pageMinor;

    /* The kernel by fact, first (design record 0025, section 3). Every
     * question of this image's about the kernel has a branch that one
     * kernel alone survives (CONFIGMG and the VMM's registry services on
     * 98 SE and ME, the bridge filters and the shared data page on NT), so
     * the load is refused when neither kernel is sure (section 9, stage
     * 5). With no path the facts are read too (0 and 0): a 64-bit image
     * is NT's whatever the path. */
    RdcuPlatInit(RegistryPath != NULL ? RegistryPath->Buffer : NULL,
                 RegistryPath != NULL ? RegistryPath->Length : 0U);
    if (!RdcuPlatIsVmm() && !RdcuPlatIsNt()) {
        return STATUS_UNSUCCESSFUL;
    }
    /* NT 3.1 to 4.0 by fact, before anything that reads the shared data
     * page (design record 0066, section 5.1). */
    CmReadOldNt();
    /* And by the host's registry path, which a boot start has before
     * CurrentVersion (design record 0025, section 5). */
    CmHostedNt = (RegistryPath != NULL &&
                  RdcuCoexHostedPath(
                      (const unsigned short *)RegistryPath->Buffer,
                      RegistryPath->Length))
                     ? 1UL
                     : 0UL;
    /* Read once, so the linker keeps both strings in the image. */
    if (CmFlavourMarker[0] == 0 || CmVersionString[0] == 0) {
        return STATUS_UNSUCCESSFUL;
    }
    CmDriverObject = DriverObject;
    /* 98 SE and ME (rdcu_linkstate.h R4; record 21 section 7.9): the resident
     * object before anything is set up, so a failure, which fails the
     * load, leaves nothing to undo and deletes nothing here (on 98 an
     * IoDeleteDevice inside DriverEntry calls the unload routine,
     * win98-wdm.md). */
    if (RdcuPlatIsVmm()) {
        status = cmResidentCreate(DriverObject);
        if (!NT_SUCCESS(status)) {
            return status;
        }
    }
    KeInitializeSpinLock(&cmDetachLock);
    CmPoolInit();
    cmRead9xPlatform();
    /* The unload routine is set here: on NT, the load that publishes the
     * link-state table takes the routine away at the start that turns the
     * channel on (cm_nvlinkos.c, cmNvTurnOn; design record 0028), before
     * its callback can answer (task 45.31), and nothing after gives it
     * back. Windows 98 SE and ME: none either, though what keeps the image
     * for the boot there is the resident object above (rdcu_linkstate.h R4: the
     * link-state channel's proof key is answered from this image,
     * cm_nvlinkos.c). */
    DriverObject->DriverUnload =
        RdcuPlatIsNt() ? cmUnload : NULL;
    CmRegInit();
    CmNvlinkInit();
    CmOscInit();
    CmOscntInit();
    CmEjectInit();
    CmLogClockInit();
    CmQueryInit();
    CmNetOrdinalInit();
    CmNhiCarryInit();
    CmHpInit();
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) {
        DriverObject->MajorFunction[i] = cmDispatchOther;
    }
    DriverObject->MajorFunction[IRP_MJ_PNP] = cmDispatchPnp;
    DriverObject->MajorFunction[IRP_MJ_POWER] = cmDispatchPower;
    DriverObject->DriverExtension->AddDevice = cmAddDevice;
    if (RdcuPlatIsNt()) {
        /* Design record 21 section 6.2.1's gate, read once (cm_reg.c), and
         * design record 33's. */
        CmReadIrqGate();
        CmReadBreqGate();
        /* Design record 31 section 4.10 (K1, K7): the kept child on 8.1
         * alone, its callback through this table only, and the image
         * resident for the boot, so no callback or work item of a kept
         * child runs in an unloaded image. The shared data page is read
         * where WDM 6.0 is answered, 8.1 among them, through CmPageVersion
         * alone (design record 0025, section 5): not on NT 3.1 to 4.0,
         * whose host may answer 6.0 too and whose page is not known. */
        CmKeptOn = (IoIsWdmVersionAvailable(6, 0) &&
                    CmPageVersion(&pageMajor, &pageMinor))
                       ? CmPortsKeptOs(pageMajor, pageMinor)
                       : 0UL;
        if (CmKeptOn) {
#if defined(XHCI_FLAVOUR_QEMU) && defined(_M_AMD64)
            CmKeptQemuInit();
#endif
            CmZero(&cmFastIo, sizeof(cmFastIo));
            cmFastIo.SizeOfFastIoDispatch = sizeof(cmFastIo);
            cmFastIo.FastIoDetachDevice = cmFastIoDetach;
            DriverObject->FastIoDispatch = &cmFastIo;
            DriverObject->DriverUnload = NULL;
        }
    }
    return STATUS_SUCCESS;
}
