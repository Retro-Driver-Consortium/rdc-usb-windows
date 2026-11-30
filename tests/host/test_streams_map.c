/*
 * test_streams_map.c - the streams header's two risks of design record
 * 0011, section 5.6, held: (1) every row of the mapping between this
 * repository's src/include/rdcu_streams.h and rdc-usb-core's
 * src/include/rdcustream.h, each flag and each status, checked in both
 * directions, with the bits no row names dropped and the rows complete on
 * both sides; (2) every value a client sees frozen as it arrived or as
 * question 118 decided it: the request codes (0xF98, 0xF99 and the
 * extension's 0xF9D, beside rdcu_xfer.h's 0xF9A to 0xF9C), the signatures
 * and versions, the operations, the status values, the flag bits, and the
 * layouts of RDCU_STREAMS_EXT and RDCU_STREAMS_REQUEST on x86 and amd64.
 *
 * The layouts are compile-time assertions, so the build of this file on
 * each target is itself the check: tests/run-host-tests.ps1 builds and runs
 * it with MSVC 6.0 (x86) and with WDK 7.1's amd64 compiler. The numbers
 * written below are the recorded list; a change of the header that moves
 * one fails here, never silently.
 *
 * A test of this repository's own. C89; no kit header: the few DDK names
 * the headers need are defined here as the kits define them (devioctl.h's
 * CTL_CODE; ULONG 32 bits and PVOID a pointer on both targets).
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <stdio.h>

typedef unsigned long ULONG;
typedef void *PVOID;
#define METHOD_NEITHER  3
#define FILE_ANY_ACCESS 0
#define CTL_CODE(DeviceType, Function, Method, Access) \
    (((DeviceType) << 16) | ((Access) << 14) | ((Function) << 2) | (Method))

#include "rdcustream.h"
#include "../include/rdcu_streams.h"
#include "../include/rdcu_xfer.h"
#include "test_harness.h"

#define FROZEN(name, cond) typedef char frozen_##name[(cond) ? 1 : -1]

#if defined(_WIN64)
#define LAYOUT(x86, amd64)  (amd64)
#define TARGET              "amd64"
#else
#define LAYOUT(x86, amd64)  (x86)
#define TARGET              "x86"
#endif

#define OFF(type, field)    ((ULONG)(RDCU_UPTR)&(((type *)0)->field))

/* ---- the recorded list ---------------------------------------------------- */

FROZEN(UlongIs32, sizeof(ULONG) == 4);

FROZEN(DeviceType, RDCU_STREAMS_DEVICE_TYPE == 0x22UL);
FROZEN(OpenCode, IOCTL_RDCU_OPEN_STREAMS == 0x00223E63UL);
FROZEN(CloseCode, IOCTL_RDCU_CLOSE_STREAMS == 0x00223E67UL);
FROZEN(PolicyCode, IOCTL_RDCU_TRANSFER_POLICY == 0x00223E6BUL);
FROZEN(TeleCode, IOCTL_RDCU_TELEMETRY == 0x00223E6FUL);
FROZEN(ResumeCode, IOCTL_RDCU_RESUME_STATE == 0x00223E73UL);
FROZEN(ExtCode, IOCTL_RDCU_STREAMS_EXT == 0x00223E77UL);

FROZEN(PairSignature, RDCU_STREAMS_SIGNATURE == 0x53383958UL);
FROZEN(PairVersion, RDCU_STREAMS_VERSION == 1UL);
FROZEN(PairMax, RDCU_STREAMS_MAX == 31UL);
FROZEN(ExtSignature, RDCU_STREAMS_EXT_SIGNATURE == 0x58434452UL);
FROZEN(ExtVersion, RDCU_STREAMS_EXT_VERSION == 1UL);
FROZEN(OpQuery, RDCU_STREAMS_OP_QUERY == 1UL);
FROZEN(OpDeclare, RDCU_STREAMS_OP_DECLARE == 2UL);
FROZEN(OpRead, RDCU_STREAMS_OP_READ == 3UL);

FROZEN(StSuccess, RDCU_STREAMS_SUCCESS == 0UL);
FROZEN(StNoController, RDCU_STREAMS_NO_CONTROLLER == 1UL);
FROZEN(StNoEndpoint, RDCU_STREAMS_NO_ENDPOINT == 2UL);
FROZEN(StInvalidPipe, RDCU_STREAMS_INVALID_PIPE == 3UL);
FROZEN(StInvalidRequest, RDCU_STREAMS_INVALID_REQUEST == 4UL);
FROZEN(StAlreadyOpen, RDCU_STREAMS_ALREADY_OPEN == 5UL);
FROZEN(StNotOpen, RDCU_STREAMS_NOT_OPEN == 6UL);
FROZEN(StNoResources, RDCU_STREAMS_NO_RESOURCES == 7UL);
FROZEN(StFailed, RDCU_STREAMS_FAILED == 8UL);

FROZEN(FlClientMask, RDCU_STREAMS_F_CLIENT_MASK == 0x0000FFFFUL);
FROZEN(FlClientRecovers, RDCU_STREAMS_F_CLIENT_RECOVERS == 0x00000001UL);
FROZEN(FlAckMask, RDCU_STREAMS_F_ACK_MASK == 0xFFFF0000UL);
FROZEN(FlAckContract, RDCU_STREAMS_F_ACK_CONTRACT == 0x00010000UL);
FROZEN(FlHcFlagged, RDCU_STREAMS_F_HC_FLAGGED == 0x00020000UL);

/* RDCU_STREAMS_EXT: 0x24 / 0x28, PipeHandle at 0x10 on both. */
FROZEN(ExtSize, sizeof(RDCU_STREAMS_EXT) == LAYOUT(0x24, 0x28));
FROZEN(ExtSignatureAt, OFF(RDCU_STREAMS_EXT, Signature) == 0x00);
FROZEN(ExtVersionAt, OFF(RDCU_STREAMS_EXT, Version) == 0x04);
FROZEN(ExtSizeAt, OFF(RDCU_STREAMS_EXT, Size) == 0x08);
FROZEN(ExtOperationAt, OFF(RDCU_STREAMS_EXT, Operation) == 0x0C);
FROZEN(ExtPipeHandleAt, OFF(RDCU_STREAMS_EXT, PipeHandle) == 0x10);
FROZEN(ExtFlagsAt, OFF(RDCU_STREAMS_EXT, Flags) == LAYOUT(0x14, 0x18));
FROZEN(ExtStatusAt, OFF(RDCU_STREAMS_EXT, Status) == LAYOUT(0x18, 0x1C));
FROZEN(ExtStreamsAt, OFF(RDCU_STREAMS_EXT, Streams) == LAYOUT(0x1C, 0x20));
FROZEN(ExtReservedAt, OFF(RDCU_STREAMS_EXT, Reserved) == LAYOUT(0x20, 0x24));

/* RDCU_STREAMS_REQUEST, as it arrived: 0xA0 / 0x128. */
FROZEN(ReqSize, sizeof(RDCU_STREAMS_REQUEST) == LAYOUT(0xA0, 0x128));
FROZEN(ReqPipeHandleAt, OFF(RDCU_STREAMS_REQUEST, PipeHandle) == LAYOUT(0x0C, 0x10));
FROZEN(ReqRequestedAt, OFF(RDCU_STREAMS_REQUEST, StreamsRequested) == LAYOUT(0x10, 0x18));
FROZEN(ReqGrantedAt, OFF(RDCU_STREAMS_REQUEST, StreamsGranted) == LAYOUT(0x14, 0x1C));
FROZEN(ReqStatusAt, OFF(RDCU_STREAMS_REQUEST, Status) == LAYOUT(0x18, 0x20));
FROZEN(ReqFlagsAt, OFF(RDCU_STREAMS_REQUEST, Flags) == LAYOUT(0x1C, 0x24));
FROZEN(ReqHandlesAt, OFF(RDCU_STREAMS_REQUEST, StreamPipeHandle) == LAYOUT(0x20, 0x28));

/* The client's and the bus's halves stay apart. */
FROZEN(RecoversInClientHalf, (RDCU_STREAMS_F_CLIENT_RECOVERS & RDCU_STREAMS_F_ACK_MASK) == 0);
FROZEN(AckInBusHalf, (RDCU_STREAMS_F_ACK_CONTRACT & RDCU_STREAMS_F_CLIENT_MASK) == 0);
FROZEN(FlaggedInBusHalf, (RDCU_STREAMS_F_HC_FLAGGED & RDCU_STREAMS_F_CLIENT_MASK) == 0);
FROZEN(FlaggedNotAck, RDCU_STREAMS_F_HC_FLAGGED != RDCU_STREAMS_F_ACK_CONTRACT);

/* ---- the rows ------------------------------------------------------------- */

typedef struct _ROW {
    ULONG Win;
    ULONG Core;
} ROW;

#define AS_ROW(w, c) { (w), (c) },
static const ROW declRows[] = { RDCU_STREAMS_MAP_DECL(AS_ROW) };
static const ROW answerRows[] = { RDCU_STREAMS_MAP_ANSWER(AS_ROW) };
static const ROW statusRows[] = { RDCU_STREAMS_MAP_STATUS(AS_ROW) };
#undef AS_ROW

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define NO_ROW   0xFFFFFFFFUL

/* The bus's switches, written from the rows as the header says; a value on
 * either side named by two rows is a duplicate case and stops the compile. */
static ULONG StatusToWin(ULONG reason)
{
    switch (reason) {
#define CASE_TO_WIN(w, c) case (c): return (w);
    RDCU_STREAMS_MAP_STATUS(CASE_TO_WIN)
#undef CASE_TO_WIN
    }
    return NO_ROW;
}

static ULONG StatusToCore(ULONG status)
{
    switch (status) {
#define CASE_TO_CORE(w, c) case (w): return (c);
    RDCU_STREAMS_MAP_STATUS(CASE_TO_CORE)
#undef CASE_TO_CORE
    }
    return NO_ROW;
}

static void test_frozen(void)
{
    /* The assertions above are the check; these print the list once. */
    CHECK_EQ(IOCTL_RDCU_STREAMS_EXT, 0x00223E77UL, "the extension's code");
    CHECK_EQ(IOCTL_RDCU_OPEN_STREAMS, 0x00223E63UL, "the private open's code");
    CHECK_EQ(IOCTL_RDCU_CLOSE_STREAMS, 0x00223E67UL, "the private close's code");
    CHECK_EQ(RDCU_STREAMS_EXT_SIGNATURE, 0x58434452UL, "'RDCX'");
    CHECK_EQ(RDCU_STREAMS_SIGNATURE, 0x53383958UL, "'X98S'");
    CHECK_EQ((ULONG)sizeof(RDCU_STREAMS_EXT), (ULONG)LAYOUT(0x24, 0x28), "RDCU_STREAMS_EXT's size, " TARGET);
    CHECK_EQ((ULONG)sizeof(RDCU_STREAMS_REQUEST), (ULONG)LAYOUT(0xA0, 0x128), "RDCU_STREAMS_REQUEST's size, " TARGET);
    /* The extension's signature reads RDCX in memory (little-endian). */
    {
        ULONG sig = RDCU_STREAMS_EXT_SIGNATURE;
        const unsigned char *b = (const unsigned char *)&sig;
        CHECK(b[0] == 'R' && b[1] == 'D' && b[2] == 'C' && b[3] == 'X', "the signature's bytes are RDCX");
    }
}

static void test_flag_rows(const ROW *rows, ULONG n, ULONG winHalf, ULONG coreKnown, int answer, const char *what)
{
    ULONG i;
    ULONG winAll = 0;
    ULONG coreAll = 0;

    for (i = 0; i < n; i++) {
        ULONG toCore = answer ? RDCU_STREAMS_ANSWER_TO_CORE(rows[i].Win) : RDCU_STREAMS_DECL_TO_CORE(rows[i].Win);
        ULONG toWin = answer ? RDCU_STREAMS_ANSWER_TO_WIN(rows[i].Core) : RDCU_STREAMS_DECL_TO_WIN(rows[i].Core);
        CHECK_EQ(toCore, rows[i].Core, what);
        CHECK_EQ(toWin, rows[i].Win, what);
        /* Each a single bit, in its own half, and named by one row only. */
        CHECK(rows[i].Win != 0 && (rows[i].Win & (rows[i].Win - 1)) == 0, "a Windows flag is one bit");
        CHECK(rows[i].Core != 0 && (rows[i].Core & (rows[i].Core - 1)) == 0, "a core flag is one bit");
        CHECK((rows[i].Win & ~winHalf) == 0, "a Windows flag in its half");
        CHECK((winAll & rows[i].Win) == 0, "a Windows flag in one row");
        CHECK((coreAll & rows[i].Core) == 0, "a core flag in one row");
        winAll |= rows[i].Win;
        coreAll |= rows[i].Core;
    }
    /* Complete on the core's side: every bit it defines has a row. */
    CHECK_EQ(coreAll, coreKnown, what);
    /* Together, both ways at once; and the bits no row names dropped. */
    if (answer) {
        CHECK_EQ(RDCU_STREAMS_ANSWER_TO_CORE(winAll), coreAll, what);
        CHECK_EQ(RDCU_STREAMS_ANSWER_TO_WIN(coreAll), winAll, what);
        CHECK_EQ(RDCU_STREAMS_ANSWER_TO_CORE(~winAll), 0UL, "unnamed Windows bits dropped");
        CHECK_EQ(RDCU_STREAMS_ANSWER_TO_WIN(~coreAll), 0UL, "unnamed core bits dropped");
    } else {
        CHECK_EQ(RDCU_STREAMS_DECL_TO_CORE(winAll), coreAll, what);
        CHECK_EQ(RDCU_STREAMS_DECL_TO_WIN(coreAll), winAll, what);
        CHECK_EQ(RDCU_STREAMS_DECL_TO_CORE(~winAll), 0UL, "unnamed Windows bits dropped");
        CHECK_EQ(RDCU_STREAMS_DECL_TO_WIN(~coreAll), 0UL, "unnamed core bits dropped");
    }
}

static void test_flags(void)
{
    test_flag_rows(declRows, COUNT(declRows), RDCU_STREAMS_F_CLIENT_MASK, RDCU_STREAM_DECL_KNOWN, 0, "declaration row");
    test_flag_rows(answerRows, COUNT(answerRows), RDCU_STREAMS_F_ACK_MASK, RDCU_STREAM_ANSWER_KNOWN, 1, "answer row");
    /* Complete on the Windows side: the frozen flags, each with its row. */
    CHECK_EQ((ULONG)COUNT(declRows), 1UL, "one client flag");
    CHECK_EQ((ULONG)COUNT(answerRows), 2UL, "two bus flags");
    CHECK_EQ(RDCU_STREAMS_DECL_TO_CORE(RDCU_STREAMS_F_CLIENT_RECOVERS), RDCU_STREAM_CLIENT_RECOVERS, "CLIENT_RECOVERS");
    CHECK_EQ(RDCU_STREAMS_ANSWER_TO_CORE(RDCU_STREAMS_F_HC_FLAGGED), RDCU_STREAM_HC_RESTRICTED, "HC_FLAGGED is the restriction");
    CHECK_EQ(RDCU_STREAMS_ANSWER_TO_CORE(RDCU_STREAMS_F_ACK_CONTRACT), RDCU_STREAM_EP_ACKNOWLEDGED, "ACK_CONTRACT is the acknowledgment");
    /* The two answers never stand for each other (risk 3). */
    CHECK_EQ(RDCU_STREAMS_ANSWER_TO_WIN(RDCU_STREAM_HC_RESTRICTED) & RDCU_STREAMS_F_ACK_CONTRACT, 0UL, "the restriction is no acknowledgment");
    CHECK_EQ(RDCU_STREAMS_ANSWER_TO_WIN(RDCU_STREAM_EP_ACKNOWLEDGED) & RDCU_STREAMS_F_HC_FLAGGED, 0UL, "the acknowledgment is no restriction");
    /* A core word passed through unmapped would be caught: the values
     * differ where it matters. */
    CHECK(RDCU_STREAM_EP_ACKNOWLEDGED != RDCU_STREAMS_F_ACK_CONTRACT, "the acknowledgment's values differ");
    CHECK(RDCU_STREAM_HC_RESTRICTED != RDCU_STREAMS_F_HC_FLAGGED, "the restriction's values differ");
    /* The client's half of an answer word is not read as an answer, and
     * the bus's half of a declaration is not read as a declaration. */
    CHECK_EQ(RDCU_STREAMS_ANSWER_TO_CORE(RDCU_STREAMS_F_CLIENT_MASK), 0UL, "the client's half is no answer");
    CHECK_EQ(RDCU_STREAMS_DECL_TO_CORE(RDCU_STREAMS_F_ACK_MASK), 0UL, "the bus's half is no declaration");
}

static void test_status(void)
{
    ULONG i;
    ULONG v;
    ULONG seen = 0;

    CHECK_EQ((ULONG)COUNT(statusRows), RDCU_STREAM_R_COUNT, "a row for every reason");
    CHECK_EQ((ULONG)COUNT(statusRows), RDCU_STREAMS_FAILED + 1UL, "a row for every status");
    for (i = 0; i < COUNT(statusRows); i++) {
        CHECK_EQ(StatusToWin(statusRows[i].Core), statusRows[i].Win, "status row, core to Windows");
        CHECK_EQ(StatusToCore(statusRows[i].Win), statusRows[i].Core, "status row, Windows to core");
        CHECK(statusRows[i].Win <= RDCU_STREAMS_FAILED, "a frozen status");
        CHECK((seen & (1UL << statusRows[i].Win)) == 0, "a status in one row");
        seen |= 1UL << statusRows[i].Win;
    }
    CHECK_EQ(seen, (1UL << (RDCU_STREAMS_FAILED + 1UL)) - 1UL, "every status 0 to 8 has a row");
    /* Every value both ways, so a value outside the rows has no answer. */
    for (v = 0; v < 64; v++) {
        if (v < RDCU_STREAM_R_COUNT) {
            CHECK_EQ(StatusToCore(StatusToWin(v)), v, "a reason round trip");
        } else {
            CHECK_EQ(StatusToWin(v), NO_ROW, "a reason with no row");
        }
        if (v <= RDCU_STREAMS_FAILED) {
            CHECK_EQ(StatusToWin(StatusToCore(v)), v, "a status round trip");
        } else {
            CHECK_EQ(StatusToCore(v), NO_ROW, "a status with no row");
        }
    }
    CHECK_EQ(StatusToCore(RDCU_STREAMS_SUCCESS), RDCU_STREAM_R_NONE, "success is not refused");
    CHECK_EQ(StatusToCore(RDCU_STREAMS_INVALID_PIPE), RDCU_STREAM_R_NOT_ENDPOINT, "a stream's handle where the endpoint's is needed");
}

static void test_limits(void)
{
    /* RDCU_STREAMS_MAX is frozen (above) as the private pair's array; the
     * core's RDCU_STREAM_LIMIT is its implementation limit and may move,
     * so it is not held to the same number here. Stream IDs start at 1 on
     * both sides: StreamPipeHandle[0] is never a stream. */
    CHECK_EQ(RDCU_STREAM_ID_FIRST, 1UL, "Stream ID 0 reserved");
    CHECK(RDCU_STREAM_LIMIT >= 1UL, "the core allows a stream");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_frozen();
    test_flags();
    test_status();
    test_limits();
    printf("test_streams_map (%s): %d checks, %d failures\n", TARGET, checks, failures);
    return failures != 0;
    }
}
