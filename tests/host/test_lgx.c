/*
 * test_lgx.c - the host suite of the log export's door (src/wdm/rdcu_lgx.c,
 * rdcu_lgx.h; src/include/rdculogx.h; design record 0064, section 6): the
 * request's input read into the ask, the answer made from the export's,
 * and both around rdc-usb-core's own export (its src/common/usblogx.c and
 * usblogw.c, the contract build, staged from the core's checkout) as the
 * two drivers' doors call it, with the input and the output in one buffer
 * as METHOD_BUFFERED gives them.
 *
 * What it holds: every refusal of the input (length, version, word 3, the
 * mode, the cursors' count and length, a buffer below the header, which is
 * told before the input is read); the ask for a controller and for none,
 * the instance, the cursors read word for word and passed only in their
 * mode; every answer of RdcuLgxAnswer; and through the export: an answer
 * of the controller with no text ring (rdcuxhci.sys's), the header alone
 * for a 64-byte buffer with the whole answer's size, nothing written for a
 * buffer below it, a core with no part told not supported, the text ring's
 * lines (rdcuehci.sys's) newest, from the oldest and from a cursor read
 * out of the same buffer the answer is written into, and a cursor the
 * export refuses told as a bad parameter.
 *
 * C89, built by tests/run-host-tests.ps1 with RDCU_ON_CONTRACT.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdcu_lgx.h"
#include "rdcucore.h"
#include "usblogw.h"
#include "usblogx.h"
#include "test_harness.h"

/* ---- the services the export calls, on one thread -------------------- */

static RDCU_U32 Clock = 1000;

RDCU_U32 RdcuSvcAtomicXchg(volatile RDCU_U32 *p, RDCU_U32 value)
{
    RDCU_U32 old = *p;

    *p = value;
    return old;
}

RDCU_U32 RdcuSvcAtomicAdd(volatile RDCU_U32 *p, RDCU_I32 delta)
{
    *p += (RDCU_U32)delta;
    return *p;
}

RDCU_U32 RdcuSvcClockMs(void)
{
    return Clock;
}

/* ---- a model core: one section, the controller's own four words ------- */

typedef struct ModelCtl {
    RDCU_CTL_HEAD Head;
    RDCU_U32      Word;
    RDCU_U32      Parts;
    RDCU_U32      LastInstance;
} MODEL_CTL;

static RDCU_CORE ModelCore;         /* LogEntries 1, no clear */
static RDCU_CORE NoPartCore;        /* LogEntries 0 */

#define MODEL_BYTES 16UL

static RDCU_STATUS ModelPart(RDCU_CTL *ctl, RDCU_LOG_PART *part)
{
    MODEL_CTL *m = (MODEL_CTL *)(void *)ctl;
    RDCU_LOGW_ENTRY en;
    RDCU_U32 i;

    m->Parts++;
    m->LastInstance = part->Instance;
    part->Needed = MODEL_BYTES;
    if (part->Image == RDCU_NULL) {
        return RDCU_OK;
    }
    memset(&en, 0, sizeof(en));
    en.Kind = RDCU_LOG_KIND_CTL_IDENT;
    en.Instance = part->Instance;
    en.Version = 1;
    if (part->At <= part->Max && part->Max - part->At >= MODEL_BYTES) {
        for (i = 0; i < 4; i++) {
            RdcuLogwPut32(part->Image, part->At + 4 * i, m->Word + i);
        }
        en.Offset = part->At;
        en.Bytes = MODEL_BYTES;
        en.Units = 4;
        part->End = part->At + MODEL_BYTES;
    } else {
        en.Flags = RDCU_LOGS_CUT_BY_MAX;
        part->Cut = 1;
    }
    RdcuLogwEntry(part->Image, part->EntryAt, &en);
    return RDCU_OK;
}

static MODEL_CTL Ctl;
static MODEL_CTL NoPartCtl;

/* ---- the door, as both drivers make it --------------------------------- */

#define DOOR_OK         0
#define DOOR_SMALL      1
#define DOOR_PARAM      2
#define DOOR_NOT_SUP    3
#define DOOR_FAILED     4

#define BUF_BYTES       8192UL

static unsigned char Buf[BUF_BYTES];

/* The request: In of InLen bytes copied to the front of Buf (one buffer,
   as METHOD_BUFFERED gives it), OutLen the output's length; the door's
   answer and *info. */
static int Door(const unsigned char *In, RDCU_U32 InLen, RDCU_U32 OutLen, RDCU_CTL *ctl, RDCU_U32 *info)
{
    RDCU_LGX_ASK ask;
    RDCU_SIZE bytes = 0;
    RDCU_STATUS st;
    RDCU_U32 r;

    *info = 0;
    memset(Buf, 0xAA, sizeof(Buf));
    if (InLen != 0) {
        memcpy(Buf, In, InLen);
    }
    r = RdcuLgxMake(&ask, Buf, InLen, OutLen, ctl);
    if (r == RDCU_LGX_ASK_SMALL) {
        return DOOR_SMALL;
    }
    if (r != RDCU_LGX_ASK_OK) {
        return DOOR_PARAM;
    }
    st = RdcuLogExport(&ask.Ask, Buf, (RDCU_SIZE)OutLen, &bytes);
    switch (RdcuLgxAnswer(st, bytes, OutLen, info)) {
    case RDCU_LGX_ANS_OK:
        return DOOR_OK;
    case RDCU_LGX_ANS_PARAM:
        return DOOR_PARAM;
    case RDCU_LGX_ANS_NOT_SUP:
        return DOOR_NOT_SUP;
    default:
        return DOOR_FAILED;
    }
}

static RDCU_U32 Get32(const unsigned char *b, RDCU_U32 off)
{
    return (RDCU_U32)b[off] | ((RDCU_U32)b[off + 1] << 8) | ((RDCU_U32)b[off + 2] << 16) |
           ((RDCU_U32)b[off + 3] << 24);
}

static void Put32(unsigned char *b, RDCU_U32 off, RDCU_U32 v)
{
    b[off] = (unsigned char)v;
    b[off + 1] = (unsigned char)(v >> 8);
    b[off + 2] = (unsigned char)(v >> 16);
    b[off + 3] = (unsigned char)(v >> 24);
}

static RDCU_U32 Head(RDCU_U32 word)
{
    return Get32(Buf, 4 * word);
}

/* Entry e's word w. */
static RDCU_U32 Entry(RDCU_U32 e, RDCU_U32 w)
{
    return Get32(Buf, Head(RDCU_LGX_H_ENTRIES_AT) + e * Head(RDCU_LGX_H_ENTRY_BYTES) + 4 * w);
}

/* The index of the first entry of kind k, or 99. */
static RDCU_U32 Find(RDCU_U32 k)
{
    RDCU_U32 e;

    for (e = 0; e < Head(RDCU_LGX_H_ENTRIES); e++) {
        if (Entry(e, RDCU_LGX_E_KIND) == k) {
            return e;
        }
    }
    return 99;
}

/* Whether entry e's section holds exactly text. */
static int SectionIs(RDCU_U32 e, const char *text)
{
    RDCU_U32 n = (RDCU_U32)strlen(text);

    return Entry(e, RDCU_LGX_E_BYTES) == n && memcmp(Buf + Entry(e, RDCU_LGX_E_OFFSET), text, n) == 0;
}

/* An input of version 1: mode, count, word 3 and the cursors' words. */
static RDCU_U32 Input(unsigned char *in, RDCU_U32 mode, RDCU_U32 count, RDCU_U32 zero, const RDCU_U32 *cur,
                      RDCU_U32 words)
{
    RDCU_U32 i;

    Put32(in, 0, RDCU_LGX_IN_VERSION);
    Put32(in, 4, mode);
    Put32(in, 8, count);
    Put32(in, 12, zero);
    for (i = 0; i < words; i++) {
        Put32(in, 16 + 4 * i, cur[i]);
    }
    return 16 + 4 * words;
}

/* ---- the input ---------------------------------------------------------- */

static void test_make(void)
{
    RDCU_LGX_ASK a;
    unsigned char in[64];
    RDCU_U32 cur[8];
    RDCU_U32 n;
    RDCU_CTL *ctl = (RDCU_CTL *)(void *)&Ctl;

    memset(in, 0, sizeof(in));
    CHECK_EQ(RdcuLgxMake(&a, in, 0, 63, ctl), RDCU_LGX_ASK_SMALL, "an output below the header is too small");
    CHECK_EQ(RdcuLgxMake(&a, in, 3, 0, ctl), RDCU_LGX_ASK_SMALL, "the room told before the input is read");
    CHECK_EQ(RdcuLgxMake(&a, RDCU_NULL, 0, 64, ctl), RDCU_LGX_ASK_OK, "no input: the newest");
    CHECK_EQ(a.Ask.Size, (RDCU_U32)sizeof(RDCU_LOG_ASK), "the ask's size");
    CHECK_EQ(a.Ask.Version, RDCU_LOG_ASK_VERSION, "the ask's version");
    CHECK_EQ(a.Ask.Mode, RDCU_LOG_NEWEST, "mode 0");
    CHECK_EQ(a.Ask.CtlCount, 1, "one controller");
    CHECK(a.Ask.Ctls != RDCU_NULL && a.Ask.Ctls[0] == ctl, "the controller named");
    CHECK(a.Ask.Instances != RDCU_NULL && a.Ask.Instances[0] == RDCU_LGX_INSTANCE, "as instance 0");
    CHECK(a.Ask.Cursors == RDCU_NULL && a.Ask.CursorCount == 0, "no cursor");
    CHECK_EQ(RdcuLgxMake(&a, RDCU_NULL, 0, 64, (RDCU_CTL *)RDCU_NULL), RDCU_LGX_ASK_OK, "no controller");
    CHECK(a.Ask.CtlCount == 0 && a.Ask.Ctls == RDCU_NULL && a.Ask.Instances == RDCU_NULL,
          "no controller: none named, the lists RDCU_NULL");

    n = Input(in, RDCU_LGX_FROM_OLDEST, 0, 0, cur, 0);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_OK, "mode 2, no cursor");
    CHECK_EQ(a.Ask.Mode, RDCU_LOG_FROM_OLDEST, "mode 2 asked");
    CHECK_EQ(RdcuLgxMake(&a, RDCU_NULL, n, 64, ctl), RDCU_LGX_ASK_BAD, "a length with no input");
    CHECK_EQ(RdcuLgxMake(&a, in, 15, 64, ctl), RDCU_LGX_ASK_BAD, "an input of 15 bytes");
    CHECK_EQ(RdcuLgxMake(&a, in, 4, 64, ctl), RDCU_LGX_ASK_BAD, "an input of 4 bytes");
    CHECK_EQ(RdcuLgxMake(&a, in, 17, 64, ctl), RDCU_LGX_ASK_BAD, "an input of 17 bytes, no cursor");
    /* an input of 4 bytes alone, in memory of its own length: refused
       before a word past it is read (a reading past it is caught where
       the suite runs under an address checker) */
    {
        unsigned char *four = (unsigned char *)malloc(4);

        CHECK(four != NULL, "four bytes");
        if (four != NULL) {
            Put32(four, 0, RDCU_LGX_IN_VERSION);
            CHECK_EQ(RdcuLgxMake(&a, four, 4, 64, ctl), RDCU_LGX_ASK_BAD, "an input of 4 bytes, read no further");
            free(four);
        }
    }
    CHECK_EQ(RdcuLgxMake(&a, in, 32, 64, ctl), RDCU_LGX_ASK_BAD, "a cursor's room and a count of 0");
    Put32(in, 0, 0);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_BAD, "version 0");
    Put32(in, 0, 2);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_BAD, "version 2");
    n = Input(in, RDCU_LGX_NEWEST, 0, 1, cur, 0);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_BAD, "word 3 not 0");
    n = Input(in, 3, 0, 0, cur, 0);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_BAD, "mode 3");
    n = Input(in, 0xFFFFFFFFUL, 0, 0, cur, 0);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_BAD, "mode FFFFFFFFh");

    for (n = 0; n < 8; n++) {
        cur[n] = 0x11111111UL * (n + 1);
    }
    n = Input(in, RDCU_LGX_FROM_CURSORS, 1, 0, cur, 4);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_OK, "mode 1, one cursor");
    CHECK(a.Ask.Cursors == a.Cur && a.Ask.CursorCount == 1, "the cursor passed");
    CHECK(a.Cur[0].Kind == cur[0] && a.Cur[0].Instance == cur[1] && a.Cur[0].Epoch == cur[2] &&
          a.Cur[0].Next == cur[3], "the cursor's four words, in order");
    CHECK_EQ(RdcuLgxMake(&a, in, n - 1, 64, ctl), RDCU_LGX_ASK_BAD, "one cursor, a byte short");
    CHECK_EQ(RdcuLgxMake(&a, in, n + 1, 64, ctl), RDCU_LGX_ASK_BAD, "one cursor, a byte over");
    n = Input(in, RDCU_LGX_FROM_CURSORS, 2, 0, cur, 8);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_OK, "mode 1, two cursors");
    CHECK(a.Ask.CursorCount == 2 && a.Cur[1].Kind == cur[4] && a.Cur[1].Instance == cur[5] &&
          a.Cur[1].Epoch == cur[6] && a.Cur[1].Next == cur[7], "the second cursor's words");
    n = Input(in, RDCU_LGX_FROM_CURSORS, 3, 0, cur, 8);
    CHECK_EQ(RdcuLgxMake(&a, in, 64, 64, ctl), RDCU_LGX_ASK_BAD, "three cursors");
    Put32(in, 8, 0xFFFFFFFFUL);
    CHECK_EQ(RdcuLgxMake(&a, in, 16, 64, ctl), RDCU_LGX_ASK_BAD, "a count of FFFFFFFFh");
    n = Input(in, RDCU_LGX_NEWEST, 1, 0, cur, 4);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_OK, "mode 0 with a cursor");
    CHECK(a.Ask.Cursors == RDCU_NULL && a.Ask.CursorCount == 0, "mode 0: the cursor passed over");
    n = Input(in, RDCU_LGX_FROM_OLDEST, 1, 0, cur, 4);
    CHECK_EQ(RdcuLgxMake(&a, in, n, 64, ctl), RDCU_LGX_ASK_OK, "mode 2 with a cursor");
    CHECK(a.Ask.Cursors == RDCU_NULL && a.Ask.CursorCount == 0, "mode 2: the cursor passed over");
}

static void test_answer(void)
{
    RDCU_U32 info;

    info = 7;
    CHECK_EQ(RdcuLgxAnswer(RDCU_OK, 64, 64, &info), RDCU_LGX_ANS_OK, "the header alone");
    CHECK_EQ(info, 64, "its 64 bytes");
    CHECK_EQ(RdcuLgxAnswer(RDCU_OK, 4000, 4096, &info), RDCU_LGX_ANS_OK, "an answer in its buffer");
    CHECK_EQ(info, 4000, "its bytes");
    CHECK_EQ(RdcuLgxAnswer(RDCU_OK, 4097, 4096, &info), RDCU_LGX_ANS_FAILED, "a count past the buffer");
    CHECK_EQ(info, 0, "claims no byte");
    CHECK_EQ(RdcuLgxAnswer(RDCU_OK, 63, 4096, &info), RDCU_LGX_ANS_FAILED, "a count below the header");
    CHECK_EQ(info, 0, "claims no byte either");
    info = 7;
    CHECK_EQ(RdcuLgxAnswer(RDCU_E_PARAM, 64, 4096, &info), RDCU_LGX_ANS_PARAM, "a refused ask");
    CHECK_EQ(info, 0, "no byte for a refused ask");
    info = 7;
    CHECK_EQ(RdcuLgxAnswer(RDCU_E_NOT_SUPPLIED, 0, 4096, &info), RDCU_LGX_ANS_NOT_SUP, "no part");
    CHECK_EQ(info, 0, "no byte for no part");
    CHECK_EQ(RdcuLgxAnswer(RDCU_E_BUSY, 0, 4096, &info), RDCU_LGX_ANS_FAILED, "busy");
    CHECK_EQ(RdcuLgxAnswer(RDCU_E_FAILED, 0, 4096, &info), RDCU_LGX_ANS_FAILED, "failed");
    CHECK_EQ(RdcuLgxAnswer(RDCU_E_NOMEM, 0, 4096, &info), RDCU_LGX_ANS_FAILED, "another status");
}

/* ---- through the export ----------------------------------------------- */

static unsigned char Ring[4096];

static void test_no_ring(void)
{
    RDCU_CTL *ctl = (RDCU_CTL *)(void *)&Ctl;
    RDCU_U32 info;
    RDCU_U32 whole;
    RDCU_U32 e;

    Ctl.Parts = 0;
    CHECK_EQ(Door(RDCU_NULL, 0, BUF_BYTES, ctl, &info), DOOR_OK, "rdcuxhci.sys's form: answered");
    CHECK_EQ(Head(RDCU_LGX_H_MAGIC), RDCU_LGX_MAGIC, "the magic");
    CHECK_EQ(Head(RDCU_LGX_H_VERSION), RDCU_LGX_VERSION, "the image's version");
    CHECK_EQ(Head(RDCU_LGX_H_FLAGS), RDCU_LGX_F_NO_TEXT_RING, "no text ring, nothing cut");
    CHECK_EQ(Head(RDCU_LGX_H_ENTRIES), 2, "the counts and the controller's one section");
    CHECK_EQ(Head(RDCU_LGX_H_TOTAL_BYTES), info, "the bytes returned are the image's");
    CHECK_EQ(Head(RDCU_LGX_H_NEEDED_BYTES), info, "and all of it");
    CHECK_EQ(Head(RDCU_LGX_H_CLOCK_MS), Clock, "the clock");
    CHECK_EQ(Head(RDCU_LGX_H_MODE), RDCU_LGX_NEWEST, "the mode");
    CHECK_EQ(Entry(0, RDCU_LGX_E_KIND), RDCU_LGX_K_COUNTS, "the counts first");
    e = Find(RDCU_LGX_K_CTL_IDENT);
    CHECK_EQ(e, 1, "the controller's section after them");
    CHECK_EQ(Entry(e, RDCU_LGX_E_INSTANCE), RDCU_LGX_INSTANCE, "instance 0");
    CHECK_EQ(Entry(e, RDCU_LGX_E_BYTES), MODEL_BYTES, "its bytes");
    CHECK_EQ(Get32(Buf, Entry(e, RDCU_LGX_E_OFFSET)), Ctl.Word, "the part's own words");
    CHECK_EQ(Get32(Buf, Entry(e, RDCU_LGX_E_OFFSET) + 12), Ctl.Word + 3, "to its last");
    CHECK_EQ(Ctl.Parts, 1, "the part called once");
    CHECK_EQ(Ctl.LastInstance, 0, "with instance 0");
    whole = info;

    CHECK_EQ(Door(RDCU_NULL, 0, 64, ctl, &info), DOOR_OK, "64 bytes: answered");
    CHECK_EQ(info, 64, "the header alone");
    CHECK_EQ(Head(RDCU_LGX_H_FLAGS), RDCU_LGX_F_NO_TEXT_RING | RDCU_LGX_F_HEADER_ONLY, "flagged so");
    CHECK_EQ(Head(RDCU_LGX_H_NEEDED_BYTES), whole, "with the whole answer's size");
    CHECK_EQ(Door(RDCU_NULL, 0, whole, ctl, &info), DOOR_OK, "asked again with that size");
    CHECK_EQ(info, whole, "the whole answer");
    CHECK_EQ(Head(RDCU_LGX_H_FLAGS), RDCU_LGX_F_NO_TEXT_RING, "nothing cut");
    CHECK_EQ(Door(RDCU_NULL, 0, whole - 4, ctl, &info), DOOR_OK, "four bytes short");
    CHECK(Head(RDCU_LGX_H_FLAGS) & RDCU_LGX_F_CUT_BY_MAX, "a section cut, flagged");
    CHECK(info <= whole - 4, "within the buffer");

    CHECK_EQ(Door(RDCU_NULL, 0, 63, ctl, &info), DOOR_SMALL, "63 bytes: too small");
    CHECK(Buf[0] == 0xAA && Buf[62] == 0xAA, "nothing written");

    CHECK_EQ(Door(RDCU_NULL, 0, BUF_BYTES, (RDCU_CTL *)(void *)&NoPartCtl, &info), DOOR_NOT_SUP,
             "a core with no part: not supported");
    CHECK_EQ(info, 0, "no byte");
    CHECK(Buf[0] == 0xAA, "nothing written for it");
}

static void test_ring(void)
{
    RDCU_CTL *ctl = (RDCU_CTL *)(void *)&Ctl;
    unsigned char in[64];
    RDCU_U32 cur[8];
    RDCU_U32 info;
    RDCU_U32 n;
    RDCU_U32 e;

    CHECK_EQ(RdcuLogSetup(Ring, sizeof(Ring)), RDCU_OK, "the text ring set up");
    RdcuLogPut("one\n");
    RdcuLogPut("two\n");
    CHECK_EQ(Door(RDCU_NULL, 0, BUF_BYTES, ctl, &info), DOOR_OK, "rdcuehci.sys's form: answered");
    CHECK_EQ(Head(RDCU_LGX_H_FLAGS), 0, "a text ring, nothing cut");
    CHECK_EQ(Head(RDCU_LGX_H_ENTRIES), 3, "the text, the counts and the controller's section");
    e = Find(RDCU_LGX_K_TEXT);
    CHECK_EQ(e, 0, "the text first");
    CHECK(SectionIs(e, "one\ntwo\n"), "its two lines");
    CHECK_EQ(Entry(e, RDCU_LGX_E_NEXT), 2, "its next record");
    CHECK_EQ(Find(RDCU_LGX_K_CTL_IDENT), 2, "the controller's section last");

    cur[0] = RDCU_LGX_K_TEXT;
    cur[1] = 0;
    cur[2] = Entry(e, RDCU_LGX_E_EPOCH);
    cur[3] = Entry(e, RDCU_LGX_E_NEXT);
    RdcuLogPut("three\n");
    n = Input(in, RDCU_LGX_FROM_CURSORS, 1, 0, cur, 4);
    CHECK_EQ(Door(in, n, BUF_BYTES, ctl, &info), DOOR_OK, "from the cursor, read from the buffer written");
    e = Find(RDCU_LGX_K_TEXT);
    CHECK(SectionIs(e, "three\n"), "the line after it alone");
    CHECK_EQ(Head(RDCU_LGX_H_MODE), RDCU_LGX_FROM_CURSORS, "mode 1 answered");

    n = Input(in, RDCU_LGX_FROM_OLDEST, 0, 0, cur, 0);
    CHECK_EQ(Door(in, n, BUF_BYTES, ctl, &info), DOOR_OK, "from the oldest");
    CHECK(SectionIs(Find(RDCU_LGX_K_TEXT), "one\ntwo\nthree\n"), "every line held");

    CHECK_EQ(Door(RDCU_NULL, 0, BUF_BYTES, (RDCU_CTL *)RDCU_NULL, &info), DOOR_OK, "no controller");
    CHECK_EQ(Head(RDCU_LGX_H_ENTRIES), 2, "the text and the counts alone");
    CHECK(SectionIs(Find(RDCU_LGX_K_TEXT), "one\ntwo\nthree\n"), "the lines");

    cur[0] = RDCU_LGX_K_XHCI_NOTES;
    cur[1] = 0;
    cur[2] = 0;
    cur[3] = 0;
    n = Input(in, RDCU_LGX_FROM_CURSORS, 1, 0, cur, 4);
    CHECK_EQ(Door(in, n, BUF_BYTES, ctl, &info), DOOR_PARAM, "a notes cursor for a core with no notes");
    CHECK_EQ(info, 0, "no byte");
    cur[0] = RDCU_LGX_K_TEXT;
    cur[4] = RDCU_LGX_K_TEXT;
    cur[5] = 0;
    cur[6] = 0;
    cur[7] = 0;
    n = Input(in, RDCU_LGX_FROM_CURSORS, 2, 0, cur, 8);
    CHECK_EQ(Door(in, n, BUF_BYTES, ctl, &info), DOOR_PARAM, "the text ring named twice");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    memset(&ModelCore, 0, sizeof(ModelCore));
    ModelCore.Version = RDCU_CONTRACT_VERSION;
    ModelCore.LogEntries = 1;
    ModelCore.LogPart = ModelPart;
    memset(&NoPartCore, 0, sizeof(NoPartCore));
    NoPartCore.Version = RDCU_CONTRACT_VERSION;
    Ctl.Head.Core = &ModelCore;
    Ctl.Word = 0xC0DE0000UL;
    NoPartCtl.Head.Core = &NoPartCore;

    test_make();
    test_answer();
    test_no_ring();
    test_ring();
    printf("test_lgx: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}

/* Synthetic retry clock; context: any, no lock acquired. */
RDCU_U32 RdcuSvcClockUnits(void) { return 0; }
/* Retry disabled model; context: work/deferred, controller lock held. */
void RdcuSvcRetryFacts(RDCU_HOST *host, RDCU_RETRY_FACTS *out)
{
    (void)host;
    out->MessageLost = 0;
    out->MessageBarred = 0;
    out->MessageQueryReleased = 0;
    out->MessageRemoval = 0;
    out->Powered = 0;
    out->SuspendedWhilePowered = 0;
    out->Started = 0;
    out->WindowLive = 0;
    out->LifetimeAdmitted = 0;
}
