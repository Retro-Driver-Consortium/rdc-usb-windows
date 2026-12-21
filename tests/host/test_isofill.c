/*
 * test_isofill.c - the bus driver's fill of an isochronous transfer's packet
 * lengths (src/wdm/rdcu_hcd_io.c, hcdUxOfRequest, the transfer object's
 * fill since design record 0060, step W4; rdc-usb-core's design record
 * 0063, section 6, question 1374). From rdc-usb-core e83c301 the core
 * reads each packet's Length, the owner's, and never writes it, so the fill
 * writes it from the URB's offsets by the core's XhciPipeIsoLength, as the
 * core's admission derived it before; a Length left 0 would send every
 * packet empty.
 *
 * Two parts. The site: rdcu_hcd_io.c read from the suite's stage
 * (..\wdm\rdcu_hcd_io.c; tests\run-host-tests.ps1) with comments and white
 * space taken out, the fill's line held to its text once and no Length
 * written 0. The rule: URB packet tables the dispatch accepts
 * (XhciPipeIsoCheck, rdc-usb-core's xhci_pipe.c, linked), their lengths
 * made as the fill makes them, each held to the expected bytes and to the
 * core's check of the owner's lengths as record 0063, section 6 states it
 * (each Offset + Length within the buffer and not past the next Offset),
 * restated here as the model the core's hcdIsoPackets follows.
 *
 * C89, the host build's dialect. A test of this repository's own.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/xhci.h"
#include "../include/xhci_pipe.h"
#include "test_harness.h"
#include "rdcuhost.h"
#include "../wdm/rdcu_wsvc_pure.h"

typedef unsigned char *PUCHAR;
typedef struct { ULONG PerfEnabled; } HCD_CONTROLLER, *PHCD_CONTROLLER;
typedef struct {
    PHCD_CONTROLLER Controller;
    ULONG Mapped, PieceBounced, WideIsoIn, Isoch, PieceStart, Piece, PacketRoom;
    PUCHAR Bounce, Mdl;
    struct { RDCU_XFER Xfer; } X;
} HCD_URB_XFER, *PHCD_URB_XFER;

static ULONG Flushes, Copied;
static unsigned char Client[16384], Backing[sizeof(Client)];

static PUCHAR HcdStageMdlVa(PHCD_CONTROLLER hc, PUCHAR mdl)
{
    (void)hc;
    return mdl;
}

static VOID hcdUxBounceBytes(PHCD_CONTROLLER hc, ULONG in, ULONG bytes)
{
    (void)hc;
    CHECK(in, "only IN copy-back is counted");
    Copied = bytes;
}

static VOID HcdDmaUxUnmap(PHCD_CONTROLLER hc, PHCD_URB_XFER u)
{
    (void)hc;
    Flushes++;
    memcpy(u->Mdl, Backing, u->Piece);
}

#include "test_isocopy.inc"

static void test_wide_copy(void)
{
    HCD_URB_XFER u;
    RDCU_ISO_PACKET packets[3];
    ULONG i, mapped;

    memset(&u, 0, sizeof(u));
    memset(packets, 0, sizeof(packets));
    u.Piece = sizeof(Client);
    u.Mdl = Client;
    u.Bounce = Backing;
    u.Isoch = 1;
    u.PacketRoom = u.X.Xfer.PacketCount = 3;
    u.X.Xfer.Direction = RDCU_DIR_IN;
    u.X.Xfer.Packets = packets;
    packets[0].Offset = 64;
    packets[0].Length = packets[0].Actual = 5000;
    packets[0].Status = RDCU_OK;
    packets[1].Offset = 6000;
    packets[1].Length = 5000;
    packets[1].Actual = 4500;
    packets[1].Status = RDCU_E_SHORT;
    packets[2].Offset = 12000;
    packets[2].Actual = 512;
    packets[2].Status = RDCU_E_CANCELLED;

    for (mapped = 0; mapped <= 1; mapped++) {
        static HCD_CONTROLLER enabled = {1};
        u.Controller = &enabled;
        u.Mapped = mapped;
        u.WideIsoIn = u.PieceBounced = !mapped;
        Flushes = Copied = 0;
        memset(Client, 0x5a, sizeof(Client));
        memset(Backing, mapped ? 0x5a : 0xcc, sizeof(Backing));
        memset(Backing + 64, 0xa1, 5000);
        memset(Backing + 6000, 0xb2, 4500);
        CHECK(hcdUxPieceUndo(&u, 9500), "wide IN completion can copy back");
        CHECK_EQ(Flushes, mapped, "only the mapped piece calls the HAL");
        CHECK_EQ(Copied, mapped ? 0 : 9500, "only successful Actual is copied");
        for (i = 0; i < sizeof(Client); i++) {
            unsigned char want = (i >= 64 && i < 5064) ? 0xa1
                               : (i >= 6000 && i < 10500) ? 0xb2 : 0x5a;
            if (Client[i] != want) break;
        }
        CHECK_EQ(i, sizeof(Client), "wide IN preserves gap, short, failed and tail sentinels");
    }
}

/* The file's bytes with block and line comments, spaces, tabs, CRs and LFs
   taken out, NUL-ended, a string literal's bytes kept as they are; NULL
   when it cannot be read (test_platctl.c's reader). */
static char *slurp_code(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *raw;
    char *b;
    long n;
    size_t got;
    size_t i;
    size_t o = 0;
    int in_str = 0;

    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0L, SEEK_END);
    n = ftell(f);
    fseek(f, 0L, SEEK_SET);
    raw = (char *)malloc((size_t)n + 1);
    b = (char *)malloc((size_t)n + 1);
    if (raw == NULL || b == NULL) {
        free(raw);
        free(b);
        fclose(f);
        return NULL;
    }
    got = fread(raw, 1, (size_t)n, f);
    raw[got] = '\0';
    fclose(f);
    for (i = 0; i < got; i++) {
        char c = raw[i];

        if (in_str) {
            b[o++] = c;
            if (c == '\\' && i + 1 < got) {
                b[o++] = raw[++i];
            } else if (c == '"') {
                in_str = 0;
            }
            continue;
        }
        if (c == '"') {
            in_str = 1;
            b[o++] = c;
            continue;
        }
        if (c == '/' && i + 1 < got && raw[i + 1] == '*') {
            i += 2;
            while (i + 1 < got && !(raw[i] == '*' && raw[i + 1] == '/')) {
                i++;
            }
            i++;
            continue;
        }
        if (c == '/' && i + 1 < got && raw[i + 1] == '/') {
            while (i < got && raw[i] != '\n') {
                i++;
            }
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        b[o++] = c;
    }
    b[o] = '\0';
    free(raw);
    return b;
}

static int count_of(const char *text, const char *what)
{
    int n = 0;
    const char *p = text;
    size_t l = strlen(what);

    while ((p = strstr(p, what)) != NULL) {
        n++;
        p += l;
    }
    return n;
}

/* The fill's text, in the order it stands in hcdUxOfRequest. */
static const char *const fillSteps[] = {
    "staticLONGhcdUxOfRequest(PHCD_CONTROLLERhc,PHCD_URB_XFERu,constHCD_IO_REQUEST*req)",
    "t->Length=req->Length;",
    "it=&((PURB)u->Urb)->UrbIsochronousTransfer;"
    "t->Packets=(RDCU_ISO_PACKET*)(u->Pages+u->PageRoom);",
    "for(i=0;i<it->NumberOfPackets&&i<u->PacketRoom;i++){"
    "t->Packets[i].Offset=it->IsoPacket[i].Offset;"
    "t->Packets[i].Length=XhciPipeIsoLength((constXHCI_PIPE_ISO_PACKET*)it->IsoPacket,it->NumberOfPackets,req->Length,i);"
    "t->Packets[i].Actual=0;"
    "t->Packets[i].Status=RDCU_OK;"
};

static void test_site(void)
{
    char *code = slurp_code("../wdm/rdcu_hcd_io.c");
    const char *at;
    const char *p;
    size_t s;

    CHECK(code != NULL, "rdcu_hcd_io.c read");
    if (code == NULL) {
        return;
    }
    for (s = 0; s < sizeof(fillSteps) / sizeof(fillSteps[0]); s++) {
        CHECK_EQ(count_of(code, fillSteps[s]), 1, fillSteps[s]);
    }
    /* each step after the one before it, the function's head first */
    at = strstr(code, fillSteps[0]);
    for (s = 1; at != NULL && s < sizeof(fillSteps) / sizeof(fillSteps[0]); s++) {
        p = strstr(at, fillSteps[s]);
        CHECK(p != NULL, "the fill's steps in order in hcdUxOfRequest");
        at = p;
    }
    /* no contract packet's Length written anywhere else, and never 0 (a
       refused URB's own packets are another matter: HcdIoIsoRefused) */
    CHECK_EQ(count_of(code, "Packets[i].Length="), 1, "one write of a packet's Length");
    CHECK_EQ(count_of(code, "Packets[i].Length=0;"), 0, "no packet's Length written 0");
    free(code);
}

/* The contract's packet as the fill writes it (rdcuhost.h, RDCU_ISO_PACKET):
   the two members the core's check reads. */
typedef struct {
    ULONG Offset;
    ULONG Length;
} PACKET;

/* The fill over a URB table, as hcdUxOfRequest makes it. */
static void fill(const XHCI_PIPE_ISO_PACKET *urb, ULONG count,
                 ULONG bufferLength, PACKET *out)
{
    ULONG i;

    for (i = 0; i < count; i++) {
        out[i].Offset = urb[i].Offset;
        out[i].Length = XhciPipeIsoLength(urb, count, bufferLength, i);
    }
}

/* The core's check of the owner's lengths (record 0063, section 6): 1 when
   it takes the list. maxPacket 0: unbounded. */
static int core_takes(const PACKET *p, ULONG count, ULONG bufferLength,
                      ULONG maxPacket)
{
    ULONG i;

    if (count == 0 || bufferLength == 0) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (p[i].Offset > bufferLength ||
            p[i].Length > bufferLength - p[i].Offset ||
            (i + 1 < count && p[i + 1].Offset < p[i].Offset) ||
            (i + 1 < count && p[i + 1].Offset - p[i].Offset < p[i].Length)) {
            return 0;
        }
        if (maxPacket != 0 && p[i].Length > maxPacket) {
            return 0;
        }
    }
    return 1;
}

typedef struct {
    const char *What;
    ULONG Count;
    ULONG Buffer;
    ULONG Offsets[8];
    ULONG Want[8];
} CASE;

static const CASE cases[] = {
    { "three packets of 192 bytes", 3, 576, { 0, 192, 384 }, { 192, 192, 192 } },
    { "uneven packets", 4, 1000, { 0, 100, 350, 351 }, { 100, 250, 1, 649 } },
    { "one packet, the whole buffer", 1, 1023, { 0 }, { 1023 } },
    { "an empty packet between two", 3, 64, { 0, 32, 32 }, { 32, 0, 32 } },
    { "the last packet empty", 2, 64, { 0, 64 }, { 64, 0 } },
    { "the first packet past offset 0", 2, 96, { 16, 48 }, { 32, 48 } },
    { "eight packets of 8 bytes", 8, 64, { 0, 8, 16, 24, 32, 40, 48, 56 }, { 8, 8, 8, 8, 8, 8, 8, 8 } }
};

static void test_rule(void)
{
    XHCI_PIPE_ISO_PACKET urb[8];
    PACKET p[8];
    ULONG c;
    ULONG i;
    ULONG sum;
    char what[96];

    for (c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
        const CASE *k = &cases[c];

        for (i = 0; i < k->Count; i++) {
            urb[i].Offset = k->Offsets[i];
            urb[i].Length = 0xA5A5A5A5UL;   /* the client's, never read */
            urb[i].Status = 0;
        }
        CHECK_EQ(XhciPipeIsoCheck(urb, k->Count, k->Buffer, 62, 0), XHCI_PIPE_OK, k->What);
        fill(urb, k->Count, k->Buffer, p);
        sum = 0;
        for (i = 0; i < k->Count; i++) {
            sprintf(what, "%s: packet %lu", k->What, (unsigned long)i);
            CHECK_EQ(p[i].Offset, k->Offsets[i], what);
            CHECK_EQ(p[i].Length, k->Want[i], what);
            sum += p[i].Length;
        }
        CHECK_EQ(sum, k->Buffer - k->Offsets[0], k->What);
        CHECK_EQ(core_takes(p, k->Count, k->Buffer, 0), 1, k->What);
    }

    /* the lengths bound by the endpoint's largest packet, as the core
       holds them to its Max ESIT Payload */
    for (i = 0; i < 3; i++) {
        urb[i].Offset = cases[0].Offsets[i];
    }
    fill(urb, 3, 576, p);
    CHECK_EQ(core_takes(p, 3, 576, 192), 1, "192-byte packets, a 192-byte bound");
    CHECK_EQ(core_takes(p, 3, 576, 191), 0, "192-byte packets, a 191-byte bound");

    /* the model holds what record 0063 refuses: a Length past the next
       offset or the buffer */
    p[0].Length = 193;
    CHECK_EQ(core_takes(p, 3, 576, 0), 0, "a Length past the next offset");
    p[0].Length = 192;
    p[2].Length = 193;
    CHECK_EQ(core_takes(p, 3, 576, 0), 0, "the last Length past the buffer");
}

static void test_narrow_urb_counts(void)
{
    static const ULONG counts[] = {31, 32, 62, 63, 112, 113};
    XHCI_PIPE_ISO_PACKET urb[113];
    PACKET packets[113];
    ULONG i, j, count, limit;

    for (i = 0; i < sizeof(counts) / sizeof(counts[0]); i++) {
        count = counts[i];
        limit = i < 4 ? 62 : 112;
        for (j = 0; j < count; j++) {
            urb[j].Offset = j * 4096UL;
        }
        CHECK_EQ(XhciPipeIsoCheck(urb, count, count * 4096UL, 128, 0),
                 XHCI_PIPE_OK, "WDM parser takes the complete narrow URB");
        fill(urb, count, count * 4096UL, packets);
        CHECK_EQ(packets[count - 1].Length, 4096, "last interval length");
        CHECK(core_takes(packets, count, count * 4096UL, 4096),
              "each narrow packet fits the pipe payload");
        CHECK_EQ(XhciPipeIsoCheck(urb, count, count * 4096UL, limit, 4096) ==
                 XHCI_PIPE_OK, count <= limit, "pool or page count boundary");
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_wide_copy();
    test_narrow_urb_counts();
    test_site();
    test_rule();
    printf("test_isofill: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
