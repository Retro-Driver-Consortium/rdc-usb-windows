/*
 * test_trlog.c - XHCITR's "Driver log" readers (xhcitr\tr_log.c; design
 * record 25 sections 3.5, 4.5 and 4.6, revision 9): xhcicm.sys's log
 * answer as the driver's builder makes it (src\cm\cm_query.c, linked) -
 * the parse, its bounds, the text with recording on and off and the
 * advice; xhci98.sys's pass-through window - the request's bytes, the
 * header, the channel off, the ring decoded with its own window's header,
 * a full ring's cut, level 4 shown as at 2 and 3 (3.5.0.0); the address
 * values of xhcicm's log withheld below level 4 and served at 4; the HCD
 * region's counters, and
 * their names held to src\xhci_counters.h field by field; and the IRQ
 * XhciInterruptMode 4 claimed, read from the counters (task 50.18).
 */

#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "../include/xhci_counters.h"
#include "../include/xhci_poll.h"
#include "../include/rdcu_qry.h"
#include "../include/cm/rdcu_cm_qryb.h"
#include "../tree/rdcu_tr_log.h"
#include "test_harness.h"

static unsigned char buf[TR_SNAP_BUFFER_BYTES];
static unsigned char ans[CM_QL_ASK_BYTES];
static char text[65536];
static UCHAR ring[CM_QL_LOG_MAX];

static TR_U32 get32(const unsigned char *b, TR_U32 o)
{
    return (TR_U32)b[o] | ((TR_U32)b[o + 1] << 8) | ((TR_U32)b[o + 2] << 16) |
           ((TR_U32)b[o + 3] << 24);
}

static void put32(unsigned char *b, TR_U32 o, TR_U32 v)
{
    b[o] = (unsigned char)v;
    b[o + 1] = (unsigned char)(v >> 8);
    b[o + 2] = (unsigned char)(v >> 16);
    b[o + 3] = (unsigned char)(v >> 24);
}

/* ---- the counter names against the driver's structure ------------------ */

static const size_t hcOffsets[] = {
#define TR_HC(n) offsetof(XHCIHC_COUNTERS, n),
#include "../tree/rdcu_tr_hcctr.h"
#undef TR_HC
    0
};

static void test_names(void)
{
    TR_U32 i;
    TR_U32 n = tr_hc_count();

    CHECK_EQ(n * 4, sizeof(XHCIHC_COUNTERS), "one name per counter word");
    CHECK_EQ(n, sizeof(hcOffsets) / sizeof(hcOffsets[0]) - 1, "the table");
    for (i = 0; i < n; i++) {
        if (hcOffsets[i] != i * 4) {
            printf("word %lu: %s\n", (unsigned long)i, tr_hc_name(i));
        }
        CHECK_EQ(hcOffsets[i], i * 4, "each name at its own word");
    }
    CHECK(strcmp(tr_hc_name(0), "SlotsEnabled") == 0, "the first");
    CHECK(tr_hc_name(n) == NULL, "none past the table");
}

/* ---- xhcicm ------------------------------------------------------------- */

static size_t cm_answer(ULONG flags, const char *ctr, const char *log,
                        ULONG verbosity)
{
    CM_QLOG_IN in;
    ULONG info = 0;
    ULONG head = 0;
    ULONG used = 0;

    memset(&in, 0, sizeof(in));
    while (*log != 0) {
        ring[head++] = (UCHAR)*log++;
        used++;
    }
    in.Flags = flags;
    in.Verbosity = verbosity;
    in.VerbosityRead = verbosity;
    in.EpochLo = 0x11111111UL;
    in.EpochHi = 0x01DC0000UL;
    in.Ctr = (const UCHAR *)ctr;
    in.CtrBytes = (ULONG)strlen(ctr);
    in.Ring = ring;
    in.RingBytes = CM_QL_LOG_MAX;
    in.Head = head;
    in.Used = used;
    in.Appends = 3;
    in.Pass = 9;
    (VOID)CmQueryLogAnswer(ans, sizeof(ans), &in, &info);
    CmQueryLogSetAge(ans, info, 9, 250);
    return info;
}

static void test_cm(void)
{
    TR_QLOG l;
    TR_TEXT t;
    size_t n;
    static const char *key =
        "SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E97D-E325-11CE-BFC1-08002BE10318}\\0012";

    n = cm_answer(CM_QL_F_RECORDING,
                  "cm.passes=0000000A\r\ncm.polls=00000000\r\n"
                  "cm.reenum.child.attached=00000002\r\n",
                  "cm.start=00000001\r\ncm.reenum.9x.noirq.devnode=E0000004\r\n", 2);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 1, "a whole answer");
    CHECK_EQ(l.Pass, 9, "pass");
    CHECK_EQ(l.AgeMs, 250, "age");
    CHECK_EQ(l.EpochLo, 0x11111111UL, "epoch");
    tr_text_init(&t, text, sizeof(text));
    tr_qlog_text(&t, &l, key, 1);
    CHECK(strstr(text, "Recording:  on (RdcUsbCmLogVerbosity: level 1)") != NULL, "on");
    CHECK(strstr(text, "To record") == NULL, "no advice when on");
    CHECK(strstr(text, "cm.passes                            10") != NULL,
          "a counter in decimal");
    CHECK(strstr(text, "cm.polls ") == NULL, "a zero counter not shown");
    CHECK(strstr(text, "cm.reenum.child.attached") != NULL, "the child");
    CHECK(strstr(text, "(2 of 3 nonzero.)") != NULL, "the count");
    CHECK(strstr(text, "pass 9, 250 ms ago") != NULL, "the pass and age");
    CHECK(strstr(text, "cm.start=00000001\r\n") != NULL, "the log, CR LF");
    CHECK(strstr(text, "cm.reenum.9x.noirq.devnode=--------") != NULL, "withheld");
    CHECK(strstr(text, "E0000004") == NULL, "no address anywhere");
    CHECK(strstr(text, "are addresses, withheld") != NULL, "said so");

    /* Level 4 (3.5.0.0, the owner's decision): the address
     * value as recorded, nothing withheld and nothing more said. (A driver
     * before 3.5.0.0 withheld it at 4 as at 2: its answer reads as the
     * one above, with CM_QL_F_WITHHELD and the note.) */
    n = cm_answer(CM_QL_F_RECORDING, "cm.passes=0000000A\r\n",
                  "cm.start=00000001\r\ncm.reenum.9x.noirq.devnode=E0000004\r\n", 4);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 1, "level 4: whole");
    CHECK(!(l.Flags & CM_QL_F_WITHHELD), "level 4: nothing withheld");
    tr_text_init(&t, text, sizeof(text));
    tr_qlog_text(&t, &l, key, 1);
    CHECK(strstr(text, "Recording:  on (RdcUsbCmLogVerbosity: level 2)\r\n") != NULL,
          "level 4: on");
    CHECK(strstr(text, "cm.reenum.9x.noirq.devnode=E0000004\r\n") != NULL,
          "level 4: the address as recorded");
    CHECK(strstr(text, "withheld") == NULL, "level 4: no note");
    CHECK(strstr(text, "To record") == NULL, "level 4: no advice");
    /* Level 3: still withheld. */
    n = cm_answer(CM_QL_F_RECORDING, "",
                  "cm.reenum.9x.noirq.devnode=E0000004\r\n", 3);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 1, "level 3: whole");
    CHECK(l.Flags & CM_QL_F_WITHHELD, "level 3: withheld");

    /* Recording off: the advice with the key. */
    n = cm_answer(0, "cm.passes=00000001\r\n", "", 0);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 1, "off: whole");
    tr_text_init(&t, text, sizeof(text));
    tr_qlog_text(&t, &l, key, 1);
    CHECK(strstr(text, "Recording:  off (RdcUsbCmLogVerbosity: level 0") != NULL, "off");
    CHECK(strstr(text, "RdcUsbCmLogVerbosity to\r\n  1 (the default)") != NULL, "the value");
    CHECK(strstr(text, "(as an administrator)") != NULL, "NT: admin");
    CHECK(strstr(text, "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control"
                       "\\Class\\{4D36E97D") != NULL, "the whole key");
    CHECK(strstr(text, "restart Windows") != NULL, "restart");
    CHECK(strstr(text, "(empty)") != NULL, "an empty log");
    tr_text_init(&t, text, sizeof(text));
    tr_qlog_text(&t, &l, "System\\CurrentControlSet\\Services\\Class\\System\\0005", 0);
    CHECK(strstr(text, "administrator") == NULL, "98: no admin");
    CHECK(strstr(text, "Services\\Class\\System\\0005") != NULL, "98: key");

    /* Refused. */
    n = cm_answer(CM_QL_F_REFUSED, "", "", 0);
    put32(ans, CM_QL_O_VERBOSITY_READ, 9);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 1, "refused: whole");
    tr_text_init(&t, text, sizeof(text));
    tr_qlog_text(&t, &l, key, 1);
    CHECK(strstr(text, "RdcUsbCmLogVerbosity is 9, which the driver refused") !=
          NULL, "refused said");
    CHECK(strstr(text, "so it applied level 0") != NULL,
          "refused: the applied rung 0 said as level 0");
    /* Refused while recording: the applied rung on the scale (rung 3,
     * level 1; design record 0064, section 9.3). */
    n = cm_answer(CM_QL_F_RECORDING | CM_QL_F_REFUSED, "", "", 3);
    put32(ans, CM_QL_O_VERBOSITY_READ, 9);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 1, "refused, recording: whole");
    tr_text_init(&t, text, sizeof(text));
    tr_qlog_text(&t, &l, key, 1);
    CHECK(strstr(text, "level 1") != NULL && strstr(text, "applied level 1.") != NULL &&
              strstr(text, "applied 3") == NULL,
          "refused, recording: the applied rung said as level 1");

    /* Sizing and bounds. */
    n = cm_answer(CM_QL_F_RECORDING, "a=00000001\r\n", "b=00000002\r\n", 2);
    CHECK_EQ(tr_qlog_parse(ans, 63, &l), 0, "short of a header");
    CHECK_EQ(tr_qlog_parse(ans, n - 1, &l), -1, "ask again");
    CHECK_EQ(l.Bytes, n, "with this size");
    put32(ans, CM_QL_O_LOG_BYTES, 13);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 0, "log past the answer");
    put32(ans, CM_QL_O_LOG_BYTES, 12);
    put32(ans, CM_QL_O_CTR_OFFSET, 0xFFFFFFF0UL);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 0, "offset that would wrap");
    put32(ans, CM_QL_O_CTR_OFFSET, 64);
    put32(ans, CM_QL_O_BYTES, CM_QL_ASK_BYTES + 1);
    CHECK_EQ(tr_qlog_parse(ans, sizeof(ans), &l), 0, "too large");
    put32(ans, CM_QL_O_BYTES, (TR_U32)n);
    put32(ans, CM_QL_O_VERSION, 2);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 0, "another version");
    put32(ans, CM_QL_O_VERSION, 1);
    put32(ans, CM_QL_O_MAGIC, CM_Q_MAGIC);
    CHECK_EQ(tr_qlog_parse(ans, n, &l), 0, "the query's magic");
}

/* ---- xhci98 ------------------------------------------------------------- */

static void test_request(void)
{
    tr_snap_request(buf, TR_SNAP_REGION_EXT, 0x1234);
    CHECK_EQ(get32(buf, 0), 3, "PASS_THRU");
    CHECK_EQ(get32(buf, 8), TR_SNAP_BUFFER_BYTES, "RequestBufferLength");
    CHECK_EQ(get32(buf, 0x10), 0x34F57942UL, "the GUID");
    CHECK_EQ(get32(buf, 0x1C), 0x20BC448EUL, "its last word");
    CHECK_EQ(get32(buf, 0x20), 0xF000UL, "ParameterLength");
    CHECK_EQ(get32(buf, 0x24), TR_SNAP_REQ_SIGNATURE, "XSNQ");
    CHECK_EQ(get32(buf, 0x28), 0, "region");
    CHECK_EQ(get32(buf, 0x2C), 0x1234, "offset");
    CHECK_EQ(TR_SNAP_HDR_BYTES, 26 * 4, "schema 6's header");
}

/* A window as the door answers it: header and payload. */
static size_t window(TR_U32 region, TR_U32 offset, TR_U32 level,
                     TR_U32 ringOffset, TR_U32 ringBytes, TR_U32 head,
                     TR_U32 used, const unsigned char *payload, TR_U32 pn)
{
    unsigned char *h = buf + TR_UU_PARAMETERS;

    memset(buf, 0, sizeof(buf));
    put32(h, 0, TR_SNAP_SIGNATURE);
    put32(h, 4, TR_SNAP_SCHEMA);
    put32(h, 8, TR_SNAP_HDR_BYTES);
    put32(h, 16, region);
    put32(h, 20, offset);
    put32(h, 24, 0x10000);
    put32(h, 28, pn);
    put32(h, 48, 1);
    put32(h, 52, level);
    put32(h, 56, level);
    put32(h, 72, ringOffset);
    put32(h, 76, ringBytes);
    put32(h, 80, head);
    put32(h, 84, used);
    memcpy(h + TR_SNAP_HDR_BYTES, payload, pn);
    return TR_UU_PARAMETERS + TR_SNAP_HDR_BYTES + pn;
}

static unsigned char pay[4096];

static void test_window(void)
{
    TR_SNAPW w;
    TR_TEXT t;
    size_t n;
    const char *recs = "slot.addressed=00010203\r\nenum.port=00000001\r\n";
    TR_U32 len = (TR_U32)strlen(recs);
    TR_U32 i;

    memset(buf, 0, sizeof(buf));
    put32(buf, TR_UU_STATUS, 6);
    CHECK_EQ(tr_snap_window(buf, TR_UU_PARAMETERS, &w), TR_SW_OFF, "off");
    put32(buf, TR_UU_STATUS, 2);
    CHECK_EQ(tr_snap_window(buf, TR_UU_PARAMETERS, &w), TR_SW_REFUSED,
             "another status");
    CHECK_EQ(tr_snap_window(buf, 8, &w), TR_SW_BAD, "too short");

    /* A ring of 4096 at +0x500, written from 0: its window at 0x500. */
    memset(pay, 0, sizeof(pay));
    memcpy(pay, recs, len);
    n = window(0, 0x500, 2, 0x500, 4096, len, len, pay, 4096);
    CHECK_EQ(tr_snap_window(buf, n, &w), TR_SW_OK, "a window");
    CHECK_EQ(w.RingUsed, len, "used");
    tr_text_init(&t, text, sizeof(text));
    tr_hcd_head_text(&t, &w, 1);
    CHECK(strstr(text, "Build:      release") != NULL, "flavour");
    CHECK(strstr(text, "on (RdcUsbLogVerbosity 2)") != NULL, "on");
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_SHOWN, "shown");
    CHECK(strstr(text, "slot.addressed=00010203\r\nenum.port=00000001\r\n") !=
          NULL, "the records");
    CHECK(strstr(text, "(45 bytes)") != NULL, "its length");
    CHECK_EQ(tr_snap_window(buf, n - 1, &w), TR_SW_BAD, "short of its payload");

    /* The window must be the ring's own. */
    n = window(0, 0x400, 2, 0x500, 4096, len, len, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_BAD, "another offset");
    n = window(0, 0x500, 2, 0x600, 4096, len, len, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_BAD, "the ring moved");
    n = window(0, 0x500, 2, 0x500, 4096, len, len, pay, 4095);
    (VOID)tr_snap_window(buf, n, &w);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_BAD, "a short window");
    n = window(0, 0x500, 2, 0x500, 3000, len, len, pay, 3000);
    (VOID)tr_snap_window(buf, n, &w);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_BAD, "not a power of 2");
    n = window(0, 0x500, 2, 0x500, 4096, len, 4097, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_BAD, "used past size");
    n = window(3, 0x500, 2, 0x500, 4096, len, len, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_BAD, "another region");

    /* Level 4 (3.5.0.0): on, as at 2 and 3, and the ring as it is;
     * level 1: off and the advice. */
    n = window(0, 0x500, 4, 0x500, 4096, len, len, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    tr_text_init(&t, text, sizeof(text));
    tr_hcd_head_text(&t, &w, 1);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_SHOWN, "level 4");
    CHECK(strstr(text, "Recording:  on (RdcUsbLogVerbosity 4)\r\n") != NULL,
          "on at 4");
    CHECK(strstr(text, "slot.addressed=00010203\r\nenum.port=00000001\r\n") !=
          NULL, "the records at 4");
    CHECK(strstr(text, "does not show the log") == NULL, "no old message");
    CHECK(strstr(text, "View > Logging level") == NULL, "no advice at 4");
    n = window(0, 0x500, 5, 0x500, 4096, len, len, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_OFF, "above 4: none");
    n = window(0, 0x500, 1, 0x500, 4096, 0, 0, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    tr_text_init(&t, text, sizeof(text));
    tr_hcd_head_text(&t, &w, 1);
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_OFF, "level 1");
    CHECK(strstr(text, "off (RdcUsbLogVerbosity 1: counters only)") != NULL,
          "off");
    CHECK(strstr(text, "View > Logging level") != NULL, "the advice");
    CHECK(strstr(text, "Set as administrator") != NULL, "NT: admin");
    tr_text_init(&t, text, sizeof(text));
    tr_hcd_off_text(&t, 0);
    CHECK(strstr(text, "RdcUsbLogVerbosity 0") != NULL, "level 0");
    CHECK(strstr(text, "administrator") == NULL, "98: no admin");

    /* A full ring that wrapped: from the first whole record, bytes outside
     * printable ASCII as '.'. */
    for (i = 0; i < 4096; i++) {
        pay[i] = (unsigned char)"abc=0000000\x01\r\n"[i % 14];
    }
    n = window(0, 0x500, 3, 0x500, 4096, 7, 4096, pay, 4096);
    (VOID)tr_snap_window(buf, n, &w);
    tr_text_init(&t, text, sizeof(text));
    CHECK_EQ(tr_hcd_ring_text(&t, &w, 0x500), TR_RING_SHOWN, "full");
    CHECK(strncmp(text, "\r\n  Log, oldest record first (4096 bytes):\r\n"
                        "abc=0000000.\r\n", 57) == 0, "cut to a record");
}

static unsigned char img[2048];

static void test_counters(void)
{
    TR_TEXT t;
    TR_U32 at = 32 + 2 * 64;

    memset(img, 0, sizeof(img));
    put32(img, 0, 1);
    put32(img, 4, 32);
    put32(img, 8, 2);
    put32(img, 12, 64);
    put32(img, 16, 32);
    put32(img, 20, 371);
    put32(img, 24, at);
    put32(img, at + 0, 5);              /* SlotsEnabled */
    put32(img, at + 4 * 3, 7);          /* PortSpeedFull */
    put32(img, at + 4 * 370, 9);        /* past the table */
    tr_text_init(&t, text, sizeof(text));
    CHECK_EQ(tr_hcd_counters_text(&t, img, at + 371 * 4), 1, "decoded");
    CHECK(strstr(text, "SlotsEnabled                         5") != NULL,
          "named");
    CHECK(strstr(text, "PortSpeedFull") != NULL, "named 3");
    CHECK(strstr(text, "DevicesAddressed") == NULL, "zero not shown");
    CHECK(strstr(text, "counter 370") != NULL, "past the table by number");
    CHECK(strstr(text, "(3 of 371 nonzero.)") != NULL, "count");
    put32(img, 20, 372);
    tr_text_init(&t, text, sizeof(text));
    CHECK_EQ(tr_hcd_counters_text(&t, img, at + 371 * 4), 0,
             "counters past the image");
    put32(img, 20, 371);
    put32(img, 0, 2);
    tr_text_init(&t, text, sizeof(text));
    CHECK_EQ(tr_hcd_counters_text(&t, img, at + 371 * 4), 0, "version 2");
    CHECK(strstr(text, "does not read") != NULL, "said so");
    CHECK_EQ(tr_hcd_counters_text(&t, NULL, 0), 0, "none");
}

/* ---- the IRQ XhciInterruptMode 4 claimed (task 50.18) ------------------ */

static void m4_block(XHCIHC_COUNTERS *c)
{
    memset(c, 0, sizeof(*c));
    c->IntrMode = 4;
    c->IntrDelivery = XHCI_POLL_DELIVERY_MSI;
    c->IntrReason = XHCI_POLL_R_FORCED_MSG4;
    c->Msg4Irq = 7;
    c->Msg4Members = 1;
    c->Msg4ClaimStatus = 0;
}

static void test_msg4_irq(void)
{
    static XHCIHC_COUNTERS c;
    const unsigned char *b = (const unsigned char *)&c;

    CHECK_EQ(TR_HCW_INTR_MODE * 4, offsetof(XHCIHC_COUNTERS, IntrMode),
             "m4: IntrMode's word");
    CHECK_EQ(TR_HCW_INTR_DELIVERY * 4,
             offsetof(XHCIHC_COUNTERS, IntrDelivery), "m4: IntrDelivery's");
    CHECK_EQ(TR_HCW_INTR_REASON * 4, offsetof(XHCIHC_COUNTERS, IntrReason),
             "m4: IntrReason's");
    CHECK_EQ(TR_HCW_MSG4_IRQ * 4, offsetof(XHCIHC_COUNTERS, Msg4Irq),
             "m4: Msg4Irq's");
    CHECK_EQ(TR_HCW_MSG4_CLAIM * 4,
             offsetof(XHCIHC_COUNTERS, Msg4ClaimStatus), "m4: the claim's");
    CHECK_EQ(TR_HCW_MSG4_LOST * 4, offsetof(XHCIHC_COUNTERS, Msg4Lost),
             "m4: Msg4Lost's");

    m4_block(&c);
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 7, "m4: IRQ 7 claimed");
    c.IntrDelivery = XHCI_POLL_DELIVERY_MSIX;
    c.Msg4Irq = 40;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 40,
             "m4: an input above 23, MSI-X");
    CHECK_EQ(tr_msg4_claimed_irq(b, (TR_HCW_MSG4_LOST + 1) * 4), 40,
             "m4: a block just long enough");
    CHECK_EQ(tr_msg4_claimed_irq(b, TR_HCW_MSG4_LOST * 4), 0,
             "m4: a driver before mode 4");
    CHECK_EQ(tr_msg4_claimed_irq(NULL, sizeof(c)), 0, "m4: no block");
    CHECK_EQ(tr_msg4_claimed_irq(b, 0), 0, "m4: level 0, no counters");

    m4_block(&c);
    c.IntrMode = 0;
    c.IntrReason = XHCI_POLL_R_AUTO;
    c.IntrDelivery = XHCI_POLL_DELIVERY_LINE;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0, "m4: the line");
    m4_block(&c);
    c.IntrMode = 2;
    c.IntrReason = XHCI_POLL_R_FORCED_POLL;
    c.IntrDelivery = XHCI_POLL_DELIVERY_POLL;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0, "m4: polling");
    m4_block(&c);
    c.IntrMode = 3;
    c.IntrReason = XHCI_POLL_R_FORCED_MESSAGE;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0, "m4: mode 3's MSI");
    m4_block(&c);
    c.IntrReason = XHCI_POLL_R_MSG4_NO_IRQ;
    c.IntrDelivery = XHCI_POLL_DELIVERY_NONE;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0, "m4: a refused start");
    m4_block(&c);
    c.IntrDelivery = XHCI_POLL_DELIVERY_MESSAGE;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0, "m4: not yet connected");
    m4_block(&c);
    c.Msg4ClaimStatus = 4;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0, "m4: the claim refused");
    m4_block(&c);
    c.Msg4Irq = 0;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0,
             "m4: strategy 1, the line borrowed");
    m4_block(&c);
    c.Msg4Lost = 1;
    CHECK_EQ(tr_msg4_claimed_irq(b, sizeof(c)), 0, "m4: the message lost");
}

static void test_xhq_fields(void)
{
    TR_XHQ x;
    TR_TEXT t;
    TR_U32 version;
    TR_U32 head;
    TR_U32 i;
    TR_U32 packed;
    TR_U32 bytes = XHQ_HDR_BYTES + XHQ_FIELDS_BYTES;

    for (version = 1; version <= 4; version++) {
        head = version == 1 ? XHQ_HDR_BYTES_V1 :
               version == 2 ? XHQ_HDR_BYTES_V2 :
               version == 3 ? XHQ_HDR_BYTES_V3 : XHQ_HDR_BYTES;
        memset(buf, 0, sizeof(buf));
        put32(buf, XHQ_O_MAGIC, XHQ_MAGIC);
        put32(buf, XHQ_O_VERSION, version);
        put32(buf, XHQ_O_BYTES, head);
        put32(buf, XHQ_O_CTR_OFFSET, head);
        put32(buf, XHQ_O_LOG_OFFSET, head);
        put32(buf, XHQ_O_PCI_OFFSET, head);
        if (version >= 2) {
            put32(buf, XHQ_O_DRIVER_VERSION, 0x01020304UL);
            put32(buf, XHQ_O_XPORT_OFFSET, head);
            put32(buf, XHQ_O_XPORT_RECORD, XHQ_XPORT_RECORD_BYTES);
        }
        if (version >= 3) {
            put32(buf, XHQ_O_PORTS_OFFSET, head);
        }
        if (version == 4) {
            put32(buf, XHQ_O_FIELDS_OFFSET, head);
        }
        CHECK_EQ(tr_xhq_parse(buf, head, &x), 1, "all query versions");
        CHECK(x.Fields == NULL, "no fields in an empty answer");
        CHECK_EQ(tr_xhq_driver(buf, head, &packed), version == 1 ? 0 : 1,
                 "driver version from each header");
        if (version == 3) {
            put32(buf, XHQ_O_BYTES, head + 1);
            put32(buf, XHQ_O_PORTS_BYTES, 1);
            buf[head] = XHQ_PT_SSP;
            CHECK_EQ(tr_xhq_parse(buf, head + 1, &x), 1, "version three ports");
            CHECK_EQ(tr_xhq_port_top(&x, 1), XHQ_PT_SSP, "old ports read");
        }
    }
    put32(buf, XHQ_O_BYTES, bytes);
    put32(buf, XHQ_O_FIELDS_BYTES, XHQ_FIELDS_BYTES);
    put32(buf, head, XHQ_FIELDS_VERSION);
    put32(buf, head + 4, XHQ_FIELDS_WORDS);
    put32(buf, head + XHQ_FLD_EVENT_32 * 4, 4294967295UL);
    put32(buf, head + XHQ_FLD_REMOVED_ERDP * 4, 7);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 1, "version four fields");
    CHECK_EQ(x.FieldWords, XHQ_FIELDS_WORDS, "field count");
    tr_text_init(&t, text, sizeof(text));
    tr_xhq_fields_text(&t, &x);
    CHECK(strstr(text, "Decoded state:") != NULL, "decoded heading");
    CHECK(strstr(text, "EventCounts[0] (TRB type 32)=4294967295") != NULL, "unsigned decimal");
    CHECK(strstr(text, "RemovedErdp=7") != NULL, "last word named");
    CHECK(strstr(text, "40 zero words omitted.") != NULL, "zeros counted");
    CHECK(strstr(text, "ImodStatus=") == NULL, "zero not printed");
    for (i = 2; i < XHQ_FIELDS_WORDS; i++) {
        put32(buf, head + i * 4, i);
    }
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 1, "all nonzero fields");
    tr_text_init(&t, text, sizeof(text));
    tr_xhq_fields_text(&t, &x);
    CHECK(strstr(text, "Tol.Window.Refused=34") != NULL, "nested state named");
    CHECK(strstr(text, "0 zero words omitted.") != NULL, "none omitted");
    x.Fields = NULL;
    tr_text_init(&t, text, sizeof(text));
    tr_xhq_fields_text(&t, &x);
    CHECK(strstr(text, "Not served by this driver at this level.") != NULL,
          "no fields part said");
    CHECK(strstr(text, "omitted") == NULL, "no count without a part");
    CHECK_EQ(tr_xhq_parse(buf, head, &x), -1, "header asks for whole fields");
    CHECK_EQ(tr_xhq_parse(buf, head - 1, &x), 0, "short version four header");
    put32(buf, XHQ_O_FIELDS_OFFSET, head - 1);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "fields inside header");
    put32(buf, XHQ_O_FIELDS_OFFSET, bytes);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "fields past answer");
    put32(buf, XHQ_O_FIELDS_OFFSET, 0xFFFFFFFCUL);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "fields offset cannot wrap");
    put32(buf, XHQ_O_FIELDS_OFFSET, head);
    put32(buf, XHQ_O_FIELDS_BYTES, XHQ_FIELDS_BYTES - 1);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "partial word");
    put32(buf, XHQ_O_FIELDS_BYTES, 4);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "short fields header");
    put32(buf, XHQ_O_FIELDS_BYTES, XHQ_FIELDS_BYTES);
    put32(buf, head, 2);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "unknown fields version");
    put32(buf, head, XHQ_FIELDS_VERSION);
    put32(buf, head + 4, XHQ_FIELDS_WORDS + 1);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "word count exceeds part");
    put32(buf, head + 4, XHQ_FIELDS_WORDS - 1);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "word count disagrees with part");
    put32(buf, XHQ_O_FIELDS_BYTES, XHQ_FIELDS_BYTES + 4);
    CHECK_EQ(tr_xhq_parse(buf, bytes, &x), 0, "oversized part");
}

static void test_usb2_hold(void)
{
    static unsigned char buf[XHH_HDR_BYTES + 2];
    unsigned char holds[2] = { 0 };
    TR_TOLMAP map;
    TR_HOLDQ queue;
    TR_HQENT entry = { 0 };
    char text[256];

    put32(buf, XHH_O_MAGIC, XHH_MAGIC);
    put32(buf, XHH_O_VERSION, XHH_VERSION);
    put32(buf, XHH_O_BYTES, sizeof(buf));
    put32(buf, XHH_O_ROOT, 2);
    buf[XHH_HDR_BYTES + 1] = TR_HOLD_U2LOOP;
    CHECK_EQ(tr_xhh_parse(buf, sizeof(buf), &map, holds, sizeof(holds)), 1,
             "USB 2 hold answer parses");
    CHECK_EQ(map.RootLocs, 2, "two root ports");
    CHECK_EQ(holds[1], TR_HOLD_U2LOOP, "USB 2 root hold survives decoding");

    tr_holdq_init(&queue);
    CHECK(tr_holdq_observe(&queue, 1, 1, TR_HOLD_U2LOOP),
          "USB 2 root hold queues a notice");
    CHECK(tr_holdq_next(&queue, &entry), "USB 2 notice is ready");
    CHECK_EQ(entry.Hold, TR_HOLD_U2LOOP, "notice keeps the root hold kind");
    CHECK(!tr_holdq_observe(&queue, 1, 1, TR_HOLD_U2LOOP),
          "a continued USB 2 hold queues no duplicate");
    CHECK(tr_hold_hub_note(TR_HOLD_U2LOOP) == NULL,
          "USB 2 root hold has no hub note");
    tr_hold_balloon(TR_HOLD_U2LOOP, 0, 2, "Controller", text, sizeof(text));
    CHECK(strcmp(text, "Port 2 of Controller is paused: its device kept "
                       "disconnecting and connecting. Unplug the device "
                       "and plug it in again.") == 0, "USB 2 balloon text");
}

/* ---- the controller's xHCI version (task 12.10, design record 0256) ---- */

static char hv[200];

static const char *hci_line(int answered, const XHCIHC_COUNTERS *c,
                            size_t n)
{
    tr_hci_version_text(answered, (const unsigned char *)c, n, hv,
                        sizeof(hv));
    return hv;
}

/* A start that read the register: reg as read, eff decoded, override
 * whether RdcUsbQemuHciVersion stood in. */
static void hci_block(XHCIHC_COUNTERS *c, ULONG reg, ULONG eff, int override)
{
    memset(c, 0, sizeof(*c));
    c->HciVersions = (reg & 0xFFFFUL) | ((eff & 0xFFFFUL) << 16);
    c->HciAccept096Value = 0xFFFFFFFFUL;
    c->HciVersionPolicy = 0x0096UL | (2UL << 16) | TR_HCI_POLICY_READ |
                          (override ? TR_HCI_POLICY_OVERRIDE : 0UL);
}

static void test_hci_version(void)
{
    static XHCIHC_COUNTERS c;
    char d[16];
    size_t whole = sizeof(c);

    CHECK_EQ(TR_HCW_HCI_VERSIONS * 4, offsetof(XHCIHC_COUNTERS, HciVersions),
             "hv: HciVersions' word");
    CHECK_EQ(TR_HCW_HCI_POLICY * 4,
             offsetof(XHCIHC_COUNTERS, HciVersionPolicy), "hv: the policy's");
    /* The Tree's own numbers held to the values the snapshot's "controller
     * version" section uses (rdcu_tr_snap.c, SNAP_VERSION_AT and its two
     * bits) and rdc-usb-core's XHCI_VERSION_POLICY_OVERRIDE and _READ
     * give; those definitions are not linked here. */
    CHECK_EQ(TR_HCW_HCI_VERSIONS, 173, "hv: word 173");
    CHECK_EQ(TR_HCW_HCI_POLICY, 175, "hv: word 175");
    CHECK_EQ(TR_HCI_POLICY_OVERRIDE, 1UL << 20, "hv: bit 20");
    CHECK_EQ(TR_HCI_POLICY_READ, 1UL << 21, "hv: bit 21");

    /* The digits, binary-coded decimal. */
    CHECK(tr_hci_bcd(0x0096UL, d, sizeof(d)) && strcmp(d, "0.96") == 0,
          "hv: 0096h is 0.96");
    CHECK(tr_hci_bcd(0x0100UL, d, sizeof(d)) && strcmp(d, "1.00") == 0,
          "hv: 0100h is 1.00");
    CHECK(tr_hci_bcd(0x0110UL, d, sizeof(d)) && strcmp(d, "1.10") == 0,
          "hv: 0110h is 1.10");
    CHECK(tr_hci_bcd(0x0120UL, d, sizeof(d)) && strcmp(d, "1.20") == 0,
          "hv: 0120h is 1.20");
    CHECK(!tr_hci_bcd(0x01A0UL, d, sizeof(d)) && d[0] == '\0',
          "hv: a digit past 9 is no version");
    CHECK(!tr_hci_bcd(0xFFFFUL, d, sizeof(d)), "hv: FFFFh is no version");
    CHECK(!tr_hci_bcd(0x10000UL, d, sizeof(d)), "hv: past 16 bits");
    CHECK(!tr_hci_bcd(0x0100UL, NULL, sizeof(d)), "hv: no buffer");
    CHECK(!tr_hci_bcd(0x0100UL, d, 0), "hv: no room");
    CHECK(!tr_hci_bcd(0x0100UL, d, 4) && d[0] == '\0',
          "hv: one byte too short");
    CHECK(tr_hci_bcd(0x0100UL, d, 5) && strcmp(d, "1.00") == 0,
          "hv: room just enough");
    CHECK(!tr_hci_bcd(0x1000UL, d, 5) && d[0] == '\0',
          "hv: two major digits, one byte too short");
    CHECK(tr_hci_bcd(0x1000UL, d, 6) && strcmp(d, "10.00") == 0,
          "hv: two major digits");

    /* Each version a controller reports. */
    hci_block(&c, 0x0096UL, 0x0096UL, 0);
    CHECK(strcmp(hci_line(1, &c, whole), "xHCI 0.96") == 0, "hv: 0.96");
    hci_block(&c, 0x0100UL, 0x0100UL, 0);
    CHECK(strcmp(hci_line(1, &c, whole), "xHCI 1.00") == 0, "hv: 1.00");
    hci_block(&c, 0x0110UL, 0x0110UL, 0);
    CHECK(strcmp(hci_line(1, &c, whole), "xHCI 1.10") == 0, "hv: 1.10");
    hci_block(&c, 0x0120UL, 0x0120UL, 0);
    CHECK(strcmp(hci_line(1, &c, whole), "xHCI 1.20") == 0, "hv: 1.20");

    /* The test build's override: both, the decoded one first. */
    hci_block(&c, 0x0100UL, 0x0096UL, 1);
    CHECK(strcmp(hci_line(1, &c, whole),
                 "xHCI 0.96 (set by RdcUsbQemuHciVersion; the controller "
                 "reports xHCI 1.00)") == 0, "hv: the override");
    /* A difference with no override recorded is said too. */
    hci_block(&c, 0x0110UL, 0x0100UL, 0);
    CHECK(strcmp(hci_line(1, &c, whole),
                 "xHCI 1.00 (the register reads 0110h)") == 0,
          "hv: a difference, no override");
    /* Not decoding: FFFFh, never "xHCI FF.FF". */
    hci_block(&c, 0xFFFFUL, 0xFFFFUL, 0);
    CHECK(strcmp(hci_line(1, &c, whole),
                 "xHCI; version not known (HCIVERSION reads FFFFh: the "
                 "controller is not decoding)") == 0, "hv: FFFFh");
    c.HciVersions = 0xFFFFFFFFUL;
    c.HciVersionPolicy = 0xFFFFFFFFUL;
    CHECK(strcmp(hci_line(1, &c, whole),
                 "xHCI; version not read (the controller's start ended "
                 "before it)") == 0, "hv: refused before the settings");
    hci_block(&c, 0x0100UL, 0x0100UL, 0);
    c.HciVersionPolicy &= ~TR_HCI_POLICY_READ;
    CHECK(strcmp(hci_line(1, &c, whole),
                 "xHCI; version not read (the controller's start ended "
                 "before it)") == 0, "hv: refused before step 0c");
    hci_block(&c, 0x01A0UL, 0x01A0UL, 0);
    CHECK(strcmp(hci_line(1, &c, whole),
                 "xHCI; version not known (HCIVERSION reads 01A0h, not a "
                 "version number)") == 0, "hv: the register not BCD");
    hci_block(&c, 0x0100UL, 0x01A0UL, 0);
    CHECK(strcmp(hci_line(1, &c, whole),
                 "01A0h, not a version number (the register reads 0100h)")
          == 0, "hv: a decoded value not BCD");
    hci_block(&c, 0x0100UL, 0x01A0UL, 1);
    CHECK(strcmp(hci_line(1, &c, whole),
                 "01A0h, not a version number (set by RdcUsbQemuHciVersion; "
                 "the controller reports xHCI 1.00)") == 0,
          "hv: an override not BCD");
    hci_block(&c, 0xFFFFUL, 0x0096UL, 1);
    CHECK(strcmp(hci_line(1, &c, whole),
                 "xHCI 0.96 (set by RdcUsbQemuHciVersion; the controller "
                 "reports FFFFh, not decoding)") == 0,
          "hv: an override over all ones");

    /* What the answer did not carry. */
    hci_block(&c, 0x0100UL, 0x0100UL, 0);
    CHECK(strcmp(hci_line(1, &c, (TR_HCW_HCI_POLICY + 1) * 4),
                 "xHCI 1.00") == 0, "hv: a block just long enough");
    CHECK(strcmp(hci_line(1, &c, TR_HCW_HCI_POLICY * 4),
                 "xHCI; version not known (this rdcuxhci.sys does not "
                 "report it)") == 0, "hv: a block one word short");
    CHECK(strcmp(hci_line(1, &c, TR_HCW_HCI_VERSIONS * 4),
                 "xHCI; version not known (this rdcuxhci.sys does not "
                 "report it)") == 0, "hv: a driver before 38.11");
    CHECK(strcmp(hci_line(1, &c, 0),
                 "xHCI; version not known while the driver's logging level "
                 "is Off") == 0, "hv: level Off");
    CHECK(strcmp(hci_line(1, NULL, whole),
                 "xHCI; version not known while the driver's logging level "
                 "is Off") == 0, "hv: no block");
    CHECK(strcmp(hci_line(0, &c, whole),
                 "xHCI; version not known (the driver did not answer)") == 0,
          "hv: no answer");

    /* Another driver's controller. */
    tr_hci_other_text("USBXHCI", hv, sizeof(hv));
    CHECK(strcmp(hv, "xHCI; version not known (USBXHCI does not report it "
                     "to this tool)") == 0, "hv: usbxhci");
    tr_hci_other_text("xhci98", hv, sizeof(hv));
    CHECK(strcmp(hv, "xHCI; version not known (xhci98 does not report it "
                     "to this tool)") == 0, "hv: xhci98");
    tr_hci_other_text("driver not read", hv, sizeof(hv));
    CHECK(strcmp(hv, "xHCI; version not known (only rdcuxhci reports it to "
                     "this tool)") == 0, "hv: no driver read");
    tr_hci_other_text(NULL, hv, sizeof(hv));
    CHECK(strcmp(hv, "xHCI; version not known (only rdcuxhci reports it to "
                     "this tool)") == 0, "hv: none");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_xhq_fields();
    test_names();
    test_cm();
    test_request();
    test_window();
    test_usb2_hold();
    test_counters();
    test_msg4_irq();
    test_hci_version();

    printf("\n%d checks, %d failures\n", checks, failures);
    return failures;
    }
}
