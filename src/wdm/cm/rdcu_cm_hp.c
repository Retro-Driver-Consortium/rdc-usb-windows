/*
 * rdcu_cm_hp.c - the hot plug host of a domain's tunnel ports on NT 3.1 to
 * 4.0 under rdc-winwdm's WDMHOST.SYS (design record 0066, sections 5.2 to
 * 5.6): rdc-usb-core's RDCU_PCIHP handle (rdcutbt.h; its rdcupcihp.c and
 * tbt_pcihp.c, built into this image) over the members the domain holds
 * that are eligible, the nine contract services it calls, its work on the
 * domain's thread, and each function it places and a driver here starts
 * handed to the host by the publish request (rdcu_cm_whpub.h), withdrawn
 * when told gone. The decisions are rdcu_cm_hpp.c's.
 *
 * Only on NT below 5 (CmOldNt, section 5.1); every entry does nothing
 * elsewhere. The amd64 build has no system below 5: its services are
 * stand-ins answering that the host has no route, so it imports nothing
 * new.
 *
 * Every RdcuPciHp entry but RdcuPciHpKick runs on the domain's thread,
 * under cmHpGate (one handle's call at a time image-wide, since the
 * contract's log and clock services take no host argument and the log
 * line goes to the domain whose call is running). The kick is made under
 * cmHpLock, which guards the handle's life against the teardown.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_cm.h"
#include "rdcu_cm_hpp.h"
#include "rdcu_cm_whpub.h"
#include "rdcuhost.h"
#include "rdcutbt.h"

/* The contract's host, one per handle: the domain it serves. */
struct RdcuHost {
    PCM_NHI Nhi;
};

#define CM_HP_PORTS     16UL    /* RDCU_PCIHP_PORTS_MAX */
#define CM_HP_INFO_MAX  CM_HP_PUB_MAX

/* What a told function is published with, by its table location. */
typedef struct _CM_HP_INFO {
    ULONG Location;
    ULONG Port;             /* the watched port's location */
    ULONG Id;               /* configuration dword 00h told */
    ULONG Used;
    ULONG WithdrawOwed;     /* a withdrawal not yet accepted by the host */
} CM_HP_INFO;

typedef struct _CM_HP_ROUTE {
    PDEVICE_OBJECT Pdo;
    ULONG Grant;
} CM_HP_ROUTE;

typedef struct _CM_HP {
    struct RdcuHost Host;
    struct _CM_HP *NextKept;    /* the kept handles' list, under cmHpLock */
    RDCU_PCIHP *Hp;
    ULONG Live;             /* kicks allowed; under cmHpLock */
    ULONG Ending;           /* a teardown begun, outside a PnP request */
    ULONG Kept;             /* a teardown could not end: never destroyed */
    ULONG Count;
    ULONG Port[CM_HP_PORTS];
    ULONG Member[CM_HP_PORTS];
    CM_HP_ROUTE Route[CM_HP_PORTS];
    ULONG FinalWork;          /* no new configuration work after withdrawal */
    ULONG Granted;          /* bit per member index */
    ULONG Skip;             /* members a creation refused */
    ULONG Due;              /* work owed at once (RdcuSvcWakeWork) */
    ULONG NotBefore;        /* the handle's next deadline, CmLogClockMs */
    ULONG Tried;            /* a creation was attempted this start */
    CM_HP_TABLE Table;
    CM_HP_INFO Info[CM_HP_INFO_MAX];
    RDCU_SETTING Settings[RDCU_PCIHP_SET_COUNT];
} CM_HP, *PCM_HP;

static KSPIN_LOCK cmHpLock;
static KSPIN_LOCK cmHpAtomLock;
static KEVENT cmHpGate;
static PCM_NHI cmHpLogNhi;

/* The handles kept undestroyed (section 5.2), for the boot: no later
 * grant takes one of their ports, and none is invalidated, since what a
 * kept handle published may still be held by the host. A list through the
 * blocks themselves, so that no port is ever left out. Under cmHpLock. */
static struct _CM_HP *cmHpKeptList;

/* A local failure of a request, told apart from the host's answers. */
#define CM_HP_S_LOCAL       STATUS_DEVICE_NOT_CONNECTED

/* The ending state's queries are made no faster than this, but on a
 * wake of the domain's thread. */
#define CM_HP_ENDING_MS     100UL

#define CM_HP_NONE      0xFFFFFFFFUL

/* IRQL: PASSIVE_LEVEL (DriverEntry); no lock held. */
VOID CmHpInit(VOID)
{
    KeInitializeSpinLock(&cmHpLock);
    KeInitializeSpinLock(&cmHpAtomLock);
    KeInitializeEvent(&cmHpGate, SynchronizationEvent, TRUE);
    cmHpLogNhi = NULL;
}

#if defined(_X86_)
static NTSTATUS cmHpPdoRequest(PDEVICE_OBJECT pdo, ULONG ioctl,
                               PVOID request, ULONG length);

#include "rdcu_cm_hpsvc.h"
#endif

/* ---------------------------------------------------------------- services */

#if defined(_X86_)

/* IRQL: <= DISPATCH_LEVEL for nonpaged pool; no lock held by this file. */
void *RdcuSvcMemAlloc(RDCU_SIZE size)
{
    return CmAlloc((ULONG)size);
}

/* IRQL: <= DISPATCH_LEVEL; no lock held by this file. */
void RdcuSvcMemFree(void *p)
{
    if (p != NULL) {
        CmFree(p);
    }
}

/* The line goes to the domain whose call holds cmHpGate. IRQL: PASSIVE_LEVEL
 * (the domain's thread, inside an RdcuPciHp call); cmHpGate held by the
 * caller of that call, LogLock taken inside CmLogNote. */
RDCU_BOOL RdcuSvcLogLine(const char *text)
{
    if (cmHpLogNhi == NULL || text == NULL) {
        return RDCU_FALSE;
    }
    CmLogNote(cmHpLogNhi, text, 0);
    return RDCU_TRUE;
}

/* IRQL: <= DISPATCH_LEVEL (CmLogClockMs takes its spin lock); no lock held
 * by this file. */
RDCU_U32 RdcuSvcClockMs(void)
{
    return (RDCU_U32)CmLogClockMs();
}

/* IRQL: <= DISPATCH_LEVEL (KeSetEvent); no lock held by this file, may be
 * called under cmHpLock from CmHpKick. */
void RdcuSvcWakeWork(RDCU_HOST *host)
{
    PCM_HP h;

    if (host == NULL || host->Nhi == NULL) {
        return;
    }
    h = (PCM_HP)host;
    h->Due = 1;
    (VOID)KeSetEvent(&host->Nhi->WorkEvent, IO_NO_INCREMENT, FALSE);
}

/* No interlocked exchange is imported by this image: a spin lock of its
 * own, innermost. IRQL: <= DISPATCH_LEVEL; cmHpAtomLock taken inside,
 * cmHpLock possibly held by the caller. */
RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *p, RDCU_U32 value)
{
    KIRQL irql;
    RDCU_U32 old;

    KeAcquireSpinLock(&cmHpAtomLock, &irql);
    old = *p;
    *p = value;
    KeReleaseSpinLock(&cmHpAtomLock, irql);
    return old;
}

#else /* amd64: no system below 5 */

/* IRQL: any; no lock. */
void *RdcuSvcMemAlloc(RDCU_SIZE size)
{
    UNREFERENCED_PARAMETER(size);
    return NULL;
}

/* IRQL: any; no lock. */
void RdcuSvcMemFree(void *p)
{
    UNREFERENCED_PARAMETER(p);
}

/* IRQL: any; no lock. */
RDCU_BOOL RdcuSvcLogLine(const char *text)
{
    UNREFERENCED_PARAMETER(text);
    return RDCU_FALSE;
}

/* IRQL: any; no lock. */
RDCU_U32 RdcuSvcClockMs(void)
{
    return 0;
}

/* IRQL: any; no lock. */
RDCU_U32 RdcuSvcWaitCancelled(RDCU_HOST *host)
{
    UNREFERENCED_PARAMETER(host);
    return RDCU_CANCEL_GONE;
}

/* IRQL: any; no lock. */
void RdcuSvcWakeWork(RDCU_HOST *host)
{
    UNREFERENCED_PARAMETER(host);
}

/* IRQL: any; no lock (never called on amd64, no handle is made). */
RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *p, RDCU_U32 value)
{
    RDCU_U32 old;

    old = *p;
    *p = value;
    return old;
}

/* IRQL: any; no lock. */
RDCU_STATUS RdcuSvcPciReadAt(RDCU_HOST *host, RDCU_U32 bus, RDCU_U32 device,
                             RDCU_U32 function, RDCU_U32 offset,
                             void *buffer, RDCU_U32 length, RDCU_U32 *moved)
{
    UNREFERENCED_PARAMETER(host);
    UNREFERENCED_PARAMETER(bus);
    UNREFERENCED_PARAMETER(device);
    UNREFERENCED_PARAMETER(function);
    UNREFERENCED_PARAMETER(offset);
    UNREFERENCED_PARAMETER(buffer);
    UNREFERENCED_PARAMETER(length);
    if (moved != NULL) {
        *moved = 0;
    }
    return RDCU_E_NOT_SUPPLIED;
}

/* IRQL: any; no lock. */
RDCU_STATUS RdcuSvcPciWriteAt(RDCU_HOST *host, RDCU_U32 bus, RDCU_U32 device,
                              RDCU_U32 function, RDCU_U32 offset,
                              const void *buffer, RDCU_U32 length,
                              RDCU_U32 *moved)
{
    UNREFERENCED_PARAMETER(host);
    UNREFERENCED_PARAMETER(bus);
    UNREFERENCED_PARAMETER(device);
    UNREFERENCED_PARAMETER(function);
    UNREFERENCED_PARAMETER(offset);
    UNREFERENCED_PARAMETER(buffer);
    UNREFERENCED_PARAMETER(length);
    if (moved != NULL) {
        *moved = 0;
    }
    return RDCU_E_NOT_SUPPLIED;
}

#endif

#if defined(_X86_)

/* ------------------------------------------------------------ the gate */

/* Every RdcuPciHp call but the kick inside it. IRQL: PASSIVE_LEVEL (a wait
 * on cmHpGate); no spin lock held. */
static VOID cmHpEnter(PCM_NHI nhi)
{
    (VOID)KeWaitForSingleObject(&cmHpGate, Executive, KernelMode, FALSE,
                                NULL);
    cmHpLogNhi = nhi;
}

/* IRQL: PASSIVE_LEVEL; cmHpGate released. */
static VOID cmHpLeave(VOID)
{
    cmHpLogNhi = NULL;
    (VOID)KeSetEvent(&cmHpGate, IO_NO_INCREMENT, FALSE);
}

/* ------------------------------------------------------------ the members */

/* A function's configuration dword at offset by HalGetBusData: TRUE when
 * read. IRQL: PASSIVE_LEVEL; no lock held. */
static BOOLEAN cmHpRead32(ULONG bdf, ULONG offset, PULONG value)
{
    RDCU_U32 v;
    RDCU_U32 moved;

    if (RdcuSvcPciReadAt(NULL, XHCI_TBT_BDF_BUS(bdf), XHCI_TBT_BDF_DEV(bdf),
                         XHCI_TBT_BDF_FN(bdf), offset, &v, 4, &moved) !=
        RDCU_OK) {
        return FALSE;
    }
    *value = (ULONG)v;
    return TRUE;
}

/* What section 5.2 reads of member i. IRQL: PASSIVE_LEVEL; no lock held. */
static BOOLEAN cmHpReadMember(PCM_NHI nhi, ULONG i, PULONG bdf,
                              CM_HP_PORT_READ *r)
{
    ULONG exclusive;
    ULONG active;
    ULONG v;
    ULONG cap;
    ULONG guard;

    if (!CmReenumHpMember(nhi, i, bdf, &exclusive, &active)) {
        return FALSE;
    }
    r->Exclusive = (unsigned int)exclusive;
    r->Published = (unsigned int)active;
    r->CapFound = 0;
    r->PcieFlags = 0;
    r->SlotCap = 0;
    r->MemWin = 0;
    if (!cmHpRead32(*bdf, 0x04, &v) || (v & 0x00100000UL) == 0 ||
        !cmHpRead32(*bdf, 0x34, &cap)) {
        return TRUE;
    }
    cap &= 0xFCUL;
    for (guard = 0; cap >= 0x40UL && guard < 48; guard++) {
        if (!cmHpRead32(*bdf, cap, &v)) {
            return TRUE;
        }
        if ((v & 0xFFUL) == 0x10UL) {
            r->CapFound = 1;
            r->PcieFlags = (unsigned short)(v >> 16);
            if (!cmHpRead32(*bdf, cap + 0x14UL, &v)) {
                r->CapFound = 0;
                return TRUE;
            }
            r->SlotCap = v;
            break;
        }
        cap = (v >> 8) & 0xFCUL;
    }
    if (cmHpRead32(*bdf, 0x20, &v)) {
        r->MemWin = v;
    }
    return TRUE;
}

/* The member index of a watched port, or CM_HP_NONE. IRQL: any; no lock. */
static ULONG cmHpMemberOf(PCM_HP h, ULONG port)
{
    ULONG k;

    for (k = 0; k < h->Count; k++) {
        if (h->Port[k] == port) {
            return h->Member[k];
        }
    }
    return CM_HP_NONE;
}

/* ------------------------------------------------------------ the requests */

/* IRQL: <= DISPATCH_LEVEL (the completion); no lock taken. */
static NTSTATUS NTAPI cmHpDone(PDEVICE_OBJECT device, PIRP irp,
                               PVOID context)
{
    UNREFERENCED_PARAMETER(device);
    UNREFERENCED_PARAMETER(irp);
    (VOID)KeSetEvent((PKEVENT)context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* IRQL: PASSIVE_LEVEL (wait for completion); no spin lock held. */
static NTSTATUS cmHpPdoRequest(PDEVICE_OBJECT pdo, ULONG ioctl,
                               PVOID request, ULONG length)
{
    PIRP irp;
    PIO_STACK_LOCATION next;
    KEVENT done;
    NTSTATUS status;

    irp = IoAllocateIrp(pdo->StackSize, FALSE);
    if (irp == NULL) return STATUS_INSUFFICIENT_RESOURCES;
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    irp->IoStatus.Information = 0;
    next = IoGetNextIrpStackLocation(irp);
    next->MajorFunction = IRP_MJ_INTERNAL_DEVICE_CONTROL;
    next->Parameters.DeviceIoControl.IoControlCode = ioctl;
    next->Parameters.DeviceIoControl.InputBufferLength = length;
    next->Parameters.DeviceIoControl.OutputBufferLength = 0;
    next->Parameters.DeviceIoControl.Type3InputBuffer = request;
    KeInitializeEvent(&done, NotificationEvent, FALSE);
    CM_SET_COMPLETION_ALWAYS(irp, cmHpDone, &done);
    status = IoCallDriver(pdo, irp);
    if (status == STATUS_PENDING) (VOID)CmWaitEvent(&done, 0);
    status = irp->IoStatus.Status;
    IoFreeIrp(irp);
    return status;
}

/* IRQL: PASSIVE_LEVEL (acquire); no spin lock held. */
static BOOLEAN cmHpAcquire(PCM_NHI nhi, PCM_HP h, ULONG k)
{
    PVOID filter;
    PDEVICE_OBJECT pdo;
    RDCU_WH_PCI_TUNNEL r;
    NTSTATUS status;

    if (!CmReenumHpTake(nhi, h->Member[k], &filter, &pdo)) return FALSE;
    CmZero(&r, sizeof(r));
    r.Size = sizeof(r);
    r.Version = RDCU_WH_TUNNEL_VERSION;
    r.Operation = RDCU_WH_TUNNEL_ACQUIRE;
    status = cmHpPdoRequest(pdo, RDCU_WH_IOCTL_TUNNEL, &r, sizeof(r));
    if (NT_SUCCESS(status) && r.Grant) {
        ObReferenceObject(pdo);
        h->Route[k].Pdo = pdo;
        h->Route[k].Grant = r.Grant;
    }
    CmReenumHpRelease(filter);
    return h->Route[k].Grant != 0;
}

/* IRQL: PASSIVE_LEVEL (release after the last core call); no spin lock held. */
static BOOLEAN cmHpReleaseRoutes(PCM_HP h)
{
    ULONG k;
    BOOLEAN all = TRUE;
    for (k = 0; k < h->Count; k++) {
        CM_HP_ROUTE *route = &h->Route[k];
        RDCU_WH_PCI_TUNNEL r;
        if (!route->Grant) continue;
        CmZero(&r, sizeof(r));
        r.Size = sizeof(r);
        r.Version = RDCU_WH_TUNNEL_VERSION;
        r.Operation = RDCU_WH_TUNNEL_RELEASE;
        r.Grant = route->Grant;
        if (NT_SUCCESS(cmHpPdoRequest(route->Pdo, RDCU_WH_IOCTL_TUNNEL, &r, sizeof(r)))) {
            ObDereferenceObject(route->Pdo);
            route->Pdo = NULL;
            route->Grant = 0;
        } else all = FALSE;
    }
    return all;
}

/* One W1 request to the host PDO below the watched port's filter; *state
 * the host's State. IRQL: PASSIVE_LEVEL (the wait for the completion; the
 * host makes no wait for its PnP work in the request); no lock held. */
static NTSTATUS cmHpSend(PCM_NHI nhi, PCM_HP h, ULONG ioctl, ULONG port,
                         ULONG location, ULONG id, PULONG state)
{
    BOOLEAN taken;
    RDCU_WH_PCI_PUB req;
    PVOID filter;
    PDEVICE_OBJECT pdo;
    NTSTATUS status;
    ULONG member, k;

    *state = RDCU_WH_ST_NONE;
    member = cmHpMemberOf(h, port);
    if (member == CM_HP_NONE) {
        return CM_HP_S_LOCAL;
    }
    /* New publications still require an exclusive claim. Withdrawal and
     * query use the original bridge PDO even after its filter withdrew. */
    for (k = 0; k < h->Count && h->Port[k] != port; k++) { }
    if (k == h->Count || !h->Route[k].Pdo) return CM_HP_S_LOCAL;
    pdo = h->Route[k].Pdo;
    taken = FALSE;
    if (ioctl == RDCU_WH_IOCTL_PUBLISH) {
        ULONG bdf, exclusive, active;
        PDEVICE_OBJECT claimed;
        if (!CmReenumHpMember(nhi, member, &bdf, &exclusive, &active) ||
            bdf != port || !exclusive || !active) return CM_HP_S_LOCAL;
        taken = CmReenumHpTake(nhi, member, &filter, &claimed);
        if (!taken) return CM_HP_S_LOCAL;
        if (claimed != pdo) {
            CmReenumHpRelease(filter);
            return CM_HP_S_LOCAL;
        }
    }
    CmZero(&req, sizeof(req));
    req.Size = sizeof(req);
    req.Version = RDCU_WH_PUB_VERSION;
    req.Bus = XHCI_TBT_BDF_BUS(location);
    req.Device = XHCI_TBT_BDF_DEV(location);
    req.Function = XHCI_TBT_BDF_FN(location);
    req.Identity = id;
    status = cmHpPdoRequest(pdo, ioctl, &req, sizeof(req));
    if (taken) CmReenumHpRelease(filter);
    *state = req.State;
    return status;
}

/* The query's answer, in the table's terms. IRQL: PASSIVE_LEVEL; no lock. */
static unsigned int cmHpQuery(PCM_NHI nhi, PCM_HP h, ULONG port,
                              ULONG location)
{
    NTSTATUS status;
    ULONG state;

    status = cmHpSend(nhi, h, RDCU_WH_IOCTL_QUERY, port, location, 0, &state);
    if (!NT_SUCCESS(status)) {
        /* Not answered (no request could be sent, the member's filter
         * gone, or the host refused): nothing proves the node gone, so
         * the location stays held. */
        return CM_HP_Q_HELD;
    }
    if (state == RDCU_WH_ST_GONE) {
        return CM_HP_Q_GONE;
    }
    if (state == RDCU_WH_ST_NONE) {
        return CM_HP_Q_NEVER;
    }
    return CM_HP_Q_HELD;
}

/* The table's slot of what is published at location, made or found.
 * IRQL: any; no lock (the domain's thread alone). */
static CM_HP_INFO *cmHpInfo(PCM_HP h, ULONG location, BOOLEAN make)
{
    ULONG k;

    for (k = 0; k < CM_HP_INFO_MAX; k++) {
        if (h->Info[k].Used && h->Info[k].Location == location) {
            return &h->Info[k];
        }
    }
    if (!make) {
        return NULL;
    }
    for (k = 0; k < CM_HP_INFO_MAX; k++) {
        if (!h->Info[k].Used) {
            h->Info[k].Used = 1;
            h->Info[k].Location = location;
            return &h->Info[k];
        }
    }
    return NULL;
}

/* Publish the function at location, told with generation, and record the
 * host's answer in the table. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID cmHpPublish(PCM_NHI nhi, PCM_HP h, ULONG location,
                        ULONG generation)
{
    CM_HP_INFO *info;
    NTSTATUS status;
    ULONG state;
    unsigned int answer;

    info = cmHpInfo(h, location, FALSE);
    if (info == NULL) {
        CmLogNote(nhi, "cm.hp.publish.lost", location);
        return;
    }
    status = cmHpSend(nhi, h, RDCU_WH_IOCTL_PUBLISH, info->Port, location,
                      info->Id, &state);
    if (NT_SUCCESS(status)) {
        answer = CM_HP_ANS_OK;
    } else if (status == STATUS_INVALID_DEVICE_REQUEST) {
        answer = CM_HP_ANS_NO_HOST;
    } else if (status == STATUS_DEVICE_BUSY &&
               cmHpQuery(nhi, h, info->Port, location) == CM_HP_Q_HELD) {
        answer = CM_HP_ANS_HELD;
    } else {
        answer = CM_HP_ANS_REFUSED;
    }
    CmLogNote(nhi, "cm.hp.publish", location);
    CmLogNote(nhi, "cm.hp.publish.status", (ULONG)status);
    if (CmHpPublishAnswer(&h->Table, location, generation, answer) ==
        CM_HP_ACT_FULL) {
        CmLogNote(nhi, "cm.hp.publish.full", location);
    }
}

/* Withdraw what is published at location; a withdrawal the host answers
 * at once as nothing there frees it, and a pending publication there is
 * then made where publish says so (not in a teardown). IRQL:
 * PASSIVE_LEVEL; no lock held. */
static VOID cmHpWithdraw(PCM_NHI nhi, PCM_HP h, ULONG location,
                         BOOLEAN publish)
{
    CM_HP_INFO *info;
    NTSTATUS status;
    ULONG state;
    unsigned long generation;

    info = cmHpInfo(h, location, FALSE);
    if (info == NULL) {
        return;
    }
    status = cmHpSend(nhi, h, RDCU_WH_IOCTL_WITHDRAW, info->Port, location,
                      0, &state);
    CmLogNote(nhi, "cm.hp.withdraw", location);
    CmLogNote(nhi, "cm.hp.withdraw.status", (ULONG)status);
    /* Accepted, or answered absent: no more to ask; else asked again at
     * the next queries' pass in place of the query. */
    info->WithdrawOwed = (ULONG)(!NT_SUCCESS(status) &&
                                 status != STATUS_NO_SUCH_DEVICE);
    /* The host's own answer that nothing it published is there; any
     * other answer, a local failure among them, leaves the location held
     * for the queries to read. */
    if (status == STATUS_NO_SUCH_DEVICE &&
        (state == RDCU_WH_ST_NONE || state == RDCU_WH_ST_GONE)) {
        if (CmHpQueryAnswer(&h->Table, location, CM_HP_Q_NEVER,
                            &generation) == CM_HP_ACT_PUBLISH && publish) {
            cmHpPublish(nhi, h, location, generation);
        }
    }
}

/* One pass of the held locations' queries; a pending publication made once
 * its earlier node is gone. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID cmHpQueries(PCM_NHI nhi, PCM_HP h)
{
    unsigned long cursor;
    unsigned long location;
    unsigned long generation;
    CM_HP_INFO *info;

    cursor = 0;
    while (CmHpNextQuery(&h->Table, &cursor, &location)) {
        info = cmHpInfo(h, location, FALSE);
        if (info == NULL) {
            /* No port to ask through: the record of its publication is
             * kept with the table's entry (cmHpTidy), so this is not
             * reached; held if it is. */
            continue;
        }
        if (info->WithdrawOwed) {
            cmHpWithdraw(nhi, h, location, TRUE);
            continue;
        }
        if (CmHpQueryAnswer(&h->Table, location,
                            cmHpQuery(nhi, h, info->Port, location),
                            &generation) == CM_HP_ACT_PUBLISH) {
            cmHpPublish(nhi, h, location, generation);
        }
    }
}

/* ------------------------------------------------------------ the events */

static VOID cmHpTidy(PCM_HP h);

/* Every event after a work call (section 5.5), each read under cmHpGate
 * and acted on outside it. IRQL: PASSIVE_LEVEL; no lock held. */
static VOID cmHpEvents(PCM_NHI nhi, PCM_HP h)
{
    RDCU_PCIHP_EVENT ev;
    CM_HP_INFO *info;
    unsigned int act;
    BOOLEAN fresh;

    for (;;) {
        cmHpEnter(nhi);
        if (!RdcuPciHpEvent(h->Hp, &ev)) {
            cmHpLeave();
            break;
        }
        cmHpLeave();
        switch (ev.Kind) {
        case RDCU_PCIHP_EV_PLACED:
            act = CmHpOnPlaced(&h->Table, ev.Location, ev.Generation,
                               ev.Start ? 1U : 0U);
            if (act == CM_HP_ACT_LOG) {
                CmLogNote(nhi, "cm.hp.placed.kept", ev.Location);
                CmLogNote(nhi, "cm.hp.placed.class", ev.Class);
                break;
            }
            /* Records whose entries an earlier event of this drain freed
             * are let go first. */
            cmHpTidy(h);
            info = cmHpInfo(h, ev.Location, FALSE);
            fresh = (BOOLEAN)(info == NULL);
            if (fresh) {
                info = cmHpInfo(h, ev.Location, TRUE);
            }
            if (info == NULL) {
                CmLogNote(nhi, "cm.hp.placed.full", ev.Location);
                break;
            }
            if (fresh) {
                info->WithdrawOwed = 0;
            } else if (info->WithdrawOwed) {
                /* The earlier node's withdrawal is still owed: kept, so
                 * that the queries' pass asks it again; the port is the
                 * same, the identity the new function's. */
                CmLogNote(nhi, "cm.hp.placed.owed", ev.Location);
            }
            info->Port = ev.Port;
            info->Id = ev.Id;
            if (act == CM_HP_ACT_PUBLISH) {
                cmHpPublish(nhi, h, ev.Location, ev.Generation);
            } else {
                CmLogNote(nhi, "cm.hp.placed.pending", ev.Location);
            }
            break;
        case RDCU_PCIHP_EV_GONE:
            act = CmHpOnGone(&h->Table, ev.Location, ev.Generation);
            if (act == CM_HP_ACT_WITHDRAW) {
                cmHpWithdraw(nhi, h, ev.Location, TRUE);
            } else {
                CmLogNote(nhi, "cm.hp.gone", ev.Location);
            }
            break;
        case RDCU_PCIHP_EV_STOP:
            /* No granted slot has a Power Controller (section 5.2): not
             * answered, so the handle leaves the slot powered. */
            CmLogNote(nhi, "cm.hp.stop.unanswered", ev.Location);
            break;
        case RDCU_PCIHP_EV_REFUSED:
            CmLogNote(nhi, "cm.hp.refused", ev.Port);
            CmLogNote(nhi, "cm.hp.refused.why", ev.Why);
            CmLogNote(nhi, "cm.hp.refused.outcomes",
                      (ev.Outcome << 16) | (ev.WinOutcome & 0xFFFFUL));
            break;
        default:
            CmLogNote(nhi, "cm.hp.event", ev.Kind);
            break;
        }
    }
}

/* TRUE when the table holds location in any state. IRQL: any; no lock. */
static BOOLEAN cmHpInTable(PCM_HP h, ULONG location)
{
    ULONG k;

    for (k = 0; k < CM_HP_PUB_MAX; k++) {
        if (h->Table.Entries[k].State != CM_HP_FREE &&
            h->Table.Entries[k].Location == location) {
            return TRUE;
        }
    }
    return FALSE;
}

/* The publication records no longer in the table let go. IRQL: any; no
 * lock (the domain's thread alone). */
static VOID cmHpTidy(PCM_HP h)
{
    ULONG k;

    for (k = 0; k < CM_HP_INFO_MAX; k++) {
        if (h->Info[k].Used && !cmHpInTable(h, h->Info[k].Location)) {
            h->Info[k].Used = 0;
        }
    }
}

/* ------------------------------------------------------------ the handle */

/* TRUE when location is a kept handle's port. IRQL: <= DISPATCH_LEVEL;
 * cmHpLock held by the caller. */
static BOOLEAN cmHpQuarantinedAt(ULONG location)
{
    struct _CM_HP *kept;
    ULONG k;

    for (kept = cmHpKeptList; kept != NULL; kept = kept->NextKept) {
        for (k = 0; k < kept->Count; k++) {
            if (kept->Port[k] == location) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* IRQL: <= DISPATCH_LEVEL; cmHpLock taken inside. */
static BOOLEAN cmHpIsQuarantined(ULONG location)
{
    KIRQL irql;
    BOOLEAN q;

    KeAcquireSpinLock(&cmHpLock, &irql);
    q = cmHpQuarantinedAt(location);
    KeReleaseSpinLock(&cmHpLock, irql);
    return q;
}

/* The grant over the domain's eligible members, and the handle made over
 * it; a port the creation refuses by index left out and the creation made
 * again, at most once per member (section 5.2). IRQL: PASSIVE_LEVEL; no
 * lock held. */
static VOID cmHpCreate(PCM_NHI nhi, PCM_HP h)
{
    CM_HP_PORT_READ reads[XHCI_TBT_MAX_TUNNELS];
    unsigned long locations[XHCI_TBT_MAX_TUNNELS];
    unsigned long ports[CM_HP_PORTS];
    unsigned long over;
    unsigned long count;
    RDCU_PCIHP_GRANT grant;
    RDCU_PCIHP_NEEDS needs;
    RDCU_PCIHP *hp;
    RDCU_U32 refused;
    RDCU_STATUS st;
    ULONG n;
    ULONG i;
    ULONG k;
    ULONG tries;
    ULONG bdf;
    ULONG eligible;
    KIRQL irql;

    n = 0;
    eligible = 0;
    for (i = 0; i < XHCI_TBT_MAX_TUNNELS; i++) {
        if (!cmHpReadMember(nhi, i, &bdf, &reads[n])) {
            break;
        }
        locations[n] = bdf;
        if (cmHpIsQuarantined(bdf)) {
            /* A kept handle's port (section 5.2): never granted again. */
            h->Skip |= 1UL << n;
        }
        if (CmHpEligible(&reads[n]) == CM_HP_ELIG_OK) {
            eligible |= 1UL << n;
        }
        n++;
    }
    if (eligible != h->Tried) {
        /* Logged when the set changes, not every pass. */
        h->Tried = eligible;
        for (i = 0; i < n; i++) {
            CmLogNote(nhi, "cm.hp.member",
                      (locations[i] << 8) | CmHpEligible(&reads[i]));
        }
    }
    for (tries = 0; tries <= n; tries++) {
        count = CmHpGrant(reads, locations, n, h->Skip, ports, CM_HP_PORTS,
                          &over);
        if (count == 0) {
            return;
        }
        h->Count = 0;
        for (k = 0; k < count; k++) {
            for (i = 0; i < n; i++) {
                if (locations[i] == ports[k] && (h->Skip & (1UL << i)) == 0) {
                    break;
                }
            }
            h->Port[k] = ports[k];
            h->Member[k] = i;
        }
        h->Count = count;
        for (k = 0; k < count; k++) {
            if (!cmHpAcquire(nhi, h, k)) break;
        }
        if (k != count) {
            CmLogNote(nhi, "cm.hp.route.refused", h->Port[k]);
            h->Skip |= 1UL << h->Member[k];
            if (!cmHpReleaseRoutes(h)) {
                h->Ending = 1;
                return;
            }
            continue;
        }
        CmZero(&grant, sizeof(grant));
        grant.Version = RDCU_CONTRACT_VERSION;
        grant.Size = sizeof(grant);
        grant.Ports = (const RDCU_U32 *)h->Port;
        grant.Count = count;
        h->Settings[RDCU_PCIHP_SET_ENABLE].Id = RDCU_PCIHP_SET_ENABLE;
        h->Settings[RDCU_PCIHP_SET_ENABLE].Value = 1;
        h->Settings[RDCU_PCIHP_SET_ENABLE].State = RDCU_SET_FOUND;
        grant.Settings = h->Settings;
        grant.SettingCount = RDCU_PCIHP_SET_COUNT;
        grant.SettingsVersion = RDCU_PCIHP_SET_TABLE_VERSION;
        hp = NULL;
        refused = 0;
        cmHpEnter(nhi);
        st = RdcuPciHpCreate(&h->Host, &grant, &hp, &needs, &refused);
        cmHpLeave();
        CmLogNote(nhi, "cm.hp.create", (ULONG)st);
        if (st == RDCU_OK && hp != NULL) {
            KeAcquireSpinLock(&cmHpLock, &irql);
            h->Hp = hp;
            h->Live = 1;
            KeReleaseSpinLock(&cmHpLock, irql);
            h->Granted = 0;
            for (k = 0; k < count; k++) {
                h->Granted |= 1UL << h->Member[k];
            }
            h->Due = 1;
            CmLogNote(nhi, "cm.hp.granted", count);
            return;
        }
        if (!cmHpReleaseRoutes(h)) {
            h->Ending = 1;
            return;
        }
        if ((st != RDCU_E_PARAM && st != RDCU_E_IO) || refused >= count ||
            (h->Skip & (1UL << h->Member[refused])) != 0) {
            CmLogNote(nhi, "cm.hp.create.refused", (ULONG)refused);
            h->Skip = 0xFFFFFFFFUL;
            return;
        }
        h->Skip |= 1UL << h->Member[refused];
        CmLogNote(nhi, "cm.hp.create.port", h->Port[refused]);
    }
}

/* Withdrawals of everything published, then queries, until the table is
 * empty or a location is still held: TRUE when empty (section 5.2). Kicks
 * are refused first. IRQL: PASSIVE_LEVEL; no lock held. */
static BOOLEAN cmHpUnpublish(PCM_NHI nhi, PCM_HP h)
{
    unsigned long location;
    unsigned long generation;
    unsigned long cursor;
    unsigned int act;
    unsigned int q;
    CM_HP_INFO *info;
    KIRQL irql;
    ULONG k;

    KeAcquireSpinLock(&cmHpLock, &irql);
    h->Live = 0;
    KeReleaseSpinLock(&cmHpLock, irql);
    /* Every published location withdrawn first. */
    for (;;) {
        act = CmHpTeardownStep(&h->Table, &location);
        if (act != CM_HP_ACT_WITHDRAW) {
            break;
        }
        cmHpWithdraw(nhi, h, location, FALSE);
    }
    /* Then one pass over every held location: its pending publication
     * dropped, an owed withdrawal asked again, else a query, so that no
     * location waits behind another still held. */
    for (k = 0; k < CM_HP_PUB_MAX; k++) {
        if (h->Table.Entries[k].State == CM_HP_HELD_PENDING) {
            h->Table.Entries[k].State = CM_HP_HELD;
            h->Table.Entries[k].PendingGeneration = 0;
        }
    }
    cursor = 0;
    while (CmHpNextQuery(&h->Table, &cursor, &location)) {
        info = cmHpInfo(h, location, FALSE);
        if (info != NULL && info->WithdrawOwed) {
            cmHpWithdraw(nhi, h, location, FALSE);
            continue;
        }
        q = info != NULL ? cmHpQuery(nhi, h, info->Port, location)
                         : CM_HP_Q_HELD;
        (VOID)CmHpQueryAnswer(&h->Table, location, q, &generation);
    }
    cmHpTidy(h);
    return (BOOLEAN)CmHpEmpty(&h->Table);
}

/* Drain queued events and destroy the handle before releasing its routes.
 * IRQL: PASSIVE_LEVEL; no lock held. */
static BOOLEAN cmHpDestroy(PCM_NHI nhi, PCM_HP h)
{
    RDCU_PCIHP_EVENT ev;
    RDCU_U32 nb;
    KIRQL irql;

    if (h->Hp != NULL) {
        /* The final Work sees GONE before it can start a new placement
         * when a claim changes while the NHI gate is still open. */
        h->FinalWork = 1;
        cmHpEnter(nhi);
        (VOID)RdcuPciHpWork(h->Hp, &nb);
        while (RdcuPciHpEvent(h->Hp, &ev)) {
            CmLogNote(nhi, "cm.hp.end.event", ev.Kind);
        }
        (VOID)RdcuPciHpDestroy(h->Hp);
        cmHpLeave();
        KeAcquireSpinLock(&cmHpLock, &irql);
        h->Hp = NULL;
        KeReleaseSpinLock(&cmHpLock, irql);
    }
    if (!cmHpReleaseRoutes(h)) return FALSE;
    KeAcquireSpinLock(&cmHpLock, &irql);
    nhi->Hp = NULL;
    KeReleaseSpinLock(&cmHpLock, irql);
    CmFree(h);
    CmLogNote(nhi, "cm.hp.destroyed", 0);
    return TRUE;
}

/* TRUE when a granted member is no longer exclusive or active, or moved.
 * IRQL: PASSIVE_LEVEL; no lock held. */
static BOOLEAN cmHpClaimsChanged(PCM_NHI nhi, PCM_HP h)
{
    ULONG k;
    ULONG bdf;
    ULONG exclusive;
    ULONG active;

    for (k = 0; k < h->Count; k++) {
        if (!CmReenumHpMember(nhi, h->Member[k], &bdf, &exclusive,
                              &active) ||
            bdf != h->Port[k] || !exclusive || !active) {
            return TRUE;
        }
    }
    return FALSE;
}

/* IRQL: PASSIVE_LEVEL, once per pass of the domain's thread; no lock held. */
VOID CmHpService(PCM_NHI nhi)
{
    PCM_HP h;
    RDCU_U32 nb;
    ULONG now;
    KIRQL irql;

    /* RdcUsbCmReenum 1 alone (section 5.2), the route started. */
    if (!CmOldNt || !nhi->ReenumOn || nhi->Reenum.Reenum == 0 ||
        nhi->Reenum.Members == 0) {
        return;
    }
    h = nhi->Hp;
    if (h == NULL) {
        h = (PCM_HP)CmAlloc(sizeof(CM_HP));
        if (h == NULL) {
            return;
        }
        CmZero(h, sizeof(CM_HP));
        h->Host.Nhi = nhi;
        h->Tried = 0xFFFFFFFFUL;
        (VOID)CmHpTableInit(&h->Table);
        KeAcquireSpinLock(&cmHpLock, &irql);
        nhi->Hp = h;
        KeReleaseSpinLock(&cmHpLock, irql);
    }
    if (h->Ending) {
        /* A claim changed: the queries every CM_HP_ENDING_MS (sooner only
         * on a wake) until every location is gone, outside any PnP
         * request, then a new handle. */
        now = CmLogClockMs();
        if (!h->Due && (LONG)(now - h->NotBefore) < 0) {
            return;
        }
        h->Due = 0;
        if (cmHpUnpublish(nhi, h) && cmHpDestroy(nhi, h)) return;
        h->NotBefore = now + CM_HP_ENDING_MS;
        return;
    }
    if (!CmNhiHwAccess(nhi)) return;
    if (h->Hp == NULL) {
        if (h->Skip != 0xFFFFFFFFUL) {
            cmHpCreate(nhi, h);
        }
        if (h->Hp == NULL) {
            return;
        }
    }
    if (cmHpClaimsChanged(nhi, h)) {
        CmLogNote(nhi, "cm.hp.claims", h->Granted);
        h->Ending = 1;
        if (cmHpUnpublish(nhi, h) && cmHpDestroy(nhi, h)) return;
        h->NotBefore = CmLogClockMs() + CM_HP_ENDING_MS;
        return;
    }
    now = CmLogClockMs();
    if (h->Due || (LONG)(now - h->NotBefore) >= 0) {
        h->Due = 0;
        nb = now + 1000UL;
        cmHpEnter(nhi);
        (VOID)RdcuPciHpWork(h->Hp, &nb);
        cmHpLeave();
        h->NotBefore = (ULONG)nb;
        cmHpEvents(nhi, h);
    }
    cmHpQueries(nhi, h);
    cmHpTidy(h);
}

/* IRQL: any (reads the block's words); no lock held. */
ULONG CmHpWaitMs(PCM_NHI nhi)
{
    PCM_HP h;
    ULONG now;

    h = nhi->Hp;
    if (!CmOldNt || h == NULL || (h->Hp == NULL && !h->Ending)) {
        return CM_HP_NONE;
    }
    if (h->Due) {
        return 0;
    }
    now = CmLogClockMs();
    if ((LONG)(h->NotBefore - now) <= 0) {
        return 0;
    }
    return h->NotBefore - now;
}

/* IRQL: <= DISPATCH_LEVEL; cmHpLock taken inside (and cmHpAtomLock inside
 * the kick's exchange); no spin lock held by the caller. */
BOOLEAN CmHpKick(PCM_NHI nhi, ULONG bdf)
{
    PCM_HP h;
    KIRQL irql;
    BOOLEAN held;
    ULONG k;

    if (!CmOldNt) {
        return FALSE;
    }
    held = FALSE;
    KeAcquireSpinLock(&cmHpLock, &irql);
    if (cmHpQuarantinedAt(bdf)) {
        /* A kept handle's port: never invalidated. */
        held = TRUE;
    }
    h = nhi->Hp;
    if (!held && h != NULL && (h->Hp != NULL || h->Ending)) {
        for (k = 0; k < h->Count; k++) {
            if (h->Port[k] == bdf) {
                /* Granted: never invalidated (section 5.4), kicked only
                 * while the handle takes kicks. */
                held = TRUE;
                if (h->Live && h->Hp != NULL) {
                    (VOID)RdcuPciHpKick(h->Hp, bdf);
                }
                break;
            }
        }
    }
    KeReleaseSpinLock(&cmHpLock, irql);
    return held;
}

/* At the NHI's stop, on the domain's thread while the PnP request waits
 * for it: withdrawals and one query each, no wait for the host's PnP work;
 * a location not gone keeps the handle undestroyed (section 5.2).
 * IRQL: PASSIVE_LEVEL; no lock held. */
VOID CmHpStop(PCM_NHI nhi)
{
    PCM_HP h;
    KIRQL irql;

    h = nhi->Hp;
    if (h == NULL) {
        return;
    }
    if (cmHpUnpublish(nhi, h) && cmHpDestroy(nhi, h)) return;
    /* Kept: never destroyed, never worked on again; the block stays
     * allocated for the boot, its slots left as they are. */
    h->Kept = 1;
    CmLogNote(nhi, "cm.hp.kept", 0);
    KeAcquireSpinLock(&cmHpLock, &irql);
    h->NextKept = cmHpKeptList;
    cmHpKeptList = h;
    nhi->Hp = NULL;
    KeReleaseSpinLock(&cmHpLock, irql);
}

#else /* amd64 */

/* IRQL: any; no lock. */
VOID CmHpService(PCM_NHI nhi)
{
    UNREFERENCED_PARAMETER(nhi);
}

/* IRQL: any; no lock. */
ULONG CmHpWaitMs(PCM_NHI nhi)
{
    UNREFERENCED_PARAMETER(nhi);
    return 0xFFFFFFFFUL;
}

/* IRQL: any; no lock. */
BOOLEAN CmHpKick(PCM_NHI nhi, ULONG bdf)
{
    UNREFERENCED_PARAMETER(nhi);
    UNREFERENCED_PARAMETER(bdf);
    return FALSE;
}

/* IRQL: any; no lock. */
VOID CmHpStop(PCM_NHI nhi)
{
    UNREFERENCED_PARAMETER(nhi);
}

#endif
