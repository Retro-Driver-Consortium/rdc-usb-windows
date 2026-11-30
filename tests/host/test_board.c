/*
 * test_board.c - an ASM4242 board's identity as Setup reads it
 * (src/installer/rdcu_inst_board.c; xHCI98's design record 0032,
 * section 12.8.15.12; roadmap task 11.31's Thunderbolt and USB4 page). This
 * project's own suite, not one of xHCI98's.
 *
 * The unit is pure C and links the driver's own known-board match
 * (cm/cm_oscp.c and the core's cm_oscs.c) as the installer does; the
 * SMBIOS tables here are made up ("TESTVND", "TESTBRD"), so no bench
 * profile may match them. What is held: the NHI's id, the rank two
 * classes are read together by, when Setup asks for the tables at all,
 * on which systems it reads the identity, when the driver can be sent the
 * handover, the helper's version line, the installer's own installs, the
 * page's line, and every route of inst_board_class with the reason it
 * gives. The SMBIOS match itself is the core's, held by its own suite
 * (rdc-usb-core's tests/xhci98/test_cm_oscs.c).
 */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_board.h"
#include "../installer/rdcu_inst_core.h"
#include "../include/cm/cm_oscp.h"

#define P "PCI\\VEN_1B21&DEV_2425"
#define U "PCI\\VEN_1B21&DEV_2421"
#define D "PCI\\VEN_1B21&DEV_2423"
#define R "PCI\\VEN_1B21&DEV_2426"
#define BAD "not a pci id"

static void put32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

/* Appends one structure with its strings, as the tables hold them. */
static void add(unsigned char *t, unsigned long *at, unsigned char type,
                unsigned char fl, const unsigned char *f,
                const char *const *str)
{
    unsigned long n;

    t[*at] = type;
    t[*at + 1] = fl;
    t[*at + 2] = 0;
    t[*at + 3] = 0;
    if (fl > 4 && f != NULL) {
        memcpy(t + *at + 4, f, (size_t)(fl - 4));
    }
    *at += fl;
    if (str == NULL || str[0] == NULL) {
        t[(*at)++] = 0;
        t[(*at)++] = 0;
        return;
    }
    for (; *str != NULL; str++) {
        n = (unsigned long)strlen(*str);
        memcpy(t + *at, *str, n + 1);
        *at += n + 1;
    }
    t[(*at)++] = 0;
}

static const char *const s0[] = { "TESTVND", "1.0", "01/02/2026", NULL };
static const char *const s2[] = { " TESTMKR ", "TESTBRD", NULL };
static const unsigned char f0[] = { 1, 2, 0, 0, 3 };
static const unsigned char f2[] = { 1, 2 };

/* The tables of a system read whole: type 1, type 0 and type 2, each long
 * enough, then the end-of-table marker. short0: the type 0 one byte short
 * of its date. Returns the table length. */
static unsigned long tables(unsigned char *t, int short0)
{
    unsigned long at = 0;

    add(t, &at, 1, 4, NULL, NULL);
    add(t, &at, 0, (unsigned char)(short0 ? 8 : 9), f0, s0);
    add(t, &at, 2, 6, f2, s2);
    add(t, &at, 127, 4, NULL, NULL);
    return at;
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    int a;
    int b;
    unsigned long why;
    unsigned long profile;

    /* ---- the NHI's id ---------------------------------------------------- */
    CHECK(inst_board_nhi(P) == 1, "the NHI's id");
    CHECK(inst_board_nhi("PCI\\VEN_1B21&DEV_2425&SUBSYS_24251B21") == 1,
          "the NHI's id with its subsystem");
    CHECK(inst_board_nhi("PCI\\VEN_1B21&DEV_2425\\1&2") == 1,
          "the NHI's id before its instance");
    CHECK(inst_board_nhi("pci\\ven_1b21&dev_2425") == 1,
          "the id without case");
    CHECK(inst_board_nhi("PCI\\VEN_1B21&DEV_24251") == 0,
          "a device id the NHI's only begins");
    CHECK(inst_board_nhi("PCI\\VEN_1B21&DEV_2426") == 0, "another function");
    CHECK(inst_board_nhi("PCI\\VEN_1234&DEV_2425") == 0, "another vendor");
    CHECK(inst_board_nhi("not a pci id") == 0, "not a PCI id");
    CHECK(inst_board_nhi("") == 0, "an empty id");
    CHECK(inst_board_nhi(NULL) == 0, "no id");

    /* ---- two classes read together --------------------------------------- */
    {
        static const int code[] = { INST_BOARD_NONE, INST_BOARD_KNOWN,
                                    INST_BOARD_UNKNOWN, INST_BOARD_UNREAD,
                                    INST_BOARD_PENDING, INST_BOARD_HELPER,
                                    INST_BOARD_LATER };
        static const int rank[] = { 0, 1, 5, 2, 4, 1, 3 };

        for (a = 0; a < 7; a++) {
            for (b = 0; b < 7; b++) {
                int w = inst_board_worse(code[a], code[b]);
                int want = rank[a] >= rank[b] ? code[a] : code[b];

                CHECK_EQ(w, want, "the worse of two classes");
            }
        }
        CHECK_EQ(inst_board_worse(INST_BOARD_KNOWN, INST_BOARD_HELPER),
                 INST_BOARD_KNOWN, "a tie keeps the first");
        CHECK_EQ(inst_board_worse(INST_BOARD_HELPER, INST_BOARD_KNOWN),
                 INST_BOARD_HELPER, "a tie keeps the first, the other way");
        CHECK_EQ(inst_board_worse(99, INST_BOARD_NONE), 99,
                 "a class not one of the six has no rank, as none has");
        CHECK_EQ(inst_board_worse(INST_BOARD_UNKNOWN, 99),
                 INST_BOARD_UNKNOWN, "a class not one of the six, the other way");
    }

    /* ---- when Setup asks, reads, sends and shows ------------------------- */
    for (a = 0; a < 8; a++) {
        int nt = a & 1;
        int tb = (a >> 1) & 1;
        int asmHost = (a >> 2) & 1;

        CHECK_EQ(inst_board_query(nt, tb, asmHost),
                 nt && tb && asmHost, "the tables asked for");
    }
    CHECK_EQ(inst_board_reads(0, 5, 0), 0, "98 SE and ME read nothing");
    CHECK_EQ(inst_board_reads(1, 5, 0), 0, "Windows 2000 reads nothing");
    CHECK_EQ(inst_board_reads(1, 5, 1), 1, "Windows XP reads it");
    CHECK_EQ(inst_board_reads(1, 6, 0), 1, "Vista reads it");
    CHECK_EQ(inst_board_reads(1, 10, 0), 1, "10 reads it");

    for (a = 0; a < 32; a++) {
        int x64 = a & 1;
        int usb = (a >> 1) & 1;
        int cm = (a >> 2) & 1;
        int now = (a >> 3) & 1;
        int cmp = (a >> 4) & 1 ? 0 : -1;

        CHECK_EQ(inst_board_sendable(x64, usb, cm, now, cmp),
                 x64 || usb || cm || (now && cmp >= 0),
                 "the driver can be sent the handover");
    }
    CHECK_EQ(inst_board_sendable(0, 0, 0, 1, -1), 0,
             "an older helper cannot be sent it");
    CHECK_EQ(inst_board_sendable(0, 0, 0, 1, 5), 1,
             "a newer helper can");

    /* The first helper with the routine service: 3.4.1.0. */
    CHECK_EQ(inst_board_hlpr_cmp(3, 4, 1, 0), 0, "3.4.1.0 itself");
    CHECK_EQ(inst_board_hlpr_cmp(3, 4, 1, 1), 0, "3.4.1.1");
    CHECK_EQ(inst_board_hlpr_cmp(3, 4, 0, 0), -1, "3.4.0.0");
    CHECK_EQ(inst_board_hlpr_cmp(3, 3, 9, 9), -1, "3.3.9.9");
    CHECK_EQ(inst_board_hlpr_cmp(3, 5, 0, 0), 0, "3.5.0.0");
    CHECK_EQ(inst_board_hlpr_cmp(4, 0, 0, 0), 0, "4.0.0.0");
    CHECK_EQ(inst_board_hlpr_cmp(2, 9, 9, 9), -1, "2.9.9.9");
    CHECK_EQ(inst_board_hlpr_cmp(0, 0, 0, 0), -1, "0.0.0.0");
    CHECK_EQ(inst_board_hlpr_cmp(65535, 65535, 65535, 65535), 0,
             "the largest");

    for (a = 0; a < 16; a++) {
        int present = a & 1;
        int refused = (a >> 1) & 1;
        int runs = (a >> 2) & 1;
        int held = (a >> 3) & 1;

        CHECK_EQ(inst_board_run_installs(present, refused, runs, held),
                 present && !refused && runs && !held,
                 "the run puts a helper in place");
    }
    CHECK_EQ(inst_board_shown(1, 1), 1, "the board's line");
    CHECK_EQ(inst_board_shown(1, 0), 0, "no board, no line");
    CHECK_EQ(inst_board_shown(0, 3), 0, "Thunderbolt not in the run");
    CHECK_EQ(inst_board_shown(1, -1), 0, "a count that is not one");

    /* ---- inst_board_class ------------------------------------------------ */
    {
        unsigned char t[256];
        unsigned char raw[512];
        unsigned long tlen = tables(t, 0);

        put32(raw, 0);
        put32(raw + 4, tlen);
        memcpy(raw + 8, t, (size_t)tlen);
        why = 0xFFFFFFFFUL;
        profile = 0xFFFFFFFFUL;
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_READ, raw,
                                  tlen + 8, &why, &profile),
                 INST_BOARD_UNKNOWN, "a table no bench profile matches");
        CHECK_EQ(why, INST_BOARD_W_MATCH, "the match's reason");
        CHECK_EQ(profile, 0, "no profile");

        /* A table the SMBIOS half refuses leaves the board unchecked. */
        tlen = tables(t, 1);
        put32(raw + 4, tlen);
        memcpy(raw + 8, t, (size_t)tlen);
        why = 0xFFFFFFFFUL;
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_READ, raw,
                                  tlen + 8, &why, &profile),
                 INST_BOARD_UNKNOWN, "a short type 0");
        CHECK(why != INST_BOARD_W_OK, "the SMBIOS half's reason");

        /* The system's parts: each route's own answer. */
        why = 0;
        profile = 0;
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_NONE, NULL, 0,
                                  &why, &profile),
                 INST_BOARD_UNREAD, "no route");
        CHECK_EQ(why, INST_BOARD_W_ROUTE, "no route's reason");
        CHECK_EQ(inst_board_class(NULL, U, D, P, INST_BOARD_R_READ, raw,
                                  tlen + 8, &why, &profile),
                 INST_BOARD_UNREAD, "no root port's id");
        CHECK_EQ(why, INST_BOARD_W_ID, "no id's reason");
        CHECK_EQ(inst_board_class(R, BAD, D, P, INST_BOARD_R_READ, raw,
                                  tlen + 8, &why, &profile),
                 INST_BOARD_UNREAD, "a bad upstream port's id");
        CHECK_EQ(why, INST_BOARD_W_ID, "the bad id's reason");
        CHECK_EQ(inst_board_class(R, U, NULL, P, INST_BOARD_R_READ, raw,
                                  tlen + 8, &why, &profile),
                 INST_BOARD_UNREAD, "no downstream port's id");
        CHECK_EQ(inst_board_class(R, U, D, "PCI\\VEN_1B21&DEV_242",
                                  INST_BOARD_R_READ, raw, tlen + 8, &why,
                                  &profile),
                 INST_BOARD_UNREAD, "an NHI id too short");

        why = 0;
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_PENDING, NULL, 0,
                                  &why, &profile),
                 INST_BOARD_PENDING, "asked, not answered");
        CHECK_EQ(why, INST_BOARD_W_OK, "pending has no fault");
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_LATER, NULL, 0,
                                  &why, &profile),
                 INST_BOARD_LATER, "to be asked at Next");
        why = 0;
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_READ, NULL, 0,
                                  &why, &profile),
                 INST_BOARD_UNREAD, "no tables given");
        CHECK_EQ(why, INST_BOARD_W_READ, "the read failed");
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_READ, raw, 7,
                                  &why, &profile),
                 INST_BOARD_UNKNOWN, "a length short of the header");
        CHECK_EQ(why, INST_BOARD_W_LENGTH, "the length's reason");
        put32(raw + 4, 100);
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_READ, raw, 107,
                                  &why, &profile),
                 INST_BOARD_UNKNOWN, "a length past the block");
        CHECK_EQ(why, INST_BOARD_W_LENGTH, "the length's reason again");
        put32(raw + 4, 0);
        CHECK_EQ(inst_board_class(R, U, D, P, INST_BOARD_R_READ, raw, 8,
                                  &why, &profile),
                 INST_BOARD_UNKNOWN, "no tables at all");
        CHECK(why != INST_BOARD_W_OK, "no tables' reason");
        CHECK_EQ(inst_board_class(R, U, D, P, 99, raw, 8, &why, &profile),
                 INST_BOARD_UNREAD, "a route not one of the seven");
        CHECK_EQ(why, INST_BOARD_W_READ, "an unknown route is no read");
    }

    printf("test_board: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
