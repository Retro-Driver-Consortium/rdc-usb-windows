/*
 * Hold the two CM interface routes and their early trace to the same
 * target and to the status observed before and after completion.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <string.h>
#include <ntddk.h>
#include "../wdm/net/rdcu_net_cmif.h"
#include "test_harness.h"

static DEVICE_OBJECT lower = { 3 };
static IRP request;
static unsigned int calls;
static unsigned int releases;
static unsigned int waits;
static BOOLEAN failAlloc, removed;

/* The release leg links without a trace sink. */
#if defined(XHCI_FLAVOUR_QEMU)
static unsigned int traces;

static const struct {
    const char *label;
    ULONG value;
} expected[] = {
    { "net.cm.qi.target", 0 },
    { "net.cm.qi.immediate", STATUS_PENDING },
    { "net.cm.qi.final", (ULONG)STATUS_NOT_SUPPORTED },
    { "net.cm.qi.ver", 0 },
    { "net.cm.qi.size", 0 },
    { "net.cm.ioctl.target", 0 },
    { "net.cm.ioctl.immediate", STATUS_SUCCESS },
    { "net.cm.ioctl.final", STATUS_SUCCESS },
    { "net.cm.ioctl.ver", XHCI_CM_NET_VERSION + 1 },
    { "net.cm.ioctl.size", sizeof(XHCI_CM_NET_INTERFACE) - 1 }
};

VOID netEarlyTrace(const char *label, ULONG value)
{
    ULONG wanted;

    CHECK(traces < sizeof(expected) / sizeof(expected[0]), "trace count within fixture");
    if (traces < sizeof(expected) / sizeof(expected[0])) {
        CHECK(strcmp(label, failAlloc && traces == 1 ?
                     "net.cm.qi.final" : expected[traces].label) == 0, "trace label in order");
        wanted = expected[traces].value;
        if (traces == 0 || traces == 5) {
            wanted = (ULONG)&lower;
        } else if (failAlloc && traces == 1) {
            wanted = (ULONG)STATUS_INSUFFICIENT_RESOURCES;
        } else if (removed && (traces == 1 || traces == 2)) {
            wanted = (ULONG)STATUS_NO_SUCH_DEVICE;
        }
        CHECK_EQ(value, wanted, "trace value");
    }
    traces++;
}
#endif

PIRP IoAllocateIrp(int stackSize, BOOLEAN chargeQuota)
{
    CHECK_EQ(stackSize, lower.StackSize, "IRP uses lower device stack size");
    CHECK(!chargeQuota, "no quota charge");
    memset(&request, 0, sizeof(request));
    return failAlloc ? NULL : &request;
}

PIO_STACK_LOCATION IoGetNextIrpStackLocation(PIRP irp)
{
    return &irp->Stack;
}

VOID IoFreeIrp(PIRP irp)
{
    CHECK(irp == &request, "free the allocated IRP");
    releases++;
}

VOID KeInitializeEvent(PKEVENT event, int type, BOOLEAN initial)
{
    CHECK_EQ(type, NotificationEvent, "completion event type");
    event->Signaled = initial;
}

LONG KeSetEvent(PKEVENT event, int increment, BOOLEAN wait)
{
    CHECK_EQ(increment, IO_NO_INCREMENT, "completion event increment");
    CHECK(!wait, "completion does not wait");
    event->Signaled = TRUE;
    return 0;
}

NTSTATUS NTAPI IoCallDriver(PDEVICE_OBJECT device, PIRP irp)
{
    PIO_STACK_LOCATION stack = &irp->Stack;
    PINTERFACE hdr;

    calls++;
    CHECK(device == &lower, "both routes target the lower device");
    CHECK_EQ(irp->IoStatus.Status, STATUS_NOT_SUPPORTED, "preset IRP status");
    CHECK_EQ(stack->Control, SL_INVOKE_ON_SUCCESS | SL_INVOKE_ON_ERROR |
                             SL_INVOKE_ON_CANCEL, "completion flags");
    if (calls == 1) {
        CHECK(stack->Parameters.QueryInterface.InterfaceSpecificData == NULL,
              "QUERY_INTERFACE supplies no platform opt-in");
        CHECK_EQ(stack->MajorFunction, IRP_MJ_PNP, "route 1 PnP");
        CHECK_EQ(stack->MinorFunction, IRP_MN_QUERY_INTERFACE, "route 1 query interface");
        CHECK_EQ(stack->Parameters.QueryInterface.Size, sizeof(XHCI_CM_NET_INTERFACE),
                 "query requests table size");
        CHECK_EQ(stack->Parameters.QueryInterface.Version, XHCI_CM_NET_VERSION,
                 "query requests table version");
        if (removed) {
            irp->IoStatus.Status = STATUS_NO_SUCH_DEVICE;
            return STATUS_NO_SUCH_DEVICE;
        }
        return STATUS_PENDING;
    }
    CHECK_EQ(stack->MajorFunction, IRP_MJ_INTERNAL_DEVICE_CONTROL, "route 2 internal IOCTL");
    CHECK_EQ(stack->Parameters.DeviceIoControl.IoControlCode, XHCI_CM_NET_IOCTL_INTERFACE,
             "route 2 interface IOCTL");
    hdr = (PINTERFACE)stack->Parameters.Others.Argument1;
    CHECK_EQ(hdr->Size, sizeof(XHCI_CM_NET_INTERFACE), "IOCTL seeds table size");
    CHECK_EQ(hdr->Version, XHCI_CM_NET_VERSION, "IOCTL seeds table version");
    hdr->Size--;
    hdr->Version++;
    irp->IoStatus.Status = STATUS_SUCCESS;
    CHECK_EQ(stack->CompletionRoutine(device, irp, stack->Context),
             STATUS_MORE_PROCESSING_REQUIRED, "completion leaves IRP to caller");
    return STATUS_SUCCESS;
}

NTSTATUS KeWaitForSingleObject(PVOID object, int reason, int mode,
                               BOOLEAN alertable, PLARGE_INTEGER timeout)
{
    PIO_STACK_LOCATION stack = &request.Stack;
    PKEVENT event = (PKEVENT)object;

    waits++;
    CHECK_EQ(reason, Executive, "wait reason");
    CHECK_EQ(mode, KernelMode, "wait mode");
    CHECK(!alertable && timeout == NULL && !event->Signaled, "pending indefinite wait");
    CHECK_EQ(stack->CompletionRoutine(&lower, &request, stack->Context),
             STATUS_MORE_PROCESSING_REQUIRED, "pending completion leaves IRP to caller");
    CHECK(event->Signaled, "completion wakes the caller");
    return STATUS_SUCCESS;
}

NTSTATUS KeDelayExecutionThread(int mode, BOOLEAN alertable, PLARGE_INTEGER delay)
{
    (void)mode;
    (void)alertable;
    (void)delay;
    CHECK(0, "fixture has no unsatisfied wait or MAC polling");
    return STATUS_SUCCESS;
}

int main(void)
{
    XHCI_CM_NET_INTERFACE iface;
    ULONG route;

    RdcuHostNoDialogs();
    CHECK_EQ(NetCmIfAcquire(&lower, &iface, &route), STATUS_NOT_SUPPORTED,
             "wrong version and size rejected");
    CHECK_EQ(route, 2, "IOCTL answered before table validation");
    CHECK_EQ(calls, 2, "one request per route");
    CHECK_EQ(releases, 2, "both IRPs freed");
    CHECK_EQ(waits, 1, "only pending query waits");
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK_EQ(traces, sizeof(expected) / sizeof(expected[0]), "all route traces emitted");
#endif

    failAlloc = TRUE;
#if defined(XHCI_FLAVOUR_QEMU)
    traces = 0;
#endif
    CHECK_EQ(NetCmIfAcquire(&lower, &iface, &route), STATUS_INSUFFICIENT_RESOURCES,
             "allocation failure preserved");
    CHECK_EQ(route, 0, "allocation failure selects no route");
    CHECK_EQ(calls, 2, "allocation failure never submits or tries the fallback");
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK_EQ(traces, 2, "allocation failure emits target and final status only");
#endif
    failAlloc = FALSE;
    removed = TRUE;
    calls = releases = 0;
#if defined(XHCI_FLAVOUR_QEMU)
    traces = 0;
#endif
    CHECK_EQ(NetCmIfAcquire(&lower, &iface, &route), STATUS_NO_SUCH_DEVICE,
             "definitive removal status is preserved");
    CHECK_EQ(route, 0, "removal selects no route");
    CHECK(!iface.Header.Context && !iface.Header.InterfaceDereference,
          "removal grants no caller reference");
    CHECK(calls == 1 && releases == 1, "removal frees the query and skips fallback");
#if defined(XHCI_FLAVOUR_QEMU)
    CHECK_EQ(traces, 5, "removal emits first route traces only");
#endif
    printf("test_cmif: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
