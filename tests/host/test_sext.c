/*
 * test_sext.c - the streams extension's pure half, src/wdm/rdcu_sext.c
 * (IOCTL_RDCU_STREAMS_EXT; design record 0011, sections 5.2, 7 and 9,
 * items 1, 2 and 6), held: the sizes against the structure of this
 * target, the header's checks, the version rule, each operation's answer
 * from every combination of what the driver half can see, the Flags word's
 * halves, what a DECLARE keeps, the IRP status of every answer, the
 * note's packing and which declarations a select drops. Every value
 * is a table of the test's own, from section 5.2's table and
 * rdcu_streams.h's text.
 *
 * Built and run on x86 and amd64 by tests/run-host-tests.ps1, against
 * rdc-usb-core's rdcutypes.h (coreinc). A test of this repository's own.
 * C89.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>
#include <stddef.h>

#include "rdcu_sext.h"
#include "test_harness.h"

#if defined(_WIN64)
#define TARGET              "amd64"
#define PTR                 8UL
#else
#define TARGET              "x86"
#define PTR                 4UL
#endif

/* The structure of this target, as rdcu_streams.h declares it: version 1's
 * size and Status's end are rdcu_sext.h's numbers. */
typedef char sizeHeld[(sizeof(RDCU_STREAMS_EXT) ==
                       (PTR == 8UL ? RDCU_SEXT_V1_BYTES_64
                                   : RDCU_SEXT_V1_BYTES_32)) ? 1 : -1];

static void test_sizes(void)
{
    CHECK_EQ(RdcuSextV1Bytes(4), 0x24UL, "version 1 on x86");
    CHECK_EQ(RdcuSextV1Bytes(8), 0x28UL, "version 1 on amd64");
    CHECK_EQ(RdcuSextV1Bytes(2), 0UL, "an unknown width");
    CHECK_EQ(RdcuSextV1Bytes(0), 0UL, "width 0");
    CHECK_EQ(RdcuSextStatusEnd(4), 0x1CUL, "Status ends at 0x1C on x86");
    CHECK_EQ(RdcuSextStatusEnd(8), 0x20UL, "Status ends at 0x20 on amd64");
    CHECK_EQ(RdcuSextStatusEnd(16), 0UL, "an unknown width");
    CHECK_EQ(RdcuSextV1Bytes(PTR), (ULONG)sizeof(RDCU_STREAMS_EXT),
             "this target's structure");
    CHECK_EQ(RdcuSextStatusEnd(PTR),
             (ULONG)(offsetof(RDCU_STREAMS_EXT, Status) + sizeof(ULONG)),
             "this target's Status");
    CHECK((ULONG)offsetof(RDCU_STREAMS_EXT, Flags) + 4UL <=
              RdcuSextStatusEnd(PTR),
          "Flags lies before Status's end");
}

static void test_check(void)
{
    ULONG v1 = RdcuSextV1Bytes(PTR);
    ULONG op;

    for (op = RDCU_STREAMS_OP_QUERY; op <= RDCU_STREAMS_OP_READ; op++) {
        CHECK_EQ(RdcuSextCheck(v1, v1, RDCU_STREAMS_EXT_SIGNATURE, 1, op),
                 RDCU_STREAMS_SUCCESS, "each operation at version 1");
        CHECK_EQ(RdcuSextCheck(v1 + 4, v1, RDCU_STREAMS_EXT_SIGNATURE, 2, op),
                 RDCU_STREAMS_SUCCESS, "a later client, a longer structure");
    }
    CHECK_EQ(RdcuSextCheck(v1 - 1, v1, RDCU_STREAMS_EXT_SIGNATURE, 1, 1),
             RDCU_STREAMS_INVALID_REQUEST, "a Size short of version 1");
    CHECK_EQ(RdcuSextCheck(0, v1, RDCU_STREAMS_EXT_SIGNATURE, 1, 1),
             RDCU_STREAMS_INVALID_REQUEST, "Size 0");
    CHECK_EQ(RdcuSextCheck(v1, v1, RDCU_STREAMS_SIGNATURE, 1, 1),
             RDCU_STREAMS_INVALID_REQUEST, "the private pair's signature");
    CHECK_EQ(RdcuSextCheck(v1, v1, 0, 1, 1),
             RDCU_STREAMS_INVALID_REQUEST, "no signature");
    CHECK_EQ(RdcuSextCheck(v1, v1, RDCU_STREAMS_EXT_SIGNATURE, 0, 1),
             RDCU_STREAMS_INVALID_REQUEST, "version 0");
    CHECK_EQ(RdcuSextCheck(v1, v1, RDCU_STREAMS_EXT_SIGNATURE, 1, 0),
             RDCU_STREAMS_INVALID_REQUEST, "operation 0");
    CHECK_EQ(RdcuSextCheck(v1, v1, RDCU_STREAMS_EXT_SIGNATURE, 1, 4),
             RDCU_STREAMS_INVALID_REQUEST, "operation 4");
    CHECK_EQ(RdcuSextCheck(v1, v1, RDCU_STREAMS_EXT_SIGNATURE, 1, 0xFFFFFFFFUL),
             RDCU_STREAMS_INVALID_REQUEST, "an operation's high bits");
    CHECK_EQ(RdcuSextCheck(v1, 0, RDCU_STREAMS_EXT_SIGNATURE, 1, 1),
             RDCU_STREAMS_INVALID_REQUEST, "a build of no known width");
}

static void test_version(void)
{
    CHECK_EQ(RdcuSextVersion(1), 1UL, "version 1");
    CHECK_EQ(RdcuSextVersion(2), 1UL, "a later client answered in 1");
    CHECK_EQ(RdcuSextVersion(0xFFFFFFFFUL), 1UL, "the highest");
    CHECK_EQ(RdcuSextVersion(0), 0UL, "the lower of the two");
}

/* One row of what the driver half can see, with the answer section 5.2
 * gives for it. */
typedef struct {
    ULONG Op;
    RDCU_SEXT_SEEN Seen;    /* Endpoint, StreamsOpen, StreamsCount,
                             * Contract, DeviceCount, HcFlagged, Gone */
    ULONG Status;
    ULONG BusFlags;
    ULONG Streams;
    ULONG Record;
    const char *What;
} SEXT_ROW;

#define HF RDCU_STREAMS_F_HC_FLAGGED
#define AC RDCU_STREAMS_F_ACK_CONTRACT

static const SEXT_ROW rows[] = {
    /* QUERY: any time; the pipe is not read. */
    { 1, { 0, 0, 0, 0, 31, 0, 0 }, RDCU_STREAMS_SUCCESS, 0, 31, 0, "QUERY, a streaming device" },
    { 1, { 0, 0, 0, 0, 16, 1, 0 }, RDCU_STREAMS_SUCCESS, HF, 16, 0, "QUERY, a flagged controller" },
    { 1, { 0, 0, 0, 0, 0, 1, 0 }, RDCU_STREAMS_SUCCESS, HF, 0, 0, "QUERY below SuperSpeed" },
    { 1, { 1, 1, 8, 1, 31, 0, 0 }, RDCU_STREAMS_SUCCESS, 0, 31, 0, "QUERY ignores the pipe" },
    { 1, { 0, 0, 0, 0, 31, 1, 1 }, RDCU_STREAMS_FAILED, 0, 0, 0, "QUERY, the device gone" },
    /* DECLARE: the endpoint's own handle, no streams open. */
    { 2, { 1, 0, 0, 0, 31, 0, 0 }, RDCU_STREAMS_SUCCESS, 0, 0, 1, "DECLARE recorded" },
    { 2, { 1, 0, 0, 0, 31, 1, 0 }, RDCU_STREAMS_SUCCESS, HF, 0, 1, "DECLARE on a flagged controller" },
    { 2, { 1, 1, 4, 0, 31, 1, 0 }, RDCU_STREAMS_ALREADY_OPEN, HF, 0, 0, "DECLARE with streams open" },
    { 2, { 1, 1, 4, 1, 31, 0, 0 }, RDCU_STREAMS_ALREADY_OPEN, 0, 0, 0, "DECLARE on a contract endpoint" },
    { 2, { 0, 0, 0, 0, 31, 1, 0 }, RDCU_STREAMS_INVALID_PIPE, HF, 0, 0, "DECLARE on a stream's or no handle" },
    { 2, { 1, 0, 0, 0, 31, 1, 1 }, RDCU_STREAMS_FAILED, 0, 0, 0, "DECLARE, the device gone" },
    /* READ: the endpoint's own handle, streams open. */
    { 3, { 1, 1, 4, 1, 31, 1, 0 }, RDCU_STREAMS_SUCCESS, AC, 4, 0, "READ, acknowledged" },
    { 3, { 1, 1, 4, 0, 31, 1, 0 }, RDCU_STREAMS_SUCCESS, 0, 4, 0, "READ, not acknowledged: no HC_FLAGGED" },
    { 3, { 1, 1, 31, 1, 31, 0, 0 }, RDCU_STREAMS_SUCCESS, AC, 31, 0, "READ, 31 open" },
    { 3, { 1, 0, 0, 0, 31, 1, 0 }, RDCU_STREAMS_NOT_OPEN, 0, 0, 0, "READ with none open" },
    { 3, { 0, 0, 0, 0, 31, 1, 0 }, RDCU_STREAMS_INVALID_PIPE, 0, 0, 0, "READ on a stream's or no handle" },
    { 3, { 1, 1, 4, 1, 31, 1, 1 }, RDCU_STREAMS_FAILED, 0, 0, 0, "READ, the device gone" },
    /* An operation the check refuses. */
    { 0, { 1, 0, 0, 0, 31, 1, 0 }, RDCU_STREAMS_INVALID_REQUEST, 0, 0, 0, "operation 0" },
    { 4, { 1, 0, 0, 0, 31, 1, 0 }, RDCU_STREAMS_INVALID_REQUEST, 0, 0, 0, "operation 4" },
};

static void test_answer(void)
{
    RDCU_SEXT_ANSWER a;
    ULONG i;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        a.Status = 0xDEADUL;
        a.BusFlags = 0xDEADUL;
        a.Streams = 0xDEADUL;
        a.Record = 0xDEADUL;
        RdcuSextAnswer(rows[i].Op, &rows[i].Seen, &a);
        CHECK_EQ(a.Status, rows[i].Status, rows[i].What);
        CHECK_EQ(a.BusFlags, rows[i].BusFlags, rows[i].What);
        CHECK_EQ(a.Streams, rows[i].Streams, rows[i].What);
        CHECK_EQ(a.Record, rows[i].Record, rows[i].What);
        CHECK((a.BusFlags & RDCU_STREAMS_F_CLIENT_MASK) == 0,
              "the bus writes only its half");
        CHECK(!(a.BusFlags & AC) || (rows[i].Seen.Contract && rows[i].Op == 3),
              "ACK_CONTRACT only from an acknowledged open, on READ");
    }
    RdcuSextAnswer(1, NULL, &a);
    CHECK_EQ(a.Status, RDCU_STREAMS_INVALID_REQUEST, "nothing seen");
    CHECK_EQ(a.Record, 0UL, "nothing seen, nothing recorded");
}

static void test_flags(void)
{
    CHECK_EQ(RdcuSextFlagsOut(RDCU_STREAMS_F_CLIENT_RECOVERS, 0),
             RDCU_STREAMS_F_CLIENT_RECOVERS, "the client's half kept");
    CHECK_EQ(RdcuSextFlagsOut(RDCU_STREAMS_F_CLIENT_RECOVERS | AC | HF, 0),
             RDCU_STREAMS_F_CLIENT_RECOVERS,
             "a bus bit the client set is cleared");
    CHECK_EQ(RdcuSextFlagsOut(0x8001UL, HF),
             0x8001UL | HF, "an unknown client bit kept, the bus's set");
    CHECK_EQ(RdcuSextFlagsOut(0, 0xFFFFFFFFUL), RDCU_STREAMS_F_ACK_MASK,
             "the bus's word cannot reach the client's half");
    CHECK_EQ(RdcuSextKeep(RDCU_STREAMS_F_CLIENT_RECOVERS | AC),
             RDCU_STREAMS_F_CLIENT_RECOVERS, "the declaration kept, no bus bit");
    CHECK_EQ(RdcuSextKeep(0x8001UL), 0x8001UL, "an unknown client bit kept");
    CHECK_EQ(RdcuSextKeep(0), 0UL, "no declaration");
}

static void test_irp(void)
{
    ULONG s;

    CHECK_EQ(RdcuSextIrp(RDCU_STREAMS_SUCCESS, 0), RDCU_SEXT_IRP_SUCCESS, "success");
    CHECK_EQ(RdcuSextIrp(RDCU_STREAMS_SUCCESS, 1), RDCU_SEXT_IRP_SUCCESS,
             "a success answered before the device left");
    CHECK_EQ(RdcuSextIrp(RDCU_STREAMS_ALREADY_OPEN, 0), RDCU_SEXT_IRP_BUSY,
             "ALREADY_OPEN is STATUS_DEVICE_BUSY");
    CHECK_EQ(RdcuSextIrp(RDCU_STREAMS_FAILED, 1), RDCU_SEXT_IRP_GONE,
             "the device gone");
    CHECK_EQ(RdcuSextIrp(RDCU_STREAMS_ALREADY_OPEN, 1), RDCU_SEXT_IRP_GONE,
             "gone wins over a refusal");
    for (s = RDCU_STREAMS_NO_CONTROLLER; s <= RDCU_STREAMS_FAILED; s++) {
        if (s != RDCU_STREAMS_ALREADY_OPEN) {
            CHECK_EQ(RdcuSextIrp(s, 0), RDCU_SEXT_IRP_INVALID,
                     "every other refusal is STATUS_INVALID_PARAMETER");
        }
    }
}

static void test_note(void)
{
    CHECK_EQ(RdcuSextNote(2, RDCU_STREAMS_SUCCESS, 0x81, HF), 0x02008102UL,
             "DECLARE served on 0x81, flagged");
    CHECK_EQ(RdcuSextNote(3, RDCU_STREAMS_SUCCESS, 0x02, AC), 0x03000201UL,
             "READ acknowledged on 0x02");
    CHECK_EQ(RdcuSextNote(3, RDCU_STREAMS_NOT_OPEN, 0x82, 0), 0x03068200UL,
             "READ with none open");
    CHECK_EQ(RdcuSextNote(0x1FF, 0x100, 0x1234, 0xFFFFFFFFUL), 0xFFFFFFFFUL,
             "each field saturated, never wrapped");
}

static void test_drop(void)
{
    ULONG m;

    CHECK_EQ(RdcuSextDropMode(1, 1), RDCU_SEXT_DROP_ALL,
             "a SELECT_CONFIGURATION served replaces every pipe");
    CHECK_EQ(RdcuSextDropMode(0, 1), RDCU_SEXT_DROP_IFACE,
             "a SELECT_INTERFACE served replaces its interface's");
    CHECK_EQ(RdcuSextDropMode(1, 0), RDCU_SEXT_DROP_RETIRED,
             "a SELECT_CONFIGURATION refused");
    CHECK_EQ(RdcuSextDropMode(0, 0), RDCU_SEXT_DROP_RETIRED,
             "a SELECT_INTERFACE refused");
    /* Served configuration: nothing stays, open or not. */
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_ALL, 0, 0, 1, 1), 0UL,
             "served configuration, an open entry dropped");
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_ALL, 2, 0, 1, 1), 0UL,
             "served configuration, another interface dropped too");
    /* Served interface: its own go, the others stay while open. */
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_IFACE, 1, 1, 1, 1), 0UL,
             "served interface, its own entry dropped");
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_IFACE, 0, 1, 1, 1), 1UL,
             "served interface, another interface's entry kept");
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_IFACE, 0, 1, 1, 0), 0UL,
             "served interface, another's entry whose pipe is gone");
    /* Refused: kept exactly while the pipe is still the open one. */
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_RETIRED, 1, 0, 1, 1), 1UL,
             "refused select, the pipe still open: kept");
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_RETIRED, 1, 1, 1, 1), 1UL,
             "refused select of the entry's own interface, still open");
    CHECK_EQ(RdcuSextEntryKept(RDCU_SEXT_DROP_RETIRED, 1, 0, 1, 0), 0UL,
             "refused select that closed the pipe: dropped");
    for (m = RDCU_SEXT_DROP_ALL; m <= RDCU_SEXT_DROP_RETIRED; m++) {
        CHECK_EQ(RdcuSextEntryKept(m, 3, 5, 0, 1), 0UL,
                 "an entry of another device record never kept");
    }
    CHECK_EQ(RdcuSextEntryKept(7, 3, 5, 1, 1), 0UL, "an unknown mode keeps nothing");
}

/* Host-only, no lock. Feed the private request stale client output words. */
static VOID test_request_write(VOID)
{
    static const struct {
        ULONG Answer;
        ULONG Gone;
        ULONG NtStatus;
    } results[] = {
        { RDCU_STREAMS_NO_CONTROLLER, 0, 0xC00000BBUL },
        { RDCU_STREAMS_NO_ENDPOINT,   0, 0xC00000BBUL },
        { RDCU_STREAMS_ALREADY_OPEN,   1, 0x80000011UL },
        { RDCU_STREAMS_NO_RESOURCES,   0, 0xC000009AUL },
        { RDCU_STREAMS_FAILED,         0, 0xC0000001UL },
        { RDCU_STREAMS_FAILED,         1, 0xC000000EUL },
        { RDCU_STREAMS_INVALID_PIPE,   0, 0xC000000DUL },
        { RDCU_STREAMS_NOT_OPEN,       0, 0xC000000DUL }
    };
    static const ULONG grants[] = {2, RDCU_STREAMS_MAX};
    RDCU_STREAMS_REQUEST rq = {0};
    PVOID handles[RDCU_STREAMS_MAX + 1];
    ULONG i;
    ULONG grant;
    ULONG n;
    ULONG flags;

    flags = RDCU_STREAMS_F_CLIENT_RECOVERS | RDCU_STREAMS_F_ACK_CONTRACT;
    for (n = 0; n < sizeof(grants) / sizeof(grants[0]); n++) {
        grant = grants[n];
        for (i = 0; i <= RDCU_STREAMS_MAX; i++) {
            handles[i] = &handles[i];
            rq.StreamPipeHandle[i] = &rq;
        }
        rq.StreamsRequested = RDCU_STREAMS_MAX;
        CHECK_EQ(RdcuSextRequestWrite(&rq, RDCU_STREAMS_SUCCESS, 0,
                                     flags, grant, handles), 0UL, "open NT status");
        CHECK_EQ(rq.Status, RDCU_STREAMS_SUCCESS, "open result");
        CHECK_EQ(rq.StreamsRequested, RDCU_STREAMS_MAX, "request count retained");
        CHECK_EQ(rq.StreamsGranted, grant, "granted count");
        CHECK_EQ(rq.Flags, flags, "negotiated flags");
        CHECK(rq.StreamPipeHandle[0] == NULL, "stream zero cleared");
        for (i = 1; i <= RDCU_STREAMS_MAX; i++) {
            CHECK(rq.StreamPipeHandle[i] == (i <= grant ? handles[i] : NULL),
                  "only granted handle slots are populated");
        }
    }
    for (i = 0; i < sizeof(results) / sizeof(results[0]); i++) {
        CHECK_EQ(RdcuSextRequestWrite(&rq, results[i].Answer, results[i].Gone,
                                     0, 0, NULL), results[i].NtStatus, "refusal NT status");
        CHECK_EQ(rq.Status, results[i].Answer, "refusal result");
    }
    CHECK_EQ(RdcuSextRequestWrite(&rq, RDCU_STREAMS_SUCCESS, 0, 0, 0, NULL),
             0UL, "close NT status");
    CHECK_EQ(rq.Status, RDCU_STREAMS_SUCCESS, "close result");
    CHECK_EQ(rq.StreamsGranted, RDCU_STREAMS_MAX, "close leaves grant alone");
    CHECK_EQ(rq.Flags, flags, "close leaves flags alone");
    CHECK(rq.StreamPipeHandle[RDCU_STREAMS_MAX] == handles[RDCU_STREAMS_MAX],
          "close leaves handles alone");
}

int main(void)
{
    RdcuHostNoDialogs();
    test_request_write();
    {
    test_sizes();
    test_check();
    test_version();
    test_answer();
    test_flags();
    test_irp();
    test_note();
    test_drop();
    printf("test_sext (%s): %d checks, %d failures\n", TARGET, checks, failures);
    return failures != 0;
    }
}
