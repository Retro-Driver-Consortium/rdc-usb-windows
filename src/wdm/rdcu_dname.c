/*
 * rdcu_dname.c - the controller's \DosDevices name, the pure half
 * (rdcu_dname.h).
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 */

#include "rdcu_dname.h"

/* IRQL: any; pure, no lock (HcdDoorInit calls it at PASSIVE_LEVEL). */
ULONG XhciDnameForm(ULONG nt)
{
    return nt ? XHCI_DNAME_FORM_PROJECT : XHCI_DNAME_FORM_HCD;
}

/* IRQL: any; pure, no lock (HcdDoorInit calls it at PASSIVE_LEVEL). */
ULONG XhciDnameAlias(ULONG nt, ULONG nt6)
{
    return (nt && !nt6) ? 1UL : 0UL;
}

/* IRQL: any; takes no lock. HcdDoorInit calls it in DriverEntry, before any
 * other user of the bitmaps. */
VOID XhciDnameInit(ULONG *taken)
{
    ULONG i;

    for (i = 0; i < XHCI_DNAME_WORDS; i++) {
        taken[i] = 0;
    }
}

/* IRQL: any; takes no lock, the caller holds the one that guards `taken`
 * (hcdNameClaim holds hcdNameLock, so DISPATCH_LEVEL there). */
ULONG XhciDnameClaim(ULONG *taken, ULONG from)
{
    ULONG n;
    ULONG bit;

    for (n = from; n < XHCI_DNAME_MAX; n++) {
        bit = 1UL << (n % 32UL);
        if ((taken[n / 32UL] & bit) == 0) {
            taken[n / 32UL] |= bit;
            return n;
        }
    }
    return XHCI_DNAME_MAX;
}

/* IRQL: any; takes no lock, the caller holds the one that guards `taken`
 * (hcdNameClaimDown holds hcdNameLock, so DISPATCH_LEVEL there). */
ULONG XhciDnameClaimDown(ULONG *taken, ULONG top)
{
    ULONG n;
    ULONG bit;

    if (top >= XHCI_DNAME_MAX) {
        top = XHCI_DNAME_MAX - 1;
    }
    n = top + 1;
    while (n > 0) {
        n--;
        bit = 1UL << (n % 32UL);
        if ((taken[n / 32UL] & bit) == 0) {
            taken[n / 32UL] |= bit;
            return n;
        }
    }
    return XHCI_DNAME_MAX;
}

/* IRQL: any; takes no lock, the caller holds the one that guards `taken`
 * (hcdNameRelease holds hcdNameLock, so DISPATCH_LEVEL there). */
VOID XhciDnameRelease(ULONG *taken, ULONG n)
{
    if (n >= XHCI_DNAME_MAX) {
        return;
    }
    taken[n / 32UL] &= ~(1UL << (n % 32UL));
}

/* IRQL: any; takes no lock, a read of the caller's bitmap. No caller in the
 * driver. */
ULONG XhciDnameHeld(const ULONG *taken, ULONG n)
{
    if (n >= XHCI_DNAME_MAX) {
        return 0;
    }
    return (taken[n / 32UL] >> (n % 32UL)) & 1UL;
}

/* IRQL: any; pure, no lock (hcdNameFree calls it at PASSIVE_LEVEL). */
ULONG XhciDnameProbeFree(ULONG status)
{
    return (status == XHCI_DNAME_ST_NAME_NOT_FOUND ||
            status == XHCI_DNAME_ST_PATH_NOT_FOUND) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock (called at PASSIVE_LEVEL from the door's name
 * delete). */
ULONG XhciDnameDeleteReleases(ULONG status)
{
    return (status == XHCI_DNAME_ST_SUCCESS ||
            status == XHCI_DNAME_ST_NAME_NOT_FOUND) ? 1UL : 0UL;
}
