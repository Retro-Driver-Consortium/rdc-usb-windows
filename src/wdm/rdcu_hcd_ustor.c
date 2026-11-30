/*
 * rdcu_hcd_ustor.c - usbstor kept a boot driver when the system disk is
 * behind this driver (design record 0058; roadmap task 8.3, questions 1197
 * and 1198).
 *
 *   - The image-wide state of section 4, under hcdUstorMutex: the count of
 *     controllers started on NT (each counted once), at most one thread,
 *     the controller it finds routines through while it does, the shutdown
 *     device, and whether this start of the system's look is done. The
 *     decisions are rdcu_ustor.c's (RdcuUstorCountStep,
 *     RdcuUstorStartWants, RdcuUstorRemoveAfter).
 *   - The thread: the routines found through a counted controller
 *     (HcdMsgNtFindRoutine), the shutdown device made and registered, the
 *     look, retried once a second up to 8 times. A controller's removal
 *     waits only while the thread finds routines through it; the image's
 *     unload waits for the thread's end.
 *   - The look of section 3: \SystemRoot followed to its volume, the device
 *     number, the storage descriptor's bus, the system disk's PDO by
 *     TargetDeviceRelation, the match over every device PDO's kept list
 *     (rdcu_hcd_pdo.c, HcdUstorMatchAll), the PDO's driver name, the value,
 *     the match made again, and only on RdcuUstorVerdict's
 *     RDCU_USTOR_WRITE the write and ZwFlushKey.
 *   - IRP_MJ_SHUTDOWN on the shutdown device: the same look.
 *
 * No routine outside the x86 image's allow list is imported: each is found
 * by name (section 6) and kept for the shutdown's look. Every request the
 * look sends is a documented one; nothing here sends BusRelations. Each
 * step's outcome is a line of the qemu flavour's trace.
 *
 * IRQL: PASSIVE_LEVEL throughout (the thread, the start and removal IRPs,
 * IRP_MJ_SHUTDOWN), no spin lock held but inside HcdUstorMatchAll.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_hcd.h"
#include "xhci_dbg.h"
#include "rdcu_ustor.h"

/* The storage requests, by their codes and layouts, so that no storage
 * header is needed in the image's build. */
#define HCD_USTOR_IOCTL_DEVICE_NUMBER   0x002D1080UL
#define HCD_USTOR_IOCTL_QUERY_PROPERTY  0x002D1400UL

typedef struct _HCD_USTOR_QUERY {
    ULONG PropertyId;               /* StorageDeviceProperty, 0 */
    ULONG QueryType;                /* PropertyStandardQuery, 0 */
    UCHAR AdditionalParameters[4];
} HCD_USTOR_QUERY;

typedef struct _HCD_USTOR_DEVNUM {
    ULONG DeviceType;
    ULONG DeviceNumber;
    ULONG PartitionNumber;
} HCD_USTOR_DEVNUM;

/* STORAGE_DEVICE_DESCRIPTOR's BusType, after Version, Size, four bytes
 * and four offsets. */
#define HCD_USTOR_DESC_BUS_OFFSET   28UL
#define HCD_USTOR_DESC_MAX          512UL

/* The routines of section 6, found by name. */
typedef BOOLEAN (NTAPI *HCD_USTOR_PS_GET_VERSION)(PULONG, PULONG, PULONG,
                                                  PUNICODE_STRING);
typedef NTSTATUS (NTAPI *HCD_USTOR_REGISTER)(PDEVICE_OBJECT);
typedef VOID (NTAPI *HCD_USTOR_UNREGISTER)(PDEVICE_OBJECT);
typedef PDEVICE_OBJECT (NTAPI *HCD_USTOR_ATTACHED_REF)(PDEVICE_OBJECT);
typedef PIRP (NTAPI *HCD_USTOR_BUILD_FSD)(ULONG, PDEVICE_OBJECT, PVOID,
                                          ULONG, PLARGE_INTEGER, PKEVENT,
                                          PIO_STATUS_BLOCK);
typedef NTSTATUS (NTAPI *HCD_USTOR_FLUSH_KEY)(HANDLE);
typedef NTSTATUS (NTAPI *HCD_USTOR_OPEN_LINK)(PHANDLE, ACCESS_MASK,
                                              POBJECT_ATTRIBUTES);
typedef NTSTATUS (NTAPI *HCD_USTOR_QUERY_LINK)(HANDLE, PUNICODE_STRING,
                                               PULONG);
typedef NTSTATUS (NTAPI *HCD_USTOR_OPEN_KEY)(PHANDLE, ACCESS_MASK,
                                             POBJECT_ATTRIBUTES);
typedef NTSTATUS (NTAPI *HCD_USTOR_QUERY_VALUE)(HANDLE, PUNICODE_STRING,
                                                KEY_VALUE_INFORMATION_CLASS,
                                                PVOID, ULONG, PULONG);
typedef NTSTATUS (NTAPI *HCD_USTOR_CREATE_FILE)(PHANDLE, ACCESS_MASK,
                                                POBJECT_ATTRIBUTES,
                                                PIO_STATUS_BLOCK,
                                                PLARGE_INTEGER, ULONG, ULONG,
                                                ULONG, ULONG, PVOID, ULONG);
typedef NTSTATUS (NTAPI *HCD_USTOR_IOCTL_FILE)(HANDLE, HANDLE, PVOID, PVOID,
                                               PIO_STATUS_BLOCK, ULONG, PVOID,
                                               ULONG, PVOID, ULONG);
typedef LONG (NTAPI *HCD_USTOR_COMPARE)(PUNICODE_STRING, PUNICODE_STRING,
                                        BOOLEAN);

typedef struct _HCD_USTOR_ROUTINES {
    HCD_USTOR_PS_GET_VERSION PsGetVersion;
    HCD_USTOR_REGISTER Register;
    HCD_USTOR_UNREGISTER Unregister;
    HCD_USTOR_ATTACHED_REF AttachedRef;
    HCD_USTOR_BUILD_FSD BuildFsd;
    HCD_USTOR_FLUSH_KEY FlushKey;
    HCD_USTOR_OPEN_LINK OpenLink;
    HCD_USTOR_QUERY_LINK QueryLink;
    HCD_USTOR_OPEN_KEY OpenKey;
    HCD_USTOR_QUERY_VALUE QueryValue;
    HCD_USTOR_CREATE_FILE CreateFile;
    HCD_USTOR_IOCTL_FILE IoctlFile;
    HCD_USTOR_COMPARE Compare;
} HCD_USTOR_ROUTINES;

/* The shutdown device's extension: its Kind alone, where HCD_COMMON has
 * it, which hcdDispatchOther reads first. */
typedef struct _HCD_USTOR_DEVICE {
    ULONG Kind;                     /* HCD_KIND_USTOR */
} HCD_USTOR_DEVICE;

#define HCD_USTOR_COUNTED_MAX   16
#define HCD_USTOR_TRIES         9   /* the first look and 8 more */

static PDRIVER_OBJECT hcdUstorDriver;
static KEVENT hcdUstorMutex;        /* the state below                    */
static KEVENT hcdUstorLookGate;     /* one look at a time                 */
static ULONG hcdUstorCount;
static ULONG hcdUstorStarts;        /* counted starts so far (wraps)      */
static PHCD_CONTROLLER hcdUstorCounted[HCD_USTOR_COUNTED_MAX];
static PVOID hcdUstorThread;        /* referenced; NULL when none         */
static ULONG hcdUstorThreadDone;    /* past its last use of the state     */
static volatile LONG hcdUstorEnd;   /* the image's unload                 */
static PHCD_CONTROLLER hcdUstorUsing; /* the thread finds routines by it  */
static KEVENT hcdUstorFindDone;     /* set when hcdUstorUsing is let go   */
static PDEVICE_OBJECT hcdUstorDevice;
static ULONG hcdUstorLookDone;
static HCD_USTOR_ROUTINES hcdUstorR;
static ULONG hcdUstorHave;          /* every routine found                */
static volatile ULONG hcdUstorOtherMajor; /* PsGetVersion said not 5      */

static const WCHAR hcdUstorKeyName[] =
    L"\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Services\\usbstor";
static const WCHAR hcdUstorUsbstor[] = L"\\Driver\\USBSTOR";

/* Bytes zeroed by hand: the DDK spells RtlZeroMemory as memset, which
 * would arrive as an unlisted import (rdcu_hcd_entry.c says the same).
 * IRQL: any, on memory resident at it; no lock. */
static VOID hcdUstorZero(PVOID p, ULONG bytes)
{
    PUCHAR b;
    ULONG i;

    b = (PUCHAR)p;
    for (i = 0; i < bytes; i++) {
        b[i] = 0;
    }
}

/* One line of the qemu flavour's trace; nothing in release. IRQL:
 * PASSIVE_LEVEL here (every caller); takes no lock, and its callers may
 * hold hcdUstorMutex or hcdUstorLookGate. */
static VOID hcdUstorTrace(const char *what, ULONG value)
{
#if defined(XHCI_FLAVOUR_QEMU)
    XHCI_DBG_VALUE(what, value);
#else
    UNREFERENCED_PARAMETER(what);
    UNREFERENCED_PARAMETER(value);
#endif
}

/* IRQL: PASSIVE_LEVEL (DriverEntry); no lock. */
VOID HcdUstorInit(PDRIVER_OBJECT driver)
{
    ULONG i;

    hcdUstorDriver = driver;
    KeInitializeEvent(&hcdUstorMutex, SynchronizationEvent, TRUE);
    KeInitializeEvent(&hcdUstorLookGate, SynchronizationEvent, TRUE);
    KeInitializeEvent(&hcdUstorFindDone, NotificationEvent, TRUE);
    hcdUstorCount = 0;
    hcdUstorStarts = 0;
    for (i = 0; i < HCD_USTOR_COUNTED_MAX; i++) {
        hcdUstorCounted[i] = NULL;
    }
    hcdUstorThread = NULL;
    hcdUstorUsing = NULL;
    hcdUstorThreadDone = 0;
    hcdUstorEnd = 0;
    hcdUstorDevice = NULL;
    hcdUstorLookDone = 0;
    hcdUstorZero(&hcdUstorR, sizeof(hcdUstorR));
    hcdUstorHave = 0;
    hcdUstorOtherMajor = 0;
}

/* The NT kernel (rdcuplat.h), until the thread has read a major version
 * other than 5 from PsGetVersion (section 3, step 1; question 1255): from
 * then on no list is kept, no controller counted and no thread started.
 * IRQL: any (two words read); no lock. */
ULONG HcdUstorSystemFits(VOID)
{
    if (!RdcuPlatIsNt()) {
        return 0;
    }
    return hcdUstorOtherMajor ? 0UL : 1UL;
}

/* The kernel's major version, by the routine found; 1 when it is 5. A
 * major read and not 5 turns this record off for the image. Thread
 * only, the routines had. IRQL: PASSIVE_LEVEL; no lock held. */
static ULONG hcdUstorMajorFits(VOID)
{
    ULONG major;
    ULONG minor;

    major = 0;
    minor = 0;
    (VOID)hcdUstorR.PsGetVersion(&major, &minor, NULL, NULL);
    hcdUstorTrace("ustor: kernel major", major);
    if (major != RDCU_USTOR_MAJOR) {
        hcdUstorOtherMajor = 1;
        return 0;
    }
    return 1;
}

/* The state's mutex taken and let go. IRQL: PASSIVE_LEVEL; never with a
 * spin lock or the look gate held. */
static VOID hcdUstorLock(VOID)
{
    (VOID)HcdWaitEvent(&hcdUstorMutex, 0);
}

/* IRQL: PASSIVE_LEVEL; the mutex held. */
static VOID hcdUstorUnlock(VOID)
{
    (VOID)KeSetEvent(&hcdUstorMutex, IO_NO_INCREMENT, FALSE);
}

/* ---- the routines ----------------------------------------------------- */

/* Each routine by name through `hc` (section 6); 1 when every one was
 * found. Kept once all are. Thread only, `hc` named by hcdUstorUsing.
 * IRQL: PASSIVE_LEVEL; no lock held (the resolver takes its own). */
static ULONG hcdUstorFind(PHCD_CONTROLLER hc)
{
    HCD_USTOR_ROUTINES r;

    if (hcdUstorHave) {
        return 1;
    }
    r.PsGetVersion = (HCD_USTOR_PS_GET_VERSION)HcdMsgNtFindRoutine(
        hc, L"PsGetVersion");
    r.Register = (HCD_USTOR_REGISTER)HcdMsgNtFindRoutine(
        hc, L"IoRegisterShutdownNotification");
    r.Unregister = (HCD_USTOR_UNREGISTER)HcdMsgNtFindRoutine(
        hc, L"IoUnregisterShutdownNotification");
    r.AttachedRef = (HCD_USTOR_ATTACHED_REF)HcdMsgNtFindRoutine(
        hc, L"IoGetAttachedDeviceReference");
    r.BuildFsd = (HCD_USTOR_BUILD_FSD)HcdMsgNtFindRoutine(
        hc, L"IoBuildSynchronousFsdRequest");
    r.FlushKey = (HCD_USTOR_FLUSH_KEY)HcdMsgNtFindRoutine(hc, L"ZwFlushKey");
    r.OpenLink = (HCD_USTOR_OPEN_LINK)HcdMsgNtFindRoutine(
        hc, L"ZwOpenSymbolicLinkObject");
    r.QueryLink = (HCD_USTOR_QUERY_LINK)HcdMsgNtFindRoutine(
        hc, L"ZwQuerySymbolicLinkObject");
    r.OpenKey = (HCD_USTOR_OPEN_KEY)HcdMsgNtFindRoutine(hc, L"ZwOpenKey");
    r.QueryValue = (HCD_USTOR_QUERY_VALUE)HcdMsgNtFindRoutine(
        hc, L"ZwQueryValueKey");
    r.CreateFile = (HCD_USTOR_CREATE_FILE)HcdMsgNtFindRoutine(
        hc, L"ZwCreateFile");
    r.IoctlFile = (HCD_USTOR_IOCTL_FILE)HcdMsgNtFindRoutine(
        hc, L"ZwDeviceIoControlFile");
    r.Compare = (HCD_USTOR_COMPARE)HcdMsgNtFindRoutine(
        hc, L"RtlCompareUnicodeString");
    if (r.PsGetVersion == NULL || r.Register == NULL ||
        r.Unregister == NULL || r.AttachedRef == NULL ||
        r.BuildFsd == NULL || r.FlushKey == NULL || r.OpenLink == NULL ||
        r.QueryLink == NULL || r.OpenKey == NULL || r.QueryValue == NULL ||
        r.CreateFile == NULL || r.IoctlFile == NULL || r.Compare == NULL) {
        hcdUstorTrace("ustor: a routine not found", 0);
        return 0;
    }
    hcdUstorR = r;
    hcdUstorHave = 1;
    hcdUstorTrace("ustor: routines found", 1);
    return 1;
}

/* ---- the look --------------------------------------------------------- */

/* A synchronous open of `name` (section 3, step 2); the handle or NULL.
 * IRQL: PASSIVE_LEVEL; the look gate held, no other lock. */
static HANDLE hcdUstorOpen(PUNICODE_STRING name)
{
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK iosb;
    HANDLE h;
    NTSTATUS status;

    InitializeObjectAttributes(&oa, name,
                               OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
                               NULL, NULL);
    h = NULL;
    status = hcdUstorR.CreateFile(&h, FILE_READ_ATTRIBUTES | SYNCHRONIZE, &oa,
                                  &iosb, NULL, 0,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT,
                                  NULL, 0);
    if (!NT_SUCCESS(status)) {
        hcdUstorTrace("ustor: open failed", (ULONG)status);
        return NULL;
    }
    return h;
}

/* A device control on `h`; its final status, `*got` the answer's length.
 * IRQL: PASSIVE_LEVEL; the look gate held, no other lock. */
static NTSTATUS hcdUstorIoctl(HANDLE h, ULONG code, PVOID in, ULONG inBytes,
                              PVOID out, ULONG outBytes, PULONG got)
{
    IO_STATUS_BLOCK iosb;
    NTSTATUS status;

    *got = 0;
    iosb.Status = STATUS_UNSUCCESSFUL;
    iosb.Information = 0;
    status = hcdUstorR.IoctlFile(h, NULL, NULL, NULL, &iosb, code, in,
                                 inBytes, out, outBytes);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    if (NT_SUCCESS(iosb.Status)) {
        *got = (ULONG)iosb.Information;
    }
    return iosb.Status;
}

/* \SystemRoot followed to its volume's or partition's device name
 * (section 3, step 2), written into `out` (`outChars` long); 1 when had. A
 * name under \Device\Harddisk<d>\ keeps three parts (the partition), any
 * other two (\Device\HarddiskVolume<n>, \ArcName\<arc>). IRQL:
 * PASSIVE_LEVEL; the look gate held, no other lock. */
static ULONG hcdUstorSystemVolume(PWCHAR out, ULONG outChars)
{
    static const WCHAR rootName[] = L"\\SystemRoot";
    static const WCHAR disk[] = L"Harddisk";
    static const WCHAR volume[] = L"HarddiskVolume";
    UNICODE_STRING name;
    UNICODE_STRING target;
    OBJECT_ATTRIBUTES oa;
    HANDLE link;
    NTSTATUS status;
    ULONG n;
    ULONG i;
    ULONG parts;
    ULONG want;
    ULONG j;

    RtlInitUnicodeString(&name, rootName);
    InitializeObjectAttributes(&oa, &name,
                               OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
                               NULL, NULL);
    link = NULL;
    status = hcdUstorR.OpenLink(&link, GENERIC_READ, &oa);
    if (!NT_SUCCESS(status)) {
        hcdUstorTrace("ustor: \\SystemRoot not opened", (ULONG)status);
        return 0;
    }
    target.Buffer = out;
    target.Length = 0;
    target.MaximumLength = (USHORT)((outChars - 1) * sizeof(WCHAR));
    status = hcdUstorR.QueryLink(link, &target, NULL);
    (VOID)ZwClose(link);
    if (!NT_SUCCESS(status)) {
        hcdUstorTrace("ustor: \\SystemRoot not read", (ULONG)status);
        return 0;
    }
    n = target.Length / sizeof(WCHAR);
    if (n == 0 || out[0] != L'\\') {
        return 0;
    }
    /* The second part's start, after "\X\". */
    for (i = 1; i < n && out[i] != L'\\'; i++) {
    }
    want = 2;
    if (i + 1 < n) {
        for (j = 0; disk[j] != 0 && i + 1 + j < n &&
                    out[i + 1 + j] == disk[j]; j++) {
        }
        if (disk[j] == 0) {
            want = 3;
            for (j = 0; volume[j] != 0 && i + 1 + j < n &&
                        out[i + 1 + j] == volume[j]; j++) {
            }
            if (volume[j] == 0) {
                want = 2;
            }
        }
    }
    parts = 0;
    for (i = 0; i < n; i++) {
        if (out[i] == L'\\') {
            if (parts == want) {
                break;
            }
            parts++;
        }
    }
    if (parts != want) {
        return 0;
    }
    out[i] = 0;
    return 1;
}

/* Section 3, step 4 (b): the system disk's PDO by TargetDeviceRelation on
 * \Device\Harddisk<n>\Partition0, referenced, or NULL; the answer's facts
 * into `f`. Waits for the request as the synchronous request's contract
 * has it. IRQL: PASSIVE_LEVEL; the look gate held, no other lock. */
static PDEVICE_OBJECT hcdUstorTarget(PUNICODE_STRING partition0,
                                     RDCU_USTOR_FACTS *f)
{
    PFILE_OBJECT file;
    PDEVICE_OBJECT device;
    PDEVICE_OBJECT top;
    PDEVICE_RELATIONS rel;
    PDEVICE_OBJECT pdo;
    PIO_STACK_LOCATION next;
    IO_STATUS_BLOCK iosb;
    KEVENT done;
    PIRP irp;
    NTSTATUS status;
    ULONG i;

    pdo = NULL;
    file = NULL;
    device = NULL;
    status = IoGetDeviceObjectPointer(partition0, FILE_READ_ATTRIBUTES, &file,
                                      &device);
    if (!NT_SUCCESS(status)) {
        hcdUstorTrace("ustor: Partition0 not opened for the PDO",
                      (ULONG)status);
        return NULL;
    }
    top = hcdUstorR.AttachedRef(device);
    if (top == NULL) {
        ObDereferenceObject(file);
        return NULL;
    }
    KeInitializeEvent(&done, NotificationEvent, FALSE);
    iosb.Status = STATUS_NOT_SUPPORTED;
    iosb.Information = 0;
    irp = hcdUstorR.BuildFsd(IRP_MJ_PNP, top, NULL, 0, NULL, &done, &iosb);
    if (irp == NULL) {
        hcdUstorTrace("ustor: no IRP for TargetDeviceRelation", 0);
        ObDereferenceObject(top);
        ObDereferenceObject(file);
        return NULL;
    }
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    irp->IoStatus.Information = 0;
    next = IoGetNextIrpStackLocation(irp);
    next->MajorFunction = IRP_MJ_PNP;
    next->MinorFunction = IRP_MN_QUERY_DEVICE_RELATIONS;
    next->Parameters.QueryDeviceRelations.Type = TargetDeviceRelation;
    next->FileObject = file;
    status = IoCallDriver(top, irp);
    if (status == STATUS_PENDING) {
        (VOID)KeWaitForSingleObject(&done, Executive, KernelMode, FALSE,
                                    NULL);
    }
    status = iosb.Status;
    rel = NT_SUCCESS(status) ? (PDEVICE_RELATIONS)iosb.Information : NULL;
    f->TargetOk = NT_SUCCESS(status) ? 1UL : 0UL;
    f->TargetList = (rel != NULL) ? 1UL : 0UL;
    f->TargetCount = (rel != NULL) ? rel->Count : 0;
    f->TargetObject =
        (rel != NULL && rel->Count == 1 && rel->Objects[0] != NULL) ? 1UL : 0UL;
    hcdUstorTrace("ustor: TargetDeviceRelation status", (ULONG)status);
    hcdUstorTrace("ustor: TargetDeviceRelation count", f->TargetCount);
    if (rel != NULL) {
        if (f->TargetObject) {
            pdo = rel->Objects[0];
        } else {
            for (i = 0; i < rel->Count; i++) {
                if (rel->Objects[i] != NULL) {
                    ObDereferenceObject(rel->Objects[i]);
                }
            }
        }
        ExFreePool(rel);
    }
    ObDereferenceObject(top);
    ObDereferenceObject(file);
    return pdo;
}

/* One look of section 3 and section 4's write (`when` names it in the
 * trace); the verdict. IRQL: PASSIVE_LEVEL; hcdUstorLookGate held, no
 * other lock (HcdUstorMatchAll takes and lets go its spin locks). */
static ULONG hcdUstorLook(const char *when)
{
    static const WCHAR partFormat[] = L"\\Device\\Harddisk";
    static const WCHAR partTail[] = L"\\Partition0";
    WCHAR volumeName[128];
    WCHAR partName[64];
    UCHAR desc[HCD_USTOR_DESC_MAX];
    UCHAR valueBuf[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + 8];
    PKEY_VALUE_PARTIAL_INFORMATION value;
    RDCU_USTOR_FACTS f;
    RDCU_USTOR_MATCH first;
    RDCU_USTOR_MATCH again;
    HCD_USTOR_QUERY query;
    HCD_USTOR_DEVNUM devnum;
    UNICODE_STRING s;
    UNICODE_STRING usbstor;
    OBJECT_ATTRIBUTES oa;
    PDEVICE_OBJECT target;
    HANDLE h;
    HANDLE key;
    NTSTATUS status;
    ULONG major;
    ULONG minor;
    ULONG got;
    ULONG verdict;
    ULONG zero;
    ULONG n;
    ULONG d;
    ULONG i;
    WCHAR digits[12];

    hcdUstorZero(&f, sizeof(f));
    RdcuUstorMatchInit(&first);
    RdcuUstorMatchInit(&again);
    target = NULL;
    key = NULL;
    hcdUstorTrace(when, 0);

    f.Nt = RdcuPlatIsNt() ? 1UL : 0UL;
    f.Routines = hcdUstorHave;
    if (!f.Nt || !f.Routines) {
        goto verdict;
    }
    major = 0;
    minor = 0;
    (VOID)hcdUstorR.PsGetVersion(&major, &minor, NULL, NULL);
    f.Major = major;
    if (major != RDCU_USTOR_MAJOR) {
        goto verdict;
    }

    /* Step 2: the system volume and its disk's number. */
    f.LinkFollowed = hcdUstorSystemVolume(volumeName, 128);
    if (!f.LinkFollowed) {
        goto verdict;
    }
    RtlInitUnicodeString(&s, volumeName);
    h = hcdUstorOpen(&s);
    if (h == NULL) {
        goto verdict;
    }
    hcdUstorZero(&devnum, sizeof(devnum));
    status = hcdUstorIoctl(h, HCD_USTOR_IOCTL_DEVICE_NUMBER, NULL, 0, &devnum,
                           sizeof(devnum), &got);
    (VOID)ZwClose(h);
    f.DevNumOk = NT_SUCCESS(status) ? 1UL : 0UL;
    f.DevNumBytes = got;
    f.DevNumType = devnum.DeviceType;
    hcdUstorTrace("ustor: device number status", (ULONG)status);
    hcdUstorTrace("ustor: device number", devnum.DeviceNumber);
    if (!f.DevNumOk || got < RDCU_USTOR_DEVNUM_BYTES ||
        devnum.DeviceType != RDCU_USTOR_DEVICE_DISK) {
        goto verdict;
    }

    /* \Device\Harddisk<n>\Partition0. */
    n = 0;
    for (i = 0; partFormat[i] != 0; i++) {
        partName[n++] = partFormat[i];
    }
    d = devnum.DeviceNumber;
    i = 0;
    do {
        digits[i++] = (WCHAR)(L'0' + (d % 10));
        d /= 10;
    } while (d != 0 && i < 10);
    while (i > 0) {
        partName[n++] = digits[--i];
    }
    for (i = 0; partTail[i] != 0; i++) {
        partName[n++] = partTail[i];
    }
    partName[n] = 0;
    RtlInitUnicodeString(&s, partName);

    /* Step 3: the bus. */
    h = hcdUstorOpen(&s);
    if (h == NULL) {
        goto verdict;
    }
    hcdUstorZero(&query, sizeof(query));
    hcdUstorZero(desc, sizeof(desc));
    status = hcdUstorIoctl(h, HCD_USTOR_IOCTL_QUERY_PROPERTY, &query,
                           sizeof(query), desc, 8, &got);
    n = (NT_SUCCESS(status) && got >= 8) ? ((PULONG)desc)[1] : 0;
    if (n > HCD_USTOR_DESC_MAX) {
        n = HCD_USTOR_DESC_MAX;
    }
    if (n >= RDCU_USTOR_DESC_BUS_END) {
        hcdUstorZero(desc, sizeof(desc));
        status = hcdUstorIoctl(h, HCD_USTOR_IOCTL_QUERY_PROPERTY, &query,
                               sizeof(query), desc, n, &got);
    } else {
        got = 0;
    }
    (VOID)ZwClose(h);
    f.DescOk = (NT_SUCCESS(status) && n != 0) ? 1UL : 0UL;
    f.DescBytes = got;
    f.BusType = (got >= RDCU_USTOR_DESC_BUS_END)
                    ? *(PULONG)(desc + HCD_USTOR_DESC_BUS_OFFSET)
                    : 0xFFFFFFFFUL;
    hcdUstorTrace("ustor: descriptor bytes", got);
    hcdUstorTrace("ustor: bus type", f.BusType);
    if (!f.DescOk || got < RDCU_USTOR_DESC_BUS_END ||
        f.BusType != RDCU_USTOR_BUS_USB) {
        goto verdict;
    }

    /* Step 4: the disk's PDO, then the match. */
    target = hcdUstorTarget(&s, &f);
    if (target == NULL) {
        goto verdict;
    }
    HcdUstorMatchAll(target, &first);
    f.Matches = first.Count;
    hcdUstorTrace("ustor: matches", first.Count);
    if (first.Count != 1) {
        goto verdict;
    }

    /* Step 5: usbstor's logical unit. */
    RtlInitUnicodeString(&usbstor, hcdUstorUsbstor);
    f.Usbstor =
        (target->DriverObject != NULL &&
         hcdUstorR.Compare(&target->DriverObject->DriverName, &usbstor,
                           TRUE) == 0)
            ? 1UL
            : 0UL;
    hcdUstorTrace("ustor: the PDO is usbstor's", f.Usbstor);
    if (!f.Usbstor) {
        goto verdict;
    }

    /* Section 4: the value. */
    RtlInitUnicodeString(&s, hcdUstorKeyName);
    InitializeObjectAttributes(&oa, &s,
                               OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
                               NULL, NULL);
    status = hcdUstorR.OpenKey(&key, KEY_QUERY_VALUE | KEY_SET_VALUE, &oa);
    if (!NT_SUCCESS(status)) {
        hcdUstorTrace("ustor: key not opened", (ULONG)status);
        key = NULL;
        goto verdict;
    }
    RtlInitUnicodeString(&s, L"Start");
    value = (PKEY_VALUE_PARTIAL_INFORMATION)valueBuf;
    hcdUstorZero(valueBuf, sizeof(valueBuf));
    status = hcdUstorR.QueryValue(key, &s, KeyValuePartialInformation, value,
                                  sizeof(valueBuf), &got);
    f.ValueOk = NT_SUCCESS(status) ? 1UL : 0UL;
    if (f.ValueOk) {
        f.ValueType = value->Type;
        f.ValueBytes = value->DataLength;
        f.Value = (value->DataLength == 4) ? *(PULONG)value->Data : 0;
    }
    hcdUstorTrace("ustor: Start read, status", (ULONG)status);
    hcdUstorTrace("ustor: Start", f.Value);
    if (!RdcuUstorValueWants(f.ValueOk, f.ValueType, f.ValueBytes, f.Value)) {
        goto verdict;
    }

    /* Step 6: the match again, the admission point. */
    HcdUstorMatchAll(target, &again);
    f.Admitted = RdcuUstorAdmitted(&first, &again);
    hcdUstorTrace("ustor: admitted", f.Admitted);

verdict:
    verdict = RdcuUstorVerdict(&f);
    hcdUstorTrace("ustor: verdict", verdict);
    if (verdict == RDCU_USTOR_WRITE && key != NULL) {
        zero = 0;
        RtlInitUnicodeString(&s, L"Start");
        status = ZwSetValueKey(key, &s, 0, REG_DWORD, &zero, sizeof(zero));
        hcdUstorTrace("ustor: Start set to 0, status", (ULONG)status);
        if (NT_SUCCESS(status)) {
            status = hcdUstorR.FlushKey(key);
            hcdUstorTrace("ustor: key flushed, status", (ULONG)status);
        }
    }
    if (key != NULL) {
        (VOID)ZwClose(key);
    }
    if (target != NULL) {
        ObDereferenceObject(target);
    }
    return verdict;
}

/* A verdict another try may change (section 4): a routine, an open, a
 * request, the disk's PDO, a match or the admission. IRQL: any; pure, takes
 * no lock and needs none held. */
static ULONG hcdUstorRetry(ULONG verdict)
{
    switch (verdict) {
    case RDCU_USTOR_NO_ROUTINE:
    case RDCU_USTOR_NO_LINK:
    case RDCU_USTOR_DEVNUM:
    case RDCU_USTOR_DESCRIPTOR:
    case RDCU_USTOR_TARGET:
    case RDCU_USTOR_NO_MATCH:
    case RDCU_USTOR_NOT_ADMITTED:
        return 1;
    default:
        return 0;
    }
}

/* One look at a time, the thread's and the shutdown's. IRQL:
 * PASSIVE_LEVEL; no lock held at entry, never the mutex. */
static ULONG hcdUstorLookGated(const char *when)
{
    ULONG verdict;

    (VOID)HcdWaitEvent(&hcdUstorLookGate, 0);
    verdict = hcdUstorLook(when);
    (VOID)KeSetEvent(&hcdUstorLookGate, IO_NO_INCREMENT, FALSE);
    return verdict;
}

/* ---- the shutdown device ---------------------------------------------- */

/* Made and registered unless it exists, the image's unload has begun or
 * the routines are not had. IRQL: PASSIVE_LEVEL; the mutex held. */
static VOID hcdUstorDeviceMakeLocked(VOID)
{
    PDEVICE_OBJECT device;
    HCD_USTOR_DEVICE *ext;
    NTSTATUS status;

    if (hcdUstorDevice != NULL || hcdUstorEnd || !hcdUstorHave) {
        return;
    }
    device = NULL;
    status = IoCreateDevice(hcdUstorDriver, sizeof(HCD_USTOR_DEVICE), NULL,
                            FILE_DEVICE_UNKNOWN, 0, FALSE, &device);
    if (!NT_SUCCESS(status)) {
        hcdUstorTrace("ustor: shutdown device not made", (ULONG)status);
        return;
    }
    ext = (HCD_USTOR_DEVICE *)device->DeviceExtension;
    ext->Kind = HCD_KIND_USTOR;
    device->Flags &= ~DO_DEVICE_INITIALIZING;
    status = hcdUstorR.Register(device);
    hcdUstorTrace("ustor: shutdown registered, status", (ULONG)status);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(device);
        return;
    }
    hcdUstorDevice = device;
}

/* Unregistered and deleted if made. IRQL: PASSIVE_LEVEL; the mutex held. */
static VOID hcdUstorDeviceDeleteLocked(VOID)
{
    if (hcdUstorDevice == NULL) {
        return;
    }
    hcdUstorR.Unregister(hcdUstorDevice);
    IoDeleteDevice(hcdUstorDevice);
    hcdUstorDevice = NULL;
    hcdUstorTrace("ustor: shutdown device deleted", 0);
}

/* Every IRP on the shutdown device, IRP_MJ_SHUTDOWN the one it is
 * registered for: the look, then success whatever it found. IRQL:
 * PASSIVE_LEVEL (the shutdown's system thread); no lock held at entry. */
NTSTATUS HcdUstorDispatch(PIRP irp)
{
    PIO_STACK_LOCATION stack;

    stack = IoGetCurrentIrpStackLocation(irp);
    if (stack->MajorFunction == IRP_MJ_SHUTDOWN && hcdUstorHave) {
        (VOID)hcdUstorLookGated("ustor: look at shutdown");
    }
    irp->IoStatus.Status = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

/* ---- the thread ------------------------------------------------------- */

/*
 * The thread uses a controller only while it finds the routines through it
 * (hcdUstorFind, the x86 helper's channel): hcdUstorUsing names it then,
 * under the mutex, and a removal of that controller waits for
 * hcdUstorFindDone, which the thread sets once it no longer uses it. That
 * wait is bounded by the helper's answer, never by a look. Past it the
 * thread needs no controller: the routines are the image's (hcdUstorR), and
 * the look's requests go to the storage stack. A removed controller is
 * dropped from the count, so the thread's next try takes another, or ends
 * when none is left. Nothing but the image's unload (HcdUstorUnload) waits
 * for the thread's end; a thread that ended on its own is reaped under the
 * mutex by the next start or removal.
 */

/* The first counted controller, or NULL. The mutex held. IRQL:
 * PASSIVE_LEVEL. */
static PHCD_CONTROLLER hcdUstorFirstCountedLocked(VOID)
{
    ULONG i;

    for (i = 0; i < HCD_USTOR_COUNTED_MAX; i++) {
        if (hcdUstorCounted[i] != NULL) {
            return hcdUstorCounted[i];
        }
    }
    return NULL;
}

/* The routines found through a counted controller, `*none` set when no
 * controller is counted. No lock held at entry; takes the mutex twice.
 * Thread only. IRQL: PASSIVE_LEVEL. */
static ULONG hcdUstorFindThroughOne(PULONG none)
{
    PHCD_CONTROLLER hc;
    ULONG found;

    *none = 0;
    if (hcdUstorHave) {
        return 1;
    }
    hcdUstorLock();
    hc = hcdUstorFirstCountedLocked();
    if (hc == NULL || hcdUstorEnd) {
        hcdUstorUnlock();
        *none = 1;
        return 0;
    }
    hcdUstorUsing = hc;
    KeClearEvent(&hcdUstorFindDone);
    hcdUstorUnlock();
    found = hcdUstorFind(hc);
    hcdUstorLock();
    hcdUstorUsing = NULL;
    (VOID)KeSetEvent(&hcdUstorFindDone, IO_NO_INCREMENT, FALSE);
    hcdUstorUnlock();
    return found;
}

/* The thread's body. Takes the mutex and the look gate in turn, never
 * both. IRQL: PASSIVE_LEVEL (a system thread); no lock held at entry, the
 * mutex held across short reads and writes of the state (hcdUstorLock to
 * hcdUstorUnlock) and across hcdUstorDeviceMakeLocked's device create and
 * register (and delete on its failure path), never across a look, a delay
 * or a wait. */
static VOID NTAPI hcdUstorThreadMain(PVOID context)
{
    LARGE_INTEGER second;
    ULONG tries;
    ULONG verdict;
    ULONG lookDone;
    ULONG looked;
    ULONG none;
    ULONG left;
    ULONG starts;
    ULONG again;

    UNREFERENCED_PARAMETER(context);
    second.QuadPart = -10000000;
    do {
        hcdUstorLock();
        starts = hcdUstorStarts;
        hcdUstorUnlock();
        verdict = RDCU_USTOR_NO_ROUTINE;
        looked = 0;
        for (tries = 0; tries < HCD_USTOR_TRIES && !hcdUstorEnd; tries++) {
            if (tries != 0) {
                (VOID)KeDelayExecutionThread(KernelMode, FALSE, &second);
                if (hcdUstorEnd) {
                    break;
                }
            }
            if (!hcdUstorFindThroughOne(&none)) {
                verdict = RDCU_USTOR_NO_ROUTINE;
                if (none) {
                    break;
                }
                continue;
            }
            if (!hcdUstorMajorFits()) {
                /* Not 2000, XP or Server 2003: nothing of this record from
                 * here on (question 1255). */
                verdict = RDCU_USTOR_NOT_NT5;
                break;
            }
            hcdUstorLock();
            left = hcdUstorCount;
            if (left != 0) {
                hcdUstorDeviceMakeLocked();
            }
            lookDone = hcdUstorLookDone;
            hcdUstorUnlock();
            if (left == 0) {
                /* Every controller removed meanwhile: no device, no look. */
                break;
            }
            if (lookDone) {
                verdict = RDCU_USTOR_WRITE;
                break;
            }
            verdict = hcdUstorLookGated("ustor: look at start");
            looked = 1;
            if (!hcdUstorRetry(verdict)) {
                break;
            }
        }
        hcdUstorTrace("ustor: thread run ends, tries", tries);
        hcdUstorTrace("ustor: thread run ends, last verdict", verdict);
        /* The end decided and said in one hold of the mutex, so a start
         * that saw this thread running is not lost: it is seen here
         * (hcdUstorStarts) and the thread goes on. */
        hcdUstorLock();
        if (looked && !hcdUstorEnd) {
            /* Done for this start of the system, whatever the verdict,
             * once a look was made. */
            hcdUstorLookDone = 1;
        }
        again = RdcuUstorThreadAgain(
            (hcdUstorStarts != starts) ? 1UL : 0UL, hcdUstorCount,
            hcdUstorEnd ? 1UL : 0UL, hcdUstorOtherMajor,
            (hcdUstorDevice != NULL) ? 1UL : 0UL, hcdUstorLookDone);
        if (!again) {
            hcdUstorThreadDone = 1;
        }
        hcdUstorUnlock();
        hcdUstorTrace("ustor: thread goes on", again);
    } while (again);
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

/* The thread's end waited for and its object released. Either under the
 * mutex with the thread past its last use of it (hcdUstorThreadDone), or
 * at the image's unload. IRQL: PASSIVE_LEVEL; takes no lock itself and holds
 * none across the wait on its own (hcdUstorReapLocked calls it with the
 * mutex held, HcdUstorUnload with none held). */
static VOID hcdUstorThreadJoin(PVOID thread)
{
    (VOID)KeWaitForSingleObject(thread, Executive, KernelMode, FALSE, NULL);
    ObDereferenceObject(thread);
}

/* A thread done on its own, reaped: the thread object taken from the state
 * and joined in one hold of the mutex, so no one else can join it. The
 * mutex held. IRQL: PASSIVE_LEVEL. */
static VOID hcdUstorReapLocked(VOID)
{
    PVOID thread;

    if (hcdUstorThread != NULL && hcdUstorThreadDone) {
        thread = hcdUstorThread;
        hcdUstorThread = NULL;
        hcdUstorThreadDone = 0;
        hcdUstorThreadJoin(thread);
    }
}

/* A new thread. The mutex held, no thread in the state. IRQL:
 * PASSIVE_LEVEL. */
static VOID hcdUstorThreadStartLocked(VOID)
{
    HANDLE handle;
    PVOID object;
    LARGE_INTEGER retry;
    NTSTATUS status;

    hcdUstorThreadDone = 0;
    status = PsCreateSystemThread(&handle, THREAD_ALL_ACCESS, NULL, NULL,
                                  NULL, hcdUstorThreadMain, NULL);
    if (!NT_SUCCESS(status)) {
        hcdUstorTrace("ustor: thread not started", (ULONG)status);
        return;
    }
    /* The reference retried until had, as HcdThreadReference does for the
     * controller's thread (fail-closed: a thread never joined is never
     * left), each failure in the trace. */
    for (;;) {
        object = NULL;
        status = ObReferenceObjectByHandle(handle, THREAD_ALL_ACCESS, NULL,
                                           KernelMode, &object, NULL);
        if (NT_SUCCESS(status)) {
            break;
        }
        hcdUstorTrace("ustor: thread not referenced yet", (ULONG)status);
        retry.QuadPart = -100000;
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &retry);
    }
    (VOID)ZwClose(handle);
    hcdUstorThread = object;
}

/* The slot of `hc` among the counted, or HCD_USTOR_COUNTED_MAX. The mutex
 * held. IRQL: PASSIVE_LEVEL. */
static ULONG hcdUstorSlot(PHCD_CONTROLLER hc)
{
    ULONG i;

    for (i = 0; i < HCD_USTOR_COUNTED_MAX; i++) {
        if (hcdUstorCounted[i] == hc) {
            return i;
        }
    }
    return HCD_USTOR_COUNTED_MAX;
}

/* The count stepped for `hc`, its slot kept with its flag. The mutex held.
 * IRQL: PASSIVE_LEVEL. */
static VOID hcdUstorCountLocked(PHCD_CONTROLLER hc, ULONG start)
{
    ULONG slot;
    ULONG counted;

    slot = hcdUstorSlot(hc);
    counted = (slot < HCD_USTOR_COUNTED_MAX) ? 1UL : 0UL;
    if (start && !counted) {
        /* No room: left uncounted, so nothing waits on it. */
        slot = hcdUstorSlot(NULL);
        if (slot >= HCD_USTOR_COUNTED_MAX) {
            return;
        }
    }
    hcdUstorCount = RdcuUstorCountStep(hcdUstorCount, &counted, start);
    if (slot < HCD_USTOR_COUNTED_MAX) {
        hcdUstorCounted[slot] = counted ? hc : NULL;
    }
}

/* IRQL: PASSIVE_LEVEL (HcdStartController, after a successful start); no
 * lock held; takes the mutex. */
VOID HcdUstorControllerStart(PHCD_CONTROLLER hc)
{
    if (!HcdUstorSystemFits()) {
        return;
    }
    hcdUstorLock();
    hcdUstorCountLocked(hc, 1);
    if (hcdUstorSlot(hc) < HCD_USTOR_COUNTED_MAX) {
        /* Seen by a thread deciding its end (hcdUstorThreadMain). */
        hcdUstorStarts++;
    }
    hcdUstorReapLocked();
    if (hcdUstorSlot(hc) < HCD_USTOR_COUNTED_MAX &&
        RdcuUstorStartWants((hcdUstorThread != NULL) ? 1UL : 0UL,
                            (hcdUstorDevice != NULL) ? 1UL : 0UL,
                            hcdUstorLookDone)) {
        hcdUstorThreadStartLocked();
    }
    hcdUstorTrace("ustor: controllers counted", hcdUstorCount);
    hcdUstorUnlock();
}

/* IRQL: PASSIVE_LEVEL (the controller's IRP_MN_REMOVE_DEVICE, after
 * HcdSerialControllerRemove); no lock held; takes the mutex. Waits only
 * while the thread finds routines through this controller. */
VOID HcdUstorControllerRemove(PHCD_CONTROLLER hc)
{
    ULONG after;

    /* NT alone, whatever the major read since: the count still lowered and
     * the device still deleted. */
    if (!RdcuPlatIsNt()) {
        return;
    }
    hcdUstorLock();
    hcdUstorCountLocked(hc, 0);
    while (hcdUstorUsing == hc) {
        /* The thread's find through this controller ends with the helper's
         * answer; the mutex is let go meanwhile. */
        hcdUstorUnlock();
        (VOID)KeWaitForSingleObject(&hcdUstorFindDone, Executive, KernelMode,
                                    FALSE, NULL);
        hcdUstorLock();
    }
    hcdUstorReapLocked();
    after = RdcuUstorRemoveAfter(hcdUstorCount,
                                 (hcdUstorThread != NULL) ? 1UL : 0UL,
                                 (hcdUstorDevice != NULL) ? 1UL : 0UL,
                                 hcdUstorLookDone);
    if (after == RDCU_USTOR_AFTER_THREAD) {
        hcdUstorThreadStartLocked();
    } else if (after == RDCU_USTOR_AFTER_DELETE) {
        hcdUstorDeviceDeleteLocked();
    }
    hcdUstorTrace("ustor: controllers counted", hcdUstorCount);
    hcdUstorUnlock();
}

/* The image's unload (hcdUnload): every controller is gone, so nothing
 * else runs here; the thread's end asked and waited for (a look under way
 * finishes first: its requests are waited for as the synchronous request's
 * contract has it), then the device deleted if one is left. IRQL:
 * PASSIVE_LEVEL; no lock held. */
VOID HcdUstorUnload(VOID)
{
    PVOID thread;

    if (!RdcuPlatIsNt()) {
        return;
    }
    hcdUstorLock();
    (VOID)InterlockedExchange((PLONG)&hcdUstorEnd, 1);
    thread = hcdUstorThread;
    hcdUstorThread = NULL;
    hcdUstorUnlock();
    if (thread != NULL) {
        hcdUstorThreadJoin(thread);
    }
    hcdUstorLock();
    hcdUstorDeviceDeleteLocked();
    hcdUstorUnlock();
}
