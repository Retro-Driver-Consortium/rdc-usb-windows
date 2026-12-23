/* A power cut while Setup copies its files, on a real folder: the copies'
 * own code from rdcu_inst_eng.c (stage_ext_routes.py), run up to each step,
 * stopped there, and run again. After a cut only what was flushed is whole:
 * the list goes back to its last commit and a file not flushed loses its
 * end, or its bytes. */
#include <windows.h>
#include <io.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_cls.h"
#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcu_inst_jrnw.h"

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#endif
#define INST_PATH_CHARS 520
#define INST_MY_ARCH INST_ARCH_X86
#define INST_FLAT_LIST "RDCUINST.LST"
#define INST_FLAT_OLD "RDCUINST.OLD"
#define INST_FLAT_WORK "RDCUINST.NEW"
#define FN_RETIRED_LIST "RDCURET.LST"
#define REL_MAX 4

typedef int (*PKG_EACH)(const char *rel, void *ctx);

static int checks, failures;
static char what[200];
#define CHECK(ok, text) do { checks++; if (!(ok)) { failures++; \
    printf("FAIL: %s:%d: %s [%s]\n", __FILE__, __LINE__, text, what); } } while (0)

static INST_ENV envNow;
static char base[MAX_PATH], pkgDir[INST_PATH_CHARS], rootDirAt[INST_PATH_CHARS];
static char srcDir[INST_PATH_CHARS], toolDir[INST_PATH_CHARS];
static const char *flatList, *flatOld, *flatWork;
static int haveDiskCopy, flagChanged, flagSteps, copiedNow;
static char said[8192];
static const char *const relLocal[REL_MAX] = {
    "rdcumidi.inf", "rdcumidi.sys", "nt\\rdcucmf.inf", NULL
};
static const char *const relFlat[REL_MAX] = {
    "rdcuxhci.inf", "rdcuxhci.sys", "USBDRV\\serial\\98-me\\rdcuser9.inf", NULL
};
static const char *const relManual[REL_MAX] = {
    "USBDRV\\serial\\nt-x86\\rdcuser2.inf", "USBDRV\\serial\\nt-x86\\rdcuser.sys",
    "USBDRV\\floppy\\nt-x86\\rdcuflpn.inf", NULL
};

static void out(const char *fmt, ...)
{
    va_list a;
    size_t n = strlen(said);

    va_start(a, fmt);
    _vsnprintf(said + n, sizeof(said) - n - 1, fmt, a);
    said[sizeof(said) - 1] = '\0';
    va_end(a);
}
static void logonly(const char *fmt, ...) { (void)fmt; }

/* ---- the power ------------------------------------------------------------ */

static jmp_buf power;
static int stepNow, stepCut;            /* the cut comes at this step, 0 none */
static FILE *listFile;
static char listPath[INST_PATH_CHARS], listKept[4096];
static char loose[INST_PATH_CHARS];     /* the copy not yet flushed */

static void step(void)
{
    if (++stepNow == stepCut) longjmp(power, 1);
}

static FILE *cut_open(const char *path, const char *mode)
{
    FILE *f = fopen(path, mode);

    if (mode[0] == 'w') {
        listFile = f;
        strcpy(listPath, path);
        listKept[0] = '\0';
    }
    return f;
}
static int cut_close(FILE *f)
{
    if (f == listFile) listFile = NULL;
    return fclose(f);
}
static int cut_commit(int fd)
{
    FILE *f;
    size_t n;

    (void)fd;
    step();
    CHECK(loose[0] == '\0', "no list line is committed over a copy not flushed");
    f = fopen(listPath, "r");
    CHECK(f != NULL, "read the list as committed");
    if (f == NULL) return -1;
    n = fread(listKept, 1, sizeof(listKept) - 1, f);
    listKept[n] = '\0';
    fclose(f);
    step();
    return 0;
}

int inst_jrnw_copy(const char *from, const char *to, int failIfExists, int nt)
{
    const char *leaf = strrchr(to, '\\') + 1;

    step();
    CHECK(strstr(listKept, leaf) != NULL,
          "a file's line is on the disk before the file is copied");
    if (!CopyFileA(from, to, failIfExists)) return 0;
    if (nt) strcpy(loose, to);
    step();
    return 1;
}
int inst_jrnw_flush_name(const char *path, int nt)
{
    (void)nt;
    if (lstrcmpiA(path, loose) == 0) loose[0] = '\0';
    step();
    return 1;
}
static BOOL cut_move(const char *from, const char *to)
{
    BOOL ok;

    step();
    ok = MoveFileA(from, to);
    step();
    return ok;
}

static void put_bytes(const char *path, const char *bytes, size_t n)
{
    FILE *f;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    f = fopen(path, "wb");
    CHECK(f != NULL && fwrite(bytes, 1, n, f) == n, "write a fixture file");
    if (f != NULL) fclose(f);
}
static char *get_bytes(const char *path, size_t *n)
{
    static char b[4096];
    FILE *f = fopen(path, "rb");

    *n = 0;
    if (f == NULL) return NULL;
    *n = fread(b, 1, sizeof(b), f);
    fclose(f);
    return b;
}

#define FORMS 5
/* What a cut leaves of a file that was not flushed. */
static void lose(const char *path, int form)
{
    size_t n;
    char *b = get_bytes(path, &n);

    if (b == NULL) return;
    switch (form) {
    case 0: DeleteFileA(path); break;
    case 1: put_bytes(path, b, 0); break;
    case 2: put_bytes(path, b, n / 2); break;
    case 3: memset(b, 0, n); put_bytes(path, b, n); break;
    default: memset(b + n / 2, 0, n - n / 2); put_bytes(path, b, n); break;
    }
}

/* ---- what the engine's copies call --------------------------------------- */

static void join(char *to, size_t cap, const char *a, const char *b)
{
    _snprintf(to, cap - 1, "%s\\%s", a, b);
    to[cap - 1] = '\0';
}
static int serial_inf_name(const char *path);
static const char *const *rels(void) { return haveDiskCopy ? relManual : envNow.Nt ? relLocal : relFlat; }
static void pkg_src(const char *rel, char *path, size_t cap) { join(path, cap, pkgDir, rel); }
static int serialLeftOut;       /* this run's choice, 98 SE and ME */
static int package_files(PKG_EACH each, void *ctx)
{
    int i;

    for (i = 0; rels()[i] != NULL; i++) {
        if (serialLeftOut && serial_inf_name(rels()[i])) continue;
        if (!each(rels()[i], ctx)) return 0;
    }
    return 1;
}
static int package_tag(INST_U32 *tag) { *tag = 0x528258A6UL; return 1; }
static int local_dir(char *dir, size_t cap) { inst_copy(dir, rootDirAt, cap); return 1; }
static int devicepath_update(const char *dir) { (void)dir; return 1; }
static int have_disk_offer(const char *local, const char *rel) { (void)local; (void)rel; return 1; }
static int serial_inf_shipped(const char *hash) { (void)hash; return 1; }

/* flat_inf_copy's own write: a cut in it leaves the first half. */
static HANDLE infFile = INVALID_HANDLE_VALUE;

static int infWrites;

/* The install folder as 98 SE and ME name it: this drive may have no short
 * names, and without one the INF is copied as it is. */
static DWORD cut_short(const char *path, char *out, DWORD cap)
{
    (void)path;
    inst_copy(out, "C:\\RDCUSB", cap);
    return (DWORD)strlen(out);
}
static BOOL cut_write(HANDLE h, const void *bytes, DWORD n, DWORD *put, void *o)
{
    DWORD half;

    infFile = h;
    infWrites++;
    step();
    (void)WriteFile(h, bytes, n / 2, &half, NULL);
    step();
    if (!WriteFile(h, (const char *)bytes + half, n - half, put, o)) return FALSE;
    *put += half;
    infFile = INVALID_HANDLE_VALUE;
    return TRUE;
}
static int other_hash(const char *path, char hex[65])
{
    size_t n;
    char *b = get_bytes(path, &n);

    if (b == NULL) return GetFileAttributesA(path) == 0xFFFFFFFFUL ? 0 : -1;
    inst_sha256((const unsigned char *)b, n, hex);
    return 1;
}

#define fopen cut_open
#define fclose cut_close
#define _commit cut_commit
#define MoveFileA cut_move
#define WriteFile cut_write
#define GetShortPathNameA cut_short
#include "ext_cut_body.h"
#undef fopen
#undef fclose
#undef _commit
#undef MoveFileA
#undef WriteFile
#undef GetShortPathNameA

/* ---- the cases ----------------------------------------------------------- */

static void wipe(const char *dir)
{
    char p[INST_PATH_CHARS];
    WIN32_FIND_DATAA fd;
    HANDLE h;

    CHECK(strncmp(dir, base, strlen(base)) == 0, "only the test's own folder is emptied");
    if (strncmp(dir, base, strlen(base)) != 0) return;
    join(p, sizeof(p), dir, "*.*");
    h = FindFirstFileA(p, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
            join(p, sizeof(p), dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) wipe(p);
            else { SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL); DeleteFileA(p); }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

static void begin(int manual, int nt)
{
    char p[INST_PATH_CHARS], text[64];
    int i;

    wipe(rootDirAt);
    wipe(toolDir);
    wipe(pkgDir);
    envNow.Nt = nt;
    flat_select(manual);
    stepNow = stepCut = 0;
    loose[0] = said[0] = '\0';
    listFile = NULL;
    for (i = 0; rels()[i] != NULL; i++) {
        join(p, sizeof(p), pkgDir, rels()[i]);
        (void)offer_parent(p);
        sprintf(text, "[SourceDisksNames]\r\n%d=%%Disk%%,,,\r\n", i + 1);
        put_bytes(p, text, strlen(text));
    }
}

static int run(int manual) { said[0] = '\0'; return manual ? make_flat_copy() : make_local_copy(); }

/* Every file whole, the list complete, no staging folder. */
static int whole(int manual)
{
    char from[INST_PATH_CHARS], to[INST_PATH_CHARS], staged[INST_PATH_CHARS];
    const char *dir = manual ? toolDir : srcDir;
    int flat = !manual && !envNow.Nt;
    int i;

    for (i = 0; rels()[i] != NULL; i++) {
        if (serialLeftOut && serial_inf_name(rels()[i])) continue;
        join(from, sizeof(from), pkgDir, rels()[i]);
        join(to, sizeof(to), dir, flat ? inst_pkg_stage_rel(rels()[i], staged, sizeof(staged)) : rels()[i]);
        if (flat ? !flat_file_matches(rels()[i], to, 0) : !same_file(from, to)) return 0;
    }
    if (manual || flat) join(to, sizeof(to), toolDir, flatWork);
    else { inst_copy(to, srcDir, sizeof(to)); strcat(to, ".NEW"); }
    return local_committed(dir) == 1 && GetFileAttributesA(to) == 0xFFFFFFFFUL;
}

static void every_cut(int manual, int nt, int dropSerial)
{
    int cut, form, steps;

    begin(manual, nt);
    sprintf(what, "manual %d nt %d, no cut", manual, nt);
    CHECK(run(manual) && whole(manual), "an uncut run makes the copy");
    steps = stepNow;
    CHECK(steps > 12, "the run has steps to stop at");
    CHECK(run(manual) && whole(manual), "a second run accepts it");
    for (cut = 1; cut <= steps; cut++) {
        for (form = 0; form < FORMS; form++) {
            serialLeftOut = 0;
            begin(manual, nt);
            sprintf(what, "manual %d nt %d, cut at %d of %d, form %d", manual, nt, cut, steps, form);
            stepCut = cut;
            if (setjmp(power) == 0) {
                (void)run(manual);
                CHECK(0, "the cut comes");
            }
            stepCut = 0;
            if (listFile != NULL) {
                fclose(listFile);
                listFile = NULL;
                put_bytes(listPath, listKept, strlen(listKept));
            }
            if (infFile != INVALID_HANDLE_VALUE) {
                CloseHandle(infFile);
                infFile = INVALID_HANDLE_VALUE;
            }
            if (loose[0] != '\0') lose(loose, form);
            loose[0] = '\0';
            serialLeftOut = dropSerial;
            CHECK(run(manual) && whole(manual), "the next run completes the copy");
        }
    }
}

/* The folder an earlier Setup left: the files there, the list lost. */
static void lost_list(void)
{
    char p[INST_PATH_CHARS], lst[INST_PATH_CHARS];
    static const char zeros[40];
    int list, form, k;

    for (list = 0; list < 3; list++) {
        for (form = 0; form <= FORMS; form++) {
            begin(0, 1);
            sprintf(what, "lost list %d, form %d", list, form);
            CHECK(run(0), "make the copy");
            join(lst, sizeof(lst), srcDir, "RDCUINST.LST");
            if (list == 0) DeleteFileA(lst);
            if (list == 1) put_bytes(lst, zeros, sizeof(zeros));
            /* list 2: whole, its END on the disk, with a file cut short. */
            for (k = 0; k < 3 && form < FORMS; k++) {
                join(p, sizeof(p), srcDir, relLocal[k]);
                lose(p, form);
            }
            join(p, sizeof(p), srcDir, "rdcumidi.PNF");
            put_bytes(p, "precompiled", 11);
            CHECK(run(0) && whole(0), "the next run replaces Setup's own unfinished copy");
        }
    }
    /* A Have Disk copy an earlier Setup put in place whose list was lost,
     * and a staging folder that holds only empty folders. */
    for (list = 0; list < 2; list++) {
        begin(1, 1);
        sprintf(what, "Have Disk list lost %d", list);
        CHECK(run(1), "make the copy");
        join(lst, sizeof(lst), toolDir, flatList);
        put_bytes(lst, zeros, list ? sizeof(zeros) : 0);
        join(p, sizeof(p), toolDir, relManual[1]);
        lose(p, 4);
        CHECK(run(1) && whole(1), "the next run replaces the copy");
        join(p, sizeof(p), toolDir, "RDCUHD.NEW\\USBDRV\\serial\\nt-x86");
        (void)make_dirs(p);
        CHECK(run(1) && whole(1), "empty staging folders do not stop a run");
        /* A finished folder keeps what Windows made in it. */
        begin(0, 1);
        CHECK(run(0), "make the copy");
        join(p, sizeof(p), srcDir, relLocal[list]);
        lose(p, list ? 2 : 0);
        join(p, sizeof(p), srcDir, "kept.txt");
        put_bytes(p, "kept", 4);
        CHECK(run(0) && whole(0) && GetFileAttributesA(p) != 0xFFFFFFFFUL,
              "a finished copy is mended in place, not emptied");
    }
    begin(1, 1);
    strcpy(what, "Have Disk, another file in the way");
    CHECK(run(1), "make the copy");
    join(p, sizeof(p), toolDir, flatList);
    put_bytes(p, zeros, sizeof(zeros));
    join(p, sizeof(p), toolDir, relManual[1]);
    put_bytes(p, "bytes of mine", 13);
    CHECK(!run(1) && GetFileAttributesA(p) != 0xFFFFFFFFUL, "a file that is not the package's stays");
    begin(0, 1);
    strcpy(what, "finished copy, another file in the way");
    CHECK(run(0), "make the copy");
    join(p, sizeof(p), srcDir, "rdcumidi.sys");
    put_bytes(p, "bytes of mine", 13);
    CHECK(!run(0), "the run stops, as before");
    {
        size_t n;
        const char *b = get_bytes(p, &n);

        CHECK(b != NULL && n == 13 && memcmp(b, "bytes of mine", 13) == 0, "and that file is not changed");
    }
    /* One entry that is not the package's: nothing is deleted. */
    for (k = 0; k < 5; k++) {
        size_t n;
        char *b;
        int i;

        begin(0, 1);
        sprintf(what, "foreign entry %d", k);
        CHECK(run(0), "make the copy");
        join(lst, sizeof(lst), srcDir, "RDCUINST.LST");
        DeleteFileA(lst);
        if (k == 0) { join(p, sizeof(p), srcDir, "mine.txt"); put_bytes(p, "mine", 4); }
        if (k == 1) { join(p, sizeof(p), srcDir, "nt\\mine.txt"); put_bytes(p, "mine", 4); }
        if (k == 2) { join(p, sizeof(p), srcDir, "mine"); CreateDirectoryA(p, NULL); }
        if (k == 3) { join(p, sizeof(p), srcDir, "rdcumidi.sys"); put_bytes(p, "bytes of mine", 13); }
        if (k == 4) {
            join(p, sizeof(p), srcDir, "rdcumidi.sys");
            b = get_bytes(p, &n);
            b[n] = 'x';
            put_bytes(p, b, n + 1);
        }
        CHECK(!run(0), "the run stops, as before");
        CHECK(GetFileAttributesA(p) != 0xFFFFFFFFUL, "the entry that is not Setup's stays");
        for (i = 0; relLocal[i] != NULL; i++) {
            join(p, sizeof(p), srcDir, relLocal[i]);
            CHECK(GetFileAttributesA(p) != 0xFFFFFFFFUL, "and so does every other file");
        }
    }
    /* The Have Disk staging folder: a file that is not the package's stays. */
    begin(1, 1);
    strcpy(what, "foreign file in the staging folder");
    join(p, sizeof(p), toolDir, flatWork);
    (void)make_dirs(p);
    join(p, sizeof(p), p, "mine.txt");
    put_bytes(p, "mine", 4);
    CHECK(!run(1) && GetFileAttributesA(p) != 0xFFFFFFFFUL, "the run stops and the file stays");
}

int main(void)
{
    char temp[MAX_PATH];
    int i;

    GetTempPathA(sizeof(temp) - 40, temp);
    sprintf(base, "%srdcucut-%lu", temp, (unsigned long)GetCurrentProcessId());
    CreateDirectoryA(base, NULL);
    join(pkgDir, sizeof(pkgDir), base, "pkg");
    join(rootDirAt, sizeof(rootDirAt), base, "win");
    join(toolDir, sizeof(toolDir), base, "tool");
    for (i = 0; relManual[i] != NULL; i++) {
        CHECK(inst_pkg_offer_file(relManual[i]), "the Have Disk names are the package's kind");
    }
    every_cut(0, 1, 0);
    every_cut(1, 1, 0);
    every_cut(1, 0, 0);
    every_cut(0, 0, 0);
    every_cut(0, 0, 1);
    serialLeftOut = 0;
    CHECK(infWrites > 0, "the 98 SE and ME copy writes its INFs itself");
    lost_list();
    wipe(base);
    printf("test_ext_cut: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
