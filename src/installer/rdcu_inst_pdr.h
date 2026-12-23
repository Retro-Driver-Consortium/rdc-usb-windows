/* rdcu_inst_pdr.h - the installer's staging of a 98/ME bridge (the storage
 * bridge or the UAS bridge, a row each of instPdr, rdcu_inst_cls.h): the
 * port driver's copy and its comparison first, the INF's only after that,
 * the two as one transaction whose previous pair is put back when it does
 * not complete, in this run or in the next one after a run that stopped,
 * so the INF is never left published while the port driver beside it is
 * not the one it came with (design record 0063, sections 2 and 7). Each
 * bridge is a transaction of its own, over paths of its own.
 *
 * The sequence is pure C over the file operations an INST_PDR_IO names: the
 * engine gives Windows' own, and the host suite a file set that can fail any
 * operation, or stop the run at any one, on purpose. tests\host\test_pdr.c.
 * This file and rdcu_inst_pdr.c are this project's own, outside the arrival
 * plan. */

#ifndef RDCU_INST_PDR_H
#define RDCU_INST_PDR_H

/* The operations. State: 1 the file is there, 0 it is absent, -1 it could
 * not be read. Same: 1 the two files hold the same bytes, 0 they differ, -1
 * one of them could not be read. Put: the package's file to its place, 1
 * done, 2 in use (a restart and another run are owed), 0 failed. Move: 1
 * done, 0 failed; the path moved to is absent. Drop: 1 gone (or absent
 * already), 0 failed. Mark: a file made where none is, not sealed, and
 * written through, 1 done, 0 failed. Flush: a file's data and its name written
 * through to the disk, 1 done, 0 failed. Seal: a byte written into the
 * marker and written through, 1 done, 0 failed. Sealed: 1 the marker holds
 * that byte, 0 it is not sealed, -1 it could not be read. */
typedef struct INST_PDR_IO {
    void *Ctx;
    int (*State)(void *ctx, const char *path);
    int (*Same)(void *ctx, const char *a, const char *b);
    int (*Put)(void *ctx, const char *from, const char *to);
    int (*Move)(void *ctx, const char *from, const char *to);
    int (*Drop)(void *ctx, const char *path);
    int (*Mark)(void *ctx, const char *path);
    int (*Flush)(void *ctx, const char *path);
    int (*Seal)(void *ctx, const char *path);
    int (*Sealed)(void *ctx, const char *path);
} INST_PDR_IO;

/* The two files, the port driver first: its copy is the one made first. */
#define INST_PDR_PDR        0
#define INST_PDR_INF        1
/* The transaction's marker, in Failed and as a bit of Stuck. */
#define INST_PDR_MARK       2

/* The marker's four names: the one made says which files had no previous
 * copy (bit 1 << INST_PDR_PDR, 1 << INST_PDR_INF), so what a stopped run
 * put in an empty place is taken away again and nothing else is. */
#define INST_PDR_MARKS      4

/* Where everything is, by file (INST_PDR_PDR, INST_PDR_INF): the package's
 * copy, its place, the place of the previous copy while the transaction is
 * open, the name a file is renamed to on its way out (so that its going is
 * written through); and the marker's names, by the bits above. A one-file
 * journal uses slot INST_PDR_PDR and leaves the other slot NULL. */
typedef struct INST_PDR_PATHS {
    const char *Pkg[2];
    const char *To[2];
    const char *Old[2];
    const char *Out[2];
    const char *Mark[INST_PDR_MARKS];
} INST_PDR_PATHS;

/* What one staging came to. Ok INST_PDR_OK when both files are in place and
 * the package's, INST_PDR_STOP when the run stopped and Failed names the
 * file (or the marker) that stopped it (INST_PDR_NONE when nothing did).
 * Put and Restored hold a bit for each file (1 << INST_PDR_*): the ones this
 * run put and kept, and the previous ones it put back. Recovered holds a
 * bit for each file a stopped run had left and this run put back as that
 * run found it. Stuck holds a bit for a file (or the marker) left other
 * than this run's answer needs, when a new copy would not go, a previous
 * one would not come back or the marker would not go: the marker then
 * stays, so the next run finishes the putting back. Steps is 1 when a file
 * was in use, so a restart and another run are owed. */
#define INST_PDR_OK         1
#define INST_PDR_STOP       0
#define INST_PDR_NONE       (-1)

typedef struct INST_PDR_RUN {
    int Ok;
    int Failed;
    unsigned int Put;
    unsigned int Restored;
    unsigned int Recovered;
    unsigned int Stuck;
    int Steps;
} INST_PDR_RUN;

/* What a run that stopped left, finished as that run would have: with an
 * unsealed marker there, its transaction did not complete, and the previous
 * pair is put back from the Old copies (a file that had none taken away),
 * whatever package that run had and whatever this one has, the INF taken
 * away first and published last; with a sealed one, the new pair stands
 * and the Old copies and the marker go; with no marker, an Old copy whose
 * file is absent was moved aside before the marker was made and is put
 * back (the port driver first), and one beside its file is what a sealed
 * transaction had still to take away, and goes. Needs no package: the
 * engine runs it before it looks at the package's files. 1 when the
 * places hold a whole pair (or none) and nothing is left over, 0 when not,
 * Failed and Stuck set. */
int inst_pdr_recover(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                     INST_PDR_RUN *run);

/* inst_pdr_recover first; then a file already the package's is left, and
 * the others are one transaction: each previous file moved aside to Old and
 * written through (the INF first, so it is not published while the port
 * driver moves), the marker made, the port driver put, written through and
 * compared, then the INF; the marker sealed once both are in place, and
 * only then the Old copies and the marker taken away. A copy that fails or
 * is not the package's bytes puts the previous pair back as above and takes
 * the marker away; what cannot be put back keeps the marker for the next
 * run. */
void inst_pdr_stage(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                    INST_PDR_RUN *run);

/* The same transaction with a deferred commit. Prepare returns the marker
 * index for a changed copy, or INST_PDR_NONE on failure or no change (see
 * run->Ok). Keep the paths locked until commit or until recover rolls back
 * the unsealed marker. A failed commit leaves the marker for recovery. */
int inst_pdr_prepare(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                    INST_PDR_RUN *run);
int inst_pdr_commit(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                   unsigned int marker, INST_PDR_RUN *run);

/* The uninstall's: inst_pdr_recover first, so that no Old copy or marker is
 * left for a later run to put back; then the INF taken away, its going
 * written through, and only then the port driver, so an INF is never left
 * without the port driver it came with. Pkg is not read. 1 when both are
 * gone (Ok INST_PDR_OK); 0 when not, Failed naming what stopped it (as in
 * inst_pdr_recover, or the file that would not go) and nothing after it
 * touched. */
int inst_pdr_remove(const INST_PDR_IO *io, const INST_PDR_PATHS *pp,
                    INST_PDR_RUN *run);

#endif
