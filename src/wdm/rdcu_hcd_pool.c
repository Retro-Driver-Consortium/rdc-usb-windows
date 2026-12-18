/*
 * rdcu_hcd_pool.c - the only pool and MDL calls in rdcuxhci.sys.
 *
 * The pair is ExAllocatePoolWithTag + ExFreePool, never the untagged
 * ExAllocatePool and never ExFreePoolWithTag (no Windows 98 evidence for
 * either). One tag for the driver's own allocations, so a leak is
 * attributable in a debugger on Windows 2000. Nonpaged pool only
 * (HcdPoolInit's type), since Windows 98's pager and its DO_POWER_PAGABLE
 * interactions are unread, but for the requirements list of
 * IRP_MN_FILTER_RESOURCE_REQUIREMENTS, which that IRP's contract puts in
 * PagedPool. Every one of these imports is called from this object file
 * alone; the import check (scripts\imports) reads no object files, so it
 * does not hold them here. The outstanding count is what the door's
 * snapshot reports and what reads 0 after the controller's remove, every
 * allocation being released by then.
 *
 * IRQL: <= DISPATCH_LEVEL, never in the ISR or a KeSynchronizeExecution
 * callback.
 */

#include "rdcu_hcd.h"
#include "rdcu_coexk.h"

/* 'RdcH' in a pool dump on Windows 2000: the bytes are stored low first. */
#define HCD_POOL_TAG 0x48636452UL

static LONG HcdPoolOutstanding;

/*
 * The nonpaged pool type: NonPagedPoolNx (512), Windows 8's no-execute
 * nonpaged pool, which the Windows 2000 DDK and WDK 7.1 predate, from
 * NT 6.2 on, so Driver Verifier's code integrity checks, and the memory
 * integrity they test for, find no executable pool; NonPagedPool, the
 * only nonpaged type they have, on Windows 98, ME and 2000 to 7. The
 * kernel's shared data page is read where WDM 6.0 is answered, and there
 * only on the NT kernel by fact. CurrentVersion and the hosted driver's
 * registry path both rule out NT 3.1 to 4.0 (RdcuCoexPageVersion; design
 * record 0025, section 5). VMM has no such
 * page, and rdc-winwdm's 6.00 option answers WDM 6.0 on Windows 95, 98 and
 * ME too, where a read of it faulted; under the NT driver host it held 4.0
 * on NT 4.0 and 0.0 on NT 3.51 (docs/testing/platform-stage1.md).
 */
#define HCD_POOL_NX ((POOL_TYPE)512)

static POOL_TYPE HcdPoolNonPaged = NonPagedPool;

/* The page's version as HcdPoolInit read it, for the log
 * (HcdPoolPageVersion); hcdPoolPageRead 0 when it was not read. Written
 * once by DriverEntry, read after. */
static ULONG hcdPoolPageRead;
static ULONG hcdPoolPageMajor;
static ULONG hcdPoolPageMinor;

/* 1 on NT 3.1 to 4.0 by either fact (RdcuCoexLegacyNt), whatever WDM
 * level is answered (HcdPoolLegacyNt). Written once by DriverEntry, read
 * after. */
static ULONG hcdPoolLegacyNt;

/* CurrentVersion's NT major, or zero if unread. Written at DriverEntry. */
static ULONG hcdPoolNtMajor;

/* DriverEntry, before the first allocation, after RdcuPlatInit: NT 3.1 to
 * 4.0 told once, by its CurrentVersion or, where that cannot be read yet
 * (a boot start), by the registry path the NT host gives the driver it
 * hosts (RdcuCoexLegacyNt); then the nonpaged pool type from the system's
 * version, once. IRQL: PASSIVE_LEVEL (the registry, inside
 * RdcuCoexNtMajor); takes no lock, since nothing else of the driver runs
 * yet. */
VOID HcdPoolInit(PUNICODE_STRING RegistryPath)
{
    unsigned long reg;
    unsigned long major;
    unsigned long minor;
    unsigned int nt;
    unsigned int have;

    nt = RdcuPlatIsNt() ? 1U : 0U;
    reg = 0;
    have = nt ? RdcuCoexNtMajor(&reg) : 0U;
    hcdPoolNtMajor = have ? reg : 0UL;
    hcdPoolLegacyNt = (ULONG)RdcuCoexLegacyNt(
        nt, have, reg,
        RegistryPath != NULL ? (const unsigned short *)RegistryPath->Buffer
                             : (const unsigned short *)0,
        RegistryPath != NULL ? (unsigned long)RegistryPath->Length : 0UL);
    if (!IoIsWdmVersionAvailable(6, 0)) {
        return;
    }
    if (!RdcuCoexPageVersion(
            nt, (unsigned int)hcdPoolLegacyNt,
            (const volatile unsigned long *)&SharedUserData->NtMajorVersion,
            (const volatile unsigned long *)&SharedUserData->NtMinorVersion,
            &major, &minor)) {
        return;
    }
    hcdPoolPageMajor = major;
    hcdPoolPageMinor = minor;
    hcdPoolPageRead = 1;
    if (major > 6 || (major == 6 && minor >= 2)) {
        HcdPoolNonPaged = HCD_POOL_NX;
    }
}

/* IRQL: any; takes no lock, a read of a word written at DriverEntry. */
ULONG HcdPoolLegacyNt(VOID)
{
    return hcdPoolLegacyNt;
}

/* IRQL: any; takes no lock, a read of a word written at DriverEntry. */
ULONG HcdPoolNtMajor(VOID)
{
    return hcdPoolNtMajor;
}

/* 1 with the shared page's version when HcdPoolInit read it, else 0 and
 * 0.0. IRQL: any; takes no lock, a read of words written at DriverEntry. */
ULONG HcdPoolPageVersion(PULONG major, PULONG minor)
{
    *major = hcdPoolPageMajor;
    *minor = hcdPoolPageMinor;
    return hcdPoolPageRead;
}

/* The driver's own allocations: nonpaged, tagged 'RdcH', counted, NULL
 * when the system has none. IRQL: <= DISPATCH_LEVEL (the file head:
 * never the ISR's nor a KeSynchronizeExecution callback's); the caller
 * may hold a spin lock or none - the contract's RdcuSvcMemAlloc allocates
 * under the controller lock. Takes no lock. */
PVOID HcdPoolAlloc(ULONG bytes)
{
    PVOID p;

    p = ExAllocatePoolWithTag(HcdPoolNonPaged, bytes, HCD_POOL_TAG);
    if (p != NULL) {
        (VOID)InterlockedIncrement(&HcdPoolOutstanding);
    }
    return p;
}

/* Gives back a block HcdPoolAlloc made, the count with it; NULL passes.
 * IRQL: <= DISPATCH_LEVEL; the caller may hold a spin lock or none (the
 * contract's RdcuSvcMemFree frees under the controller lock). Takes no
 * lock. */
VOID HcdPoolFree(PVOID p)
{
    if (p != NULL) {
        ExFreePool(p);
        (VOID)InterlockedDecrement(&HcdPoolOutstanding);
    }
}

/* The driver's own blocks still outstanding, as the stop's flush reports
 * them; 0 after a remove. IRQL: <= DISPATCH_LEVEL (the flush reads it with
 * the controller lock held); takes no lock, a plain read of the interlocked
 * count. */
ULONG HcdPoolOutstandingCount(VOID)
{
    return (ULONG)HcdPoolOutstanding;
}

/*
 * Pool handed to the PnP manager, which frees it itself with ExFreePool: the
 * id strings and device text of IRP_MN_QUERY_ID / QUERY_DEVICE_TEXT and the
 * DEVICE_RELATIONS of QUERY_DEVICE_RELATIONS. Counted apart from the
 * driver's own allocations, which must read 0 after a remove - these leave
 * the driver's ownership the moment they are returned.
 */
static LONG HcdPoolHandedOff;

/* A block the PnP manager takes over and frees itself; it leaves the
 * driver's ownership when returned. IRQL: <= DISPATCH_LEVEL (a nonpaged
 * pool allocation); the caller may hold a spin lock or none -
 * HcdDevicePdoRelations allocates under PdoListLock; the other callers,
 * the PnP handlers that hand a block off, hold none. Takes no lock. */
PVOID HcdPoolAllocHandedOff(ULONG bytes)
{
    PVOID p;

    p = ExAllocatePoolWithTag(HcdPoolNonPaged, bytes, HCD_POOL_TAG);
    if (p != NULL) {
        (VOID)InterlockedIncrement(&HcdPoolHandedOff);
    }
    return p;
}

/*
 * The replacement IO_RESOURCE_REQUIREMENTS_LIST of IRP_MN_FILTER_RESOURCE_
 * REQUIREMENTS: the one PagedPool allocation in the HCD, as that IRP's
 * contract asks (a driver that changes the list's size returns a
 * replacement from paged pool), handed to the PnP manager, which frees it.
 * The one exception to nonpaged pool only, confined to this site and that
 * IRP. IRQL: PASSIVE_LEVEL (paged pool, and its one caller is
 * IRP_MN_FILTER_RESOURCE_REQUIREMENTS's filter, on the PnP manager's
 * thread). Takes no lock.
 */
PVOID HcdPoolAllocRequirements(ULONG bytes)
{
    PVOID p;

    p = ExAllocatePoolWithTag(PagedPool, bytes, HCD_POOL_TAG);
    if (p != NULL) {
        (VOID)InterlockedIncrement(&HcdPoolHandedOff);
    }
    return p;
}

/*
 * A URB a Windows 8 client allocates through GUID_USBD_INTERFACE_V1's
 * allocators: the client's memory, allocated and freed on the client's own
 * calls, never on the bus's own submit or completion path, so counted
 * apart from the driver's own allocations, which must read 0 after a
 * remove. Tagged 'RdcC', not 'RdcH', so a client's leak is not read as the
 * bus's. IRQL: <= DISPATCH_LEVEL.
 */
#define HCD_POOL_CLIENT_TAG 0x43636452UL

static LONG HcdPoolClientOutstanding;

/* The client URB's block, tagged 'RdcC' and counted apart. IRQL: <=
 * DISPATCH_LEVEL; its callers, the four allocating routines of
 * GUID_USBD_INTERFACE_V1, hold none of this driver's locks (hcdUsbdxLock
 * is taken after). Takes no lock. */
PVOID HcdPoolAllocClient(ULONG bytes)
{
    PVOID p;

    p = ExAllocatePoolWithTag(HcdPoolNonPaged, bytes, HCD_POOL_CLIENT_TAG);
    if (p != NULL) {
        (VOID)InterlockedIncrement(&HcdPoolClientOutstanding);
    }
    return p;
}

/* Gives back a client URB's block, its count given back with it. IRQL:
 * <= DISPATCH_LEVEL; its caller, USBD_UrbFree's half, holds none of this
 * driver's locks (hcdUsbdxLock is released first). Takes no lock. */
VOID HcdPoolFreeClient(PVOID p)
{
    if (p != NULL) {
        ExFreePool(p);
        (VOID)InterlockedDecrement(&HcdPoolClientOutstanding);
    }
}

/* The firmware tables request's set (rdcu_hcd_acpi.c): one allocation on
 * the caller's thread when asked, never on a transfer path, freed after
 * its last part, at a release or at the controller's stop; the driver's
 * own tag, counted with the rest. IRQL: <= DISPATCH_LEVEL (the pool's);
 * its callers, the firmware tables read and its set's remaking, run at
 * PASSIVE_LEVEL with no spin lock held. Takes no lock.
 */
PVOID HcdPoolAllocAcpi(ULONG bytes)
{
    return HcdPoolAlloc(bytes);
}

/* Gives back what HcdPoolAllocAcpi took, at the last part's answer, a
 * release or the controller's stop. IRQL: <= DISPATCH_LEVEL (the pool's);
 * its callers run at PASSIVE_LEVEL with no spin lock held. Takes no
 * lock. */
VOID HcdPoolFreeAcpi(PVOID p)
{
    HcdPoolFree(p);
}

/* The client URBs the bus's allocators hold, as the door's snapshot
 * reports it. IRQL: <= DISPATCH_LEVEL (the snapshot reads it with the
 * controller lock held); takes no lock. */
ULONG HcdPoolClientCount(VOID)
{
    return (ULONG)HcdPoolClientOutstanding;
}

/* A relations list a lower or earlier driver allocated, which this driver
 * replaces with a longer one; and a requirements list the filter
 * replaces. IRQL: <= DISPATCH_LEVEL (ExFreePool's); takes no lock of its
 * own; its callers, the PnP handlers that replace a list, the door's
 * teardown and HcdRelationsGiveBack, run at PASSIVE_LEVEL here. */
VOID HcdPoolFreeForeign(PVOID p)
{
    if (p != NULL) {
        ExFreePool(p);
    }
}

/*
 * The MDL for a URB that carries only a virtual TransferBuffer, with
 * RdcUsbDmaStaging 0 alone (staging copies such a buffer through its own
 * address): the USB driver interface promises the buffer is non-paged, so
 * MmBuildMdlForNonPagedPool describes it with no probe and no lock.
 * Counted with the allocations, since it is this driver's until
 * HcdPoolMdlFree. NULL when the system has none. IRQL: <=
 * DISPATCH_LEVEL; takes no lock of its own. Its callers hold no spin
 * lock: a transfer's submission holds none, and the start's wide check
 * (rdcu_hcd_dma.c) runs inside the start, under the door gate
 * (HcdStartController's HcdDoorGateEnter, an event, not a spin lock).
 */
PMDL HcdPoolMdlBuild(PVOID va, ULONG bytes)
{
    PMDL mdl;

    mdl = IoAllocateMdl(va, bytes, FALSE, FALSE, NULL);
    if (mdl != NULL) {
        MmBuildMdlForNonPagedPool(mdl);
        (VOID)InterlockedIncrement(&HcdPoolOutstanding);
    }
    return mdl;
}

/* An MDL this file allocated (HcdPoolMdlBuild's, or a window,
 * HcdPoolWindowMdl) freed. IRQL: <= DISPATCH_LEVEL. Takes no lock. Its
 * callers hold no spin lock: a transfer's ending holds none; the start's
 * wide check (rdcu_hcd_dma.c) and the staging open and close
 * (rdcu_hcd_stage.c, through HcdPoolWindowMdlFree) run under the door
 * gate, which the start and the stop hold (HcdStartController,
 * HcdStopController; an event, not a spin lock). */
VOID HcdPoolMdlFree(PMDL mdl)
{
    if (mdl != NULL) {
        IoFreeMdl(mdl);
        (VOID)InterlockedDecrement(&HcdPoolOutstanding);
    }
}

/*
 * A window MDL for staging - one the driver owns, sized for `bytes` of
 * pages and describing none until IoBuildPartialMdl fills it over a
 * client's MDL (rdcu_hcd_stage.c), so a client's buffer with no system
 * address can be mapped a window at a time without the client's own MDL
 * being changed. Counted with the allocations. NULL when the system has
 * none. IRQL: PASSIVE_LEVEL (its callers, a start's staging open, under
 * the door gate;
 * IoAllocateMdl itself allows <= DISPATCH_LEVEL); takes no lock.
 */
PMDL HcdPoolWindowMdl(ULONG bytes)
{
    PMDL mdl;

    mdl = IoAllocateMdl(NULL, bytes, FALSE, FALSE, NULL);
    if (mdl != NULL) {
        (VOID)InterlockedIncrement(&HcdPoolOutstanding);
    }
    return mdl;
}

/* A window HcdPoolWindowMdl made, freed. IRQL: <= DISPATCH_LEVEL
 * (IoFreeMdl's); its callers, the staging open and close, run at
 * PASSIVE_LEVEL with no spin lock held, under the door gate the start
 * and the stop hold. Takes no lock. */
VOID HcdPoolWindowMdlFree(PMDL mdl)
{
    HcdPoolMdlFree(mdl);
}
