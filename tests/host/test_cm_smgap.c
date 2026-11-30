/*
 * test_cm_smgap.c - cases of this project's own beside xHCI98's suites of
 * the connection manager's state machines (design record 0017, section
 * 11.2; task 9.14), for four rules those suites leave unread: an eject ask
 * naming its member as its unit is refused as malformed
 * (src/wdm/cm/rdcu_cm_eject.c, CmEjAccept), and a dword written through
 * the dword-only route only at an offset that is a multiple of 4
 * (CmEjByteWrite); the marks answer evicts a
 * member's oldest tombstone, not another, when that member's set is full;
 * and the marks table's generation passes from 0xFFFFFFFF to 1, never to 0,
 * which reads as no change ever made (src/wdm/cm/rdcu_cm_marks.c, cmMkBury
 * and cmMkBump). Each was found by an altered copy of its source that
 * xHCI98's suite let pass (docs/testing/cm-tier-b-suites.md).
 *
 * C89, no framework; the shared harness (test_harness.h).
 */

#include <stdio.h>
#include <string.h>
#include "../include/cm/tbt_topo.h"
#include "../include/cm/rdcu_cm_nvlink.h"
#include "../include/cm/rdcu_cm_eject.h"
#include "../include/cm/rdcu_cm_marks.h"
#include "test_harness.h"

static CM_MARKS t;
static int fake[100];

#define P(n) ((PVOID)&fake[(n)])

/* An ask and a check that CmEjAccept accepts, as test_cm_eject's are. */
static void ejAsk(CM_EJ_ASK *a, CM_EJ_CHECK *c)
{
    memset(a, 0, sizeof(*a));
    memset(c, 0, sizeof(*c));
    a->Nonce = 0x1234UL;
    a->Member = XHCI_TBT_BDF(0, 0x1C, 0);
    a->Unit = XHCI_TBT_BDF(5, 0, 0);
    a->EpochLo = 0x1000UL;
    a->EpochHi = 0x2000UL;
    a->ContentGen = 7;
    c->Available = TRUE;
    c->EpochLo = 0x1000UL;
    c->EpochHi = 0x2000UL;
    c->ContentGen = 7;
    c->Member = TRUE;
    c->UnitId = 0x00108086UL;
    c->Below = TRUE;
}

static void test_unit_is_member(void)
{
    CM_EJ_ASK a;
    CM_EJ_CHECK c;

    ejAsk(&a, &c);
    CHECK_EQ(CmEjAccept(&a, &c), 0, "the control: accepted");
    /* The member's own location on a bus other than 0, so that every later
     * check would pass it: only the malformed-ask rule refuses it. */
    a.Member = XHCI_TBT_BDF(5, 0, 0);
    a.Unit = a.Member;
    CHECK_EQ(CmEjAccept(&a, &c), CM_EJ_WHY_BAD,
             "an ask whose unit is its member: malformed");
    a.Unit = XHCI_TBT_BDF(5, 0, 1);
    CHECK_EQ(CmEjAccept(&a, &c), 0, "the member's next function: accepted");
}

/* A configuration space of one function, dword-addressed, that counts the
 * writes it is given. */
static ULONG cfg[64];
static ULONG cfgWrites;

static ULONG cfgRead(PVOID context, ULONG bdf, ULONG offset, PULONG value)
{
    (VOID)context;
    (VOID)bdf;
    *value = cfg[(offset >> 2) & 63UL];
    return 1;
}

static ULONG cfgWrite(PVOID context, ULONG bdf, ULONG offset, ULONG value)
{
    (VOID)context;
    (VOID)bdf;
    cfgWrites++;
    cfg[(offset >> 2) & 63UL] = value;
    return 1;
}

static void test_dword_aligned(void)
{
    memset(cfg, 0, sizeof(cfg));
    cfgWrites = 0;
    CHECK(CmEjByteWrite(cfgRead, cfgWrite, NULL, 0x0500, 0x40, 4, 0x11223344UL),
          "the control: an aligned dword written and read back");
    CHECK_EQ(cfgWrites, 1, "one write");
    CHECK(!CmEjByteWrite(cfgRead, cfgWrite, NULL, 0x0500, 0x42, 4, 0x55667788UL),
          "a dword at an offset not a multiple of 4: refused");
    CHECK_EQ(cfgWrites, 1, "and nothing written");
    CHECK_EQ(cfg[0x10], 0x11223344UL, "the dword left as it was");
}

static ULONG tombOf(ULONG k)
{
    ULONG i;

    for (i = 0; i < CM_QM_MAX_ENTRIES; i++) {
        if (t.E[i].Pdo == P(k) && t.E[i].Tomb) {
            return 1;
        }
    }
    return 0;
}

static void test_oldest_evicted(void)
{
    PVOID snap[1];
    ULONG i;
    ULONG kept;
    ULONG gone;

    CmMarksReset(&t);
    /* 40 departures of member 0, one a millisecond, none seen by a poll. */
    for (i = 0; i < 40; i++) {
        snap[0] = P(10 + i);
        CmMarksBegin(&t);
        (VOID)CmMarksSync(&t, 0, 0x0300, snap, 1, FALSE, TRUE, 1000 + i);
        CmMarksBegin(&t);
        (VOID)CmMarksSync(&t, 0, 0x0300, snap, 0, FALSE, TRUE, 1000 + i);
    }
    CHECK_EQ(t.Dropped, 8, "eight evicted unseen");
    gone = 0;
    for (i = 0; i < 8; i++) {
        gone += tombOf(10 + i) == 0 ? 1UL : 0UL;
    }
    CHECK_EQ(gone, 8, "the eight oldest are the ones gone");
    kept = 0;
    for (i = 8; i < 40; i++) {
        kept += tombOf(10 + i);
    }
    CHECK_EQ(kept, CM_QM_MAX_TOMBS, "the 32 newest kept");
    CHECK(tombOf(49), "the last departure kept");
}

static void test_generation_wrap(void)
{
    PVOID snap[1];

    CmMarksReset(&t);
    CHECK_EQ(t.Gen, 0, "no change made yet: generation 0");
    t.Gen = 0xFFFFFFFFUL;
    snap[0] = P(1);
    CmMarksBegin(&t);
    CHECK(CmMarksSync(&t, 0, 0x0300, snap, 1, FALSE, TRUE, 10),
          "a new PDO changes the table");
    CHECK_EQ(t.Gen, 1, "the generation passes 0xFFFFFFFF to 1");
    CHECK(t.Gen != 0, "never back to no change made");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_unit_is_member();
    test_dword_aligned();
    test_oldest_evicted();
    test_generation_wrap();
    printf("test_cm_smgap: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
