/* rdcu_inst_pdr.c - a 98/ME bridge's two copies as one transaction: the
 * port driver first and compared with its source, the INF only after it,
 * the previous pair kept aside under a marker until both new ones are in
 * place and written through, and put back from there when the pair does not
 * complete, by this run or by the next one (design record 0063, section 2).
 * See rdcu_inst_pdr.h. Pure C, no Windows header.
 *
 * Why a marker: the previous copies alone cannot tell a transaction that
 * stopped from one that completed and had not yet taken them away, and a
 * file's bytes cannot either, since the run that stopped may have had
 * another package than the run that finds it. The marker is made after
 * every previous file is aside, and sealed (a byte written into it and
 * written through) only once both new ones are in place and written
 * through: an unsealed marker means the Old copies are the pair to go back
 * to, a sealed one that the new pair stands and the copies are left to take
 * away. A deletion cannot be written through on its own, so no step's
 * answer rests on one having reached the disk: each is done again, or
 * found undone, by the next run.
 *
 * The INF is never published beside a port driver it did not come with:
 * it is taken away first and published last, both in the transaction and
 * when the pair is put back. */

#include <stddef.h>

#include "rdcu_inst_pdr.h"

static unsigned int pdr_bit(int which)
{
    return 1U << (unsigned int)which;
}

/* A name taken away so that its going is written through: renamed to an
 * Out name in its folder, which is written through, and that deleted; a
 * deletion alone is not written through, and one lost would bring the
 * file back. 1 done (or nothing there). */
static int pdr_away(const INST_PDR_IO *io, const char *path, const char *out)
{
    int s = io->State(io->Ctx, path);

    if (s == 0) {
        return 1;
    }
    return s == 1 && io->Drop(io->Ctx, out) == 1 &&
           io->Move(io->Ctx, path, out) == 1 &&
           io->Flush(io->Ctx, out) == 1 &&
           io->Drop(io->Ctx, out) == 1;
}

/* A file taken away from its place, its going written through. */
static int pdr_withdraw(const INST_PDR_IO *io, const INST_PDR_PATHS *pp, int w)
{
    return pdr_away(io, pp->To[w], pp->Out[w]);
}

/* An Old copy taken away, its going written through: one whose deletion
 * was lost would come back, and once its file is gone (an uninstall, a
 * putting back) be taken for a copy moved aside before a marker and put
 * back. */
static int pdr_retire(const INST_PDR_IO *io, const INST_PDR_PATHS *pp, int w)
{
    return pdr_away(io, pp->Old[w], pp->Out[w]);
}

/* The marker taken away, its going written through, through the port
 * driver's Out name, which is in the marker's folder: a marker whose
 * deletion was lost would come back and be read again, a sealed one ending
 * a later transaction's Old copies as stale. 1 done (or nothing there). */
static int pdr_dispose(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                       const char *mark)
{
    return pdr_away(io, mark, pp->Out[INST_PDR_PDR]);
}

/* A file moved back from its Old copy and written through: 1 done. */
static int pdr_restore(const INST_PDR_IO *io, const INST_PDR_PATHS *pp, int w)
{
    return io->Move(io->Ctx, pp->Old[w], pp->To[w]) == 1 &&
           io->Flush(io->Ctx, pp->To[w]) == 1;
}

/* Puts back the pair a transaction had before it, in three steps, each
 * only once the one before it is done: the INF taken away (where it takes
 * part: its bit in none, it had no previous copy, or its Old copy is
 * there; pdr_withdraw); the port driver taken away and its Old copy moved
 * back; the
 * INF's Old copy moved back, published last. A file already back has no
 * Old copy and is left, so doing it again changes nothing that was done.
 * done gets a bit for each file whose previous copy was put back. The
 * marker goes only when everything is back; otherwise it stays, with
 * Stuck, so the next run does this again. 1 when everything is back and
 * the marker gone, 0 when not. */
static int pdr_back(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                    unsigned int none, const char *mark, unsigned int *done,
                    INST_PDR_RUN *run)
{
    int si = pp->To[INST_PDR_INF] == NULL ? 0 :
             io->State(io->Ctx, pp->Old[INST_PDR_INF]);
    int sp = io->State(io->Ctx, pp->Old[INST_PDR_PDR]);

    run->Put = 0;
    if (si < 0 || sp < 0) {
        run->Stuck |= si < 0 ? pdr_bit(INST_PDR_INF) : pdr_bit(INST_PDR_PDR);
        return 0;
    }
    if (pp->To[INST_PDR_INF] != NULL &&
        (si == 1 || (none & pdr_bit(INST_PDR_INF)) != 0) &&
        !pdr_withdraw(io, pp, INST_PDR_INF)) {
        run->Stuck |= pdr_bit(INST_PDR_INF);
        return 0;
    }
    if (sp == 1 || (none & pdr_bit(INST_PDR_PDR)) != 0) {
        if (!pdr_withdraw(io, pp, INST_PDR_PDR) ||
            (sp == 1 && !pdr_restore(io, pp, INST_PDR_PDR))) {
            run->Stuck |= pdr_bit(INST_PDR_PDR);
            return 0;
        }
        if (sp == 1) {
            *done |= pdr_bit(INST_PDR_PDR);
        }
    } else if (io->State(io->Ctx, pp->To[INST_PDR_PDR]) == 1 &&
               io->Flush(io->Ctx, pp->To[INST_PDR_PDR]) != 1) {
        /* back already (an earlier putting back), or never moved: written
         * through again before the INF is published */
        run->Stuck |= pdr_bit(INST_PDR_PDR);
        return 0;
    }
    if (si == 1) {
        if (!pdr_restore(io, pp, INST_PDR_INF)) {
            run->Stuck |= pdr_bit(INST_PDR_INF);
            return 0;
        }
        *done |= pdr_bit(INST_PDR_INF);
    } else if (pp->To[INST_PDR_INF] != NULL &&
               io->State(io->Ctx, pp->To[INST_PDR_INF]) == 1 &&
               io->Flush(io->Ctx, pp->To[INST_PDR_INF]) != 1) {
        run->Stuck |= pdr_bit(INST_PDR_INF);
        return 0;
    }
    if (!pdr_dispose(io, pp, mark)) {
        run->Stuck |= pdr_bit(INST_PDR_MARK);
        return 0;
    }
    return 1;
}

/* A sealed transaction's end: the Old copies taken away, then the marker,
 * each going written through (pdr_retire, pdr_dispose), so that neither is
 * found again once a later run has changed the places. 1 done; 0 not, the
 * marker left for the next run to end it again. */
static int pdr_finish(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                      const char *mark)
{
    return pdr_retire(io, pp, INST_PDR_PDR) &&
           (pp->To[INST_PDR_INF] == NULL || pdr_retire(io, pp, INST_PDR_INF)) &&
           pdr_dispose(io, pp, mark);
}

int inst_pdr_recover(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                     INST_PDR_RUN *run)
{
    int b;
    int s;
    int t;
    int k;
    int w;
    int found = -1;
    static const int order[2] = { INST_PDR_PDR, INST_PDR_INF };

    /* An Out name a withdrawal left is nothing's; its rename is written
     * through before it goes, so that the withdrawal it ended cannot be
     * undone by a later power loss. */
    for (w = 0; w < 2; w++) {
        if (pp->To[w] == NULL) {
            continue;
        }
        s = io->State(io->Ctx, pp->Out[w]);
        if (s < 0 || (s == 1 && io->Flush(io->Ctx, pp->Out[w]) != 1) ||
            io->Drop(io->Ctx, pp->Out[w]) != 1) {
            run->Failed = w;
            return 0;
        }
    }
    for (b = 0; b < INST_PDR_MARKS; b++) {
        s = io->State(io->Ctx, pp->Mark[b]);
        if (s < 0) {
            run->Failed = INST_PDR_MARK;
            return 0;
        }
        if (s == 1) {
            if (found >= 0) {
                /* Two markers: no run makes them; nothing is guessed. */
                run->Failed = INST_PDR_MARK;
                run->Stuck |= pdr_bit(INST_PDR_MARK);
                return 0;
            }
            found = b;
        }
    }
    if (found >= 0) {
        s = io->Sealed(io->Ctx, pp->Mark[found]);
        if (s < 0) {
            run->Failed = INST_PDR_MARK;
            return 0;
        }
        if (s == 1) {
            /* A seal that reported a failure may have left its byte in the
             * cache only: written through before anything is taken away on
             * its word, or a power loss could empty it again after an Old
             * copy is gone, and the putting back it would then ask for
             * would publish the other one beside the new port driver. */
            if (io->Flush(io->Ctx, pp->Mark[found]) != 1 ||
                pdr_finish(io, pp, pp->Mark[found]) != 1) {
                run->Failed = INST_PDR_MARK;
                run->Stuck |= pdr_bit(INST_PDR_MARK);
                return 0;
            }
            return 1;
        }
        if (pdr_back(io, pp, (unsigned int)found, pp->Mark[found],
                     &run->Recovered, run) != 1) {
            run->Failed = INST_PDR_MARK;
            return 0;
        }
        return 1;
    }
    /* No marker: an Old copy without its file was moved aside by a run that
     * stopped before it made the marker, and goes back, the port driver
     * first, the INF published last; one beside its file is what a sealed
     * transaction had still to take away. */
    for (k = 0; k < 2; k++) {
        w = order[k];
        if (pp->To[w] == NULL) {
            continue;
        }
        s = io->State(io->Ctx, pp->Old[w]);
        if (s == 0) {
            /* in place already, perhaps put back by a run whose write
             * through failed: written through again before the INF is
             * published */
            if (io->State(io->Ctx, pp->To[w]) == 1 && io->Flush(io->Ctx, pp->To[w]) != 1) {
                run->Failed = w;
                return 0;
            }
            continue;
        }
        t = s == 1 ? io->State(io->Ctx, pp->To[w]) : -1;
        if (t < 0) {
            run->Failed = w;
            return 0;
        }
        if (t == 1) {
            if (!pdr_retire(io, pp, w)) {
                run->Failed = w;
                return 0;
            }
            continue;
        }
        if (!pdr_restore(io, pp, w)) {
            run->Failed = w;
            run->Stuck |= pdr_bit(w);
            return 0;
        }
        run->Recovered |= pdr_bit(w);
    }
    return 1;
}

/* Moved aside before the marker is made, and this run stops: each file
 * moved goes back, the port driver first, the INF published last (no
 * marker yet, so a run after this one would do the same from what is
 * left). */
static void pdr_unmove(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                       unsigned int moved, INST_PDR_RUN *run)
{
    static const int order[2] = { INST_PDR_PDR, INST_PDR_INF };
    int k;
    int w;

    for (k = 0; k < 2; k++) {
        w = order[k];
        if ((moved & pdr_bit(w)) == 0) {
            continue;
        }
        if (pdr_restore(io, pp, w)) {
            run->Restored |= pdr_bit(w);
        } else {
            run->Stuck |= pdr_bit(w);
            return;
        }
    }
}

static void pdr_clear(INST_PDR_RUN *run)
{
    run->Ok = INST_PDR_STOP;
    run->Failed = INST_PDR_NONE;
    run->Put = 0;
    run->Restored = 0;
    run->Recovered = 0;
    run->Stuck = 0;
    run->Steps = 0;
}

int inst_pdr_prepare(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                    INST_PDR_RUN *run)
{
    static const int aside[2] = { INST_PDR_INF, INST_PDR_PDR };
    unsigned int part = 0;
    unsigned int prior = 0;
    unsigned int moved = 0;
    unsigned int none;
    const char *mark;
    int k;
    int w;
    int s;
    int r;

    pdr_clear(run);
    if (inst_pdr_recover(io, pp, run) != 1) {
        return INST_PDR_NONE;
    }

    /* Which files take part: one already the package's is left. A file
     * whose comparison cannot be read takes part, so it is replaced. */
    for (w = 0; w < 2; w++) {
        if (pp->To[w] == NULL) {
            continue;
        }
        s = io->State(io->Ctx, pp->To[w]);
        if (s < 0) {
            run->Failed = w;
            return INST_PDR_NONE;
        }
        if (s == 1) {
            prior |= pdr_bit(w);
            if (io->Same(io->Ctx, pp->Pkg[w], pp->To[w]) == 1) {
                continue;
            }
        }
        part |= pdr_bit(w);
    }
    /* An INF already the package's still takes part when the port driver
     * does: it is not left published while the port driver beside it is
     * moved aside and replaced. */
    if ((part & pdr_bit(INST_PDR_PDR)) != 0 && (prior & pdr_bit(INST_PDR_INF)) != 0) {
        part |= pdr_bit(INST_PDR_INF);
    }
    if (part == 0) {
        run->Ok = INST_PDR_OK;
        return INST_PDR_NONE;
    }

    /* Every previous file that takes part aside and written through there,
     * the INF first so that it is not published while the port driver
     * moves, before the marker. */
    for (k = 0; k < 2; k++) {
        w = aside[k];
        if ((part & prior & pdr_bit(w)) == 0) {
            continue;
        }
        if (io->Move(io->Ctx, pp->To[w], pp->Old[w]) != 1) {
            pdr_unmove(io, pp, moved, run);
            run->Failed = w;
            return INST_PDR_NONE;
        }
        moved |= pdr_bit(w);
        if (io->Flush(io->Ctx, pp->Old[w]) != 1) {
            pdr_unmove(io, pp, moved, run);
            run->Failed = w;
            return INST_PDR_NONE;
        }
    }
    none = part & ~prior;
    mark = pp->Mark[none];
    if (io->Mark(io->Ctx, mark) != 1) {
        /* A marker half made would say what the moves just undone say. */
        if (io->Drop(io->Ctx, mark) == 1) {
            pdr_unmove(io, pp, moved, run);
        } else {
            run->Stuck |= pdr_bit(INST_PDR_MARK);
        }
        run->Failed = INST_PDR_MARK;
        return INST_PDR_NONE;
    }

    /* The port driver, then the INF, each written through and compared. */
    for (w = 0; w < 2; w++) {
        if ((part & pdr_bit(w)) == 0) {
            continue;
        }
        r = io->Put(io->Ctx, pp->Pkg[w], pp->To[w]);
        if (r == 2) {
            run->Steps = 1;
        }
        if (r != 1 || io->Flush(io->Ctx, pp->To[w]) != 1 ||
            io->Same(io->Ctx, pp->Pkg[w], pp->To[w]) != 1) {
            (void)pdr_back(io, pp, none, mark, &run->Restored, run);
            run->Failed = w;
            return INST_PDR_NONE;
        }
        run->Put |= pdr_bit(w);
    }

    run->Ok = INST_PDR_OK;
    return (int)none;
}

int inst_pdr_commit(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                   unsigned int marker, INST_PDR_RUN *run)
{
    const char *mark = pp->Mark[marker];

    /* Both in place and written through: the transaction completes when
     * the marker is sealed. A seal that failed may have written its byte
     * all the same, so nothing is undone: both pairs stay whole (the new
     * one in place, the previous one in the Old copies) and the next run
     * reads the marker, finishing a sealed one and putting back an
     * unsealed one; either answer leaves a whole pair. */
    if (io->Seal(io->Ctx, mark) != 1) {
        run->Put = 0;
        run->Stuck |= pdr_bit(INST_PDR_MARK);
        run->Failed = INST_PDR_MARK;
        run->Ok = INST_PDR_STOP;
        return 0;
    }
    /* Only now are the Old copies stale; what will not go is taken away by
     * the next run, which finds the marker sealed. */
    (void)pdr_finish(io, pp, mark);
    return 1;
}

void inst_pdr_stage(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                    INST_PDR_RUN *run)
{
    int marker = inst_pdr_prepare(io, pp, run);

    if (marker != INST_PDR_NONE) {
        (void)inst_pdr_commit(io, pp, (unsigned int)marker, run);
    }
}


int inst_pdr_remove(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                    INST_PDR_RUN *run)
{
    pdr_clear(run);
    /* What a stopped run left first, whatever its marker says (a seal that
     * failed among it): the places then hold a whole pair, or one port
     * driver, or none, and no Old copy or marker that a later run could put
     * back. Nothing is taken away while that is not so. */
    if (inst_pdr_recover(io, pp, run) != 1) {
        return 0;
    }
    /* The INF first, its going written through, and only then the port
     * driver: what is left at any step, or after a power loss at any one,
     * is never an INF without the port driver it came with. */
    if (pp->To[INST_PDR_INF] != NULL && !pdr_withdraw(io, pp, INST_PDR_INF)) {
        run->Failed = INST_PDR_INF;
        run->Stuck |= pdr_bit(INST_PDR_INF);
        return 0;
    }
    if (!pdr_withdraw(io, pp, INST_PDR_PDR)) {
        run->Failed = INST_PDR_PDR;
        run->Stuck |= pdr_bit(INST_PDR_PDR);
        return 0;
    }
    run->Ok = INST_PDR_OK;
    return 1;
}
