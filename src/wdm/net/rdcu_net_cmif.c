/*
 * net_cmif.c - the network drivers' shared glue to the connection
 * manager's interface (net_cmif.h; design record 35 sections 6.3 and
 * 6.4). WDM alone, no NDIS type: xhcinet.sys and xhcinet6.sys compile it
 * unchanged.
 *
 * IRQL: as each function says.
 */

#ifndef XHCI_HOST_TEST
/* The kit first: the core's headers bring none (rdc-usb-core record 0031),
 * and their names give way to the kit's. The two pool macros undone, as the
 * core's header did when it brought the kit. */
#include <ntddk.h>
#ifdef ExAllocatePool
#undef ExAllocatePool
#endif
#ifdef ExFreePool
#undef ExFreePool
#endif
#endif
#include "rdcu_net_cmif.h"

#if defined(_M_IX86) && defined(XHCI_FLAVOUR_QEMU) && defined(NDIS50_MINIPORT)
#define netCmIfTrace(label, value) netEarlyTrace(label, value)
#else
#define netCmIfTrace(label, value) ((VOID)0)
#endif

static const GUID netCmGuid = XHCI_CM_NET_GUID_INIT;

/* The destination volatile: an optimising compiler (WDK 7.1's cl 15 at
 * /Oxs) otherwise turns the loop into a call to the C runtime's memset, an
 * import no driver here may carry. IRQL: any; pure, takes no lock; writes
 * only the bytes given. */
static VOID netCmIfZero(PVOID p, ULONG n)
{
    volatile UCHAR *b = (volatile UCHAR *)p;

    while (n != 0) {
        *b = 0;
        b++;
        n--;
    }
}

/* IRQL: <= DISPATCH_LEVEL (an IRP completion routine; KeSetEvent without a
 * wait); takes no lock, none is held by netCmIfAsk, which waits for the
 * event. */
static NTSTATUS NTAPI netCmIfDone(PDEVICE_OBJECT DeviceObject, PIRP Irp,
                                  PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Irp);

    (VOID)KeSetEvent((PKEVENT)Context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* One request for the table to the device object below, and its wait:
 * IRP_MN_QUERY_INTERFACE, or with `ioctl` the 98 SE and ME fallback's
 * IRP_MJ_INTERNAL_DEVICE_CONTROL (xhci_cmnet.h, "THE 98 SE AND ME
 * FALLBACK"), whose table is the caller's own with Header.Size and
 * Header.Version set. The request's status. IRQL: PASSIVE_LEVEL. Takes no
 * lock; none held, as it waits (its one caller is NetCmIfAcquire). */
static NTSTATUS netCmIfAsk(PDEVICE_OBJECT Lower, BOOLEAN ioctl,
                           PXHCI_CM_NET_INTERFACE got)
{
    PIO_STACK_LOCATION next;
    LARGE_INTEGER ms;
    KEVENT done;
    PIRP irp;
    NTSTATUS status;

    netCmIfZero(got, sizeof(*got));
    netCmIfTrace(ioctl ? "net.cm.ioctl.target" : "net.cm.qi.target", (ULONG)Lower);
    irp = IoAllocateIrp(Lower->StackSize, FALSE);
    if (irp == NULL) {
        netCmIfTrace(ioctl ? "net.cm.ioctl.final" : "net.cm.qi.final",
                     (ULONG)STATUS_INSUFFICIENT_RESOURCES);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    irp->IoStatus.Information = 0;
    next = IoGetNextIrpStackLocation(irp);
    if (ioctl) {
        got->Header.Size = (USHORT)sizeof(*got);
        got->Header.Version = XHCI_CM_NET_VERSION;
        next->MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
        next->Parameters.DeviceIoControl.IoControlCode = XHCI_CM_NET_IOCTL_INTERFACE;
        next->Parameters.Others.Argument1 = got;
    } else {
        next->MajorFunction = IRP_MJ_PNP;
        next->MinorFunction = IRP_MN_QUERY_INTERFACE;
        next->Parameters.QueryInterface.InterfaceType = &netCmGuid;
        next->Parameters.QueryInterface.Size = (USHORT)sizeof(*got);
        next->Parameters.QueryInterface.Version = XHCI_CM_NET_VERSION;
        next->Parameters.QueryInterface.Interface = (PINTERFACE)got;
        next->Parameters.QueryInterface.InterfaceSpecificData = NULL;
    }
    KeInitializeEvent(&done, NotificationEvent, FALSE);
    /* IoSetCompletionRoutine without the ASSERT the checked DDK wraps it
     * in, which would import RtlAssert into the qemu builds - a pair with
     * no Windows 98 evidence (as src\hcd.h's HCD_SET_COMPLETION_ALWAYS).
     * The same three fields. */
    next->CompletionRoutine = netCmIfDone;
    next->Context = &done;
    next->Control = SL_INVOKE_ON_SUCCESS | SL_INVOKE_ON_ERROR |
                    SL_INVOKE_ON_CANCEL;
    status = IoCallDriver(Lower, irp);
    netCmIfTrace(ioctl ? "net.cm.ioctl.immediate" : "net.cm.qi.immediate",
                 (ULONG)status);
    if (status == STATUS_PENDING) {
        /* Windows 98 can return from the wait unsatisfied
         * (docs/usb-xhci-info/win98-wdm.md): wait again after 1 ms. */
        ms.QuadPart = -10000;
        while (KeWaitForSingleObject(&done, Executive, KernelMode, FALSE,
                                     NULL) != STATUS_SUCCESS) {
            (VOID)KeDelayExecutionThread(KernelMode, FALSE, &ms);
        }
    }
    status = irp->IoStatus.Status;
    netCmIfTrace(ioctl ? "net.cm.ioctl.final" : "net.cm.qi.final", (ULONG)status);
    /* An unanswered IOCTL can leave the caller's size and version intact. */
    netCmIfTrace(ioctl ? "net.cm.ioctl.ver" : "net.cm.qi.ver", got->Header.Version);
    netCmIfTrace(ioctl ? "net.cm.ioctl.size" : "net.cm.qi.size", got->Header.Size);
    IoFreeIrp(irp);
    return status;
}

/* The query first; where it is not answered (on 98 SE and ME NTKERN may
 * not carry it between two WDM drivers, record 35 section 6.3), the
 * fallback's code. *Route 1 for the query, 2 for the fallback, 0 for
 * neither. IRQL: PASSIVE_LEVEL. Takes no lock; no lock held by its callers
 * (NetCmAcquire, Net6CmAcquire). */
NTSTATUS NetCmIfAcquire(PDEVICE_OBJECT Lower, PXHCI_CM_NET_INTERFACE Iface,
                        PULONG Route)
{
    XHCI_CM_NET_INTERFACE got;
    NTSTATUS status;

    netCmIfZero(Iface, sizeof(*Iface));
    *Route = 0;
    if (Lower == NULL) {
        return STATUS_NO_SUCH_DEVICE;
    }
    status = netCmIfAsk(Lower, FALSE, &got);
    if (NT_SUCCESS(status) && got.Header.InterfaceDereference != NULL) {
        *Route = 1;
    } else {
        if (NT_SUCCESS(status)) {
            /* Answered by something that filled no table: nothing held. */
            status = STATUS_NOT_SUPPORTED;
        }
        if (status == STATUS_INSUFFICIENT_RESOURCES || status == STATUS_NO_SUCH_DEVICE) {
            return status;
        }
        status = netCmIfAsk(Lower, TRUE, &got);
        if (!NT_SUCCESS(status)) {
            return status;
        }
        *Route = 2;
    }
    if (got.Header.Version != XHCI_CM_NET_VERSION ||
        got.Header.Size < sizeof(got) ||
        got.Open == NULL || got.Close == NULL || got.QueryInfo == NULL ||
        got.TxReserve == NULL || got.TxCommit == NULL ||
        got.TxAbort == NULL || got.Log == NULL) {
        if (got.Header.InterfaceDereference != NULL) {
            got.Header.InterfaceDereference(got.Header.Context);
        }
        return STATUS_NOT_SUPPORTED;
    }
    *Iface = got;
    return STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL. Takes no lock; none held when it calls the table's
 * dereference. */
VOID NetCmIfRelease(PXHCI_CM_NET_INTERFACE Iface)
{
    PINTERFACE_DEREFERENCE deref = Iface->Header.InterfaceDereference;
    PVOID context = Iface->Header.Context;

    netCmIfZero(Iface, sizeof(*Iface));
    if (deref != NULL) {
        deref(context);
    }
}

/* IRQL: <= DISPATCH_LEVEL. Takes no lock itself (the table's QueryInfo is
 * the connection manager's); no adapter lock held by its callers
 * (NetCmQuery, Net6CmQuery). */
ULONG NetCmIfQuery(const XHCI_CM_NET_INTERFACE *Iface,
                   PXHCI_CM_NET_INFO Info)
{
    netCmIfZero(Info, sizeof(*Info));
    Info->Size = sizeof(*Info);
    if (Iface->QueryInfo == NULL ||
        Iface->QueryInfo(Iface->Header.Context, Info) != XHCI_CM_NET_OK) {
        netCmIfZero(Info, sizeof(*Info));
        Info->Size = sizeof(*Info);
        return 0;
    }
    return 1;
}

/* A start's MAC is read on the connection manager's thread at its first
 * pass after the activation, which may follow the network PDO's report;
 * an adapter registered before it would carry 00:00:00:00:00:00 for its
 * life. The count of steps bounds the wait, whatever each step lasts.
 * IRQL: PASSIVE_LEVEL. Takes no lock; none held across its sleeps. */
ULONG NetCmIfMacWait(const XHCI_CM_NET_INTERFACE *Iface,
                     PXHCI_CM_NET_INFO Info)
{
    LARGE_INTEGER step;
    ULONG n;
    ULONG i;

    step.LowPart = 0UL - NET_CMIF_MAC_STEP_MS * 10000UL;
    step.HighPart = -1;
    for (n = 0;; n++) {
        if (NetCmIfQuery(Iface, Info)) {
            for (i = 0; i < 6; i++) {
                if (Info->Mac[i] != 0) {
                    return 1;
                }
            }
        }
        if (n >= NET_CMIF_MAC_WAIT_MS / NET_CMIF_MAC_STEP_MS) {
            break;
        }
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &step);
    }
    netCmIfZero(Info, sizeof(*Info));
    Info->Size = sizeof(*Info);
    return 0;
}

/* IRQL: any. Pure, takes no lock; reads the two MACs. */
ULONG NetCmIfMacMoved(const UCHAR *Kept, const XHCI_CM_NET_INFO *Info)
{
    ULONG i;

    for (i = 0; i < 6; i++) {
        if (Kept[i] != Info->Mac[i]) {
            return 1;
        }
    }
    return 0;
}

/* LinkMbps is the total over every lane in use (40000 for a bonded Gen 3
 * link); Lanes is informational. A rate past 400 Gbit/s is taken as
 * unknown, which also keeps OID_GEN_LINK_SPEED's LinkMbps * 10000 within
 * a ULONG. IRQL: any. Pure, takes no lock. */
ULONG NetCmIfRateMbps(const XHCI_CM_NET_INFO *Info)
{
    if (Info->LinkMbps > 400000UL) {
        return 0;
    }
    return Info->LinkMbps;
}

/* IRQL: <= DISPATCH_LEVEL. Takes no lock itself (the table's TxReserve is
 * the connection manager's); called by the sender with no adapter lock held
 * (netSendOne, net6SendOne). */
ULONG NetCmIfReserve(const XHCI_CM_NET_INTERFACE *Iface, ULONG Count,
                     PUCHAR *Buffers, PXHCI_CM_NET_TOKEN Token)
{
    PVOID va[XHCI_CM_NET_TX_MAX_RESERVE];
    ULONG k;

    if (Count == 0 || Count > XHCI_CM_NET_TX_MAX_RESERVE) {
        return 0;
    }
    if (Iface->TxReserve(Iface->Header.Context, Count, va, Token) != Count) {
        return 0;
    }
    for (k = 0; k < Count; k++) {
        ((PUCHAR volatile *)Buffers)[k] = (PUCHAR)va[k];
    }
    return 1;
}

/* IRQL: <= DISPATCH_LEVEL. Takes no lock itself (the table's TxCommit is
 * the connection manager's); called by the sender with no adapter lock
 * held. */
ULONG NetCmIfCommit(const XHCI_CM_NET_INTERFACE *Iface,
                    const XHCI_CM_NET_TOKEN *Token, ULONG Count,
                    const ULONG *Lengths)
{
    return (Iface->TxCommit(Iface->Header.Context, Token, Count, Lengths) ==
            XHCI_CM_NET_OK) ? 1UL : 0UL;
}

/* IRQL: <= DISPATCH_LEVEL. Takes no lock itself (the table's TxAbort is the
 * connection manager's); called by the sender with no adapter lock held. */
VOID NetCmIfAbort(const XHCI_CM_NET_INTERFACE *Iface,
                  const XHCI_CM_NET_TOKEN *Token)
{
    Iface->TxAbort(Iface->Header.Context, Token);
}
