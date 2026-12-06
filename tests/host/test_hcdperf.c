/*
 * test_hcdperf.c - the Windows host's performance counter arithmetic,
 * registry schema and publication cadence.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../wdm/rdcu_hcdperf.h"
#include "test_harness.h"

static void test_lines(void)
{
    HCD_PERF_REPORT r;
    char text[HCD_PERF_LINE_BYTES + 1];
    char tiny[8];
    ULONG i;

    memset(&r, 0, sizeof(r));
    r.Delivery = 4;
    r.ImodRequested = 11;
    r.ImodInterval = 160;
    r.ImodReadback = 159;
    r.Perf.OutLo = r.Perf.OutHi = 0xFFFFFFFFUL;
    r.Perf.Service.Count = 2;
    r.Perf.Service.SumLo = 900;
    r.Perf.Service.Max = 500;
    for (i = 0; i < XHCI_XSTAT_BUCKETS; i++) {
        r.Xstat.Hist[i] = 100 + i;
    }
    for (i = 0; i < XHCI_XSTAT_CHUNK_BUCKETS; i++) {
        r.Xstat.ChunkHist[i] = 200 + i;
    }
    for (i = 1; i <= HCD_PERF_LINES; i++) {
        memset(text, 'x', sizeof(text));
        CHECK(HcdPerfLineName(i, text, sizeof(text)), "name fits");
        CHECK(strlen(text) == 6 && text[4] == (char)('0' + i / 10) &&
              text[5] == (char)('0' + i % 10), "Line01 through Line24");
        HcdPerfLine(&r, i, text, HCD_PERF_LINE_BYTES);
        CHECK(text[0] != 0 && text[HCD_PERF_LINE_BYTES] == 'x',
              "each line is nonempty and bounded");
    }
    memset(tiny, 'x', sizeof(tiny));
    CHECK(!HcdPerfLineName(24, tiny, 5), "short name reports truncation");
    CHECK(strcmp(tiny, "Line") == 0 && tiny[5] == 'x', "name terminates");
    CHECK(!HcdPerfLineName(25, tiny, sizeof(tiny)) && tiny[0] == 0,
          "unknown line name");
    CHECK(!HcdPerfLineName(1, NULL, 0), "zero name capacity");
    HcdPerfLine(&r, 1, NULL, 0);
    HcdPerfLine(&r, 1, tiny, 1);
    CHECK(tiny[0] == 0, "one byte fits only the terminator");
    HcdPerfLine(&r, 1, tiny, 5);
    CHECK(strcmp(tiny, "Deli") == 0 && tiny[5] == 'x', "line terminates");
    HcdPerfLine(&r, 1, text, sizeof(text));
    CHECK(strstr(text, "MSI-X") != NULL, "actual delivery names the message");
    HcdPerfLine(&r, 2, text, sizeof(text));
    CHECK(strstr(text, "11 x 250 ns = 2.75 us") != NULL &&
          strstr(text, "160 x 250 ns = 40.00 us") != NULL &&
          strstr(text, "159 x 250 ns = 39.75 us") != NULL, "three IMOD edges");
    HcdPerfLine(&r, 3, text, sizeof(text));
    CHECK(strcmp(text, "Bulk URBs <=4 KiB: 100") == 0, "first size bucket");
    HcdPerfLine(&r, 11, text, sizeof(text));
    CHECK(strcmp(text, "Bulk URBs >2 MiB: 108") == 0, "last size bucket");
    HcdPerfLine(&r, 14, text, sizeof(text));
    CHECK(strcmp(text, "Chunks per bulk URB 3-8: 202") == 0, "middle chunk bucket");
    HcdPerfLine(&r, 16, text, sizeof(text));
    CHECK(strcmp(text, "Chunks per bulk URB 17+: 204") == 0, "last chunk bucket");
    HcdPerfLine(&r, 18, text, sizeof(text));
    CHECK(strstr(text, "18446744073709551615") != NULL, "full 64-bit decimal");
    HcdPerfLine(&r, 20, text, sizeof(text));
    CHECK(strstr(text, "count=2 avg=450 max=500 TSC counts") != NULL,
          "unscaled service time");
    r.PerMs = 100000;
    HcdPerfLine(&r, 20, text, sizeof(text));
    CHECK(strstr(text, "count=2 avg=4 max=5 us") != NULL &&
          strstr(text, "Bulk piece service (submission to completion callback)") != NULL &&
          strstr(text, "the device's time to answer") != NULL &&
          strstr(text, "interrupt/DPC delay") != NULL, "scaled bulk service time");

    r.PerMs = 0;
    r.Perf.Service.Count = 0xFFFFFFFFUL;
    r.Perf.Service.SumLo = 1;
    r.Perf.Service.SumHi = 0xFFFFFFFEUL;
    r.Perf.Service.Max = 0xFFFFFFFFUL;
    HcdPerfLine(&r, 20, text, HCD_PERF_LINE_BYTES);
    CHECK(strlen(text) < HCD_PERF_LINE_BYTES - 1 &&
          strstr(text, "count=4294967295 avg=4294967295 max=4294967295 TSC counts") != NULL &&
          strstr(text, "controller and interrupt/DPC delay") != NULL,
          "longest bulk service line fits");
    r.StageLo = r.StageHi = 0xFFFFFFFFUL;
    HcdPerfLine(&r, 19, text, HCD_PERF_LINE_BYTES);
    CHECK(strcmp(text, "Core staging bytes=18446744073709551615") == 0,
          "Line19 reports core staging alone");
}

static void test_interval(void)
{
    HCD_PERF p;
    XHCI_XSTAT_STAMP from, to;
    XHCI_XSTAT clock;

    memset(&p, 0, sizeof(p));
    from.Lo = 0xFFFFFFF0UL;
    from.Hi = 5;
    from.Cpu = 3;
    to.Lo = 0x10;
    to.Hi = 6;
    to.Cpu = 3;
    p.Service.SumLo = 0xFFFFFFF0UL;
    HcdPerfInterval(&p, &from, &to);
    CHECK_EQ(p.Service.Count, 1, "same processor across low wrap");
    CHECK_EQ(p.Service.SumLo, 0x10, "sum low wrapped");
    CHECK_EQ(p.Service.SumHi, 1, "sum carried");
    CHECK_EQ(p.Service.Max, 0x20, "maximum");
    to.Cpu++;
    HcdPerfInterval(&p, &from, &to);
    CHECK_EQ(p.Crossed, 1, "crossed processors counted");
    to.Cpu = from.Cpu;
    HcdPerfInterval(&p, &to, &from);
    CHECK_EQ(p.Discarded, 1, "backwards discarded");
    to.Hi++;
    HcdPerfInterval(&p, &from, &to);
    CHECK_EQ(p.Discarded, 2, "out of range discarded");
    to.Lo = to.Hi = 0;
    HcdPerfInterval(&p, &from, &to);
    CHECK_EQ(p.Service.Count, 1, "only valid interval counted");
    CHECK_EQ(p.Discarded, 2, "unstamped is ignored");

    p.Service.Count = 0xFFFFFFFEUL;
    to.Hi = 6;
    to.Lo = 0x30;
    HcdPerfInterval(&p, &from, &to);
    CHECK_EQ(p.Service.Count, 0xFFFFFFFFUL, "last sample accepted");
    CHECK_EQ(p.Service.SumLo, 0x50, "last sample added to sum");
    CHECK_EQ(p.Service.Max, 0x40, "last sample updates maximum");
    p.Service.SumLo = 0xFFFFFFFFUL;
    to.Lo++;
    HcdPerfInterval(&p, &from, &to);
    CHECK_EQ(p.Service.Count, 0xFFFFFFFFUL, "service count saturates");
    CHECK_EQ(p.Service.SumLo, 0xFFFFFFFFUL, "sum low frozen");
    CHECK_EQ(p.Service.SumHi, 1, "sum high frozen");
    CHECK_EQ(p.Service.Max, 0x40, "maximum frozen");

    memset(&clock, 0, sizeof(clock));
    CHECK_EQ(HcdPerfPerMs(&clock), 0, "no clock pair");
    clock.TimeStartHi = clock.TimeNowHi = 1;
    clock.TimeNowLo = 10000000;
    clock.TscStartLo = 1;
    clock.TscNowLo = 100000001;
    CHECK_EQ(HcdPerfPerMs(&clock), 100000, "counts per millisecond");
    CHECK_EQ(HcdPerfUs(2147483647UL, 100000), 21474836, "scale without overflow");
    CHECK_EQ(HcdPerfDivide(0xFFFFFFFEUL, 0xFFFFFFFEUL, 0xFFFFFFFFUL),
             0xFFFFFFFFUL, "top bit in division remainder");
}

static void test_cadence(void)
{
    HCD_PERF_CADENCE c, before;
    int idle;

    memset(&c, 0, sizeof(c));
    CHECK(!HcdPerfEnabled(0, 0), "missing defaults off");
    CHECK(!HcdPerfEnabled(0, 1), "failed DWORD read leaves counters off");
    CHECK(HcdPerfEnabled(1, 1), "explicit on");
    CHECK(HcdPerfEnabled(1, 0x80000000UL), "any nonzero DWORD enables");
    CHECK(!HcdPerfEnabled(1, 0), "explicit off");
    CHECK(!HcdPerfDue(&c, 3500, 0, 0), "no traffic");
    CHECK(!HcdPerfObserve(&c, 4000, 1), "new activity");
    CHECK(!HcdPerfDue(&c, 4999, 0, 0), "active interval has a floor");
    CHECK(HcdPerfDue(&c, 5000, 0, 0), "active publication due");
    HcdPerfCommitted(&c, 5000, 0, 0);
    CHECK(!HcdPerfObserve(&c, 9000, 2), "active again");
    CHECK(!HcdPerfDue(&c, 9999, 0, 0), "active rate limited");
    CHECK(HcdPerfDue(&c, 10000, 0, 0), "second active publication due");
    HcdPerfCommitted(&c, 10000, 0, 0);

    /* Only the submission of a pending bulk IN is observed here. */
    CHECK(!HcdPerfObserve(&c, 10100, 3), "submission starts idle wait");
    CHECK(!HcdPerfObserve(&c, 12099, 3), "idle awaits full delay");
    idle = HcdPerfObserve(&c, 12100, 3);
    CHECK(idle, "pending bulk IN allows idle after two seconds");
    before = c;
    CHECK(HcdPerfDue(&c, 12100, idle, 0), "idle publication due");
    CHECK(memcmp(&c, &before, sizeof(c)) == 0, "decision consumes nothing");
    HcdPerfFailed(&c, 12100);
    CHECK(c.LastWrite == before.LastWrite && c.Changed == before.Changed &&
          c.IdleWritten == before.IdleWritten && c.Stopped == before.Stopped,
          "failed publication leaves cadence unconsumed");
    CHECK(!HcdPerfDue(&c, 13099, idle, 0), "retry awaits full spacing");
    CHECK(HcdPerfDue(&c, 13100, idle, 0), "failed idle write is retried");
    HcdPerfCommitted(&c, 13100, idle, 0);
    CHECK(!HcdPerfDue(&c, 15000, idle, 0), "successful idle write is consumed");
    HcdPerfFailed(&c, 15000);
    CHECK(HcdPerfDue(&c, 15001, idle, 1), "stop bypasses retry spacing");
    HcdPerfCommitted(&c, 15001, idle, 1);
    CHECK(!HcdPerfDue(&c, 15002, idle, 1), "after commit stop is consumed");

    memset(&c, 0, sizeof(c));
    c.LastWrite = 0xFFFFFF00UL;
    CHECK(!HcdPerfObserve(&c, 0xFFFFFF00UL, 1), "activity before wrap");
    CHECK(HcdPerfObserve(&c, 0x6D0UL, 1), "idle delay crosses wrap");
    HcdPerfFailed(&c, 0xFFFFFF00UL);
    CHECK(!HcdPerfDue(&c, 0x2E7UL, 1, 0), "retry spacing crosses wrap");
    CHECK(HcdPerfDue(&c, 0x2E8UL, 1, 0), "retry due across wrap");
}

/* Check the instrumentation gates in the staged driver sources, where the
 * kernel calls cannot be linked into the host suite. */
static void check_source(const char *path, const char *begin, const char *end,
                         const char *guard, int present, const char *what)
{
    FILE *f;
    char *source, *first, *last;
    long bytes;
    size_t got;

    f = fopen(path, "r");
    if (f == NULL) {
        CHECK(0, path);
        return;
    }
    fseek(f, 0, SEEK_END);
    bytes = ftell(f);
    rewind(f);
    source = bytes >= 0 ? (char *)malloc((size_t)bytes + 1) : NULL;
    if (source == NULL) {
        fclose(f);
        CHECK(0, path);
        return;
    }
    got = fread(source, 1, (size_t)bytes, f);
    source[got] = 0;
    first = begin ? strstr(source, begin) : source;
    last = first && end ? strstr(first, end) : NULL;
    if (last != NULL) {
        *last = 0;
    }
    CHECK(!ferror(f) && first != NULL && (end == NULL || last != NULL) &&
          (strstr(first, guard) != NULL) == present, what);
    fclose(f);
    free(source);
}

static void check_gate(const char *path, const char *guard, const char *what)
{
    check_source(path, NULL, NULL, guard, 1, what);
}

static void test_off(void)
{
    static const char io[] = "../wdm/rdcu_hcd_io.c";
    static const char ctl[] = "../wdm/rdcu_hcd_ctl.c";

    check_source("../wdm/rdcu_hcd.h", "typedef struct _HCD_URB_XFER {",
                 "} HCD_URB_XFER", "PerfSubmitted", 0, "no inline URB stamp");
    check_source(io, "static VOID hcdUxIsoCopyOut(", "\n}\n",
                 "if (measure)", 0, "no counting test in isochronous copy");
    check_source(io, "static VOID hcdUxIsoCopyOut(", "\n}\n",
                 "PerfEnabled", 0, "no perf read in isochronous copy");
    check_gate(io, "if (measure) {\n"
                   "        bytes += sizeof(XHCI_XSTAT_STAMP);\n"
                   "    }\n"
                   "    u = (PHCD_URB_XFER)HcdPoolAlloc(bytes);",
               "stamp room added only under allocation guard");
    check_gate(io, "u = hcdUxAlloc(req, urb, limit,\n"
                   "                   hc->PerfEnabled && pipeType == XHCI_PIPE_XFER_BULK &&\n"
                   "                   !req->Control && (req->Flags & HCD_IO_ISOCH) == 0);",
               "allocation guard admits only enabled bulk URBs");
    check_gate(io, "hcdUxIsoCopyOut(u, va);\n"
                   "        if (hc->PerfEnabled) {\n"
                   "            hcdUxBounceBytes(hc, 1, hcdUxIsoCopied(u));",
               "off skips separate isochronous byte count");
    check_gate(io, "if (hc->PerfEnabled) {\n"
                   "        hcdUxBounceBytes(hc, 1, actual);",
               "off skips IN byte count and controller lock");
    check_gate(io, "if (hc->PerfEnabled && (u->Bounce == NULL || "
                   "pages > u->PageRoom ||\n"
                   "                               u->Piece > u->BounceBytes)) {\n"
                   "            (VOID)InterlockedIncrement((PLONG)&hc->Perf.Refused);",
               "off skips refused count");
    check_gate(io, "if (hc->PerfEnabled) {\n"
                   "            if (u->X.Xfer.Direction == RDCU_DIR_OUT) {\n"
                   "                hcdUxBounceBytes(hc, 0, u->Piece);\n"
                   "            }\n"
                   "            (VOID)InterlockedIncrement((PLONG)&hc->UxBounced);",
               "off skips OUT byte count and bounced piece count");
    check_gate(io, "if (hc->PerfEnabled && u->PipeType == XHCI_PIPE_XFER_BULK &&\n"
                   "            !u->Control && !u->Isoch) {\n"
                   "            (VOID)InterlockedIncrement((PLONG)&hc->PerfActivity);\n"
                   "            HcdTscStamp(hcdUxStamp(u));",
               "only measured bulk pieces get a submission stamp");
    check_gate(io, "if (hc->PerfEnabled && u->PipeType == XHCI_PIPE_XFER_BULK &&\n"
                   "        !u->Control && !u->Isoch) {\n"
                   "        HcdTscStamp(&ended);\n"
                   "        stamp = &ended;",
               "only measured bulk pieces get a completion stamp");
    check_gate(ctl, "if (!hc->PerfEnabled) {\n"
                    "        hcdPerfClearSeq(hc);\n"
                    "        return;\n"
                    "    }\n"
                    "    hc->PerfCadence.LastWrite = RdcuSvcClockMs();",
               "off clears stale sequence and skips the start clock read");
    check_gate(ctl, "&value) == XHCI_REG_TAKEN && value != 0) {\n"
                    "        value = 0;\n"
                    "        (VOID)hcdPerfSetValue(key, L\"HcdPerfSeq\", REG_DWORD, &value,",
               "off clears only an existing nonzero sequence");
    check_gate(ctl, "if (hc->PerfEnabled) {\n"
                    "            hcdPerfPublish(hc, 0);\n",
               "off skips publishing and its clock, locks and writes");
    check_gate(ctl, "publish = hc->PerfEnabled && hc->Core->ThreadRunning;\n"
                    "    hcdThreadStop(hc);",
               "stop publishes only on the pass that joins the worker");
    check_gate(ctl, "if (publish) {\n"
                    "        hcdPerfPublish(hc, 1);\n"
                    "    }",
               "the stop's publication is gated by that pass");
    check_gate(ctl, "status = hcdPerfSetValue(key, L\"HcdPerfSeq\", REG_DWORD, &hc->PerfSeq,\n"
                    "                                 sizeof(hc->PerfSeq));\n"
                    "    }\n"
                    "    (VOID)ZwClose(key);\n"
                    "    now = RdcuSvcClockMs();\n"
                    "    if (NT_SUCCESS(status)) {\n"
                    "        HcdPerfCommitted",
               "final sequence write must succeed to commit cadence");
}

int main(void)
{
    test_lines();
    test_interval();
    test_cadence();
    test_off();
    printf("test_hcdperf: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
