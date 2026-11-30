/*
 * test_dname.c - the host suite of rdcu_dname.c (src/wdm/rdcu_dname.c,
 * rdcu_dname.h): which \DosDevices form a system takes, whether it gets the
 * HCD<m> alias, the driver-wide bitmap of the numbers its controllers hold,
 * and what a probe's and a delete's status mean. The unit is pure and
 * DDK-free, so it runs on the host as it stands.
 *
 * What it holds: the form and the alias over every pair of facts; init;
 * claim from 0, from inside a held range and from the record's last
 * number; claim-down from its top, over a clamp, and across a gap;
 * release of a held, an unheld and an out-of-range number; held at each
 * word's edges; a bitmap filled whole, then handed numbers back low and
 * high, with the scan not wrapping to a lower number and claim-down not
 * wrapping to a higher one; and the two status decisions over the statuses
 * they name and the ones they must not. The two-controller and
 * collision cases model xHCI98's issue 20 on the record half alone: two
 * controllers share the driver-wide records, so a disable and a restart of
 * one never takes the other's number, and the alias's own record, taken
 * from HCD9 down, passes over the HCD<n> names another driver holds. The
 * link operations those hang on (the probe before a create, the create
 * itself, and the delete) live in rdcu_hcd_door.c, not in this DDK-free
 * unit, so the cases exercise the record and the two status decisions, not
 * those operations.
 *
 * C89, built by tests/run-host-tests.ps1.
 */

#include <stdio.h>
#include "../wdm/rdcu_dname.h"
#include "test_harness.h"

static ULONG Taken[XHCI_DNAME_WORDS];
/* The alias's own record, held beside the door's as rdcu_hcd_door.c holds
 * hcdAliasTaken beside hcdNameTaken. */
static ULONG Alias[XHCI_DNAME_WORDS];

static void Fresh(void)
{
    XhciDnameInit(Taken);
}

/* What the record holds at n, read through the unit's own question. */
static ULONG Held(ULONG n)
{
    return XhciDnameHeld(Taken, n);
}

static void test_form_alias(void)
{
    CHECK_EQ(XhciDnameForm(0), XHCI_DNAME_FORM_HCD,
             "98 SE and ME take HCD<n>");
    CHECK_EQ(XhciDnameForm(1), XHCI_DNAME_FORM_PROJECT,
             "every NT target takes RDCUXHC<k>");
    CHECK_EQ(XhciDnameForm(2), XHCI_DNAME_FORM_PROJECT,
             "any non-zero is NT");

    CHECK(XhciDnameAlias(1, 0) != 0,
          "2000, XP and XP x64 get the alias");
    CHECK_EQ(XhciDnameAlias(0, 0), 0, "98 SE and ME do not");
    CHECK_EQ(XhciDnameAlias(1, 1), 0, "Vista and later do not");
    CHECK_EQ(XhciDnameAlias(0, 1), 0, "nor any non-NT");
    CHECK(XhciDnameAlias(2, 0) != 0, "any non-zero is NT here too");
}

static void test_init(void)
{
    ULONG i;

    Taken[0] = 0xFFFFFFFFUL;
    Taken[1] = 0xFFFFFFFFUL;
    XhciDnameInit(Taken);
    CHECK_EQ(Taken[0], 0, "the first word cleared");
    CHECK_EQ(Taken[1], 0, "the second word cleared");
    for (i = 0; i < XHCI_DNAME_MAX; i++) {
        CHECK_EQ(Held(i), 0, "every number is free");
    }
}

static void test_claim(void)
{
    ULONG n;
    ULONG i;

    Fresh();
    CHECK_EQ(XhciDnameClaim(Taken, 0), 0, "the first number");
    CHECK_EQ(Held(0), 1, "and it is held");
    CHECK_EQ(XhciDnameClaim(Taken, 0), 1, "the scan moves on");
    CHECK_EQ(XhciDnameClaim(Taken, 0), 2, "and on");
    CHECK_EQ(Held(1), 1, "the second is held");
    CHECK_EQ(Held(2), 1, "the third too");
    CHECK_EQ(Held(3), 0, "the fourth is free");
    CHECK_EQ(XhciDnameClaim(Taken, 10), 10, "from a free number");
    CHECK_EQ(Held(10), 1, "held");
    CHECK_EQ(Held(9), 0, "the one before it untouched");
    CHECK_EQ(XhciDnameClaim(Taken, 3), 3, "a gap is taken");

    /* the last number, then none */
    Fresh();
    CHECK_EQ(XhciDnameClaim(Taken, XHCI_DNAME_MAX - 1),
             XHCI_DNAME_MAX - 1, "the record's last number");
    CHECK_EQ(XhciDnameClaim(Taken, XHCI_DNAME_MAX - 1), XHCI_DNAME_MAX,
             "no number left from there");
    CHECK_EQ(XhciDnameClaim(Taken, 0), 0, "but the scan starts over");
    CHECK_EQ(XhciDnameClaim(Taken, XHCI_DNAME_MAX), XHCI_DNAME_MAX,
             "a from past the record");
    CHECK_EQ(XhciDnameClaim(Taken, 100), XHCI_DNAME_MAX,
             "far past it");

    /* each word's edges: 0, 31, 32 and 63 are four different bits */
    Fresh();
    for (i = 0; i < 32; i++) {
        n = XhciDnameClaim(Taken, 0);
        CHECK_EQ(n, i, "the lowest free number, in order");
    }
    CHECK_EQ(Held(31), 1, "the first word's last bit");
    CHECK_EQ(Taken[0], 0xFFFFFFFFUL, "the first word is full");
    CHECK_EQ(Taken[1], 0, "and the second untouched");
    n = XhciDnameClaim(Taken, 0);
    CHECK_EQ(n, 32, "the second word's first bit");
    CHECK_EQ(Taken[1], 1, "set in the second word");

    /* a from above a free number does not wrap down to it */
    Fresh();
    for (i = 0; i < XHCI_DNAME_MAX; i++) {
        (void)XhciDnameClaim(Taken, 0);
    }
    XhciDnameRelease(Taken, 5);
    CHECK_EQ(XhciDnameClaim(Taken, 10), XHCI_DNAME_MAX,
             "no wrap to a number below the from");
    CHECK_EQ(XhciDnameClaim(Taken, 0), 5, "but the scan from 0 finds it");
}

static void test_claim_down(void)
{
    ULONG i;

    Fresh();
    CHECK_EQ(XhciDnameClaimDown(Taken, 9), 9, "the top asked for");
    CHECK_EQ(Held(9), 1, "held");
    CHECK_EQ(XhciDnameClaimDown(Taken, 9), 8, "then the one below");
    CHECK_EQ(XhciDnameClaimDown(Taken, 0), 0, "the lowest");

    /* a top past the record starts at its last number */
    Fresh();
    CHECK_EQ(XhciDnameClaimDown(Taken, XHCI_DNAME_MAX),
             XHCI_DNAME_MAX - 1, "a top of 64 is 63");
    CHECK_EQ(XhciDnameClaimDown(Taken, 100), XHCI_DNAME_MAX - 2, "then 62");
    CHECK_EQ(XhciDnameClaimDown(Taken, 0xFFFFFFFFUL), XHCI_DNAME_MAX - 3,
             "and the largest top too");

    /* a gap below the top is taken before the top is asked again */
    Fresh();
    CHECK_EQ(XhciDnameClaimDown(Taken, 10), 10, "10");
    CHECK_EQ(XhciDnameClaimDown(Taken, 8), 8, "8");
    CHECK_EQ(XhciDnameClaimDown(Taken, 6), 6, "6");
    XhciDnameRelease(Taken, 8);
    CHECK_EQ(XhciDnameClaimDown(Taken, 9), 9, "the free top");
    CHECK_EQ(XhciDnameClaimDown(Taken, 9), 8, "then the released gap");
    CHECK_EQ(XhciDnameClaimDown(Taken, 7), 7, "and below it");

    /* a top whose numbers are all held, and the highest number held */
    Fresh();
    for (i = 0; i <= 5; i++) {
        CHECK_EQ(XhciDnameClaimDown(Taken, 5), 5 - i, "5 down to 0");
    }
    CHECK_EQ(XhciDnameClaimDown(Taken, 5), XHCI_DNAME_MAX,
             "none left at or below the top");
    CHECK_EQ(XhciDnameClaimDown(Taken, XHCI_DNAME_MAX),
             XHCI_DNAME_MAX - 1, "a top past the record starts at its last");

    Fresh();
    CHECK_EQ(XhciDnameClaimDown(Taken, XHCI_DNAME_MAX - 1),
             XHCI_DNAME_MAX - 1, "the last number");
    CHECK_EQ(XhciDnameClaimDown(Taken, XHCI_DNAME_MAX - 1), XHCI_DNAME_MAX - 2,
             "then the one below");
}

static void test_release(void)
{
    ULONG i;

    Fresh();
    CHECK_EQ(XhciDnameClaim(Taken, 5), 5, "5");
    CHECK_EQ(Held(5), 1, "held");
    XhciDnameRelease(Taken, 5);
    CHECK_EQ(Held(5), 0, "given back");
    CHECK_EQ(XhciDnameClaim(Taken, 5), 5, "and taken again");

    /* a number not held is left as it is */
    Fresh();
    CHECK_EQ(XhciDnameClaim(Taken, 3), 3, "3");
    XhciDnameRelease(Taken, 7);
    CHECK_EQ(Held(3), 1, "3 is still held");
    CHECK_EQ(Held(7), 0, "7 is still free");
    CHECK_EQ(XhciDnameClaim(Taken, 0), 0, "0 is still free");

    /* only its own bit goes */
    Fresh();
    (void)XhciDnameClaim(Taken, 31);
    (void)XhciDnameClaim(Taken, 32);
    XhciDnameRelease(Taken, 31);
    CHECK_EQ(Held(31), 0, "the first word's last bit is clear");
    CHECK_EQ(Held(32), 1, "the second word's first bit stays");
    CHECK_EQ(Taken[1], 1, "and the second word is as it was");

    /* out of range: ignored, and no bit of another number is cleared */
    Taken[0] = 0xFFFFFFFFUL;
    Taken[1] = 0xFFFFFFFFUL;
    XhciDnameRelease(Taken, XHCI_DNAME_MAX);
    XhciDnameRelease(Taken, 100);
    XhciDnameRelease(Taken, 0xFFFFFFFFUL);
    CHECK_EQ(Taken[0], 0xFFFFFFFFUL, "the first word untouched");
    CHECK_EQ(Taken[1], 0xFFFFFFFFUL, "the second untouched");
    for (i = 0; i < XHCI_DNAME_MAX; i++) {
        CHECK_EQ(Held(i), 1, "and every number still held");
    }
}

static void test_held(void)
{
    ULONG i;

    Fresh();
    (void)XhciDnameClaim(Taken, 0);
    (void)XhciDnameClaim(Taken, 7);
    (void)XhciDnameClaim(Taken, 31);
    (void)XhciDnameClaim(Taken, 32);
    (void)XhciDnameClaim(Taken, 63);
    for (i = 0; i < XHCI_DNAME_MAX; i++) {
        CHECK_EQ(Held(i), (i == 0 || i == 7 || i == 31 || i == 32 ||
                           i == 63) ? 1UL : 0UL,
                 "only the claimed numbers are held");
    }
    CHECK_EQ(Held(31), 1, "the first word's last bit");
    CHECK_EQ(Held(32), 1, "the second word's first bit");
    CHECK_EQ(Held(63), 1, "the second word's last bit");
    CHECK_EQ(Held(XHCI_DNAME_MAX), 0, "past the record");
    CHECK_EQ(Held(100), 0, "far past it");
    CHECK_EQ(Held(0xFFFFFFFFUL), 0, "and the largest asks nothing");
}

static void test_full_and_wrap(void)
{
    ULONG i;
    ULONG n;

    /* every number, in order, then none */
    Fresh();
    for (i = 0; i < XHCI_DNAME_MAX; i++) {
        CHECK_EQ(XhciDnameClaim(Taken, 0), i, "the full bitmap, in order");
        CHECK_EQ(Held(i), 1, "and each held");
    }
    CHECK_EQ(Taken[0], 0xFFFFFFFFUL, "the first word full");
    CHECK_EQ(Taken[1], 0xFFFFFFFFUL, "the second word full");
    CHECK_EQ(XhciDnameClaim(Taken, 0), XHCI_DNAME_MAX, "nothing left");
    CHECK_EQ(XhciDnameClaimDown(Taken, XHCI_DNAME_MAX - 1), XHCI_DNAME_MAX,
             "nothing left downward either");

    /* handed back at both ends: claim finds the low one, then wraps up */
    XhciDnameRelease(Taken, 0);
    XhciDnameRelease(Taken, XHCI_DNAME_MAX - 1);
    CHECK_EQ(XhciDnameClaim(Taken, 0), 0, "the lowest free number");
    n = XhciDnameClaim(Taken, 0);
    CHECK_EQ(n, XHCI_DNAME_MAX - 1, "then the scan passes the held middle");
    CHECK_EQ(XhciDnameClaim(Taken, 0), XHCI_DNAME_MAX, "and none is left");

    /* claim-down finds the high one first and does not wrap up */
    XhciDnameRelease(Taken, XHCI_DNAME_MAX - 1);
    XhciDnameRelease(Taken, 32);
    CHECK_EQ(XhciDnameClaimDown(Taken, 63), XHCI_DNAME_MAX - 1,
             "the highest free at or below the top");
    CHECK_EQ(XhciDnameClaimDown(Taken, 63), 32, "then the next");
    CHECK_EQ(XhciDnameClaimDown(Taken, 31), XHCI_DNAME_MAX,
             "and no wrap to a number above the top");

    /* a single released bit just below a word's edge */
    XhciDnameRelease(Taken, 31);
    CHECK_EQ(XhciDnameClaimDown(Taken, 31), 31, "the edge bit is found");
    XhciDnameRelease(Taken, 32);
    CHECK_EQ(XhciDnameClaim(Taken, 31), 32, "and over it");
}

static void test_status(void)
{
    CHECK(XhciDnameProbeFree(XHCI_DNAME_ST_NAME_NOT_FOUND) != 0,
          "the name not found: it is free");
    CHECK(XhciDnameProbeFree(XHCI_DNAME_ST_PATH_NOT_FOUND) != 0,
          "a directory on its path not found: free");
    CHECK_EQ(XhciDnameProbeFree(XHCI_DNAME_ST_SUCCESS), 0,
             "success: something is there");
    CHECK_EQ(XhciDnameProbeFree(0xC0000022UL), 0,
             "a sharing or access refusal holds it");
    CHECK_EQ(XhciDnameProbeFree(0xC000010AUL), 0,
             "a device going holds it");
    CHECK_EQ(XhciDnameProbeFree(0xFFFFFFFFUL), 0, "any other failure");
    CHECK_EQ(XhciDnameProbeFree(0), 0, "success, spelt 0");

    CHECK(XhciDnameDeleteReleases(XHCI_DNAME_ST_SUCCESS) != 0,
          "a delete that succeeded gives the number back");
    CHECK(XhciDnameDeleteReleases(XHCI_DNAME_ST_NAME_NOT_FOUND) != 0,
          "a name already gone does too");
    CHECK_EQ(XhciDnameDeleteReleases(XHCI_DNAME_ST_PATH_NOT_FOUND), 0,
             "a directory gone is not the name's delete");
    CHECK_EQ(XhciDnameDeleteReleases(0xC0000022UL), 0,
             "a refused delete keeps the number");
    CHECK_EQ(XhciDnameDeleteReleases(0xFFFFFFFFUL), 0, "any other failure");
    CHECK_EQ(XhciDnameDeleteReleases(0), 1, "success, spelt 0");
}

/* xHCI98's issue 20, modelled on the record half: two controllers of one
 * driver take their numbers from one record each. The link operations
 * rdcu_hcd_door.c makes around the record (the probe, the create, the
 * delete) are not here, so what runs is the record and the delete's status
 * decision: a disable whose delete succeeded gives the numbers back, one
 * whose delete was refused keeps them, and a stop and restart of one
 * controller re-takes its own numbers, never the other's. */
static void test_two_controllers(void)
{
    XhciDnameInit(Taken);
    XhciDnameInit(Alias);

    /* Controller A starts: door 0, alias 9 from the top. */
    CHECK_EQ(XhciDnameClaim(Taken, 0), 0, "A's door is 0");
    CHECK_EQ(XhciDnameClaimDown(Alias, XHCI_DNAME_ALIAS_TOP), 9, "A's alias is 9");
    /* Controller B starts beside it: the record is shared, so B takes the
     * next number, never A's. */
    CHECK_EQ(XhciDnameClaim(Taken, 0), 1, "B's door is 1, not A's 0");
    CHECK_EQ(XhciDnameClaimDown(Alias, XHCI_DNAME_ALIAS_TOP), 8,
             "B's alias is 8, not A's 9");

    /* B is disabled and its delete is refused: the number is not given back,
     * so a later start never collides with B's still-present name. */
    CHECK_EQ(XhciDnameDeleteReleases(0xC0000022UL), 0,
             "a refused delete keeps the number");
    CHECK_EQ(Held(1), 1, "B's door stays held while its delete is refused");
    CHECK_EQ(XhciDnameHeld(Alias, 8), 1, "B's alias too");

    /* B is disabled and its delete succeeds: B's numbers go back; A's stay. */
    CHECK(XhciDnameDeleteReleases(XHCI_DNAME_ST_SUCCESS) != 0,
          "a delete that succeeded releases the number");
    XhciDnameRelease(Taken, 1);
    XhciDnameRelease(Alias, 8);
    CHECK_EQ(Held(0), 1, "A's door still held while B is gone");
    CHECK_EQ(XhciDnameHeld(Alias, 9), 1, "A's alias still held");
    CHECK_EQ(Held(1), 0, "B's door is free again");
    CHECK_EQ(XhciDnameHeld(Alias, 8), 0, "B's alias is free again");

    /* A is stopped and restarted (a disable is a stop, its re-enable a
     * start): its own numbers were never lost, so it takes them again, and
     * never B's freed ones. */
    CHECK(XhciDnameDeleteReleases(XHCI_DNAME_ST_SUCCESS) != 0,
          "A's stop's delete succeeded");
    XhciDnameRelease(Taken, 0);
    XhciDnameRelease(Alias, 9);
    CHECK_EQ(XhciDnameClaim(Taken, 0), 0, "A's restart takes its own door 0");
    CHECK_EQ(XhciDnameClaimDown(Alias, XHCI_DNAME_ALIAS_TOP), 9,
             "and its own alias 9");

    /* A third controller C starts after both: it takes B's freed numbers. */
    CHECK_EQ(XhciDnameClaim(Taken, 0), 1, "C's door is B's freed 1");
    CHECK_EQ(XhciDnameClaimDown(Alias, XHCI_DNAME_ALIAS_TOP), 8,
             "C's alias is B's freed 8");
}

/* A collision on the alias's HCD name another driver holds: the alias walks
 * from HCD9 down and passes over a name the probe answers "something is
 * there" for, as issue 20's fix reads. The probe and the create themselves
 * live in rdcu_hcd_door.c, not in this DDK-free unit, so the case models the
 * decision they hang on, XhciDnameProbeFree, composed with the alias record:
 * the other driver's HCD0..4 are held apart from this record, and a
 * candidate the probe reports as held is passed over without a claim. */
static ULONG ProbeHcd(ULONG m)
{
    /* Windows' own EHCI holds HCD0 to HCD4: a probe of those names answers
     * "something is there"; one of a free name answers "nothing there" (a
     * name this driver's own record holds is answered by the record in the
     * walk below, not by the probe). */
    if (m <= 4) {
        return XHCI_DNAME_ST_SUCCESS;
    }
    return XHCI_DNAME_ST_NAME_NOT_FOUND;
}

static ULONG ClaimAlias(ULONG top)
{
    /* The alias's walk, on its record half: from the top down, pass over a
     * number this driver holds and one another driver holds (the probe says
     * not free), and claim the first free number. */
    ULONG m;
    for (m = top + 1; m > 0; ) {
        m--;
        if (XhciDnameHeld(Alias, m)) {
            continue;
        }
        if (!XhciDnameProbeFree(ProbeHcd(m))) {
            continue;
        }
        return XhciDnameClaimDown(Alias, m);
    }
    return XHCI_DNAME_MAX;
}

static void test_collision(void)
{
    XhciDnameInit(Alias);
    /* Five controllers of this driver take aliases 9 down to 5, the other
     * driver's HCD0..4 never entering this record. */
    CHECK_EQ(ClaimAlias(XHCI_DNAME_ALIAS_TOP), 9, "the first alias is 9");
    CHECK_EQ(ClaimAlias(XHCI_DNAME_ALIAS_TOP), 8, "then 8");
    CHECK_EQ(ClaimAlias(XHCI_DNAME_ALIAS_TOP), 7, "then 7");
    CHECK_EQ(ClaimAlias(XHCI_DNAME_ALIAS_TOP), 6, "then 6");
    CHECK_EQ(ClaimAlias(XHCI_DNAME_ALIAS_TOP), 5, "then 5");
    /* The sixth finds 9..5 held by this driver and 4..0 held by the other
     * driver's probe, so it takes no alias rather than colliding. */
    CHECK_EQ(ClaimAlias(XHCI_DNAME_ALIAS_TOP), XHCI_DNAME_MAX,
             "and stops at the other driver's HCD0..4 rather than colliding");
    CHECK_EQ(XhciDnameHeld(Alias, 9), 1, "this driver's HCD9 is held");
    CHECK_EQ(XhciDnameHeld(Alias, 4), 0, "the other driver's HCD4 is not this driver's");
    CHECK_EQ(XhciDnameHeld(Alias, 0), 0, "its HCD0 too");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_form_alias();
    test_init();
    test_claim();
    test_claim_down();
    test_release();
    test_held();
    test_full_and_wrap();
    test_status();
    test_two_controllers();
    test_collision();
    printf("test_dname: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
