/*
 * rdcu_hcdperf.h - the Windows host's performance counters and registry lines.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef RDCU_HCDPERF_H
#define RDCU_HCDPERF_H

#include "xhci_xstat.h"

#define HCD_PERF_VERSION 1UL
#define HCD_PERF_LINES 24UL
#define HCD_PERF_LINE_BYTES 224

typedef struct _HCD_PERF {
    ULONG OutLo, OutHi;
    ULONG InLo, InHi;
    volatile ULONG Refused;
    ULONG Reserved[3];
    /* The transfer lock protects these completion readings. */
    XHCI_XSTAT_TIME Service;
    ULONG Discarded, Crossed;
} HCD_PERF;

typedef struct _HCD_PERF_CADENCE {
    ULONG LastActivity, LastWrite, Seen;
    ULONG Active, Changed, IdleWritten, Stopped;
    ULONG LastFailure, Retry;
} HCD_PERF_CADENCE;

typedef struct _HCD_PERF_REPORT {
    HCD_PERF Perf;
    ULONG Bounced, Mode, Delivery, Reason, MsiMessages, MsiCapability;
    ULONG ImodRequested, ImodInterval, ImodReadback, ImodStatus;
    ULONG Promoted, Pipelined, Tds, BigTds, TdMaxTrbs;
    ULONG Td256, Td257, Td512, Td513;
    ULONG StageLo, StageHi, PerMs;
    XHCI_XSTAT Xstat;
} HCD_PERF_REPORT;

/* Pure helpers. IRQL: any; callers serialize changes to shared counters. */
static int HcdPerfEnabled(int found, ULONG value)
{
    return found && value != 0;
}

/* The worker observes activity on a periodic pass, even with no events. */
static int HcdPerfObserve(HCD_PERF_CADENCE *c, ULONG now, ULONG activity)
{
    if (activity != c->Seen) {
        c->Seen = activity;
        c->LastActivity = now;
        c->Active = 1;
        c->Changed = 1;
        c->IdleWritten = 0;
    }
    return c->Active && now - c->LastActivity >= 2000UL;
}

static int HcdPerfDue(const HCD_PERF_CADENCE *c, ULONG now, int idle, int stop)
{
    if (c->Stopped) {
        return 0;
    }
    if (stop) {
        return 1;
    }
    if (!c->Active || (c->Retry && now - c->LastFailure < 1000UL)) {
        return 0;
    }
    return idle ? !c->IdleWritten : c->Changed && now - c->LastWrite >= 5000UL;
}

static void HcdPerfFailed(HCD_PERF_CADENCE *c, ULONG now)
{
    c->LastFailure = now;
    c->Retry = 1;
}

static void HcdPerfCommitted(HCD_PERF_CADENCE *c, ULONG now, int idle, int stop)
{
    c->LastWrite = now;
    c->Changed = 0;
    c->IdleWritten = idle;
    c->Stopped = stop;
    c->Retry = 0;
}

static void HcdPerfAdd64(ULONG *lo, ULONG *hi, ULONG value)
{
    *lo += value;
    if (*lo < value) {
        (*hi)++;
    }
}

/* The same stamp rules as XhciXstatInterval. Freeze the accepted samples
 * together at the count's limit so the sum still describes that count. */
static void HcdPerfInterval(HCD_PERF *p, const XHCI_XSTAT_STAMP *from,
                            const XHCI_XSTAT_STAMP *to)
{
    ULONG lo, hi;

    if ((from->Lo | from->Hi) == 0 || (to->Lo | to->Hi) == 0) {
        return;
    }
    if (from->Cpu != to->Cpu) {
        p->Crossed++;
        return;
    }
    lo = to->Lo - from->Lo;
    hi = to->Hi - from->Hi - (to->Lo < from->Lo);
    if (hi != 0 || lo > XHCI_XSTAT_INTERVAL_MAX) {
        p->Discarded++;
        return;
    }
    if (p->Service.Count == 0xFFFFFFFFUL) {
        return;
    }
    p->Service.Count++;
    HcdPerfAdd64(&p->Service.SumLo, &p->Service.SumHi, lo);
    if (lo > p->Service.Max) {
        p->Service.Max = lo;
    }
}

/* A quotient bounded to a ULONG, without a compiler's 64-bit helper. */
static ULONG HcdPerfDivide(ULONG lo, ULONG hi, ULONG div)
{
    ULONG q, i, carry;

    if (hi >= div) {
        return 0xFFFFFFFFUL;
    }
    q = 0;
    for (i = 0; i < 32; i++) {
        carry = hi >> 31;
        hi = (hi << 1) | (lo >> 31);
        lo <<= 1;
        q <<= 1;
        if (carry || hi >= div) {
            hi -= div;
            q |= 1;
        }
    }
    return q;
}

static ULONG HcdPerfPerMs(const XHCI_XSTAT *s)
{
    ULONG lo, hi, ms;

    lo = s->TimeNowLo - s->TimeStartLo;
    hi = s->TimeNowHi - s->TimeStartHi - (s->TimeNowLo < s->TimeStartLo);
    ms = HcdPerfDivide(lo, hi, 10000UL);
    if (!s->TimeStartHi || (s->TscStartHi | s->TscStartLo) == 0 ||
        ms < 1000UL || ms == 0xFFFFFFFFUL) {
        return 0;
    }
    lo = s->TscNowLo - s->TscStartLo;
    hi = s->TscNowHi - s->TscStartHi - (s->TscNowLo < s->TscStartLo);
    return hi < ms ? HcdPerfDivide(lo, hi, ms) : 0;
}

static ULONG HcdPerfUs(ULONG ticks, ULONG perMs)
{
    ULONG low, high, lo;

    low = (ticks & 0xFFFFUL) * 1000UL;
    high = (ticks >> 16) * 1000UL;
    lo = low + (high << 16);
    return HcdPerfDivide(lo, (high >> 16) + (lo < low), perMs);
}

typedef struct _HCD_PERF_WRITER {
    char *At, *End;
} HCD_PERF_WRITER;

static void HcdPerfText(HCD_PERF_WRITER *w, const char *s)
{
    while (*s != 0 && w->At != w->End) {
        *w->At++ = *s++;
    }
    *w->At = 0;
}

static void HcdPerfNumber(HCD_PERF_WRITER *w, ULONG lo, ULONG hi)
{
    char digits[21];
    ULONG a, b, q, rem;
    char *s;

    s = digits + sizeof(digits) - 1;
    *s = 0;
    do {
        q = hi / 10UL;
        rem = hi % 10UL;
        a = (rem << 16) | (lo >> 16);
        b = ((a % 10UL) << 16) | (lo & 0xFFFFUL);
        *--s = (char)('0' + b % 10UL);
        lo = ((a / 10UL) << 16) | (b / 10UL);
        hi = q;
    } while (hi != 0 || lo != 0);
    HcdPerfText(w, s);
}

static void HcdPerfField(HCD_PERF_WRITER *w, const char *key, ULONG value)
{
    HcdPerfText(w, key);
    HcdPerfNumber(w, value, 0);
}

static void HcdPerfImod(HCD_PERF_WRITER *w, const char *key, ULONG units)
{
    static const char *const fraction[] = { ".00", ".25", ".50", ".75" };

    HcdPerfField(w, key, units);
    HcdPerfField(w, " x 250 ns = ", units / 4UL);
    HcdPerfText(w, fraction[units % 4UL]);
    HcdPerfText(w, " us");
}

static void HcdPerfTime(HCD_PERF_WRITER *w, const char *name,
                        const XHCI_XSTAT_TIME *t, ULONG perMs)
{
    ULONG avg, max;

    avg = t->Count == 0 ? 0 : HcdPerfDivide(t->SumLo, t->SumHi, t->Count);
    max = t->Max;
    if (perMs != 0) {
        avg = HcdPerfUs(avg, perMs);
        max = HcdPerfUs(max, perMs);
    }
    HcdPerfText(w, name);
    HcdPerfField(w, ": count=", t->Count);
    HcdPerfField(w, " avg=", avg);
    HcdPerfField(w, " max=", max);
    HcdPerfText(w, perMs ? " us" : " TSC counts");
}

static int HcdPerfLineName(ULONG line, char *out, ULONG cap)
{
    HCD_PERF_WRITER w;
    char digits[3];

    if (cap == 0) {
        return 0;
    }
    *out = 0;
    if (line == 0 || line > HCD_PERF_LINES) {
        return 0;
    }
    w.At = out;
    w.End = out + cap - 1;
    digits[0] = (char)('0' + line / 10UL);
    digits[1] = (char)('0' + line % 10UL);
    digits[2] = 0;
    HcdPerfText(&w, "Line");
    HcdPerfText(&w, digits);
    return cap >= 7;
}

/* The line numbers map directly to the core's exported histogram buckets. */
static void HcdPerfLine(const HCD_PERF_REPORT *r, ULONG line, char *out,
                        ULONG cap)
{
    static const char *const size[] = {
        "<=4 KiB", ">4 to 16 KiB", ">16 to 64 KiB", ">64 to 128 KiB",
        ">128 to 256 KiB", ">256 to 512 KiB", ">512 KiB to 1 MiB",
        ">1 to 2 MiB", ">2 MiB"
    };
    static const char *const chunks[] = { "1", "2", "3-8", "9-16", "17+" };
    static const char *const delivery[] = {
        "none", "line interrupt", "polled", "MSI", "MSI-X",
        "message interrupt (capability unread)"
    };
    HCD_PERF_WRITER w;
    ULONG i;

    if (cap == 0) {
        return;
    }
    w.At = out;
    w.End = out + cap - 1;
    *out = 0;
    if (line >= 3 && line <= 11) {
        i = line - 3;
        HcdPerfText(&w, "Bulk URBs ");
        HcdPerfText(&w, size[i]);
        HcdPerfField(&w, ": ", r->Xstat.Hist[i]);
        return;
    }
    if (line >= 12 && line <= 16) {
        i = line - 12;
        HcdPerfText(&w, "Chunks per bulk URB ");
        HcdPerfText(&w, chunks[i]);
        HcdPerfField(&w, ": ", r->Xstat.ChunkHist[i]);
        return;
    }
    switch (line) {
    case 1:
        HcdPerfText(&w, "Delivery in effect: ");
        HcdPerfText(&w, r->Delivery < sizeof(delivery) / sizeof(delivery[0])
                             ? delivery[r->Delivery] : "unknown");
        HcdPerfField(&w, "; interrupt mode=", r->Mode);
        HcdPerfField(&w, " reason=", r->Reason);
        HcdPerfField(&w, " messages=", r->MsiMessages);
        HcdPerfField(&w, " capability=", r->MsiCapability);
        break;
    case 2:
        HcdPerfImod(&w, "IMOD requested ", r->ImodRequested);
        HcdPerfImod(&w, "; programmed ", r->ImodInterval);
        HcdPerfImod(&w, "; read back ", r->ImodReadback);
        HcdPerfField(&w, "; read status=", r->ImodStatus);
        break;
    case 17:
        HcdPerfField(&w, "Wide TDs=", r->Tds);
        HcdPerfField(&w, " promoted URBs=", r->Promoted);
        if (r->Promoted != 0) {
            HcdPerfField(&w, " mean wide TDs per promoted URB=",
                         r->Tds / r->Promoted);
        }
        HcdPerfField(&w, " URBs with two TDs outstanding=", r->Pipelined);
        HcdPerfField(&w, " big-ring TDs=", r->BigTds);
        HcdPerfField(&w, " max data TRBs per TD=", r->TdMaxTrbs);
        break;
    case 18:
        HcdPerfField(&w, "Bounce pieces=", r->Bounced);
        HcdPerfText(&w, " OUT bytes=");
        HcdPerfNumber(&w, r->Perf.OutLo, r->Perf.OutHi);
        HcdPerfText(&w, " IN bytes=");
        HcdPerfNumber(&w, r->Perf.InLo, r->Perf.InHi);
        HcdPerfField(&w, " no block=", r->Perf.Refused);
        break;
    case 19:
        HcdPerfText(&w, "Core staging bytes=");
        HcdPerfNumber(&w, r->StageLo, r->StageHi);
        break;
    case 20:
        HcdPerfTime(&w, "Bulk piece service (submission to completion callback)",
                    &r->Perf.Service, r->PerMs);
        HcdPerfText(&w, "; includes the device's time to answer, core chunks, "
                        "doorbell, controller and interrupt/DPC delay");
        break;
    case 21:
        HcdPerfTime(&w, "Chunk gap (retirement to publication)",
                    &r->Xstat.Gap, r->PerMs);
        HcdPerfText(&w, "; ");
        HcdPerfTime(&w, "Ring empty", &r->Xstat.Empty, r->PerMs);
        break;
    case 22:
        HcdPerfTime(&w, "Publication cost", &r->Xstat.Publish, r->PerMs);
        HcdPerfText(&w, "; ");
        HcdPerfTime(&w, "Completion pass cost", &r->Xstat.Complete, r->PerMs);
        break;
    case 23:
        HcdPerfField(&w, "HCD discarded=", r->Perf.Discarded);
        HcdPerfField(&w, " crossed processors=", r->Perf.Crossed);
        HcdPerfField(&w, "; XSTAT discarded=", r->Xstat.Discarded);
        HcdPerfField(&w, " crossed processors=", r->Xstat.Crossed);
        break;
    case 24:
        HcdPerfField(&w, "TDs with 256 data TRBs=", r->Td256);
        HcdPerfField(&w, " 257=", r->Td257);
        HcdPerfField(&w, " 512=", r->Td512);
        HcdPerfField(&w, " 513=", r->Td513);
        break;
    }
}

#endif
