/*
 * rdcu_ustor.h - usbstor kept a boot driver when the system disk is behind
 * this driver, the pure half (design record 0058, sections 3 and 4).
 *
 *   - Whether a relations list that the PnP manager's own BusRelations
 *     request carries past a device PDO of this driver's is kept
 *     (RdcuUstorListKept; section 3, step 4 (a)).
 *   - Whether a device PDO counts in the match: live, and its kept list
 *     holds the system disk's PDO, compared as a pointer and never
 *     followed (RdcuUstorOwnerCounts, RdcuUstorMatchStep; step 4 (c)).
 *   - Whether the match made again before the write admits it: the same
 *     PDO, the same generation of its list, still the only one
 *     (RdcuUstorAdmitted; step 6).
 *   - Whether the value read asks for a write (RdcuUstorValueWants;
 *     section 4).
 *   - The verdict over every fact of a look, in the record's order: the
 *     first fact that fails ends the look, and only RDCU_USTOR_WRITE lets
 *     the driver write (RdcuUstorVerdict).
 *
 * DDK-free: part of the pure core. C89. IRQL: any; no lock taken.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_USTOR_H
#define RDCU_USTOR_H

#include "xhci_types.h"

/* The most objects a kept list holds; a longer list is not kept. */
#define RDCU_USTOR_LIST_MAX         16UL

/* The values the facts are held to: FILE_DEVICE_DISK, BusTypeUsb, REG_DWORD,
 * the size of STORAGE_DEVICE_NUMBER, the end of STORAGE_DEVICE_DESCRIPTOR's
 * BusType field (Version, Size, four bytes, four offsets, BusType). */
#define RDCU_USTOR_DEVICE_DISK      0x00000007UL
#define RDCU_USTOR_BUS_USB          7UL
#define RDCU_USTOR_REG_DWORD        4UL
#define RDCU_USTOR_DEVNUM_BYTES     12UL
#define RDCU_USTOR_DESC_BUS_END     32UL
#define RDCU_USTOR_MAJOR            5UL

/* The verdict: RDCU_USTOR_WRITE, or the step that ended the look. */
#define RDCU_USTOR_WRITE            0UL
#define RDCU_USTOR_NOT_NT           1UL     /* step 1                     */
#define RDCU_USTOR_NO_ROUTINE       2UL     /* section 6                  */
#define RDCU_USTOR_NOT_NT5          3UL     /* step 1, PsGetVersion       */
#define RDCU_USTOR_NO_LINK          4UL     /* step 2, \SystemRoot        */
#define RDCU_USTOR_DEVNUM           5UL     /* step 2, the device number  */
#define RDCU_USTOR_DESCRIPTOR       6UL     /* step 3, the descriptor     */
#define RDCU_USTOR_NOT_USB          7UL     /* step 3, the bus            */
#define RDCU_USTOR_TARGET           8UL     /* step 4 (b)                 */
#define RDCU_USTOR_NO_MATCH         9UL     /* step 4 (c), none           */
#define RDCU_USTOR_MANY             10UL    /* step 4 (c), more than one  */
#define RDCU_USTOR_NOT_USBSTOR      11UL    /* step 5                     */
#define RDCU_USTOR_VALUE            12UL    /* section 4, read or kind    */
#define RDCU_USTOR_VALUE_ZERO       13UL    /* section 4, already 0       */
#define RDCU_USTOR_NOT_ADMITTED     14UL    /* step 6                     */

/* The facts of one look, each as the driver read it; a flag is 1 when the
 * fact holds. */
typedef struct _RDCU_USTOR_FACTS {
    ULONG Nt;               /* RdcuPlatIsNt                               */
    ULONG Routines;         /* every routine of section 6 found           */
    ULONG Major;            /* PsGetVersion's major                       */
    ULONG LinkFollowed;     /* \SystemRoot followed to a device name      */
    ULONG DevNumOk;         /* the request succeeded                      */
    ULONG DevNumBytes;      /* its answer's length                        */
    ULONG DevNumType;       /* its DeviceType                             */
    ULONG DescOk;           /* both requests succeeded                    */
    ULONG DescBytes;        /* the second answer's length                 */
    ULONG BusType;          /* its BusType                                */
    ULONG TargetOk;         /* TargetDeviceRelation's status a success    */
    ULONG TargetList;       /* a non-null DEVICE_RELATIONS                */
    ULONG TargetCount;      /* its Count                                  */
    ULONG TargetObject;     /* its one object not null                    */
    ULONG Matches;          /* step 4 (c)'s count                         */
    ULONG Usbstor;          /* the PDO's driver name is \Driver\USBSTOR   */
    ULONG ValueOk;          /* ZwQueryValueKey succeeded                  */
    ULONG ValueType;
    ULONG ValueBytes;
    ULONG Value;
    ULONG Admitted;         /* RdcuUstorAdmitted                          */
} RDCU_USTOR_FACTS;

/* One device PDO of this driver's as the match sees it, under its
 * controller's PdoListLock. Objects is the kept list (NULL when none),
 * Count its length; Self the PDO itself, Generation its list's. */
typedef struct _RDCU_USTOR_OWNER {
    ULONG Listed;
    ULONG PnpStarted;
    ULONG RemoveReceived;
    ULONG Surprised;
    ULONG Closing;
    ULONG Deleted;
    ULONG Dormant;
    ULONG Ghost;
    ULONG Generation;
    ULONG Count;
    const void * const *Objects;
    const void *Self;
} RDCU_USTOR_OWNER;

/* The match so far: how many PDOs counted, the last that did and its
 * list's generation. Cleared by RdcuUstorMatchInit. */
typedef struct _RDCU_USTOR_MATCH {
    ULONG Count;
    const void *Self;
    ULONG Generation;
} RDCU_USTOR_MATCH;

/* 1 when a relations list is kept: its request succeeded, the list is
 * not null, and its count is 1 to RDCU_USTOR_LIST_MAX. */
ULONG RdcuUstorListKept(ULONG statusOk, ULONG listNotNull, ULONG count);

/* 1 when `o` counts for `target`: live (listed, started, none of the
 * removal, stop or dormancy marks) and its kept list holds `target`. A
 * null target counts nowhere. */
ULONG RdcuUstorOwnerCounts(const RDCU_USTOR_OWNER *o, const void *target);

VOID RdcuUstorMatchInit(RDCU_USTOR_MATCH *m);

/* `o` added to the match `m` for `target`. */
VOID RdcuUstorMatchStep(RDCU_USTOR_MATCH *m, const RDCU_USTOR_OWNER *o,
                        const void *target);

/* 1 when the match made again (`again`) admits the write noted by the
 * first (`first`): one PDO each time, the same PDO, the same generation. */
ULONG RdcuUstorAdmitted(const RDCU_USTOR_MATCH *first,
                        const RDCU_USTOR_MATCH *again);

/* 1 when the value read asks for a write: read, a REG_DWORD of four
 * bytes, not 0. */
ULONG RdcuUstorValueWants(ULONG ok, ULONG type, ULONG bytes, ULONG value);

/* The verdict over the facts, in the record's order. */
ULONG RdcuUstorVerdict(const RDCU_USTOR_FACTS *f);

/* The count of controllers, under the mutex: `*counted` is the
 * controller's own flag. A successful start (`start` 1) raises the count
 * only when the flag is clear and sets it; a removal (`start` 0) lowers it
 * only when the flag is set and clears it. Answers the new count. */
ULONG RdcuUstorCountStep(ULONG count, ULONG *counted, ULONG start);

/* The image-wide state of section 4, under its mutex. At a controller's
 * start, the count already raised: 1 when a thread is to be started for
 * it, that is when none runs and the shutdown device is not made or the
 * look not done. */
ULONG RdcuUstorStartWants(ULONG threadRuns, ULONG deviceMade, ULONG lookDone);

/* At the thread's end, under the mutex, before it says it is done: 1 when
 * it is to go on instead, that is when a controller was counted since its
 * run began (`startsSince`), one is still counted, the image's unload has
 * not begun, the kernel's major is not known to be other than 5, and the
 * shutdown device is not made or the look not done. */
ULONG RdcuUstorThreadAgain(ULONG startsSince, ULONG controllers, ULONG unload,
                           ULONG otherMajor, ULONG deviceMade,
                           ULONG lookDone);

/* What follows a controller's removal, the count already lowered and the
 * thread that worked through it already ended: */
#define RDCU_USTOR_AFTER_NOTHING    0UL
#define RDCU_USTOR_AFTER_THREAD     1UL     /* a thread for another one    */
#define RDCU_USTOR_AFTER_DELETE     2UL     /* the shutdown device deleted */
ULONG RdcuUstorRemoveAfter(ULONG controllersLeft, ULONG threadRuns,
                           ULONG deviceMade, ULONG lookDone);

#endif
