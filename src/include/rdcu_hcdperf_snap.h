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
#define HCD_PERF_SNAP_V1_WORDS      18UL
#define HCD_PERF_SNAP_VERSION      18UL
#define HCD_PERF_SNAP_VERSION_2      2UL
#define HCD_PERF_SNAP_TIMING       19UL
#define HCD_PERF_SNAP_IU_COUNT      4UL
#define HCD_PERF_SNAP_EDGES         5UL
#define HCD_PERF_SNAP_TIME_WORDS    4UL
#define HCD_PERF_SNAP_IU_WORDS (HCD_PERF_SNAP_EDGES * HCD_PERF_SNAP_TIME_WORDS)
#define HCD_PERF_SNAP_MAP (HCD_PERF_SNAP_TIMING + HCD_PERF_SNAP_IU_COUNT * HCD_PERF_SNAP_IU_WORDS)
#define HCD_PERF_SNAP_ISR (HCD_PERF_SNAP_MAP + HCD_PERF_SNAP_TIME_WORDS)
#define HCD_PERF_SNAP_EVENTS (HCD_PERF_SNAP_ISR + HCD_PERF_SNAP_TIME_WORDS)
#define HCD_PERF_SNAP_INLINE (HCD_PERF_SNAP_EVENTS + HCD_PERF_SNAP_TIME_WORDS)
#define HCD_PERF_SNAP_DEFERRED     (HCD_PERF_SNAP_INLINE + 1UL)
#define HCD_PERF_SNAP_MAP_DPCS     (HCD_PERF_SNAP_INLINE + 2UL)
#define HCD_PERF_SNAP_STAMP_TICKS  (HCD_PERF_SNAP_INLINE + 3UL)
#define HCD_PERF_SNAP_STAMP_READS  (HCD_PERF_SNAP_INLINE + 4UL)
#define HCD_PERF_SNAP_BAD          (HCD_PERF_SNAP_INLINE + 5UL)
#define HCD_PERF_SNAP_MIGRATED     (HCD_PERF_SNAP_INLINE + 6UL)
#define HCD_PERF_SNAP_V2_WORDS (HCD_PERF_SNAP_MIGRATED + 1UL)
/* Optional suffix to v2, present when the advertised header includes it. */
#define HCD_PERF_SNAP_PUMP_RETIRED HCD_PERF_SNAP_V2_WORDS
#define HCD_PERF_SNAP_PUMP_LOOP    (HCD_PERF_SNAP_PUMP_RETIRED + 1UL)
#define HCD_PERF_SNAP_PUMP_HANDOFF (HCD_PERF_SNAP_PUMP_RETIRED + 2UL)
#define HCD_PERF_SNAP_WORDS (HCD_PERF_SNAP_PUMP_HANDOFF + 1UL)
#define HCD_PERF_SNAP_HEAD_WORDS (HCD_PERF_SNAP_AT + HCD_PERF_SNAP_WORDS)
#define HCD_PERF_SNAP_BYTES      (HCD_PERF_SNAP_WORDS * 4UL)

/* The core's header stays at its original indices. Port and counter
 * words after the Windows append use their original indices at the core. */
#define HCD_PERF_SNAP_CORE_INDEX(i) \
    ((i) < HCD_PERF_SNAP_AT ? (i) : (i) - HCD_PERF_SNAP_WORDS)
#define HCD_PERF_SNAP_SHIFT_OFFSET(bytes) ((bytes) + HCD_PERF_SNAP_BYTES)

#endif
