/* test_pdr.c - the installer's staging of a 98/ME bridge (the storage
 * bridge's names throughout; the UAS bridge's beside it in two_bridges,
 * design record 0063, section 7): the port
 * driver put and compared first, the INF only after it, the two as one
 * transaction under a marker whose previous pair is put back when it does
 * not complete, by the same run or by the next one, whatever package that
 * one has (src/installer/rdcu_inst_pdr.c; design record 0063, sections 2
 * and 4). A file set of this suite's own stands in for the system, so any
 * operation can be made to fail, or the run stopped at it as by a power
 * loss, and the files left behind read: every such point is tried, from
 * every prior state, followed by runs of the same package and of another.
 * This project's own suite, not one of xHCI98's. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "rdcu_inst_pdr.h"

/* ---- the engine's call, read from its source --------------------------- */

/* A source file whole, NULL where it cannot be read. */
static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *b;

    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    b = (char *)malloc((size_t)n + 1);
    if (b == NULL || fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        fclose(f);
        return NULL;
    }
    b[n] = '\0';
    fclose(f);
    return b;
}

/* rdcu_inst_eng.c beside this suite: the staged test folder has it as
 * ../installer, the worktree as ../../src/installer. */
static char *slurp_engine(void)
{
    static const char *const rel[2] = {
        "../installer/rdcu_inst_eng.c",
        "../../src/installer/rdcu_inst_eng.c"
    };
    char path[1024];
    const char *f = __FILE__;
    const char *slash = NULL;
    const char *p;
    size_t n;
    int i;

    for (p = f; *p != '\0'; p++) {
        if (*p == '\\' || *p == '/') {
            slash = p;
        }
    }
    n = slash == NULL ? 0 : (size_t)(slash - f + 1);
    for (i = 0; i < 2; i++) {
        if (n + strlen(rel[i]) + 1 > sizeof(path)) {
            continue;
        }
        memcpy(path, f, n);
        path[n] = '\0';
        strcat(path, rel[i]);
        p = slurp(path);
        if (p != NULL) {
            return (char *)p;
        }
    }
    return NULL;
}

/* The engine stages the pair through this module, so the sequence the
 * suite holds is the one the installer runs; and the plan's line is still
 * its own. */
static void engine_call(void)
{
    char *b = slurp_engine();
    char *s;
    char *e;

    CHECK(b != NULL, "rdcu_inst_eng.c read");
    if (b == NULL) {
        return;
    }
    s = strstr(b, "static void pdr_install(void)");
    if (s != NULL) {
        /* The forward declaration comes first; the body is the second. */
        s = strstr(s + 1, "static void pdr_install(void)");
    }
    e = s != NULL ? strstr(s, "\n}") : NULL;
    CHECK(s != NULL && e != NULL, "pdr_install found");
    if (s != NULL && e != NULL) {
        /* Every bridge of the table, each through the row's function, with
         * nothing between them that could stop the next one. */
        *e = '\0';
        CHECK(strstr(s, "for (k = 0; k < INST_PDR_COUNT; k++) {") != NULL &&
              strstr(s, "pdr_install_row(&instPdr[k]);") != NULL &&
              strstr(s, "return") == NULL && strstr(s, "break") == NULL,
              "pdr_install stages every bridge of the table, one after the other");
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = strstr(b, "static int pdr_install_row(const INST_PDR *r)");
    e = s != NULL ? strstr(s, "\n}") : NULL;
    CHECK(s != NULL && e != NULL, "pdr_install_row found");
    if (s != NULL && e != NULL) {
        *e = '\0';
        CHECK(strstr(s, "inst_pdr_stage(") != NULL,
              "the pair is staged through the module");
        CHECK(strstr(s, "own_put(") == NULL,
              "no copy of its own in pdr_install");
        CHECK(strstr(s, "own_variant(toPdr, \".OLD\"") != NULL &&
              strstr(s, "own_variant(toInf, \".OLD\"") != NULL,
              "the previous files kept beside their places");
        CHECK(strstr(s, "io.Mark = pdr_mark_op;") != NULL &&
              strstr(s, "own_variant(toPdr, pdrMarkExt[i]") != NULL,
              "the marker made beside the port driver");
        CHECK(strstr(s, "io.Flush = pdr_flush_op;") != NULL &&
              strstr(s, "io.Seal = pdr_seal_op;") != NULL &&
              strstr(s, "io.Sealed = pdr_sealed_op;") != NULL &&
              strstr(s, "pp.Out[INST_PDR_PDR] = outPdr;") != NULL &&
              strstr(s, "pp.Out[INST_PDR_INF] = outInf;") != NULL,
              "the writes through, the seal and the names on the way out given");
        CHECK(strstr(s, "inst_pdr_recover(") != NULL &&
              strstr(s, "the package has no") != NULL &&
              strstr(s, "inst_pdr_recover(") < strstr(s, "the package has no"),
              "a stopped run finished before the package's files are looked at");
        CHECK(strstr(s, "instPdr[") == NULL && strstr(s, "rdcumsio") == NULL &&
              strstr(s, "RDCUMSIO") == NULL &&
              strstr(s, "join(toPdr, sizeof(toPdr), toPdr, r->Pdr);") != NULL &&
              strstr(s, "join(toInf, sizeof(toInf), toInf, r->Inf);") != NULL &&
              strstr(s, "inst_pdr_way(r, &envNow)") != NULL,
              "the row's paths and way are its own, no other row's");
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    s = strstr(b, "static void pdr_remove(int list)");
    if (s != NULL) {
        s = strstr(s + 1, "static void pdr_remove(int list)");
    }
    e = s != NULL ? strstr(s, "\n}") : NULL;
    CHECK(s != NULL && e != NULL, "pdr_remove found");
    if (s != NULL && e != NULL) {
        *e = '\0';
        CHECK(strstr(s, "for (k = 0; k < INST_PDR_COUNT; k++) {") != NULL &&
              strstr(s, "pdr_remove_row(&instPdr[k], list);") != NULL &&
              strstr(s, "return") == NULL && strstr(s, "break") == NULL,
              "pdr_remove takes every bridge of the table away, one after the other");
    }
    free(b);
    b = slurp_engine();
    if (b == NULL) {
        return;
    }
    /* the definition, after the forward declaration, as pdr_remove's */
    s = strstr(b, "static int pdr_remove_row(const INST_PDR *r, int list)");
    if (s != NULL) {
        s = strstr(s + 1, "static int pdr_remove_row(const INST_PDR *r, int list)");
    }
    e = s != NULL ? strstr(s, "\n}") : NULL;
    CHECK(s != NULL && e != NULL, "pdr_remove_row found");
    if (s != NULL && e != NULL) {
        *e = '\0';
        CHECK(strstr(s, "inst_pdr_remove(") != NULL && strstr(s, "DeleteFileA(") == NULL &&
              strstr(s, "pp.Out[INST_PDR_INF] = outInf;") != NULL &&
              strstr(s, "io.Sealed = pdr_sealed_op;") != NULL,
              "the uninstall takes the pair away through the module, deleting none of it itself");
        CHECK(strstr(s, "inst_pdr_remove(") < strstr(s, "\".PNF\"") &&
              strstr(s, "if (hadInf)") != NULL && strstr(s, "inst_pdr_remove(") != NULL &&
              strstr(strstr(s, "inst_pdr_remove("), "return 0;") < strstr(s, "if (hadInf)"),
              "an uninstall the module stops removes nothing after it");
        CHECK(strstr(s, "instPdr[") == NULL && strstr(s, "rdcumsio") == NULL &&
              strstr(s, "RDCUMSIO") == NULL &&
              strstr(s, "join(toPdr, sizeof(toPdr), toPdr, r->Pdr);") != NULL &&
              strstr(s, "join(toInf, sizeof(toInf), toInf, r->Inf);") != NULL,
              "the uninstall's paths are the row's own, no other row's");
    }
    free(b);
}

/* ---- the file set ------------------------------------------------------ */

#define FK_FILES    24
#define FK_TEXT     16

/* The package's two files, their places, the places of the previous copies
 * and the marker's four names. */
#define PKG_PDR     "PACK\\RDCUMSIO.PDR"
#define PKG_INF     "PACK\\RDCUMSIO.INF"
#define TO_PDR      "SYS\\RDCUMSIO.PDR"
#define TO_INF      "INF\\RDCUMSIO.INF"
#define OLD_PDR     "SYS\\RDCUMSIO.OLD"
#define OLD_INF     "INF\\RDCUMSIO.OLD"
#define OUT_PDR     "SYS\\RDCUMSIO.NEW"
#define OUT_INF     "INF\\RDCUMSIO.NEW"

static const char *const markName[INST_PDR_MARKS] = {
    "SYS\\RDCUMSIO.TX0", "SYS\\RDCUMSIO.TX1", "SYS\\RDCUMSIO.TX2",
    "SYS\\RDCUMSIO.TX3"
};

typedef struct FK_ONE {
    char Name[32];
    char Text[FK_TEXT];
} FK_ONE;

/* A change not yet written through: a deletion (Name, its Text), a rename
 * (from Name to To) or a copy put at To (Had: there was a file, Text). */
#define FK_DROP 0
#define FK_MOVE 1
#define FK_PUT  2

typedef struct FK_UNDO {
    int Kind;
    char Name[32];
    char To[32];
    char Text[FK_TEXT];
    int Had;
} FK_UNDO;

/* Ops counts every operation that changes a file or writes one through
 * (Put, Move, Drop, Mark, Flush, Seal). FailAt makes that one fail with
 * nothing changed, the others going on. CrashAt stops the machine there: a
 * Put that op makes leaves a torn copy, any other changes nothing, and
 * every later one changes nothing either, as after a power loss; the run's
 * reads still go on, which changes no file. With LoseDrops, the crash also
 * undoes, the last first, every change no Flush of its name wrote through
 * since: a deletion (the file back), a rename (moved back) and a copy put
 * (the place as it was), as changes still in the cache are lost. SealWrites
 * makes a Seal that fails write its byte all the same, as one whose write
 * through fails. Watch counts in Mismatch every state, after each change
 * and after the crash, where the INF at its place is a package's beside a
 * port driver that is not of a pair with it: the same package's, or a pair
 * Pair names (a package whose INF is another's bytes). */
typedef struct FAKE {
    FK_ONE File[FK_FILES];
    int Count;
    const char *FailPut;    /* a source whose copy fails                   */
    int InUse;              /* ... and fails as a file in use              */
    const char *BadPut;     /* a source whose copy holds other bytes       */
    const char *SameErr;    /* a file whose comparison cannot be read      */
    const char *StateErr;   /* a file whose presence cannot be read        */
    int Ops;
    int FailAt;
    int FailAt2;            /* a second operation that fails               */
    int CrashAt;
    int Dead;
    int MarkGone;           /* the op that sealed a marker                 */
    int LoseDrops;
    FK_UNDO Undo[FK_FILES];     /* changes not yet written through         */
    int NUndo;
    int SealWrites;
    int Watch;
    int Mismatch;
    const char *PairPdr;        /* a pair besides each package's own       */
    const char *PairInf;
} FAKE;

static FK_ONE *fk_find(FAKE *f, const char *name)
{
    int i;

    for (i = 0; i < f->Count; i++) {
        if (strcmp(f->File[i].Name, name) == 0) {
            return &f->File[i];
        }
    }
    return NULL;
}

static void fk_set(FAKE *f, const char *name, const char *text)
{
    FK_ONE *o = fk_find(f, name);

    if (o == NULL) {
        if (f->Count >= FK_FILES) {
            return;
        }
        o = &f->File[f->Count];
        f->Count++;
        strncpy(o->Name, name, sizeof(o->Name) - 1);
        o->Name[sizeof(o->Name) - 1] = '\0';
    }
    strncpy(o->Text, text, sizeof(o->Text) - 1);
    o->Text[sizeof(o->Text) - 1] = '\0';
}

static void fk_del(FAKE *f, const char *name)
{
    FK_ONE *o = fk_find(f, name);
    int i;

    if (o == NULL) {
        return;
    }
    i = (int)(o - f->File);
    memmove(&f->File[i], &f->File[i + 1],
            (size_t)(f->Count - i - 1) * sizeof(f->File[0]));
    f->Count--;
}

/* The INF published only beside its own package's port driver. */
static void fk_watch(FAKE *f)
{
    FK_ONE *i = fk_find(f, TO_INF);
    FK_ONE *p = fk_find(f, TO_PDR);

    if (!f->Watch || i == NULL || strncmp(i->Text, "inf", 3) != 0) {
        return;
    }
    if (p != NULL && f->PairPdr != NULL && strcmp(p->Text, f->PairPdr) == 0 &&
        strcmp(i->Text, f->PairInf) == 0) {
        return;
    }
    if (p == NULL || strncmp(p->Text, "pdr", 3) != 0 || strcmp(p->Text + 3, i->Text + 3) != 0) {
        f->Mismatch++;
    }
}

static void fk_note(FAKE *f, int kind, const char *name, const char *to, const char *text, int had)
{
    FK_UNDO *u;

    if (f->NUndo >= FK_FILES) {
        return;
    }
    u = &f->Undo[f->NUndo++];
    memset(u, 0, sizeof(*u));
    u->Kind = kind;
    strncpy(u->Name, name, sizeof(u->Name) - 1);
    if (to != NULL) {
        strncpy(u->To, to, sizeof(u->To) - 1);
    }
    if (text != NULL) {
        strncpy(u->Text, text, sizeof(u->Text) - 1);
    }
    u->Had = had;
}

static void fk_del(FAKE *f, const char *name);

/* The power loss's lost changes, the last first. */
static void fk_lose(FAKE *f)
{
    FK_ONE *o;
    char text[FK_TEXT];
    int k;

    if (!f->LoseDrops) {
        return;
    }
    for (k = f->NUndo - 1; k >= 0; k--) {
        FK_UNDO *u = &f->Undo[k];
        if (u->Kind == FK_DROP) {
            if (fk_find(f, u->Name) == NULL) {
                fk_set(f, u->Name, u->Text);
            }
        } else if (u->Kind == FK_MOVE) {
            o = fk_find(f, u->To);
            if (o != NULL && fk_find(f, u->Name) == NULL) {
                memcpy(text, o->Text, sizeof(text));
                fk_del(f, u->To);
                fk_set(f, u->Name, text);
            }
        } else if (u->Had) {
            fk_set(f, u->To, u->Text);
        } else {
            fk_del(f, u->To);
        }
    }
    f->NUndo = 0;
}

/* One operation that changes a file: 1 it may go on, 0 it fails here (the
 * fail or the crash), torn set when it is the crash itself. */
static int fk_op(FAKE *f, int *torn)
{
    *torn = 0;
    if (f->Dead) {
        return 0;
    }
    f->Ops++;
    if (f->CrashAt != 0 && f->Ops == f->CrashAt) {
        f->Dead = 1;
        *torn = 1;
        fk_lose(f);
        fk_watch(f);
        return 0;
    }
    if ((f->FailAt != 0 && f->Ops == f->FailAt) || (f->FailAt2 != 0 && f->Ops == f->FailAt2)) {
        return 0;
    }
    return 1;
}

static int fk_state(void *ctx, const char *path)
{
    FAKE *f = (FAKE *)ctx;

    if (f->StateErr != NULL && strcmp(f->StateErr, path) == 0) {
        return -1;
    }
    return fk_find(f, path) != NULL ? 1 : 0;
}

static int fk_same(void *ctx, const char *a, const char *b)
{
    FAKE *f = (FAKE *)ctx;
    FK_ONE *fa = fk_find(f, a);
    FK_ONE *fb = fk_find(f, b);

    if (f->SameErr != NULL &&
        (strcmp(f->SameErr, a) == 0 || strcmp(f->SameErr, b) == 0)) {
        return -1;
    }
    if (fa == NULL || fb == NULL) {
        return -1;
    }
    return strcmp(fa->Text, fb->Text) == 0 ? 1 : 0;
}

static int fk_put(void *ctx, const char *from, const char *to)
{
    FAKE *f = (FAKE *)ctx;
    FK_ONE *s = fk_find(f, from);
    char text[FK_TEXT];
    int torn;

    if (!fk_op(f, &torn)) {
        if (torn) {
            fk_set(f, to, "torn");
        }
        return 0;
    }
    if (s == NULL) {
        return 0;
    }
    if (f->FailPut != NULL && strcmp(f->FailPut, from) == 0) {
        return f->InUse ? 2 : 0;
    }
    memcpy(text, s->Text, sizeof(text));
    {
        FK_ONE *o = fk_find(f, to);
        fk_note(f, FK_PUT, to, to, o != NULL ? o->Text : NULL, o != NULL);
    }
    if (f->BadPut != NULL && strcmp(f->BadPut, from) == 0) {
        fk_set(f, to, "other");
        return 1;
    }
    fk_set(f, to, text);
    fk_watch(f);
    return 1;
}

/* As MoveFileA: the place moved to has to be free. */
static int fk_move(void *ctx, const char *from, const char *to)
{
    FAKE *f = (FAKE *)ctx;
    FK_ONE *s = fk_find(f, from);
    char text[FK_TEXT];
    int torn;

    if (!fk_op(f, &torn)) {
        return 0;
    }
    if (s == NULL || fk_find(f, to) != NULL) {
        return 0;
    }
    memcpy(text, s->Text, sizeof(text));
    fk_set(f, to, text);
    fk_del(f, from);
    fk_note(f, FK_MOVE, from, to, NULL, 0);
    fk_watch(f);
    return 1;
}

static int fk_drop(void *ctx, const char *path)
{
    FAKE *f = (FAKE *)ctx;
    int torn;

    FK_ONE *o;

    if (!fk_op(f, &torn)) {
        return 0;
    }
    o = fk_find(f, path);
    if (o != NULL) {
        fk_note(f, FK_DROP, path, NULL, o->Text, 1);
    }
    fk_del(f, path);
    fk_watch(f);
    return 1;
}

/* As FlushFileBuffers on the file opened: its data and its name written
 * through; a deletion of that name before it is written through too. */
static int fk_flush(void *ctx, const char *path)
{
    FAKE *f = (FAKE *)ctx;
    int torn;
    int k;
    int n = 0;

    if (!fk_op(f, &torn)) {
        return 0;
    }
    if (fk_find(f, path) == NULL) {
        return 0;
    }
    for (k = 0; k < f->NUndo; k++) {
        FK_UNDO *u = &f->Undo[k];
        int name = u->Kind == FK_DROP ? strcmp(u->Name, path) == 0 : strcmp(u->To, path) == 0;
        if (!name) {
            f->Undo[n++] = *u;
        }
    }
    f->NUndo = n;
    return 1;
}

/* The marker sealed: its byte written and written through. */
static int fk_seal(void *ctx, const char *path)
{
    FAKE *f = (FAKE *)ctx;
    int torn;

    if (!fk_op(f, &torn)) {
        if (!torn && f->SealWrites && fk_find(f, path) != NULL) {
            /* the byte written, its write through failed: lost with the
               power unless a later Flush of the marker writes it through */
            fk_note(f, FK_PUT, path, path, fk_find(f, path)->Text, 1);
            fk_set(f, path, "C");
        }
        return 0;
    }
    if (fk_find(f, path) == NULL) {
        return 0;
    }
    fk_set(f, path, "C");
    f->MarkGone = f->Ops;
    return 1;
}

static int fk_sealed(void *ctx, const char *path)
{
    FAKE *f = (FAKE *)ctx;
    FK_ONE *o = fk_find(f, path);

    if (o == NULL) {
        return -1;
    }
    return strcmp(o->Text, "C") == 0 ? 1 : 0;
}

/* As CreateFileA with CREATE_NEW. */
static int fk_mark(void *ctx, const char *path)
{
    FAKE *f = (FAKE *)ctx;
    int torn;

    if (!fk_op(f, &torn)) {
        return 0;
    }
    if (fk_find(f, path) != NULL) {
        return 0;
    }
    fk_set(f, path, "");
    return 1;
}

/* The package of version v ("pdr2" and "inf2" for 2) and no other file. */
static void reset_v(FAKE *f, int v)
{
    char t[8];

    memset(f, 0, sizeof(*f));
    sprintf(t, "pdr%d", v);
    fk_set(f, PKG_PDR, t);
    sprintf(t, "inf%d", v);
    fk_set(f, PKG_INF, t);
}

static void reset(FAKE *f)
{
    reset_v(f, 2);
}

/* The package changed to version v, every injected fault taken away, as a
 * later run after a restart finds the machine. */
static void next_run(FAKE *f, int v)
{
    char t[8];

    sprintf(t, "pdr%d", v);
    fk_set(f, PKG_PDR, t);
    sprintf(t, "inf%d", v);
    fk_set(f, PKG_INF, t);
    f->FailPut = NULL;
    f->InUse = 0;
    f->BadPut = NULL;
    f->SameErr = NULL;
    f->StateErr = NULL;
    f->Ops = 0;
    f->FailAt = 0;
    f->FailAt2 = 0;
    f->CrashAt = 0;
    f->MarkGone = 0;
    if (f->Dead) {
        /* a restart after the stop: what was lost is lost */
        f->NUndo = 0;
    }
    f->Dead = 0;
    f->SealWrites = 0;
}

enum { PDR_STAGE, PDR_PREPARE, PDR_COMMIT, PDR_RECOVER, PDR_REMOVE };

static INST_PDR_RUN run_files(FAKE *f, int pair, int action)
{
    INST_PDR_IO io;
    INST_PDR_PATHS pp;
    INST_PDR_RUN run;
    int i;

    io.Ctx = f;
    io.State = fk_state;
    io.Same = fk_same;
    io.Put = fk_put;
    io.Move = fk_move;
    io.Drop = fk_drop;
    io.Mark = fk_mark;
    io.Flush = fk_flush;
    io.Seal = fk_seal;
    io.Sealed = fk_sealed;
    pp.Out[INST_PDR_PDR] = OUT_PDR;
    pp.Out[INST_PDR_INF] = pair ? OUT_INF : NULL;
    pp.Pkg[INST_PDR_PDR] = PKG_PDR;
    pp.To[INST_PDR_PDR] = TO_PDR;
    pp.Old[INST_PDR_PDR] = OLD_PDR;
    pp.Pkg[INST_PDR_INF] = pair ? PKG_INF : NULL;
    pp.To[INST_PDR_INF] = pair ? TO_INF : NULL;
    pp.Old[INST_PDR_INF] = pair ? OLD_INF : NULL;
    for (i = 0; i < INST_PDR_MARKS; i++) {
        pp.Mark[i] = markName[i];
    }
    memset(&run, 0, sizeof(run));
    switch (action) {
    case PDR_PREPARE:
        (void)inst_pdr_prepare(&io, &pp, &run);
        break;
    case PDR_COMMIT:
        run.Ok = inst_pdr_commit(&io, &pp, 0, &run);
        break;
    case PDR_RECOVER:
        run.Ok = inst_pdr_recover(&io, &pp, &run);
        break;
    case PDR_REMOVE:
        (void)inst_pdr_remove(&io, &pp, &run);
        break;
    default:
        inst_pdr_stage(&io, &pp, &run);
        break;
    }
    return run;
}

static INST_PDR_RUN stage(FAKE *f)
{
    return run_files(f, 1, PDR_STAGE);
}

static int has(FAKE *f, const char *name, const char *text)
{
    FK_ONE *o = fk_find(f, name);

    return o != NULL && strcmp(o->Text, text) == 0;
}

static int absent(FAKE *f, const char *name)
{
    return fk_find(f, name) == NULL;
}

/* The places hold exactly pdr and inf (NULL: absent), and nothing is
 * there besides them and the package: no previous copy, no marker. */
static int exactly(FAKE *f, const char *pdr, const char *inf)
{
    int n = 2;

    if (pdr != NULL) {
        if (!has(f, TO_PDR, pdr)) {
            return 0;
        }
        n++;
    } else if (!absent(f, TO_PDR)) {
        return 0;
    }
    if (inf != NULL) {
        if (!has(f, TO_INF, inf)) {
            return 0;
        }
        n++;
    } else if (!absent(f, TO_INF)) {
        return 0;
    }
    return f->Count == n;
}

/* As exactly, with no package's files either. */
static int exactly0(FAKE *f, const char *pdr, const char *inf)
{
    int n = 0;

    if (pdr != NULL) {
        if (!has(f, TO_PDR, pdr)) {
            return 0;
        }
        n++;
    } else if (!absent(f, TO_PDR)) {
        return 0;
    }
    if (inf != NULL) {
        if (!has(f, TO_INF, inf)) {
            return 0;
        }
        n++;
    } else if (!absent(f, TO_INF)) {
        return 0;
    }
    return f->Count == n;
}

/* ---- every point a run can stop or fail at ----------------------------- */

static const char *const priorPdr[3] = { NULL, "pdr1", "pdr2" };
static const char *const priorInf[3] = { NULL, "inf1", "inf2" };

static void prior_set(FAKE *f, int p, int i)
{
    if (priorPdr[p] != NULL) {
        fk_set(f, TO_PDR, priorPdr[p]);
    }
    if (priorInf[i] != NULL) {
        fk_set(f, TO_INF, priorInf[i]);
    }
}

/* How many changing operations a whole run of version 2 makes from the
 * state p, i, and at which of them its marker goes (it completes). */
static int ops_of(int p, int i, int *commit)
{
    FAKE f;

    reset(&f);
    prior_set(&f, p, i);
    (void)stage(&f);
    *commit = f.MarkGone;
    return f.Ops;
}

/* A prior state that is a whole pair, or a port driver alone: the INF is
   then never to be found beside another package's port driver. */
static int whole(int p, int i)
{
    return priorInf[i] == NULL || (priorPdr[p] != NULL && priorPdr[p][3] == priorInf[i][3]);
}

/* A run of version 2 from p, i, stopped by a crash at its op c, its
   deletions not written through lost when lose is set. */
static void crashed(FAKE *f, int p, int i, int c, int lose)
{
    reset(f);
    prior_set(f, p, i);
    f->Watch = whole(p, i);
    f->LoseDrops = lose;
    f->CrashAt = c;
    (void)stage(f);
}

/* After a stopped run (its deletions kept, then lost), the next with
   another package whose INF fails, and the same with the stopped run's own
   package: the pair the stopped run found is back, whole, with nothing
   left beside it, or the stopped run's own pair when it stopped after its
   marker was sealed (it had completed). Then one that completes: its pair
   and nothing else. And a second stopped run, at every point, before the
   one whose INF fails. At no step, the crashes' included, is the INF found
   beside a port driver it did not come with. */
static void stopped_runs(void)
{
    FAKE f;
    INST_PDR_RUN r;
    char what[160];
    const char *bp;
    const char *bi;
    const char *bp2;
    const char *bi2;
    int p;
    int i;
    int c;
    int d;
    int n;
    int m;
    int v;
    int lose;
    int commit;
    int commit2;

    for (lose = 0; lose < 2; lose++) {
        for (p = 0; p < 3; p++) {
            for (i = 0; i < 3; i++) {
                n = ops_of(p, i, &commit);
                sprintf(what, "prior %d/%d: a run that changes a file completes "
                        "by its marker", p, i);
                CHECK((p == 2 && i == 2) || commit > 0, what);
                for (c = 1; c <= n; c++) {
                    bp = c > commit ? "pdr2" : priorPdr[p];
                    bi = c > commit ? "inf2" : priorInf[i];
                    for (v = 2; v <= 3; v++) {
                        crashed(&f, p, i, c, lose);
                        next_run(&f, v);
                        f.FailPut = PKG_INF;
                        r = stage(&f);
                        sprintf(what, "lose %d prior %d/%d crash at %d, then version %d "
                                "failing at its INF: the pair found, whole", lose, p, i,
                                c, v);
                        CHECK(((r.Ok == INST_PDR_STOP && exactly(&f, bp, bi)) ||
                               (r.Ok == INST_PDR_OK && v == 2 &&
                                exactly(&f, "pdr2", "inf2"))) && f.Mismatch == 0, what);
                    }

                    crashed(&f, p, i, c, lose);
                    next_run(&f, 3);
                    f.SameErr = TO_PDR;
                    r = stage(&f);
                    sprintf(what, "lose %d prior %d/%d crash at %d, then a comparison "
                            "not read: the pair found, whole", lose, p, i, c);
                    CHECK(r.Ok == INST_PDR_STOP && exactly(&f, bp, bi) && f.Mismatch == 0, what);

                    crashed(&f, p, i, c, lose);
                    next_run(&f, 3);
                    r = stage(&f);
                    sprintf(what, "lose %d prior %d/%d crash at %d, then version 3: its "
                            "pair and nothing else", lose, p, i, c);
                    CHECK(r.Ok == INST_PDR_OK && exactly(&f, "pdr3", "inf3") && f.Mismatch == 0,
                          what);

                    /* The run after the crash stopped too, at any point, then
                     * one more that fails at its INF. */
                    crashed(&f, p, i, c, lose);
                    next_run(&f, 3);
                    (void)stage(&f);
                    m = f.Ops;
                    commit2 = f.MarkGone;
                    for (d = 1; d <= m; d++) {
                        bp2 = d > commit2 ? "pdr3" : bp;
                        bi2 = d > commit2 ? "inf3" : bi;
                        crashed(&f, p, i, c, lose);
                        next_run(&f, 3);
                        f.CrashAt = d;
                        (void)stage(&f);
                        next_run(&f, 4);
                        f.FailPut = PKG_INF;
                        r = stage(&f);
                        sprintf(what, "lose %d prior %d/%d crashes at %d and %d, then "
                                "version 4 failing: the pair found, whole", lose, p, i,
                                c, d);
                        CHECK(r.Ok == INST_PDR_STOP && exactly(&f, bp2, bi2) && f.Mismatch == 0,
                              what);
                    }
                }
            }
        }
    }
}

/* Any one operation failing: the run ends with its pair in place or the
 * prior pair back; anything it could not tidy is tidied by the next run. */
static void failed_ops(void)
{
    FAKE f;
    INST_PDR_RUN r;
    char what[160];
    int p;
    int i;
    int k;
    int n;
    int ok;

    for (p = 0; p < 3; p++) {
        for (i = 0; i < 3; i++) {
            n = ops_of(p, i, &k);
            for (k = 1; k <= n; k++) {
                reset(&f);
                prior_set(&f, p, i);
                f.Watch = whole(p, i);
                f.FailAt = k;
                r = stage(&f);
                sprintf(what, "prior %d/%d op %d fails: the new pair or the "
                        "prior", p, i, k);
                CHECK((r.Ok == INST_PDR_OK && has(&f, TO_PDR, "pdr2") &&
                       has(&f, TO_INF, "inf2") && absent(&f, markName[0]) &&
                       absent(&f, markName[1]) && absent(&f, markName[2]) &&
                       absent(&f, markName[3])) ||
                      (r.Ok == INST_PDR_OK && has(&f, TO_PDR, "pdr2") &&
                       has(&f, TO_INF, "inf2") && r.Stuck == 0) ||
                      (r.Ok == INST_PDR_STOP && r.Stuck == 0 &&
                       exactly(&f, priorPdr[p], priorInf[i])) ||
                      (r.Ok == INST_PDR_STOP && r.Stuck != 0), what);
                ok = r.Ok == INST_PDR_OK;
                next_run(&f, 3);
                f.FailPut = PKG_INF;
                r = stage(&f);
                sprintf(what, "prior %d/%d op %d failed, version 3 failing "
                        "next: the pair the failed run ended with", p, i, k);
                CHECK(r.Ok == INST_PDR_STOP &&
                      (ok ? exactly(&f, "pdr2", "inf2") :
                            exactly(&f, priorPdr[p], priorInf[i])) && f.Mismatch == 0, what);
                next_run(&f, 3);
                r = stage(&f);
                sprintf(what, "prior %d/%d op %d failed, version 3 next: its "
                        "pair and nothing else", p, i, k);
                CHECK(r.Ok == INST_PDR_OK && exactly(&f, "pdr3", "inf3") && f.Mismatch == 0,
                      what);
            }
        }
    }
}

/* An INF copy that fails, and then any one operation of the putting back
 * failing too, or the machine stopping at it (its deletions kept, then
 * lost): what could not be put back keeps the marker, so the next run,
 * whose INF fails as well, ends with the prior pair, and the one after it
 * with its own pair and nothing else; the INF is at no step beside a port
 * driver it did not come with. */
static void failed_back(void)
{
    FAKE f;
    INST_PDR_RUN r;
    char what[160];
    int p;
    int i;
    int k;
    int n;
    int ok;
    int how;

    for (how = 0; how < 3; how++) {
        for (p = 0; p < 3; p++) {
            for (i = 0; i < 3; i++) {
                reset(&f);
                prior_set(&f, p, i);
                f.FailPut = PKG_INF;
                (void)stage(&f);
                n = f.Ops;
                for (k = 1; k <= n; k++) {
                    reset(&f);
                    prior_set(&f, p, i);
                    f.Watch = whole(p, i);
                    f.FailPut = PKG_INF;
                    if (how == 0) {
                        f.FailAt = k;
                    } else {
                        f.CrashAt = k;
                        f.LoseDrops = how - 1;
                    }
                    r = stage(&f);
                    ok = r.Ok == INST_PDR_OK;
                    next_run(&f, 3);
                    f.FailPut = PKG_INF;
                    r = stage(&f);
                    sprintf(what, "how %d prior %d/%d INF fails, op %d too, version 3 "
                            "failing next: the pair found, whole", how, p, i, k);
                    CHECK(r.Ok == INST_PDR_STOP &&
                          (ok ? exactly(&f, "pdr2", "inf2") :
                                exactly(&f, priorPdr[p], priorInf[i])) && f.Mismatch == 0, what);
                    next_run(&f, 3);
                    r = stage(&f);
                    sprintf(what, "how %d prior %d/%d INF fails, op %d too, version 3 "
                            "next: its pair and nothing else", how, p, i, k);
                    CHECK(r.Ok == INST_PDR_OK && exactly(&f, "pdr3", "inf3") && f.Mismatch == 0,
                          what);
                }
            }
        }
    }
}

/* Any operation failing, then any later operation of the same run (the
   putting back's among them) failing too, then a run with no restart
   between (what the first left not written through still not written
   through) stopped at any of its operations with those changes lost: the
   INF at no step beside a port driver it did not come with, and the run
   after it, its INF failing, ends with a whole pair. */
static void failed_then_stopped(void)
{
    FAKE f;
    INST_PDR_RUN r;
    char what[160];
    int p;
    int i;
    int k;
    int k2;
    int d;
    int n;
    int n2;
    int m;
    int commit;

    for (p = 0; p < 3; p++) {
        for (i = 0; i < 3; i++) {
            if (!whole(p, i)) {
                continue;
            }
            n = ops_of(p, i, &commit);
            for (k = 1; k <= n; k++) {
                reset(&f);
                prior_set(&f, p, i);
                f.FailAt = k;
                (void)stage(&f);
                n2 = f.Ops;
                for (k2 = k + 1; k2 <= n2; k2++) {
                    reset(&f);
                    prior_set(&f, p, i);
                    f.FailAt = k;
                    f.FailAt2 = k2;
                    (void)stage(&f);
                    next_run(&f, 3);
                    f.FailPut = PKG_INF;
                    (void)stage(&f);
                    m = f.Ops;
                    for (d = 1; d <= m; d++) {
                        reset(&f);
                        prior_set(&f, p, i);
                        f.Watch = 1;
                        f.FailAt = k;
                        f.FailAt2 = k2;
                        (void)stage(&f);
                        next_run(&f, 3);
                        f.FailPut = PKG_INF;
                        f.CrashAt = d;
                        f.LoseDrops = 1;
                        (void)stage(&f);
                        next_run(&f, 4);
                        f.FailPut = PKG_INF;
                        r = stage(&f);
                        sprintf(what, "prior %d/%d ops %d and %d failed, the next run stopped at %d: "
                                "a whole pair, the INF never beside another port driver", p, i, k, k2, d);
                        CHECK(r.Ok == INST_PDR_STOP &&
                              (exactly(&f, priorPdr[p], priorInf[i]) || exactly(&f, "pdr2", "inf2")) &&
                              f.Mismatch == 0, what);
                    }
                }
            }
        }
    }
}

/* The recovery alone, as the engine runs it before it looks at the
   package: a package with neither file, or with one, runs nothing else. */
static INST_PDR_RUN recover_only(FAKE *f)
{
    INST_PDR_IO io;
    INST_PDR_PATHS pp;
    INST_PDR_RUN run;
    int i;

    io.Ctx = f;
    io.State = fk_state;
    io.Same = fk_same;
    io.Put = fk_put;
    io.Move = fk_move;
    io.Drop = fk_drop;
    io.Mark = fk_mark;
    io.Flush = fk_flush;
    io.Seal = fk_seal;
    io.Sealed = fk_sealed;
    pp.Out[INST_PDR_PDR] = OUT_PDR;
    pp.Out[INST_PDR_INF] = OUT_INF;
    pp.Pkg[INST_PDR_PDR] = PKG_PDR;
    pp.To[INST_PDR_PDR] = TO_PDR;
    pp.Old[INST_PDR_PDR] = OLD_PDR;
    pp.Pkg[INST_PDR_INF] = PKG_INF;
    pp.To[INST_PDR_INF] = TO_INF;
    pp.Old[INST_PDR_INF] = OLD_INF;
    for (i = 0; i < INST_PDR_MARKS; i++) {
        pp.Mark[i] = markName[i];
    }
    memset(&run, 0, sizeof(run));
    run.Failed = INST_PDR_NONE;
    (void)inst_pdr_recover(&io, &pp, &run);
    return run;
}

/* The uninstall, as the engine runs it. */
static INST_PDR_RUN remove_only(FAKE *f)
{
    INST_PDR_IO io;
    INST_PDR_PATHS pp;
    INST_PDR_RUN run;
    int i;

    io.Ctx = f;
    io.State = fk_state;
    io.Same = fk_same;
    io.Put = fk_put;
    io.Move = fk_move;
    io.Drop = fk_drop;
    io.Mark = fk_mark;
    io.Flush = fk_flush;
    io.Seal = fk_seal;
    io.Sealed = fk_sealed;
    pp.Out[INST_PDR_PDR] = OUT_PDR;
    pp.Out[INST_PDR_INF] = OUT_INF;
    pp.Pkg[INST_PDR_PDR] = TO_PDR;
    pp.To[INST_PDR_PDR] = TO_PDR;
    pp.Old[INST_PDR_PDR] = OLD_PDR;
    pp.Pkg[INST_PDR_INF] = TO_INF;
    pp.To[INST_PDR_INF] = TO_INF;
    pp.Old[INST_PDR_INF] = OLD_INF;
    for (i = 0; i < INST_PDR_MARKS; i++) {
        pp.Mark[i] = markName[i];
    }
    (void)inst_pdr_remove(&io, &pp, &run);
    return run;
}

/* What an uninstall starts from: a run of version 2 from p, i, stopped at
   its op c (none: 0) with its changes not written through lost when lose
   is set, or, with seal set, a run whose seal failed (its byte written when
   seal is 2); the package then gone. */
static void before_remove(FAKE *f, int p, int i, int c, int lose, int seal)
{
    int commit;

    if (seal != 0) {
        (void)ops_of(p, i, &commit);
    }
    reset(f);
    prior_set(f, p, i);
    f->Watch = whole(p, i);
    f->LoseDrops = lose;
    f->CrashAt = c;
    if (seal != 0) {
        f->FailAt = commit;
        f->SealWrites = seal == 2;
    }
    (void)stage(f);
    next_run(f, 3);
    fk_del(f, PKG_PDR);
    fk_del(f, PKG_INF);
}

/* The uninstall from every state a run leaves (whole, stopped at each of
   its operations with its changes kept and lost, its seal failed with its
   byte written or not): alone, nothing left; failing at each of its own
   operations, then again, nothing left; stopped at each of its operations
   with what it had not written through lost, then again, nothing left. At
   no step, and after no stop, is an INF found without the port driver it
   came with, from a whole pair or a port driver alone. */
static void remove_runs(void)
{
    FAKE f;
    INST_PDR_RUN r;
    char what[160];
    int p;
    int i;
    int c;
    int n;
    int lose;
    int seal;
    int commit;
    int k;
    int m;
    int last;

    for (seal = 0; seal < 3; seal++) {
        for (lose = 0; lose < 2; lose++) {
            for (p = 0; p < 3; p++) {
                for (i = 0; i < 3; i++) {
                    if (!whole(p, i)) {
                        continue;
                    }
                    n = ops_of(p, i, &commit);
                    if (seal != 0 && commit == 0) {
                        continue;
                    }
                    last = seal != 0 ? 0 : n;
                    for (c = 0; c <= last; c++) {
                        if (seal != 0 && lose != 0) {
                            continue;
                        }
                        before_remove(&f, p, i, c, lose, seal);
                        r = remove_only(&f);
                        m = f.Ops;
                        sprintf(what, "remove: seal %d lose %d prior %d/%d stopped at %d: nothing left",
                                seal, lose, p, i, c);
                        CHECK(r.Ok == INST_PDR_OK && exactly0(&f, NULL, NULL) && f.Mismatch == 0, what);
                        for (k = 1; k <= m; k++) {
                            before_remove(&f, p, i, c, lose, seal);
                            f.FailAt = k;
                            r = remove_only(&f);
                            sprintf(what, "remove: seal %d lose %d prior %d/%d stopped at %d, the uninstall's "
                                    "op %d failing: it says so, the INF never left alone", seal, lose, p, i, c, k);
                            CHECK(r.Ok == INST_PDR_STOP && r.Failed != INST_PDR_NONE && f.Mismatch == 0, what);
                            next_run(&f, 3);
                            fk_del(&f, PKG_PDR);
                            fk_del(&f, PKG_INF);
                            r = remove_only(&f);
                            sprintf(what, "remove: seal %d lose %d prior %d/%d stopped at %d, op %d failed, "
                                    "then again: nothing left", seal, lose, p, i, c, k);
                            CHECK(r.Ok == INST_PDR_OK && exactly0(&f, NULL, NULL) && f.Mismatch == 0, what);
                            before_remove(&f, p, i, c, lose, seal);
                            f.CrashAt = k;
                            f.LoseDrops = 1;
                            (void)remove_only(&f);
                            next_run(&f, 3);
                            fk_del(&f, PKG_PDR);
                            fk_del(&f, PKG_INF);
                            r = remove_only(&f);
                            sprintf(what, "remove: seal %d lose %d prior %d/%d stopped at %d, the uninstall "
                                    "stopped at %d, then again: nothing left", seal, lose, p, i, c, k);
                            CHECK(r.Ok == INST_PDR_OK && exactly0(&f, NULL, NULL) && f.Mismatch == 0, what);
                        }
                    }
                }
            }
        }
    }
}

/* A run stopped at each operation, its changes not written through kept
   and lost, then the recovery alone (a package with neither file or one):
   the pair the stopped run found, or its own when it had sealed, whole,
   and nothing left beside it. */
static void recovery_alone(void)
{
    FAKE f;
    char what[160];
    int p;
    int i;
    int c;
    int n;
    int lose;
    int commit;

    for (lose = 0; lose < 2; lose++) {
        for (p = 0; p < 3; p++) {
            for (i = 0; i < 3; i++) {
                n = ops_of(p, i, &commit);
                for (c = 1; c <= n; c++) {
                    crashed(&f, p, i, c, lose);
                    next_run(&f, 3);
                    fk_del(&f, PKG_PDR);
                    fk_del(&f, PKG_INF);
                    (void)recover_only(&f);
                    sprintf(what, "lose %d prior %d/%d crash at %d, then the recovery with no package: "
                            "the pair found, whole", lose, p, i, c);
                    CHECK(exactly0(&f, c > commit ? "pdr2" : priorPdr[p], c > commit ? "inf2" : priorInf[i]) &&
                          f.Mismatch == 0, what);
                }
            }
        }
    }
}

/* The seal failing, with its byte written or not: nothing undone, both
   pairs whole; the next run finishes a sealed marker or puts back an
   unsealed one, also when it stops at any of its operations. */
static void seal_fails(void)
{
    FAKE f;
    INST_PDR_RUN r;
    char what[160];
    int p;
    int i;
    int commit;
    int writes;
    int d;
    int m;
    const char *bp;
    const char *bi;

    for (writes = 0; writes < 2; writes++) {
        for (p = 0; p < 3; p++) {
            for (i = 0; i < 3; i++) {
                (void)ops_of(p, i, &commit);
                if (commit == 0) {
                    continue;
                }
                bp = writes ? "pdr2" : priorPdr[p];
                bi = writes ? "inf2" : priorInf[i];
                reset(&f);
                prior_set(&f, p, i);
                f.Watch = whole(p, i);
                f.FailAt = commit;
                f.SealWrites = writes;
                r = stage(&f);
                sprintf(what, "seal %d prior %d/%d: a failed seal undoes nothing and says so", writes, p, i);
                CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_MARK && r.Stuck != 0 &&
                      has(&f, TO_PDR, "pdr2") && has(&f, TO_INF, "inf2") && f.Mismatch == 0, what);
                next_run(&f, 3);
                f.FailPut = PKG_INF;
                (void)stage(&f);
                m = f.Ops;
                sprintf(what, "seal %d prior %d/%d: the next run, its INF failing, ends with the pair "
                        "the seal decided", writes, p, i);
                CHECK(exactly(&f, bp, bi) && f.Mismatch == 0, what);
                for (d = 1; d <= m; d++) {
                    reset(&f);
                    prior_set(&f, p, i);
                    f.Watch = whole(p, i);
                    f.FailAt = commit;
                    f.SealWrites = writes;
                    (void)stage(&f);
                    next_run(&f, 3);
                    f.FailPut = PKG_INF;
                    f.CrashAt = d;
                    f.LoseDrops = 1;
                    (void)stage(&f);
                    next_run(&f, 4);
                    f.FailPut = PKG_INF;
                    r = stage(&f);
                    /* a seal byte never written through is lost with the
                       power before the next run writes it through: then
                       the previous pair, whole, is the answer */
                    sprintf(what, "seal %d prior %d/%d: the next run stopped at %d, then one more: "
                            "the pair the seal decided, or the previous one where its byte was lost, "
                            "never a mix", writes, p, i, d);
                    CHECK(r.Ok == INST_PDR_STOP &&
                          (exactly(&f, bp, bi) || exactly(&f, priorPdr[p], priorInf[i])) &&
                          f.Mismatch == 0, what);
                }
            }
        }
    }
}

/* An upgrade whose INF is the bytes it was (only the port driver new):
   the INF still taken away while the port driver moves, at every step and
   after every stop, its changes kept or lost. */
static void same_inf(void)
{
    FAKE f;
    INST_PDR_RUN r;
    char what[160];
    int c;
    int n;
    int lose;
    int commit;

    reset(&f);
    fk_set(&f, PKG_PDR, "pdr3");
    fk_set(&f, TO_PDR, "pdr2");
    fk_set(&f, TO_INF, "inf2");
    f.Watch = 1;
    f.PairPdr = "pdr3";
    f.PairInf = "inf2";
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_OK && has(&f, TO_PDR, "pdr3") && has(&f, TO_INF, "inf2") && f.Mismatch == 0,
          "same INF: the new port driver in, the INF never published beside no port driver");
    n = f.Ops;
    commit = f.MarkGone;
    for (lose = 0; lose < 2; lose++) {
        for (c = 1; c <= n; c++) {
            reset(&f);
            fk_set(&f, PKG_PDR, "pdr3");
            fk_set(&f, TO_PDR, "pdr2");
            fk_set(&f, TO_INF, "inf2");
            f.Watch = 1;
            f.PairPdr = "pdr3";
            f.PairInf = "inf2";
            f.LoseDrops = lose;
            f.CrashAt = c;
            (void)stage(&f);
            next_run(&f, 4);
            f.FailPut = PKG_INF;
            r = stage(&f);
            sprintf(what, "same INF lose %d crash at %d, then version 4 failing: the pair found, whole, "
                    "the INF never beside no port driver", lose, c);
            CHECK(r.Ok == INST_PDR_STOP && exactly(&f, c > commit ? "pdr3" : "pdr2", "inf2") &&
                  f.Mismatch == 0, what);
        }
    }
}

/* ---- two bridges on one system (design record 0063, section 7) --------- */

/* The UAS bridge's names, as the engine makes them from rdcuasio.pdr and
 * rdcuasio.inf: a namespace of their own beside the storage bridge's. */
#define UPKG_PDR    "PACK\\RDCUASIO.PDR"
#define UPKG_INF    "PACK\\RDCUASIO.INF"
#define UTO_PDR     "SYS\\RDCUASIO.PDR"
#define UTO_INF     "INF\\RDCUASIO.INF"
#define UOLD_PDR    "SYS\\RDCUASIO.OLD"
#define UOLD_INF    "INF\\RDCUASIO.OLD"
#define UOUT_PDR    "SYS\\RDCUASIO.NEW"
#define UOUT_INF    "INF\\RDCUASIO.NEW"

static const char *const umarkName[INST_PDR_MARKS] = {
    "SYS\\RDCUASIO.TX0", "SYS\\RDCUASIO.TX1", "SYS\\RDCUASIO.TX2",
    "SYS\\RDCUASIO.TX3"
};

/* The UAS bridge's run over the same file set: staged (remove 0) or the
 * uninstall's (remove 1), each over the UAS bridge's paths alone. */
static INST_PDR_RUN uas_run(FAKE *f, int remove)
{
    INST_PDR_IO io;
    INST_PDR_PATHS pp;
    INST_PDR_RUN run;
    int i;

    io.Ctx = f;
    io.State = fk_state;
    io.Same = fk_same;
    io.Put = fk_put;
    io.Move = fk_move;
    io.Drop = fk_drop;
    io.Mark = fk_mark;
    io.Flush = fk_flush;
    io.Seal = fk_seal;
    io.Sealed = fk_sealed;
    pp.Out[INST_PDR_PDR] = UOUT_PDR;
    pp.Out[INST_PDR_INF] = UOUT_INF;
    pp.Pkg[INST_PDR_PDR] = remove ? UTO_PDR : UPKG_PDR;
    pp.To[INST_PDR_PDR] = UTO_PDR;
    pp.Old[INST_PDR_PDR] = UOLD_PDR;
    pp.Pkg[INST_PDR_INF] = remove ? UTO_INF : UPKG_INF;
    pp.To[INST_PDR_INF] = UTO_INF;
    pp.Old[INST_PDR_INF] = UOLD_INF;
    for (i = 0; i < INST_PDR_MARKS; i++) {
        pp.Mark[i] = umarkName[i];
    }
    if (remove) {
        (void)inst_pdr_remove(&io, &pp, &run);
    } else {
        inst_pdr_stage(&io, &pp, &run);
    }
    return run;
}

/* No UAS bridge's file but its two places' and the package's. */
static int uas_only(FAKE *f, const char *pdr, const char *inf)
{
    int i;

    if (!has(f, UTO_PDR, pdr) || !has(f, UTO_INF, inf) ||
        !absent(f, UOLD_PDR) || !absent(f, UOLD_INF) ||
        !absent(f, UOUT_PDR) || !absent(f, UOUT_INF)) {
        return 0;
    }
    for (i = 0; i < INST_PDR_MARKS; i++) {
        if (!absent(f, umarkName[i])) {
            return 0;
        }
    }
    return 1;
}

/* Each bridge a transaction of its own over its own names: one that fails,
 * or is put back, leaves the other's files as that one's own run left them,
 * at the install and at the uninstall. */
static void two_bridges(void)
{
    FAKE f;
    INST_PDR_RUN r;
    int i;

    /* The storage bridge's INF fails on a first install: its pair is taken
     * away again; the UAS bridge's run after it stages its own pair whole. */
    reset(&f);
    fk_set(&f, UPKG_PDR, "updr2");
    fk_set(&f, UPKG_INF, "uinf2");
    f.FailPut = PKG_INF;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_INF && r.Stuck == 0,
          "two bridges: the storage bridge's INF fails, nothing stuck");
    r = uas_run(&f, 0);
    CHECK(r.Ok == INST_PDR_OK && r.Failed == INST_PDR_NONE &&
          r.Put == ((1U << INST_PDR_PDR) | (1U << INST_PDR_INF)),
          "two bridges: the UAS bridge staged after the storage bridge failed");
    CHECK(uas_only(&f, "updr2", "uinf2") && absent(&f, TO_PDR) &&
          absent(&f, TO_INF) && absent(&f, OLD_PDR) && absent(&f, OLD_INF) &&
          f.Count == 6,
          "two bridges: the UAS pair in place, no storage file left, nothing else");
    for (i = 0; i < INST_PDR_MARKS; i++) {
        CHECK(absent(&f, markName[i]) && absent(&f, umarkName[i]),
              "two bridges: no marker of either left");
    }

    /* The UAS bridge's port driver fails on an upgrade: its earlier pair is
     * put back, and the storage bridge's pair beside it is not touched. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    fk_set(&f, UPKG_PDR, "updr2");
    fk_set(&f, UPKG_INF, "uinf2");
    fk_set(&f, UTO_PDR, "updr1");
    fk_set(&f, UTO_INF, "uinf1");
    f.FailPut = UPKG_PDR;
    r = uas_run(&f, 0);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_PDR && r.Stuck == 0,
          "two bridges: the UAS bridge's port driver fails, nothing stuck");
    CHECK(uas_only(&f, "updr1", "uinf1") && has(&f, TO_PDR, "pdr1") &&
          has(&f, TO_INF, "inf1") && f.Count == 8,
          "two bridges: the UAS pair put back, the storage pair as it was");
    f.FailPut = NULL;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_OK && has(&f, TO_PDR, "pdr2") &&
          has(&f, TO_INF, "inf2") && uas_only(&f, "updr1", "uinf1") &&
          f.Count == 8,
          "two bridges: the storage bridge staged after, the UAS pair kept");

    /* The uninstall: the storage bridge's pair will not go (its first
     * operation fails); the UAS bridge's goes whole all the same. */
    reset(&f);
    fk_del(&f, PKG_PDR);
    fk_del(&f, PKG_INF);
    fk_set(&f, TO_PDR, "pdr2");
    fk_set(&f, TO_INF, "inf2");
    fk_set(&f, UTO_PDR, "updr2");
    fk_set(&f, UTO_INF, "uinf2");
    f.FailAt = 1;
    r = remove_only(&f);
    CHECK(r.Ok == INST_PDR_STOP && has(&f, TO_PDR, "pdr2"),
          "two bridges: the storage bridge's uninstall stopped, its port driver kept");
    f.FailAt = 0;
    r = uas_run(&f, 1);
    CHECK(r.Ok == INST_PDR_OK && absent(&f, UTO_PDR) && absent(&f, UTO_INF) &&
          absent(&f, UOLD_PDR) && absent(&f, UOLD_INF),
          "two bridges: the UAS bridge's pair removed after the storage bridge's stopped");
    CHECK(has(&f, TO_PDR, "pdr2"),
          "two bridges: the storage bridge's port driver still there for the next uninstall");
}

static void test_staged_inf(void)
{
    FAKE f;
    INST_PDR_RUN r;

    reset(&f);
    fk_set(&f, TO_PDR, "previous INF");
    r = run_files(&f, 0, PDR_PREPARE);
    CHECK(r.Ok == INST_PDR_OK && has(&f, TO_PDR, "pdr2") &&
          has(&f, OLD_PDR, "previous INF") && has(&f, markName[0], ""),
          "staging leaves the old copy and unsealed marker until install completion");
    r = run_files(&f, 0, PDR_RECOVER);
    CHECK(r.Ok == INST_PDR_OK && exactly(&f, "previous INF", NULL),
          "install rollback restores the previous staged file and retires sidecars");

    r = run_files(&f, 0, PDR_PREPARE);
    CHECK(r.Ok == INST_PDR_OK, "refresh can be retried after rollback");
    r = run_files(&f, 0, PDR_COMMIT);
    CHECK(r.Ok == INST_PDR_OK && exactly(&f, "pdr2", NULL),
          "successful install keeps the refreshed INF and retires sidecars");

    reset(&f);
    fk_set(&f, OLD_PDR, "previous INF");
    fk_set(&f, OUT_PDR, "interrupted withdrawal");
    r = run_files(&f, 0, PDR_RECOVER);
    CHECK(r.Ok == INST_PDR_OK && exactly(&f, "previous INF", NULL),
          "next setup recovers the copy moved aside before the marker and retires RDN");

    r = run_files(&f, 0, PDR_PREPARE);
    CHECK(r.Ok == INST_PDR_OK, "another refresh leaves an unsealed journal");
    fk_set(&f, OUT_PDR, "interrupted withdrawal");
    r = run_files(&f, 0, PDR_REMOVE);
    CHECK(r.Ok == INST_PDR_OK && exactly(&f, NULL, NULL),
          "uninstall recovers the open refresh and removes its INF and sidecars");

    reset(&f);
    fk_set(&f, TO_PDR, "pdr2");
    fk_set(&f, OLD_PDR, "previous INF");
    fk_set(&f, markName[0], "C");
    r = run_files(&f, 0, PDR_RECOVER);
    CHECK(r.Ok == INST_PDR_OK && exactly(&f, "pdr2", NULL),
          "the next run keeps a sealed refresh and removes its obsolete backup");
}

int main(void)
{
    RdcuHostNoDialogs();
    test_staged_inf();
    {
    FAKE f;
    INST_PDR_RUN r;
    const unsigned int pdrBit = 1U << INST_PDR_PDR;
    const unsigned int infBit = 1U << INST_PDR_INF;

    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    r = run_files(&f, 0, PDR_STAGE);
    CHECK(r.Ok == INST_PDR_OK && r.Put == pdrBit && has(&f, TO_PDR, "pdr2"),
          "single staged INF can be refreshed through the journal");
    CHECK(absent(&f, OLD_PDR) && absent(&f, TO_INF),
          "single-file update retires its backup without touching the other slot");
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    f.FailPut = PKG_PDR;
    r = run_files(&f, 0, PDR_STAGE);
    CHECK(r.Ok == INST_PDR_STOP && has(&f, TO_PDR, "pdr1"),
          "failed staged INF refresh restores the original file");

    /* First install: both files put and kept, nothing left beside them. */
    reset(&f);
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_OK && r.Failed == INST_PDR_NONE,
          "first install: both in place");
    CHECK_EQ(r.Put, pdrBit | infBit, "first install: both put");
    CHECK_EQ(r.Restored, 0, "first install: none put back");
    CHECK_EQ(r.Recovered, 0, "first install: nothing a stopped run left");
    CHECK_EQ(r.Stuck, 0, "first install: nothing left as it was not found");
    CHECK_EQ(r.Steps, 0, "first install: nothing in use");
    CHECK(exactly(&f, "pdr2", "inf2"),
          "first install: the package's bytes at both places, no copy left");

    /* Upgrade: both replaced, the previous copies gone once both are in. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_OK, "upgrade: both in place");
    CHECK_EQ(r.Put, pdrBit | infBit, "upgrade: both put");
    CHECK(exactly(&f, "pdr2", "inf2"),
          "upgrade: the package's bytes, the previous files gone");

    /* The port driver's copy fails on a first install: no INF. */
    reset(&f);
    f.FailPut = PKG_PDR;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_PDR,
          "pdr fails: the run stops at the port driver");
    CHECK(exactly(&f, NULL, NULL),
          "pdr fails: nothing published, nothing left");
    CHECK_EQ(r.Put, 0, "pdr fails: nothing kept");

    /* The port driver's copy fails on an upgrade: the previous pair stays. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.FailPut = PKG_PDR;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_PDR,
          "pdr fails on an upgrade: the run stops");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "pdr fails on an upgrade: the previous pair, no copy left");
    CHECK_EQ(r.Restored, pdrBit | infBit,
             "pdr fails on an upgrade: both previous files put back");

    /* The INF's copy fails on an upgrade: both previous files are back. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.FailPut = PKG_INF;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_INF,
          "inf fails on an upgrade: the run stops at the INF");
    CHECK_EQ(r.Put, 0, "inf fails on an upgrade: nothing kept");
    CHECK_EQ(r.Restored, pdrBit | infBit,
             "inf fails on an upgrade: both previous files put back");
    CHECK_EQ(r.Stuck, 0, "inf fails on an upgrade: nothing left");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "inf fails on an upgrade: the previous pair, no copy left");

    /* The INF's copy fails on a first install: the new port driver goes
     * too, so no half pair is left. */
    reset(&f);
    f.FailPut = PKG_INF;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_INF,
          "inf fails on a first install: the run stops at the INF");
    CHECK(exactly(&f, NULL, NULL),
          "inf fails on a first install: no half pair left");
    CHECK_EQ(r.Stuck, 0, "inf fails on a first install: nothing left over");

    /* A copy that is not the package's bytes is no install: the port
     * driver's. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.BadPut = PKG_PDR;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_PDR,
          "pdr other bytes: not taken as installed");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "pdr other bytes: the previous pair stays");
    CHECK_EQ(r.Put, 0, "pdr other bytes: nothing kept");

    /* So is the INF's. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.BadPut = PKG_INF;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_INF,
          "inf other bytes: not taken as published");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "inf other bytes: the previous pair back");

    /* The port driver already the package's, the INF failing: the port
     * driver is not touched. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr2");
    fk_set(&f, TO_INF, "inf1");
    f.FailPut = PKG_INF;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_INF,
          "pdr already ours: the INF's failure stops the run");
    CHECK_EQ(r.Put, 0, "pdr already ours: nothing put");
    CHECK_EQ(r.Restored, infBit, "pdr already ours: the INF put back");
    CHECK(exactly(&f, "pdr2", "inf1"),
          "pdr already ours: the port driver is left as it was");

    /* Both already the package's: nothing is copied, nothing changed. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr2");
    fk_set(&f, TO_INF, "inf2");
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_OK, "both ours: the pair is in place");
    CHECK_EQ(r.Put, 0, "both ours: nothing put");
    CHECK_EQ(r.Restored, 0, "both ours: nothing put back");
    CHECK(exactly(&f, "pdr2", "inf2"), "both ours: no file changed");

    /* A file in use is a step: the previous pair stays and the run says so. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.FailPut = PKG_PDR;
    f.InUse = 1;
    r = stage(&f);
    CHECK_EQ(r.Steps, 1, "pdr in use: a restart and another run owed");
    CHECK(r.Failed == INST_PDR_PDR, "pdr in use: the run stops");
    CHECK(exactly(&f, "pdr1", "inf1"), "pdr in use: the previous pair stays");

    /* A comparison that cannot be read is never the same: the file is
     * replaced, and a copy that cannot be compared is not kept. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.SameErr = TO_INF;
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_INF,
          "comparison not read: the INF not taken as published");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "comparison not read: the previous pair back");

    /* A marker that cannot be read: nothing is guessed or changed. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.StateErr = markName[0];
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_MARK,
          "marker not read: the run stops");
    CHECK(exactly(&f, "pdr1", "inf1"), "marker not read: no file changed");

    /* Two markers: no run makes them, so nothing is guessed. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    fk_set(&f, markName[0], "");
    fk_set(&f, markName[3], "");
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_MARK,
          "two markers: the run stops");
    CHECK(has(&f, TO_PDR, "pdr1") && has(&f, TO_INF, "inf1") && f.Count == 6,
          "two markers: no file changed");

    /* The marker cannot be made: the files moved aside go back. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, TO_INF, "inf1");
    f.FailAt = 9;   /* the stale Out names 1 and 2, both places written through 3 and 4, aside and written through 5 to 8, the marker 9 */
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_MARK,
          "marker not made: the run stops at it");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "marker not made: the previous pair back");

    /* The case the earlier recovery lost: an upgrade from version 1 to 2
     * stopped with the new port driver in place, its copy and the INF's
     * aside under the marker; a run of version 3 whose INF fails puts
     * back version 1's pair, not version 2's port driver. */
    reset_v(&f, 3);
    fk_set(&f, TO_PDR, "pdr2");
    fk_set(&f, OLD_PDR, "pdr1");
    fk_set(&f, OLD_INF, "inf1");
    fk_set(&f, markName[0], "");
    f.FailPut = PKG_INF;
    r = stage(&f);
    CHECK_EQ(r.Recovered, pdrBit | infBit,
             "1 to 2 stopped, 3 next: version 1's pair put back first");
    CHECK(r.Ok == INST_PDR_STOP && r.Failed == INST_PDR_INF,
          "1 to 2 stopped, 3 next: the INF's failure stops the run");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "1 to 2 stopped, 3 next: version 1's pair, whole");

    /* A completed transaction's copies a run did not take away: they go,
     * the pair stays. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr2");
    fk_set(&f, TO_INF, "inf2");
    fk_set(&f, OLD_PDR, "pdr1");
    fk_set(&f, OLD_INF, "inf1");
    r = stage(&f);
    CHECK(r.Ok == INST_PDR_OK && exactly(&f, "pdr2", "inf2"),
          "copies after a completed run: dropped, the pair kept");

    /* Moved aside before the marker, then stopped: put back first. */
    reset(&f);
    fk_set(&f, TO_PDR, "pdr1");
    fk_set(&f, OLD_INF, "inf1");
    f.FailPut = PKG_INF;
    r = stage(&f);
    CHECK_EQ(r.Recovered, infBit, "stopped before the marker: the INF back");
    CHECK(exactly(&f, "pdr1", "inf1"),
          "stopped before the marker: the previous pair, whole");

    stopped_runs();
    failed_ops();
    failed_back();
    failed_then_stopped();
    recovery_alone();
    seal_fails();
    same_inf();
    remove_runs();
    two_bridges();
    engine_call();

    printf("test_pdr: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
