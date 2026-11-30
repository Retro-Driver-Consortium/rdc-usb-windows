/*
 * rdcuwtst.sys - the WDM 1.0 test driver of the shim below on Windows NT 3.1
 * to 4.0 (docs/design/0013-nt-wdm-shim-below.md, sections 10 and 13; roadmap
 * task 15.3). Test code only; nothing of it is shipped.
 *
 * Built as a Windows 98 driver of this project is built: MSVC 6.0 and the
 * Windows 2000 DDK's wdm.h, its imports held to the names Windows 98 first
 * edition gives WDM drivers (scripts/imports/rdcuwtst.sys-x86.allow). The
 * same binary runs on Windows 98 SE, where its log is the reference order of
 * the Plug and Play and power requests, and on NT 3.1 to 4.0 under
 * rdcuwdm.sys, where its log is set beside that reference.
 *
 * It touches no device. It keeps a text log of every request it receives
 * and of every answer it is given, readable through IOCTL_RDCUWT_GET_LOG
 * (rdcuwt.h), and writes each line to I/O port 0xE9 as well, QEMU's
 * isa-debugcon, so that the log of a removal, an unload and a shutdown,
 * after which nothing can be asked, is still read. On a machine with no
 * device at that port the writes go nowhere; the driver is for guests only.
 *
 * Its imports were chosen to touch each of the shim's first 28 supplied
 * calls (the design record, section 10) at least once.
 *
 * Every function's IRQL and lock state is stated at the function
 * (AGENTS.md).
 *
 * Copyright (c) 2026 Retro Driver Consortium
 */

#include <wdm.h>
#include "rdcuwt.h"

#define WT_TAG       'tWdR'
#define WT_LOG_SIZE  16384
#define WT_LINE      200

/* The test interface's class, this driver's own. */
static const GUID WtInterface =
    { 0x5c1d7a2e, 0x3b9f, 0x4e61, { 0x9a, 0x0d, 0x52, 0xf4, 0xc3, 0xb8, 0xe9, 0x01 } };

typedef struct _WT_EXT {
    PDEVICE_OBJECT Self;
    PDEVICE_OBJECT Pdo;
    PDEVICE_OBJECT Lower;
    UNICODE_STRING Iface;       /* from IoRegisterDeviceInterface */
    UNICODE_STRING DosName;
    WCHAR DosBuf[32];
    LONG Refuse;
    KEVENT Ev;
    KTIMER Timer;
    KDPC Dpc;
    KEVENT TimerEv;
    LONG TimerFired;
    BOOLEAN TimerArmed;         /* Timer set by a self-test, its deferred call to come; under Lock */
    KSPIN_LOCK Lock;
    ULONG Number;
    LONG Delay;                 /* device power requests still to hold */
    LONG HoldWake;              /* the next wait or wake request to hold */
    LIST_ENTRY Held;            /* held device power requests, under Lock */
    BOOLEAN HeldArmed;          /* HeldTimer set, its deferred call to come; under Lock */
    KTIMER HeldTimer;
    KDPC HeldDpc;
} WT_EXT, *PWT_EXT;

static char *WtLog;
static ULONG WtLogLen;
static KSPIN_LOCK WtLogLock;
static LONG WtSeq;
static LONG WtDevices;
/* Power requests held and not yet passed down by their timer's deferred
   call, all devices, plus one for each device whose held requests' timer
   is set and its deferred call still to run, plus one for each device
   whose self-test timer is armed (TimerArmed, at most one arming at a
   time) and its deferred call still to run (given back by the remove
   when it cancels the timer still queued): given back by
   the deferred call as its last act, after which it touches nothing of the device's
   or the driver's data. The remove waits for zero before it deletes the
   device, and the unload before it frees the log (the record 0013's duty
   of a hosted driver: its own code quiesced before it returns from the
   remove). Zero does not prove the deferred call has returned: on
   another processor it can still be in its last instructions, in this
   image. Nothing in WDM 1.0 proves that (KeFlushQueuedDpcs is Windows
   XP's), so on more than one processor the driver is kept loaded
   instead (IOCTL_RDCUWT_RESIDENT, WtDriver). On one processor a
   deferred call runs at DISPATCH_LEVEL and no thread runs until it has
   returned to the system, so the thread that unloads the driver cannot
   find it part way. */
static LONG WtHeldPending;
/* The driver object, for IOCTL_RDCUWT_RESIDENT to clear its unload
   routine. */
static PDRIVER_OBJECT WtDriver;

static void WtHeldDrain(PWT_EXT x);
static PCALLBACK_OBJECT WtPowerCbObj;
static PVOID WtPowerCbHandle;

/* ---- the log ------------------------------------------------------------- */

typedef struct _WT_LINEBUF {
    char B[WT_LINE];
    ULONG N;
} WT_LINEBUF;

/* Any IRQL up to DISPATCH_LEVEL; no lock held. */
static void LStr(WT_LINEBUF *l, const char *s)
{
    while (*s && l->N < WT_LINE - 3) l->B[l->N++] = *s++;
}

/* Any IRQL up to DISPATCH_LEVEL; no lock held. */
static void LHex(WT_LINEBUF *l, ULONG v)
{
    static const char d[] = "0123456789ABCDEF";
    int i;
    for (i = 28; i >= 0; i -= 4) {
        if (l->N < WT_LINE - 3) l->B[l->N++] = d[(v >> i) & 15];
    }
}

/* Any IRQL up to DISPATCH_LEVEL; no lock held. */
static void LDec(WT_LINEBUF *l, ULONG v)
{
    char t[12];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n > 0 && l->N < WT_LINE - 3) l->B[l->N++] = t[--n];
}

/* Any IRQL up to DISPATCH_LEVEL; no lock held. The string's characters
   above 0x7E are written as '?'; a NULL or empty string as "-". */
static void LUni(WT_LINEBUF *l, const WCHAR *s, ULONG bytes)
{
    ULONG i;
    if (s == NULL || bytes == 0) { LStr(l, "-"); return; }
    for (i = 0; i < bytes / 2 && s[i] != 0 && l->N < WT_LINE - 3; i++) {
        WCHAR c = s[i];
        l->B[l->N++] = (char)((c >= 0x20 && c < 0x7f) ? c : '?');
    }
}

/* Any IRQL up to DISPATCH_LEVEL; takes and releases WtLogLock. Starts a
   line with its sequence number. */
static void LBegin(WT_LINEBUF *l)
{
    l->N = 0;
    LStr(l, "WT ");
    LDec(l, (ULONG)InterlockedIncrement(&WtSeq));
    LStr(l, " ");
}

/* Any IRQL up to DISPATCH_LEVEL; takes and releases WtLogLock. */
static void LEnd(WT_LINEBUF *l)
{
    KIRQL irql;
    ULONG i;
    l->B[l->N++] = '\r';
    l->B[l->N++] = '\n';
    for (i = 0; i < l->N; i++) WRITE_PORT_UCHAR((PUCHAR)0xE9, (UCHAR)l->B[i]);
    if (WtLog == NULL) return;
    KeAcquireSpinLock(&WtLogLock, &irql);
    if (WtLogLen + l->N <= WT_LOG_SIZE) {
        for (i = 0; i < l->N; i++) WtLog[WtLogLen + i] = l->B[i];
        WtLogLen += l->N;
    }
    KeReleaseSpinLock(&WtLogLock, irql);
}

/* Any IRQL up to DISPATCH_LEVEL; no lock held. One line: a word, a value. */
static void Log2(const char *what, ULONG v)
{
    WT_LINEBUF l;
    LBegin(&l);
    LStr(&l, what);
    LStr(&l, " ");
    LHex(&l, v);
    LEnd(&l);
}

/* ---- forwarding ------------------------------------------------------------ */

/* Called at IRQL <= DISPATCH_LEVEL by the lower driver's completion; no lock
   held. */
static NTSTATUS WtDone(PDEVICE_OBJECT d, PIRP irp, PVOID ctx)
{
    UNREFERENCED_PARAMETER(d);
    UNREFERENCED_PARAMETER(irp);
    KeSetEvent((PKEVENT)ctx, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* PASSIVE_LEVEL; no lock held. Copies the current stack location to the
   next field by field (no memcpy import), sends the request down and waits
   for it; the request stays the caller's to complete. */
static NTSTATUS WtForwardWait(PWT_EXT x, PIRP irp)
{
    PIO_STACK_LOCATION cur = IoGetCurrentIrpStackLocation(irp);
    PIO_STACK_LOCATION nxt = IoGetNextIrpStackLocation(irp);
    NTSTATUS st;
    nxt->MajorFunction = cur->MajorFunction;
    nxt->MinorFunction = cur->MinorFunction;
    nxt->Flags = cur->Flags;
    nxt->Parameters.Others.Argument1 = cur->Parameters.Others.Argument1;
    nxt->Parameters.Others.Argument2 = cur->Parameters.Others.Argument2;
    nxt->Parameters.Others.Argument3 = cur->Parameters.Others.Argument3;
    nxt->Parameters.Others.Argument4 = cur->Parameters.Others.Argument4;
    nxt->FileObject = cur->FileObject;
    KeClearEvent(&x->Ev);
    IoSetCompletionRoutine(irp, WtDone, &x->Ev, TRUE, TRUE, TRUE);
    st = IoCallDriver(x->Lower, irp);
    if (st == STATUS_PENDING) {
        KeWaitForSingleObject(&x->Ev, Executive, KernelMode, FALSE, NULL);
        st = irp->IoStatus.Status;
    }
    return st;
}

/* ---- self-tests ------------------------------------------------------------- */

/* DISPATCH_LEVEL, from the timer; takes and releases the device's Lock.
   The timer marked unarmed and its event set under the Lock, then the
   self-test's arming given back in WtHeldPending as the last act, after
   the last access to the device's extension, so the remove, which waits
   for zero, cannot delete the device under it. */
static VOID WtTimerDpc(PKDPC dpc, PVOID ctx, PVOID a1, PVOID a2)
{
    PWT_EXT x = (PWT_EXT)ctx;
    LARGE_INTEGER t;
    KIRQL irql;
    UNREFERENCED_PARAMETER(dpc);
    UNREFERENCED_PARAMETER(a1);
    UNREFERENCED_PARAMETER(a2);
    KeQueryTickCount(&t);
    InterlockedIncrement(&x->TimerFired);
    Log2("timer-dpc tick", t.LowPart);
    Log2("timer-dpc irql", KeGetCurrentIrql());
    KeAcquireSpinLock(&x->Lock, &irql);
    x->TimerArmed = FALSE;
    KeSetEvent(&x->TimerEv, IO_NO_INCREMENT, FALSE);
    KeReleaseSpinLock(&x->Lock, irql);
    InterlockedDecrement(&WtHeldPending);
}

/* PASSIVE_LEVEL; no lock held. Every self-test, each result logged; the
   structured exception only when Seh is set, by the test program's
   request: on Windows 98 SE, ExRaiseStatus inside a __try stopped the
   system with a fatal exception in NTKERN (docs/testing/rdcu-ntwdm-shim.md),
   so the reference reading does not raise one. */
static void WtSelfTest(PWT_EXT x, ULONG Seh)
{
    KIRQL irql, old;
    LONG v, r;
    LARGE_INTEGER t0, due;
    NTSTATUS code;
    WT_LINEBUF l;
    BOOLEAN armed;

    KeAcquireSpinLock(&x->Lock, &irql);
    old = KeGetCurrentIrql();
    KeReleaseSpinLock(&x->Lock, irql);
    Log2("spinlock held-irql", old);
    Log2("spinlock back-irql", KeGetCurrentIrql());

    KeRaiseIrql(DISPATCH_LEVEL, &old);
    irql = KeGetCurrentIrql();
    KeLowerIrql(old);
    Log2("raise irql", irql);
    Log2("lower irql", KeGetCurrentIrql());

    v = 5;
    LBegin(&l);
    LStr(&l, "interlocked inc ");
    r = InterlockedIncrement(&v);
    LDec(&l, (ULONG)r);
    LStr(&l, " dec ");
    r = InterlockedDecrement(&v);
    LDec(&l, (ULONG)r);
    LStr(&l, " xchg-old ");
    r = InterlockedExchange(&v, 9);
    LDec(&l, (ULONG)r);
    LStr(&l, " now ");
    LDec(&l, (ULONG)v);
    LEnd(&l);

    if (Seh) {
        code = 0;
        __try {
            ExRaiseStatus((NTSTATUS)0xE0570001L);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            code = GetExceptionCode();
        }
        Log2("seh caught", (ULONG)code);
    }

    KeQueryTickCount(&t0);
    Log2("tick before-timer", t0.LowPart);
    due.QuadPart = -1000000;    /* 100 ms */
    /* One arming at a time, under the device's Lock: armed, counted and
       set only when no earlier arming's deferred call is still to come,
       so each count has its own deferred call to give it back. A
       self-test that finds the timer armed (an earlier wait ended at its
       3 s bound) neither arms nor waits. The wait may end at 3 s with
       the deferred call to come: the count keeps the remove waiting. */
    KeAcquireSpinLock(&x->Lock, &irql);
    armed = !x->TimerArmed;
    if (armed) {
        x->TimerArmed = TRUE;
        KeClearEvent(&x->TimerEv);
        InterlockedIncrement(&WtHeldPending);
        KeSetTimer(&x->Timer, due, &x->Dpc);
    }
    KeReleaseSpinLock(&x->Lock, irql);
    if (armed) {
        due.QuadPart = -30000000;   /* 3 s */
        code = KeWaitForSingleObject(&x->TimerEv, Executive, KernelMode, FALSE, &due);
        Log2("timer wait", (ULONG)code);
    } else {
        Log2("timer busy, not armed", 1);
    }
    KeQueryTickCount(&t0);
    Log2("tick after-timer", t0.LowPart);

    ObReferenceObject(x->Self);
    ObDereferenceObject(x->Self);
    Log2("obref device ok", 1);
}

/* ---- Plug and Play ------------------------------------------------------------- */

static const char *PnpName(UCHAR m)
{
    static const char *n[] = {
        "START_DEVICE", "QUERY_REMOVE_DEVICE", "REMOVE_DEVICE", "CANCEL_REMOVE_DEVICE",
        "STOP_DEVICE", "QUERY_STOP_DEVICE", "CANCEL_STOP_DEVICE", "QUERY_DEVICE_RELATIONS",
        "QUERY_INTERFACE", "QUERY_CAPABILITIES", "QUERY_RESOURCES", "QUERY_RESOURCE_REQUIREMENTS",
        "QUERY_DEVICE_TEXT", "FILTER_RESOURCE_REQUIREMENTS", "0E", "READ_CONFIG",
        "WRITE_CONFIG", "EJECT", "SET_LOCK", "QUERY_ID", "QUERY_PNP_DEVICE_STATE",
        "QUERY_BUS_INFORMATION", "DEVICE_USAGE_NOTIFICATION", "SURPRISE_REMOVAL"
    };
    return m < sizeof(n) / sizeof(n[0]) ? n[m] : "OTHER";
}

/* PASSIVE_LEVEL; no lock held. */
static void WtLogCaps(PDEVICE_CAPABILITIES c)
{
    WT_LINEBUF l;
    int i;
    LBegin(&l);
    LStr(&l, "caps size ");
    LDec(&l, c->Size);
    LStr(&l, " ver ");
    LDec(&l, c->Version);
    LStr(&l, " removable ");
    LDec(&l, c->Removable);
    LStr(&l, " surpriseok ");
    LDec(&l, c->SurpriseRemovalOK);
    LStr(&l, " uniqueid ");
    LDec(&l, c->UniqueID);
    LStr(&l, " address ");
    LHex(&l, c->Address);
    LStr(&l, " ui ");
    LHex(&l, c->UINumber);
    LStr(&l, " dstate");
    for (i = 0; i < PowerSystemMaximum; i++) {
        LStr(&l, " ");
        LDec(&l, (ULONG)c->DeviceState[i]);
    }
    LStr(&l, " syswake ");
    LDec(&l, (ULONG)c->SystemWake);
    LStr(&l, " devwake ");
    LDec(&l, (ULONG)c->DeviceWake);
    LEnd(&l);
}

/* PASSIVE_LEVEL (the PnP requests are sent at PASSIVE_LEVEL); no lock held. */
static NTSTATUS WtPnp(PDEVICE_OBJECT d, PIRP irp)
{
    PWT_EXT x = (PWT_EXT)d->DeviceExtension;
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(irp);
    UCHAR m = s->MinorFunction;
    NTSTATUS st;
    WT_LINEBUF l;

    LBegin(&l);
    LStr(&l, "PNP ");
    LStr(&l, PnpName(m));
    LStr(&l, " minor ");
    LHex(&l, m);
    LStr(&l, " st ");
    LHex(&l, (ULONG)irp->IoStatus.Status);
    LStr(&l, " irql ");
    LDec(&l, KeGetCurrentIrql());
    if (m == IRP_MN_QUERY_ID) { LStr(&l, " idtype "); LDec(&l, (ULONG)s->Parameters.QueryId.IdType); }
    if (m == IRP_MN_QUERY_DEVICE_RELATIONS) { LStr(&l, " type "); LDec(&l, (ULONG)s->Parameters.QueryDeviceRelations.Type); }
    if (m == IRP_MN_QUERY_DEVICE_TEXT) { LStr(&l, " text "); LDec(&l, (ULONG)s->Parameters.QueryDeviceText.DeviceTextType); }
    if (m == IRP_MN_START_DEVICE) {
        LStr(&l, " res ");
        LHex(&l, (ULONG)s->Parameters.StartDevice.AllocatedResources);
        LStr(&l, " tr ");
        LHex(&l, (ULONG)s->Parameters.StartDevice.AllocatedResourcesTranslated);
        if (s->Parameters.StartDevice.AllocatedResources != NULL) {
            LStr(&l, " res-count ");
            LDec(&l, s->Parameters.StartDevice.AllocatedResources->Count);
        }
        if (s->Parameters.StartDevice.AllocatedResourcesTranslated != NULL) {
            LStr(&l, " tr-count ");
            LDec(&l, s->Parameters.StartDevice.AllocatedResourcesTranslated->Count);
        }
    }
    if (m == IRP_MN_FILTER_RESOURCE_REQUIREMENTS) {
        LStr(&l, " list ");
        LHex(&l, (ULONG)s->Parameters.FilterResourceRequirements.IoResourceRequirementList);
        LStr(&l, " info ");
        LHex(&l, (ULONG)irp->IoStatus.Information);
    }
    LEnd(&l);

    switch (m) {
    case IRP_MN_START_DEVICE:
        st = WtForwardWait(x, irp);
        Log2("PNP-done START_DEVICE st", (ULONG)st);
        if (NT_SUCCESS(st) && x->Iface.Buffer != NULL) {
            NTSTATUS e = IoSetDeviceInterfaceState(&x->Iface, TRUE);
            Log2("iface-on st", (ULONG)e);
        }
        if (NT_SUCCESS(st)) WtSelfTest(x, 0);
        irp->IoStatus.Status = st;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        return st;

    case IRP_MN_QUERY_CAPABILITIES:
        st = WtForwardWait(x, irp);
        Log2("PNP-done QUERY_CAPABILITIES st", (ULONG)st);
        if (NT_SUCCESS(st)) WtLogCaps(s->Parameters.DeviceCapabilities.Capabilities);
        irp->IoStatus.Status = st;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        return st;

    case IRP_MN_QUERY_REMOVE_DEVICE:
        if (InterlockedExchange(&x->Refuse, 0)) {
            Log2("query-remove refused", 1);
            irp->IoStatus.Status = STATUS_UNSUCCESSFUL;
            IoCompleteRequest(irp, IO_NO_INCREMENT);
            return STATUS_UNSUCCESSFUL;
        }
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;

    case IRP_MN_CANCEL_REMOVE_DEVICE:
        st = WtForwardWait(x, irp);
        Log2("PNP-done CANCEL_REMOVE_DEVICE st", (ULONG)st);
        if (st == STATUS_NOT_SUPPORTED) st = STATUS_SUCCESS;
        irp->IoStatus.Status = st;
        IoCompleteRequest(irp, IO_NO_INCREMENT);
        return st;

    case IRP_MN_REMOVE_DEVICE:
        if (x->Iface.Buffer != NULL) {
            NTSTATUS e = IoSetDeviceInterfaceState(&x->Iface, FALSE);
            Log2("iface-off st", (ULONG)e);
        }
        /* The self-test's timer: cancelled while still queued, its count
           given back here; otherwise its deferred call gives it back. */
        if (KeCancelTimer(&x->Timer)) InterlockedDecrement(&WtHeldPending);
        /* No power request of ours is still to be passed down: the shim
           sends the remove only once its requests completed, and the
           deferred call that passed them down is waited for here. The
           held requests' timer is not cancelled: its setting is counted,
           so its deferred call is waited for too. */
        WtHeldDrain(x);
        irp->IoStatus.Status = STATUS_SUCCESS;
        IoSkipCurrentIrpStackLocation(irp);
        st = IoCallDriver(x->Lower, irp);
        Log2("PNP-done REMOVE_DEVICE st", (ULONG)st);
        IoDetachDevice(x->Lower);
        IoDeleteSymbolicLink(&x->DosName);
        if (x->Iface.Buffer != NULL) RtlFreeUnicodeString(&x->Iface);
        Log2("device deleted number", x->Number);
        InterlockedDecrement(&WtDevices);
        IoDeleteDevice(d);
        return st;

    case IRP_MN_STOP_DEVICE:
    case IRP_MN_QUERY_STOP_DEVICE:
    case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;

    default:
        break;
    }
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

/* ---- power ------------------------------------------------------------------ */

/* IRQL <= DISPATCH_LEVEL, as the system calls a power completion function;
   no lock held. */
static VOID WtPoReqDone(PDEVICE_OBJECT d, UCHAR minor, POWER_STATE ps, PVOID ctx, PIO_STATUS_BLOCK io)
{
    WT_LINEBUF l;
    UNREFERENCED_PARAMETER(d);
    UNREFERENCED_PARAMETER(ctx);
    LBegin(&l);
    LStr(&l, "poreq-done minor ");
    LHex(&l, minor);
    LStr(&l, " D");
    LDec(&l, (ULONG)ps.DeviceState - 1);
    LStr(&l, " st ");
    LHex(&l, (ULONG)io->Status);
    LStr(&l, " irql ");
    LDec(&l, KeGetCurrentIrql());
    LEnd(&l);
}

/* DISPATCH_LEVEL, the held requests' timer; takes and releases the
   device's Lock. Every held power request taken off the device's list
   first, then each passed down; the device's extension is not touched
   after the list is taken, since the last request's completion can let
   the device's removal go on, on another processor. The timer is marked
   unset under the same hold of the Lock, so a request held after it sets
   the timer again rather than being left on the list. WtHeldPending is
   given back last: one for each request passed down and one for the
   timer's own setting. */
static VOID WtHeldDpc(PKDPC dpc, PVOID ctx, PVOID a1, PVOID a2)
{
    PWT_EXT x = (PWT_EXT)ctx;
    PDEVICE_OBJECT lower = x->Lower;
    LIST_ENTRY taken;
    KIRQL irql;
    ULONG n = 0, k;
    UNREFERENCED_PARAMETER(dpc);
    UNREFERENCED_PARAMETER(a1);
    UNREFERENCED_PARAMETER(a2);
    InitializeListHead(&taken);
    KeAcquireSpinLock(&x->Lock, &irql);
    while (!IsListEmpty(&x->Held)) {
        PLIST_ENTRY e;
        e = RemoveHeadList(&x->Held);
        InsertTailList(&taken, e);
    }
    x->HeldArmed = FALSE;
    KeReleaseSpinLock(&x->Lock, irql);
    while (!IsListEmpty(&taken)) {
        PLIST_ENTRY e;
        PIRP irp;
        e = RemoveHeadList(&taken);
        irp = CONTAINING_RECORD(e, IRP, Tail.Overlay.ListEntry);
        if (IoGetCurrentIrpStackLocation(irp)->MinorFunction != IRP_MN_WAIT_WAKE) irp->IoStatus.Status = STATUS_SUCCESS;
        PoStartNextPowerIrp(irp);
        IoSkipCurrentIrpStackLocation(irp);
        PoCallDriver(lower, irp);
        n++;
    }
    Log2("held power requests passed down", n);
    for (k = 0; k <= n; k++) InterlockedDecrement(&WtHeldPending);
}

/* PASSIVE_LEVEL, or the IRQL of a power request; takes and releases the
   device's Lock. One power request held, pending, passed down by the
   timer's deferred call at most 300 ms later. The request is counted
   before it is on the list, and the timer is set, and counted, under the
   same hold of the Lock as the insertion, only when it is not already
   set: the deferred call may take the request the moment the Lock is
   released, so nothing of the request or the device is touched after. */
static NTSTATUS WtHold(PWT_EXT x, PIRP irp)
{
    KIRQL irql;
    LARGE_INTEGER due;
    UCHAR minor = IoGetCurrentIrpStackLocation(irp)->MinorFunction;
    Log2("power request held, minor", minor);
    due.QuadPart = -3000000;
    InterlockedIncrement(&WtHeldPending);
    IoMarkIrpPending(irp);
    KeAcquireSpinLock(&x->Lock, &irql);
    InsertTailList(&x->Held, &irp->Tail.Overlay.ListEntry);
    if (!x->HeldArmed) {
        x->HeldArmed = TRUE;
        InterlockedIncrement(&WtHeldPending);
        KeSetTimer(&x->HeldTimer, due, &x->HeldDpc);
    }
    KeReleaseSpinLock(&x->Lock, irql);
    return STATUS_PENDING;
}

/* PASSIVE_LEVEL; no lock held. Waits for every held power request to have
   been passed down and every set held-requests timer's deferred call to
   have given its counts back. */
static void WtHeldDrain(PWT_EXT x)
{
    LARGE_INTEGER t;
    t.QuadPart = -100000;       /* 10 ms */
    while (*(volatile LONG *)&WtHeldPending != 0) {
        KeClearEvent(&x->Ev);
        KeWaitForSingleObject(&x->Ev, Executive, KernelMode, FALSE, &t);
    }
}

/* PASSIVE_LEVEL (DO_POWER_PAGABLE is set); no lock held. */
static NTSTATUS WtPower(PDEVICE_OBJECT d, PIRP irp)
{
    PWT_EXT x = (PWT_EXT)d->DeviceExtension;
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(irp);
    UCHAR m = s->MinorFunction;
    WT_LINEBUF l;

    LBegin(&l);
    LStr(&l, "POWER minor ");
    LHex(&l, m);
    if (m == IRP_MN_SET_POWER || m == IRP_MN_QUERY_POWER) {
        LStr(&l, s->Parameters.Power.Type == SystemPowerState ? " system S" : " device D");
        if (s->Parameters.Power.Type == SystemPowerState) LDec(&l, (ULONG)s->Parameters.Power.State.SystemState - 1);
        else LDec(&l, (ULONG)s->Parameters.Power.State.DeviceState - 1);
        LStr(&l, " action ");
        LDec(&l, (ULONG)s->Parameters.Power.ShutdownType);
        LStr(&l, " ctx ");
        LHex(&l, s->Parameters.Power.SystemContext);
    }
    LStr(&l, " st ");
    LHex(&l, (ULONG)irp->IoStatus.Status);
    LStr(&l, " irql ");
    LDec(&l, KeGetCurrentIrql());
    LEnd(&l);

    if (m == IRP_MN_SET_POWER && s->Parameters.Power.Type == SystemPowerState) {
        POWER_STATE ps;
        NTSTATUS e;
        ps.DeviceState = s->Parameters.Power.State.SystemState == PowerSystemWorking ? PowerDeviceD0 : PowerDeviceD3;
        e = PoRequestPowerIrp(x->Pdo, IRP_MN_SET_POWER, ps, WtPoReqDone, x, NULL);
        Log2("poreq st", (ULONG)e);
    } else if (m == IRP_MN_SET_POWER && s->Parameters.Power.Type == DevicePowerState) {
        POWER_STATE prev = PoSetPowerState(d, DevicePowerState, s->Parameters.Power.State);
        Log2("posetstate prev", (ULONG)prev.DeviceState);
        if (x->Delay > 0 && InterlockedDecrement(&x->Delay) >= 0) return WtHold(x, irp);
    } else if (m == IRP_MN_WAIT_WAKE && InterlockedExchange(&x->HoldWake, 0)) {
        return WtHold(x, irp);
    }
    if (m == IRP_MN_SET_POWER || m == IRP_MN_QUERY_POWER) irp->IoStatus.Status = STATUS_SUCCESS;
    PoStartNextPowerIrp(irp);
    IoSkipCurrentIrpStackLocation(irp);
    return PoCallDriver(x->Lower, irp);
}

/* ---- the other requests -------------------------------------------------------- */

/* PASSIVE_LEVEL; no lock held. */
static NTSTATUS WtSysCtl(PDEVICE_OBJECT d, PIRP irp)
{
    PWT_EXT x = (PWT_EXT)d->DeviceExtension;
    Log2("SYSTEM_CONTROL minor", IoGetCurrentIrpStackLocation(irp)->MinorFunction);
    IoSkipCurrentIrpStackLocation(irp);
    return IoCallDriver(x->Lower, irp);
}

/* PASSIVE_LEVEL; no lock held. */
static NTSTATUS WtCreateClose(PDEVICE_OBJECT d, PIRP irp)
{
    UNREFERENCED_PARAMETER(d);
    Log2(IoGetCurrentIrpStackLocation(irp)->MajorFunction == IRP_MJ_CREATE ? "CREATE" : "CLOSE", 0);
    irp->IoStatus.Status = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL; takes and releases WtLogLock. */
static NTSTATUS WtIoctl(PDEVICE_OBJECT d, PIRP irp)
{
    PWT_EXT x = (PWT_EXT)d->DeviceExtension;
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(irp);
    ULONG code = s->Parameters.DeviceIoControl.IoControlCode;
    ULONG out = s->Parameters.DeviceIoControl.OutputBufferLength;
    char *buf = (char *)irp->AssociatedIrp.SystemBuffer;
    NTSTATUS st = STATUS_SUCCESS;
    ULONG n = 0, i;
    KIRQL irql;

    Log2("IOCTL", code);
    if (code == IOCTL_RDCUWT_GET_LOG) {
        KeAcquireSpinLock(&WtLogLock, &irql);
        n = WtLogLen < out ? WtLogLen : out;
        for (i = 0; i < n; i++) buf[i] = WtLog[i];
        KeReleaseSpinLock(&WtLogLock, irql);
    } else if (code == IOCTL_RDCUWT_REFUSE) {
        if (s->Parameters.DeviceIoControl.InputBufferLength < sizeof(ULONG)) st = STATUS_INVALID_PARAMETER;
        else InterlockedExchange(&x->Refuse, *(ULONG *)buf ? 1 : 0);
    } else if (code == IOCTL_RDCUWT_POREQ) {
        ULONG k, cnt = s->Parameters.DeviceIoControl.InputBufferLength >= sizeof(ULONG) ? *(ULONG *)buf : 0;
        POWER_STATE ps;
        ps.DeviceState = PowerDeviceD0;
        if (cnt > 64) cnt = 64;
        InterlockedExchange(&x->Delay, (LONG)cnt);
        for (k = 0; k < cnt; k++) {
            if (PoRequestPowerIrp(x->Pdo, IRP_MN_SET_POWER, ps, WtPoReqDone, x, NULL) != STATUS_PENDING) break;
        }
        Log2("poreq asked", k);
    } else if (code == IOCTL_RDCUWT_WAKE) {
        POWER_STATE ps;
        NTSTATUS e;
        ps.SystemState = PowerSystemWorking;
        InterlockedExchange(&x->HoldWake, 1);
        e = PoRequestPowerIrp(x->Pdo, IRP_MN_WAIT_WAKE, ps, WtPoReqDone, x, NULL);
        Log2("wake asked st", (ULONG)e);
    } else if (code == IOCTL_RDCUWT_RESIDENT) {
        /* Read by the system, or the shim, only once this driver's last
           device is gone: cleared here, with a device open, it is seen
           by every unload to come. */
        ULONG cpus = s->Parameters.DeviceIoControl.InputBufferLength >= sizeof(ULONG) ? *(ULONG *)buf : 0;
        if (cpus != 1) WtDriver->DriverUnload = NULL;
        Log2("resident processors", cpus);
        Log2("resident unload kept", WtDriver->DriverUnload != NULL ? 1 : 0);
    } else if (code == IOCTL_RDCUWT_SELFTEST) {
        WtSelfTest(x, s->Parameters.DeviceIoControl.InputBufferLength >= sizeof(ULONG) ? *(ULONG *)buf : 0);
    } else {
        st = STATUS_INVALID_DEVICE_REQUEST;
    }
    irp->IoStatus.Status = st;
    irp->IoStatus.Information = n;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}

/* ---- AddDevice, unload, entry ------------------------------------------------- */

/* PASSIVE_LEVEL; no lock held. One property, its status and first string. */
static void WtLogProp(PDEVICE_OBJECT pdo, DEVICE_REGISTRY_PROPERTY p, const char *what)
{
    WCHAR b[128];
    ULONG len = 0;
    NTSTATUS st;
    WT_LINEBUF l;
    st = IoGetDeviceProperty(pdo, p, sizeof(b) - 2, b, &len);
    b[127] = 0;
    LBegin(&l);
    LStr(&l, "prop ");
    LStr(&l, what);
    LStr(&l, " st ");
    LHex(&l, (ULONG)st);
    LStr(&l, " len ");
    LDec(&l, len);
    LStr(&l, " ");
    if (NT_SUCCESS(st)) LUni(&l, b, len); else LStr(&l, "-");
    LEnd(&l);
}

/* PASSIVE_LEVEL; no lock held. */
static NTSTATUS WtAddDevice(PDRIVER_OBJECT drv, PDEVICE_OBJECT pdo)
{
    PDEVICE_OBJECT d = NULL;
    PWT_EXT x;
    NTSTATUS st;
    UNICODE_STRING name;
    WCHAR nbuf[32];
    ULONG num = (ULONG)InterlockedIncrement(&WtDevices) - 1;
    HANDLE h;
    WT_LINEBUF l;
    static const WCHAR dev[] = L"\\Device\\RdcuWtst0";
    static const WCHAR dos[] = L"\\DosDevices\\RdcuWtst0";
    int i;

    Log2("AddDevice pdo", (ULONG)pdo);
    for (i = 0; dev[i]; i++) nbuf[i] = dev[i];
    nbuf[i - 1] = (WCHAR)(L'0' + (num % 10));
    nbuf[i] = 0;
    RtlInitUnicodeString(&name, nbuf);
    st = IoCreateDevice(drv, sizeof(WT_EXT), &name, FILE_DEVICE_UNKNOWN, 0, FALSE, &d);
    Log2("IoCreateDevice st", (ULONG)st);
    if (!NT_SUCCESS(st)) { InterlockedDecrement(&WtDevices); return st; }
    x = (PWT_EXT)d->DeviceExtension;
    for (i = 0; i < (int)sizeof(*x); i++) ((UCHAR *)x)[i] = 0;
    x->Self = d;
    x->Pdo = pdo;
    x->Number = num;
    KeInitializeEvent(&x->Ev, NotificationEvent, FALSE);
    KeInitializeEvent(&x->TimerEv, NotificationEvent, FALSE);
    x->TimerArmed = FALSE;
    KeInitializeTimer(&x->Timer);
    KeInitializeDpc(&x->Dpc, WtTimerDpc, x);
    KeInitializeSpinLock(&x->Lock);
    InitializeListHead(&x->Held);
    x->HeldArmed = FALSE;
    KeInitializeTimer(&x->HeldTimer);
    KeInitializeDpc(&x->HeldDpc, WtHeldDpc, x);
    Log2("driver-object match", d->DriverObject == drv ? 1 : 0);

    x->Lower = IoAttachDeviceToDeviceStack(d, pdo);
    LBegin(&l);
    LStr(&l, "attach lower ");
    LHex(&l, (ULONG)x->Lower);
    LStr(&l, " stacksize ");
    LDec(&l, (ULONG)d->StackSize);
    LEnd(&l);
    if (x->Lower == NULL) {
        IoDeleteDevice(d);
        InterlockedDecrement(&WtDevices);
        return STATUS_NO_SUCH_DEVICE;
    }

    for (i = 0; dos[i]; i++) x->DosBuf[i] = dos[i];
    x->DosBuf[i - 1] = (WCHAR)(L'0' + (num % 10));
    x->DosBuf[i] = 0;
    RtlInitUnicodeString(&x->DosName, x->DosBuf);
    Log2("dosname st", (ULONG)IoCreateSymbolicLink(&x->DosName, &name));

    WtLogProp(pdo, DevicePropertyDeviceDescription, "desc");
    WtLogProp(pdo, DevicePropertyHardwareID, "hwid");
    WtLogProp(pdo, DevicePropertyCompatibleIDs, "compat");
    WtLogProp(pdo, DevicePropertyDriverKeyName, "driverkey");
    WtLogProp(pdo, DevicePropertyPhysicalDeviceObjectName, "pdoname");
    WtLogProp(pdo, DevicePropertyClassName, "class");

    st = IoOpenDeviceRegistryKey(pdo, PLUGPLAY_REGKEY_DEVICE, KEY_ALL_ACCESS, &h);
    Log2("devkey device st", (ULONG)st);
    if (NT_SUCCESS(st)) {
        UNICODE_STRING vn;
        ULONG one = 1;
        RtlInitUnicodeString(&vn, L"RdcuWtstSeen");
        Log2("devkey set st", (ULONG)ZwSetValueKey(h, &vn, 0, REG_DWORD, &one, sizeof(one)));
        ZwClose(h);
    }
    st = IoOpenDeviceRegistryKey(pdo, PLUGPLAY_REGKEY_DRIVER, KEY_READ, &h);
    Log2("devkey driver st", (ULONG)st);
    if (NT_SUCCESS(st)) ZwClose(h);

    st = IoRegisterDeviceInterface(pdo, &WtInterface, NULL, &x->Iface);
    LBegin(&l);
    LStr(&l, "iface st ");
    LHex(&l, (ULONG)st);
    LStr(&l, " name ");
    if (NT_SUCCESS(st)) LUni(&l, x->Iface.Buffer, x->Iface.Length); else LStr(&l, "-");
    LEnd(&l);
    if (!NT_SUCCESS(st)) { x->Iface.Buffer = NULL; x->Iface.Length = 0; }

    d->Flags |= DO_POWER_PAGABLE;
    d->Flags &= ~DO_DEVICE_INITIALIZING;
    return STATUS_SUCCESS;
}

/* PASSIVE_LEVEL, or the IRQL Windows calls a callback at; no lock held. */
static VOID WtPowerCb(PVOID ctx, PVOID a1, PVOID a2)
{
    WT_LINEBUF l;
    UNREFERENCED_PARAMETER(ctx);
    LBegin(&l);
    LStr(&l, "powerstate-callback a1 ");
    LHex(&l, (ULONG)a1);
    LStr(&l, " a2 ");
    LHex(&l, (ULONG)a2);
    LStr(&l, " irql ");
    LDec(&l, KeGetCurrentIrql());
    LEnd(&l);
}

/* PASSIVE_LEVEL; no lock held. */
static VOID WtUnload(PDRIVER_OBJECT drv)
{
    char *p;
    UNREFERENCED_PARAMETER(drv);
    Log2("Unload devices", (ULONG)WtDevices);
    /* No device is left, so no held request either; the counts of a
       deferred call that passed the last one down are waited for. Its
       last instructions are not: reached only on one processor, where
       none can be left (WtHeldPending; IOCTL_RDCUWT_RESIDENT). */
    while (*(volatile LONG *)&WtHeldPending != 0) { }
    if (WtPowerCbHandle != NULL) ExUnregisterCallback(WtPowerCbHandle);
    if (WtPowerCbObj != NULL) ObDereferenceObject(WtPowerCbObj);
    p = WtLog;
    WtLog = NULL;
    if (p != NULL) ExFreePool(p);
}

/* PASSIVE_LEVEL; no lock held. */
NTSTATUS DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING path)
{
    WT_LINEBUF l;
    UNICODE_STRING cbname;
    OBJECT_ATTRIBUTES oa;
    NTSTATUS st;

    WtDriver = drv;
    KeInitializeSpinLock(&WtLogLock);
    WtLog = (char *)ExAllocatePoolWithTag(NonPagedPool, WT_LOG_SIZE, WT_TAG);
    WtLogLen = 0;

    LBegin(&l);
    LStr(&l, "DriverEntry path ");
    LUni(&l, path->Buffer, path->Length);
    LEnd(&l);
    LBegin(&l);
    LStr(&l, "wdm 1.0 ");
    LDec(&l, IoIsWdmVersionAvailable(1, 0));
    LStr(&l, " 1.10 ");
    LDec(&l, IoIsWdmVersionAvailable(1, 0x10));
    LStr(&l, " 2.0 ");
    LDec(&l, IoIsWdmVersionAvailable(2, 0));
    LEnd(&l);
    LBegin(&l);
    LStr(&l, "driver-object size ");
    LDec(&l, (ULONG)drv->Size);
    LStr(&l, " ext ");
    LHex(&l, (ULONG)drv->DriverExtension);
    LStr(&l, " name ");
    LUni(&l, drv->DriverName.Buffer, drv->DriverName.Length);
    LEnd(&l);
    if (drv->DriverExtension != NULL) {
        LBegin(&l);
        LStr(&l, "driver-extension service ");
        LUni(&l, drv->DriverExtension->ServiceKeyName.Buffer, drv->DriverExtension->ServiceKeyName.Length);
        LEnd(&l);
    }

    ObReferenceObject(drv);
    ObDereferenceObject(drv);
    Log2("obref driver ok", 1);

    RtlInitUnicodeString(&cbname, L"\\Callback\\PowerState");
    InitializeObjectAttributes(&oa, &cbname, OBJ_CASE_INSENSITIVE, NULL, NULL);
    st = ExCreateCallback(&WtPowerCbObj, &oa, FALSE, TRUE);
    Log2("callback create st", (ULONG)st);
    if (NT_SUCCESS(st)) {
        WtPowerCbHandle = ExRegisterCallback(WtPowerCbObj, WtPowerCb, NULL);
        Log2("callback register ok", WtPowerCbHandle != NULL ? 1 : 0);
    } else {
        WtPowerCbObj = NULL;
    }

    drv->MajorFunction[IRP_MJ_CREATE] = WtCreateClose;
    drv->MajorFunction[IRP_MJ_CLOSE] = WtCreateClose;
    drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = WtIoctl;
    drv->MajorFunction[IRP_MJ_PNP] = WtPnp;
    drv->MajorFunction[IRP_MJ_POWER] = WtPower;
    drv->MajorFunction[IRP_MJ_SYSTEM_CONTROL] = WtSysCtl;
    drv->DriverUnload = WtUnload;
    drv->DriverExtension->AddDevice = WtAddDevice;
    return STATUS_SUCCESS;
}
