/*
 * test_cfgpure.c - the host test of src/wdm/rdcu_hcd_cfgpure.c: the walk
 * and judgement of a SELECT_CONFIGURATION's and a SELECT_INTERFACE's
 * interface entries, before anything is changed, and the writing of their
 * answers (design record 0060, section 17.2, step W11; questions 1621 and
 * 1622).
 *
 * Each case of rdc-usb-core's tests/host/test_xhci_cfgctl.c for the whole
 * device's selection and SELECT_INTERFACE is judged here as the walk now
 * judges it: a malformed entry, one past interface 31, one absent, an
 * interface named twice with and without endpoints and at alternate 1
 * with an endpoint then at 0 with none, an interface at alternate 255, a
 * capacity short with its needed count, a subset of the interfaces, a
 * function's foreign interface, the unconfigure; and each failure phase's
 * outputs (the cleared handles, the interface fields, the needed length,
 * the configuration handle) and each success's, member by member against
 * a buffer filled with a mark, as rdcu_hcd_cfg.c's hcdCfgSelectWrite
 * writes them, each stated difference of question 1622 its own case.
 *
 * C89, built by tests/run-host-tests.ps1 with the core's xhci_pipe.c, on
 * x86 and amd64.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <string.h>
#include "rdcu_hcd_cfgpure.h"
#include "test_harness.h"

#define MARK 0xA5
/* A pointer of the mark's bytes at either width. */
#define MARKPTR ((PVOID)(((ULONG_PTR)-1 / 255UL) * MARK))

/* ------------------------------------------------------------------ */
/* The descriptor                                                       */
/* ------------------------------------------------------------------ */

/*
 * One configuration, value 1:
 *   interface 0, alternate 0: no endpoint (class 1, subclass 1, protocol 0)
 *   interface 1, alternate 0: no endpoint (class 1, subclass 2)
 *   interface 1, alternate 1: endpoint 0x01, isochronous, 192 bytes, 1
 *   interface 2, alternate 0: endpoints 0x81 bulk 512 and 0x02 bulk 512
 *                             (class 8, subclass 6, protocol 0x50)
 *   interface 3, alternate 0: no endpoint (class 3)
 *   interface 3, alternate 255: endpoint 0x83 interrupt 8, 10 (class 3,
 *                             subclass 1, protocol 2)
 *   interface 32, alternate 0: no endpoint (class 0xFF), which the walk
 *                             of the descriptor finds and the select
 *                             refuses as past 31
 *   interface 4, alternates 0 and 1: endpoint 0x84 interrupt at each, 8
 *                             and 16 bytes (a port reset's notes)
 */
static UCHAR Cfg[256];
static ULONG CfgLen;
static ULONG EpOff[8];
static ULONG EpOffs;

static void put_iface(ULONG number, ULONG alt, ULONG eps, ULONG cls,
                      ULONG sub, ULONG proto)
{
    UCHAR *d = Cfg + CfgLen;

    d[0] = 9; d[1] = 4; d[2] = (UCHAR)number; d[3] = (UCHAR)alt;
    d[4] = (UCHAR)eps; d[5] = (UCHAR)cls; d[6] = (UCHAR)sub;
    d[7] = (UCHAR)proto; d[8] = 0;
    CfgLen += 9;
}

static void put_ep(ULONG addr, ULONG attr, ULONG mps, ULONG interval)
{
    UCHAR *d = Cfg + CfgLen;

    EpOff[EpOffs++] = CfgLen;
    d[0] = 7; d[1] = 5; d[2] = (UCHAR)addr; d[3] = (UCHAR)attr;
    d[4] = (UCHAR)(mps & 0xFF); d[5] = (UCHAR)(mps >> 8);
    d[6] = (UCHAR)interval;
    CfgLen += 7;
}

static void make_config(void)
{
    memset(Cfg, 0, sizeof(Cfg));
    CfgLen = 9;
    EpOffs = 0;
    put_iface(0, 0, 0, 1, 1, 0);
    put_iface(1, 0, 0, 1, 2, 0);
    put_iface(1, 1, 1, 1, 2, 0);
    put_ep(0x01, 0x01, 192, 1);
    put_iface(2, 0, 2, 8, 6, 0x50);
    put_ep(0x81, 0x02, 512, 0);
    put_ep(0x02, 0x02, 512, 0);
    put_iface(3, 0, 0, 3, 0, 0);
    put_iface(3, 255, 1, 3, 1, 2);
    put_ep(0x83, 0x03, 8, 10);
    put_iface(32, 0, 0, 0xFF, 0, 0);
    put_iface(4, 0, 1, 3, 0, 0);
    put_ep(0x84, 0x03, 8, 10);
    put_iface(4, 1, 1, 3, 0, 0);
    put_ep(0x84, 0x03, 16, 4);
    Cfg[0] = 9; Cfg[1] = 2;
    Cfg[2] = (UCHAR)(CfgLen & 0xFF); Cfg[3] = (UCHAR)(CfgLen >> 8);
    Cfg[4] = 4; Cfg[5] = 1; Cfg[6] = 0; Cfg[7] = 0x80; Cfg[8] = 50;
}

/* ------------------------------------------------------------------ */
/* The URB                                                              */
/* ------------------------------------------------------------------ */

/* The list's offset in a URB, the header and the two pointers before it;
 * any value serves the walk, which reads only what follows it. */
#define LISTOFF 24UL
static union {
    UCHAR b[4096];
    PVOID align;
} Urb;
static UCHAR Before[4096];
static ULONG At;
#define LIST (Urb.b + LISTOFF)

static void urb_begin(void)
{
    memset(Urb.b, MARK, sizeof(Urb.b));
    At = 0;
}

static PRDCU_CFGP_IFACE_INFO entry_at(ULONG off)
{
    return (PRDCU_CFGP_IFACE_INFO)(LIST + off);
}

/* An entry of `pipes` pipe slots (Length to match), its number and
 * alternate; everything else of it left at the mark. Returns its offset. */
static ULONG urb_entry(ULONG number, ULONG alt, ULONG pipes)
{
    PRDCU_CFGP_IFACE_INFO ii = entry_at(At);
    ULONG off = At;

    ii->Length = (USHORT)(RDCU_CFGP_FIXED + pipes * RDCU_CFGP_PIPE_BYTES);
    ii->InterfaceNumber = (UCHAR)number;
    ii->AlternateSetting = (UCHAR)alt;
    At += ii->Length;
    return off;
}

static void urb_snap(void)
{
    memcpy(Before, Urb.b, sizeof(Urb.b));
}

/* Whether bytes [from, to) of the list are as snapped. */
static int same(ULONG from, ULONG to)
{
    return memcmp(Before + LISTOFF + from, LIST + from, to - from) == 0;
}

static int all_same(void)
{
    return memcmp(Before, Urb.b, sizeof(Urb.b)) == 0;
}

static void sel_init(PRDCU_CFGP_SELECT s, const UCHAR *config)
{
    memset(s, 0x5A, sizeof(*s));
    s->Config = config;
    s->List = LIST;
    s->HeaderLength = LISTOFF + At;
    s->ListOffset = LISTOFF;
}

static RDCU_CFGP_ANSWER Ans[8];

static void answers(void)
{
    ULONG i;

    for (i = 0; i < 8; i++) {
        Ans[i].MaxPacketSize = 0x100 + i;
        Ans[i].Address = 0x10 + i;
        Ans[i].Interval = 0x20 + i;
        Ans[i].Type = 0x30 + i;
        Ans[i].Handle = (PVOID)(ULONG_PTR)(0x1000 + i);
    }
}

/* The interface outputs of entry `ii` as an answer for interface `number`
 * of class/subclass/protocol with `pipes` pipes; the Reserved byte, the
 * Length, number and alternate as they were at the last urb_snap. */
static void check_outputs(PRDCU_CFGP_IFACE_INFO ii, ULONG number,
                          ULONG cls, ULONG sub, ULONG proto, ULONG pipes,
                          const char *what)
{
    char buf[160];
    ULONG off = (ULONG)((UCHAR *)ii - LIST);

    sprintf(buf, "%s: Length, number and alternate as they came", what);
    CHECK(memcmp(Before + LISTOFF + off, (UCHAR *)ii, 4) == 0, buf);
    sprintf(buf, "%s: the entry's own interface", what);
    CHECK_EQ(ii->InterfaceNumber, number, buf);
    sprintf(buf, "%s: class", what);
    CHECK_EQ(ii->Class, cls, buf);
    sprintf(buf, "%s: subclass", what);
    CHECK_EQ(ii->SubClass, sub, buf);
    sprintf(buf, "%s: protocol", what);
    CHECK_EQ(ii->Protocol, proto, buf);
    sprintf(buf, "%s: interface handle, the cookie", what);
    CHECK(ii->InterfaceHandle == RDCU_CFGP_IFACE_COOKIE(number), buf);
    sprintf(buf, "%s: NumberOfPipes", what);
    CHECK_EQ(ii->NumberOfPipes, pipes, buf);
    sprintf(buf, "%s: Reserved not written", what);
    CHECK_EQ(ii->Reserved, MARK, buf);
}

static void check_no_outputs(PRDCU_CFGP_IFACE_INFO ii, const char *what)
{
    char buf[160];

    sprintf(buf, "%s: no interface output", what);
    CHECK(ii->Class == MARK && ii->SubClass == MARK &&
              ii->Protocol == MARK && ii->InterfaceHandle == MARKPTR &&
              ii->NumberOfPipes == 0xA5A5A5A5UL,
          buf);
}

/* Pipe `e` of `ii` answered from Ans[k], its other members at the mark. */
static void check_pipe(PRDCU_CFGP_IFACE_INFO ii, ULONG e, ULONG k,
                       const char *what)
{
    char buf[160];
    PRDCU_CFGP_PIPE_INFO p = &ii->Pipes[e];

    sprintf(buf, "%s: pipe %lu MaximumPacketSize", what, (unsigned long)e);
    CHECK_EQ(p->MaximumPacketSize, 0x100 + k, buf);
    sprintf(buf, "%s: pipe %lu EndpointAddress", what, (unsigned long)e);
    CHECK_EQ(p->EndpointAddress, 0x10 + k, buf);
    sprintf(buf, "%s: pipe %lu Interval", what, (unsigned long)e);
    CHECK_EQ(p->Interval, 0x20 + k, buf);
    sprintf(buf, "%s: pipe %lu PipeType", what, (unsigned long)e);
    CHECK_EQ(p->PipeType, 0x30 + k, buf);
    sprintf(buf, "%s: pipe %lu PipeHandle", what, (unsigned long)e);
    CHECK(p->PipeHandle == (PVOID)(ULONG_PTR)(0x1000 + k), buf);
    sprintf(buf, "%s: pipe %lu MaximumTransferSize and PipeFlags not written",
            what, (unsigned long)e);
    CHECK(p->MaximumTransferSize == 0xA5A5A5A5UL &&
              p->PipeFlags == 0xA5A5A5A5UL,
          buf);
}

static void check_pipe_untouched(PRDCU_CFGP_IFACE_INFO ii, ULONG e,
                                 const char *what)
{
    char buf[160];
    PRDCU_CFGP_PIPE_INFO p = &ii->Pipes[e];

    sprintf(buf, "%s: pipe %lu not written", what, (unsigned long)e);
    CHECK(p->MaximumPacketSize == 0xA5A5 && p->EndpointAddress == MARK &&
              p->Interval == MARK && p->PipeType == 0xA5A5A5A5UL &&
              p->PipeHandle == MARKPTR &&
              p->MaximumTransferSize == 0xA5A5A5A5UL &&
              p->PipeFlags == 0xA5A5A5A5UL,
          buf);
}

/* ------------------------------------------------------------------ */
/* The layout and the statuses                                          */
/* ------------------------------------------------------------------ */

static void test_layout(void)
{
#if defined(_WIN64)
    CHECK_EQ(RDCU_CFGP_FIXED, 24, "amd64: USBD_INTERFACE_INFORMATION's pipes at 24");
    CHECK_EQ(RDCU_CFGP_PIPE_BYTES, 24, "amd64: USBD_PIPE_INFORMATION is 24 bytes");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, NumberOfPipes), 16, "amd64: NumberOfPipes at 16");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, MaximumTransferSize), 16, "amd64: MaximumTransferSize at 16");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, PipeFlags), 20, "amd64: PipeFlags at 20");
#else
    CHECK_EQ(RDCU_CFGP_FIXED, 16, "x86: USBD_INTERFACE_INFORMATION's pipes at 16");
    CHECK_EQ(RDCU_CFGP_PIPE_BYTES, 20, "x86: USBD_PIPE_INFORMATION is 20 bytes");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, NumberOfPipes), 12, "x86: NumberOfPipes at 12");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, MaximumTransferSize), 12, "x86: MaximumTransferSize at 12");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, PipeFlags), 16, "x86: PipeFlags at 16");
#endif
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, Length), 0, "Length at 0");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, InterfaceNumber), 2, "InterfaceNumber at 2");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, AlternateSetting), 3, "AlternateSetting at 3");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, Class), 4, "Class at 4");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, SubClass), 5, "SubClass at 5");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, Protocol), 6, "Protocol at 6");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_IFACE_INFO, InterfaceHandle), 8, "InterfaceHandle at 8");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, EndpointAddress), 2, "EndpointAddress at 2");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, Interval), 3, "Interval at 3");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, PipeType), 4, "PipeType at 4");
    CHECK_EQ(XHCI_FIELD_OFFSET(RDCU_CFGP_PIPE_INFO, PipeHandle), 8, "PipeHandle at 8");
    CHECK(RDCU_CFGP_IFACE_COOKIE(2) == (PVOID)(ULONG_PTR)0x48430002UL,
          "the interface cookie of interface 2");
}

static void test_usbd(void)
{
    CHECK_EQ((ULONG)RdcuCfgpUsbd(RDCU_CFGP_OK), 0x00000000UL, "OK is SUCCESS");
    CHECK_EQ((ULONG)RdcuCfgpUsbd(RDCU_CFGP_REFUSED), 0x80000300UL, "REFUSED is INVALID_PARAMETER");
    CHECK_EQ((ULONG)RdcuCfgpUsbd(RDCU_CFGP_TOO_SMALL), 0xC0003000UL, "TOO_SMALL is BUFFER_TOO_SMALL");
    CHECK_EQ((ULONG)RdcuCfgpUsbd(77), 0x80000300UL, "any other verdict INVALID_PARAMETER");
}

/* ------------------------------------------------------------------ */
/* SELECT_CONFIGURATION: the walk                                       */
/* ------------------------------------------------------------------ */

static void test_unconfigure(void)
{
    RDCU_CFGP_SELECT s;

    make_config();
    urb_begin();
    /* The unconfigure's URB need not reach its first entry: at the mark,
     * a Length that would be refused. */
    urb_snap();
    sel_init(&s, NULL);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "the unconfigure is OK");
    CHECK_EQ(s.Count, 0, "it names no entry");
    CHECK_EQ(s.Endpoints, 0, "and no endpoint");
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, 8);
    CHECK(all_same(), "the unconfigure writes no entry");
    CHECK_EQ(RdcuCfgpSelectHandle(&s, RDCU_CFGP_PHASE_DONE), RDCU_CFGP_HANDLE_NULL,
             "its success writes the handle NULL");
    CHECK_EQ(RdcuCfgpSelectHandle(&s, RDCU_CFGP_PHASE_FAILED), RDCU_CFGP_HANDLE_KEEP,
             "its failure writes no handle");
}

static void test_first_short(void)
{
    RDCU_CFGP_SELECT s;

    make_config();
    urb_begin();
    (void)urb_entry(0, 0, 0);
    entry_at(0)->Length = (USHORT)(RDCU_CFGP_FIXED - 1);
    urb_snap();
    sel_init(&s, Cfg);
    s.HeaderLength = sizeof(Urb.b);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED,
             "a first entry short of its fixed part is refused, whatever the header");
    CHECK_EQ(s.Count, 0, "no entry is sound");
    CHECK_EQ(s.Total, 0, "the descriptor is not read");
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    CHECK(all_same(), "nothing written");
    CHECK_EQ(RdcuCfgpSelectHandle(&s, RDCU_CFGP_PHASE_WALK), RDCU_CFGP_HANDLE_KEEP,
             "no handle written");
    CHECK_EQ((ULONG)RdcuCfgpUsbd(s.Verdict), 0x80000300UL, "answered INVALID_PARAMETER");
}

static void test_descriptor_short(void)
{
    RDCU_CFGP_SELECT s;

    make_config();
    urb_begin();
    (void)urb_entry(0, 0, 0);
    urb_snap();
    Cfg[0] = 8;
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "a bLength of 8 is refused");
    CHECK_EQ(s.Count, 0, "no entry walked");
    CHECK_EQ(s.ListBytes, 0, "the descriptor refused before the list is bounded");
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    CHECK(all_same(), "nothing written for a bLength of 8");

    make_config();
    Cfg[2] = 8;
    Cfg[3] = 0;
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "a wTotalLength of 8 is refused");
    CHECK_EQ(s.ListBytes, 0, "before the list is bounded");
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    CHECK(all_same(), "nothing written for a wTotalLength of 8");

    /* A descriptor the walk of the configuration refuses (a bLength of 1
     * inside it) is refused at the first entry, as the core refuses it. */
    make_config();
    Cfg[9] = 1;
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "a malformed descriptor is refused");
    CHECK_EQ(s.Count, 0, "at its first entry");
}

static void test_whole(void)
{
    RDCU_CFGP_SELECT s;
    RDCU_CFGP_ENTRY en;
    UCHAR pairs[8];
    ULONG e0, e1, e2;

    make_config();
    urb_begin();
    e0 = urb_entry(0, 0, 0);
    e1 = urb_entry(1, 0, 0);
    e2 = urb_entry(2, 0, 2);
    urb_snap();
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "three interfaces at 0");
    CHECK_EQ(s.Count, 3, "three sound entries");
    CHECK_EQ(s.Endpoints, 2, "two endpoints named");
    CHECK_EQ(s.Total, CfgLen, "wTotalLength read");
    CHECK_EQ(s.ListBytes, At, "the list bounded by the header past the first entry");
    CHECK_EQ(s.StopOffset, At, "the walk ended at the list's end");

    CHECK_EQ(RdcuCfgpSelectFirst(&s, &en), 1, "a first entry");
    CHECK_EQ(en.Offset, e0, "at offset 0");
    CHECK_EQ(en.Iface.InterfaceNumber, 0, "interface 0");
    CHECK_EQ(RdcuCfgpSelectNext(&s, &en), 1, "a second");
    CHECK_EQ(en.Offset, e1, "after the first");
    CHECK_EQ(RdcuCfgpSelectNext(&s, &en), 1, "a third");
    CHECK_EQ(en.Offset, e2, "after the second");
    CHECK_EQ(en.Index, 2, "index 2");
    CHECK_EQ(en.Iface.EndpointCount, 2, "its two endpoints");
    CHECK_EQ(en.Iface.EndpointOffset[0], EpOff[1], "the first endpoint's offset in the descriptor");
    CHECK_EQ(en.Iface.EndpointOffset[1], EpOff[2], "the second's");
    CHECK_EQ(RdcuCfgpSelectNext(&s, &en), 0, "no fourth");

    memset(pairs, 0xEE, sizeof(pairs));
    CHECK_EQ(RdcuCfgpSelectPairs(&s, pairs, 5), 0, "five bytes cannot hold three pairs");
    CHECK_EQ(pairs[0], 0xEE, "and nothing is written");
    CHECK_EQ(RdcuCfgpSelectPairs(&s, pairs, 6), 1, "six can");
    CHECK(pairs[0] == 0 && pairs[1] == 0 && pairs[2] == 1 && pairs[3] == 0 &&
              pairs[4] == 2 && pairs[5] == 0,
          "the pairs in the URB's order");
    CHECK_EQ(pairs[6], 0xEE, "nothing past them");

    /* A failure after the walk: every entry's interface outputs as the
     * walk found them, no pipe answered (question 1622), no handle. */
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_FAILED, Ans, 8);
    check_outputs(entry_at(e0), 0, 1, 1, 0, 0, "failed, entry 0");
    check_outputs(entry_at(e1), 1, 1, 2, 0, 0, "failed, entry 1");
    check_outputs(entry_at(e2), 2, 8, 6, 0x50, 2, "failed, entry 2");
    check_pipe_untouched(entry_at(e2), 0, "failed, entry 2");
    check_pipe_untouched(entry_at(e2), 1, "failed, entry 2");
    CHECK_EQ(entry_at(e2)->Length, RDCU_CFGP_FIXED + 2 * RDCU_CFGP_PIPE_BYTES,
             "failed: no Length changed");
    CHECK_EQ(RdcuCfgpSelectHandle(&s, RDCU_CFGP_PHASE_FAILED), RDCU_CFGP_HANDLE_KEEP,
             "failed: no handle written");

    /* The success: the outputs and each pipe's five members. */
    urb_begin();
    (void)urb_entry(0, 0, 0);
    (void)urb_entry(1, 0, 0);
    (void)urb_entry(2, 0, 2);
    sel_init(&s, Cfg);
    (void)RdcuCfgpSelectWalk(&s);
    answers();
    urb_snap();
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, s.Endpoints);
    check_outputs(entry_at(e0), 0, 1, 1, 0, 0, "done, entry 0");
    check_outputs(entry_at(e1), 1, 1, 2, 0, 0, "done, entry 1");
    check_outputs(entry_at(e2), 2, 8, 6, 0x50, 2, "done, entry 2");
    check_pipe(entry_at(e2), 0, 0, "done, entry 2");
    check_pipe(entry_at(e2), 1, 1, "done, entry 2");
    CHECK_EQ(entry_at(e0)->Length, RDCU_CFGP_FIXED, "done: Length as it came");
    CHECK_EQ(RdcuCfgpSelectHandle(&s, RDCU_CFGP_PHASE_DONE), RDCU_CFGP_HANDLE_SET,
             "done: the handle is the device's");
    CHECK(same(At, 512), "done: nothing written past the list");
}

static void test_subset(void)
{
    RDCU_CFGP_SELECT s;
    UCHAR pairs[2];

    make_config();
    urb_begin();
    (void)urb_entry(2, 0, 2);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "a subset: interface 2 alone");
    CHECK_EQ(s.Count, 1, "one entry");
    CHECK_EQ(RdcuCfgpSelectPairs(&s, pairs, 2), 1, "one pair");
    CHECK(pairs[0] == 2 && pairs[1] == 0, "interface 2 at 0");
}

static void test_later_refused(void)
{
    RDCU_CFGP_SELECT s;
    ULONG e0, e1, e2;

    /* Malformed: a later entry's Length short of its fixed part. */
    make_config();
    urb_begin();
    e0 = urb_entry(2, 0, 2);
    e1 = urb_entry(0, 0, 0);
    entry_at(e1)->Length = (USHORT)(RDCU_CFGP_FIXED - 2);
    At = e1 + RDCU_CFGP_FIXED + RDCU_CFGP_PIPE_BYTES;
    urb_snap();
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "a later entry short of its fixed part");
    CHECK_EQ(s.Count, 1, "the entry before it sound");
    CHECK_EQ(s.StopOffset, e1, "stopped at it");
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    check_outputs(entry_at(e0), 2, 8, 6, 0x50, 2, "malformed, entry 0's outputs kept");
    /* Question 1622: today entry 0's pipes were built and answered before
     * the refusal, their records then freed; now no pipe is answered. */
    check_pipe_untouched(entry_at(e0), 0, "malformed, a stated difference");
    check_pipe_untouched(entry_at(e0), 1, "malformed, a stated difference");
    CHECK(same(e1, At), "the refused entry left as it came");
    CHECK_EQ(RdcuCfgpSelectHandle(&s, RDCU_CFGP_PHASE_WALK), RDCU_CFGP_HANDLE_KEEP,
             "malformed: no handle");

    /* Malformed: a later entry's Length past the list's bound. */
    make_config();
    urb_begin();
    e0 = urb_entry(0, 0, 0);
    e1 = urb_entry(2, 0, 2);
    sel_init(&s, Cfg);
    s.HeaderLength = LISTOFF + At - 1;
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "a later entry past the header's bound");
    CHECK_EQ(s.Count, 1, "the first sound");
    CHECK_EQ(s.StopOffset, e1, "stopped at the second");

    /* Past interface 31. */
    make_config();
    urb_begin();
    e0 = urb_entry(1, 0, 0);
    e1 = urb_entry(32, 0, 2);
    urb_snap();
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "interface 32 is refused");
    CHECK_EQ(s.Count, 1, "after one sound entry");
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    check_outputs(entry_at(e0), 1, 1, 2, 0, 0, "past 31, entry 0's outputs");
    CHECK(same(e1, At), "past 31: the refused entry left as it came");

    /* Absent: an interface, and an alternate, the descriptor lacks. */
    make_config();
    urb_begin();
    e0 = urb_entry(0, 0, 0);
    e1 = urb_entry(9, 0, 0);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "an absent interface is refused");
    CHECK_EQ(s.Count, 1, "after one");
    urb_begin();
    e0 = urb_entry(2, 1, 2);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_REFUSED, "an absent alternate is refused");
    CHECK_EQ(s.Count, 0, "at the first entry");
    (void)e2;
}

static void test_twice(void)
{
    RDCU_CFGP_SELECT s;
    UCHAR pairs[4];
    ULONG e0, e1;

    /* Named twice with no endpoint: each entry served. */
    make_config();
    urb_begin();
    e0 = urb_entry(0, 0, 0);
    e1 = urb_entry(0, 0, 0);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "interface 0 named twice, no endpoint");
    CHECK_EQ(s.Count, 2, "both entries sound");
    CHECK_EQ(RdcuCfgpSelectPairs(&s, pairs, 4), 1, "two pairs");
    CHECK(pairs[0] == 0 && pairs[1] == 0 && pairs[2] == 0 && pairs[3] == 0,
          "both pairs given, in order");
    urb_snap();
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, 0);
    check_outputs(entry_at(e0), 0, 1, 1, 0, 0, "twice, entry 0");
    check_outputs(entry_at(e1), 0, 1, 1, 0, 0, "twice, entry 1");

    /* Named twice with endpoints: the walk passes it; the endpoints two
     * pairs name are the device layer's to refuse, as the core refuses
     * them today. */
    make_config();
    urb_begin();
    e0 = urb_entry(2, 0, 2);
    e1 = urb_entry(2, 0, 2);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "interface 2 named twice, with endpoints");
    CHECK_EQ(s.Count, 2, "both sound to the walk");
    CHECK_EQ(s.Endpoints, 4, "four endpoints named");
    urb_snap();
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_FAILED, Ans, 8);
    check_outputs(entry_at(e0), 2, 8, 6, 0x50, 2, "twice refused after, entry 0");
    check_outputs(entry_at(e1), 2, 8, 6, 0x50, 2, "twice refused after, entry 1");
    check_pipe_untouched(entry_at(e0), 0, "twice refused after, entry 0");
    check_pipe_untouched(entry_at(e1), 1, "twice refused after, entry 1");

    /* At alternate 1 with an endpoint, then at 0 with none: both entries
     * answered, the first's pipe opened. */
    make_config();
    urb_begin();
    e0 = urb_entry(1, 1, 1);
    e1 = urb_entry(1, 0, 0);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "interface 1 at 1 then at 0");
    CHECK_EQ(s.Count, 2, "both sound");
    CHECK_EQ(s.Endpoints, 1, "one endpoint");
    CHECK_EQ(RdcuCfgpSelectPairs(&s, pairs, 4), 1, "two pairs");
    CHECK(pairs[0] == 1 && pairs[1] == 1 && pairs[2] == 1 && pairs[3] == 0,
          "at 1, then at 0, in the URB's order");
    answers();
    urb_snap();
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, 1);
    check_outputs(entry_at(e0), 1, 1, 2, 0, 1, "at 1 then 0, entry 0");
    check_pipe(entry_at(e0), 0, 0, "at 1 then 0, entry 0");
    check_outputs(entry_at(e1), 1, 1, 2, 0, 0, "at 1 then 0, entry 1");
}

static void test_alt255(void)
{
    RDCU_CFGP_SELECT s;
    UCHAR pairs[2];
    ULONG e0;

    make_config();
    urb_begin();
    e0 = urb_entry(3, 255, 1);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "interface 3 at alternate 255");
    CHECK_EQ(RdcuCfgpSelectPairs(&s, pairs, 2), 1, "its pair");
    CHECK(pairs[0] == 3 && pairs[1] == 255, "alternate 255 given as it is");
    answers();
    urb_snap();
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, 1);
    check_outputs(entry_at(e0), 3, 3, 1, 2, 1, "alternate 255");
    check_pipe(entry_at(e0), 0, 0, "alternate 255");
}

static void test_too_small(void)
{
    RDCU_CFGP_SELECT s;
    ULONG e0, e1, e2;

    make_config();
    urb_begin();
    e0 = urb_entry(0, 0, 0);
    e1 = urb_entry(2, 0, 1);
    e2 = urb_entry(3, 0, 0);
    urb_snap();
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_TOO_SMALL, "room for one of two pipes");
    CHECK_EQ(s.Needed, 2, "two needed");
    CHECK_EQ(s.Count, 1, "one sound entry before it");
    CHECK_EQ(s.StopOffset, e1, "stopped at it");
    CHECK_EQ((ULONG)RdcuCfgpUsbd(s.Verdict), 0xC0003000UL, "answered BUFFER_TOO_SMALL");
    RdcuCfgpSelectWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    check_outputs(entry_at(e0), 0, 1, 1, 0, 0, "too small, entry 0");
    CHECK_EQ(entry_at(e1)->Length, RDCU_CFGP_FIXED + 2 * RDCU_CFGP_PIPE_BYTES,
             "the short entry's Length raised to what it needs");
    CHECK(same(e1 + 2, e2), "the short entry otherwise as it came");
    CHECK(same(e2, At), "the entry after it untouched");
    CHECK_EQ(RdcuCfgpSelectHandle(&s, RDCU_CFGP_PHASE_WALK), RDCU_CFGP_HANDLE_KEEP,
             "too small: no handle");

    /* Exactly the room it needs is served. */
    make_config();
    urb_begin();
    (void)urb_entry(2, 0, 2);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "room for both pipes exactly");

    /* A Length one byte short of the second pipe: capacity one. */
    urb_begin();
    (void)urb_entry(2, 0, 2);
    entry_at(0)->Length = (USHORT)(entry_at(0)->Length - 1);
    At--;
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_TOO_SMALL, "a byte short of the second pipe");
    CHECK_EQ(s.Needed, 2, "two needed");
}

static void test_bounds(void)
{
    RDCU_CFGP_SELECT s;

    /* The first entry is bounded by its own Length, the header only past
     * it: a header of 0 still names it. */
    make_config();
    urb_begin();
    (void)urb_entry(2, 0, 2);
    (void)urb_entry(0, 0, 0);
    sel_init(&s, Cfg);
    s.HeaderLength = 0;
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "a header of 0 serves the first entry");
    CHECK_EQ(s.Count, 1, "and only it: the second is past the bound");
    CHECK_EQ(s.ListBytes, RDCU_CFGP_FIXED + 2 * RDCU_CFGP_PIPE_BYTES,
             "the bound is the first entry's Length");

    /* A tail shorter than an entry's fixed part is not an entry. */
    urb_begin();
    (void)urb_entry(0, 0, 0);
    sel_init(&s, Cfg);
    s.HeaderLength = LISTOFF + At + RDCU_CFGP_FIXED - 1;
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "a short tail is not an entry");
    CHECK_EQ(s.Count, 1, "one entry");

    /* The header's bound past the first entry, reaching a second. */
    urb_begin();
    (void)urb_entry(0, 0, 0);
    (void)urb_entry(1, 0, 0);
    sel_init(&s, Cfg);
    CHECK_EQ(RdcuCfgpSelectWalk(&s), RDCU_CFGP_OK, "two entries inside the header");
    CHECK_EQ(s.Count, 2, "both walked");
}

/* ------------------------------------------------------------------ */
/* SELECT_INTERFACE                                                     */
/* ------------------------------------------------------------------ */

static void ifsel_init(PRDCU_CFGP_IFSEL s, ULONG function, ULONG mask)
{
    memset(s, 0x5A, sizeof(*s));
    s->Info = entry_at(0);
    s->Config = Cfg;
    s->ConfigLength = CfgLen;
    s->Function = function;
    s->InterfaceMask = mask;
}

static void test_ifsel_refused(void)
{
    RDCU_CFGP_IFSEL s;

    /* The Length first and alone. */
    make_config();
    urb_begin();
    (void)urb_entry(2, 0, 2);
    entry_at(0)->Length = (USHORT)(RDCU_CFGP_FIXED - 1);
    urb_snap();
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_REFUSED, "a Length short of the fixed part");
    CHECK_EQ(s.Length, RDCU_CFGP_FIXED - 1, "its Length read");
    CHECK_EQ(s.Number, 0, "its number not read");
    CHECK_EQ(s.Alternate, 0, "its alternate not read");
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    CHECK(all_same(), "nothing written");

    /* Past 31. */
    urb_begin();
    (void)urb_entry(32, 0, 2);
    urb_snap();
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_REFUSED, "interface 32");
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_CLEAR, Ans, 8);
    CHECK(all_same(), "past 31: nothing written or cleared");

    /* A function's foreign interface. */
    urb_begin();
    (void)urb_entry(2, 0, 2);
    urb_snap();
    ifsel_init(&s, 1, 0x1);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_REFUSED, "a function's foreign interface");
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_CLEAR, Ans, 8);
    CHECK(all_same(), "foreign: nothing cleared");
    ifsel_init(&s, 1, 0x4);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_OK, "the function's own interface");
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_OK, "a device's: no mask read");

    /* Absent. */
    urb_begin();
    (void)urb_entry(2, 1, 2);
    urb_snap();
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_REFUSED, "an absent alternate");
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_CLEAR, Ans, 8);
    CHECK(all_same(), "absent: nothing cleared");

    /* No configuration selected. */
    urb_begin();
    (void)urb_entry(2, 0, 2);
    ifsel_init(&s, 0, 0);
    s.Config = NULL;
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_REFUSED, "no configuration");
}

static void test_ifsel_small(void)
{
    RDCU_CFGP_IFSEL s;

    make_config();
    urb_begin();
    (void)urb_entry(2, 0, 1);
    urb_snap();
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_TOO_SMALL, "room for one of two pipes");
    CHECK_EQ(s.Needed, 2, "two needed");
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_WALK, Ans, 8);
    CHECK_EQ(entry_at(0)->Length, RDCU_CFGP_FIXED + 2 * RDCU_CFGP_PIPE_BYTES,
             "its Length raised to what it needs");
    CHECK(same(2, At), "nothing else written, no handle cleared");

    urb_begin();
    (void)urb_entry(2, 0, 2);
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_OK, "room for both exactly");
}

static void test_ifsel_phases(void)
{
    RDCU_CFGP_IFSEL s;
    PRDCU_CFGP_IFACE_INFO ii;

    /* Judged sound, one pipe slot more than the alternate has. */
    make_config();
    urb_begin();
    (void)urb_entry(2, 0, 3);
    ii = entry_at(0);
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_OK, "interface 2 at 0");
    CHECK_EQ(s.Number, 2, "number 2");
    CHECK_EQ(s.Iface.EndpointCount, 2, "two endpoints");

    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_CLEAR, Ans, 8);
    CHECK(ii->Pipes[0].PipeHandle == NULL && ii->Pipes[1].PipeHandle == NULL,
          "clear: the alternate's two handles NULL");
    CHECK(ii->Pipes[2].PipeHandle == MARKPTR, "clear: the third slot's not");
    CHECK(ii->Pipes[0].MaximumPacketSize == 0xA5A5 &&
              ii->Pipes[0].PipeType == 0xA5A5A5A5UL,
          "clear: only the handles");
    check_no_outputs(ii, "clear");

    /* A failure after the call: nothing more written. */
    urb_snap();
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_FAILED, Ans, 8);
    CHECK(all_same(), "failed: nothing more");

    /* The success. */
    answers();
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, 2);
    check_outputs(ii, 2, 8, 6, 0x50, 2, "done");
    check_pipe(ii, 0, 0, "done");
    check_pipe(ii, 1, 1, "done");
    CHECK(ii->Pipes[2].PipeHandle == MARKPTR, "done: the third slot untouched");
    CHECK_EQ(ii->Length, RDCU_CFGP_FIXED + 3 * RDCU_CFGP_PIPE_BYTES, "done: Length as it came");

    /* Alternate 255, and an alternate with no endpoint. */
    urb_begin();
    (void)urb_entry(3, 255, 1);
    ii = entry_at(0);
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_OK, "interface 3 at 255");
    urb_snap();
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, 1);
    check_outputs(ii, 3, 3, 1, 2, 1, "alternate 255");
    check_pipe(ii, 0, 0, "alternate 255");

    urb_begin();
    (void)urb_entry(1, 0, 0);
    ii = entry_at(0);
    ifsel_init(&s, 0, 0);
    CHECK_EQ(RdcuCfgpIfaceJudge(&s), RDCU_CFGP_OK, "interface 1 at 0, no endpoint");
    urb_snap();
    RdcuCfgpIfaceWrite(&s, RDCU_CFGP_PHASE_DONE, Ans, 0);
    check_outputs(ii, 1, 1, 2, 0, 0, "no endpoint");
}

/* ------------------------------------------------------------------ */
/* A port reset's notes (section 17.3)                                  */
/* ------------------------------------------------------------------ */

static void test_notes(void)
{
    ULONG off;

    make_config();
    off = 0;
    CHECK_EQ(RdcuCfgpEndpointOffset(Cfg, CfgLen, 2, 0, 0x02, &off), RDCU_CFGP_OK,
             "interface 2's endpoint 0x02 at its alternate");
    CHECK_EQ(off, EpOff[2], "its descriptor's offset");
    CHECK_EQ(RdcuCfgpEndpointOffset(Cfg, CfgLen, 1, 0, 0x01, &off), RDCU_CFGP_OK,
             "interface 1's endpoint 0x01 with the interface at 0: found at 1");
    CHECK_EQ(off, EpOff[0], "alternate 1's descriptor");
    CHECK_EQ(RdcuCfgpEndpointOffset(Cfg, CfgLen, 3, 0, 0x83, &off), RDCU_CFGP_OK,
             "interface 3's endpoint 0x83, found at alternate 255");
    CHECK_EQ(off, EpOff[3], "alternate 255's descriptor");
    off = 77;
    CHECK_EQ(RdcuCfgpEndpointOffset(Cfg, CfgLen, 2, 0, 0x83, &off), RDCU_CFGP_REFUSED,
             "an address another interface has");
    CHECK_EQ(off, 77, "no offset written");
    CHECK_EQ(RdcuCfgpEndpointOffset(Cfg, CfgLen, 9, 0, 0x81, &off), RDCU_CFGP_REFUSED,
             "an absent interface");

    CHECK_EQ(RdcuCfgpEndpointAt(Cfg, CfgLen, EpOff[1], 0x81), 1, "0x81 at its offset");
    CHECK_EQ(RdcuCfgpEndpointAt(Cfg, CfgLen, EpOff[1], 0x02), 0, "another address there");
    CHECK_EQ(RdcuCfgpEndpointAt(Cfg, CfgLen, EpOff[1] - 9, 0x81), 0, "an interface descriptor");
    CHECK_EQ(RdcuCfgpEndpointAt(Cfg, CfgLen, 0, 0x81), 0, "offset 0, the configuration's");
    CHECK_EQ(RdcuCfgpEndpointAt(Cfg, CfgLen, CfgLen - 6, 0x81), 0, "past the end");
    CHECK_EQ(RdcuCfgpEndpointAt(NULL, CfgLen, EpOff[1], 0x81), 0, "no descriptor");

    /* The order a port reset's Begin takes a pipe's descriptor in: a
     * function's select left interface 4 at 0 after an interface select
     * at 1 noted alternate 1's descriptor; alternate 0's is taken. */
    off = 0;
    CHECK_EQ(RdcuCfgpPipeDescriptor(Cfg, CfgLen, 4, 0, 0x84, EpOff[5], &off), RDCU_CFGP_OK,
             "endpoint 0x84 with interface 4 at 0 and alternate 1's noted");
    CHECK_EQ(off, EpOff[4], "the selected alternate's descriptor, not the noted one");
    CHECK_EQ(RdcuCfgpPipeDescriptor(Cfg, CfgLen, 4, 1, 0x84, EpOff[4], &off), RDCU_CFGP_OK,
             "with interface 4 at 1 and alternate 0's noted");
    CHECK_EQ(off, EpOff[5], "alternate 1's");
    /* A pair's endpoint at another alternate than its interface's last
     * (interface 1 at 1 then at 0): the noted one, alternate 0 having none. */
    CHECK_EQ(RdcuCfgpPipeDescriptor(Cfg, CfgLen, 1, 0, 0x01, EpOff[0], &off), RDCU_CFGP_OK,
             "endpoint 0x01 with interface 1 at 0, noted at 1");
    CHECK_EQ(off, EpOff[0], "the noted descriptor");
    /* The note before the search where the alternate the interface is at
     * has no such endpoint: alternate 1's noted, alternate 0's first. */
    CHECK_EQ(RdcuCfgpPipeDescriptor(Cfg, CfgLen, 4, 2, 0x84, EpOff[5], &off), RDCU_CFGP_OK,
             "interface 4 at an alternate it lacks, alternate 1's noted");
    CHECK_EQ(off, EpOff[5], "the noted one, not the first alternate's");
    /* A noted offset that no longer names the address: the search. */
    CHECK_EQ(RdcuCfgpPipeDescriptor(Cfg, CfgLen, 1, 0, 0x01, EpOff[1], &off), RDCU_CFGP_OK,
             "a stale note");
    CHECK_EQ(off, EpOff[0], "found by the search");
    CHECK_EQ(RdcuCfgpPipeDescriptor(Cfg, CfgLen, 3, 0, 0x83, 0, &off), RDCU_CFGP_OK,
             "no note: the search");
    CHECK_EQ(off, EpOff[3], "alternate 255's");
    off = 77;
    CHECK_EQ(RdcuCfgpPipeDescriptor(Cfg, CfgLen, 2, 0, 0x84, 0, &off), RDCU_CFGP_REFUSED,
             "an address the interface lacks");
    CHECK_EQ(off, 77, "no offset written");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_layout();
    test_usbd();
    test_unconfigure();
    test_first_short();
    test_descriptor_short();
    test_whole();
    test_subset();
    test_later_refused();
    test_twice();
    test_alt255();
    test_too_small();
    test_bounds();
    test_ifsel_refused();
    test_ifsel_small();
    test_ifsel_phases();
    test_notes();
    printf("test_cfgpure: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
