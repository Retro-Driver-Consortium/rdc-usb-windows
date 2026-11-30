/*
 * rdcu_ustor.c - usbstor kept a boot driver when the system disk is behind
 * this driver, the pure half (rdcu_ustor.h; design record 0058, sections 3
 * and 4).
 *
 * DDK-free: part of the pure core. C89. IRQL: any; no lock taken (the
 * callers in rdcu_hcd_ustor.c and rdcu_hcd_pdo.c hold what they say).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_ustor.h"

/* IRQL: any; pure, no lock (hcdUstorListKeep calls it at PASSIVE_LEVEL). */
ULONG RdcuUstorListKept(ULONG statusOk, ULONG listNotNull, ULONG count)
{
    if (!statusOk || !listNotNull) {
        return 0;
    }
    return (count >= 1 && count <= RDCU_USTOR_LIST_MAX) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock of its own (HcdUstorMatchAll holds the
 * PdoListLock of `o` and hcdSerialLock). */
ULONG RdcuUstorOwnerCounts(const RDCU_USTOR_OWNER *o, const void *target)
{
    ULONG i;

    if (o == NULL || target == NULL) {
        return 0;
    }
    if (!o->Listed || !o->PnpStarted || o->RemoveReceived || o->Surprised ||
        o->Closing || o->Deleted || o->Dormant || o->Ghost) {
        return 0;
    }
    if (o->Objects == NULL || o->Count > RDCU_USTOR_LIST_MAX) {
        return 0;
    }
    for (i = 0; i < o->Count; i++) {
        if (o->Objects[i] == target) {
            return 1;
        }
    }
    return 0;
}

/* IRQL: any; pure, no lock. */
VOID RdcuUstorMatchInit(RDCU_USTOR_MATCH *m)
{
    m->Count = 0;
    m->Self = NULL;
    m->Generation = 0;
}

/* IRQL: any; pure, no lock of its own (as RdcuUstorOwnerCounts). */
VOID RdcuUstorMatchStep(RDCU_USTOR_MATCH *m, const RDCU_USTOR_OWNER *o,
                        const void *target)
{
    if (!RdcuUstorOwnerCounts(o, target)) {
        return;
    }
    m->Count++;
    m->Self = o->Self;
    m->Generation = o->Generation;
}

/* IRQL: any; pure, no lock. */
ULONG RdcuUstorAdmitted(const RDCU_USTOR_MATCH *first,
                        const RDCU_USTOR_MATCH *again)
{
    if (first->Count != 1 || again->Count != 1) {
        return 0;
    }
    if (first->Self == NULL || first->Self != again->Self) {
        return 0;
    }
    return (first->Generation == again->Generation) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock. */
ULONG RdcuUstorValueWants(ULONG ok, ULONG type, ULONG bytes, ULONG value)
{
    if (!ok || type != RDCU_USTOR_REG_DWORD || bytes != 4) {
        return 0;
    }
    return (value != 0) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock of its own (callers hold the state's mutex). */
ULONG RdcuUstorCountStep(ULONG count, ULONG *counted, ULONG start)
{
    if (start) {
        if (!*counted) {
            *counted = 1;
            count++;
        }
        return count;
    }
    if (*counted) {
        *counted = 0;
        if (count != 0) {
            count--;
        }
    }
    return count;
}

/* IRQL: any; pure, no lock of its own (callers hold the state's mutex). */
ULONG RdcuUstorStartWants(ULONG threadRuns, ULONG deviceMade, ULONG lookDone)
{
    if (threadRuns) {
        return 0;
    }
    return (!deviceMade || !lookDone) ? 1UL : 0UL;
}

/* IRQL: any; pure, no lock of its own (the thread holds the state's
 * mutex). */
ULONG RdcuUstorThreadAgain(ULONG startsSince, ULONG controllers, ULONG unload,
                           ULONG otherMajor, ULONG deviceMade,
                           ULONG lookDone)
{
    if (!startsSince || controllers == 0 || unload || otherMajor) {
        return 0;
    }
    return RdcuUstorStartWants(0, deviceMade, lookDone);
}

/* IRQL: any; pure, no lock of its own (callers hold the state's mutex). */
ULONG RdcuUstorRemoveAfter(ULONG controllersLeft, ULONG threadRuns,
                           ULONG deviceMade, ULONG lookDone)
{
    if (controllersLeft == 0) {
        return deviceMade ? RDCU_USTOR_AFTER_DELETE : RDCU_USTOR_AFTER_NOTHING;
    }
    return RdcuUstorStartWants(threadRuns, deviceMade, lookDone)
               ? RDCU_USTOR_AFTER_THREAD
               : RDCU_USTOR_AFTER_NOTHING;
}

/* IRQL: any; pure, no lock. */
ULONG RdcuUstorVerdict(const RDCU_USTOR_FACTS *f)
{
    if (!f->Nt) {
        return RDCU_USTOR_NOT_NT;
    }
    if (!f->Routines) {
        return RDCU_USTOR_NO_ROUTINE;
    }
    if (f->Major != RDCU_USTOR_MAJOR) {
        return RDCU_USTOR_NOT_NT5;
    }
    if (!f->LinkFollowed) {
        return RDCU_USTOR_NO_LINK;
    }
    if (!f->DevNumOk || f->DevNumBytes < RDCU_USTOR_DEVNUM_BYTES ||
        f->DevNumType != RDCU_USTOR_DEVICE_DISK) {
        return RDCU_USTOR_DEVNUM;
    }
    if (!f->DescOk || f->DescBytes < RDCU_USTOR_DESC_BUS_END) {
        return RDCU_USTOR_DESCRIPTOR;
    }
    if (f->BusType != RDCU_USTOR_BUS_USB) {
        return RDCU_USTOR_NOT_USB;
    }
    if (!f->TargetOk || !f->TargetList || f->TargetCount != 1 ||
        !f->TargetObject) {
        return RDCU_USTOR_TARGET;
    }
    if (f->Matches == 0) {
        return RDCU_USTOR_NO_MATCH;
    }
    if (f->Matches != 1) {
        return RDCU_USTOR_MANY;
    }
    if (!f->Usbstor) {
        return RDCU_USTOR_NOT_USBSTOR;
    }
    if (!f->ValueOk || f->ValueType != RDCU_USTOR_REG_DWORD ||
        f->ValueBytes != 4) {
        return RDCU_USTOR_VALUE;
    }
    if (f->Value == 0) {
        return RDCU_USTOR_VALUE_ZERO;
    }
    if (!f->Admitted) {
        return RDCU_USTOR_NOT_ADMITTED;
    }
    return RDCU_USTOR_WRITE;
}
