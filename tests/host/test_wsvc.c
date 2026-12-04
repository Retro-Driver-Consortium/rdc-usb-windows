/*
 * test_wsvc.c - the host test of src/wdm/rdcu_wsvc_pure.c: the shared
 * host unit rdcuxhci.sys and rdcuehci.sys both build (design record 0060,
 * section 8) and rdcuxhci.sys's transfer model's pure parts (its section
 * 6), held before the cutover of that record is built (its section 13).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdcuhost.h"
#include "rdcu_wsvc_pure.h"
#include "test_harness.h"

/* ------------------------------------------------------------------ */
/* The sleep's arithmetic (section 8)                                  */
/* ------------------------------------------------------------------ */

static void test_sleep(void)
{
    RDCU_WSVC_SLEEP s;

    RdcuWsvcSleepBegin(&s, 0);
    CHECK_EQ(RdcuWsvcSleepNext(&s), 0, "a sleep of 0 has no piece");

    RdcuWsvcSleepBegin(&s, 1);
    CHECK_EQ(RdcuWsvcSleepNext(&s), 1, "a sleep of 1 has one piece");
    CHECK_EQ(s.Need, RDCU_WSVC_SLEEP_CLOCK_STEP_MS + 2UL,
             "its Need is the piece plus a step and a millisecond");
    CHECK_EQ(RdcuWsvcSleepOver(&s, RDCU_WSVC_SLEEP_CLOCK_STEP_MS + 1UL), 0,
             "one short of the target is not over");
    CHECK_EQ(RdcuWsvcSleepOver(&s, RDCU_WSVC_SLEEP_CLOCK_STEP_MS + 2UL), 1,
             "the target elapsed is over");
    CHECK_EQ(RdcuWsvcSleepNext(&s), 0, "no further piece");

    RdcuWsvcSleepBegin(&s, 17);
    CHECK_EQ(RdcuWsvcSleepNext(&s), 1, "17 ms is one piece");
    CHECK_EQ(s.Need, 17UL + RDCU_WSVC_SLEEP_CLOCK_STEP_MS + 1UL,
             "its Need is 17 plus a step and a millisecond");

    RdcuWsvcSleepBegin(&s, RDCU_WSVC_SLEEP_PIECE_MS);
    CHECK_EQ(RdcuWsvcSleepNext(&s), 1, "the longest piece is one piece");
    CHECK_EQ(s.Need, 400000UL, "its Need is the piece with its margin");
    CHECK_EQ(RdcuWsvcSleepNext(&s), 0, "then done");

    RdcuWsvcSleepBegin(&s, RDCU_WSVC_SLEEP_PIECE_MS + 1UL);
    CHECK_EQ(RdcuWsvcSleepNext(&s), 1, "one past the longest piece begins");
    CHECK_EQ(s.Need, 400000UL, "the first piece is the longest");
    CHECK_EQ(RdcuWsvcSleepNext(&s), 1, "then the last millisecond");
    CHECK_EQ(s.Need, RDCU_WSVC_SLEEP_CLOCK_STEP_MS + 2UL,
             "the last piece's Need");
    CHECK_EQ(RdcuWsvcSleepNext(&s), 0, "then done");
}

/* ------------------------------------------------------------------ */
/* The start's settings table (section 8)                              */
/* ------------------------------------------------------------------ */

static void test_settings(void)
{
    static const RDCU_WSVC_U32 defaults[RDCU_WSVC_SET_COUNT] = {
        5000UL, 0UL, 2UL, 0UL, 1UL, 1UL, 0xFFFFFFFFUL, 255UL
    };
    RDCU_WSVC_SETTING out[RDCU_WSVC_SET_COUNT];
    RDCU_WSVC_U32 values[RDCU_WSVC_SET_COUNT];
    RDCU_WSVC_U8 state[RDCU_WSVC_SET_COUNT];
    RDCU_WSVC_U32 i;

    for (i = 0; i < RDCU_WSVC_SET_COUNT; i++) {
        state[i] = RDCU_WSVC_SET_ABSENT;
        values[i] = 0;
    }
    CHECK_EQ(RdcuWsvcSettingsMake(values, state, out), RDCU_WSVC_SET_COUNT,
             "the table is always RDCU_WSVC_SET_COUNT rows");
    for (i = 0; i < RDCU_WSVC_SET_COUNT; i++) {
        CHECK_EQ(out[i].Id, i, "each row's Id is its index");
        CHECK_EQ(out[i].State, RDCU_WSVC_SET_ABSENT, "absent stays absent");
        CHECK_EQ(out[i].Value, defaults[i], "absent takes the default");
    }

    for (i = 0; i < RDCU_WSVC_SET_COUNT; i++) {
        state[i] = RDCU_WSVC_SET_FOUND;
        values[i] = i * 10UL + 1UL;
    }
    (void)RdcuWsvcSettingsMake(values, state, out);
    for (i = 0; i < RDCU_WSVC_SET_COUNT; i++) {
        CHECK_EQ(out[i].State, RDCU_WSVC_SET_FOUND, "found stays found");
        CHECK_EQ(out[i].Value, values[i], "found keeps the value read");
    }

    for (i = 0; i < RDCU_WSVC_SET_COUNT; i++) {
        state[i] = (RDCU_WSVC_U8)((i % 3 == 0) ? RDCU_WSVC_SET_FOUND
                  : (i % 3 == 1) ? RDCU_WSVC_SET_INVALID
                  : RDCU_WSVC_SET_ABSENT);
        values[i] = i * 100UL + 7UL;
    }
    (void)RdcuWsvcSettingsMake(values, state, out);
    for (i = 0; i < RDCU_WSVC_SET_COUNT; i++) {
        if (i % 3 == 0) {
            CHECK_EQ(out[i].Value, values[i], "found keeps the value");
        } else {
            CHECK_EQ(out[i].Value, defaults[i],
                     "invalid and absent take the default");
        }
    }
}

/* ------------------------------------------------------------------ */
/* The presentation's strings (section 8)                              */
/* ------------------------------------------------------------------ */

static void test_lang(void)
{
    static const RDCU_WSVC_U8 one409[] = { 4, 3, 0x09, 0x04 };
    static const RDCU_WSVC_U8 one400[] = { 4, 3, 0x00, 0x04 };
    static const RDCU_WSVC_U8 two409[] = { 6, 3, 0x07, 0x04, 0x09, 0x04 };
    static const RDCU_WSVC_U8 two_no[] = { 6, 3, 0x07, 0x04, 0x08, 0x04 };
    static const RDCU_WSVC_U8 empty[] = { 2, 3 };
    static const RDCU_WSVC_U8 notstr[] = { 2, 2 };

    CHECK_EQ(RdcuEhciLangPick(one409, sizeof(one409)),
             RDCU_WSVC_LANG_ENGLISH_US, "the one id 0409 is chosen");
    CHECK_EQ(RdcuEhciLangPick(one400, sizeof(one400)), 0x0400UL,
             "the one id, when not 0409, is the first");
    CHECK_EQ(RdcuEhciLangPick(two409, sizeof(two409)),
             RDCU_WSVC_LANG_ENGLISH_US, "0409 in a list is chosen over the first");
    CHECK_EQ(RdcuEhciLangPick(two_no, sizeof(two_no)), 0x0407UL,
             "no 0409: the first id");
    CHECK_EQ(RdcuEhciLangPick(empty, sizeof(empty)), 0UL, "an empty list: 0");
    CHECK_EQ(RdcuEhciLangPick(notstr, sizeof(notstr)), 0UL,
             "not a string descriptor: 0");
    CHECK_EQ(RdcuEhciLangPick(one409, 3), 0UL,
             "a bLength beyond what arrived: 0");
}

static void test_string(void)
{
    static const RDCU_WSVC_U8 rdc[] = { 8, 3, 'R', 0, 'D', 0, 'C', 0 };
    static const RDCU_WSVC_U8 abcut[] = { 10, 3, 'A', 0, 'B', 0, 0, 0, 'C', 0 };
    static const RDCU_WSVC_U8 hi[] = { 6, 3, 'A', 0, 'B', 0x80 };
    static const RDCU_WSVC_U8 notstr[] = { 2, 2 };
    char out[8];
    RDCU_WSVC_I32 n;

    n = RdcuEhciStringAscii(rdc, sizeof(rdc), out, sizeof(out));
    CHECK_EQ(n, 3, "three characters");
    CHECK_EQ(out[0], 'R', "R");
    CHECK_EQ(out[1], 'D', "D");
    CHECK_EQ(out[2], 'C', "C");
    CHECK_EQ(out[3], 0, "NUL-terminated");

    n = RdcuEhciStringAscii(abcut, sizeof(abcut), out, sizeof(out));
    CHECK_EQ(n, 2, "a NUL inside ends the string");
    CHECK_EQ(out[0], 'A', "A");
    CHECK_EQ(out[1], 'B', "B");
    CHECK_EQ(out[2], 0, "NUL-terminated");

    n = RdcuEhciStringAscii(hi, sizeof(hi), out, sizeof(out));
    CHECK_EQ(n, 2, "a byte above 7Fh keeps its low byte");
    CHECK_EQ(out[1], 'B', "the low byte of 0x8042 is B");

    n = RdcuEhciStringAscii(notstr, sizeof(notstr), out, sizeof(out));
    CHECK(n < 0, "not a string descriptor is refused");

    n = RdcuEhciStringAscii(rdc, 3, out, sizeof(out));
    CHECK(n < 0, "a bLength beyond what arrived is refused");

    n = RdcuEhciStringAscii(rdc, sizeof(rdc), out, 2);
    CHECK_EQ(n, 3, "the count is the whole length even when it did not fit");
    CHECK_EQ(out[0], 'R', "R");
    CHECK_EQ(out[1], 0, "truncated at the capacity");
}

/* ------------------------------------------------------------------ */
/* The status mapping (section 8)                                      */
/* ------------------------------------------------------------------ */

static void test_status(void)
{
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_OK), RDCU_WSVC_USBD_SUCCESS,
             "OK to SUCCESS");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_STALL), RDCU_WSVC_USBD_STALL_PID,
             "STALL to STALL_PID");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_BABBLE),
             RDCU_WSVC_USBD_BABBLE_DETECTED, "BABBLE to BABBLE_DETECTED");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_TIMEOUT),
             RDCU_WSVC_USBD_DEV_NOT_RESPONDING, "TIMEOUT to DEV_NOT_RESPONDING");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_GONE), RDCU_WSVC_USBD_DEVICE_GONE,
             "GONE to DEVICE_GONE");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_CANCELLED),
             RDCU_WSVC_USBD_CANCELED, "CANCELLED to CANCELED");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_NOMEM),
             RDCU_WSVC_USBD_INSUFFICIENT_RESOURCES,
             "NOMEM to INSUFFICIENT_RESOURCES");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_PARAM),
             RDCU_WSVC_USBD_INVALID_PARAMETER, "PARAM to INVALID_PARAMETER");
    CHECK_EQ(RdcuWsvcStatusUsbd(RDCU_WSVC_E_IO), RDCU_WSVC_USBD_XACT_ERROR,
             "anything else to XACT_ERROR");

    CHECK_EQ(RdcuWsvcUsbdStatus(RDCU_WSVC_USBD_SUCCESS), RDCU_WSVC_OK,
             "SUCCESS to OK");
    CHECK_EQ(RdcuWsvcUsbdStatus(RDCU_WSVC_USBD_CANCELED),
             RDCU_WSVC_E_CANCELLED, "CANCELED to CANCELLED");
    CHECK_EQ(RdcuWsvcUsbdStatus(RDCU_WSVC_USBD_DEVICE_GONE),
             RDCU_WSVC_E_GONE, "DEVICE_GONE to GONE");
    CHECK_EQ(RdcuWsvcUsbdStatus(RDCU_WSVC_USBD_STALL_PID), RDCU_WSVC_E_IO,
             "a bus error the coarse map takes for IO");
    CHECK_EQ(RdcuWsvcUsbdStatus(RDCU_WSVC_USBD_NOT_ACCESSED), RDCU_WSVC_E_IO,
             "a missed service takes for IO");
}

/* ------------------------------------------------------------------ */
/* The fill and its inverse (section 6.2)                              */
/* ------------------------------------------------------------------ */

static void test_fill(void)
{
    RDCU_WSVC_URB urb;
    RDCU_WSVC_XFER xfer;
    RDCU_WSVC_U32 i;

    for (i = 0; i < 8; i++) {
        urb.Setup[i] = (RDCU_WSVC_U8)(0x80 + i);
    }
    urb.Length = 64;
    urb.Direction = RDCU_WSVC_DIR_IN;
    urb.Flags = RDCU_WSVC_XFER_SHORT_OK;
    urb.StreamId = 0;
    urb.PacketCount = 0;
    RdcuWsvcXferFill(&urb, &xfer);
    for (i = 0; i < 8; i++) {
        CHECK_EQ(xfer.Setup[i], urb.Setup[i], "Setup copied field by field");
    }
    CHECK_EQ(xfer.Length, 64UL, "Length");
    CHECK_EQ(xfer.Direction, RDCU_WSVC_DIR_IN, "Direction");
    CHECK_EQ(xfer.Flags, RDCU_WSVC_XFER_SHORT_OK, "Flags");
    CHECK_EQ(xfer.StreamId, 0UL, "StreamId");
    CHECK_EQ(xfer.PacketCount, 0UL, "a control URB is not isochronous");
    CHECK_EQ(xfer.StartPolicy, RDCU_WSVC_ISO_ASAP, "default start policy");
    CHECK_EQ(xfer.StartFrame, 0UL, "default start frame");

    urb.PacketCount = 3;
    urb.StartPolicy = RDCU_WSVC_ISO_AT_FRAME;
    urb.StartFrame = 100;
    RdcuWsvcXferFill(&urb, &xfer);
    CHECK_EQ(xfer.PacketCount, 3UL, "PacketCount");
    CHECK_EQ(xfer.StartPolicy, RDCU_WSVC_ISO_AT_FRAME, "StartPolicy");
    CHECK_EQ(xfer.StartFrame, 100UL, "StartFrame");

    xfer.Actual = 42;
    xfer.Status = RDCU_WSVC_E_GONE;
    RdcuWsvcXferBack(&xfer, &urb);
    CHECK_EQ(urb.TransferBufferLength, 42UL, "the URB's length from Actual");
    CHECK_EQ(urb.Status, RDCU_WSVC_USBD_DEVICE_GONE,
             "the URB's status from Status mapped to USBD");
}

/* ------------------------------------------------------------------ */
/* The split (section 6.2)                                             */
/* ------------------------------------------------------------------ */

static void test_split(void)
{
    RDCU_WSVC_SPLIT s;
    RDCU_WSVC_U32 piece;
    int last;

    RdcuWsvcSplitBegin(&s, 0, 0);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 65535UL, 512UL, &piece, &last), 0,
             "a URB of 0 has no piece");

    RdcuWsvcSplitBegin(&s, 65535UL, 0);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 65535UL, 512UL, &piece, &last), 1,
             "at the limit, one piece");
    CHECK_EQ(piece, 65535UL, "the piece is the whole length");
    CHECK_EQ(last, 1, "it is the last");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 65535UL, 512UL, &piece, &last), 0, "done");

    RdcuWsvcSplitBegin(&s, 65536UL, 0);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 65535UL, 512UL, &piece, &last), 1,
             "one past the limit splits");
    CHECK_EQ(piece, 65024UL, "a nonfinal piece ends on a packet bound");
    CHECK_EQ(piece % 512UL, 0UL, "the nonfinal piece is whole packets");
    CHECK_EQ(last, 0, "not the last");
    CHECK_EQ(s.PageOffset, 3584UL, "the offset moves by the piece");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 65535UL, 512UL, &piece, &last), 1,
             "the remainder follows");
    CHECK_EQ(piece, 512UL, "the remainder is one packet");
    CHECK_EQ(last, 1, "the last piece");
    CHECK_EQ(s.PageOffset, 0UL, "the offset reaches the page's end");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 65535UL, 512UL, &piece, &last), 0, "done");

    RdcuWsvcSplitBegin(&s, 1000UL, 0);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 1000UL, 512UL, &piece, &last), 1,
             "a last piece is not cut to a packet bound");
    CHECK_EQ(piece, 1000UL, "the whole remaining length");
    CHECK_EQ(last, 1, "it is the last");
}

static void test_split_stuck(void)
{
    RDCU_WSVC_SPLIT s;
    RDCU_WSVC_U32 piece;
    int last;

    /* A room one whole packet short, with bytes beyond it: the rounding
       would leave a piece of 0 and the split would never advance. */
    RdcuWsvcSplitBegin(&s, 1024UL, 3585UL);
    piece = 1UL;
    last = 7;
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last),
             RDCU_WSVC_SPLIT_REFUSED,
             "a room below one whole packet is refused");
    CHECK_EQ(piece, 1UL, "a refusal writes no piece");
    CHECK_EQ(last, 7, "a refusal writes no last");
    CHECK_EQ(s.Left, 1024UL, "a refusal leaves the bytes left");
    CHECK_EQ(s.PageOffset, 3585UL, "a refusal leaves the offset");

    RdcuWsvcSplitBegin(&s, 1024UL, 0);
    piece = 1UL;
    last = 7;
    CHECK_EQ(RdcuWsvcSplitNext(&s, 0UL, 512UL, &piece, &last),
             RDCU_WSVC_SPLIT_REFUSED, "a limit of 0 is refused");
    CHECK_EQ(piece, 1UL, "a refusal writes no piece");
    CHECK_EQ(last, 7, "a refusal writes no last");
    CHECK_EQ(s.Left, 1024UL, "a refusal leaves the bytes left");

    RdcuWsvcSplitBegin(&s, 1024UL, 3584UL);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 0UL, &piece, &last),
             RDCU_WSVC_SPLIT_REFUSED,
             "no packet size with bytes beyond the room is refused");
    CHECK_EQ(s.Left, 1024UL, "a refusal leaves the bytes left");

    /* No packet size, but the rest makes one piece: no packet bound is
       needed and the piece is the whole length. */
    RdcuWsvcSplitBegin(&s, 1024UL, 0);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 65536UL, 0UL, &piece, &last), 1,
             "one piece needs no packet size");
    CHECK_EQ(piece, 1024UL, "the whole length");
    CHECK_EQ(last, 1, "it is the last");

    /* The room of exactly one whole packet: the smallest nonfinal piece. */
    RdcuWsvcSplitBegin(&s, 1024UL, 3584UL);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "a room of one packet makes a piece");
    CHECK_EQ(piece, 512UL, "one packet");
    CHECK_EQ(last, 0, "not the last");
    CHECK_EQ(s.PageOffset, 0UL, "the offset reaches the page's end");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "the rest follows");
    CHECK_EQ(piece, 512UL, "one packet");
    CHECK_EQ(last, 1, "the last");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 0, "done");
}

/* The page list's limit counts the piece's first byte's PageOffset
   (record 0060, section 6.2): a piece's room is the limit less the offset,
   and the offset moves by each piece so that the pieces' page lists cover
   the URB's pages once. */
static void test_split_offset(void)
{
    RDCU_WSVC_SPLIT s;
    RDCU_WSVC_U32 piece;
    int last;

    /* One page of page list, the URB's first byte 1000 bytes into its
       page: 3096 bytes of room, cut to whole packets. */
    RdcuWsvcSplitBegin(&s, 6000UL, 1000UL);
    CHECK_EQ(s.PageOffset, 1000UL, "the first byte's offset taken");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "a piece from 1000 bytes into its page is made");
    CHECK_EQ(piece, 3072UL, "the room of 3096 cut to whole packets");
    CHECK_EQ(last, 0, "not the last");
    CHECK_EQ(s.PageOffset, 4072UL, "the offset moves by the piece");
    CHECK_EQ(s.Left, 2928UL, "the bytes left");

    /* From 4072 the room is 24 bytes, under a packet with bytes left: the
       next piece is refused rather than run past the page list. */
    piece = 1UL;
    last = 7;
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last),
             RDCU_WSVC_SPLIT_REFUSED,
             "the offset leaves 24 bytes: the next piece is refused");
    CHECK_EQ(piece, 1UL, "a refusal writes no piece");
    CHECK_EQ(last, 7, "a refusal writes no last");
    CHECK_EQ(s.PageOffset, 4072UL, "a refusal leaves the offset");
    CHECK_EQ(s.Left, 2928UL, "a refusal leaves the bytes left");

    /* A piece that ends its page starts the next at offset 0. */
    RdcuWsvcSplitBegin(&s, 1024UL, 3584UL);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "the page's last packet is made");
    CHECK_EQ(s.PageOffset, 0UL, "the next piece starts at offset 0");

    /* The limit counts the offset on the last piece too. */
    RdcuWsvcSplitBegin(&s, 500UL, 3600UL);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last),
             RDCU_WSVC_SPLIT_REFUSED,
             "a last piece of 500 does not fit the 496 left");
    RdcuWsvcSplitBegin(&s, 400UL, 3600UL);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "a last piece of 400 fits the 496 left");
    CHECK_EQ(piece, 400UL, "the whole length");
    CHECK_EQ(last, 1, "it is the last");

    /* An offset past a page is taken modulo it. */
    RdcuWsvcSplitBegin(&s, 1024UL, RDCU_WSVC_PAGE_SIZE + 512UL);
    CHECK_EQ(s.PageOffset, 512UL, "an offset past a page taken modulo it");
}

/* The pieces' ends (record 0060, section 6.2): the bytes done are their
   actual bytes summed, and the first piece that ends in error, ends short
   on an IN, or finds a cancel latched with bytes left ends the URB, its
   own status or the cancel's; no further piece is made after any. */
static void test_split_ends(void)
{
    RDCU_WSVC_SPLIT s;
    RDCU_WSVC_U32 piece;
    RDCU_WSVC_I32 st;
    int last;

    /* Three full pieces: the bytes done are their actuals summed. */
    RdcuWsvcSplitBegin(&s, 12288UL, 0);
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "the first piece");
    CHECK_EQ(piece, 4096UL, "a page of packets");
    CHECK_EQ(last, 0, "not the last");
    st = 1;
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, piece,
                                RDCU_WSVC_OK, 0, &st), RDCU_WSVC_SPLIT_MORE,
             "a full piece in the middle is followed by another");
    CHECK_EQ(s.Done, 4096UL, "the bytes done sum");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "the second piece");
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, piece,
                                RDCU_WSVC_OK, 0, &st), RDCU_WSVC_SPLIT_MORE,
             "the second full piece too");
    CHECK_EQ(s.Done, 8192UL, "the bytes done sum again");
    CHECK_EQ(RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last), 1,
             "the last piece");
    CHECK_EQ(last, 1, "the last");
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, piece,
                                RDCU_WSVC_OK, 0, &st), RDCU_WSVC_SPLIT_END,
             "the last piece ends the URB");
    CHECK_EQ(st, RDCU_WSVC_OK, "its own status");
    CHECK_EQ(s.Done, 12288UL, "the whole length done");
    CHECK_EQ(s.Left, 0UL, "nothing left");

    /* A piece that fails in the middle ends the URB with its own status,
       its actual bytes counted; no further piece is made. */
    RdcuWsvcSplitBegin(&s, 12288UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, 100UL,
                                RDCU_WSVC_E_STALL, 0, &st),
             RDCU_WSVC_SPLIT_END, "a failing piece ends the URB");
    CHECK_EQ(st, RDCU_WSVC_E_STALL, "the piece's own status");
    CHECK_EQ(s.Done, 100UL, "its actual bytes counted");
    CHECK_EQ(s.Left, 8192UL, "the bytes left are not made into pieces");

    /* A short IN in the middle ends the URB with its own status. */
    RdcuWsvcSplitBegin(&s, 12288UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_IN, piece, piece,
                                RDCU_WSVC_OK, 0, &st), RDCU_WSVC_SPLIT_MORE,
             "a whole IN piece is followed by another");
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_IN, piece, 100UL,
                                RDCU_WSVC_OK, 0, &st), RDCU_WSVC_SPLIT_END,
             "a short IN ends the URB");
    CHECK_EQ(st, RDCU_WSVC_OK, "the short piece's own status");
    CHECK_EQ(s.Done, 4196UL, "the bytes done so far");
    CHECK_EQ(s.Left, 4096UL, "the bytes left are not made into pieces");

    /* A cancel latched between pieces ends the URB cancelled. */
    RdcuWsvcSplitBegin(&s, 12288UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, piece,
                                RDCU_WSVC_OK, 1, &st), RDCU_WSVC_SPLIT_END,
             "a latched cancel ends the URB");
    CHECK_EQ(st, RDCU_WSVC_E_CANCELLED, "the URB cancelled");
    CHECK_EQ(s.Done, 4096UL, "the pieces' bytes so far");
    CHECK_EQ(s.Left, 8192UL, "no further piece is made");

    /* A latched cancel stands over a short IN's own end with bytes
       left. */
    RdcuWsvcSplitBegin(&s, 12288UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_IN, piece, 100UL,
                                RDCU_WSVC_OK, 1, &st), RDCU_WSVC_SPLIT_END,
             "a short piece with a latch ends the URB");
    CHECK_EQ(st, RDCU_WSVC_E_CANCELLED,
             "cancelled, not the short piece's status");
    CHECK_EQ(s.Done, 100UL, "its actual bytes counted");

    /* A latched cancel on a last piece that ended short ends it cancelled
       too: bytes are left. */
    RdcuWsvcSplitBegin(&s, 4096UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(last, 1, "the whole length is the last piece");
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_IN, piece, 100UL,
                                RDCU_WSVC_OK, 1, &st), RDCU_WSVC_SPLIT_END,
             "a short last piece with a latch ends the URB");
    CHECK_EQ(st, RDCU_WSVC_E_CANCELLED, "cancelled: bytes were left");

    /* The last full piece's own end stands over a latch: no bytes are
       left. */
    RdcuWsvcSplitBegin(&s, 4096UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, piece,
                                RDCU_WSVC_OK, 1, &st), RDCU_WSVC_SPLIT_END,
             "the last piece ends the URB");
    CHECK_EQ(st, RDCU_WSVC_OK, "its own status, the latch having no piece to stop");

    /* A failing piece's status stands over a latch. */
    RdcuWsvcSplitBegin(&s, 12288UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, 10UL,
                                RDCU_WSVC_E_IO, 1, &st), RDCU_WSVC_SPLIT_END,
             "a failing piece ends it too");
    CHECK_EQ(st, RDCU_WSVC_E_IO, "the failure's status, not the cancel's");

    /* An actual past the piece is counted as the piece. */
    RdcuWsvcSplitBegin(&s, 12288UL, 0);
    (void)RdcuWsvcSplitNext(&s, 4096UL, 512UL, &piece, &last);
    CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece, piece + 1UL,
                                RDCU_WSVC_OK, 0, &st), RDCU_WSVC_SPLIT_MORE,
             "an over-reported piece is still followed by another");
    CHECK_EQ(s.Done, piece, "counted as the piece");
}

static void test_split_progress(void)
{
    static const RDCU_WSVC_U32 cases[][4] = {
        { 65536UL, 65535UL, 512UL, 0UL },
        { 20000UL, 8192UL, 512UL, 0UL },
        { 13000UL, 8192UL, 512UL, 1000UL },
        { 13000UL, 8192UL, 512UL, 3500UL },
        { 8192UL, 8192UL, 512UL, 0UL },
        { 1UL, 4096UL, 1UL, 0UL }
    };
    RDCU_WSVC_SPLIT s;
    RDCU_WSVC_U32 n;

    for (n = 0; n < sizeof(cases) / sizeof(cases[0]); n++) {
        RDCU_WSVC_U32 length = cases[n][0];
        RDCU_WSVC_U32 limit = cases[n][1];
        RDCU_WSVC_U32 maxPacket = cases[n][2];
        RDCU_WSVC_U32 pageOffset = cases[n][3];
        RDCU_WSVC_U32 total = 0;
        RDCU_WSVC_U32 steps;
        int ended = 0;

        RdcuWsvcSplitBegin(&s, length, pageOffset);
        for (steps = 0; steps < 64; steps++) {
            RDCU_WSVC_U32 before = s.Left;
            RDCU_WSVC_U32 offset = s.PageOffset;
            RDCU_WSVC_U32 room = (limit > offset) ? limit - offset : 0;
            RDCU_WSVC_U32 piece = 0;
            RDCU_WSVC_I32 st = 0;
            int last = -1;
            int r;

            r = RdcuWsvcSplitNext(&s, limit, maxPacket, &piece, &last);
            CHECK_EQ(r, 1, "every iteration but the last answers a piece");
            CHECK(piece <= room,
                  "a piece is never over the room the limit and the offset leave");
            CHECK(s.Left < before,
                  "a successful iteration reduces the bytes left");
            CHECK_EQ(before - s.Left, piece,
                     "the bytes left fall by the piece");
            CHECK_EQ(s.PageOffset,
                     (offset + piece) & (RDCU_WSVC_PAGE_SIZE - 1UL),
                     "the offset moves by the piece");
            if (!last) {
                CHECK_EQ(piece % maxPacket, 0UL,
                         "a nonfinal piece is whole packets");
            }
            total += piece;
            CHECK_EQ(RdcuWsvcSplitAfter(&s, last, RDCU_WSVC_DIR_OUT, piece,
                                        piece, RDCU_WSVC_OK, 0, &st),
                     last ? RDCU_WSVC_SPLIT_END : RDCU_WSVC_SPLIT_MORE,
                     "only the last piece ends the URB");
            if (last) {
                ended = 1;
                break;
            }
        }
        CHECK_EQ(ended, 1, "the split reaches its end");
        CHECK_EQ(s.Left, 0UL, "and leaves nothing");
        CHECK_EQ(total, length, "the pieces are the whole length");
        CHECK_EQ(s.Done, length, "the bytes done are the whole length");
    }
}

static void test_split_zero(void)
{
    CHECK_EQ(RdcuWsvcSplitZero(1, 1, RDCU_WSVC_DIR_OUT, 1024UL, 512UL), 1,
             "a whole-packet OUT asks the zero packet on its last piece");
    CHECK_EQ(RdcuWsvcSplitZero(1, 1, RDCU_WSVC_DIR_OUT, 1023UL, 512UL), 0,
             "not a whole number of packets");
    CHECK_EQ(RdcuWsvcSplitZero(1, 1, RDCU_WSVC_DIR_IN, 1024UL, 512UL), 0,
             "not on an IN");
    CHECK_EQ(RdcuWsvcSplitZero(1, 0, RDCU_WSVC_DIR_OUT, 1024UL, 512UL), 0,
             "not on a nonfinal piece");
    CHECK_EQ(RdcuWsvcSplitZero(0, 1, RDCU_WSVC_DIR_OUT, 1024UL, 512UL), 0,
             "not when the URB did not ask it");
    CHECK_EQ(RdcuWsvcSplitZero(1, 1, RDCU_WSVC_DIR_OUT, 0UL, 512UL), 0,
             "not on a length of 0");
}

/* ------------------------------------------------------------------ */
/* The transfer's references (section 6.2)                             */
/* ------------------------------------------------------------------ */

static void test_life(void)
{
    RDCU_WSVC_XFER_LIFE l;

    RdcuWsvcXferLifeInit(&l, 5);
    CHECK_EQ(RdcuWsvcXferLifeCancel(&l, 5), 1, "a cancel with the number takes");
    CHECK_EQ(RdcuWsvcXferLifeEnd(&l), 0, "its reference keeps it past the end");
    CHECK_EQ(RdcuWsvcXferLifeDrop(&l), 1, "the last reference frees it");

    RdcuWsvcXferLifeInit(&l, 5);
    CHECK_EQ(RdcuWsvcXferLifeCancel(&l, 6), 0, "a changed number is refused");
    CHECK_EQ(RdcuWsvcXferLifeEnd(&l), 1, "the dispatch's reference is the last");

    RdcuWsvcXferLifeInit(&l, 5);
    CHECK_EQ(RdcuWsvcXferLifeEnd(&l), 1, "the end drops the one reference");
    CHECK_EQ(RdcuWsvcXferLifeCancel(&l, 5), 0, "a cancel after the end does nothing");
}

/* ------------------------------------------------------------------ */
/* The one-transfer cancel (section 6.3)                               */
/* ------------------------------------------------------------------ */

static void test_cancel_one(void)
{
    RDCU_WSVC_CTL_CANCEL ctl;
    RDCU_WSVC_PIPE_CANCEL pipe;
    RDCU_WSVC_XFER_MARK one;
    RDCU_WSVC_XFER_MARK two;

    ctl.CancelWork = 0;
    pipe.CancelPending = 0;
    pipe.Xfers = 2;
    one.CancelRequested = 0;
    two.CancelRequested = 0;

    CHECK_EQ(RdcuWsvcCancelOne(&ctl, &pipe, &one, 1), 1, "the one is marked");
    CHECK_EQ(one.CancelRequested, 1UL, "its mark set");
    CHECK_EQ(pipe.CancelPending, 1UL, "the pipe's pending set");
    CHECK_EQ(ctl.CancelWork, 1UL, "the controller's work set from clear");
    CHECK_EQ(two.CancelRequested, 0UL, "the pipe's other transfer left running");

    CHECK_EQ(RdcuWsvcCancelOne(&ctl, &pipe, &two, 0), 0, "not on the pipe: nothing");
    CHECK_EQ(two.CancelRequested, 0UL, "nothing marked");
    CHECK_EQ(ctl.CancelWork, 1UL, "the controller's work left as it was");
}

/* ------------------------------------------------------------------ */
/* The bounce block (section 6.2)                                      */
/* ------------------------------------------------------------------ */

static void test_bounce(void)
{
    CHECK_EQ(RdcuWsvcBounceDispose(1, 1), RDCU_WSVC_BOUNCE_KEEP,
             "a bounce block of a transfer told kept is kept");
    CHECK_EQ(RdcuWsvcBounceDispose(1, 0), RDCU_WSVC_BOUNCE_FREE,
             "a bounce block whose callback runs is freed");
    CHECK_EQ(RdcuWsvcBounceDispose(0, 1), RDCU_WSVC_BOUNCE_FREE,
             "no block: nothing to keep");
}

/* ------------------------------------------------------------------ */
/* The isochronous exact statuses (section 6.2)                        */
/* ------------------------------------------------------------------ */

static void test_iso(void)
{
    RDCU_WSVC_I32 urb_status[2];
    RDCU_WSVC_U32 urb_length[2];
    RDCU_WSVC_U32 actual[2];
    RDCU_WSVC_I32 exact[2];

    actual[0] = 10;
    actual[1] = 20;
    exact[0] = RDCU_WSVC_USBD_NOT_ACCESSED;
    exact[1] = RDCU_WSVC_USBD_DATA_OVERRUN;
    CHECK_EQ(RdcuWsvcIsoStatuses(urb_status, urb_length, actual, exact, 2), 2UL,
             "both packets are errors");
    CHECK_EQ(urb_status[0], RDCU_WSVC_USBD_NOT_ACCESSED,
             "the first packet's exact status kept");
    CHECK_EQ(urb_status[1], RDCU_WSVC_USBD_DATA_OVERRUN,
             "the second packet's exact status kept");
    CHECK_EQ(RdcuWsvcUsbdStatus(urb_status[0]), RDCU_WSVC_E_IO,
             "the first maps to IO");
    CHECK_EQ(RdcuWsvcUsbdStatus(urb_status[1]), RDCU_WSVC_E_IO,
             "the second maps to IO too");
    CHECK(urb_status[0] != urb_status[1],
          "two errors both IO still reach the URB distinct");
    CHECK_EQ(urb_length[0], 10UL, "the first packet's length");
    CHECK_EQ(urb_length[1], 20UL, "the second packet's length");

    exact[0] = RDCU_WSVC_USBD_SUCCESS;
    exact[1] = RDCU_WSVC_USBD_NOT_ACCESSED;
    CHECK_EQ(RdcuWsvcIsoStatuses(urb_status, urb_length, actual, exact, 2), 1UL,
             "one success, one error: the count is one");
}

/* ------------------------------------------------------------------ */
/* The presentation's generation (section 7)                           */
/* ------------------------------------------------------------------ */

static void test_pdo(void)
{
    RDCU_WSVC_PDO pdo;

    RdcuWsvcPdoPresent(&pdo, 5);
    CHECK_EQ(pdo.Generation, 5UL, "the generation kept at the presentation");
    CHECK_EQ(pdo.Dormant, 0UL, "not dormant at the presentation");
    RdcuWsvcPdoDormant(&pdo);
    CHECK_EQ(pdo.Generation, 5UL, "the generation kept across the dormant");
    CHECK_EQ(RdcuWsvcPdoRevive(&pdo, 5), 1, "the same generation revives");
    CHECK_EQ(RdcuWsvcPdoRevive(&pdo, 6), 0, "a later generation is replaced");
    RdcuWsvcPdoPresent(&pdo, 6);
    CHECK_EQ(RdcuWsvcPdoRevive(&pdo, 6), 0, "not dormant: no revival");
}

/* ------------------------------------------------------------------ */
/* The deferred gate (section 4)                                       */
/* ------------------------------------------------------------------ */

static void test_gate(void)
{
    RDCU_WSVC_GATE g;

    RdcuWsvcGateInit(&g);
    CHECK_EQ(g.Running, 0UL, "the gate begins clear");
    CHECK_EQ(RdcuWsvcGateEnter(&g), 1, "the first caller enters");
    CHECK_EQ(RdcuWsvcGateEnter(&g), 0, "a caller while running is owed");
    CHECK_EQ(g.Owed, 1UL, "the owed word is set");
    CHECK_EQ(RdcuWsvcGateLeave(&g), 1, "the owed request runs again");
    CHECK_EQ(g.Owed, 0UL, "the owed word is cleared");
    CHECK_EQ(g.Running, 1UL, "still running");
    CHECK_EQ(RdcuWsvcGateLeave(&g), 0, "then the gate is let go");
    CHECK_EQ(g.Running, 0UL, "the running word is cleared");
}

/* Design record 0060, step W3: an event wait's decision, cancelled over
   signalled, a cancelled or undecided wait leaving the event as it was, a
   synchronization event's signal taken with its wake cleared, a
   notification event's left set. */
static void test_wait_decide(void)
{
    RDCU_WSVC_U32 sig;
    int clear;

    sig = 1;
    clear = 7;
    CHECK_EQ(RdcuWsvcWaitDecide(1, 1, &sig, &clear), RDCU_WSVC_WAIT_CANCELLED,
             "cancelled over signalled");
    CHECK_EQ(sig, 1UL, "a cancelled wait leaves a synchronization signal");
    CHECK_EQ(clear, 0, "and its wake");
    CHECK_EQ(RdcuWsvcWaitDecide(1, 0, &sig, &clear), RDCU_WSVC_WAIT_CANCELLED,
             "cancelled, notification");
    CHECK_EQ(sig, 1UL, "a cancelled wait leaves a notification signal");
    sig = 0;
    CHECK_EQ(RdcuWsvcWaitDecide(1, 1, &sig, &clear), RDCU_WSVC_WAIT_CANCELLED,
             "cancelled, nothing signalled");
    CHECK_EQ(RdcuWsvcWaitDecide(0, 1, &sig, &clear), RDCU_WSVC_WAIT_NONE,
             "nothing signalled: undecided");
    CHECK_EQ(sig, 0UL, "the event untouched");
    CHECK_EQ(clear, 0, "no wake cleared");
    sig = 1;
    CHECK_EQ(RdcuWsvcWaitDecide(0, 1, &sig, &clear), RDCU_WSVC_WAIT_SIGNALLED,
             "signalled, synchronization");
    CHECK_EQ(sig, 0UL, "the signal taken");
    CHECK_EQ(clear, 1, "its wake cleared");
    CHECK_EQ(RdcuWsvcWaitDecide(0, 1, &sig, &clear), RDCU_WSVC_WAIT_NONE,
             "one waiter released per set");
    sig = 1;
    CHECK_EQ(RdcuWsvcWaitDecide(0, 0, &sig, &clear), RDCU_WSVC_WAIT_SIGNALLED,
             "signalled, notification");
    CHECK_EQ(sig, 1UL, "a notification event stays set");
    CHECK_EQ(clear, 0, "its wake left set");
    CHECK_EQ(RdcuWsvcWaitDecide(0, 0, &sig, &clear), RDCU_WSVC_WAIT_SIGNALLED,
             "every wait returns signalled until reset");
}

/* A scripted event wait for the course: the clock advances by each slice
   asked (or by Short less, a wait answered early); the event is set once
   the clock reaches SetAt (~0: never), the cancel word once it reaches
   CancelAt (~0: never); Sync makes it a synchronization event. */
typedef struct WaitScript {
    RDCU_WSVC_U32 Now;
    RDCU_WSVC_U32 SetAt;
    RDCU_WSVC_U32 CancelAt;
    RDCU_WSVC_U32 Signalled;
    RDCU_WSVC_U32 Short;
    int Sync;
    int Decides;
    int Slices;
    int FreezeAfter;
    int Caps;
    int Coarse;
    RDCU_WSVC_U32 Us;
    RDCU_WSVC_U32 LongestSlice;
} WAIT_SCRIPT;

static WAIT_SCRIPT *StallScript;

#define SCRIPT_NEVER 0xFFFFFFFFUL

static int scriptDecide(void *ctx)
{
    WAIT_SCRIPT *w = (WAIT_SCRIPT *)ctx;
    int clear;

    w->Decides++;
    if (w->SetAt != SCRIPT_NEVER && w->Now >= w->SetAt) {
        w->Signalled = 1;
        w->SetAt = SCRIPT_NEVER;
    }
    return RdcuWsvcWaitDecide((w->CancelAt != SCRIPT_NEVER &&
                               w->Now >= w->CancelAt) ? 1 : 0,
                              w->Sync, &w->Signalled, &clear);
}

static RDCU_WSVC_U32 scriptClock(void *ctx)
{
    return ((WAIT_SCRIPT *)ctx)->Now;
}

static void scriptSlice(void *ctx, RDCU_WSVC_U32 ms)
{
    WAIT_SCRIPT *w = (WAIT_SCRIPT *)ctx;

    w->Slices++;
    if (ms > w->LongestSlice) {
        w->LongestSlice = ms;
    }
    if (w->FreezeAfter >= 0 && w->Slices > 420) {
        printf("frozen event wait exceeded its slice cap\n");
        exit(1);
    }
    if (w->Coarse) {
        w->Us += 50;
        w->Now = (w->Us / 16000) * 16;
    } else if (w->FreezeAfter < 0 || w->Slices <= w->FreezeAfter) {
        w->Now += (w->Short != 0 && ms > w->Short) ? ms - w->Short : ms;
    }
}

/* Host test callback, no lock held. */
static void scriptCapped(void *ctx)
{
    ((WAIT_SCRIPT *)ctx)->Caps++;
}

static void scriptStall(RDCU_WSVC_U32 us)
{
    WAIT_SCRIPT *w = StallScript;

    if (w->Coarse) {
        w->Us += us;
        w->Now = (w->Us / 16000) * 16;
    }
}

static const RDCU_WSVC_WAIT_OPS scriptOps = {
    scriptDecide, scriptClock, scriptSlice, scriptStall, scriptCapped
};

static void scriptBegin(WAIT_SCRIPT *w, RDCU_WSVC_U32 now, RDCU_WSVC_U32 setAt,
                        RDCU_WSVC_U32 cancelAt, int sync)
{
    w->Now = now;
    w->SetAt = setAt;
    w->CancelAt = cancelAt;
    w->Signalled = 0;
    w->Short = 0;
    w->Sync = sync;
    w->Decides = 0;
    w->Slices = 0;
    w->FreezeAfter = -1;
    w->Caps = w->Coarse = 0;
    w->Us = w->LongestSlice = 0;
    StallScript = w;
}

/* Issue 0034: an event wait's course answers signalled when the event is
   set before the wait and when it is set during it, for either kind of
   event, and never the undecided value; it times out after its time on the
   clock, across the clock's wrap and with slices answered early; the
   cancel word ends it over a set event, which it leaves set; each slice is
   at most the slice given. */
static void test_wait_run(void)
{
    WAIT_SCRIPT w;

    scriptBegin(&w, 100, 100, SCRIPT_NEVER, 0);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_SIGNALLED,
             "set before the wait: signalled (notification)");
    CHECK_EQ(w.Slices, 0, "at once, no slice waited");
    CHECK_EQ(w.Signalled, 1UL, "a notification event stays set");
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_SIGNALLED, "and the next wait is signalled too");

    scriptBegin(&w, 100, 100, SCRIPT_NEVER, 1);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_SIGNALLED,
             "set before the wait: signalled (synchronization)");
    CHECK_EQ(w.Signalled, 0UL, "its signal taken");
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_TIMED_OUT,
             "the next wait finds it taken and times out");

    scriptBegin(&w, 1000, 1040, SCRIPT_NEVER, 0);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_SIGNALLED,
             "set during the wait: signalled (notification)");
    CHECK_EQ(w.Slices, 3, "after the slices up to its set");
    CHECK_EQ(w.LongestSlice, 16UL, "each at most the slice given");

    scriptBegin(&w, 1000, 1040, SCRIPT_NEVER, 1);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_SIGNALLED,
             "set during the wait: signalled (synchronization)");
    CHECK_EQ(w.Signalled, 0UL, "its signal taken");

    scriptBegin(&w, 0xFFFFFFF0UL, SCRIPT_NEVER, SCRIPT_NEVER, 0);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_TIMED_OUT,
             "never set: timed out, across the clock's wrap");
    CHECK_EQ((RDCU_WSVC_U32)(w.Now - 0xFFFFFFF0UL), 100UL,
             "after exactly its time");
    CHECK_EQ(w.Decides, w.Slices + 1,
             "decided before each slice and after the last");

    scriptBegin(&w, 0, SCRIPT_NEVER, SCRIPT_NEVER, 0);
    w.Short = 6;
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 50, 16),
             RDCU_WSVC_WAIT_TIMED_OUT,
             "slices answered early: still the whole time");
    CHECK_EQ(w.Now >= 50UL ? 1 : 0, 1, "measured on the clock, not by slices");

    scriptBegin(&w, 0, 0, 0, 1);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_CANCELLED, "the word over a set event: cancelled");
    CHECK_EQ(w.Signalled, 1UL, "the signal left for the next wait");

    scriptBegin(&w, 0, SCRIPT_NEVER, 32, 0);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 1000, 16),
             RDCU_WSVC_WAIT_CANCELLED,
             "the word set during the wait: cancelled at the next decision");
    CHECK_EQ(w.Now, 32UL, "within a slice of its set");

    scriptBegin(&w, 7, SCRIPT_NEVER, SCRIPT_NEVER, 0);
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 0, 16),
             RDCU_WSVC_WAIT_TIMED_OUT, "a wait of 0 not set: timed out at once");
    CHECK_EQ(w.Slices, 0, "no slice");
    w.Signalled = 1;
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 0, 16),
             RDCU_WSVC_WAIT_SIGNALLED, "a wait of 0 set: signalled");

    CHECK_EQ((RDCU_WSVC_WAIT_TIMED_OUT != RDCU_WSVC_WAIT_NONE &&
              RDCU_WSVC_WAIT_SIGNALLED != RDCU_WSVC_WAIT_NONE &&
              RDCU_WSVC_WAIT_CANCELLED != RDCU_WSVC_WAIT_NONE) ? 1 : 0, 1,
             "no answer is the undecided value");
}

/* ------------------------------------------------------------------ */
/* Step W4's pure parts (record 0060, sections 6.2 and 6.3)            */
/* ------------------------------------------------------------------ */

/* The page list a piece's runs make: whole aligned pages, the first's
   offset kept, a run that breaks the form or overflows the room clearing
   Fit, a run that cannot be mapped refused. */
static void test_pages(void)
{
    RDCU_WSVC_PAGE_LIST l;
    RDCU_WSVC_U32 pages[8];

    /* One run inside a page, at an offset: one page, its offset. */
    RdcuWsvcPagesBegin(&l, pages, 8);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x10010UL, 0x20UL, 0, 0x20UL), 1, "a short run maps");
    CHECK_EQ(l.Fit, 1UL, "it fits");
    CHECK_EQ(l.Count, 1UL, "one page");
    CHECK_EQ(l.First, 0x10UL, "the first byte's offset");
    CHECK_EQ(pages[0], 0x10000UL, "the page's own address");

    /* A run that crosses a page: two pages, in order. */
    RdcuWsvcPagesBegin(&l, pages, 8);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x20F00UL, 0x200UL, 0, 0x200UL), 1, "a crossing run maps");
    CHECK_EQ(l.Count, 2UL, "two pages");
    CHECK_EQ(pages[1], 0x21000UL, "the second page follows");

    /* Two runs on separate pages, the first ending on a page and the
       second beginning on one: they fit. */
    RdcuWsvcPagesBegin(&l, pages, 8);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x30800UL, 0x800UL, 0, 0x1800UL), 1, "first run");
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x50000UL, 0x1000UL, 0x800UL, 0x1800UL), 1, "second run");
    CHECK_EQ(l.Fit, 1UL, "page-aligned runs fit");
    CHECK_EQ(l.Count, 2UL, "two pages");
    CHECK_EQ(pages[0], 0x30000UL, "the first run's page");
    CHECK_EQ(pages[1], 0x50000UL, "the second run's page");

    /* A middle run that begins inside a page breaks the form. */
    RdcuWsvcPagesBegin(&l, pages, 8);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x30000UL, 0x1000UL, 0, 0x2000UL), 1, "first run");
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x50010UL, 0x1000UL, 0x1000UL, 0x2000UL), 1, "the run maps");
    CHECK_EQ(l.Fit, 0UL, "a run beginning inside a page does not fit");

    /* A run that ends inside a page with bytes left breaks it too. */
    RdcuWsvcPagesBegin(&l, pages, 8);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x30000UL, 0x800UL, 0, 0x2000UL), 1, "the run maps");
    CHECK_EQ(l.Fit, 0UL, "a run ending inside a page with bytes left does not fit");

    /* The last run may end anywhere. */
    RdcuWsvcPagesBegin(&l, pages, 8);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x30000UL, 0x1000UL, 0, 0x1800UL), 1, "first run");
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x40000UL, 0x800UL, 0x1000UL, 0x1800UL), 1, "last run");
    CHECK_EQ(l.Fit, 1UL, "the last run ends inside a page");
    CHECK_EQ(l.Count, 2UL, "two pages");

    /* More pages than the room: no longer fits, nothing written past it. */
    pages[2] = 0xDEADUL;
    RdcuWsvcPagesBegin(&l, pages, 2);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x60000UL, 0x3000UL, 0, 0x3000UL), 1, "the run maps");
    CHECK_EQ(l.Fit, 0UL, "three pages in a room of two do not fit");
    CHECK_EQ(l.Count, 0UL, "none listed");
    CHECK_EQ(pages[2], 0xDEADUL, "nothing past the room");

    /* Refusals: no bytes, more than is left, a range past 4 GB. */
    RdcuWsvcPagesBegin(&l, pages, 8);
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x10000UL, 0, 0, 0x100UL), 0, "a run of no bytes");
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0x10000UL, 0x200UL, 0, 0x100UL), 0, "a run past the piece");
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0xFFFFF000UL, 0x2000UL, 0, 0x2000UL), 0,
             "a range that wraps past 4 GB");
    CHECK_EQ(RdcuWsvcPagesAdd(&l, 0xFFFFF000UL, 0x1000UL, 0, 0x1000UL), 1,
             "the last page below 4 GB maps");
}

/* A piece's room: the grant, held to the device's limits in whole pages. */
static void test_room(void)
{
    CHECK_EQ(RdcuWsvcPieceRoom(17, 0, 0, 0), 17UL * 4096UL, "the grant alone");
    CHECK_EQ(RdcuWsvcPieceRoom(1024, 1, 0x200000UL, 0x200000UL), 0x200000UL,
             "held to SgMax");
    CHECK_EQ(RdcuWsvcPieceRoom(1024, 1, 0x200000UL, 0x10000UL), 0x10000UL,
             "held to MaxTransfer");
    CHECK_EQ(RdcuWsvcPieceRoom(1024, 1, 0x200FFFUL, 0x300000UL), 0x200000UL,
             "SgMax taken in whole pages");
    CHECK_EQ(RdcuWsvcPieceRoom(4, 1, 0x200000UL, 0x200000UL), 4UL * 4096UL,
             "the grant smaller than the limits");
    CHECK_EQ(RdcuWsvcPieceRoom(0x80001UL, 0, 0, 0), 0x80001000UL,
             "the register-free grant's count of pages");
    CHECK_EQ(RdcuWsvcPieceRoom(0x100001UL, 0, 0, 0), 0xFFFFF000UL,
             "a grant past 32 bits of bytes held within them");
    CHECK_EQ(RdcuWsvcPieceRoom(8, 1, 0, 0x200000UL), 0UL, "no page list: no room");
}

/* The URB's status: the engine's code, else the status mapped. */
static void test_urb_usbd(void)
{
    CHECK_EQ(RdcuWsvcUrbUsbd(RDCU_WSVC_USBD_SUCCESS, RDCU_WSVC_OK),
             RDCU_WSVC_USBD_SUCCESS, "success stays success");
    CHECK_EQ(RdcuWsvcUrbUsbd(RDCU_WSVC_USBD_STALL_PID, RDCU_WSVC_E_STALL),
             RDCU_WSVC_USBD_STALL_PID, "the engine's code wins");
    CHECK_EQ(RdcuWsvcUrbUsbd(RDCU_WSVC_USBD_XACT_ERROR, RDCU_WSVC_E_IO),
             RDCU_WSVC_USBD_XACT_ERROR, "an exact code kept over E_IO");
    CHECK_EQ(RdcuWsvcUrbUsbd(RDCU_WSVC_USBD_DATA_OVERRUN, RDCU_WSVC_E_IO),
             RDCU_WSVC_USBD_DATA_OVERRUN,
             "an exact code the mapping would not give kept");
    CHECK_EQ(RdcuWsvcUrbUsbd(RDCU_WSVC_USBD_SUCCESS, RDCU_WSVC_E_CANCELLED),
             RdcuWsvcStatusUsbd(RDCU_WSVC_E_CANCELLED),
             "no code: the status mapped");
    CHECK_EQ(RdcuWsvcUrbUsbd(RDCU_WSVC_USBD_SUCCESS, RDCU_WSVC_E_GONE),
             RDCU_WSVC_USBD_DEVICE_GONE, "no code, gone: DEVICE_GONE");
}

/* The device's gate: calls enter while open, the close counts those still
   in, none enters while closed, the open lets them in again. */
static void test_call_gate(void)
{
    RDCU_WSVC_CALL_GATE g;

    g.Calls = 0;
    g.Closing = 0;
    CHECK_EQ(RdcuWsvcCallEnter(&g), 1, "a call enters an open gate");
    CHECK_EQ(RdcuWsvcCallEnter(&g), 1, "a second too");
    CHECK_EQ(g.Calls, 2UL, "two calls counted");
    CHECK_EQ(RdcuWsvcCallClose(&g), 2UL, "the close counts the two still in");
    CHECK_EQ(RdcuWsvcCallEnter(&g), 0, "no call enters a closed gate");
    CHECK_EQ(g.Calls, 2UL, "the refused call is not counted");
    RdcuWsvcCallLeave(&g);
    RdcuWsvcCallLeave(&g);
    CHECK_EQ(g.Calls, 0UL, "both left: the thread's wait ends");
    RdcuWsvcCallLeave(&g);
    CHECK_EQ(g.Calls, 0UL, "a leave with none in is ignored");
    RdcuWsvcCallOpen(&g);
    CHECK_EQ(RdcuWsvcCallEnter(&g), 1, "the open lets a call in again");
    CHECK_EQ(RdcuWsvcCallClose(&g), 1UL, "and a close counts it");
}

/* An isochronous IN's bounce block copied out as rdcu_hcd_io.c's
   hcdUxIsoCopyOut does, packet by packet at each packet's offset. */
static void iso_copy(unsigned char *dst, const unsigned char *src,
                     RDCU_WSVC_U32 pieceStart, RDCU_WSVC_U32 piece,
                     const RDCU_WSVC_U32 *offset, const RDCU_WSVC_U32 *actual,
                     unsigned count)
{
    RDCU_WSVC_U32 at;
    RDCU_WSVC_U32 j;
    unsigned i;

    for (i = 0; i < count; i++) {
        if (RdcuWsvcIsoSpan(pieceStart, piece, offset[i], actual[i], &at)) {
            for (j = 0; j < actual[i]; j++) {
                dst[at + j] = src[at + j];
            }
        }
    }
}

static void test_iso_span(void)
{
    static unsigned char bounce[3072];
    static unsigned char client[3072];
    RDCU_WSVC_U32 offset[3];
    RDCU_WSVC_U32 actual[3];
    RDCU_WSVC_U32 at;
    unsigned i;
    int good;

    at = 7;
    CHECK_EQ(RdcuWsvcIsoSpan(0, 3072, 1024, 16, &at), 1, "a packet inside the piece");
    CHECK_EQ(at, 1024UL, "at its own offset");
    CHECK_EQ(RdcuWsvcIsoSpan(0, 3072, 1024, 0, &at), 0, "a packet that received nothing");
    CHECK_EQ(RdcuWsvcIsoSpan(0, 3072, 3056, 16, &at), 1, "one ending at the piece's end");
    CHECK_EQ(RdcuWsvcIsoSpan(0, 3072, 3057, 16, &at), 0, "one past it");
    CHECK_EQ(RdcuWsvcIsoSpan(0, 3072, 3073, 1, &at), 0, "one starting past it");
    CHECK_EQ(RdcuWsvcIsoSpan(0, 3072, 0xFFFFFFF0UL, 0x20UL, &at), 0,
             "one whose end wraps");
    CHECK_EQ(RdcuWsvcIsoSpan(1024, 2048, 512, 16, &at), 0, "one before the piece");
    CHECK_EQ(RdcuWsvcIsoSpan(1024, 2048, 2048, 16, &at), 1, "a later piece's packet");
    CHECK_EQ(at, 1024UL, "at its offset from the piece's first byte");

    /* Three packets of 1024 bytes: the first received 16, the second
       nothing (an error), the third 16; Actual 32. */
    for (i = 0; i < sizeof(bounce); i++) {
        bounce[i] = (unsigned char)(i * 7 + 1);
        client[i] = 0xEE;
    }
    offset[0] = 0;    actual[0] = 16;
    offset[1] = 1024; actual[1] = 0;
    offset[2] = 2048; actual[2] = 16;
    iso_copy(client, bounce, 0, 3072, offset, actual, 3);
    good = 1;
    for (i = 0; i < sizeof(client); i++) {
        int in = (i < 16) || (i >= 2048 && i < 2064);
        if (in ? client[i] != bounce[i] : client[i] != 0xEE) {
            good = 0;
        }
    }
    CHECK_EQ(good, 1, "each packet's bytes at its offset, the gaps untouched");
}

/* The live trace's sinks (record 0060, step W6; question 1605): on VMM with
   the port written, the port alone, so that a line WINWDM.386 also writes
   to port 0xE9 from DbgPrint is there once; every other case keeps the
   debugger. */
static void test_dbg_sinks(void)
{
    CHECK_EQ(RdcuWsvcDbgSinks(1, 1), RDCU_WSVC_DBG_PORT,
             "port built, VMM: the port alone");
    CHECK_EQ(RdcuWsvcDbgSinks(1, 0), RDCU_WSVC_DBG_PORT | RDCU_WSVC_DBG_DEBUGGER,
             "port built, NT or not sure: the port, then the debugger");
    CHECK_EQ(RdcuWsvcDbgSinks(0, 1), RDCU_WSVC_DBG_DEBUGGER,
             "no port, VMM: the debugger alone, no line lost");
    CHECK_EQ(RdcuWsvcDbgSinks(0, 0), RDCU_WSVC_DBG_DEBUGGER,
             "no port, NT: the debugger alone");
    CHECK(RDCU_WSVC_DBG_PORT != RDCU_WSVC_DBG_DEBUGGER &&
          (RDCU_WSVC_DBG_PORT & RDCU_WSVC_DBG_DEBUGGER) == 0,
          "the two sinks are distinct bits");
}

/* Host test, no lock held. */
static void test_frozen_budget(void)
{
    RDCU_WSVC_POLL poll;
    WAIT_SCRIPT w;
    int i;

    RdcuWsvcPollBegin(&poll, 5, 17, 16);
    for (i = 0; i < 71; i++) {
        CHECK(!RdcuWsvcPollSpent(&poll, 5), "same sample before the cap");
    }
    CHECK(!RdcuWsvcPollSpent(&poll, 6), "a changed sample restarts the count");
    for (i = 1; i < 71; i++) {
        CHECK(!RdcuWsvcPollSpent(&poll, 6), "the new sample gets a full budget");
    }
    CHECK(RdcuWsvcPollSpent(&poll, 6), "72 looks exhaust a 17 ms budget");
    CHECK(RdcuWsvcPollSpent(&poll, 7), "an exhausted wait stays exhausted");
    RdcuWsvcPollBegin(&poll, 0, 0xFFFFFFFFUL, 1);
    CHECK_EQ(poll.Left, 0xFFFFFFFFUL, "large budgets saturate");

    scriptBegin(&w, 100, SCRIPT_NEVER, SCRIPT_NEVER, 0);
    w.FreezeAfter = 0;
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_TIMED_OUT, "a frozen clock times out");
    CHECK(w.Slices == 412 && w.Caps == 1, "92 slices plus verification and one cap trace");

    scriptBegin(&w, 100, SCRIPT_NEVER, SCRIPT_NEVER, 0);
    w.FreezeAfter = 3;
    w.Short = 15;
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_TIMED_OUT, "a clock that stops also times out");
    CHECK(w.Slices == 414 && w.Caps == 1, "an advancing sample restarts the count");

    scriptBegin(&w, 100, SCRIPT_NEVER, SCRIPT_NEVER, 0);
    w.Short = 15;
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 150, 16),
             RDCU_WSVC_WAIT_TIMED_OUT, "early slices keep the elapsed deadline");
    CHECK(w.Slices > 104 && w.Caps == 0, "an advancing clock never trips the cap");

    scriptBegin(&w, 0, 32, SCRIPT_NEVER, 0);
    w.Coarse = 1;
    CHECK_EQ(RdcuWsvcWaitRun(&scriptOps, &w, 100, 16),
             RDCU_WSVC_WAIT_SIGNALLED, "early returns on a coarse clock still see the signal");
    CHECK(w.Slices > 184 && w.Caps == 0, "early slices cannot exhaust a coarse clock's cap");
}

/* Model the kernel calls of the live Windows wait bodies. */
typedef unsigned long ULONG;
typedef long LONG, NTSTATUS;
typedef void VOID, *PVOID;
typedef int KEVENT, *PKEVENT;
typedef struct {
    ULONG LowPart;
    LONG HighPart;
} LARGE_INTEGER, *PLARGE_INTEGER;

typedef int KIRQL;
typedef struct {
    KEVENT Wake;
    RDCU_WSVC_U32 Signalled;
    ULONG Kind;
} HCD_EVENT, *PHCD_EVENT;

typedef struct {
    RDCU_EVENT EnumDetachDone;
    int Hc;
    PVOID Host;
    ULONG ThreadRunning, ThreadStop;
    ULONG RootHubStarted, EnumTeardownPending, EnumDetachRequested;
    ULONG Usb2FlapGuard, StopPreserve, ResumeKeepReady;
    ULONG ResumePortReady, ResumeKeepPending;
} WAIT_CORE, *PXHCI_CORE;

typedef struct {
    KEVENT GoneEvent, CancelEvent, PowerGate, ThreadExited;
    PVOID ThreadObject;
    ULONG StopWaits, Cancelled, PowerGateLeaves, RootHubDetachPending;
    WAIT_CORE *Core;
    int DeferLock;
} HCD_CONTROLLER, *PHCD_CONTROLLER;

typedef struct {
    HCD_EVENT *Event;
    PHCD_CONTROLLER Hc;
} HCD_WAIT_CTX;

static void KeAcquireSpinLock(int *lock, KIRQL *oldIrql)
{
    *oldIrql = 0;
    (*lock)++;
}

static void KeReleaseSpinLock(int *lock, KIRQL oldIrql)
{
    (void)oldIrql;
    (*lock)--;
}

static void KeClearEvent(PKEVENT event)
{
    *event = 0;
}

#define Executive 0
#define KernelMode 0
#define STATUS_SUCCESS 0L
#define STATUS_TIMEOUT 0x102L
#define FALSE 0
#define NTAPI
#define STATUS_PENDING 0x103L
#define STATUS_IO_TIMEOUT ((NTSTATUS)0xC00000B5UL)
#define STATUS_MORE_PROCESSING_REQUIRED ((NTSTATUS)0xC0000016UL)
#define NotificationEvent 0
#define IO_NO_INCREMENT 0
#define IoCopyCurrentIrpStackLocationToNext(irp) ((void)(irp))
#define UNREFERENCED_PARAMETER(value) ((void)(value))
#define XHCI_DBG_TEXT(line) CHECK((line) != NULL, "wait traces")

typedef int *PDEVICE_OBJECT;
typedef struct {
    struct {
        NTSTATUS Status;
        ULONG Information;
    } IoStatus;
} IRP, *PIRP;

static NTSTATUS (*StartCompletion)(PDEVICE_OBJECT, PIRP, PVOID);
static PIRP LowerStart;
static PVOID StartContext;
static NTSTATUS CallStatus;

#define HCD_SET_COMPLETION_ALWAYS(irp, fn, ctx) do { \
    LowerStart = (irp); StartCompletion = (fn); StartContext = (ctx); \
} while (0)

/* Host test, no lock held. */
static NTSTATUS IoCallDriver(PDEVICE_OBJECT lower, PIRP irp)
{
    CHECK(irp == LowerStart, "lower stack receives the original START");
    if (CallStatus != STATUS_PENDING) {
        StartCompletion(lower, LowerStart, StartContext);
        LowerStart = NULL;
    }
    return CallStatus;
}

/* Host test, no lock held. */
static void KeInitializeEvent(PKEVENT event, int kind, int state)
{
    (void)kind;
    *event = state;
}

/* Host test, no lock held. */
static LONG KeSetEvent(PKEVENT event, int increment, int wait)
{
    (void)increment;
    (void)wait;
    *event = 1;
    return 0;
}

static LONG WaitAnswer;
static ULONG WaitCalls, WaitDelays, WaitClock, RealUs, StallCalls;
static PKEVENT LastWait;
static ULONG FreezeWait, WaitCaps;
static ULONG SignalAtWait, WaitGuard;
static HCD_CONTROLLER *CancelOnWait, *CancelOnStall;
static WAIT_CORE *StopOnSignal;
static ULONG GateTimeouts;

static LONG KeWaitForSingleObject(PKEVENT event, int reason, int mode,
                                  int alertable, PLARGE_INTEGER due)
{
    (void)reason;
    (void)mode;
    (void)alertable;
    (void)due;
    LastWait = event;
    WaitCalls++;
    if (WaitCalls > WaitGuard) {
        printf("frozen kernel wait exceeded its poll cap\n");
        exit(1);
    }
    if (WaitCalls == SignalAtWait) {
        if (StopOnSignal != NULL) {
            StopOnSignal->ThreadStop = 1;
        }
        if (LowerStart != NULL) {
            CHECK(StartContext == event, "completion event survives the wait");
            StartCompletion(NULL, LowerStart, StartContext);
            LowerStart = NULL;
        }
        if (event != StartContext) {
            *event = 0;
        }
        return STATUS_SUCCESS;
    }
    if (event == StartContext && *event) {
        return STATUS_SUCCESS;
    }
    if (CancelOnWait != NULL) {
        CancelOnWait->Cancelled = 1;
    }
    /* Let a baseline with no retry delay reach its existing deadline. */
    if (!FreezeWait && WaitCalls > 1) {
        WaitClock += 20;
    }
    return WaitAnswer;
}

static LONG KeDelayExecutionThread(int mode, int alertable, PLARGE_INTEGER due)
{
    (void)mode;
    (void)alertable;
    CHECK(due->HighPart == -1 && due->LowPart == 0UL - 10000UL,
          "retry yields for one relative millisecond");
    WaitDelays++;
    if (!FreezeWait) {
        WaitClock++;
    }
    return STATUS_SUCCESS;
}

void RdcuSvcStall(RDCU_U32 us)
{
    RealUs += us;
    StallCalls++;
    if (CancelOnStall != NULL && StallCalls == 321) {
        CancelOnStall->Cancelled = 1;
    }
}

RDCU_U32 RdcuSvcClockMs(void)
{
    return WaitClock;
}

static ULONG hcdWaitEnds(PHCD_CONTROLLER hc)
{
    return hc->Cancelled;
}

/* Host test trace, no lock held. */
RDCU_BOOL RdcuSvcLogLine(const char *line)
{
    CHECK(line != NULL, "cap reports a trace");
    WaitCaps++;
    return RDCU_TRUE;
}

/* Host test trace, no lock held. */
static void XhciLogNote(int *hc, const char *line, ULONG value)
{
    (void)hc;
    (void)value;
    if (strcmp(line, "gate.power.timeout") == 0) {
        GateTimeouts++;
    } else {
        (void)RdcuSvcLogLine(line);
    }
}

typedef int XHCI_LOCK_WORD;
typedef struct {
    ULONG Start;
    ULONG Limit;
} XHCI_DEADLINE;

#define XHCI_TIMER_LIMIT_MS 0x7FFFFFFFUL
#define HCD_LEAVE_DETACH 1UL
#define XHCI_MAX_ROOT_PORTS 32UL

static ULONG DeviceDrops, PdoReleases;

static void XhciControllerLockAcquire(int *lock, XHCI_LOCK_WORD *oldIrql)
{
    KeAcquireSpinLock(lock, oldIrql);
}

static void XhciControllerLockRelease(int *lock, XHCI_LOCK_WORD oldIrql)
{
    KeReleaseSpinLock(lock, oldIrql);
}

static void HcdThreadWake(PHCD_CONTROLLER hc)
{
    (void)hc;
}

static void ObDereferenceObject(PVOID object)
{
    (void)object;
}

static void XhciWaitArm(XHCI_DEADLINE *due, ULONG ms, ULONG step)
{
    (void)step;
    due->Start = WaitClock;
    due->Limit = ms;
}

static ULONG XhciDeadlineDue(XHCI_DEADLINE *due)
{
    return WaitClock - due->Start >= due->Limit;
}

static ULONG XhciWaitPollsSpent(XHCI_DEADLINE *due, const char *trace)
{
    (void)due;
    (void)trace;
    return 0;
}

void RdcuSvcEventSet(RDCU_HOST *host, RDCU_EVENT *ev)
{
    PHCD_CONTROLLER hc = (PHCD_CONTROLLER)host;

    CHECK(hc->Core->Hc == 1 && DeviceDrops == 1,
          "acknowledgement follows the device drop under the controller lock");
    ev->Storage[0] = 1;
}

void RdcuSvcEventReset(RDCU_HOST *host, RDCU_EVENT *ev)
{
    (void)host;
    ev->Storage[0] = 0;
}

RDCU_U32 RdcuSvcEventWait(RDCU_HOST *host, RDCU_EVENT *ev, RDCU_U32 ms)
{
    PHCD_CONTROLLER hc = (PHCD_CONTROLLER)host;

    WaitClock += ms;
    if (hc->Cancelled) {
        return RDCU_WAIT_CANCELLED;
    }
    return ev->Storage[0] ? RDCU_WAIT_SIGNALLED : RDCU_WAIT_TIMED_OUT;
}

void RdcuSvcWakeWork(RDCU_HOST *host)
{
    (void)host;
}

RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *p, RDCU_U32 value)
{
    RDCU_U32 old = *p;
    *p = value;
    return old;
}

static void HcdSuspDelay(RDCU_HOST *host, ULONG ms)
{
    (void)host;
    WaitClock += ms;
}

static void HcdEnumLeaveRaise(PXHCI_CORE hc, ULONG why)
{
    (void)hc;
    (void)why;
}

static void HcdEnumLeaveClear(PXHCI_CORE hc, ULONG why)
{
    (void)hc;
    (void)why;
}

static void hcdU2FlapClear(PXHCI_CORE hc, ULONG port)
{
    (void)hc;
    (void)port;
}

static void HcdDevicePdoDormantAll(PVOID host)
{
    (void)host;
}

static void hcdDropAll(PXHCI_CORE hc)
{
    CHECK(!hc->ThreadRunning && hc->EnumTeardownPending,
          "devices drop after the join, before the acknowledgement");
    DeviceDrops++;
}

static void HcdDevicePdoReleaseAll(PHCD_CONTROLLER hc)
{
    CHECK(!hc->Core->EnumTeardownPending && DeviceDrops == 1,
          "child PDO release follows acknowledged teardown");
    PdoReleases++;
}

#include "test_wsvc_wait.inc"

static void reset_live_wait(LONG answer)
{
    WaitAnswer = answer;
    WaitCalls = WaitDelays = WaitClock = 0;
    FreezeWait = WaitCaps = SignalAtWait = 0;
    WaitGuard = 590;
    RealUs = StallCalls = GateTimeouts = 0;
    LowerStart = NULL;
    StartContext = NULL;
    LastWait = NULL;
    CancelOnWait = CancelOnStall = NULL;
    StopOnSignal = NULL;
}

static void test_live_wait(void)
{
    HCD_EVENT event = {0};
    WAIT_CORE core = {0};
    HCD_WAIT_CTX ctx;
    HCD_CONTROLLER hc = {0};
    RDCU_HOST *host = (RDCU_HOST *)(PVOID)&hc;

    ctx.Hc = &hc;
    hc.Core = &core;
    ctx.Event = &event;
    ctx.Event->Kind = RDCU_EVENT_NOTIFICATION;
    ctx.Event->Signalled = 1;
    hc.Cancelled = 1;
    CHECK_EQ(hcdWaitDecide(&ctx), RDCU_WSVC_WAIT_CANCELLED,
             "cancellation wins over the detach notification");
    CHECK(ctx.Event->Signalled && hc.DeferLock == 0,
          "cancel preserves the signal and releases the lock");
    hc.Cancelled = 0;
    CHECK_EQ(hcdWaitDecide(&ctx), RDCU_WSVC_WAIT_SIGNALLED,
             "the detach notification is visible without cancellation");

    reset_live_wait(-1);
    hcdWaitSlice(&ctx, 10);
    CHECK(WaitCalls == 1 && WaitDelays == 1 && LastWait == &event.Wake,
          "an unsatisfied event slice yields before returning");

    reset_live_wait(STATUS_SUCCESS);
    hcdWaitSlice(&ctx, 10);
    CHECK(WaitCalls == 1 && WaitDelays == 0, "a successful event slice does not yield");

    reset_live_wait(STATUS_TIMEOUT);
    hcdWaitSlice(&ctx, 10);
    CHECK(WaitCalls == 1 && WaitDelays == 0, "a timed-out event slice does not yield");

    reset_live_wait(STATUS_TIMEOUT);
    CHECK_EQ(RdcuSvcSleep(host, 1), RDCU_WAIT_ELAPSED, "ordinary timeouts reach the sleep deadline");
    CHECK(WaitCalls != 0 && WaitDelays == 0, "ordinary sleep timeouts do not yield");

    reset_live_wait(-1);
    CHECK_EQ(RdcuSvcSleep(host, 1), RDCU_WAIT_ELAPSED, "sleep reaches its deadline");
    CHECK(WaitDelays != 0 && WaitDelays == WaitCalls && LastWait == &hc.CancelEvent,
          "sleep yields after each unsatisfied wait on the cancel event");

    reset_live_wait(STATUS_SUCCESS);
    hc.StopWaits = 1;
    CancelOnWait = &hc;
    CHECK_EQ(RdcuSvcSleep(host, 1), RDCU_WAIT_CANCELLED, "a wake still ends sleep on cancellation");
    CHECK(WaitCalls == 1 && WaitDelays == 0 && LastWait == &hc.GoneEvent,
          "a successful cancellation wake on the gone event does not yield");
    CHECK_EQ(RdcuSvcSleep(host, 1), RDCU_WAIT_CANCELLED, "pre-existing cancellation ends sleep");
    CHECK_EQ(WaitCalls, 1, "pre-existing cancellation skips the wait");

    reset_live_wait(-1);
    hcdTmrWaitCase(&event.Wake);
    CHECK(WaitCalls == 1 && WaitDelays == 1, "an unsatisfied timer wake yields before rechecking");
}

/* Host test, no lock held. */
static void test_live_frozen_wait(void)
{
    WAIT_CORE core = {0};
    HCD_CONTROLLER hc = {0};
    RDCU_HOST *host = (RDCU_HOST *)(PVOID)&hc;

    hc.Core = &core;

    reset_live_wait(-1);
    FreezeWait = 1;
    CHECK_EQ(RdcuSvcSleep(host, 25), RDCU_WAIT_ELAPSED, "frozen sleep ends");
    CHECK(WaitCalls == 388 && WaitDelays == 388 && WaitCaps == 1,
          "sleep verifies the frozen sample and traces once");
    CHECK(WaitClock == 0 && RealUs >= 25000,
          "early kernels returning immediately still sleep for the minimum");

    reset_live_wait(-1);
    FreezeWait = 1;
    CancelOnStall = &hc;
    CHECK_EQ(RdcuSvcSleep(host, 25), RDCU_WAIT_CANCELLED,
             "cancellation during the fallback ends the sleep");
    CHECK(StallCalls == 321 && WaitCaps == 1, "fallback checks cancellation");

    reset_live_wait(STATUS_TIMEOUT);
    FreezeWait = 1;
    CHECK(!HcdPowerGateWorkerEnter(&hc), "the worker times out on an unsignalled gate");
    CHECK(WaitCalls == 585 && WaitCaps == 1 && GateTimeouts == 1 &&
          hc.PowerGateLeaves == 0 && !hc.PowerGate,
          "timeout verifies the sample and leaves the gate unowned");

    reset_live_wait(STATUS_TIMEOUT);
    FreezeWait = 1;
    SignalAtWait = 585;
    CHECK(HcdPowerGateWorkerEnter(&hc), "the final successful wait owns the gate");
    CHECK(WaitCalls == 585 && WaitCaps == 0 && hc.PowerGateLeaves == 0,
          "a late signal wins over the cap");

    reset_live_wait(STATUS_TIMEOUT);
    SignalAtWait = 255;
    CHECK(HcdPowerGateWorkerEnter(&hc) && WaitClock > 5000 && WaitCaps == 0,
          "on an advancing clock the gate may arrive after five seconds");

    reset_live_wait(STATUS_TIMEOUT);
    SignalAtWait = 1;
    StopOnSignal = &core;
    CHECK(!HcdPowerGateWorkerEnter(&hc), "the worker observes stop immediately after acquisition");
    CHECK(hc.PowerGateLeaves == 1 && hc.PowerGate == 1,
          "stop after acquisition releases the gate once");
}

/* Host test, no lock held. */
static void test_detach_after_join(void)
{
    WAIT_CORE core = {0};
    HCD_CONTROLLER hc = {0};

    hc.Core = &core;
    core.Host = &hc;
    core.ThreadRunning = core.RootHubStarted = core.EnumTeardownPending = 1;
    reset_live_wait(STATUS_SUCCESS);
    hcdThreadStop(&hc);
    CHECK(!core.ThreadRunning && core.EnumTeardownPending && !core.EnumDetachDone.Storage[0],
          "a stopped and joined worker has not acknowledged teardown");
    hc.Cancelled = 1;
    CHECK(!hcdRhDetachChildren(&hc) && hc.RootHubDetachPending &&
          PdoReleases == 0 && DeviceDrops == 0 && core.EnumDetachRequested,
          "root hub retains its PDOs while the stop is paused before drop");

    HcdEnumDrop(&core);
    CHECK(core.EnumDetachDone.Storage[0] && !core.EnumTeardownPending &&
          !core.EnumDetachRequested && PdoReleases == 0,
          "the core drop acknowledges teardown");
    CHECK(hcdRhDetachChildren(&hc) && !hc.RootHubDetachPending && PdoReleases == 1,
          "the root hub releases its PDOs after the acknowledgement");
}

/* Host test, no lock held. */
static void test_forwarded_start(void)
{
    IRP irp = {{STATUS_SUCCESS, 1}};
    int lower;

    reset_live_wait(STATUS_SUCCESS);
    CallStatus = STATUS_SUCCESS;
    CHECK_EQ(HcdForwardStart(&lower, &irp), STATUS_SUCCESS, "inline START succeeds");
    CHECK(WaitCalls == 0 && LowerStart == NULL, "inline completion skips the wait");

    reset_live_wait(STATUS_TIMEOUT);
    CallStatus = STATUS_PENDING;
    SignalAtWait = 2;
    CHECK_EQ(HcdForwardStart(&lower, &irp), STATUS_SUCCESS, "pending START succeeds");
    CHECK(WaitCalls == 2 && LowerStart == NULL, "on-time lower completion wins");

    reset_live_wait(STATUS_TIMEOUT);
    CallStatus = STATUS_PENDING;
    WaitGuard = 3010;
    SignalAtWait = 3005;
    CHECK_EQ(HcdForwardStart(&lower, &irp), STATUS_SUCCESS,
             "START succeeds beyond sixty seconds on an advancing clock");
    CHECK(WaitClock > 60000 && WaitCaps == 0 && LowerStart == NULL,
          "late START returns the completed IRP");

    reset_live_wait(STATUS_TIMEOUT);
    CallStatus = STATUS_PENDING;
    FreezeWait = 1;
    WaitGuard = 2790;
    SignalAtWait = 2786;
    CHECK_EQ(HcdForwardStart(&lower, &irp), STATUS_IO_TIMEOUT,
             "a lower success after the cap does not start the host");
    CHECK(WaitCalls == 2786 && WaitCaps == 1 && LowerStart == NULL &&
          irp.IoStatus.Information == 0, "timeout retains ownership until completion");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_sleep();
    test_live_wait();
    test_live_frozen_wait();
    test_detach_after_join();
    test_forwarded_start();
    test_settings();
    test_lang();
    test_string();
    test_status();
    test_fill();
    test_split();
    test_split_stuck();
    test_split_offset();
    test_split_ends();
    test_split_progress();
    test_split_zero();
    test_life();
    test_cancel_one();
    test_bounce();
    test_iso();
    test_pdo();
    test_gate();
    test_wait_decide();
    test_wait_run();
    test_frozen_budget();
    test_pages();
    test_room();
    test_urb_usbd();
    test_call_gate();
    test_iso_span();
    test_dbg_sinks();
    printf("test_wsvc: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
