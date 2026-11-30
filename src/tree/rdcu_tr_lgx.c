/*
 * rdcu_tr_lgx.c - the pure half of the USB Tree's reading of the log
 * export (rdcu_tr_lgx.h; design record 0064, section 9.2). No Windows
 * call; tests/host's test_trlgx links it under /Za. C89.
 *
 * The image is rdc-usb-core's export (its rdcuhost.h, RdcuLogExport) as
 * the driver's door passes it: every number a little-endian 32-bit word
 * at a 4-aligned offset, read as bytes, never through a structure, each
 * size checked against the answer before anything is read from it.
 */

#include <string.h>
#include "rdcu_tr_lgx.h"
#include "rdcu_tr_log.h"
#include "../include/rdculogx.h"
#include "../include/rdculvl.h"

#define TRX_HEADER_BYTES        64UL
#define TRX_ENTRY_BYTES         48UL
#define TRX_IDENT_WORDS         9UL

/* The identity's words (rdc-usb-core's record 0060, section 4). */
#define TRX_ID_CORE             0
#define TRX_ID_PCI_ID           2
#define TRX_ID_REV_CLASS        3
#define TRX_ID_RUNNING          4
#define TRX_ID_FAILED           5
#define TRX_ID_RUNG             6
#define TRX_ID_RUNG_READ        7
#define TRX_ID_REFUSED          8
#define TRX_NONE                0xFFFFFFFFUL

/* The export's counts, version 1 (RDCU_LOGC_*). */
#define TRX_C_RING_BYTES        0
#define TRX_C_RECORDS           1
#define TRX_C_REFUSED_LONG      2
#define TRX_C_REFUSED_BUSY      3
#define TRX_C_REFUSED_NO_RING   4
#define TRX_C_WRAPPED           5
#define TRX_C_CLEARS            6
#define TRX_C_WORDS             7

static TR_U32 trxGet(const unsigned char *b, TR_U32 o)
{
    return (TR_U32)b[o] | ((TR_U32)b[o + 1] << 8) | ((TR_U32)b[o + 2] << 16) |
           ((TR_U32)b[o + 3] << 24);
}

/* Header word i. */
static TR_U32 trxH(const unsigned char *b, int i)
{
    return trxGet(b, (TR_U32)i * 4UL);
}

int tr_lgx_parse(const unsigned char *b, size_t n, TR_LGX *x)
{
    TR_U32 at;
    TR_U32 i;

    memset(x, 0, sizeof(*x));
    if (b == NULL || n < TRX_HEADER_BYTES ||
        trxH(b, RDCU_LGX_H_MAGIC) != RDCU_LGX_MAGIC ||
        trxH(b, RDCU_LGX_H_VERSION) != RDCU_LGX_VERSION ||
        trxH(b, RDCU_LGX_H_HEADER_BYTES) != TRX_HEADER_BYTES) {
        return 0;
    }
    x->Img = b;
    x->Total = trxH(b, RDCU_LGX_H_TOTAL_BYTES);
    x->Flags = trxH(b, RDCU_LGX_H_FLAGS);
    x->Contract = trxH(b, RDCU_LGX_H_CONTRACT);
    x->Core = trxH(b, RDCU_LGX_H_CORE);
    x->ClockMs = trxH(b, RDCU_LGX_H_CLOCK_MS);
    x->Needed = trxH(b, RDCU_LGX_H_NEEDED_BYTES);
    x->Mode = trxH(b, RDCU_LGX_H_MODE);
    x->Entries = trxH(b, RDCU_LGX_H_ENTRIES);
    if (x->Flags & RDCU_LGX_F_HEADER_ONLY) {
        return -1;
    }
    if (x->Total < TRX_HEADER_BYTES) {
        return 0;
    }
    if ((size_t)x->Total > n) {
        if (x->Needed < x->Total) {
            x->Needed = x->Total;
        }
        return -1;
    }
    at = trxH(b, RDCU_LGX_H_ENTRIES_AT);
    if (trxH(b, RDCU_LGX_H_ENTRY_BYTES) != TRX_ENTRY_BYTES ||
        at < TRX_HEADER_BYTES || at > x->Total || (at & 3UL) != 0 ||
        x->Entries > (x->Total - at) / TRX_ENTRY_BYTES) {
        return 0;
    }
    for (i = 0; i < x->Entries && i < TR_LGX_MAX_ENTRIES; i++) {
        TR_U32 e = at + i * TRX_ENTRY_BYTES;
        TR_LGXE *d = &x->E[i];
        d->Kind = trxGet(b, e + RDCU_LGX_E_KIND * 4UL);
        d->Instance = trxGet(b, e + RDCU_LGX_E_INSTANCE * 4UL);
        d->Version = trxGet(b, e + RDCU_LGX_E_VERSION * 4UL);
        d->Flags = trxGet(b, e + RDCU_LGX_E_FLAGS * 4UL);
        d->Offset = trxGet(b, e + RDCU_LGX_E_OFFSET * 4UL);
        d->Bytes = trxGet(b, e + RDCU_LGX_E_BYTES * 4UL);
        d->Epoch = trxGet(b, e + RDCU_LGX_E_EPOCH * 4UL);
        d->First = trxGet(b, e + RDCU_LGX_E_FIRST * 4UL);
        d->Next = trxGet(b, e + RDCU_LGX_E_NEXT * 4UL);
        d->Lost = trxGet(b, e + RDCU_LGX_E_LOST * 4UL);
        d->Units = trxGet(b, e + RDCU_LGX_E_UNITS * 4UL);
        /* a section past the directory and inside the total; an empty
           one is inside wherever it says it is */
        d->Inside = d->Bytes == 0 ||
                    (d->Offset >= at + x->Entries * TRX_ENTRY_BYTES &&
                     d->Offset <= x->Total &&
                     d->Bytes <= x->Total - d->Offset);
    }
    x->Read = i;
    return 1;
}

TR_U32 tr_lgx_second_ask(const TR_LGX *x)
{
    TR_U32 ask;

    if (x->Needed <= TR_LGX_FIRST_BYTES) {
        return 0;
    }
    if (x->Needed > TR_LGX_MAX_BYTES - TR_LGX_ROOM_BYTES) {
        return TR_LGX_MAX_BYTES;
    }
    ask = x->Needed + TR_LGX_ROOM_BYTES;
    return ask;
}

int tr_lgx_level(TR_U32 rung)
{
    unsigned long l = RDCU_LVL_FROM_LADDER(rung);

    return l > RDCU_LVL_MAX ? -1 : (int)l;
}

const char *tr_lgx_core_name(TR_U32 core)
{
    switch (core) {
    case 1UL:
        return "xHCI";
    case 2UL:
        return "UHCI";
    case 3UL:
        return "OHCI";
    case 4UL:
        return "EHCI";
    }
    return "unknown";
}

/* One byte of driver text into t: CR dropped (t writes CR LF for LF),
 * anything outside printable ASCII as '.'. */
static void trxCh(TR_TEXT *t, unsigned char c)
{
    char s[2];

    if (c == '\r') {
        return;
    }
    s[0] = (c == '\n' || (c >= 0x20 && c <= 0x7E)) ? (char)c : '.';
    s[1] = '\0';
    tr_put(t, s);
}

static const char *trxLevelText(int l)
{
    switch (l) {
    case 0:
        return "off";
    case 1:
        return "normal";
    case 2:
        return "diagnostic";
    }
    return "not known";
}

/* Word w of a words section, or none past its size. */
static TR_U32 trxWord(const TR_LGX *x, const TR_LGXE *e, TR_U32 w)
{
    if (!e->Inside || e->Bytes / 4UL <= w) {
        return TRX_NONE;
    }
    return trxGet(x->Img, e->Offset + w * 4UL);
}

static void trxIdent(TR_TEXT *t, const TR_LGX *x, const TR_LGXE *e)
{
    TR_U32 id = trxWord(x, e, TRX_ID_PCI_ID);
    TR_U32 rc = trxWord(x, e, TRX_ID_REV_CLASS);
    TR_U32 rung = trxWord(x, e, TRX_ID_RUNG);
    TR_U32 failed = trxWord(x, e, TRX_ID_FAILED);

    tr_printf(t, "  Controller:  %s", tr_lgx_core_name(trxWord(x, e, TRX_ID_CORE)));
    if (id != TRX_NONE) {
        tr_printf(t, ", PCI %04lX:%04lX", (unsigned long)(id & 0xFFFFUL),
                  (unsigned long)(id >> 16));
    }
    if (rc != TRX_NONE) {
        tr_printf(t, " rev %02lX", (unsigned long)(rc & 0xFFUL));
    }
    tr_printf(t, ", %s\n",
              failed == 1UL ? "stopped after a failure"
              : trxWord(x, e, TRX_ID_RUNNING) == 1UL ? "running" : "not running");
    if (rung != TRX_NONE) {
        int l = tr_lgx_level(rung);
        tr_printf(t, "  Level:       %d - %s\n", l, trxLevelText(l));
        if (trxWord(x, e, TRX_ID_REFUSED) == 1UL) {
            tr_printf(t, "  The value read, %lu, was refused; the driver "
                         "applied its default.\n",
                      (unsigned long)trxWord(x, e, TRX_ID_RUNG_READ));
        }
    }
}

static void trxCounts(TR_TEXT *t, const TR_LGX *x, const TR_LGXE *e)
{
    TR_U32 ring = trxWord(x, e, TRX_C_RING_BYTES);
    TR_U32 v;

    if (ring == TRX_NONE || ring == 0) {
        return;
    }
    tr_printf(t, "  Text ring:   %lu bytes, %lu lines since the driver was "
                 "loaded\n", (unsigned long)ring,
              (unsigned long)trxWord(x, e, TRX_C_RECORDS));
    v = trxWord(x, e, TRX_C_WRAPPED);
    if (v != 0 && v != TRX_NONE) {
        tr_printf(t, "               %lu older lines given up to make room\n",
                  (unsigned long)v);
    }
    v = trxWord(x, e, TRX_C_REFUSED_LONG);
    if (v != 0 && v != TRX_NONE) {
        tr_printf(t, "               %lu lines too long to keep\n",
                  (unsigned long)v);
    }
    v = trxWord(x, e, TRX_C_REFUSED_BUSY);
    if (v != 0 && v != TRX_NONE) {
        tr_printf(t, "               %lu lines lost while the ring was busy\n",
                  (unsigned long)v);
    }
}

static void trxCounters(TR_TEXT *t, const TR_LGX *x, const TR_LGXE *e)
{
    TR_U32 n = e->Inside ? e->Bytes / 4UL : 0;
    TR_U32 i;
    TR_U32 shown = 0;

    if (n == 0) {
        return;
    }
    tr_put(t, "\n  Counters:\n");
    for (i = 0; i < n; i++) {
        TR_U32 v = trxGet(x->Img, e->Offset + i * 4UL);
        const char *name = tr_hc_name(i);
        if (v == 0) {
            continue;
        }
        if (name != NULL) {
            tr_printf(t, "    %-36s %lu\n", name, (unsigned long)v);
        } else {
            tr_printf(t, "    counter %-28lu %lu\n", (unsigned long)i,
                      (unsigned long)v);
        }
        shown++;
    }
    tr_printf(t, "    (%lu of %lu nonzero.)\n", (unsigned long)shown,
              (unsigned long)n);
}

static void trxLines(TR_TEXT *t, const TR_LGX *x, const TR_LGXE *e)
{
    TR_U32 i;

    tr_put(t, e->Kind == RDCU_LGX_K_TEXT
                  ? "\n  The driver's lines, oldest first:\n"
                  : "\n  The controller's log, oldest first:\n");
    if (e->Flags & RDCU_LGX_S_OFF) {
        tr_put(t, "  (nothing is recorded at this level)\n");
        return;
    }
    if (e->Flags & RDCU_LGX_S_BUSY) {
        tr_put(t, "  (the log was busy and could not be read: press F5)\n");
        return;
    }
    if (!e->Inside) {
        tr_put(t, "  (the driver's answer does not hold it whole: press F5)\n");
        return;
    }
    if (e->Flags & RDCU_LGX_S_EMITTED) {
        tr_put(t, "  (this build hands the log to a debugger as it goes: "
                  "only what is not\n  handed over yet is here)\n");
    }
    if (e->Flags & RDCU_LGX_S_CUT) {
        tr_put(t, "  (older lines were given up to make room)\n");
    }
    if (e->Bytes == 0) {
        tr_put(t, "  (empty)\n");
        return;
    }
    for (i = 0; i < e->Bytes; i++) {
        unsigned char c = x->Img[e->Offset + i];
        if (c == '\0') {
            break;
        }
        trxCh(t, c);
    }
    if (x->Img[e->Offset + e->Bytes - 1] != '\n') {
        tr_put(t, "\n");
    }
    if (e->Flags & RDCU_LGX_S_CUT_BY_MAX) {
        tr_put(t, "  (the oldest lines did not fit the answer)\n");
    }
}

void tr_lgx_text(TR_TEXT *t, const TR_LGX *x, const char *driver, int lines,
                 const char *sharedAt)
{
    TR_U32 i;
    TR_U32 unknown = 0;
    int haveLines = 0;

    tr_printf(t, "%s driver log\n", driver != NULL ? driver : "RDC USB");
    for (i = 0; i < x->Read; i++) {
        const TR_LGXE *e = &x->E[i];
        switch (e->Kind) {
        case RDCU_LGX_K_CTL_IDENT:
            trxIdent(t, x, e);
            break;
        case RDCU_LGX_K_COUNTS:
            trxCounts(t, x, e);
            break;
        case RDCU_LGX_K_XHCI_COUNTERS:
            trxCounters(t, x, e);
            break;
        case RDCU_LGX_K_XHCI_STATE:
            /* the level is the identity's; the rest is for RDCUDEV */
            break;
        case RDCU_LGX_K_TEXT:
        case RDCU_LGX_K_XHCI_NOTES:
            if (lines) {
                trxLines(t, x, e);
            } else {
                haveLines = 1;
            }
            break;
        default:
            unknown++;
            break;
        }
    }
    if (haveLines) {
        if (sharedAt != NULL) {
            tr_printf(t, "\n  The driver's lines are one log for all its "
                         "controllers: they are\n  shown under %s.\n",
                      sharedAt);
        } else {
            tr_put(t, "\n  The driver's lines are one log for all its "
                      "controllers.\n");
        }
    }
    if (x->Flags & RDCU_LGX_F_CUT_BY_MAX) {
        tr_put(t, "\n  (the answer was cut to fit: press F5 to read it "
                  "again)\n");
    }
    if (x->Read < x->Entries) {
        tr_printf(t, "  (%lu more sections than this tool reads)\n",
                  (unsigned long)(x->Entries - x->Read));
    }
    if (unknown != 0) {
        tr_printf(t, "  (%lu sections of a kind this tool does not read)\n",
                  (unsigned long)unknown);
    }
}
