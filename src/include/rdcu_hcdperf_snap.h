/*
 * rdcu_hcdperf_snap.h - appended Windows HCD snapshot words.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_HCDPERF_SNAP_H
#define RDCU_HCDPERF_SNAP_H

#define HCD_PERF_SNAP_MAGIC  0x46524548UL

#define HCD_PERF_SNAP_AT          1016UL
#define HCD_PERF_SNAP_ENABLED        0UL
#define HCD_PERF_SNAP_BOUNCED        1UL
#define HCD_PERF_SNAP_OUT            2UL /* Lo, Hi */
#define HCD_PERF_SNAP_IN             4UL /* Lo, Hi */
#define HCD_PERF_SNAP_REFUSED        6UL
#define HCD_PERF_SNAP_MARKER         7UL
#define HCD_PERF_SNAP_RESERVED       8UL /* two zero words */
#define HCD_PERF_SNAP_SERVICE       10UL /* count, sum Lo, sum Hi, max */
#define HCD_PERF_SNAP_DISCARDED     14UL
#define HCD_PERF_SNAP_CROSSED       15UL
#define HCD_PERF_SNAP_STAGE_BYTES  16UL /* core staging copies: Lo, Hi */
#define HCD_PERF_SNAP_WORDS         18UL
#define HCD_PERF_SNAP_HEAD_WORDS (HCD_PERF_SNAP_AT + HCD_PERF_SNAP_WORDS)
#define HCD_PERF_SNAP_BYTES      (HCD_PERF_SNAP_WORDS * 4UL)

/* The core's header stays at its original indices. Port and counter
 * words after the Windows append use their original indices at the core. */
#define HCD_PERF_SNAP_CORE_INDEX(i) \
    ((i) < HCD_PERF_SNAP_AT ? (i) : (i) - HCD_PERF_SNAP_WORDS)
#define HCD_PERF_SNAP_SHIFT_OFFSET(bytes) ((bytes) + HCD_PERF_SNAP_BYTES)

#endif
