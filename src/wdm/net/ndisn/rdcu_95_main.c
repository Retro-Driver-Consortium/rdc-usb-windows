/* Windows 95 serialized NDIS miniport registration and lifetime.
 * Based on rdc-winwdm src/ndis/wkn95.c, commit 905ac1928.
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcu_95.h"
#include "rdcu_95_vmm.h"
#include "rdcu_nc_lookup_95.h"

typedef char Rdcu95WideKeywordSize[(sizeof(L"") == 2) ? 1 : -1];
#define NDIS_STRING_CONST(text) \
    { sizeof(L##text) - sizeof(L""), sizeof(L##text), (unsigned short *)L##text }

#define RDCU95_TIMER_UP_MS   2
#define RDCU95_TIMER_DOWN_MS 50
#define RDCU95_HALT_STEPS   2

/* PASSIVE, no lock. Keep the initialization independent of the C runtime. */
static void ZeroBytes(void *p, unsigned bytes)
{
    unsigned char *b = p;

    while (bytes-- != 0)
        *b++ = 0;
}

/* PASSIVE, no lock. On the PE interface configuration names are 16-bit. */
static RDCU_U32 ReadWaitSeconds(RDCU95_HANDLE wrapperContext)
{
    RDCU95_STRING keyword = NDIS_STRING_CONST("RdcUsbNetWaitSeconds");
    RDCU95_HANDLE config;
    RDCU95_PARAMETER *parameter = 0;
    RDCU95_STATUS status;
    RDCU_U32 seconds = 30;

    NdisOpenConfiguration(&status, &config, wrapperContext);
    if (status != RDCU_NC_OK)
        return seconds;

    NdisReadConfiguration(&status, &parameter, config, &keyword, RDCU95_PARAMETER_INTEGER);
    if (status == RDCU_NC_OK && parameter != 0 &&
        parameter->ParameterType == RDCU95_PARAMETER_INTEGER) {
        seconds = parameter->ParameterData.IntegerData;
        if (seconds > 3600)
            seconds = 3600;
    }
    NdisCloseConfiguration(config);
    return seconds;
}

/* PASSIVE, serialized by NDIS, no core lock. The publisher can be the
 * Initialize caller. Read its published address without waiting for Open. */
static int ReadStation(RDCU95_ADAPTER *a)
{
    XHCI_CM_NET_INFO info;
    unsigned i;

    info.Size = sizeof(info);
    if (!Rdcu95QueryStation(a->Lk, &info))
        return 0;
    for (i = 0; i < sizeof(a->Station); ++i)
        a->Station[i] = info.Mac[i];
    for (i = 0; i < sizeof(a->Station); ++i) {
        if (a->Station[i])
            return 1;
    }
    return 0;
}

/* DISPATCH, serialized by NDIS, no core lock. */
static int SameStation(RDCU95_ADAPTER *a)
{
    RDCU_NC_LINKINFO link;
    unsigned i;

    RdcuNcLinkInfo(a->Nc, &link);
    for (i = 0; i < sizeof(a->Station); ++i) {
        if (a->Station[i] != link.Mac[i])
            return 0;
    }
    return 1;
}

/* DISPATCH, serialized by NDIS, no core lock. The timer polls even without
 * a kick because lookup and link state can change without a callback. */
static void RDCU95_API MiniportTimer(void *system1, void *context, void *system2, void *system3)
{
    RDCU95_ADAPTER *a = context;
    unsigned long flags;
    RDCU_U32 status;
    unsigned notices;

    (void)system1;
    (void)system2;
    (void)system3;
    flags = Rdcu95Lock();
    if (a->Halted) {
        Rdcu95Unlock(flags);
        return;
    }
    a->InTimer = 1;
    a->Kicked = 0;
    Rdcu95Unlock(flags);

    if (a->Detaching || ((a->Attached || a->Attaching) && RdcuLkGone(a->Lk))) {
        a->Attached = 0;
        a->Attaching = 0;
        status = RdcuNcDetachStep(a->Nc);
        a->Detaching = (unsigned char)(status == RDCU_NC_PENDING);
        /* Drain completions produced by a detach step in the usual context. */
        RdcuNcRun(a->Nc);
    } else {
        if (!a->Attached && !a->MacMismatch) {
            status = RdcuNcAttachStep(a->Nc, a->Lk);
            a->Attaching = (unsigned char)(status == RDCU_NC_PENDING);
            a->Attached = (unsigned char)(status == RDCU_NC_OK);
            a->Detaching = (unsigned char)(!a->Attached && !a->Attaching);
            if (a->Attached && !SameStation(a)) {
                /* NDIS keeps the filter it built from the startup address. */
                a->MacMismatch = 1;
                a->Attached = 0;
                a->Detaching = (unsigned char)(RdcuNcDetachStep(a->Nc) == RDCU_NC_PENDING);
            }
        }
        if (a->Attached)
            RdcuNcRun(a->Nc);
    }
    Rdcu95FlushLog(a);
    notices = Rdcu95TakeLookupNotices(a->Lk);
    if (notices & RDCU95_FIND_WAIT_EXPIRED)
        NdisWriteErrorLogEntry(a->Handle, RDCU95_ERROR_DRIVER_FAILURE, 1UL,
                               (unsigned long)RDCU95_FIND_WAIT_EXPIRED);
    if (notices & RDCU95_OPEN_RETRY)
        NdisWriteErrorLogEntry(a->Handle, RDCU95_ERROR_DRIVER_FAILURE, 1UL,
                               (unsigned long)RDCU95_OPEN_RETRY);
    if (!a->Halted)
        NdisSetTimer(&a->Timer.Timer, a->Attached ? RDCU95_TIMER_UP_MS : RDCU95_TIMER_DOWN_MS);

    /* On the uniprocessor, Halt can observe the clear after we return
     * from DISPATCH. */
    flags = Rdcu95Lock();
    a->InTimer = 0;
    Rdcu95Unlock(flags);
}

/* PASSIVE, serialized by NDIS, no lock. NDIS builds its filter immediately
 * after success. Only the service Open is deferred to the timer. */
static RDCU95_STATUS RDCU95_API MiniportInitialize(RDCU95_STATUS *openError,
    unsigned *selected, int *media, unsigned count, RDCU95_HANDLE handle,
    RDCU95_HANDLE wrapperContext)
{
    RDCU95_ADAPTER *a;
    RDCU95_STATUS status;
    unsigned index;
    void *storage;

    *openError = RDCU_NC_OK;
    for (index = 0; index < count; ++index) {
        if (media[index] == RDCU95_MEDIUM_802_3)
            break;
    }
    if (index == count)
        return RDCU95_UNSUPPORTED_MEDIA;

    status = NdisAllocateMemory(&storage, sizeof(*a), 0, ~0UL, -1);
    if (status != RDCU_NC_OK)
        return status;

    a = storage;
    ZeroBytes(a, sizeof(*a));
    a->Handle = handle;
    Rdcu95InitHost(a);
    status = RdcuNcCreate(&a->Host, &a->Nc);
    if (status == RDCU_NC_OK) {
        status = RdcuLkOpen(0, ReadWaitSeconds(wrapperContext), &a->Lk);
        if (status == RDCU_NC_OK) {
            if (ReadStation(a)) {
                *selected = index;
                NdisMSetAttributes(handle, a, 0, RDCU95_INTERFACE_INTERNAL);
                NdisMInitializeTimer(&a->Timer, handle, MiniportTimer, a);
                NdisSetTimer(&a->Timer.Timer, RDCU95_TIMER_DOWN_MS);
                return RDCU_NC_OK;
            }
            RdcuLkClose(a->Lk);
            status = RDCU95_ADAPTER_NOT_FOUND;
        }
        RdcuNcDestroy(a->Nc);
    }
    NdisFreeMemory(a, sizeof(*a), 0);
    return status;
}

/* PASSIVE, no lock. The diagnostic must reach NDIS during the wait. */
static void LogCallbackWait(void *context)
{
    RDCU95_ADAPTER *a = context;

    NdisWriteErrorLogEntry(a->Handle, RDCU95_ERROR_DRIVER_FAILURE, 1UL,
                           (unsigned long)RDCU95_HALT_CALLBACK_BUSY);
}

/* PASSIVE, serialized by NDIS, no lock. The publisher may be the Halt
 * caller, so give Close a chance to finish without waiting for it. */
static void RDCU95_API MiniportHalt(void *context)
{
    RDCU95_ADAPTER *a = context;
    RDCU_U32 status = RDCU_NC_PENDING;
    RDCU95_BOOL cancelled;
    unsigned step;
    unsigned char timerActive;
    unsigned long flags;

    flags = Rdcu95Lock();
    if (a->Halted) {
        Rdcu95Unlock(flags);
        return;
    }
    a->Halted = 1;
    timerActive = a->InTimer;
    Rdcu95Unlock(flags);

    /* The NDIS closing flag can suppress an expiry that cancel missed.
     * Only a call admitted before Halt can still use the adapter. */
    NdisMCancelTimer(&a->Timer, &cancelled);
    while (a->InTimer)
        Rdcu95Wait();
    /* An active call may already have passed its rearm check. */
    if (timerActive)
        NdisMCancelTimer(&a->Timer, &cancelled);
    Rdcu95DrainCallbacks(a->Lk, LogCallbackWait, a);

    for (step = 0; step < RDCU95_HALT_STEPS && status != RDCU_NC_OK; ++step) {
        /* Retire committed tokens with NDIS indications suppressed. */
        RdcuNcRun(a->Nc);
        status = RdcuNcDetachStep(a->Nc);
    }
    if (status != RDCU_NC_OK) {
        (void)RdcuLkOrphan(a->Lk);
        a->Host.Log(a, "Halt orphan", RDCU_NC_PENDING);
        Rdcu95FlushLog(a);
    }

    RdcuNcDestroy(a->Nc);
    RdcuLkClose(a->Lk);
    NdisFreeMemory(a, sizeof(*a), 0);
}

/* <= DISPATCH, serialized by NDIS, no lock. Link loss is handled by polling. */
static RDCU95_BOOL RDCU95_API MiniportCheckForHang(void *context)
{
    (void)context;
    return 0;
}

/* PASSIVE, serialized by NDIS, no lock. Settings are read at initialize. */
static RDCU95_STATUS RDCU95_API MiniportReconfigure(RDCU95_STATUS *openError,
    void *context, RDCU95_HANDLE wrapperContext)
{
    (void)context;
    (void)wrapperContext;
    *openError = RDCU_NC_OK;
    return RDCU_NC_NOT_SUPPORTED;
}

/* <= DISPATCH, serialized by NDIS, no lock. The edge has no hardware or
 * filter state to restore. */
static RDCU95_STATUS RDCU95_API MiniportReset(RDCU95_BOOL *addressing, void *context)
{
    RDCU95_ADAPTER *a = context;

    *addressing = 0;
    return a->Halted ? RDCU_NC_FAILURE : RDCU_NC_OK;
}

/* PASSIVE, no lock. All interrupt handlers remain NULL. */
RDCU95_STATUS RDCU95_API DriverEntry(void *driver, void *registryPath)
{
    RDCU95_HANDLE wrapper;
    RDCU95_CHARACTERISTICS chars;
    RDCU95_STATUS status;

    NdisInitializeWrapper(&wrapper, driver, registryPath, 0);
    ZeroBytes(&chars, sizeof(chars));
    chars.MajorNdisVersion = 3;
    chars.MinorNdisVersion = 0;
    chars.CheckForHangHandler = MiniportCheckForHang;
    chars.HaltHandler = MiniportHalt;
    chars.InitializeHandler = MiniportInitialize;
    chars.QueryInformationHandler = Rdcu95Query;
    chars.ReconfigureHandler = MiniportReconfigure;
    chars.ResetHandler = MiniportReset;
    chars.SendHandler = Rdcu95Send;
    chars.SetInformationHandler = Rdcu95Set;
    chars.TransferDataHandler = Rdcu95Transfer;
    status = NdisMRegisterMiniport(wrapper, &chars, sizeof(chars));
    if (status != RDCU_NC_OK)
        NdisTerminateWrapper(wrapper, 0);
    return status;
}
