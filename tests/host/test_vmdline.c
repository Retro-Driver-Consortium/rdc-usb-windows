/*
 * test_vmdline.c - SYSTEM.INI's mouse line put right (design record 0292):
 * which text is changed, and Setup's own writer (stage_ehci_routes.py) in a
 * real folder, stopped at each step as a power cut stops it. The start after
 * a cut carries out WININIT.INI as it is on the disk, and SYSTEM.INI must be
 * the old text or the new one.
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <windows.h>
#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_jrn.h"

#define INST_PATH_CHARS 520
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#endif
#define INST_STEP_BEGIN 1
#define INST_STEP_DONE  2
#define INST_STEP_LEFT  4

static char dir[MAX_PATH], sysPath[MAX_PATH], sidePath[MAX_PATH],
            initPath[MAX_PATH], said[2000];
static struct { int Nt, Minor; } envNow = { 0, 10 };
static int flagChanged, flagRestart, flagSteps, cancelled, locked, noLock;
static const char *vmdLeft;
static int vmdDone;

/* ---- the power ------------------------------------------------------------ */

static jmp_buf power;
static int stepNow, stepCut;
static HANDLE sysOpen = INVALID_HANDLE_VALUE, sideOpen = INVALID_HANDLE_VALUE;
static char kept[4096];         /* WININIT.INI as last flushed */
static DWORD keptLen;
static int keptThere, sideGone, writeFails, othersThere;
static int flushFails;          /* which flush of WININIT.INI fails, 0 none */
static int lineStays;           /* the queue's line cannot be taken out */
static const char *slipIn;      /* another program's text, before the write */

static void cut_here(void)
{
    if (++stepNow == stepCut) {
        longjmp(power, 1);
    }
}

static char *get(const char *path, DWORD *n)
{
    static char b[2][4096];
    static int which;
    FILE *f = fopen(path, "rb");

    which = !which;
    *n = 0;
    if (f == NULL) {
        return NULL;
    }
    *n = (DWORD)fread(b[which], 1, sizeof(b[0]) - 1, f);
    b[which][*n] = '\0';
    fclose(f);
    return b[which];
}

static void put(const char *path, const char *text, DWORD n)
{
    FILE *f;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    f = fopen(path, "wb");
    CHECK(f != NULL && fwrite(text, 1, n, f) == n, "write a fixture");
    if (f != NULL) {
        fclose(f);
    }
}

static void keep(void)
{
    char *t = get(initPath, &keptLen);

    keptThere = t != NULL;
    memcpy(kept, t != NULL ? t : "", keptLen);
}

int inst_jrnw_flush_name(const char *path, int nt)
{
    CHECK(!nt, "98's way");
    cut_here();
    if (inst_eq(path, initPath)) {
        if (flushFails != 0 && --flushFails == 0) {
            return 0;
        }
        keep();
    }
    return 1;
}

static HANDLE WINAPI t_open(const char *path, DWORD access, DWORD share,
                            SECURITY_ATTRIBUTES *sa, DWORD how, DWORD attrs,
                            HANDLE t)
{
    HANDLE h;

    if (access & GENERIC_WRITE) {
        cut_here();
    }
    if ((access & GENERIC_WRITE) && slipIn != NULL && inst_eq(path, sysPath)) {
        put(sysPath, slipIn, (DWORD)strlen(slipIn));
        slipIn = NULL;
    }
    h = CreateFileA(path, access, share, sa, how, attrs, t);
    if ((access & GENERIC_WRITE) && h != INVALID_HANDLE_VALUE) {
        *(inst_eq(path, sysPath) ? &sysOpen : &sideOpen) = h;
    }
    return h;
}

static BOOL WINAPI t_write(HANDLE h, const void *bytes, DWORD n, DWORD *done,
                           OVERLAPPED *o)
{
    DWORD half = 0;

    WriteFile(h, bytes, n / 2, &half, o);
    cut_here();
    if (writeFails != 0 && h == sysOpen) {
        writeFails--;
        *done = half;
        return FALSE;
    }
    if (!WriteFile(h, (const char *)bytes + half, n - half, done, o)) {
        return FALSE;
    }
    *done += half;
    cut_here();
    return TRUE;
}

static BOOL WINAPI t_close(HANDLE h)
{
    if (h == sysOpen) {
        sysOpen = INVALID_HANDLE_VALUE;
    } else if (h == sideOpen) {
        sideOpen = INVALID_HANDLE_VALUE;
    }
    return CloseHandle(h);
}

static BOOL WINAPI t_delete(const char *path)
{
    BOOL ok;

    cut_here();
    ok = DeleteFileA(path);
    if (ok && inst_eq(path, sidePath)) {
        sideGone = 1;
    }
    cut_here();
    return ok;
}

static UINT WINAPI t_windir(char *out, UINT cap)
{
    (void)cap;
    strcpy(out, dir);
    return (UINT)strlen(out);
}

static BOOL WINAPI t_profile(const char *section, const char *key,
                             const char *value, const char *path)
{
    BOOL ok;

    if (section != NULL) {
        cut_here();
        if (value == NULL && lineStays) {
            return FALSE;
        }
        if (value != NULL) {
            CHECK(CreateFileA(sysPath, GENERIC_WRITE, 7, NULL, OPEN_EXISTING, 0,
                              NULL) == INVALID_HANDLE_VALUE,
                  "no other program writes SYSTEM.INI while its text is queued");
        }
    }
    ok = WritePrivateProfileStringA(section, key, value, path);
    return section == NULL ? TRUE : ok;
}

/* ---- what the writer calls ------------------------------------------------ */

static void out(const char *fmt, ...)
{
    size_t n = strlen(said);
    va_list a;

    va_start(a, fmt);
    _vsnprintf(said + n, sizeof(said) - n - 1, fmt, a);
    va_end(a);
}
static void logonly(const char *fmt, ...) { (void)fmt; }
static void step(int state, const char *fmt, ...) { (void)state; (void)fmt; }
static int go_on(void) { return !cancelled; }
static HANDLE sys_9x_lock(void)
{
    if (noLock) {
        return NULL;
    }
    locked++;
    return (HANDLE)1;
}
static void sys_9x_unlock(HANDLE m) { (void)m; locked--; }
static void join(char *to, size_t cap, const char *a, const char *b)
{
    _snprintf(to, cap, "%s\\%s", a, b);
}
static int file_exists(const char *path, DWORD *size)
{
    (void)size;
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}
static int same_file(const char *a, const char *b) { (void)a; (void)b; return 0; }
static int inst_jrnw_copy(const char *a, const char *b, int c, int d)
{
    (void)a; (void)b; (void)c; (void)d;
    CHECK(0, "nothing is copied");
    return 0;
}

#define CreateFileA t_open
#define WriteFile t_write
#define CloseHandle t_close
#define DeleteFileA t_delete
#define GetWindowsDirectoryA t_windir
#define WritePrivateProfileStringA t_profile
#include "vmd_routes.h"
#undef CreateFileA
#undef WriteFile
#undef CloseHandle
#undef DeleteFileA
#undef GetWindowsDirectoryA
#undef WritePrivateProfileStringA

/* ---- which text ------------------------------------------------------------ */

#define B "[boot]\r\nmouse.drv=mouse.drv\r\n"
#define E "[386Enh]\r\nmouse=*vmd\r\n"

static const struct {
    const char *Text;
    int State;
    const char *What;
} texts[] = {
    { B E, INST_VMD_FIX, "Windows' own driver" },
    { "[boot]\r\nmouse.drv=rdcmou.drv\r\n" E, INST_VMD_FIX, "WinHID's driver" },
    { "[386enh]\r\n mouse = \"*VMD\" \r\n[Boot]\r\nMOUSE.DRV = C:\\WINDOWS\\SYSTEM\\MOUSE.DRV", INST_VMD_FIX, "case, blanks, quotes, folder, order" },
    { "[boot]\nmouse.drv='mouse.drv'\n[386Enh]\nmouse='*vmd'", INST_VMD_FIX, "line feeds alone and no last one" },
    { B "[386Enh]\r\nmouse=*vmouse, msmouse.vxd\r\n", INST_VMD_NONE, "right already" },
    { B "[386Enh]\r\nmouse=*vmouse\r\n", INST_VMD_NONE, "*vmouse alone" },
    { B "[386Enh]\r\nmouse=*vmd, vendor.vxd\r\n", INST_VMD_NONE, "more than *vmd" },
    { B "[386Enh]\r\nmouse=*vmd2\r\n", INST_VMD_NONE, "a longer name" },
    { B "[386Enh]\r\nmouse=\"*vmd'\r\n", INST_VMD_NONE, "quotes that do not match" },
    { B "[386Enh]\r\n;mouse=*vmd\r\n", INST_VMD_NONE, "a remark" },
    { B "[other]\r\nmouse=*vmd\r\n", INST_VMD_NONE, "another section" },
    { B "[386Enh\r\nmouse=*vmd\r\n", INST_VMD_NONE, "no section" },
    { B "[386Enh]\r\n", INST_VMD_NONE, "no line" },
    { "", INST_VMD_NONE, "an empty file" },
    { "[boot]\r\nmouse.drv=winmouse.drv\r\n" E, INST_VMD_LEFT, "WINUSB's driver" },
    { "[boot]\r\nmouse.drv=vendor.drv\r\nmouse.drv=mouse.drv\r\n" E, INST_VMD_LEFT, "another maker's, the first of two" },
    { "[boot]\r\nmouse.drv=mouse.drv\r\nmouse.drv=vendor.drv\r\n" E, INST_VMD_LEFT, "another maker's, the second of two" },
    { "[boot]\r\nmouse.drv=lmouse.drv\r\n" E, INST_VMD_LEFT, "a name that ends alike" },
    { "[boot]\r\n" E, INST_VMD_LEFT, "no driver" },
    { "[boot.description]\r\nmouse.drv=mouse.drv\r\n" E, INST_VMD_LEFT, "its description is no driver" },
    { "[boot]\r\n[x]\r\n[boot]\r\nmouse.drv=mouse.drv\r\n" E, INST_VMD_LEFT, "a second [boot] is not read" },
    { B E "device=winusb.vxd\r\n", INST_VMD_LEFT, "WINUSB is loaded" },
    { B E "[x]\r\n[386Enh]\r\nDevice = \"c:\\windows\\system\\WinUSB.vxd\"\r\n", INST_VMD_LEFT, "WINUSB by its folder, in a second section" },
    { B E ";device=winusb.vxd\r\n[x]\r\ndevice=winusb.vxd\r\n", INST_VMD_FIX, "WINUSB's line taken out" },
    { B E "device=*vmouse\r\n", INST_VMD_LEFT, "VMOUSE by a line of its own" },
    { B E "device=c:\\dos\\vmouse.vxd\r\n", INST_VMD_LEFT, "VMOUSE's file" },
    { B E "mouse=*vmouse\r\n", INST_VMD_LEFT, "a second mouse line" },
    { B E "[x]\r\n[386Enh]\r\nmouse=*vmd\r\n", INST_VMD_LEFT, "a second one in another section" }
};

static void check_texts(void)
{
    unsigned long at = 0, n = 0, len;
    char cut[300];
    int i;

    for (i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
        len = (unsigned long)strlen(texts[i].Text);
        CHECK_EQ(inst_vmd_line(texts[i].Text, len, &at, &n), texts[i].State,
                 texts[i].What);
        if (texts[i].State == INST_VMD_FIX) {
            sprintf(cut, "%.*s" INST_VMD_OWN "%s", (int)at, texts[i].Text,
                    texts[i].Text + at + n);
            CHECK_EQ(inst_vmd_line(cut, (unsigned long)strlen(cut), &at, &n),
                     INST_VMD_NONE, "a second run finds nothing");
        }
    }
    CHECK_EQ(inst_vmd_line(B E "device=winusb.vxd", sizeof(B E) - 1, &at, &n),
             INST_VMD_FIX, "nothing past the end is read");
}

/* ---- the writer ------------------------------------------------------------ */

#define TAIL "device=*vpd\r\n; a remark\r\n\r\n[x]\r\na= b \r\nend"
static const char oldText[] = B "[386Enh]\r\nmouse= *VMD \r\n" TAIL;
static const char newText[] =
    B "[386Enh]\r\nmouse= *vmouse, msmouse.vxd \r\n" TAIL;
static const char other[] =
    "; mine\r\n[rename]\r\nNUL=C:\\A.TMP\r\nC:\\B.DLL=C:\\B.TMP\r\n"
    "NUL=C:\\C.TMP\r\n\r\n[more]\r\nx=1\r\n";

static int is(const char *path, const char *text)
{
    DWORD n;
    char *t = get(path, &n);

    return text == NULL ? t == NULL :
           t != NULL && n == strlen(text) && memcmp(t, text, n) == 0;
}

static void begin(const char *text, const char *init)
{
    WritePrivateProfileStringA(NULL, NULL, NULL, initPath);
    SetFileAttributesA(sysPath, FILE_ATTRIBUTE_NORMAL);
    SetFileAttributesA(sidePath, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(sidePath);
    DeleteFileA(initPath);
    put(sysPath, text, (DWORD)strlen(text));
    if (init != NULL) {
        put(initPath, init, (DWORD)strlen(init));
    }
    keep();
    stepNow = stepCut = sideGone = writeFails = flushFails = vmdDone = 0;
    flagChanged = flagRestart = flagSteps = cancelled = noLock = vmdSeen = 0;
    vmdLeft = NULL;
    said[0] = '\0';
}

static int failed(void)
{
    return flagSteps && vmdLeft != NULL && strstr(said, vmdLeft) != NULL &&
           strstr(said, "put back") == NULL;
}

/* The next start: WININIT.INI's lines for SYSTEM.INI carried out. */
static void next_start(void)
{
    char *t;
    char line[600];
    DWORD n;
    int i;

    if (sysOpen != INVALID_HANDLE_VALUE) {
        CloseHandle(sysOpen);
    }
    if (sideOpen != INVALID_HANDLE_VALUE) {
        CloseHandle(sideOpen);
    }
    sysOpen = sideOpen = INVALID_HANDLE_VALUE;
    WritePrivateProfileStringA(NULL, NULL, NULL, initPath);
    /* The line not flushed away is there again, and so is the copy's name,
     * over clusters that are no longer its own. */
    if (keptThere) {
        put(initPath, kept, keptLen);
    }
    if (sideGone && keptThere) {
        put(sidePath, "\0\0garbage", 9);
    }
    t = get(initPath, &n);
    othersThere = t != NULL && strstr(t, "NUL=C:\\A.TMP\r\nC:\\B.DLL=C:\\B.TMP\r\n"
                                         "NUL=C:\\C.TMP\r\n") != NULL;
    for (i = 0; i < 2 && t != NULL; i++) {
        char shortS[INST_PATH_CHARS], shortT[INST_PATH_CHARS];

        sys_9x_short(sysPath, shortS, sizeof(shortS));
        sys_9x_short(sidePath, shortT, sizeof(shortT));
        sprintf(line, "%s=%s", i ? shortS : sysPath, i ? shortT : sidePath);
        if (strstr(t, line) != NULL && file_exists(sidePath, NULL)) {
            SetFileAttributesA(sysPath, FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(sysPath);
            CHECK(MoveFileA(sidePath, sysPath), "carried out");
        }
    }
    /* Windows keeps it as WININIT.BAK then. */
    DeleteFileA(initPath);
}

static void every_cut(const char *init)
{
    char now[200];
    int cut, steps;

    begin(oldText, init);
    vmd_run();
    steps = stepNow;
    printf("%d steps\n", steps);
    CHECK(steps > 12, "the run has steps to stop at");
    for (cut = 1; cut <= steps; cut++) {
        begin(oldText, init);
        stepCut = cut;
        if (setjmp(power) == 0) {
            vmd_run();
            CHECK(0, "the cut comes");
        }
        locked = 0;
        stepCut = 0;
        next_start();
        CHECK(init == NULL || othersThere, "the other lines were carried out too");
        sprintf(now, "cut at %d of %d: SYSTEM.INI is whole", cut, steps);
        CHECK(is(sysPath, oldText) || is(sysPath, newText), now);
        sideGone = 0;
        vmd_run();
        CHECK(is(sysPath, newText), "Setup run again puts it right");
    }
}

static void check_run(void)
{
    static const DWORD attrs[] = { FILE_ATTRIBUTE_READONLY,
        FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM,
        FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN };
    char line[1200];
    HANDLE h;
    int i;

    begin(oldText, other);
    CHECK(inst_eng_vmd_plan() != NULL && is(sysPath, oldText) && vmdSeen,
          "the plan says it and changes nothing");
    vmd_run();
    CHECK(is(sysPath, newText), "the value alone is changed");
    CHECK(is(initPath, other), "WININIT.INI is as it was, byte for byte");
    CHECK(!file_exists(sidePath, NULL) && locked == 0, "nothing of the run stays");
    CHECK(flagChanged && flagRestart && vmdDone && !flagSteps && vmdLeft == NULL &&
          strstr(said, "put back in SYSTEM.INI") != NULL, "said, with a restart");
    CHECK(inst_eng_vmd_plan() == NULL, "nothing more to plan");
    flagChanged = flagRestart = 0;
    vmd_run();
    CHECK(is(sysPath, newText) && !flagChanged && !flagRestart,
          "a second run changes nothing");

    begin(B E "device=winusb.vxd\r\n", other);
    CHECK(inst_eng_vmd_plan() == NULL, "WINUSB loaded: not planned");
    vmd_run();
    CHECK(is(sysPath, B E "device=winusb.vxd\r\n") && !flagChanged && said[0] == '\0' &&
          stepNow == 0, "and not touched");
    envNow.Minor = 0;
    begin(oldText, NULL);
    CHECK(inst_eng_vmd_plan() == NULL, "not on 95");
    envNow.Nt = 1;
    envNow.Minor = 10;
    CHECK(inst_eng_vmd_plan() == NULL, "not on NT");
    envNow.Nt = 0;

    begin(oldText, NULL);
    cancelled = 1;
    vmd_run();
    CHECK(is(sysPath, oldText) && !flagChanged, "a cancelled run leaves it");

    for (i = 0; i < 3; i++) {
        begin(oldText, other);
        SetFileAttributesA(sysPath, attrs[i]);
        vmd_run();
        CHECK(is(sysPath, newText) && (GetFileAttributesA(sysPath) &
              ~(DWORD)FILE_ATTRIBUTE_ARCHIVE) == attrs[i],
              "read-only and hidden: done, and as it was");
    }
    /* another program has it: it can be read, or not even that */
    for (i = 0; i < 2; i++) {
        begin(oldText, other);
        SetFileAttributesA(sysPath, attrs[2]);
        CHECK(inst_eng_vmd_plan() != NULL, "planned");
        h = CreateFileA(sysPath, GENERIC_READ, i ? 0 : FILE_SHARE_READ, NULL,
                        OPEN_EXISTING, 0, NULL);
        CHECK(h != INVALID_HANDLE_VALUE, "hold it");
        vmd_run();
        CloseHandle(h);
        CHECK(failed() && is(sysPath, oldText) && is(initPath, other) &&
              !file_exists(sidePath, NULL) && !flagRestart && !flagChanged,
              "in use: said, nothing half done");
        CHECK(GetFileAttributesA(sysPath) == attrs[2], "attributes as before");
    }
    begin(oldText, NULL);
    noLock = 1;
    vmd_run();
    CHECK(failed() && is(sysPath, oldText), "no lock");
    /* another program's line for SYSTEM.INI waits */
    begin(oldText, NULL);
    sprintf(line, "[rename]\r\n%s=C:\\X.TMP\r\n", sysPath);
    put(initPath, line, (DWORD)strlen(line));
    vmd_run();
    CHECK(failed() && is(sysPath, oldText) && is(initPath, line), "is not disturbed");
    /* a WININIT.INI that cannot be written */
    begin(oldText, other);
    SetFileAttributesA(initPath, FILE_ATTRIBUTE_READONLY);
    vmd_run();
    SetFileAttributesA(initPath, FILE_ATTRIBUTE_NORMAL);
    CHECK(failed() && is(sysPath, oldText) && is(initPath, other) &&
          !file_exists(sidePath, NULL), "nothing without the queue");
    /* the write fails: put back, or the queue stays for the next start */
    begin(oldText, other);
    writeFails = 1;
    vmd_run();
    CHECK(failed() && is(sysPath, oldText) && is(initPath, other) &&
          !file_exists(sidePath, NULL) && !flagRestart, "the old text put back");
    begin(oldText, other);
    writeFails = 2;
    CHECK(!vmd_run(), "neither text could be written: the run ends");
    CHECK(vmdLeft == vmdQueued && flagRestart && flagChanged && !is(sysPath, oldText) &&
          !is(sysPath, newText), "and asks for the restart");
    put(sysPath, oldText, (DWORD)strlen(oldText));
    flagRestart = flagSteps = 0;
    vmdLeft = NULL;
    CHECK(vmd_waits() && vmdLeft == vmdQueued && flagRestart && flagSteps,
          "a second run before it ends the same way");
    {
        DWORD n;
        char *t = get(initPath, &n);

        sprintf(line, "%s", t);
        strcpy(strstr(line, "\r\n[more]"), "\r\n[rename]\r\n");
        sprintf(line + strlen(line), "%s=C:\\X.TMP\r\n", sysPath);
        put(initPath, line, (DWORD)strlen(line));
    }
    CHECK(vmd_waits() && file_exists(sidePath, NULL),
          "also beside another program's line for the file");
    begin(oldText, other);
    CHECK(!vmd_waits(), "nothing waits");
    put(sidePath, "half", 4);
    CHECK(!vmd_waits() && vmdLeft == NULL, "a copy without its line does not");
    begin(oldText, other);
    SetFileAttributesA(sysPath, FILE_ATTRIBUTE_READONLY);
    writeFails = 2;
    CHECK(!vmd_run() && !(GetFileAttributesA(sysPath) & FILE_ATTRIBUTE_READONLY),
          "a file to be replaced at the start is not read-only");
    next_start();
    CHECK(is(sysPath, newText), "the next start puts the new one in");
    begin(oldText, other);
    lineStays = 1;
    CHECK(!vmd_run() && vmdLeft == vmdQueued && flagRestart && is(sysPath, newText) &&
          file_exists(sidePath, NULL), "a queue that stays ends the run");
    lineStays = 0;
    /* another program's change after the reading */
    begin(oldText, other);
    slipIn = B E "device=winusb.vxd\r\n";
    vmd_run();
    CHECK(failed() && is(sysPath, B E "device=winusb.vxd\r\n") && is(initPath, other),
          "is kept, and no old text is queued over it");
    /* the queue's line gone from the file, not known to be from the disk */
    for (i = 1; i < 4; i++) {
        begin(oldText, other);
        put(sidePath, "half", 4);
        flushFails = i;
        vmd_run();
        CHECK(i == 1 ? is(sysPath, oldText) && file_exists(sidePath, NULL) :
              i == 2 ? is(sysPath, oldText) && failed() :
              is(sysPath, newText) && file_exists(sidePath, NULL),
              "a flush that fails keeps the copy");
        flushFails = 0;
        put(sysPath, oldText, (DWORD)strlen(oldText));
        flushFails = 1;
        vmd_run();
        CHECK(!file_exists(sidePath, NULL) == (i == 2), "and so does a run after it");
        sideGone = 0;
        next_start();
        CHECK(is(sysPath, oldText) || is(sysPath, newText), "SYSTEM.INI is whole after it");
    }
    /* a side file of a run that was stopped */
    begin(oldText, NULL);
    put(sidePath, "half", 4);
    vmd_run();
    CHECK(is(sysPath, newText) && !file_exists(sidePath, NULL), "a stopped run's copy");
}

int main(void)
{
    char tmp[MAX_PATH];

    GetTempPathA(sizeof(tmp), tmp);
    sprintf(dir, "%svmd%lu", tmp, (unsigned long)GetCurrentProcessId());
    CHECK(CreateDirectoryA(dir, NULL), "a folder of the test's own");
    sprintf(sysPath, "%s\\SYSTEM.INI", dir);
    sprintf(sidePath, "%s\\SYSTEM.IN$", dir);
    sprintf(initPath, "%s\\WININIT.INI", dir);
    check_texts();
    check_run();
    every_cut(other);
    every_cut(NULL);
    begin("", NULL);
    DeleteFileA(sysPath);
    CHECK(RemoveDirectoryA(dir), "the folder goes");
    printf("test_vmdline: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
