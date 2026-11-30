/*
 * xhci_regsrc.c - where a registry value is taken from (xhci_regsrc.h;
 * roadmap-usb4.md task 42-A.17).
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 */

#include "xhci_regsrc.h"

/* IRQL: any; pure, no lock. */
static ULONG xhciRegKnown(ULONG state)
{
    if (state == XHCI_REG_TAKEN || state == XHCI_REG_OTHER) {
        return state;
    }
    return XHCI_REG_ABSENT;
}

/* IRQL: any; pure, no lock (its callers are registry query callbacks,
 * PASSIVE_LEVEL). */
ULONG XhciRegCallSeen(ULONG valueType, ULONG valueLength)
{
    return (valueType == XHCI_REG_TYPE_NONE && valueLength == 0) ? 0UL : 1UL;
}

/* IRQL: any; pure, no lock. */
ULONG XhciRegState(ULONG seen, ULONG taken)
{
    if (taken != 0) {
        return XHCI_REG_TAKEN;
    }
    return (seen != 0) ? XHCI_REG_OTHER : XHCI_REG_ABSENT;
}

/* IRQL: any; pure, no lock. */
ULONG XhciRegPick(ULONG machineState, ULONG deviceState)
{
    if (xhciRegKnown(machineState) != XHCI_REG_ABSENT) {
        return XHCI_REG_FROM_MACHINE;
    }
    if (xhciRegKnown(deviceState) != XHCI_REG_ABSENT) {
        return XHCI_REG_FROM_DEVICE;
    }
    return XHCI_REG_FROM_NONE;
}

/* IRQL: any; pure, no lock. */
ULONG XhciRegPickedState(ULONG machineState, ULONG deviceState)
{
    ULONG from;

    from = XhciRegPick(machineState, deviceState);
    if (from == XHCI_REG_FROM_MACHINE) {
        return xhciRegKnown(machineState);
    }
    if (from == XHCI_REG_FROM_DEVICE) {
        return xhciRegKnown(deviceState);
    }
    return XHCI_REG_ABSENT;
}
