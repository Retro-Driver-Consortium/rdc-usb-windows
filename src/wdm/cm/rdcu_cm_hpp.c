/*
 * rdcu_cm_hpp.c - pure decisions of design record 0066, section 5.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#include "rdcu_cm_hpp.h"

/* IRQL: any; pure, no lock. */
unsigned int CmHpOldNt(unsigned int nt, unsigned int have, unsigned long major)
{
    return nt == 1U && have == 1U && (major == 3UL || major == 4UL);
}

/* The fields read (design record 0066, section 5.2): the PCI Express
 * Capabilities register's Device/Port Type (bits 7:4) and Slot Implemented
 * (bit 8), and Slot Capabilities' Power Controller Present (bit 1) and
 * Hot-Plug Capable (bit 6), PCI Express Base Specification, Revision 6.0,
 * sections 7.5.3.2 and 7.5.3.9; the bridge's Memory Base and Limit at 20h
 * (PCI-to-PCI Bridge Architecture Specification, Revision 1.2, section
 * 3.2.5.8), address bits 31:20 in bits 15:4 and 31:20, compared as fields
 * so that the reserved low bits cannot open a closed window.
 * IRQL: any; pure, no lock. */
unsigned int CmHpEligible(const CM_HP_PORT_READ *r)
{
    unsigned int type;

    if (!r->Exclusive) return CM_HP_ELIG_NOT_EXCLUSIVE;
    if (!r->Published) return CM_HP_ELIG_NOT_PUBLISHED;
    if (!r->CapFound) return CM_HP_ELIG_NO_CAP;
    type = (r->PcieFlags >> 4) & 15U;
    if (type != 4U && type != 6U) return CM_HP_ELIG_NOT_PORT;
    if (!(r->PcieFlags & 0x100U)) return CM_HP_ELIG_NO_SLOT;
    if (!(r->SlotCap & 0x40UL)) return CM_HP_ELIG_NOT_HOTPLUG;
    if (r->SlotCap & 2UL) return CM_HP_ELIG_POWER_CTL;
    if (((r->MemWin >> 20) & 0xFFFUL) <
        ((r->MemWin >> 4) & 0xFFFUL)) return CM_HP_ELIG_NO_WINDOW;
    return CM_HP_ELIG_OK;
}

/* IRQL: any; pure, no lock. */
const char *CmHpEligWhy(unsigned int reason)
{
    switch (reason) {
    case CM_HP_ELIG_OK: return "ok";
    case CM_HP_ELIG_NOT_EXCLUSIVE: return "not-exclusive";
    case CM_HP_ELIG_NOT_PUBLISHED: return "not-published";
    case CM_HP_ELIG_NO_CAP: return "no-cap";
    case CM_HP_ELIG_NOT_PORT: return "not-port";
    case CM_HP_ELIG_NO_SLOT: return "no-slot";
    case CM_HP_ELIG_NOT_HOTPLUG: return "not-hotplug";
    case CM_HP_ELIG_POWER_CTL: return "power-ctl";
    case CM_HP_ELIG_NO_WINDOW: return "no-window";
    default: return "unknown";
    }
}

/* IRQL: any; pure, no lock. */
unsigned long CmHpGrant(const CM_HP_PORT_READ *reads,
    const unsigned long *locations, unsigned long n, unsigned long skip,
    unsigned long *ports, unsigned long max, unsigned long *over)
{
    unsigned long i;
    unsigned long count = 0;

    *over = 0;
    for (i = 0; i < n && i < 32UL; i++) {
        if ((skip & (1UL << i)) || CmHpEligible(&reads[i]) != CM_HP_ELIG_OK)
            continue;
        if (count < max) ports[count++] = locations[i];
        else (*over)++;
    }
    return count;
}

/* IRQL: any; exclusive table access, no lock required. */
static CM_HP_PUB *cmHpFind(CM_HP_TABLE *t, unsigned long location)
{
    unsigned int i;

    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        if (t->Entries[i].State != CM_HP_FREE &&
            t->Entries[i].Location == location) return &t->Entries[i];
    }
    return 0;
}

/* The first free entry, or 0. IRQL: any; exclusive table access, no lock
 * required. */
static CM_HP_PUB *cmHpFree(CM_HP_TABLE *t)
{
    unsigned int i;

    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        if (t->Entries[i].State == CM_HP_FREE) return &t->Entries[i];
    }
    return 0;
}

/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpTableInit(CM_HP_TABLE *t)
{
    unsigned int i;

    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        t->Entries[i].Location = 0;
        t->Entries[i].Generation = 0;
        t->Entries[i].PendingGeneration = 0;
        t->Entries[i].State = CM_HP_FREE;
    }
    return CM_HP_ACT_NONE;
}

/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpOnPlaced(CM_HP_TABLE *t, unsigned long location,
    unsigned long generation, unsigned int start)
{
    CM_HP_PUB *p;

    if (!start) return CM_HP_ACT_LOG;
    p = cmHpFind(t, location);
    /* Published only where its answer can be kept: a node the table could
     * not record would never be withdrawn. */
    if (!p) return cmHpFree(t) ? CM_HP_ACT_PUBLISH : CM_HP_ACT_FULL;
    /* Still published there: the handle placed again what the host holds;
     * nothing is asked of the host until that one is told gone. */
    if (p->State == CM_HP_PUBLISHED) return CM_HP_ACT_LOG;
    p->State = CM_HP_HELD_PENDING;
    p->PendingGeneration = generation;
    return CM_HP_ACT_NONE;
}

/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpPublishAnswer(CM_HP_TABLE *t, unsigned long location,
    unsigned long generation, unsigned int answer)
{
    CM_HP_PUB *p;

    if (answer != CM_HP_ANS_OK && answer != CM_HP_ANS_HELD)
        return CM_HP_ACT_LOG;
    p = cmHpFind(t, location);
    if (!p) {
        p = cmHpFree(t);
        if (!p) return CM_HP_ACT_FULL;
        p->Location = location;
        p->Generation = 0;
    }
    if (answer == CM_HP_ANS_OK) {
        p->Generation = generation;
        p->PendingGeneration = 0;
        p->State = CM_HP_PUBLISHED;
    } else {
        p->PendingGeneration = generation;
        p->State = CM_HP_HELD_PENDING;
    }
    return CM_HP_ACT_NONE;
}

/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpOnGone(CM_HP_TABLE *t, unsigned long location,
    unsigned long generation)
{
    CM_HP_PUB *p = cmHpFind(t, location);

    if (p && p->State == CM_HP_PUBLISHED && p->Generation == generation) {
        p->State = CM_HP_HELD;
        return CM_HP_ACT_WITHDRAW;
    }
    if (p && p->State == CM_HP_HELD_PENDING &&
        p->PendingGeneration == generation) {
        p->PendingGeneration = 0;
        p->State = CM_HP_HELD;
        return CM_HP_ACT_NONE;
    }
    return CM_HP_ACT_LOG;
}

/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpQueryAnswer(CM_HP_TABLE *t, unsigned long location,
    unsigned int answer, unsigned long *generation)
{
    CM_HP_PUB *p = cmHpFind(t, location);
    unsigned int action = CM_HP_ACT_NONE;

    *generation = 0;
    if (!p || (p->State != CM_HP_HELD && p->State != CM_HP_HELD_PENDING))
        return CM_HP_ACT_LOG;
    if (answer == CM_HP_Q_HELD) return CM_HP_ACT_NONE;
    if (answer != CM_HP_Q_GONE && answer != CM_HP_Q_NEVER)
        return CM_HP_ACT_LOG;
    if (p->State == CM_HP_HELD_PENDING) {
        *generation = p->PendingGeneration;
        action = CM_HP_ACT_PUBLISH;
    }
    p->State = CM_HP_FREE;
    p->Location = 0;
    p->Generation = 0;
    p->PendingGeneration = 0;
    return action;
}

/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpNextQuery(const CM_HP_TABLE *t, unsigned long *cursor,
    unsigned long *location)
{
    unsigned long i;

    for (i = *cursor; i < CM_HP_PUB_MAX; i++) {
        *cursor = i + 1;
        if (t->Entries[i].State == CM_HP_HELD ||
            t->Entries[i].State == CM_HP_HELD_PENDING) {
            *location = t->Entries[i].Location;
            return 1;
        }
    }
    return 0;
}

/* Withdraw all nodes before waiting for any held node: record 0066, 5.2.
 * The first held entry is queried again each step; one held node keeps
 * the handle anyway, so the rest wait for the next pass.
 * IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpTeardownStep(CM_HP_TABLE *t, unsigned long *location)
{
    unsigned int i;
    CM_HP_PUB *p;

    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        p = &t->Entries[i];
        if (p->State == CM_HP_PUBLISHED) {
            p->State = CM_HP_HELD;
            *location = p->Location;
            return CM_HP_ACT_WITHDRAW;
        }
    }
    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        p = &t->Entries[i];
        if (p->State == CM_HP_HELD || p->State == CM_HP_HELD_PENDING) {
            p->State = CM_HP_HELD;
            p->PendingGeneration = 0;
            *location = p->Location;
            return CM_HP_ACT_QUERY;
        }
    }
    return CM_HP_ACT_NONE;
}

/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpEmpty(const CM_HP_TABLE *t)
{
    unsigned int i;

    for (i = 0; i < CM_HP_PUB_MAX; i++) {
        if (t->Entries[i].State != CM_HP_FREE) return 0;
    }
    return 1;
}

/* Subtraction avoids wrap even for inputs wider than PCI config space.
 * IRQL: any; pure, no lock. */
unsigned int CmHpReadOk(unsigned long offset, unsigned long length)
{
    return length >= 1 && length <= 256 && offset <= 256 - length;
}

/* A short transfer can have changed hardware. Only a denial that happened
 * before contact permits trying a different grant. IRQL: any; no lock. */
unsigned int CmHpTransferResult(unsigned int untouched, unsigned int success,
                                unsigned long moved, unsigned long requested)
{
    if (untouched && !moved) return CM_HP_XFER_NEXT;
    if (!success || moved != requested) return CM_HP_XFER_FAIL;
    return CM_HP_XFER_DONE;
}

/* IRQL: any; pure, no lock. */
unsigned int CmHpWriteOk(unsigned long offset, unsigned long length)
{
    if (length == 0) return CM_HP_W_PROBE;
    if ((length == 1 || length == 2 || length == 4) &&
        CmHpReadOk(offset, length) && offset % length == 0)
        return CM_HP_W_OK;
    return CM_HP_W_PARAM;
}

/* A short HAL read must not leave bytes from an earlier successful read.
 * IRQL: any at which buffers are accessible; pure, no lock. */
void CmHpSlice(const unsigned char *from0, unsigned long got,
    unsigned long offset, unsigned long length, unsigned char *out,
    unsigned int *ok)
{
    unsigned long i;

    *ok = offset <= got && length <= got - offset;
    for (i = 0; i < length; i++) out[i] = *ok ? from0[offset + i] : 0;
}
