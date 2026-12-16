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
#include "../include/rdcu_sfr.h"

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

void tr_lgx_shared_text(TR_TEXT *t, const char *sharedAt)
{
    if (sharedAt != NULL) {
        tr_printf(t, "\n  The driver's lines are one log for all its "
                     "controllers: they are\n  shown under %s.\n", sharedAt);
    } else {
        tr_put(t, "\n  The driver's lines are one log for all its controllers.\n"
                  "  They are shown under an earlier controller.\n");
    }
}

int tr_lgx_text(TR_TEXT *t, const TR_LGX *x, const char *driver, int lines,
                 const char *sharedAt)
{
    TR_U32 i;
    TR_U32 unknown = 0;
    int wroteBody = 0;
    int cutByMax = (x->Flags & RDCU_LGX_F_CUT_BY_MAX) != 0;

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
                cutByMax |= (e->Flags & RDCU_LGX_S_CUT_BY_MAX) != 0;
                if (e->Inside && !(e->Flags & (RDCU_LGX_S_OFF | RDCU_LGX_S_BUSY))) {
                    wroteBody = 1;
                }
            }
            break;
        default:
            unknown++;
            break;
        }
    }
    if (!lines) {
        tr_lgx_shared_text(t, sharedAt);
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
    return wroteBody && !t->Overflow && !cutByMax;
}

/* ------------------------------------------------------------------------ */
/* The start-failure record (design record 0261)                            */
/* ------------------------------------------------------------------------ */

int tr_sfr_parse(const unsigned char *b, size_t n, TR_SFR *s)
{
    TR_U32 i;

    memset(s, 0, sizeof(*s));
    /* A later version keeps version 1's fields at their offsets and may
     * grow (rdcu_sfr.h), so it is read by them; its length word must lie
     * within the value. */
    if (b == NULL || n < RDCU_SFR_BYTES ||
        trxGet(b, RDCU_SFR_O_MAGIC) != RDCU_SFR_MAGIC ||
        trxGet(b, RDCU_SFR_O_VERSION) == 0 ||
        trxGet(b, RDCU_SFR_O_BYTES) < RDCU_SFR_BYTES ||
        trxGet(b, RDCU_SFR_O_BYTES) > n) {
        return 0;
    }
    s->Version = trxGet(b, RDCU_SFR_O_VERSION);
    s->Driver = trxGet(b, RDCU_SFR_O_DRIVER);
    s->DriverVer = trxGet(b, RDCU_SFR_O_DRIVER_VER);
    s->Step = trxGet(b, RDCU_SFR_O_STEP);
    s->Status = trxGet(b, RDCU_SFR_O_STATUS);
    s->Detail = trxGet(b, RDCU_SFR_O_DETAIL);
    s->Detail2 = trxGet(b, RDCU_SFR_O_DETAIL2);
    s->BarLow = trxGet(b, RDCU_SFR_O_BAR_LOW);
    s->BarHigh = trxGet(b, RDCU_SFR_O_BAR_HIGH);
    s->BarLength = trxGet(b, RDCU_SFR_O_BAR_LENGTH);
    s->IntLevel = trxGet(b, RDCU_SFR_O_INT_LEVEL);
    s->IntVector = trxGet(b, RDCU_SFR_O_INT_VECTOR);
    s->Flags = trxGet(b, RDCU_SFR_O_FLAGS);
    s->Attempt = trxGet(b, RDCU_SFR_O_ATTEMPT);
    /* The text as far as its NUL, printable ASCII alone. */
    for (i = 0; i < RDCU_SFR_TEXT_BYTES && i < sizeof(s->Text) - 1; i++) {
        unsigned char c = b[RDCU_SFR_O_TEXT + i];
        if (c == 0) {
            break;
        }
        s->Text[i] = (c >= 0x20 && c < 0x7F) ? (char)c : '?';
    }
    s->Text[i] = '\0';
    return 1;
}

int tr_sfr_failed(const TR_SFR *s)
{
    return s->Step != RDCU_SFR_STEP_NONE;
}

const char *tr_sfr_step_words(TR_U32 step)
{
    switch (step) {
    case RDCU_SFR_STEP_LOWER:
        return "Windows' bus driver refused to start the controller";
    case RDCU_SFR_STEP_REFUSED:
        return "the driver refused the start before it used the controller";
    case RDCU_SFR_STEP_RES_NONE:
        return "Windows gave the controller no resources";
    case RDCU_SFR_STEP_RES_NO_MEMORY:
        return "Windows gave the controller no register window the driver "
               "can use";
    case RDCU_SFR_STEP_RES_NO_INT:
        return "Windows gave the controller no interrupt the driver can use";
    case RDCU_SFR_STEP_DELIVERY:
        return "the interrupt delivery the settings ask for was refused";
    case RDCU_SFR_STEP_MAP:
        return "the controller's registers could not be mapped";
    case RDCU_SFR_STEP_DMA:
        return "no DMA memory could be had for the controller";
    case RDCU_SFR_STEP_CONNECT:
        return "the controller's interrupt could not be connected";
    case RDCU_SFR_STEP_HANDOFF:
        return "the BIOS did not hand the controller over";
    case RDCU_SFR_STEP_HALT_RESET:
        return "the controller did not halt or reset";
    case RDCU_SFR_STEP_CAPS:
        return "the controller's capabilities or version were refused";
    case RDCU_SFR_STEP_CONTROLLER:
        return "the controller's initialisation failed";
    case RDCU_SFR_STEP_OTHER:
        return "another step of the start failed";
    default:
        return NULL;
    }
}

/* RDCU_SFR_STEP_OTHER's place. */
static const char *trsAt(TR_U32 at)
{
    switch (at) {
    case RDCU_SFR_AT_THREAD:
        return "the controller's thread was not started";
    case RDCU_SFR_AT_NOOP:
        return "interrupt mode 4's first interrupt did not come";
    case RDCU_SFR_AT_TEST:
        return "the test build's RdcUsbQemuStartFailLate";
    case RDCU_SFR_AT_SLOTS:
        return "more controllers than the driver serves";
    case RDCU_SFR_AT_BUSY:
        return "the driver was busy and the start timed out";
    case RDCU_SFR_AT_PCI:
        return "the controller's PCI function was not found";
    case RDCU_SFR_AT_STATE:
        return "no memory for the controller's state";
    default:
        return NULL;
    }
}

void tr_sfr_text(TR_TEXT *t, const TR_SFR *s)
{
    const char *w;
    const char *at;
    int xhci = s->Driver == RDCU_SFR_DRV_XHCI;

    if (!tr_sfr_failed(s)) {
        tr_put(t, "  Start failure: none; the last start succeeded.\n");
        return;
    }
    w = tr_sfr_step_words(s->Step);
    tr_printf(t, "  Start failure: %s.\n",
              w != NULL ? w : (s->Text[0] != '\0' ? s->Text : "a step this "
                                                         "tool does not know"));
    tr_printf(t, "  Status:        0x%08lX\n", (unsigned long)s->Status);
    switch (s->Step) {
    case RDCU_SFR_STEP_REFUSED:
        if (s->Detail == 0xFFFFFFFFUL) {
            tr_put(t, "  Detail:        the controller was already started, "
                      "or its map pump was quarantined\n");
        } else {
            tr_printf(t, "  Detail:        WINUSB's NT driver check, verdict "
                         "0x%08lX\n", (unsigned long)s->Detail);
        }
        break;
    case RDCU_SFR_STEP_HANDOFF:
    case RDCU_SFR_STEP_HALT_RESET:
    case RDCU_SFR_STEP_CAPS:
    case RDCU_SFR_STEP_CONTROLLER:
        if (xhci) {
            tr_printf(t, "  Detail:        initialisation step %lu, code %lu\n",
                      (unsigned long)s->Detail, (unsigned long)s->Detail2);
        } else {
            tr_printf(t, "  Detail:        code %ld\n", (long)(int)s->Detail);
        }
        break;
    case RDCU_SFR_STEP_RES_NO_MEMORY:
        if (!xhci && s->Detail != 0) {
            at = s->Detail == RDCU_SFR_EHCI_PICK_NONE
                     ? "neither memory nor ports were given"
                 : s->Detail == RDCU_SFR_EHCI_PICK_HIGH
                     ? "the memory window is at 0 or above 4 GB"
                 : s->Detail == RDCU_SFR_EHCI_PICK_PORT_XLATE
                     ? "the ports are not translated to themselves"
                 : s->Detail == RDCU_SFR_EHCI_PICK_PORT_RANGE
                     ? "the ports lie outside 1 to FFFFh"
                     : NULL;
            if (at != NULL) {
                tr_printf(t, "  Detail:        %s\n", at);
            } else {
                tr_printf(t, "  Detail:        window check %lu\n",
                          (unsigned long)s->Detail);
            }
        }
        break;
    case RDCU_SFR_STEP_OTHER:
        at = trsAt(s->Detail);
        if (at != NULL) {
            tr_printf(t, "  Detail:        %s\n", at);
        }
        break;
    default:
        break;
    }
    if (s->Flags & RDCU_SFR_F_MEMORY) {
        if ((s->Flags & RDCU_SFR_F_PORTS) && s->BarHigh != 0) {
            /* a port above 32 bits is itself what refused it */
            tr_printf(t, "  Registers:     I/O ports at %08lX%08lXh, %lu bytes\n",
                      (unsigned long)s->BarHigh, (unsigned long)s->BarLow,
                      (unsigned long)s->BarLength);
        } else if (s->Flags & RDCU_SFR_F_PORTS) {
            tr_printf(t, "  Registers:     I/O ports at %04lXh, %lu bytes\n",
                      (unsigned long)s->BarLow, (unsigned long)s->BarLength);
        } else {
            tr_printf(t, "  Registers:     memory at %08lX%08lXh, %lu bytes\n",
                      (unsigned long)s->BarHigh, (unsigned long)s->BarLow,
                      (unsigned long)s->BarLength);
        }
    } else if (s->Step != RDCU_SFR_STEP_LOWER &&
               s->Step != RDCU_SFR_STEP_REFUSED) {
        tr_put(t, "  Registers:     none given\n");
    }
    if (xhci || s->Driver == RDCU_SFR_DRV_EHCI) {
        if ((s->Flags & RDCU_SFR_F_INTERRUPT) &&
            (s->Flags & RDCU_SFR_F_MESSAGE)) {
            tr_printf(t, "  Interrupt:     message-signalled, %lu message%s, "
                         "vector %lu\n",
                      (unsigned long)s->IntLevel, s->IntLevel == 1 ? "" : "s",
                      (unsigned long)s->IntVector);
        } else if (s->Flags & RDCU_SFR_F_INTERRUPT) {
            tr_printf(t, "  Interrupt:     line, level %lu, vector %lu\n",
                      (unsigned long)s->IntLevel, (unsigned long)s->IntVector);
        } else if (xhci && s->Step != RDCU_SFR_STEP_LOWER &&
                   s->Step != RDCU_SFR_STEP_REFUSED &&
                   s->Step != RDCU_SFR_STEP_RES_NONE &&
                   s->Step != RDCU_SFR_STEP_RES_NO_MEMORY) {
            tr_put(t, "  Interrupt:     none given\n");
        }
    }
    tr_printf(t, "  Driver:        %s %lu.%lu.%lu.%lu%s\n",
              xhci ? "rdcuxhci"
              : s->Driver == RDCU_SFR_DRV_EHCI ? "rdcuehci" : "unknown",
              (unsigned long)((s->DriverVer >> 24) & 0xFFUL),
              (unsigned long)((s->DriverVer >> 16) & 0xFFUL),
              (unsigned long)((s->DriverVer >> 8) & 0xFFUL),
              (unsigned long)(s->DriverVer & 0xFFUL),
              (s->Flags & RDCU_SFR_F_TEST) ? " (test build)" : "");
    if (s->Attempt > 1) {
        tr_printf(t, "  Failed starts: %lu in a row\n", (unsigned long)s->Attempt);
    }
}

/* ---- the report's collection (design record 0262) ------------- */

int tr_down_controller_match(int controllerNode, const char *controllerKey,
                             int node, const char *nodeKey)
{
    return controllerNode == node || tr_eq(controllerKey, nodeKey);
}

void tr_col_log_tail(TR_U32 size, TR_U32 sizeHigh, TR_U32 *offset,
                     TR_U32 *offsetHigh, TR_U32 *length)
{
    *length = sizeHigh != 0 || size > COL_LOG_TAIL ? COL_LOG_TAIL : size;
    *offset = (size - *length) & 0xFFFFFFFFUL;
    *offsetHigh = sizeHigh - (size < *length);
}

int tr_col_log_read_ok(int readOk, TR_U32 expected, TR_U32 got)
{
    return readOk && expected == got;
}

int tr_col_same_path(const char *dest, const char *source)
{
    return dest[0] != '\0' && tr_eq(dest, source);
}

int tr_col_can_overwrite(int existed, TR_COL_IDENTITY identity)
{
    return identity != TR_COL_ALIAS && (!existed || identity == TR_COL_DISTINCT);
}

int tr_col_shared_log(int sharedWritten, int readOk)
{
    if (sharedWritten) {
        return TR_COL_LOG_REFERENCE;
    }
    return readOk ? TR_COL_LOG_BODY : TR_COL_LOG_NONE;
}

void tr_col_entry_written(int *allOk, int *sharedAt, int entrySharedAt,
                          int written, int cut)
{
    if (!written) {
        *allOk = 0;
    } else if (!cut) {
        *sharedAt = entrySharedAt;
    }
}

int tr_col_snap_output_owned(int rc, int tracked)
{
    return rc != -2 || !tracked;
}

int tr_col_walk_state(int count, int bad)
{
    if (bad != 0) {
        return TR_COL_WALK_PARTIAL;
    }
    return count > 0 ? TR_COL_WALK_COMPLETE : TR_COL_WALK_FAILED;
}

/* Cap the next wait at a poll interval or the remaining time. */
TR_U32 tr_col_wait_ms(TR_U32 elapsedMs, TR_U32 limitMs, TR_U32 stepMs)
{
    TR_U32 left = elapsedMs < limitMs ? limitMs - elapsedMs : 0;

    return left < stepMs ? left : stepMs;
}

int tr_col_root_file(const char *sysDir, const char *name, char *out,
                     size_t cap)
{
    char c;

    if (sysDir == NULL || name == NULL || cap == 0) {
        return 0;
    }
    c = sysDir[0];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) ||
        sysDir[1] != ':' || sysDir[2] != '\\' || 3 + strlen(name) + 1 > cap) {
        out[0] = '\0';
        return 0;
    }
    out[0] = c;
    out[1] = ':';
    out[2] = '\\';
    strcpy(out + 3, name);
    return 1;
}

int tr_col_end(TR_TEXT *t, const int ok[TR_COL_PART_COUNT])
{
    static const char * const part[TR_COL_PART_COUNT] = {
        "head", "USB host controllers", "Setup log", "device tree", "end"
    };
    int whole = 1;
    int i;

    tr_put(t, "\n" TR_COL_HEADING_END);
    for (i = 0; i < TR_COL_PART_COUNT; i++) {
        if (!ok[i]) {
            tr_put(t, whole ? " Incomplete: " : ", ");
            tr_put(t, part[i]);
            whole = 0;
        }
    }
    tr_put(t, whole ? "\n" : ".\n");
    return whole;
}

static int col_line_is(const char *line, size_t len, const char *heading)
{
    return len == strlen(heading) && memcmp(line, heading, len) == 0;
}

static int col_controller_heading(const char *line, size_t len)
{
    const size_t countedLen = sizeof(TR_COL_HEADING_CONTROLLERS) - 1;

    return (len >= countedLen &&
            memcmp(line, TR_COL_HEADING_CONTROLLERS, countedLen) == 0) ||
           col_line_is(line, len, TR_COL_HEADING_CONTROLLERS_BARE);
}

int tr_col_shape(const char *text, const char *logMark, int *logCount)
{
    static const char * const heading[] = {
        TR_COL_HEADING_SETUP, TR_COL_HEADING_TREE
    };
    static const char incomplete[] = " Incomplete: ";
    const size_t endLen = sizeof(TR_COL_HEADING_END) - 1;
    const size_t incompleteLen = sizeof(incomplete) - 1;
    const char *line;
    const char *last = text;
    size_t lastLen = 0;
    size_t part = 0;
    int controllers = 0;

    if (logCount != NULL) {
        *logCount = 0;
        if (logMark != NULL && *logMark != '\0') {
            size_t markLen = strlen(logMark);
            const char *mark = text;

            while ((mark = strstr(mark, logMark)) != NULL) {
                (*logCount)++;
                mark += markLen;
            }
        }
    }
    if (strncmp(text, TR_COL_HEADING_HEAD, sizeof(TR_COL_HEADING_HEAD) - 1) != 0) {
        return TR_COL_SHAPE_ORDER;
    }
    for (line = text; *line != '\0'; ) {
        size_t len = strcspn(line, "\r\n");

        if (len > 0) {
            last = line;
            lastLen = len;
            if (!controllers) {
                controllers = col_controller_heading(line, len);
            } else if (part < sizeof(heading) / sizeof(heading[0]) &&
                       col_line_is(line, len, heading[part])) {
                part++;
            }
        }
        line += len;
        line += strspn(line, "\r\n");
    }
    if (part != sizeof(heading) / sizeof(heading[0])) {
        return TR_COL_SHAPE_ORDER;
    }
    if (lastLen < endLen || memcmp(last, TR_COL_HEADING_END, endLen) != 0 ||
        (lastLen != endLen &&
         (lastLen <= endLen + incompleteLen ||
          memcmp(last + endLen, incomplete, incompleteLen) != 0))) {
        return TR_COL_SHAPE_END;
    }
    return TR_COL_SHAPE_OK;
}

int tr_col_log_bodies(const char *text)
{
    static const char ring[] = "  Log, oldest record first (";
    static const char query[] = "  Log (";
    const char *line;
    int controllers = 0;
    int count = 0;

    for (line = text; *line != '\0'; ) {
        size_t len = strcspn(line, "\r\n");

        if (col_line_is(line, len, TR_COL_HEADING_SETUP) ||
            col_line_is(line, len, TR_COL_HEADING_TREE)) {
            break;
        }
        if (!controllers) {
            controllers = col_controller_heading(line, len);
        } else if (col_line_is(line, len, "  The driver's lines, oldest first:") ||
                   col_line_is(line, len, "  The controller's log, oldest first:") ||
                   (len >= sizeof(ring) - 1 &&
                    memcmp(line, ring, sizeof(ring) - 1) == 0) ||
                   (len >= sizeof(query) - 1 &&
                    memcmp(line, query, sizeof(query) - 1) == 0)) {
            /* The body openings from trxLines, tr_hcd_ring_text and
             * tr_xhq_log_text. Driver headings also appear for references
             * and failed reads. */
            count++;
        }
        line += len;
        line += strspn(line, "\r\n");
    }
    return count;
}
