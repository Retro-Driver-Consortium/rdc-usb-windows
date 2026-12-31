/*
 * rdcu_n5_fepnp.c - the two PnP questions NDIS leaves unanswered on Windows
 * 98 First Edition (record 0267 section 4.2.4).
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "rdcunet.h"

#if defined(_M_IX86)

/* The adapters whose device objects are ours to answer for. NDIS owns the
 * object and its extension, so the way down is kept here. The enumeration
 * that asks, the start and the halt all run from CONFIGMG's queue, one after
 * another (record 0267 section 4.2.4): none of them overlaps another. Twice
 * the live table's size, since a halting adapter leaves that one first. */
#define NET_FE_MAX (2 * NET_LIVE_MAX)
static struct {
    PDEVICE_OBJECT Fdo;
    PDEVICE_OBJECT Lower;
    ULONG Active;           /* requests on their way down */
} netFeObjects[NET_FE_MAX];
static NDIS_SPIN_LOCK netFeLock;
static PDRIVER_OBJECT netFeDriver;
static PDRIVER_DISPATCH netFeDefault;

/* IRQL: PASSIVE_LEVEL (DriverEntry). Takes no lock; none held. */
VOID NetFePnpInit(VOID)
{
    NdisAllocateSpinLock(&netFeLock);
}

/* IRQL: PASSIVE_LEVEL (a PnP request). Takes netFeLock, a leaf, for the
 * lookup alone; none held by the caller. Every other request, and an object
 * that is not in the table, goes to the routine that was there before. */
static NTSTATUS NTAPI netFePnp(PDEVICE_OBJECT fdo, PIRP irp)
{
    UCHAR minor = IoGetCurrentIrpStackLocation(irp)->MinorFunction;
    PDEVICE_OBJECT lower = NULL;
    NTSTATUS status;
    ULONG i = 0;

    if (minor == IRP_MN_QUERY_ID || minor == IRP_MN_QUERY_CAPABILITIES) {
        NdisAcquireSpinLock(&netFeLock);
        for (i = 0; i < NET_FE_MAX; i++) {
            if (netFeObjects[i].Fdo == fdo) {
                lower = netFeObjects[i].Lower;
                netFeObjects[i].Active++;
                break;
            }
        }
        NdisReleaseSpinLock(&netFeLock);
    }
    if (lower == NULL) {
        return netFeDefault(fdo, irp);
    }
    IoSkipCurrentIrpStackLocation(irp);
    status = IoCallDriver(lower, irp);
    NdisAcquireSpinLock(&netFeLock);
    netFeObjects[i].Active--;
    NdisReleaseSpinLock(&netFeLock);
    return status;
}

/* IRQL: PASSIVE_LEVEL (MiniportInitialize, as soon as both objects are known:
 * the bus can be enumerated while the start still waits for the MAC). Takes netFeLock; none held by the caller. The handler is put in only where
 * the system's own default still stands, seen from a request no network
 * driver serves: an NDIS with a handler of its own keeps it. */
VOID NetFePnpHook(PDEVICE_OBJECT fdo, PDEVICE_OBJECT lower)
{
    PDRIVER_OBJECT driver;
    ULONG i;

    if (fdo == NULL || lower == NULL || fdo == lower) {
        return;
    }
    driver = fdo->DriverObject;
    NdisAcquireSpinLock(&netFeLock);
    if (netFeDriver == NULL &&
        driver->MajorFunction[IRP_MJ_PNP] ==
            driver->MajorFunction[IRP_MJ_CREATE_NAMED_PIPE]) {
        netFeDriver = driver;
        netFeDefault = driver->MajorFunction[IRP_MJ_PNP];
        driver->MajorFunction[IRP_MJ_PNP] = netFePnp;
    }
    if (netFeDriver == driver) {
        for (i = 0; i < NET_FE_MAX; i++) {
            if (netFeObjects[i].Fdo == NULL && netFeObjects[i].Active == 0) {
                netFeObjects[i].Fdo = fdo;
                netFeObjects[i].Lower = lower;
                break;
            }
        }
    }
    NdisReleaseSpinLock(&netFeLock);
}

/* IRQL: PASSIVE_LEVEL (netFreeAdapter: the halt's end, or a start that
 * failed). Takes netFeLock, not across the wait; none held by the caller.
 * Returns only when no request is on its way down for this object, so the
 * PDO is not used after it. With the last adapter the driver object gets its own routine
 * back, so nothing points into this image once NDIS may unload it. */
VOID NetFePnpUnhook(PDEVICE_OBJECT fdo)
{
    ULONG i;
    ULONG left = 0;
    ULONG mine = NET_FE_MAX;

    if (fdo == NULL) {
        return;
    }
    NdisAcquireSpinLock(&netFeLock);
    for (i = 0; i < NET_FE_MAX; i++) {
        if (netFeObjects[i].Fdo == fdo) {
            netFeObjects[i].Fdo = NULL;
            netFeObjects[i].Lower = NULL;
            mine = i;
        } else if (netFeObjects[i].Fdo != NULL) {
            left++;
        }
    }
    if (left == 0 && netFeDriver != NULL) {
        if (netFeDriver->MajorFunction[IRP_MJ_PNP] == netFePnp) {
            netFeDriver->MajorFunction[IRP_MJ_PNP] = netFeDefault;
        }
        netFeDriver = NULL;
    }
    while (mine < NET_FE_MAX && netFeObjects[mine].Active != 0) {
        NdisReleaseSpinLock(&netFeLock);
        NdisMSleep(1000);
        NdisAcquireSpinLock(&netFeLock);
    }
    NdisReleaseSpinLock(&netFeLock);
}

#endif
