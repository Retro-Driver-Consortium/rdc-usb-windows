/*
 * rdcu_ledger.h - the boot ledger of the DMA memory rdcuxhci.sys's
 * controllers could name, its pure half (design record 0001, section 6.6;
 * roadmap question 310). rdcu_hcd_dma.c keeps the ledger with it, under its
 * locks; tests/host/test_ledger.c reads it here.
 *
 * The cap (XHCI_STAGE_LEDGER_CAP, 64 MiB) is for the boot. A charge is live
 * while its allocation is, kept once an unproven stop keeps it, and returned
 * only when the allocation is freed. The image that keeps memory stays
 * loaded with it, but Windows 98 SE and ME may load a new image for a later
 * start, and two images could in principle serve controllers at once. So
 * the boot has one ledger, RDCU_LEDGER_BOOT, the live and kept bytes of
 * every image, which every image joins while it holds anything and charges
 * against; each image also keeps its own share (RDCU_LEDGER), so that it
 * knows when it holds nothing and can leave, and so that what it charged
 * before it joined is carried into the boot's ledger when it joins.
 *
 * An image admits no charge until it has joined the boot ledger
 * (RdcuLedgerRefuses): a charge against anything else could not be counted
 * by another image. Its private ledger, of the same layout, only holds what
 * an image not joined could still hold.
 *
 * The boot ledger's layout only grows: Size and Kept stay its first two
 * ULONGs, and one smaller than this layout is not joined.
 *
 * Pure: no kernel call, no lock taken; every function is called with the
 * caller's locks held (rdcu_hcd_dma.c: the image's ledger lock, then the
 * boot ledger's own) or, in the host suite, with none. C89. IRQL: any.
 */

#ifndef RDCU_LEDGER_H
#define RDCU_LEDGER_H

#include "xhci_stage.h"

/* One image's share. Every amount is in bytes of whole pages. */
typedef struct _RDCU_LEDGER {
    ULONG Live;     /* charges of allocations this image holds          */
    ULONG Kept;     /* charges this image's unproven stops kept         */
} RDCU_LEDGER;

/* The boot's ledger. */
typedef struct _RDCU_LEDGER_BOOT {
    ULONG Size;     /* sizeof(RDCU_LEDGER_BOOT) of the image that made it */
    ULONG Kept;     /* every image's kept charges                        */
    ULONG Live;     /* every joined image's live charges                 */
    ULONG Users;    /* images joined                                     */
    ULONG Gone;     /* left by its last image with nothing kept: being
                     * deleted, not to be joined                         */
} RDCU_LEDGER_BOOT;

/* a + b, held at 0xFFFFFFFF, which no charge fits beside. IRQL: any. No
 * lock. */
static ULONG RdcuLedgerAdd(ULONG a, ULONG b)
{
    return (a > 0xFFFFFFFFUL - b) ? 0xFFFFFFFFUL : a + b;
}

/* a - b, held at 0. IRQL: any. No lock. */
static ULONG RdcuLedgerSub(ULONG a, ULONG b)
{
    return (a >= b) ? a - b : 0UL;
}

/* A boot ledger made: its layout's size, nothing in it. Also an image's
 * private ledger. IRQL: any. No lock: not yet reachable. */
static VOID RdcuLedgerBootInit(RDCU_LEDGER_BOOT *boot)
{
    boot->Size = sizeof(RDCU_LEDGER_BOOT);
    boot->Kept = 0;
    boot->Live = 0;
    boot->Users = 0;
    boot->Gone = 0;
}

/* Whether a boot ledger found is of a layout this image can join: this
 * one's or a larger one. IRQL: any. No lock (Size is never written after
 * the ledger is made). */
static ULONG RdcuLedgerBootUsable(const RDCU_LEDGER_BOOT *found)
{
    return (found != NULL && found->Size >= sizeof(RDCU_LEDGER_BOOT))
               ? 1UL
               : 0UL;
}

/* This image joins the boot ledger, carrying in what it holds: 1, joined;
 * 0, the ledger is being deleted and is not joined. IRQL: any. The boot
 * ledger's lock held. */
static ULONG RdcuLedgerJoin(RDCU_LEDGER_BOOT *boot, const RDCU_LEDGER *own)
{
    if (boot->Gone) {
        return 0;
    }
    boot->Live = RdcuLedgerAdd(boot->Live, own->Live);
    boot->Kept = RdcuLedgerAdd(boot->Kept, own->Kept);
    boot->Users++;
    return 1;
}

/* Whether this image holds nothing and may leave. IRQL: any. The image's
 * lock held. */
static ULONG RdcuLedgerIdle(const RDCU_LEDGER *own)
{
    return (own->Live == 0 && own->Kept == 0) ? 1UL : 0UL;
}

/* This image, holding nothing, leaves the boot ledger: 1 when it was the
 * last and nothing is kept, the ledger then marked gone for its deletion;
 * 0 otherwise. IRQL: any. The boot ledger's lock held. */
static ULONG RdcuLedgerLeave(RDCU_LEDGER_BOOT *boot)
{
    boot->Users = RdcuLedgerSub(boot->Users, 1UL);
    if (boot->Users == 0 && boot->Kept == 0) {
        boot->Live = 0;
        boot->Gone = 1;
        return 1;
    }
    return 0;
}

/* Whether this image admits no new charge: not joined to the boot ledger
 * (`joined` 0), whatever kept that (a ledger it cannot read, `blind`, or
 * one it could not find or make). IRQL: any. The image's lock held. */
static ULONG RdcuLedgerRefuses(ULONG blind, ULONG joined)
{
    return (blind || !joined) ? 1UL : 0UL;
}

/* `bytes` (whole pages) charged live, to the boot ledger (or the private
 * one) and to this image's share, when they fit under `cap` beside every
 * live and kept byte it holds: 1, charged; 0, nothing charged. IRQL: any.
 * The locks held. */
static ULONG RdcuLedgerCharge(RDCU_LEDGER_BOOT *boot, RDCU_LEDGER *own,
                              ULONG bytes, ULONG cap)
{
    if (bytes == 0 ||
        !XhciStageLedgerFits(boot->Live, boot->Kept, bytes, cap)) {
        return 0;
    }
    boot->Live += bytes;
    own->Live = RdcuLedgerAdd(own->Live, bytes);
    return 1;
}

/* A live charge given back with its allocation. IRQL: any. The locks
 * held. */
static VOID RdcuLedgerReturn(RDCU_LEDGER_BOOT *boot, RDCU_LEDGER *own,
                             ULONG bytes)
{
    boot->Live = RdcuLedgerSub(boot->Live, bytes);
    own->Live = RdcuLedgerSub(own->Live, bytes);
}

/* A live charge turned kept: 1 when it is this image's first kept charge,
 * 0 otherwise. IRQL: any. The locks held. */
static ULONG RdcuLedgerKeep(RDCU_LEDGER_BOOT *boot, RDCU_LEDGER *own,
                            ULONG bytes)
{
    ULONG first;

    boot->Live = RdcuLedgerSub(boot->Live, bytes);
    boot->Kept = RdcuLedgerAdd(boot->Kept, bytes);
    own->Live = RdcuLedgerSub(own->Live, bytes);
    first = (own->Kept == 0) ? 1UL : 0UL;
    own->Kept = RdcuLedgerAdd(own->Kept, bytes);
    return first;
}

#endif /* RDCU_LEDGER_H */
