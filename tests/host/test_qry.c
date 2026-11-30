/*
 * test_qry.c - the host suite of rdcu_qry.c's query answer builder
 * (src/wdm/rdcu_qry.c, rdcu_qryb.h; IOCTL_RDCU_QUERY's answer,
 * src/include/rdcu_qry.h). The unit is pure and DDK-free, so it runs on
 * the host as it stands.
 *
 * What it holds: every framing branch of XhciQryAnswer - a NULL buffer and
 * a room under the version 1 header, the header alone in a room under the
 * whole, the whole answer, and the boundary at each - over every buffer
 * tier (the counters, the log, the PCI configuration, the transport part
 * and the ports part); the header's read-backs of what was asked; and
 * *info's byte count on every return. The answer's flags and each part's
 * placement are read back with Le(), as a reader takes them, never through
 * a structure overlay.
 *
 * C89, built by tests/run-host-tests.ps1.
 */

#include <stdio.h>
#include "../wdm/rdcu_qryb.h"
#include "test_harness.h"

#define BIG 21000UL

static UCHAR Out[BIG];
static UCHAR Ref[BIG];
static UCHAR Ring[XHQ_LOG_MAX];
static UCHAR Pci[XHQ_PCI_BYTES];
static ULONG Ctr[512];
static ULONG Fields[XHQ_FIELDS_WORDS];

/* A little-endian word of the answer, as rdcu_qry.h defines a field. */
static ULONG Le(const UCHAR *b, ULONG off)
{
    return (ULONG)b[off] | ((ULONG)b[off + 1] << 8) |
           ((ULONG)b[off + 2] << 16) | ((ULONG)b[off + 3] << 24);
}

static void Fill(UCHAR *b, ULONG n, UCHAR v)
{
    ULONG i;

    for (i = 0; i < n; i++) {
        b[i] = v;
    }
}

/* 1 when b[from..to) is all v. */
static int AllAre(const UCHAR *b, ULONG from, ULONG to, UCHAR v)
{
    ULONG i;

    for (i = from; i < to; i++) {
        if (b[i] != v) {
            return 0;
        }
    }
    return 1;
}

/* 1 when the bytes at off are s. */
static int Same(const UCHAR *b, ULONG off, const char *s, ULONG n)
{
    ULONG i;

    for (i = 0; i < n; i++) {
        if (b[off + i] != (UCHAR)s[i]) {
            return 0;
        }
    }
    return 1;
}

/* The answer's whole size, as its header states it. */
static ULONG WholeOf(ULONG room, const XHCI_QRY_IN *in, ULONG *info)
{
    ULONG r;

    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, room, in, info);
    if (r != XHQ_ANS_HEADER && r != XHQ_ANS_WHOLE) {
        return r;
    }
    return Le(Out, XHQ_O_BYTES);
}

/* The flags of an answer, read from a header that always fits. */
static ULONG FlagsOf(const XHCI_QRY_IN *in)
{
    UCHAR b[XHQ_HDR_BYTES];
    ULONG info = 0;
    ULONG r;

    Fill(b, sizeof b, 0xAA);
    r = XhciQryAnswer(b, XHQ_HDR_BYTES, in, &info);
    if ((r != XHQ_ANS_HEADER && r != XHQ_ANS_WHOLE) ||
        info != XHQ_HDR_BYTES) {
        return 0xFFFFFFFFUL;
    }
    return Le(b, XHQ_O_FLAGS);
}

/* Every field zero, as XHCI_QRY_IN's comments describe a quiet driver. */
static const XHCI_QRY_IN Zero;

static XHCI_QRY_IN Base(void)
{
    return Zero;
}

/*
 * The framing tiers: too small, the header alone in a room under the whole,
 * the whole answer, and each boundary. The fixture's whole is 183 bytes.
 */
static void test_tiers(void)
{
    XHCI_QRY_IN in = Base();
    ULONG word = 0xA1B2C3D4UL;
    ULONG info;
    ULONG r;
    ULONG i;

    in.Verbosity = 1;
    in.Counters = &word;
    in.CounterWords = 1;
    in.PciState = XHQ_PCI_ABSENT;
    in.XportRecords = 2;
    in.Ports = 3;

    info = 12345;
    r = XhciQryAnswer(NULL, 200, &in, &info);
    CHECK_EQ(r, XHQ_ANS_TOO_SMALL, "a NULL buffer is too small");
    CHECK_EQ(info, 0, "and reports no bytes");

    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, 0, &in, &info);
    CHECK_EQ(r, XHQ_ANS_TOO_SMALL, "a room of 0");
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES_V1 - 1, &in, &info);
    CHECK_EQ(r, XHQ_ANS_TOO_SMALL, "one byte under the version 1 header");
    CHECK_EQ(info, 0, "nothing written");
    CHECK(AllAre(Out, 0, BIG, 0xAA), "the buffer untouched");

    /* 64: the first 64 bytes of the header, and nothing else */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES_V1, &in, &info);
    CHECK_EQ(r, XHQ_ANS_HEADER, "a room of 64 is the header alone");
    CHECK_EQ(info, XHQ_HDR_BYTES_V1, "64 bytes written");
    CHECK_EQ(Le(Out, XHQ_O_MAGIC), XHQ_MAGIC, "the magic");
    CHECK_EQ(Le(Out, XHQ_O_VERSION), XHQ_VERSION, "the version");
    CHECK_EQ(Le(Out, XHQ_O_BYTES), 183, "the size to ask for");
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), XHQ_F_COUNTERS, "the flags at 64");
    CHECK_EQ(Out[XHQ_HDR_BYTES_V1], 0xAA, "nothing at byte 64");

    /* 88, version 3's header, and 95: still the first 64 */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES_V3, &in, &info);
    CHECK_EQ(r, XHQ_ANS_HEADER, "a room of version 3's header");
    CHECK_EQ(info, XHQ_HDR_BYTES_V1, "64 bytes in a room of 88");
    CHECK_EQ(Out[XHQ_HDR_BYTES_V1], 0xAA, "nothing past 64 in 88");
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES - 1, &in, &info);
    CHECK_EQ(r, XHQ_ANS_HEADER, "a room under the full header");
    CHECK_EQ(info, XHQ_HDR_BYTES_V1, "still 64 bytes");
    CHECK_EQ(Out[XHQ_HDR_BYTES_V1], 0xAA, "nothing past it");

    /* 96: the full header; the rest of the answer still does not fit */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES, &in, &info);
    CHECK_EQ(r, XHQ_ANS_HEADER, "a room of 96 in a whole of 183");
    CHECK_EQ(info, XHQ_HDR_BYTES, "96 bytes written");
    CHECK_EQ(Le(Out, XHQ_O_BYTES), 183, "the size to ask for");
    CHECK_EQ(Le(Out, XHQ_O_VERSION), XHQ_VERSION, "the version");
    CHECK_EQ(Le(Out, XHQ_O_CTR_OFFSET), XHQ_HDR_BYTES, "the counters' offset");
    CHECK_EQ(Le(Out, XHQ_O_CTR_BYTES), 4, "the counters' bytes");
    CHECK_EQ(Le(Out, XHQ_O_LOG_OFFSET), 100, "the log's offset");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 0, "the log's bytes");
    CHECK_EQ(Le(Out, XHQ_O_PCI_OFFSET), 100, "the PCI part's offset");
    CHECK_EQ(Le(Out, XHQ_O_PCI_BYTES), 0, "the PCI part's bytes");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_OFFSET), 100, "the transport part's offset");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_BYTES), 80, "two records");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_RECORD), XHQ_XPORT_RECORD_BYTES,
             "the record size");
    CHECK_EQ(Le(Out, XHQ_O_PORTS_OFFSET), 180, "the ports part's offset");
    CHECK_EQ(Le(Out, XHQ_O_PORTS_BYTES), 3, "the ports part's bytes");
    CHECK_EQ(Le(Out, XHQ_O_VERBOSITY), 1, "the level applied");
    CHECK_EQ(Le(Out, XHQ_O_PCI_STATE), XHQ_PCI_ABSENT, "the PCI state");
    CHECK_EQ(Out[100], 0xAA, "nothing past the header");

    /* one byte under the whole: still the header alone */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, 182, &in, &info);
    CHECK_EQ(r, XHQ_ANS_HEADER, "one byte under the whole");
    CHECK_EQ(info, XHQ_HDR_BYTES, "the header alone");
    CHECK_EQ(Out[96], 0xAA, "no counters");

    /* the whole answer, and the byte past it untouched */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, 183, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the whole answer at exactly its size");
    CHECK_EQ(info, 183, "183 bytes written");
    CHECK_EQ(Le(Out, XHQ_O_BYTES), 183, "the whole size");
    CHECK_EQ(Le(Out, 96), word, "the one counter word");
    CHECK_EQ(Le(Out, 100), 0, "the log's first zero");
    CHECK_EQ(Out[182], 0, "the last ports byte");
    CHECK_EQ(Out[183], 0xAA, "nothing past the whole");

    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, 200, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "a room past the whole");
    CHECK_EQ(info, 183, "still the whole answer");
    CHECK_EQ(Out[183], 0xAA, "nothing past the whole");

    /* the bytes at 64 in a room of 64 are the first 64 of the full header */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the reference answer");
    for (i = 0; i < XHQ_HDR_BYTES; i++) {
        Ref[i] = Out[i];
    }
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES_V1, &in, &info);
    CHECK(Same(Out, 0, (const char *)Ref, XHQ_HDR_BYTES_V1),
          "the version 1 header is the full header's first 64");
    CHECK_EQ(Le(Out, XHQ_O_BYTES), 183, "still the size to ask for");
}

/* A quiet driver: a whole answer of the header alone. */
static void test_empty(void)
{
    XHCI_QRY_IN in = Base();
    ULONG info;
    ULONG r;

    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "an empty answer is whole at the header");
    CHECK_EQ(info, XHQ_HDR_BYTES, "96 bytes");
    CHECK_EQ(Le(Out, XHQ_O_MAGIC), XHQ_MAGIC, "the magic");
    CHECK_EQ(Le(Out, XHQ_O_VERSION), XHQ_VERSION, "the version");
    CHECK_EQ(Le(Out, XHQ_O_BYTES), XHQ_HDR_BYTES, "the whole size");
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), 0, "no flags");
    CHECK_EQ(Le(Out, XHQ_O_CTR_OFFSET), XHQ_HDR_BYTES, "the counters' offset");
    CHECK_EQ(Le(Out, XHQ_O_CTR_BYTES), 0, "no counters");
    CHECK_EQ(Le(Out, XHQ_O_LOG_OFFSET), XHQ_HDR_BYTES, "the log's offset");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 0, "no log");
    CHECK_EQ(Le(Out, XHQ_O_PCI_OFFSET), XHQ_HDR_BYTES, "the PCI part's offset");
    CHECK_EQ(Le(Out, XHQ_O_PCI_BYTES), 0, "no PCI part");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_OFFSET), XHQ_HDR_BYTES,
             "the transport part's offset");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_BYTES), 0, "no transport part");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_RECORD), XHQ_XPORT_RECORD_BYTES,
             "the record size is stated anyway");
    CHECK_EQ(Le(Out, XHQ_O_PORTS_OFFSET), XHQ_HDR_BYTES,
             "the ports part's offset");
    CHECK_EQ(Le(Out, XHQ_O_PORTS_BYTES), 0, "no ports part");
    CHECK_EQ(Out[XHQ_HDR_BYTES], 0xAA, "nothing past the header");

    /* a room of the header gets it whole */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "a room of exactly the whole");
    CHECK_EQ(info, XHQ_HDR_BYTES, "96 bytes");
}

/* The flags, level by level and fact by fact. */
static void test_flags(void)
{
    XHCI_QRY_IN in = Base();

    CHECK_EQ(FlagsOf(&in), 0, "a quiet driver has no flags");
    in.Refused = 1;
    CHECK_EQ(FlagsOf(&in), XHQ_F_REFUSED, "the read value was refused");
    in.Refused = 0;
    in.Started = 1;
    CHECK_EQ(FlagsOf(&in), XHQ_F_STARTED, "the controller is started");
    in.Started = 7;
    CHECK_EQ(FlagsOf(&in), XHQ_F_STARTED, "any non-zero is started");
    in.Started = 0;
    in.Terminal = 1;
    CHECK_EQ(FlagsOf(&in), 0, "one failure with a recovery owed is not failed");
    in.Terminal = XHQ_TERMINAL_LATCHED;
    CHECK_EQ(FlagsOf(&in), XHQ_F_FAILED, "latched is failed");
    in.Terminal = 3;
    CHECK_EQ(FlagsOf(&in), XHQ_F_FAILED, "contained is failed");
    in.Terminal = 0xFFFFFFFFUL;
    CHECK_EQ(FlagsOf(&in), XHQ_F_FAILED, "the lost message is failed");
    in.Terminal = 0;
    in.Verbosity = 1;
    CHECK_EQ(FlagsOf(&in), 0, "level 1 alone serves no counters here");
    in.Verbosity = 2;
    CHECK_EQ(FlagsOf(&in), XHQ_F_RECORDING, "level 2 records");
    in.Verbosity = 3;
    CHECK_EQ(FlagsOf(&in), XHQ_F_RECORDING, "level 3 records");
    in.Emitted = 1;
    CHECK_EQ(FlagsOf(&in), XHQ_F_RECORDING | XHQ_F_EMITTED,
             "the debug view drains the ring");
    in.Verbosity = 1;
    CHECK_EQ(FlagsOf(&in), 0, "emitted alone is no level 2 flag");
    in.Emitted = 0;
    in.Verbosity = 4;
    CHECK_EQ(FlagsOf(&in), XHQ_F_RECORDING | XHQ_F_WITHHELD |
             XHQ_F_ADDRESSES, "level 4 serves addresses, withheld beside them");
    in.Verbosity = 3;
    in.Refused = 1;
    in.Started = 1;
    in.Terminal = 2;
    CHECK_EQ(FlagsOf(&in), XHQ_F_RECORDING | XHQ_F_REFUSED |
             XHQ_F_STARTED | XHQ_F_FAILED, "every fact together");
}

/* The counters tier: what level 1 serves, the cap, and the refusal. */
static void test_counters(void)
{
    XHCI_QRY_IN in = Base();
    ULONG word = 0x01020304UL;
    ULONG info;
    ULONG r;
    ULONG i;

    for (i = 0; i < 512; i++) {
        Ctr[i] = i * 7UL + 1UL;
    }

    in.Verbosity = 1;
    in.Counters = &word;
    in.CounterWords = 1;
    CHECK_EQ(WholeOf(BIG, &in, &info), 100, "one word of counters");
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer");
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), XHQ_F_COUNTERS, "the counters' flag");
    CHECK_EQ(Le(Out, XHQ_O_CTR_OFFSET), XHQ_HDR_BYTES, "after the header");
    CHECK_EQ(Le(Out, XHQ_O_CTR_BYTES), 4, "one word");
    CHECK_EQ(Le(Out, 96), word, "little-endian, as given");

    in.CounterWords = 512;
    in.Counters = Ctr;
    CHECK_EQ(WholeOf(BIG, &in, &info), 2144, "the whole block");
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer");
    CHECK_EQ(Le(Out, XHQ_O_CTR_BYTES), 2048, "512 words");
    CHECK_EQ(Le(Out, 96), Ctr[0], "the first word");
    CHECK_EQ(Le(Out, 96 + 2044), Ctr[511], "the last word");
    CHECK_EQ(Le(Out, XHQ_O_LOG_OFFSET), 2144, "the log follows the block");

    in.CounterWords = 513;
    CHECK_EQ(FlagsOf(&in), 0, "513 words are refused, not cut");
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "and the block is not served");

    in.CounterWords = 512;
    in.Verbosity = 0;
    CHECK_EQ(FlagsOf(&in), 0, "no counters below level 1");
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "and no block");

    in.Verbosity = 1;
    in.Counters = NULL;
    CHECK_EQ(FlagsOf(&in), 0, "no block, no counters");
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "and none served");

    in.Counters = Ctr;
    in.CounterWords = 0;
    CHECK_EQ(FlagsOf(&in), XHQ_F_COUNTERS, "a block of no words is a block");
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "of no bytes");
}

/* The log tier: the ring's shape, its wrap, and its text. */
static void test_ring(void)
{
    XHCI_QRY_IN in = Base();
    ULONG info;
    ULONG r;
    ULONG i;

    Fill(Ring, XHQ_LOG_MAX, 0xAA);

    in.Verbosity = 2;
    in.Ring = Ring;
    Ring[0] = 'a';
    Ring[1] = 'b';
    Ring[2] = 'c';
    Ring[3] = '\n';
    in.RingBytes = 16;
    in.Head = 4;
    in.Used = 4;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer with a log");
    CHECK_EQ(info, 100, "96 bytes and four of log");
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), XHQ_F_RECORDING, "recording");
    CHECK_EQ(Le(Out, XHQ_O_LOG_OFFSET), 96, "the log after the header");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 4, "four bytes");
    CHECK(Same(Out, 96, "abc\n", 4), "oldest first");

    /* the ring wrapped: the four bytes before Head, in ring order */
    Fill(Ring, 8, '.');
    Ring[6] = 'w';
    Ring[7] = 'x';
    Ring[0] = 'y';
    Ring[1] = 'z';
    in.RingBytes = 8;
    in.Head = 2;
    in.Used = 4;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer around the wrap");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 4, "four bytes");
    CHECK(Same(Out, 96, "wxyz", 4), "in the ring's own order");

    /* a full ring, the whole of it between the two ends */
    Fill(Ring, 8, '.');
    Ring[3] = '0';
    Ring[4] = '1';
    Ring[5] = '2';
    Ring[6] = '3';
    Ring[7] = '4';
    Ring[0] = '5';
    Ring[1] = '6';
    Ring[2] = '7';
    in.Head = 3;
    in.Used = 8;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 8, "the whole ring");
    CHECK(Same(Out, 96, "01234567", 8), "oldest first");

    /* a used count past the ring's size: no log at all */
    in.Used = 9;
    CHECK_EQ(FlagsOf(&in), XHQ_F_RECORDING, "still recording");
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "but nothing served");

    /* a ring that is no power of two, empty, too big, or absent: no log */
    in.Used = 3;
    in.RingBytes = 3;
    in.Head = 3;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "a ring of 3 bytes is no ring");
    in.RingBytes = 0;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "a ring of 0 bytes");
    in.RingBytes = 12;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "a ring of 12 bytes");
    in.RingBytes = 32768;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "a ring past the log's maximum");
    in.RingBytes = 8;
    in.Ring = NULL;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "no ring, no log");

    /* the largest ring serves the whole of it */
    Fill(Ring, XHQ_LOG_MAX, 'a');
    in.Ring = Ring;
    in.RingBytes = XHQ_LOG_MAX;
    in.Used = XHQ_LOG_MAX;
    in.Head = 0;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer of the largest ring");
    CHECK_EQ(info, 96 + XHQ_LOG_MAX, "the header and the whole ring");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), XHQ_LOG_MAX, "every byte");
    CHECK_EQ(Out[96], 'a', "the first");
    CHECK_EQ(Out[96 + XHQ_LOG_MAX - 1], 'a', "the last");

    /* below level 2 the ring is not recording and not served */
    in.Used = 4;
    in.Head = 4;
    in.RingBytes = 16;
    in.Verbosity = 1;
    CHECK_EQ(FlagsOf(&in), 0, "level 1 does not record");
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "and serves no log");

    /* the text: a byte outside 0x20 to 0x7E, CR and LF, is a '.' */
    in.Verbosity = 2;
    Ring[0] = 0x00;
    Ring[1] = 0x1F;
    Ring[2] = 0x20;
    Ring[3] = 0x7E;
    Ring[4] = 0x7F;
    Ring[5] = 0x0D;
    Ring[6] = 0x0A;
    Ring[7] = 'A';
    in.RingBytes = 16;
    in.Head = 8;
    in.Used = 8;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer of the text");
    CHECK(Same(Out, 96, ".. ~.\r\nA", 8), "the unprintable bytes dotted");

    /* every size between: the parts after the log move with it */
    in.Used = 0;
    in.Ports = 5;
    in.XportRecords = 1;
    i = 96 + 40 + 5;
    CHECK_EQ(WholeOf(BIG, &in, &info), i, "an empty log leaves the parts");
    in.Used = 8;
    CHECK_EQ(WholeOf(BIG, &in, &info), i + 8, "and eight bytes push them on");
    CHECK_EQ(Le(Out, XHQ_O_PORTS_OFFSET), 96 + 8 + 40, "the ports' offset");
    CHECK_EQ(Le(Out, XHQ_O_LOG_OFFSET), 96, "the log's own");
}

/* The log cut: the oldest bytes may be a record's tail. */
static void test_cut(void)
{
    XHCI_QRY_IN in = Base();
    ULONG info;
    ULONG r;

    Fill(Ring, 16, '.');
    Ring[0] = 'a';
    Ring[1] = 'a';
    Ring[2] = '\n';
    Ring[3] = 'b';
    Ring[4] = 'b';
    Ring[5] = '\n';
    Ring[6] = 'c';
    Ring[7] = 'c';
    in.Verbosity = 2;
    in.Ring = Ring;
    in.RingBytes = 16;
    in.Head = 8;
    in.Used = 8;
    in.Dropped = 1;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer cut to a record");
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), XHQ_F_RECORDING | XHQ_F_LOG_CUT,
             "the cut's flag");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 5, "from the next record");
    CHECK(Same(Out, 96, "bb\ncc", 5), "the tail is not shown");

    /* the drain makes the same cut */
    in.Dropped = 0;
    in.Emitted = 1;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), XHQ_F_RECORDING | XHQ_F_EMITTED |
             XHQ_F_LOG_CUT, "emitted cuts too");
    CHECK(Same(Out, 96, "bb\ncc", 5), "the same bytes");

    /* no line end in the window: no record's head, so no log */
    Fill(Ring, 16, 'x');
    in.Emitted = 0;
    in.Dropped = 1;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer of a record's tail alone");
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), XHQ_F_RECORDING | XHQ_F_LOG_CUT,
             "the cut's flag still");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 0, "and no log");
    CHECK_EQ(info, 96, "the header alone");

    /* a line end first: the record begins after it */
    Ring[0] = '\n';
    Ring[1] = 'x';
    Ring[2] = 'y';
    Ring[3] = 'z';
    in.Head = 4;
    in.Used = 4;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 3, "three bytes after the line end");

    /* nothing dropped or drained: the whole window, the line ends kept */
    Fill(Ring, 16, 'x');
    Ring[1] = '\n';
    Ring[2] = '\n';
    in.Dropped = 0;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(Le(Out, XHQ_O_FLAGS), XHQ_F_RECORDING, "no cut");
    CHECK_EQ(Le(Out, XHQ_O_LOG_BYTES), 4, "every byte");

    /* an empty window is no cut, whatever was dropped */
    in.Used = 0;
    in.Dropped = 1;
    CHECK_EQ(FlagsOf(&in), XHQ_F_RECORDING, "no cut on an empty log");

    /* and below level 2 the ring is not used, so neither is the cut */
    in.Used = 4;
    in.Verbosity = 1;
    CHECK_EQ(FlagsOf(&in), 0, "no cut below level 2");
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "no log below level 2");
}

/* The PCI configuration tier: served at every level, only when read. */
static void test_pci(void)
{
    XHCI_QRY_IN in = Base();
    ULONG info;
    ULONG r;
    ULONG i;

    for (i = 0; i < XHQ_PCI_BYTES; i++) {
        Pci[i] = (UCHAR)i;
    }

    in.Pci = Pci;
    in.PciState = XHQ_PCI_READ;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer with configuration space");
    CHECK_EQ(info, XHQ_HDR_BYTES + XHQ_PCI_BYTES, "96 and 256");
    CHECK_EQ(Le(Out, XHQ_O_PCI_BYTES), XHQ_PCI_BYTES, "256 bytes");
    CHECK_EQ(Le(Out, XHQ_O_PCI_OFFSET), XHQ_HDR_BYTES, "after the header");
    CHECK_EQ(Le(Out, XHQ_O_PCI_STATE), XHQ_PCI_READ, "the state read");
    CHECK_EQ(Out[96], 0, "the first byte");
    CHECK_EQ(Out[96 + 255], 255, "the last");

    /* every other state serves none, whatever is beside it */
    in.PciState = XHQ_PCI_FAILED;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "a refused read serves none");
    in.PciState = XHQ_PCI_ABSENT;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "an absent controller serves none");

    /* and a read with no bytes to show serves none */
    in.PciState = XHQ_PCI_READ;
    in.Pci = NULL;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96, "a read with no block");

    /* after the counters and the log */
    in.Pci = Pci;
    in.Verbosity = 2;
    in.Counters = Ctr;
    in.CounterWords = 1;
    in.Ring = Ring;
    in.RingBytes = 16;
    Ring[0] = 'a';
    Ring[1] = 'b';
    Ring[2] = 'c';
    Ring[3] = 'd';
    in.Head = 4;
    in.Used = 4;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 4 + 4 + 256,
             "the configuration after the two");
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(Le(Out, XHQ_O_PCI_OFFSET), 104, "its offset");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_OFFSET), 360, "what follows it");
    CHECK_EQ(Out[104], 0, "its first byte");
    CHECK_EQ(Out[104 + 255], 255, "its last");

    /* level 4 serves it as levels 2 and 3 do */
    in.Verbosity = 4;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 4 + 4 + 256,
             "level 4 serves it too");
}

/* The transport and ports tiers: counted, clamped, and placed last. */
static void test_parts(void)
{
    XHCI_QRY_IN in = Base();
    ULONG info;
    ULONG r;

    in.XportRecords = 5;
    in.Ports = 7;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 200 + 7, "five records and seven");
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_OFFSET), 96, "the transport after the header");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_BYTES), 200, "five records");
    CHECK_EQ(Le(Out, XHQ_O_XPORT_RECORD), 40, "forty bytes each");
    CHECK_EQ(Le(Out, XHQ_O_PORTS_OFFSET), 296, "the ports after it");
    CHECK_EQ(Le(Out, XHQ_O_PORTS_BYTES), 7, "seven ports");
    CHECK(AllAre(Out, 96, 303, 0), "both parts are zero for the caller");

    in.XportRecords = XHQ_XPORT_MAX;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 1280 + 7, "the records' maximum");
    in.XportRecords = XHQ_XPORT_MAX + 1;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 1280 + 7, "one past is the maximum");
    in.XportRecords = 0xFFFFFFFFUL;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 1280 + 7, "and so is the largest");

    in.XportRecords = 0;
    in.Ports = XHQ_PORTS_MAX;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 255, "the ports' maximum");
    in.Ports = XHQ_PORTS_MAX + 1;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 255, "one past is the maximum");
    in.Ports = 0xFFFFFFFFUL;
    CHECK_EQ(WholeOf(BIG, &in, &info), 96 + 255, "and so is the largest");

    /* every part at its maximum is the answer's maximum */
    in.Fields = Fields;
    in.Verbosity = 2;
    in.Counters = Ctr;
    in.CounterWords = 512;
    in.Ring = Ring;
    in.RingBytes = XHQ_LOG_MAX;
    in.Used = XHQ_LOG_MAX;
    in.Head = 0;
    in.Pci = Pci;
    in.PciState = XHQ_PCI_READ;
    in.XportRecords = XHQ_XPORT_MAX;
    in.Ports = XHQ_PORTS_MAX;
    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the largest answer");
    CHECK_EQ(info, XHQ_MAX_BYTES, "XHQ_MAX_BYTES");
    CHECK_EQ(Le(Out, XHQ_O_BYTES), XHQ_MAX_BYTES, "stated in its header");
    CHECK_EQ(Le(Out, XHQ_O_FIELDS_OFFSET) + Le(Out, XHQ_O_FIELDS_BYTES),
             XHQ_MAX_BYTES, "the fields part ends it");
    CHECK_EQ(Out[XHQ_MAX_BYTES], 0xAA, "nothing past it");
}

/* The read-backs: what was asked is what the header says. */
static void test_readback(void)
{
    XHCI_QRY_IN in = Base();
    ULONG info;
    ULONG r;

    in.Verbosity = 3;
    in.VerbosityRead = 7;
    in.Appends = 0x11223344UL;
    in.Dropped = 0;
    in.PciState = XHQ_PCI_FAILED;
    in.Flavour = 0x0A0B0C0DUL;
    in.DriverVersion = 0x00050102UL;

    r = XhciQryAnswer(Out, BIG, &in, &info);
    CHECK_EQ(r, XHQ_ANS_WHOLE, "the answer");
    CHECK_EQ(Le(Out, XHQ_O_VERBOSITY), 3, "the level applied");
    CHECK_EQ(Le(Out, XHQ_O_VERBOSITY_READ), 7,
             "the level as read, refused or not");
    CHECK_EQ(Le(Out, XHQ_O_APPENDS), 0x11223344UL, "the ring's appends");
    CHECK_EQ(Le(Out, XHQ_O_DROPPED), 0, "the ring's drops");
    CHECK_EQ(Le(Out, XHQ_O_PCI_STATE), XHQ_PCI_FAILED, "the PCI state");
    CHECK_EQ(Le(Out, XHQ_O_FLAVOUR), 0x0A0B0C0DUL, "the flavour");
    CHECK_EQ(Le(Out, XHQ_O_DRIVER_VERSION), 0x00050102UL, "the driver version");

    /* the read-back in a header alone is the same */
    Fill(Out, BIG, 0xAA);
    r = XhciQryAnswer(Out, XHQ_HDR_BYTES_V1, &in, &info);
    CHECK_EQ(r, XHQ_ANS_HEADER, "the header alone");
    CHECK_EQ(Le(Out, XHQ_O_VERSION), XHQ_VERSION, "the version is stated");
    CHECK_EQ(Le(Out, XHQ_O_VERBOSITY_READ), 7, "and the level read");
    CHECK_EQ(Le(Out, XHQ_O_BYTES), XHQ_HDR_BYTES, "the size of this answer");
}

static void test_fields(void)
{
    XHCI_QRY_IN in = Base();
    ULONG fields[XHQ_FIELDS_WORDS];
    ULONG i;
    ULONG level;
    ULONG info;
    ULONG at;

    for (i = 0; i < XHQ_FIELDS_WORDS; i++) {
        fields[i] = 0x10203000UL + i;
    }
    fields[XHQ_FLD_VERSION] = XHQ_FIELDS_VERSION;
    fields[XHQ_FLD_WORDS] = XHQ_FIELDS_WORDS;
    in.Fields = fields;
    in.Ports = 3;
    for (level = 0; level <= 4; level++) {
        in.Verbosity = level;
        CHECK_EQ(XhciQryAnswer(Out, BIG, &in, &info), XHQ_ANS_WHOLE,
                 "fields answer");
        at = Le(Out, XHQ_O_FIELDS_OFFSET);
        CHECK_EQ(at, XHQ_HDR_BYTES + 3, "fields follow the earlier parts");
        CHECK_EQ(Le(Out, XHQ_O_PORTS_OFFSET), XHQ_HDR_BYTES,
                 "ports still follow the header");
        CHECK_EQ(Le(Out, XHQ_O_FIELDS_BYTES), level ? XHQ_FIELDS_BYTES : 0,
                 "fields at every rung from one");
        if (level) {
            for (i = 0; i < XHQ_FIELDS_WORDS; i++) {
                CHECK_EQ(Le(Out, at + i * 4), fields[i], "little-endian word");
            }
            CHECK_EQ(XhciQryAnswer(Out, info - 1, &in, &i), XHQ_ANS_HEADER,
                     "one byte short of fields serves only the header");
        }
    }
    CHECK_EQ(XHQ_O_DRIVER_VERSION, 64, "version word offset kept");
    CHECK_EQ(XHQ_O_XPORT_OFFSET, 68, "transport offset kept");
    CHECK_EQ(XHQ_O_PORTS_OFFSET, 80, "ports offset kept");
    CHECK_EQ(XHQ_O_FIELDS_OFFSET, 88, "new offset follows version three");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_fields();
    test_tiers();
    test_empty();
    test_flags();
    test_counters();
    test_ring();
    test_cut();
    test_pci();
    test_parts();
    test_readback();
    printf("test_qry: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
