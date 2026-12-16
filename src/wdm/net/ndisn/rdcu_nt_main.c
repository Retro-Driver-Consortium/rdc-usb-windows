/*
 * Serialized NDIS 3.0 registration for NT 3.50, 3.51 and 4.0.
 * Adapted from rdc-winwdm src/ndis/wkn3mini.c and src/ndis/wkntrnt.c
 * (905ac1928).
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_nt.h"
#include "rdcu_nc_oid.h"
#ifndef RDCU_NT_EDGE_TEST
/* Declared in ntddk.h, outside ndis.h's WDM subset. */
DECLSPEC_IMPORT NTSTATUS NTAPI ObReferenceObjectByPointer(
    PVOID object, ACCESS_MASK access, POBJECT_TYPE type, KPROCESSOR_MODE mode);

typedef char RdcuNtCharsSize[(sizeof(NDIS_MINIPORT_CHARACTERISTICS) == 0x3c) ? 1 : -1];
#endif

static PDRIVER_OBJECT ntDriverObject;
static KEVENT ntImageGate;
static BOOLEAN ntImagePinned;

/* PASSIVE_LEVEL. Caller holds no driver lock. The lookup worker and raw
 * kick DPC can still be returning after their last storage access. NT 3.50
 * has no image-holding work item, so keep one reference until reboot. */
static NTSTATUS ntPinImage(void)
{
    NTSTATUS status = 0;

    (void)KeWaitForSingleObject(&ntImageGate, Executive, KernelMode, FALSE, NULL);
    if (!ntImagePinned) {
        status = ObReferenceObjectByPointer(ntDriverObject, 0, NULL, KernelMode);
        ntImagePinned = (BOOLEAN)NT_SUCCESS(status);
    }
    KeSetEvent(&ntImageGate, IO_NO_INCREMENT, FALSE);
    return status;
}

/* PASSIVE_LEVEL. Caller holds no driver lock. */
static ULONG ntReadWaitSeconds(NDIS_HANDLE config)
{
    NDIS_STRING name = NDIS_STRING_CONST("RdcUsbNetWaitSeconds");
    PNDIS_CONFIGURATION_PARAMETER parameter;
    NDIS_STATUS status;
    ULONG seconds = RDCU_NT_WAIT_DEFAULT;

    NdisReadConfiguration(&status, &parameter, config, &name,
                          NdisParameterInteger);
    if (status == NDIS_STATUS_SUCCESS && parameter != NULL &&
        (parameter->ParameterType == NdisParameterInteger ||
         parameter->ParameterType == NdisParameterHexInteger)) {
        seconds = parameter->ParameterData.IntegerData;
    }
    if (seconds == 0) {
        seconds = RDCU_NT_WAIT_DEFAULT;
    }
    return seconds > RDCU_NT_WAIT_MAX ? RDCU_NT_WAIT_MAX : seconds;
}

/* PASSIVE_LEVEL. Caller holds no driver lock. */
static ULONG ntWaitSeconds(NDIS_HANDLE wrapperContext)
{
    NDIS_HANDLE config;
    NDIS_STATUS status;
    ULONG seconds = RDCU_NT_WAIT_DEFAULT;

    NdisOpenConfiguration(&status, &config, wrapperContext);
    if (status == NDIS_STATUS_SUCCESS) {
        seconds = ntReadWaitSeconds(config);
        NdisCloseConfiguration(config);
    }
    return seconds;
}

#if defined(XHCI_FLAVOUR_QEMU)
#ifndef RDCU_NT_EDGE_TEST
/* The DDK declares this in ntddk.h, outside the WDM subset used by ndis.h. */
DECLSPEC_IMPORT NTSTATUS NTAPI RtlCreateRegistryKey(ULONG relativeTo, PWSTR path);
#endif

#define NT_DIAG_KEY L"\\Registry\\Machine\\System\\CurrentControlSet\\Services\\rdcunet\\Parameters"
static KEVENT initRecordGate;
static ULONG driverEntryCount, initCount;

/* PASSIVE_LEVEL. No spin lock held. Caller may hold initRecordGate. */
static void ntWriteServiceDword(const WCHAR *name, ULONG value)
{
    NTSTATUS status;

    status = RtlWriteRegistryValue(RTL_REGISTRY_ABSOLUTE, NT_DIAG_KEY,
                                   name, REG_DWORD, &value, sizeof(value));
    if (!NT_SUCCESS(status) &&
        NT_SUCCESS(RtlCreateRegistryKey(RTL_REGISTRY_ABSOLUTE, NT_DIAG_KEY))) {
        (void)RtlWriteRegistryValue(RTL_REGISTRY_ABSOLUTE, NT_DIAG_KEY,
                                    name, REG_DWORD, &value, sizeof(value));
    }
}

/* PASSIVE_LEVEL. No lock held on entry. Serialize the count and its write
 * so concurrent Initialize calls cannot publish the count out of order. */
static ULONG ntEnterInit(void)
{
    ULONG count;

    (void)KeWaitForSingleObject(&initRecordGate, Executive, KernelMode,
                                FALSE, NULL);
    count = ++initCount;
    ntWriteServiceDword(L"RdcUsbQemuInitEnterCount", count);
    (void)KeSetEvent(&initRecordGate, IO_NO_INCREMENT, FALSE);
    return count;
}

/* PASSIVE_LEVEL. Caller holds no driver lock. */
static NDIS_STATUS ntRecordInit(NDIS_STATUS result, ULONG exit, ULONG seconds,
                                ULONG count, const RDCU_NC_ATTACH_TRACE *trace,
                                ULONG open)
{
    ULONG end = RdcuNtNowMs(NULL);

    if (seconds == 0) {
        seconds = RDCU_NT_WAIT_DEFAULT;
    }

    /* Publish one service record at a time. Keep diagnostics out of the
     * NDIS configuration path (see design record 0267). */
    (void)KeWaitForSingleObject(&initRecordGate, Executive, KernelMode,
                                FALSE, NULL);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitStatus", (ULONG)result);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitExit", exit);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitStartMs", trace->StartMs);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitEndMs", end);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitWaitSec", seconds);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitTableMs", trace->TableMs);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitMacMs", trace->MacMs);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitOpen", open);
    ntWriteServiceDword(L"RdcUsbQemuSvcLastInitCount", count);
    (void)KeSetEvent(&initRecordGate, IO_NO_INCREMENT, FALSE);
    return result;
}

#define NT_INIT_RESULT(status, exit, seconds, open) \
    ntRecordInit((status), (exit), (seconds), call, &trace, (open))
#else
#define NT_INIT_RESULT(status, exit, seconds, open) (status)
#endif

/* PASSIVE_LEVEL. Caller holds no driver lock. */
static VOID ntFreeAdapter(RDCU_NT *adapter)
{
    NdisFreeSpinLock(&adapter->CoreLock);
    RdcuNtFree(NULL, adapter, sizeof(*adapter));
}

/* PASSIVE_LEVEL or bugcheck shutdown context. Caller holds no driver lock.
 * Close runs at PASSIVE in Halt, after stopping the edge timers. */
static VOID ntShutdown(PVOID context)
{
    (void)context;
}

/* DISPATCH_LEVEL, serialized by NDIS. Caller holds no driver lock.
 * Transfer the arm's claim to the running callback under CoreLock. A
 * failed cancellation still leaves a claim even before callback entry. */
static BOOLEAN ntEnterTimer(RDCU_NT *adapter, BOOLEAN *pending)
{
    BOOLEAN closing;

    NdisAcquireSpinLock(&adapter->CoreLock);
    ++adapter->ActiveTimers;
    *pending = FALSE;
    closing = adapter->Closing;
    NdisReleaseSpinLock(&adapter->CoreLock);
    return !closing;
}

/* DISPATCH_LEVEL. Caller holds no driver lock. Last adapter access. */
static VOID ntLeaveTimer(RDCU_NT *adapter)
{
    NdisAcquireSpinLock(&adapter->CoreLock);
    --adapter->ActiveTimers;
    NdisReleaseSpinLock(&adapter->CoreLock);
}

/* DISPATCH_LEVEL, serialized by NDIS. Caller holds no driver lock. */
static VOID ntDataTimer(PVOID system1, PVOID context, PVOID system2, PVOID system3)
{
    RDCU_NT *adapter = context;

    (void)system1;
    (void)system2;
    (void)system3;
    if (ntEnterTimer(adapter, &adapter->DataPending)) {
        RdcuNcRun(adapter->Core);
    }
    ntLeaveTimer(adapter);
}

/* Any IRQL. Takes no lock. */
static BOOLEAN ntSameStation(const RDCU_NT *adapter, const RDCU_U8 *mac)
{
    UINT i;

    for (i = 0; i < sizeof(adapter->Station); ++i) {
        if (adapter->Station[i] != mac[i]) {
            return FALSE;
        }
    }
    return TRUE;
}

/* DISPATCH_LEVEL, serialized by NDIS. Caller holds no driver lock. */
static VOID ntPollTimer(PVOID system1, PVOID context, PVOID system2, PVOID system3)
{
    RDCU_NT *adapter = context;
    RDCU_NC_LINKINFO link;
    RDCU_U32 result;

    (void)system1;
    (void)system2;
    (void)system3;
    if (!ntEnterTimer(adapter, &adapter->PollPending)) {
        ntLeaveTimer(adapter);
        return;
    }

    if (RdcuLkGone(adapter->Lookup)) {
        adapter->Detaching = TRUE;
    }
    if (adapter->Detaching) {
        if (RdcuNcDetachStep(adapter->Core) == RDCU_NC_OK) {
            adapter->Detaching = FALSE;
            RdcuNtLookupDetached(adapter->Lookup);
        } else {
            RdcuNcRun(adapter->Core);
        }
    } else if (!RdcuNcIsAttached(adapter->Core) && !adapter->MacMismatch) {
        /* AttachStep uses RdcuLkReady to pin the current table snapshot. */
        result = RdcuNcAttachStep(adapter->Core, adapter->Lookup);
        if (result == RDCU_NC_FAILURE) {
            adapter->Detaching = TRUE;
        } else if (result == RDCU_NC_OK) {
            RdcuNcLinkInfo(adapter->Core, &link);
            if (!ntSameStation(adapter, link.Mac)) {
                /* NDIS holds the first address and cannot change it. */
                adapter->MacMismatch = TRUE;
                adapter->Detaching = TRUE;
                DbgPrint("rdcunet: station address changed; adapter stays down\n");
                /* Detach in this tick: the core is open and could carry
                 * traffic until the next one. */
                if (RdcuNcDetachStep(adapter->Core) == RDCU_NC_OK) {
                    adapter->Detaching = FALSE;
                    RdcuNtLookupDetached(adapter->Lookup);
                } else {
                    RdcuNcRun(adapter->Core);
                }
            }
        }
    }

    NdisAcquireSpinLock(&adapter->CoreLock);
    if (!adapter->Closing) {
        adapter->PollPending = TRUE;
        NdisMSetTimer(&adapter->PollTimer, RDCU_NT_POLL_MS);
    }
    --adapter->ActiveTimers;
    NdisReleaseSpinLock(&adapter->CoreLock);
}

/* PASSIVE_LEVEL. No driver lock held. */
static void ntWait(ULONG ms)
{
    LARGE_INTEGER delay;

    delay.QuadPart = -(LONG)(ms * 10000UL);
    (void)KeDelayExecutionThread(KernelMode, FALSE, &delay);
}

/* PASSIVE_LEVEL. No driver lock held at entry or across waits/core calls.
 * Join both timers and KickDpc before taking over the serialized core.
 * Poll at PASSIVE in 10 ms steps. After the 60 s deadline, keep waiting:
 * returning would let NDIS unload code that can still receive callbacks.
 * shutdownRegistered tells whether Initialize registered the handler. */
static VOID ntRundown(RDCU_NT *adapter, BOOLEAN shutdownRegistered)
{
    RDCU_U32 start = RdcuNtNowMs(adapter);
    RDCU_U32 result = RDCU_NC_PENDING;
    BOOLEAN pollCancelled, dataCancelled, callbacksDone, timedOut = FALSE;
    KIRQL oldIrql;

    NdisAcquireSpinLock(&adapter->CoreLock);
    adapter->Closing = TRUE;
    adapter->LinkUp = 0;
    NdisReleaseSpinLock(&adapter->CoreLock);
    NdisMCancelTimer(&adapter->PollTimer, &pollCancelled);
    NdisMCancelTimer(&adapter->DataTimer, &dataCancelled);
    NdisAcquireSpinLock(&adapter->CoreLock);
    if (pollCancelled) {
        adapter->PollPending = FALSE;
    }
    if (dataCancelled) {
        adapter->DataPending = FALSE;
    }
    NdisReleaseSpinLock(&adapter->CoreLock);
    if (shutdownRegistered) {
        NdisMDeregisterAdapterShutdownHandler(adapter->Adapter);
    }

    for (;;) {
        NdisAcquireSpinLock(&adapter->CoreLock);
        callbacksDone = !adapter->PollPending && !adapter->DataPending &&
                        !adapter->ActiveTimers && !adapter->KickQueued;
        NdisReleaseSpinLock(&adapter->CoreLock);
        if (callbacksDone) {
            result = RdcuNcDetachStep(adapter->Core);
            if (result == RDCU_NC_PENDING) {
                /* The caller owns the serialized edge and drains send
                 * completions after both timers have stopped. */
                KeRaiseIrql(DISPATCH_LEVEL, &oldIrql);
                RdcuNcRun(adapter->Core);
                KeLowerIrql(oldIrql);
            }
        }
        if (result == RDCU_NC_OK) {
            RdcuNtLookupJoin(adapter->Lookup);
            RdcuNcDestroy(adapter->Core);
            ntFreeAdapter(adapter);
            return;
        }
        ntWait(10);
        if (!timedOut && RdcuNtNowMs(adapter) - start >= RDCU_NT_HALT_MS) {
            timedOut = TRUE;
            DbgPrint("rdcunet: adapter rundown timed out\n");
        }
    }
}

/* PASSIVE_LEVEL. No driver lock held at entry or across waits/core calls.
 * Attach in Initialize, before NDIS asks for the station address: wait in
 * 10 ms steps until RdcuNcAttachStep reports OK, or waitMs expires. A core
 * FAILURE (the 5 s MAC timeout) is detached and attached again within the
 * same bound. The poll timer is not armed yet, so this is the only owner. */
static BOOLEAN ntAttachWait(RDCU_NT *adapter, RDCU_U32 waitMs
#if defined(XHCI_FLAVOUR_QEMU)
                            , RDCU_NC_ATTACH_TRACE *trace
#endif
                            )
{
    RDCU_U32 start = RdcuNtNowMs(adapter);
    RDCU_U32 result;
    BOOLEAN detaching = FALSE;
    KIRQL oldIrql;

    for (;;) {
        if (!detaching) {
#if defined(XHCI_FLAVOUR_QEMU)
            result = RdcuNcAttachStepTrace(adapter->Core, adapter->Lookup, trace);
#else
            result = RdcuNcAttachStep(adapter->Core, adapter->Lookup);
#endif
            if (result == RDCU_NC_OK) {
                return TRUE;
            }
            detaching = (BOOLEAN)(result != RDCU_NC_PENDING);
        }
        if (detaching) {
            if (RdcuNcDetachStep(adapter->Core) == RDCU_NC_OK) {
                RdcuNtLookupDetached(adapter->Lookup);
                detaching = FALSE;
            } else {
                /* An Open that was revoked can leave link work to drain.
                 * Initialize owns the core until the timers are admitted. */
                KeRaiseIrql(DISPATCH_LEVEL, &oldIrql);
                RdcuNcRun(adapter->Core);
                KeLowerIrql(oldIrql);
            }
        }
        if (RdcuNtNowMs(adapter) - start >= waitMs) {
            return FALSE;
        }
        ntWait(10);
    }
}

/* PASSIVE_LEVEL. Caller holds no driver lock. NDIS reads the station
 * address right after this returns and builds its Ethernet filter from it,
 * and an NDIS 3.0 miniport cannot change that address later, so Initialize
 * waits until the core has attached and read the MAC, bounded by
 * RdcUsbNetWaitSeconds (default and 0: 10 s; at most 60 s whatever the
 * setting). The wait runs at PASSIVE_LEVEL in the
 * thread that starts the adapter, not at raised IRQL; the lookup's own work
 * item runs in a system worker thread and needs nothing from this one.
 * Without the interface the adapter does not start. */
static NDIS_STATUS ntInitialize(PNDIS_STATUS openError, PUINT selected,
                               PNDIS_MEDIUM media, UINT count,
                               NDIS_HANDLE handle, NDIS_HANDLE configuration)
{
    RDCU_NT *adapter;
    RDCU_NC_HOST host;
    RDCU_NC_LINKINFO link;
    RDCU_U32 result;
    ULONG seconds;
    UINT i;
    BOOLEAN attached;
#if defined(XHCI_FLAVOUR_QEMU)
    RDCU_NC_ATTACH_TRACE trace;
    ULONG call, open;

    NdisZeroMemory(&trace, sizeof(trace));
    trace.StartMs = RdcuNtNowMs(NULL);
    call = ntEnterInit();
#endif

    *openError = NDIS_STATUS_SUCCESS;
    for (i = 0; i < count; ++i) {
        if (media[i] == NdisMedium802_3) {
            break;
        }
    }
    if (i == count) {
        return NT_INIT_RESULT(NDIS_STATUS_UNSUPPORTED_MEDIA, 1, 0, 0);
    }

    adapter = RdcuNtAlloc(NULL, sizeof(*adapter));
    if (adapter == NULL) {
        return NT_INIT_RESULT(NDIS_STATUS_RESOURCES, 2, 0, 0);
    }
    NdisZeroMemory(adapter, sizeof(*adapter));
    adapter->Adapter = handle;
    NdisAllocateSpinLock(&adapter->CoreLock);
    RdcuNtInitHost(adapter, &host);
    seconds = ntWaitSeconds(configuration);
    result = RdcuNcCreate(&host, &adapter->Core);
    if (result == RDCU_NC_OK) {
        /* The background search is unlimited; the setting bounds only the
         * wait below. Use the critical queue for the lookup's lifetime:
         * Initialize or Halt can wait while running on a delayed worker. */
        NTSTATUS pinStatus = ntPinImage();

        result = NT_SUCCESS(pinStatus) ? RdcuNtLookupOpen(0, 0, TRUE, &adapter->Lookup)
                                       : (RDCU_U32)pinStatus;
        if (result != RDCU_NC_OK) {
            RdcuNcDestroy(adapter->Core);
        }
    }
    if (result != RDCU_NC_OK) {
        ntFreeAdapter(adapter);
        return NT_INIT_RESULT((NDIS_STATUS)result, 3, seconds, 0);
    }

    NdisMSetAttributes(handle, adapter, FALSE, NdisInterfaceInternal);
    KeInitializeDpc(&adapter->KickDpc, RdcuNtKickDpc, adapter);
    NdisMInitializeTimer(&adapter->DataTimer, handle, ntDataTimer, adapter);
    NdisMInitializeTimer(&adapter->PollTimer, handle, ntPollTimer, adapter);
#if defined(XHCI_FLAVOUR_QEMU)
    attached = ntAttachWait(adapter, seconds * 1000UL, &trace);
    open = (ULONG)RdcuNtLookupLastOpen(adapter->Lookup);
#else
    attached = ntAttachWait(adapter, seconds * 1000UL);
#endif
    if (!attached) {
        DbgPrint("rdcunet: attach timed out in Initialize\n");
        ntRundown(adapter, FALSE);
        return NT_INIT_RESULT(NDIS_STATUS_ADAPTER_NOT_FOUND, 4, seconds, open);
    }
    RdcuNcLinkInfo(adapter->Core, &link);
    NdisMoveMemory(adapter->Station, link.Mac, sizeof(adapter->Station));
    NdisMRegisterAdapterShutdownHandler(handle, adapter, ntShutdown);
    /* From here the poll timer only re-attaches after a revocation, and
     * only for the same station address (see ntPollTimer). */
    NdisAcquireSpinLock(&adapter->CoreLock);
    adapter->Started = TRUE;
    if (adapter->KickDeferred) {
        adapter->KickDeferred = FALSE;
        RdcuNtArmData(adapter);
    }
    adapter->PollPending = TRUE;
    NdisMSetTimer(&adapter->PollTimer, RDCU_NT_POLL_MS);
    NdisReleaseSpinLock(&adapter->CoreLock);
    *selected = i;
    return NT_INIT_RESULT(NDIS_STATUS_SUCCESS, 5, seconds, open);
}

/* PASSIVE_LEVEL. No driver lock held. See ntRundown. */
static VOID ntHalt(NDIS_HANDLE context)
{
    ntRundown(context, TRUE);
}

/* <= DISPATCH_LEVEL. Caller holds no driver lock. */
static NDIS_STATUS ntQuery(NDIS_HANDLE context, NDIS_OID oid, PVOID buffer,
                           ULONG length, PULONG written, PULONG needed)
{
    RDCU_NT *adapter = context;

    /* NDIS built its filter from the address it was given at Initialize. */
    if (oid == NC_OID_802_3_PERMANENT_ADDRESS ||
        oid == NC_OID_802_3_CURRENT_ADDRESS) {
        *needed = 0;
        if (length < sizeof(adapter->Station)) {
            *written = 0;
            *needed = sizeof(adapter->Station);
            return (NDIS_STATUS)RDCU_NC_BUF_TOO_SHORT;
        }
        NdisMoveMemory(buffer, adapter->Station, sizeof(adapter->Station));
        *written = sizeof(adapter->Station);
        return NDIS_STATUS_SUCCESS;
    }
    if (oid == NC_OID_GEN_VENDOR_ID) {
        /* The vendor id is the address's first three bytes, as the core says. */
        *needed = 0;
        if (length < sizeof(ULONG)) {
            *written = 0;
            *needed = sizeof(ULONG);
            return (NDIS_STATUS)RDCU_NC_BUF_TOO_SHORT;
        }
        *(ULONG *)buffer = ((ULONG)adapter->Station[0] << 16) |
                           ((ULONG)adapter->Station[1] << 8) | adapter->Station[2];
        *written = sizeof(ULONG);
        return NDIS_STATUS_SUCCESS;
    }
    return (NDIS_STATUS)RdcuNcQuery(adapter->Core, oid, buffer, length,
                                   written, needed);
}

/* <= DISPATCH_LEVEL. Caller holds no driver lock. */
static NDIS_STATUS ntSet(NDIS_HANDLE context, NDIS_OID oid, PVOID buffer,
                         ULONG length, PULONG read, PULONG needed)
{
    RDCU_NT *adapter = context;

    return (NDIS_STATUS)RdcuNcSet(adapter->Core, oid, buffer, length,
                                 read, needed);
}

/* DISPATCH_LEVEL. Caller holds no driver lock. */
static NDIS_STATUS ntReset(PBOOLEAN addressing, NDIS_HANDLE context)
{
    (void)context;
    *addressing = FALSE;
    return NDIS_STATUS_SUCCESS;
}

/* DISPATCH_LEVEL. Caller holds no driver lock. */
static BOOLEAN ntCheckForHang(NDIS_HANDLE context)
{
    (void)context;
    return FALSE;
}

/* PASSIVE_LEVEL. Caller holds no driver lock. */
static NDIS_STATUS ntReconfigure(PNDIS_STATUS openError, NDIS_HANDLE context,
                                NDIS_HANDLE configuration)
{
    (void)context;
    (void)configuration;
    *openError = NDIS_STATUS_SUCCESS;
    return NDIS_STATUS_NOT_SUPPORTED;
}

/* PASSIVE_LEVEL. Caller holds no driver lock. */
NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING path)
{
    NDIS_HANDLE wrapper;
    NDIS_MINIPORT_CHARACTERISTICS chars;
    NDIS_STATUS status;

    ntDriverObject = driver;
    KeInitializeEvent(&ntImageGate, SynchronizationEvent, TRUE);
#if defined(XHCI_FLAVOUR_QEMU)
    KeInitializeEvent(&initRecordGate, SynchronizationEvent, TRUE);
    ntWriteServiceDword(L"RdcUsbQemuDrvEntryCount", ++driverEntryCount);
#endif
    NdisInitializeWrapper(&wrapper, driver, path, NULL);
#if defined(XHCI_FLAVOUR_QEMU)
    ntWriteServiceDword(L"RdcUsbQemuDrvWrapperNull", wrapper == NULL ? 1UL : 0UL);
#endif
    if (wrapper == NULL) {
        return (NTSTATUS)NDIS_STATUS_FAILURE;
    }
    NdisZeroMemory(&chars, sizeof(chars));
    chars.MajorNdisVersion = 3;
    chars.MinorNdisVersion = 0;
    /* There is no interrupt object for NDIS to synchronize against. */
    chars.CheckForHangHandler = ntCheckForHang;
    chars.InitializeHandler = ntInitialize;
    chars.HaltHandler = ntHalt;
    chars.QueryInformationHandler = ntQuery;
    chars.SetInformationHandler = ntSet;
    chars.ReconfigureHandler = ntReconfigure;
    chars.ResetHandler = ntReset;
    chars.SendHandler = RdcuNtSend;
    chars.TransferDataHandler = RdcuNtTransfer;
    status = NdisMRegisterMiniport(wrapper, &chars, sizeof(chars));
#if defined(XHCI_FLAVOUR_QEMU)
    ntWriteServiceDword(L"RdcUsbQemuDrvRegStatus", (ULONG)status);
#endif
    if (status != NDIS_STATUS_SUCCESS) {
        NdisTerminateWrapper(wrapper, NULL);
    }
    return (NTSTATUS)status;
}
