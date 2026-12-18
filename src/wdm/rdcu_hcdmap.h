/*
 * rdcu_hcdmap.h - own-client map grant state and inline proof.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_HCDMAP_H
#define RDCU_HCDMAP_H

#define HCD_MAP_BUDGET 8UL

enum {
    HCD_MAP_GRANT_NONE,
    HCD_MAP_GRANT_CALLING,
    HCD_MAP_GRANT_INLINE,
    HCD_MAP_GRANT_DEFERRED,
    HCD_MAP_GRANT_EARLY_DPC,
    HCD_MAP_GRANT_KICK
};

/* IRQL: any. Takes no lock. Zero is an unavailable processor identity. */
static int HcdMapInline(int inCall, ULONG_PTR allocating, ULONG_PTR current)
{
    return inCall && allocating != 0 && allocating == current;
}

#endif
