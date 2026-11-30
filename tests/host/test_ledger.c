/*
 * test_ledger.c - the boot ledger of rdcuxhci.sys's DMA memory, its pure
 * half (src/wdm/rdcu_ledger.h; design record 0001, section 6.6; roadmap
 * question 310): the 64 MiB cap counted for the boot across the lifetimes
 * of driver images, with unproven stops between them, as Windows 98 SE and
 * ME may load a new image for a later start, and across images that serve
 * controllers at the same time. The images and the boot ledger are
 * modelled here as rdcu_hcd_dma.c keeps them: an image joins the boot
 * ledger at its first start (found, or made), charges against it, leaves it
 * when it holds nothing, and the last image to leave with nothing kept
 * deletes it; an image admits nothing until it has joined, tries again at
 * each start, charge and keep, and looks again when its make meets the
 * name another image has just taken. A test of
 * this repository's own, not one of xHCI98's.
 *
 * C89, built by tests/run-host-tests.ps1 with the core's xhci_stage.c.
 */

#include <stdio.h>
#include "../wdm/rdcu_ledger.h"
#include "test_harness.h"

#define PAGE            0x1000UL
#define MIB             0x100000UL
#define CAP             XHCI_STAGE_LEDGER_CAP

/* The boot: whether the named ledger exists, whether it can be read,
 * whether a make fails, and how many looks still miss a ledger another
 * image makes between this image's look and its make (the race whose make
 * meets the name taken). */
typedef struct _BOOT {
    ULONG Exists;
    ULONG Unreadable;
    ULONG MakeFails;
    ULONG RaceLooks;
    ULONG Makes;
    RDCU_LEDGER_BOOT L;
} BOOT;

/* The test's boot, for the charge's join. */
static struct _BOOT *theBoot;

/* One image: hcd_dma.c's statics. */
typedef struct _IMAGE {
    RDCU_LEDGER Own;
    RDCU_LEDGER_BOOT Private;
    RDCU_LEDGER_BOOT *Joined;
    ULONG Blind;
} IMAGE;

/* DriverEntry, HcdDmaLedgerInit. */
static void image_load(IMAGE *im)
{
    im->Own.Live = 0;
    im->Own.Kept = 0;
    RdcuLedgerBootInit(&im->Private);
    im->Joined = NULL;
    im->Blind = 0;
}

/* hcdLedgerJoinRec. */
static ULONG join_rec(IMAGE *im, RDCU_LEDGER_BOOT *rec)
{
    if (!RdcuLedgerJoin(rec, &im->Own)) {
        return 0;
    }
    im->Joined = rec;
    RdcuLedgerBootInit(&im->Private);
    return 1;
}

/* hcdLedgerJoin: a look, then a make when nothing answers; a make that
 * meets the name taken looks once more. */
static void image_join(IMAGE *im, BOOT *b)
{
    ULONG pass;
    ULONG raced;

    if (im->Joined != NULL) {
        return;
    }
    im->Blind = 0;
    for (pass = 0; pass < 2; pass++) {
        raced = (b->Exists && b->RaceLooks > 0) ? 1UL : 0UL;
        if (raced) {
            b->RaceLooks--;
        }
        if (b->Exists && !raced) {
            if (b->Unreadable || !RdcuLedgerBootUsable(&b->L)) {
                im->Blind = 1;
            } else {
                (void)join_rec(im, &b->L);
            }
            return; /* joined, blind, or gone: no make */
        }
        if (b->Exists) {
            continue; /* the make meets the name taken: look again */
        }
        if (b->MakeFails) {
            return;
        }
        RdcuLedgerBootInit(&b->L);
        b->Exists = 1;
        b->Makes++;
        (void)join_rec(im, &b->L);
        return;
    }
}

/* hcdLedgerQuit. */
static void image_quit(IMAGE *im, BOOT *b)
{
    if (im->Joined != NULL && RdcuLedgerIdle(&im->Own)) {
        if (RdcuLedgerLeave(im->Joined)) {
            b->Exists = 0;
        }
        im->Joined = NULL;
        RdcuLedgerBootInit(&im->Private);
    }
}

static RDCU_LEDGER_BOOT *cur(IMAGE *im)
{
    return (im->Joined != NULL) ? im->Joined : &im->Private;
}

/* hcdLedgerCharge: an image not joined tries to join first. */
static ULONG charge(IMAGE *im, ULONG bytes)
{
    if (im->Joined == NULL && theBoot != NULL) {
        image_join(im, theBoot);
    }
    if (RdcuLedgerRefuses(im->Blind, im->Joined != NULL)) {
        return 0;
    }
    return RdcuLedgerCharge(cur(im), &im->Own, bytes, CAP);
}

/* hcdLedgerReturn. */
static void give_back(IMAGE *im, ULONG bytes)
{
    RdcuLedgerReturn(cur(im), &im->Own, bytes);
}

/* hcdLedgerKeep: the boot ledger looked for or made again when not
 * joined. */
static ULONG keep(IMAGE *im, BOOT *b, ULONG bytes)
{
    ULONG first;

    first = RdcuLedgerKeep(cur(im), &im->Own, bytes);
    if (im->Joined == NULL) {
        image_join(im, b);
    }
    return first;
}

static void boot_new(BOOT *b)
{
    b->Exists = 0;
    b->Unreadable = 0;
    b->MakeFails = 0;
    b->RaceLooks = 0;
    b->Makes = 0;
    RdcuLedgerBootInit(&b->L);
    theBoot = b;
}

/* A start and a proven stop: the boot ledger made at the start, deleted at
 * the stop, so the image unloads as before. */
static void test_proven(void)
{
    IMAGE im;
    BOOT b;

    boot_new(&b);
    image_load(&im);
    image_join(&im, &b);
    CHECK(b.Exists, "the boot ledger made at the first start");
    CHECK(im.Joined == &b.L, "and joined");
    CHECK_EQ(b.L.Users, 1, "one image");
    CHECK(!charge(&im, 0), "a charge of nothing refused");
    CHECK(charge(&im, 0x66000UL), "a start's blocks charged");
    CHECK_EQ(b.L.Live, 0x66000UL, "the boot's live");
    CHECK_EQ(im.Own.Live, 0x66000UL, "the image's share");
    image_quit(&im, &b);
    CHECK(im.Joined == &b.L, "not left while it holds anything");
    give_back(&im, 0x66000UL);
    CHECK_EQ(b.L.Live, 0, "returned at the proven stop");
    image_quit(&im, &b);
    CHECK(!b.Exists, "the last image out with nothing kept deletes it");
    CHECK(im.Joined == NULL, "left");
    CHECK(charge(&im, CAP), "the cap exactly, the next start");
    CHECK(!charge(&im, PAGE), "a page past it refused");
    give_back(&im, CAP + PAGE);
    CHECK_EQ(im.Own.Live, 0, "a return past live holds at 0");
}

/* The 98 SE reading of wt/dmakeep: 0x2A2 pages made, 0x2C freed while the
 * devices were dropped, 0x276 kept by the unproven stop; the next start in
 * a new image. */
static void test_two_images(void)
{
    IMAGE one;
    IMAGE two;
    BOOT b;

    boot_new(&b);
    image_load(&one);
    image_join(&one, &b);
    CHECK(charge(&one, 0x2A2000UL), "image 1: its start's blocks");
    give_back(&one, 0x2C000UL);
    CHECK_EQ(keep(&one, &b, 0x200000UL), 1UL, "image 1: its first keep");
    CHECK_EQ(keep(&one, &b, 0x76000UL), 0UL, "and its second");
    image_quit(&one, &b);
    CHECK(b.Exists, "the boot ledger stays with memory kept");
    CHECK_EQ(b.L.Kept, 0x276000UL, "every keep of image 1");
    CHECK_EQ(b.L.Live, 0, "nothing live");

    image_load(&two);
    image_join(&two, &b);
    CHECK(two.Joined == &b.L, "image 2 joins the boot ledger");
    CHECK_EQ(b.L.Users, 2, "image 1 never left");
    CHECK(charge(&two, CAP - 0x276000UL), "image 2: what is left of the cap");
    CHECK(!charge(&two, PAGE), "image 2: a page past the boot's cap refused");
    give_back(&two, CAP - 0x276000UL);
    image_quit(&two, &b);
    CHECK(b.Exists, "image 2 left, the ledger kept for image 1's memory");
    CHECK_EQ(b.L.Users, 1, "image 1 still joined");
    CHECK_EQ(b.L.Kept, 0x276000UL, "a proven stop of image 2 changes no kept byte");
}

/* Two images serving controllers at once: admission reads the boot's live
 * and kept bytes, so neither can pass the cap beside the other, and each
 * keep adds to the boot's kept bytes, never writing over the other's. */
static void test_overlap(void)
{
    IMAGE a;
    IMAGE bb;
    IMAGE c;
    BOOT b;

    boot_new(&b);
    image_load(&a);
    image_load(&bb);
    image_join(&a, &b);
    image_join(&bb, &b);
    CHECK_EQ(b.L.Users, 2, "both joined");
    CHECK(charge(&a, 40UL * MIB), "image A: 40 MiB");
    CHECK(!charge(&bb, 30UL * MIB), "image B: 30 MiB more refused beside A's");
    CHECK(charge(&bb, 24UL * MIB), "image B: the 24 MiB left");
    CHECK(!charge(&a, PAGE), "image A: nothing past the boot's cap");
    CHECK_EQ(b.L.Live, CAP, "the boot's live: both images'");
    (void)keep(&a, &b, 40UL * MIB);
    (void)keep(&bb, &b, 8UL * MIB);
    CHECK_EQ(b.L.Kept, 48UL * MIB, "both keeps counted, neither overwritten");
    CHECK_EQ(b.L.Live, 16UL * MIB, "B's rest live");
    give_back(&bb, 16UL * MIB);
    CHECK(charge(&a, 16UL * MIB), "A: what B gave back");
    CHECK(!charge(&bb, PAGE), "B: no more");
    give_back(&a, 16UL * MIB);
    image_quit(&a, &b);
    image_quit(&bb, &b);
    CHECK(b.Exists, "kept memory keeps the ledger");
    image_load(&c);
    image_join(&c, &b);
    CHECK(charge(&c, 16UL * MIB), "image C: the cap less both keeps");
    CHECK(!charge(&c, PAGE), "image C: no more");
}

/* Repeated unproven stops, each in a new image, each keeping a start of up
 * to four times 0x276 pages: the boot's kept bytes never pass the cap, and
 * a start is refused once the cap is reached. Each image on a private
 * ledger alone, as before the fix, passes it. */
static void test_repeated_stops(void)
{
    IMAGE im;
    BOOT b;
    ULONG chunk;
    ULONG round;
    ULONG kept;
    ULONG keptWithout;
    ULONG refused;
    ULONG n;

    chunk = 0x276000UL;
    boot_new(&b);
    kept = 0;
    keptWithout = 0;
    refused = 0;
    for (round = 0; round < 64; round++) {
        image_load(&im);
        image_join(&im, &b);
        n = 0;
        while (n < 4UL * chunk && charge(&im, chunk)) {
            n += chunk;
        }
        if (n == 0) {
            refused++;
            image_quit(&im, &b);
            continue;
        }
        (void)keep(&im, &b, n);
        image_quit(&im, &b);
        kept += n;
        CHECK(b.L.Kept <= CAP, "the boot's kept bytes within the cap");
        CHECK_EQ(b.L.Kept, kept, "the boot ledger carries every image's");
    }
    CHECK(refused > 0, "a start refused once the cap is reached");
    CHECK(kept <= CAP, "kept within the cap over 64 images");
    CHECK(CAP - kept < chunk, "the cap used up to the last start that fit");

    for (round = 0; round < 64; round++) {
        image_load(&im);
        n = 0;
        while (n < 4UL * chunk &&
               RdcuLedgerCharge(&im.Private, &im.Own, chunk, CAP)) {
            n += chunk;
        }
        keptWithout += n;
    }
    CHECK(keptWithout > CAP, "with private ledgers alone the boot passes the cap");
}

/* A boot ledger that cannot be read: nothing admitted. */
static void test_blind(void)
{
    IMAGE im;
    BOOT b;

    boot_new(&b);
    b.Exists = 1;
    b.Unreadable = 1;
    image_load(&im);
    image_join(&im, &b);
    CHECK(im.Blind, "blind");
    CHECK(im.Joined == NULL, "not joined");
    CHECK(!charge(&im, PAGE), "not even a page admitted");
    b.Unreadable = 0;
    b.L.Size = 8;
    image_load(&im);
    image_join(&im, &b);
    CHECK(im.Blind, "a smaller layout: blind too");
    CHECK(!charge(&im, PAGE), "nothing admitted");
    b.L.Size = sizeof(RDCU_LEDGER_BOOT);
    CHECK(charge(&im, PAGE), "readable again: joined at the charge, admitted");
    CHECK(!im.Blind, "no longer blind");
}

/* No boot ledger can be made: nothing is admitted, the image holding
 * nothing a later image could not count; the make succeeds at a later
 * charge and charges are admitted within the cap. */
static void test_make_fails(void)
{
    IMAGE im;
    IMAGE later;
    BOOT b;

    boot_new(&b);
    b.MakeFails = 1;
    image_load(&im);
    image_join(&im, &b);
    CHECK(im.Joined == NULL && !im.Blind, "not joined, not blind");
    CHECK(!charge(&im, 8UL * MIB), "nothing admitted while not joined");
    CHECK_EQ(im.Own.Live, 0, "nothing held privately");
    CHECK_EQ(im.Private.Live, 0, "the private ledger empty");
    b.MakeFails = 0;
    CHECK(charge(&im, 8UL * MIB), "made and joined at the next charge");
    CHECK(im.Joined == &b.L, "joined");
    (void)keep(&im, &b, 8UL * MIB);
    image_quit(&im, &b);
    image_load(&later);
    CHECK(charge(&later, CAP - 8UL * MIB), "a later image: the cap less the keep");
    CHECK(!charge(&later, PAGE), "not past it");
}

/* Two images look at once and find nothing; one makes the ledger, the
 * other's make meets the name taken, looks again and joins the same
 * ledger: both are held to one cap. */
static void test_collision(void)
{
    IMAGE a;
    IMAGE bb;
    BOOT b;

    boot_new(&b);
    image_load(&a);
    image_load(&bb);
    image_join(&a, &b);
    b.RaceLooks = 1;
    image_join(&bb, &b);
    CHECK_EQ(b.Makes, 1, "one ledger made");
    CHECK(bb.Joined == &b.L, "the collision's image joined it on its second look");
    CHECK_EQ(b.L.Users, 2, "both joined");
    CHECK(charge(&a, 40UL * MIB), "A: 40 MiB");
    CHECK(!charge(&bb, 40UL * MIB), "B: 40 MiB more refused");
    CHECK(charge(&bb, 24UL * MIB), "B: the rest");
    CHECK_EQ(b.L.Live, CAP, "one cap for both");
    boot_new(&b);
    b.Exists = 1;
    b.RaceLooks = 2;
    image_load(&a);
    image_join(&a, &b);
    CHECK(a.Joined == NULL, "two collisions: not joined");
    b.RaceLooks = 2;
    CHECK(!charge(&a, PAGE), "and nothing admitted");
    CHECK(charge(&a, PAGE), "joined at a later charge, admitted");
}

/* The boot ledger's own rules: a ledger marked gone is not joined; the
 * last image out deletes only with nothing kept; layouts by size; sums
 * held at their ends. */
static void test_rules(void)
{
    RDCU_LEDGER_BOOT r;
    RDCU_LEDGER own;

    own.Live = 0;
    own.Kept = 0;
    RdcuLedgerBootInit(&r);
    CHECK_EQ(sizeof(RDCU_LEDGER_BOOT), 20, "five ULONGs");
    CHECK_EQ(r.Size, sizeof(RDCU_LEDGER_BOOT), "its size");
    CHECK(RdcuLedgerJoin(&r, &own), "joined");
    CHECK(RdcuLedgerJoin(&r, &own), "joined by a second image");
    CHECK(!RdcuLedgerLeave(&r), "one image left: not deleted");
    CHECK(RdcuLedgerLeave(&r), "the last out with nothing kept: deleted");
    CHECK(r.Gone, "marked gone");
    CHECK(!RdcuLedgerJoin(&r, &own), "a gone ledger not joined");
    CHECK_EQ(r.Users, 0, "and no user counted");
    RdcuLedgerBootInit(&r);
    (void)RdcuLedgerJoin(&r, &own);
    r.Kept = PAGE;
    CHECK(!RdcuLedgerLeave(&r), "kept memory: not deleted by the last out");
    CHECK(!RdcuLedgerBootUsable(NULL), "no ledger: none to join");
    r.Size = 16;
    CHECK(!RdcuLedgerBootUsable(&r), "a smaller layout not joined");
    r.Size = 32;
    CHECK(RdcuLedgerBootUsable(&r), "a larger one joined");
    RdcuLedgerBootInit(&r);
    r.Kept = 0xFFFFF000UL;
    own.Kept = 0x2000UL;
    (void)RdcuLedgerJoin(&r, &own);
    CHECK_EQ(r.Kept, 0xFFFFFFFFUL, "kept held at all ones");
    RdcuLedgerBootInit(&r);
    own.Live = 3UL * PAGE;
    own.Kept = PAGE;
    (void)RdcuLedgerJoin(&r, &own);
    CHECK_EQ(r.Live, 3UL * PAGE, "a join carries the image's live bytes in");
    CHECK_EQ(r.Kept, PAGE, "and its kept ones");
    r.Kept = 0xFFFFFFFFUL;
    own.Live = 0;
    CHECK(!RdcuLedgerCharge(&r, &own, PAGE, CAP), "no charge beside it");
    CHECK_EQ(RdcuLedgerSub(1, 2), 0, "sub held");
    CHECK_EQ(RdcuLedgerAdd(0xFFFFFFFFUL, 1), 0xFFFFFFFFUL, "add held");
    CHECK(!RdcuLedgerRefuses(0, 1), "joined: admitted");
    CHECK(RdcuLedgerRefuses(1, 1), "blind: refused");
    CHECK(RdcuLedgerRefuses(0, 0), "not joined: refused, nothing kept or not");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_proven();
    test_two_images();
    test_overlap();
    test_repeated_stops();
    test_blind();
    test_make_fails();
    test_collision();
    test_rules();
    printf("test_ledger: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
