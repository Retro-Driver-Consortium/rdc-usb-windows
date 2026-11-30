/*
 * test_trlgx.c - the USB Tree's reading of the log export,
 * IOCTL_RDCU_LOGX (src/tree/rdcu_tr_lgx.c; design record 0064, section
 * 9.2), and the one logging scale's table (src/include/rdculvl.h, section
 * 9.3). Images are built here word by word in the export's layout
 * (src/include/rdculogx.h, which test_lgx holds to rdc-usb-core's
 * rdcuhost.h): an EHCI controller's answer of rdcuehci.sys, with its
 * identity, the export's counts and the text ring; an xHCI controller's
 * of rdcuxhci.sys, with its four sections; the header alone; and every
 * refusal of the reader.
 */

#include <stdio.h>
#include <string.h>
#include "../tree/rdcu_tr_lgx.h"
#include "../tree/rdcu_tr_log.h"
#include "../include/rdculogx.h"
#include "../include/rdculvl.h"
#include "test_harness.h"

static unsigned char img[8192];
static char text[32768];
static TR_U32 imgAt;
static TR_U32 imgEntries;

static void put32(unsigned char *b, TR_U32 o, TR_U32 v)
{
    b[o] = (unsigned char)(v & 0xFFUL);
    b[o + 1] = (unsigned char)((v >> 8) & 0xFFUL);
    b[o + 2] = (unsigned char)((v >> 16) & 0xFFUL);
    b[o + 3] = (unsigned char)((v >> 24) & 0xFFUL);
}

/* A header and room for `entries` directory entries; sections follow. */
static void img_begin(TR_U32 entries)
{
    memset(img, 0, sizeof(img));
    put32(img, RDCU_LGX_H_MAGIC * 4, RDCU_LGX_MAGIC);
    put32(img, RDCU_LGX_H_VERSION * 4, RDCU_LGX_VERSION);
    put32(img, RDCU_LGX_H_HEADER_BYTES * 4, 64);
    put32(img, RDCU_LGX_H_ENTRY_BYTES * 4, 48);
    put32(img, RDCU_LGX_H_ENTRIES * 4, entries);
    put32(img, RDCU_LGX_H_ENTRIES_AT * 4, 64);
    imgEntries = 0;
    imgAt = 64 + entries * 48;
}

/* One section: its entry and its bytes. */
static void img_section(TR_U32 kind, TR_U32 flags, const void *data,
                        TR_U32 bytes)
{
    TR_U32 e = 64 + imgEntries * 48;

    put32(img, e + RDCU_LGX_E_KIND * 4, kind);
    put32(img, e + RDCU_LGX_E_INSTANCE * 4, RDCU_LGX_INSTANCE);
    put32(img, e + RDCU_LGX_E_VERSION * 4, 1);
    put32(img, e + RDCU_LGX_E_FLAGS * 4, flags);
    put32(img, e + RDCU_LGX_E_OFFSET * 4, imgAt);
    put32(img, e + RDCU_LGX_E_BYTES * 4, bytes);
    if (bytes != 0) {
        memcpy(img + imgAt, data, bytes);
    }
    imgAt += (bytes + 3UL) & ~3UL;
    imgEntries++;
}

static TR_U32 img_end(void)
{
    put32(img, RDCU_LGX_H_TOTAL_BYTES * 4, imgAt);
    put32(img, RDCU_LGX_H_NEEDED_BYTES * 4, imgAt);
    return imgAt;
}

static void words(unsigned char *out, const TR_U32 *w, TR_U32 n)
{
    TR_U32 i;

    for (i = 0; i < n; i++) {
        put32(out, i * 4, w[i]);
    }
}

static TR_U32 ehci_image(TR_U32 textFlags, const char *lines)
{
    unsigned char id[36];
    unsigned char cnt[28];
    static const TR_U32 idw[9] = {
        4UL, 0xFFFFFFFFUL, 0x24CD8086UL, 0x0C032010UL, 1UL, 0UL,
        0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL
    };
    static const TR_U32 cw[7] = { 16384UL, 42UL, 0UL, 0UL, 0UL, 5UL, 0UL };

    words(id, idw, 9);
    words(cnt, cw, 7);
    img_begin(3);
    img_section(RDCU_LGX_K_TEXT, textFlags, lines, (TR_U32)strlen(lines));
    img_section(RDCU_LGX_K_COUNTS, 0, cnt, sizeof(cnt));
    img_section(RDCU_LGX_K_CTL_IDENT, 0, id, sizeof(id));
    return img_end();
}

static const char *render(const TR_LGX *x, const char *drv, int lines,
                          const char *at)
{
    TR_TEXT t;

    tr_text_init(&t, text, sizeof(text));
    tr_lgx_text(&t, x, drv, lines, at);
    return text;
}

static void test_scale(void)
{
    static const unsigned long tx[RDCU_LVL_LEVELS] = RDCU_LVL_TABLE_XHCI;
    static const unsigned long tu[RDCU_LVL_LEVELS] = RDCU_LVL_TABLE_USB;

    CHECK_EQ(RDCU_LVL_DEFAULT, 1, "the default is 1");
    CHECK_EQ(tx[0], 0, "off is the ladder's 0");
    CHECK_EQ(tx[1], 3, "normal is the ladder's 3 (port status)");
    CHECK_EQ(tx[2], 4, "diagnostic is the ladder's 4 (addresses)");
    CHECK_EQ(tu[0], 0, "off is UsbDebugLevel 0");
    CHECK_EQ(tu[1], 3, "normal is LOG_DBG");
    CHECK_EQ(tu[2], 4, "diagnostic is LOG_TRACE");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(0), 0, "rung 0 is off");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(1), 1, "rung 1 is normal");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(2), 1, "rung 2 is normal");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(3), 1, "rung 3 is normal");
    CHECK_EQ(RDCU_LVL_FROM_LADDER(4), 2, "rung 4 is diagnostic");
    CHECK(RDCU_LVL_FROM_LADDER(5) > RDCU_LVL_MAX, "rung 5 out of range");
    CHECK_EQ(RDCU_LVL_FROM_STORED(0), 0, "stored 0");
    CHECK_EQ(RDCU_LVL_FROM_STORED(1), 1, "stored 1");
    CHECK_EQ(RDCU_LVL_FROM_STORED(2), 2, "stored 2");
    CHECK_EQ(RDCU_LVL_FROM_STORED(3), 2, "stored 3 read as 2");
    CHECK_EQ(RDCU_LVL_FROM_STORED(0xFFFFFFFFUL), 2, "the largest read as 2");
    CHECK_EQ(tr_lgx_level(4), 2, "tr_lgx_level of rung 4");
    CHECK_EQ(tr_lgx_level(0xFFFFFFFFUL), -1, "no rung");
}

static void test_ehci(void)
{
    TR_LGX x;
    TR_U32 n = ehci_image(0, "usbnt: ehci: 6 ports\nusbnt: second\n");
    const char *s;

    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "an EHCI answer reads");
    CHECK_EQ(x.Read, 3, "three sections");
    CHECK(x.E[0].Inside && x.E[1].Inside && x.E[2].Inside, "all inside");
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "rdcuehci driver log") != NULL, "the heading");
    CHECK(strstr(s, "Controller:  EHCI, PCI 8086:24CD rev 10, running") != NULL,
          "the identity");
    CHECK(strstr(s, "Level:") == NULL, "no level for a core with no ladder");
    CHECK(strstr(s, "16384 bytes, 42 lines") != NULL, "the counts");
    CHECK(strstr(s, "5 older lines given up") != NULL, "the wrapped count");
    CHECK(strstr(s, "usbnt: ehci: 6 ports\r\nusbnt: second\r\n") != NULL,
          "the lines, oldest first, CR LF");
    s = render(&x, "rdcuehci", 0, "USB 2.0 Enhanced Host Controller (RDC)");
    CHECK(strstr(s, "usbnt: ehci") == NULL, "the lines left out");
    CHECK(strstr(s, "shown under USB 2.0 Enhanced Host Controller (RDC)") != NULL,
          "where they are shown");
    CHECK(strstr(s, "Controller:  EHCI") != NULL, "the identity still shown");
    s = render(&x, "rdcuehci", 0, NULL);
    CHECK(strstr(s, "one log for all its controllers.") != NULL,
          "the shared ring said");

    n = ehci_image(RDCU_LGX_S_OFF, "");
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "off reads");
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "nothing is recorded at this level") != NULL, "off said");
    n = ehci_image(RDCU_LGX_S_BUSY, "");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "busy") != NULL, "busy said");
    n = ehci_image(RDCU_LGX_S_CUT | RDCU_LGX_S_CUT_BY_MAX, "a\n");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "older lines were given up") != NULL, "cut said");
    CHECK(strstr(s, "did not fit the answer") != NULL, "cut by max said");
    n = ehci_image(0, "x\001y");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "x.y\r\n") != NULL, "a control byte as '.', LF added");
    n = ehci_image(0, "one\r\ntwo\n");
    tr_lgx_parse(img, n, &x);
    s = render(&x, "rdcuehci", 1, NULL);
    CHECK(strstr(s, "one\r\ntwo\r\n") != NULL, "a driver's CR dropped, not doubled");
}

static void test_xhci(void)
{
    unsigned char id[36];
    unsigned char ctr[16];
    static const TR_U32 idw[9] = {
        1UL, 0xFFFFFFFFUL, 0x1E318086UL, 0x0C033004UL, 1UL, 0UL, 4UL, 7UL, 1UL
    };
    static const TR_U32 cw[4] = { 3UL, 0UL, 1UL, 0UL };
    unsigned char st[8];
    TR_LGX x;
    TR_U32 n;
    const char *s;

    words(id, idw, 9);
    words(ctr, cw, 4);
    memset(st, 0, sizeof(st));
    img_begin(4);
    img_section(RDCU_LGX_K_CTL_IDENT, 0, id, sizeof(id));
    img_section(RDCU_LGX_K_XHCI_STATE, 0, st, sizeof(st));
    img_section(RDCU_LGX_K_XHCI_COUNTERS, 0, ctr, sizeof(ctr));
    img_section(RDCU_LGX_K_XHCI_NOTES, 0, "port.change=00000001\n", 21);
    put32(img, RDCU_LGX_H_FLAGS * 4, RDCU_LGX_F_NO_TEXT_RING);
    n = img_end();
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "an xHCI answer reads");
    s = render(&x, "rdcuxhci", 1, NULL);
    CHECK(strstr(s, "Controller:  xHCI, PCI 8086:1E31 rev 04, running") != NULL,
          "the identity");
    CHECK(strstr(s, "Level:       2 - diagnostic") != NULL,
          "rung 4 shown as level 2");
    CHECK(strstr(s, "value read, 7, was refused") != NULL, "a refused value");
    CHECK(strstr(s, tr_hc_name(0)) != NULL, "counter 0 by its name");
    CHECK(strstr(s, tr_hc_name(2)) != NULL, "counter 2 by its name");
    CHECK(strstr(s, tr_hc_name(1)) == NULL, "a zero counter left out");
    CHECK(strstr(s, "(2 of 4 nonzero.)") != NULL, "the count of nonzero");
    CHECK(strstr(s, "controller's log, oldest first") != NULL, "the notes");
    CHECK(strstr(s, "port.change=00000001\r\n") != NULL, "a note line");
    CHECK(strstr(s, "Text ring") == NULL, "no text ring");
}

static void test_refusals(void)
{
    TR_LGX x;
    TR_U32 n = ehci_image(0, "abc\n");

    CHECK_EQ(tr_lgx_parse(NULL, 64, &x), 0, "no buffer");
    CHECK_EQ(tr_lgx_parse(img, 63, &x), 0, "shorter than the header");
    put32(img, 0, 0x12345678UL);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another magic");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_VERSION * 4, 2);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another version");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_HEADER_BYTES * 4, 68);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another header size");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_ENTRY_BYTES * 4, 44);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "another entry size");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_ENTRIES * 4, 1000);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "a directory past the total");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_ENTRIES_AT * 4, 60);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "a directory inside the header");
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_TOTAL_BYTES * 4, 32);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 0, "a total below the header");

    /* a total past what the call returned: the size to ask */
    n = ehci_image(0, "abc\n");
    CHECK_EQ(tr_lgx_parse(img, n - 4, &x), -1, "a total past the answer");
    CHECK_EQ(x.Needed, n, "the size to ask");
    CHECK_EQ(tr_lgx_second_ask(&x), n + TR_LGX_ROOM_BYTES, "the second ask");

    /* the header alone */
    n = ehci_image(0, "abc\n");
    put32(img, RDCU_LGX_H_FLAGS * 4, RDCU_LGX_F_HEADER_ONLY);
    put32(img, RDCU_LGX_H_NEEDED_BYTES * 4, 20000);
    CHECK_EQ(tr_lgx_parse(img, n, &x), -1, "flagged header alone, whatever came");
    CHECK_EQ(tr_lgx_parse(img, 64, &x), -1, "the header alone");
    CHECK_EQ(x.Needed, 20000, "its needed bytes");
    CHECK_EQ(tr_lgx_second_ask(&x), 20000 + TR_LGX_ROOM_BYTES, "asked with room");
    x.Needed = 64;
    CHECK_EQ(tr_lgx_second_ask(&x), 0, "nothing more to ask");
    x.Needed = 0xFFFFFFF0UL;
    CHECK_EQ(tr_lgx_second_ask(&x), TR_LGX_MAX_BYTES, "the bound");

    /* a section outside the answer: read, marked, said */
    n = ehci_image(0, "abc\n");
    put32(img, 64 + RDCU_LGX_E_BYTES * 4, 100000UL);
    CHECK_EQ(tr_lgx_parse(img, n, &x), 1, "a section outside still reads");
    CHECK(!x.E[0].Inside, "marked outside");
    CHECK(strstr(render(&x, "rdcuehci", 1, NULL), "does not hold it whole") != NULL,
          "said");
    n = ehci_image(0, "abc\n");
    put32(img, 64 + RDCU_LGX_E_OFFSET * 4, 70UL);
    tr_lgx_parse(img, n, &x);
    CHECK(!x.E[0].Inside, "a section inside the directory is outside");

    /* a kind not known, passed over and counted */
    n = ehci_image(0, "abc\n");
    put32(img, 64 + 48 + RDCU_LGX_E_KIND * 4, 99UL);
    tr_lgx_parse(img, n, &x);
    CHECK(strstr(render(&x, "rdcuehci", 1, NULL),
                 "1 sections of a kind this tool does not read") != NULL,
          "an unknown kind counted");
    CHECK(strstr(text, "abc\r\n") != NULL, "the rest still read");
}

static void test_names(void)
{
    CHECK(strcmp(tr_lgx_core_name(1), "xHCI") == 0, "core 1");
    CHECK(strcmp(tr_lgx_core_name(2), "UHCI") == 0, "core 2");
    CHECK(strcmp(tr_lgx_core_name(3), "OHCI") == 0, "core 3");
    CHECK(strcmp(tr_lgx_core_name(4), "EHCI") == 0, "core 4");
    CHECK(strcmp(tr_lgx_core_name(9), "unknown") == 0, "another");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_scale();
    test_ehci();
    test_xhci();
    test_refusals();
    test_names();
    printf("\n%d checks, %d failures\n", checks, failures);
    return failures;
    }
}
