/*
 * rdcu_cm_hpp.h - the pure hot plug host decisions for NT below 5.
 * Design record 0066, sections 5.1 to 5.6 and 8. No system types or headers.
 * Table calls are serialized by the domain thread; a publication answer
 * follows a PUBLISH action before another event is consumed.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */
#ifndef RDCU_CM_HPP_H
#define RDCU_CM_HPP_H

#define CM_HP_ELIG_OK             0U
#define CM_HP_ELIG_NOT_EXCLUSIVE  1U
#define CM_HP_ELIG_NOT_PUBLISHED  2U
#define CM_HP_ELIG_NO_CAP         3U
#define CM_HP_ELIG_NOT_PORT       4U
#define CM_HP_ELIG_NO_SLOT        5U
#define CM_HP_ELIG_NOT_HOTPLUG    6U
#define CM_HP_ELIG_POWER_CTL      7U
#define CM_HP_ELIG_NO_WINDOW      8U

typedef struct CM_HP_PORT_READ {
    unsigned int Exclusive;
    unsigned int Published;
    unsigned int CapFound;
    unsigned short PcieFlags;
    unsigned long SlotCap;
    unsigned long MemWin;
} CM_HP_PORT_READ;

#define CM_HP_PUB_MAX      32U
#define CM_HP_FREE          0U
#define CM_HP_PUBLISHED     1U
#define CM_HP_HELD          2U
#define CM_HP_HELD_PENDING  3U
#define CM_HP_ACT_NONE      0U
#define CM_HP_ACT_LOG       1U
#define CM_HP_ACT_PUBLISH   2U
#define CM_HP_ACT_WITHDRAW  3U
#define CM_HP_ACT_QUERY     4U
#define CM_HP_ACT_FULL      5U
#define CM_HP_ANS_OK        0U
#define CM_HP_ANS_HELD      1U
#define CM_HP_ANS_REFUSED   2U
#define CM_HP_ANS_NO_HOST   3U
#define CM_HP_Q_GONE        0U
#define CM_HP_Q_HELD        1U
#define CM_HP_Q_NEVER       2U
#define CM_HP_W_PROBE       0U
#define CM_HP_W_OK          1U
#define CM_HP_W_PARAM       2U

typedef struct CM_HP_PUB {
    unsigned long Location;
    unsigned long Generation;
    unsigned long PendingGeneration;
    unsigned int State;
} CM_HP_PUB;

typedef struct CM_HP_TABLE {
    CM_HP_PUB Entries[CM_HP_PUB_MAX];
} CM_HP_TABLE;

/* IRQL: any; pure, no lock. */
unsigned int CmHpOldNt(unsigned int nt, unsigned int have, unsigned long major);
/* IRQL: any; pure, no lock. */
unsigned int CmHpEligible(const CM_HP_PORT_READ *r);
/* IRQL: any; pure, no lock. */
const char *CmHpEligWhy(unsigned int reason);
/* n <= 32 (members past 32 are not read); buffers hold n inputs and max
 * outputs. The caller maps a granted port back to its member through
 * locations. IRQL: any; no lock. */
unsigned long CmHpGrant(const CM_HP_PORT_READ *reads,
    const unsigned long *locations, unsigned long n, unsigned long skip,
    unsigned long *ports, unsigned long max, unsigned long *over);
/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpTableInit(CM_HP_TABLE *t);
/* CM_HP_ACT_FULL: the table has no free entry; logged, not published.
 * IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpOnPlaced(CM_HP_TABLE *t, unsigned long location,
    unsigned long generation, unsigned int start);
/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpPublishAnswer(CM_HP_TABLE *t, unsigned long location,
    unsigned long generation, unsigned int answer);
/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpOnGone(CM_HP_TABLE *t, unsigned long location,
    unsigned long generation);
/* *generation is 0 unless PUBLISH is returned. IRQL: any;
 * exclusive table access, no lock required. */
unsigned int CmHpQueryAnswer(CM_HP_TABLE *t, unsigned long location,
    unsigned int answer, unsigned long *generation);
/* Start *cursor at 0 each pass; no wrap. IRQL: any;
 * exclusive table access, no lock required. */
unsigned int CmHpNextQuery(const CM_HP_TABLE *t, unsigned long *cursor,
    unsigned long *location);
/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpTeardownStep(CM_HP_TABLE *t, unsigned long *location);
/* IRQL: any; exclusive table access, no lock required. */
unsigned int CmHpEmpty(const CM_HP_TABLE *t);
/* IRQL: any; pure, no lock. */
unsigned int CmHpReadOk(unsigned long offset, unsigned long length);
#define CM_HP_XFER_NEXT 0u
#define CM_HP_XFER_FAIL 1u
#define CM_HP_XFER_DONE 2u

/* IRQL: any; pure, no lock. */
unsigned int CmHpTransferResult(unsigned int untouched, unsigned int success,
                                unsigned long moved, unsigned long requested);

/* IRQL: any; pure, no lock. */
unsigned int CmHpWriteOk(unsigned long offset, unsigned long length);
/* Valid read range required; out holds length bytes, from0 holds got bytes.
 * IRQL: any at which buffers are accessible; pure, no lock. */
void CmHpSlice(const unsigned char *from0, unsigned long got,
    unsigned long offset, unsigned long length, unsigned char *out,
    unsigned int *ok);

#endif
