/*
 * test_snap.c - the Windows append to the core's HCD region layout.
 */
#include <stddef.h>
#include "../include/xhci.h"
#include "../include/rdcu_hcdperf_snap.h"
#include "../wdm/rdcu_hcdperf.h"
#include "test_harness.h"

#define PERF_WORD(field) (2UL + offsetof(HCD_PERF, field) / sizeof(ULONG))

static ULONG perf_word(ULONG word, ULONG perfEnabled, HCD_PERF_STAGES timing)
{
    HCD_PERF perf = {0};
    struct { ULONG UxBounced; } controller = {0}, *hc = &controller;
    ULONG stageLo = 0, stageHi = 0, value;

#include "test_snap_perf.inc"
    return value;
}

static void test_timing_copy(void)
{
    HCD_PERF_STAGES timing = {0};

    timing.Urb[0].DispatchMap.Count = 31;
    timing.Urb[0].DispatchMap.SumLo = 900;
    timing.MapsInline = 42;
    timing.Crossed = 73;
    timing.PumpRetiredInline = 11;
    timing.PumpLoopStarts = 7;
    timing.PumpHandOffs = 2;
    CHECK_EQ(perf_word(HCD_PERF_SNAP_VERSION, 0, timing),
             HCD_PERF_SNAP_VERSION_2, "version is present when disabled");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_TIMING, 0, timing), 0, "off hides timing");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_TIMING, 1, timing), 31, "first timing word");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_TIMING + 1, 1, timing), 900, "timing sum");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_INLINE, 1, timing), 42, "inline grant word");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_MIGRATED, 1, timing), 73, "last released timing word");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_PUMP_RETIRED, 0, timing), 0, "off hides pump counts");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_PUMP_RETIRED, 1, timing), 11, "pump retirements");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_PUMP_LOOP, 1, timing), 7, "pump loop starts");
    CHECK_EQ(perf_word(HCD_PERF_SNAP_PUMP_HANDOFF, 1, timing), 2, "pump handoffs");
}

static void test_layout(ULONG ports)
{
    ULONG at, record, word, oldBytes, total;

    oldBytes = XhciSnapHcdHead(ports, XHCI_SNAPSHOT_HCD_PORTS_AT);
    CHECK_EQ(HCD_PERF_SNAP_SHIFT_OFFSET(oldBytes),
             1137UL * 4UL, "advertised port offset");
    CHECK_EQ(HCD_PERF_SNAP_SHIFT_OFFSET(
                XhciSnapHcdHead(ports, XHCI_SNAPSHOT_HCD_HEAD_BYTES)),
             1137UL * 4UL, "advertised header size");
    CHECK_EQ(HCD_PERF_SNAP_CORE_INDEX(1015UL), 1015UL, "last core header word");
    at = HCD_PERF_SNAP_HEAD_WORDS;
    CHECK_EQ(XhciSnapHcdLocate(ports, HCD_PERF_SNAP_CORE_INDEX(at),
                              &record, &word),
             ports ? XHCI_SNAPSHOT_HCD_IN_PORT : XHCI_SNAPSHOT_HCD_IN_COUNTERS,
             "first port or first counter after the append");
    CHECK_EQ(word, 0, "first word");
    at = HCD_PERF_SNAP_SHIFT_OFFSET(
             XhciSnapHcdHead(ports, XHCI_SNAPSHOT_HCD_COUNTERS_AT)) / 4;
    CHECK_EQ(XhciSnapHcdLocate(ports, HCD_PERF_SNAP_CORE_INDEX(at),
                              &record, &word),
             XHCI_SNAPSHOT_HCD_IN_COUNTERS, "advertised counter start");
    CHECK_EQ(word, 0, "counter offset");
    total = XhciSnapHcdWords(ports) + HCD_PERF_SNAP_WORDS;
    CHECK_EQ(XhciSnapHcdLocate(ports, HCD_PERF_SNAP_CORE_INDEX(total),
                              &record, &word),
             XHCI_SNAPSHOT_HCD_PAST_END, "shifted end");
}

int main(void)
{
    CHECK_EQ(HCD_PERF_SNAP_AT, XHCI_SNAPSHOT_HCD_HEAD_WORDS, "core boundary");
    CHECK_EQ(HCD_PERF_SNAP_ENABLED, 0, "first appended word");
    CHECK_EQ(HCD_PERF_SNAP_BOUNCED, 1, "second appended word");
    CHECK_EQ(PERF_WORD(OutLo), HCD_PERF_SNAP_OUT, "OUT byte total");
    CHECK_EQ(PERF_WORD(InLo), HCD_PERF_SNAP_IN, "IN byte total");
    CHECK_EQ(PERF_WORD(Refused), HCD_PERF_SNAP_REFUSED, "no block");
    CHECK_EQ(HCD_PERF_SNAP_MARKER, 7, "marker word");
    CHECK_EQ(HCD_PERF_SNAP_MAGIC, 0x46524548UL, "marker magic");
    CHECK_EQ(PERF_WORD(Reserved), HCD_PERF_SNAP_MARKER, "marker overlays reserve");
    CHECK_EQ(HCD_PERF_SNAP_RESERVED, 8, "first zero word");
    CHECK_EQ(HCD_PERF_SNAP_RESERVED + 2, HCD_PERF_SNAP_SERVICE, "two zero words");
    CHECK_EQ(PERF_WORD(Service), HCD_PERF_SNAP_SERVICE, "service count");
    CHECK_EQ(PERF_WORD(Discarded), HCD_PERF_SNAP_DISCARDED, "discarded");
    CHECK_EQ(PERF_WORD(Crossed), HCD_PERF_SNAP_CROSSED, "crossed");
    CHECK_EQ(HCD_PERF_SNAP_STAGE_BYTES, 16, "core staging byte pair");
    CHECK_EQ(HCD_PERF_SNAP_V1_WORDS, 18, "legacy append word count");
    CHECK_EQ(HCD_PERF_SNAP_VERSION, 18, "first new word");
    CHECK_EQ(HCD_PERF_SNAP_TIMING, 19, "timing payload");
    CHECK_EQ(HCD_PERF_SNAP_V2_WORDS, 118, "released append word count");
    CHECK_EQ(HCD_PERF_SNAP_WORDS, 121, "append word count with pump suffix");
    CHECK_EQ(HCD_PERF_SNAP_BYTES, sizeof(HCD_PERF) + 20 + sizeof(HCD_PERF_STAGES),
             "block size");
    CHECK_EQ(offsetof(HCD_PERF_STAGES, StampReads) / sizeof(ULONG),
             HCD_PERF_SNAP_STAMP_READS - HCD_PERF_SNAP_TIMING, "calibration count");
    test_timing_copy();
    test_layout(0);
    test_layout(1);
    test_layout(255);
    printf("test_snap: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
