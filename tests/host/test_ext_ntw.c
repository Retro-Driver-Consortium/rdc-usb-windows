/* Record 0083: NT route glue with a file store and registry fixture. */
#include "rdcu_nodialog.h"
#include "ext_route_fixture.h"
#include "../installer/rdcu_inst_ntw.h"
#include "../installer/rdcu_inst_stk.h"
#include "../installer/rdcu_inst_wwdm.h"
#include "../installer/rdcu_release.h"
#include "ext_ntw_types.h"

#define KEY_QUERY_VALUE 1
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3
#define FILE_SHARE_READ 1
#define ERROR_INVALID_DATA 13
#define VER_PLATFORM_WIN32_WINDOWS 1
#define VER_PLATFORM_WIN32_NT 2

typedef struct FX_KEY { char path[1024]; } FX_KEY;
typedef struct FX_VAL { HKEY key; char name[128]; DWORD type, n; BYTE data[8192]; } FX_VAL;
static FX_KEY keys[128]; static int keyCount;
static FX_VAL vals[512]; static int valCount;
static char recText[16384];
static const NTW_FRONT *fr;
static int failRegistry, bootKey, failKeyDelete;
static int key_there(const char *p)
{
    int i;
    if (strcmp(p, NTI_BOOT_KEY) == 0) return bootKey ? NTI_PRESENT : NTI_ABSENT;
    for (i = 0; i < keyCount; i++) if (strcmp(keys[i].path, p) == 0) return NTI_PRESENT;
    return NTI_ABSENT;
}
static int key_make(HKEY parent, const char *p, HKEY *k)
{
    char path[1024]; int i;
    if (parent == HKEY_LOCAL_MACHINE) strcpy(path, p);
    else { strcpy(path, ((FX_KEY *)parent)->path); strcat(path, "\\"); strcat(path, p); }
    for (i = 0; i < keyCount; i++) if (strcmp(keys[i].path, path) == 0) { *k = &keys[i]; return 1; }
    CHECK(saved, "record saved before registry write");
    strcpy(keys[keyCount].path, path); *k = &keys[keyCount++]; writes++; return 1;
}
static int key_delete_tree(HKEY k, const char *p)
{
    int i; (void)k;
    if (failKeyDelete && strstr(p, "\\Drivers\\rdcuaud") != NULL) return 0;
    for (i = 0; i < keyCount; i++) if (strstr(keys[i].path, p)) keys[i].path[0] = 0;
    return 1;
}
static LONG fx_set(HKEY k, const char *name, DWORD zero, DWORD t, const BYTE *b, DWORD n)
{
    FX_VAL *v = &vals[valCount++]; (void)zero;
    if (failRegistry) return ERROR_ACCESS_DENIED;
    v->key = k; strcpy(v->name, name); v->type = t; v->n = n; memcpy(v->data, b, n); writes++; return 0;
}
static LONG fx_query(HKEY k, const char *name, LPDWORD reserved, LPDWORD t, LPBYTE b, LPDWORD n)
{
    int i; (void)reserved;
    for (i = valCount - 1; i >= 0; i--) if (vals[i].key == k && strcmp(vals[i].name, name) == 0) {
        if (*n < vals[i].n) return ERROR_MORE_DATA;
        *t = vals[i].type; *n = vals[i].n; memcpy(b, vals[i].data, *n); return 0;
    }
    return ERROR_FILE_NOT_FOUND;
}
static LONG fx_delval(HKEY k, const char *name) { (void)k; (void)name; return ERROR_FILE_NOT_FOUND; }
static LONG fx_close(HKEY k) { (void)k; return 0; }
static LONG fx_open(HKEY a, const char *b, DWORD c, DWORD d, HKEY *e)
{ (void)a; (void)b; (void)c; (void)d; (void)e; return ERROR_FILE_NOT_FOUND; }
#define RegSetValueExA fx_set
#define RegQueryValueExA fx_query
#define RegDeleteValueA fx_delval
#define RegCloseKey fx_close
#define RegOpenKeyExA fx_open
static int file_hash(const char *p, unsigned long *n, char *h) { return fx_hash(p, n, h); }
static int rec_add(int kind, const char *p, unsigned long n, const char *h)
{
    char b[2048]; int len = inst_nt_rec_line(b, sizeof(b), kind, p, n, h);
    if (!len) return 0;
    strcat(recText, b); return 1;
}
static int rec_save(void) { saved = !failSave; return saved; }
static int rec_find(const char *p, int *kind, unsigned long *n, char *h)
{
    return inst_nt_rec_text_find(recText, p, kind, n, h);
}
static int put_file(const char *dir, const char *name, const char *tmp, const unsigned char *b, unsigned long n)
{
    char p[512], h[65]; FX_FILE *f; (void)tmp;
    CHECK(saved, "record saved before file write");
    if (failCopy) return 0;
    sprintf(p, "%s\\%s", dir, name); inst_sha256(b, n, h); f = fx_add(p, h); f->size = n; writes++; return 1;
}
static int install_file(const char *src, const char *dir, const char *name, const char *tmp, int kind, unsigned long *n, char *h)
{
    char p[512]; (void)tmp;
    if (!file_hash(src, n, h)) return 0;
    sprintf(p, "%s\\%s", dir, name);
    if (!rec_add(kind, p, *n, h) || !rec_save() || failCopy) return 0;
    fx_add(p, badCopy ? "changed" : h); writes++; return 1;
}
static void install_dir(const NTW_RUN *r, char *d, size_t n, char *p, size_t m, int *c)
{ (void)r; inst_copy(d, "C:\\INSTALL", n); inst_copy(p, "", m); *c = 0; }
static UINT fx_system(char *p, UINT n) { inst_copy(p, "C:\\WIN\\SYSTEM32", n); return strlen(p); }
#define GetSystemDirectoryA fx_system
static DWORD fx_module(HANDLE h, char *p, DWORD n)
{
    (void)h;
    inst_copy(p, "C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", n);
    return strlen(p);
}
static HANDLE fx_open_file(const char *p, DWORD access, DWORD share, void *sa,
                           DWORD mode, DWORD flags, HANDLE templateFile)
{
    (void)access; (void)share; (void)sa; (void)mode; (void)flags; (void)templateFile;
    return file_state(p) == NTI_PRESENT ? (HANDLE)1 : INVALID_HANDLE_VALUE;
}
static int fx_close_file(HANDLE h) { (void)h; return 1; }
#define GetModuleFileNameA fx_module
#define CreateFileA fx_open_file
#define CloseHandle fx_close_file
static int set_check(const NTW_RUN *r) { (void)r; return 1; }
static int net_read(int *value) { *value = 0; return 1; }
static const char bootPath[] = "C:\\WIN\\SYSTEM32\\drivers\\rdcuboot.sys";
static int boot_read(char *path, size_t cap)
{
    inst_copy(path, bootKey ? bootPath : "", cap);
    return bootKey;
}
static void key_start(const char *path, int *key, int *start,
                      unsigned long *type, unsigned long *value)
{
    (void)path; *key = NTI_ABSENT; *start = NTI_ABSENT; *type = 0; *value = 0;
}
static void ver_read(const char *p, NTW_VER *v) { (void)p; memset(v, 0, sizeof(*v)); }
static int ver_ours(const NTW_VER *v, const char *a, const char *b) { (void)v; (void)a; (void)b; return 0; }
static int delete_later(const char *p) { (void)p; return 0; }
static int set_delete_one(const char *p) { (void)p; return 1; }
static int end_code(int f) { return f ? INST_EXIT_FAILED : INST_EXIT_DONE; }
static int audioAsked;
static int ask(int k, const char *p, int r, int d, char *b, size_t n)
{
    if (k == INST_Q_NTAUDIO) {
        audioAsked++;
        CHECK(strstr(p, "Install USB audio and MIDI?") != NULL, "audio question");
        CHECK_EQ(d, 0, "audio prompt defaults to no");
    }
    (void)r;
    return fx_answer(b, n);
}
static NTW_WINDOW window;
static HANDLE ntwGuard;
static int guarded, takes, gives, stopRead, installCalls, installResult;
const char *inst_eng_wpa_plan(void) { return NULL; }
static int guard_take(void) { ntwGuard = (HANDLE)1; return 1; }

static int run_install(NTW_RUN *r, NTW_PLAN *p, int held)
{
    installCalls++;
    if (held) {
        CHECK(guarded && p == window.Held->Install,
              "install receives the confirmed Summary plan under the guard");
        CHECK(p->Boxes[NTI_T_XHCI] && p->Audio && p->Net && p->In[2] && p->In[5] &&
              p->In[NTW_AUDIO_FIRST], "edited selections reach install");
    }
    r->Changed = installResult != INST_EXIT_FAILED;
    writes += r->Changed;
    return installResult;
}

#include "ext_ntw_body.h"
#include "ext_ntwf_body.h"

/* Where the package holds the file name for NT 3.1 to 4.0, by the
 * installer's table: nt3-4\ or, for a class file, USBDRV\<class>\nt3-4\
 * (maintainers: "95\ and nt3-4\ (Recommended)"); a name the table does
 * not hold is in nt3-4\. */
static void pkg_path_of(const char *name, char *path)
{
    const char *rel = inst_pkg_rel(INST_FAM_NT34, name);

    if (rel != NULL && strncmp(rel, "USBDRV\\", 7) == 0) {
        sprintf(path, "C:\\PKG\\%s", rel);
    } else {
        sprintf(path, "C:\\PKG\\nt3-4\\%s", rel != NULL ? rel : name);
    }
}

static FX_FILE *fx_pkg(const char *name, const char *bytes)
{
    char path[NTI_PATH];

    pkg_path_of(name, path);
    return fx_add(path, bytes);
}

static NTW_RUN run;
static NTW_PLAN plan;
static void reset(void)
{
    fx_reset(); memset(&run, 0, sizeof(run)); memset(&plan, 0, sizeof(plan));
    audioAsked = 0;
    keyCount = valCount = failRegistry = bootKey = failKeyDelete = 0;
    guarded = takes = gives = stopRead = installCalls = 0;
    installResult = INST_EXIT_DONE;
    strcpy(recText, NTI_REC_HEAD "\r\n");
    strcpy(plan.Root, "C:\\PKG"); strcpy(plan.Drv, "C:\\WIN\\SYSTEM32\\drivers"); strcpy(plan.Dir, "C:\\INSTALL");
    answers[0] = "1"; answers[1] = "USB\\VID_0403&PID_6001";
}
static void boot_upgrade(void)
{
    static const char source[] = "C:\\PKG\\BOOT\\CONVERT\\NT\\RDCUBOOT.SYS";
    static const char replacement[] = "new boot image";
    char hash[65];
    int present;

    inst_sha256((const unsigned char *)replacement, sizeof(replacement) - 1, hash);
    for (present = 0; present < 2; present++) {
        reset();
        run.Major = 3;
        run.Minor = 51;
        run.Yes = 1;
        bootKey = 1;
        fx_add(bootPath, "OLD");
        fx_add("C:\\PKG\\BOOT\\SETUP-NT\\NT31\\RDCUBOOT.SYS", "WRONG");
        fx_pkg("rdcuboot.sys", "STALE");
        if (present) {
            FX_FILE *boot = fx_add(source, hash);
            boot->bytes = (char *)replacement;
            boot->size = sizeof(replacement) - 1;
        }

        CHECK(boot_plan_step(&run, &plan), "boot upgrade plan made");
        CHECK(strcmp(plan.BootSource, source) == 0, "NT 3.51 plan selects the full provider");
        plan_say(&plan, 0);
        CHECK(strstr(output, present ? "is replaced by this package's" :
                                       "its file is left as it is (this package has none)") != NULL,
              "plan says whether the matching boot image is present");
        CHECK(rec_save(), "install record saved before the image step");
        CHECK(boot_install_images(&run, &plan), "boot upgrade image step succeeds");
        CHECK_EQ(writes, present, "only the matching BOOT image triggers replacement");
        CHECK_EQ(run.Changed, present, "boot upgrade reports a change only on replacement");
        CHECK(inst_eq(fx_file(bootPath)->sha, present ? hash : "OLD"),
              "installed boot image holds the expected bytes");
    }
}

static void uninstall(int changed)
{
    char tail[80]; FX_FILE *f;
    int n;
    /* Count entries, then seal using the real record format. */
    { char *p = recText; n = 0; while ((p = strchr(p, '\n')) != NULL) { n++; p++; } n--; }
    CHECK(inst_nt_rec_footer(tail, sizeof(tail), n), "seal actual NT record"); strcat(recText, tail);
    CHECK_EQ(inst_nt_rec_whole(recText, strlen(recText)), n, "saved record is whole");
    f = fx_add("C:\\INSTALL\\" NTI_REC_NAME, "record"); f->bytes = recText; f->size = strlen(recText);
    if (changed) fx_add("C:\\WIN\\SYSTEM32\\drivers\\libusb0.sys", "foreign");
    run.Yes = 1; run.Changed = 0;
    CHECK_EQ(run_uninstall(&run), INST_EXIT_DONE, "record uninstall succeeds");
    CHECK_EQ(file_state("C:\\WIN\\SYSTEM32\\drivers\\libusb0.sys"), changed ? 1 : 0, "only unchanged recorded image removed");
    CHECK_EQ(key_there("SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\libusb0"), NTI_ABSENT, "recorded binding removed");
}

static void base_receipt_uninstall(int changed)
{
    const char *image = "C:\\WIN\\SYSTEM32\\drivers\\libusb0.sys";
    const char *inf = "C:\\INSTALL\\rdculib.inf";
    const char *key = "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\libusb0";
    char hash[65];
    unsigned long size;
    HKEY handle;

    reset();
    inst_sha256((const unsigned char *)"old", 3, hash);
    fx_add(image, hash);
    fx_file(image)->bytes = "old";
    fx_file(image)->size = 3;
    inst_sha256((const unsigned char *)"inf", 3, hash);
    fx_add(inf, hash);
    fx_file(inf)->bytes = "inf";
    fx_file(inf)->size = 3;
    CHECK(file_hash(image, &size, hash) && rec_add(NTI_REC_FILE, image, size, hash),
          "seed the old Setup image receipt");
    CHECK(file_hash(inf, &size, hash) && rec_add(NTI_REC_INF, inf, size, hash),
          "seed the old Setup INF receipt");
    CHECK(rec_add(NTI_REC_KEY, key, 0, NULL) && rec_save() &&
          key_make(HKEY_LOCAL_MACHINE, key, &handle), "seed the old hosted binding receipt");
    uninstall(changed);
    CHECK(!file_state(inf), "uninstall deletes the recorded INF");
}

/* Use the package INFs already staged by the host runner. */
static void plan_inf(const char *name, char *bytes, size_t cap)
{
    char path[NTI_PATH];
    FILE *in;
    FX_FILE *f;
    sprintf(path, "..\\nt3-4\\%s", name);
    in = fopen(path, "rb");
    CHECK(in != NULL, "staged plan INF opens");
    if (in == NULL) return;
    pkg_path_of(name, path);
    f = fx_add(path, "fixture INF");
    f->size = fread(bytes, 1, cap - 1, in);
    CHECK(feof(in) && !ferror(in), "read complete plan INF");
    fclose(in);
    bytes[f->size] = '\0';
    f->bytes = bytes;
}

static void audio_plans(void)
{
    static char ctlInf[65536], audioInf[2][8192];
    static const struct {
        int set, audio, noAudio, yes, list, window;
        const char *answer;
        int ok, asks, selected, foreignImage;
    } cases[] = {
        { 0, 0, 0, 0, 0, 0, "",    1, 0, 0, 0 },
        { 0, 1, 0, 0, 1, 0, "",    0, 0, 0, 0 },
        { 1, 0, 0, 0, 0, 0, "",    0, 0, 0, 0 },
        { 2, 0, 1, 0, 0, 0, "",    0, 0, 0, 0 },
        { 3, 0, 0, 0, 0, 0, "",    1, 1, 0, 0 },
        { 3, 0, 0, 0, 0, 0, "no",  1, 1, 0, 0 },
        { 3, 0, 0, 0, 0, 0, "yes", 1, 1, 1, 0 },
        { 3, 1, 0, 0, 1, 0, "",    1, 0, 1, 0 },
        { 3, 0, 1, 0, 0, 0, "",    1, 0, 0, 0 },
        { 3, 0, 0, 1, 0, 0, "",    1, 0, 0, 0 },
        { 3, 0, 0, 0, 1, 0, "",    1, 0, 0, 0 },
        { 3, 0, 0, 0, 0, 1, "",    1, 0, 0, 0 },
        { 3, 1, 0, 0, 0, 0, "",    0, 0, 0, 1 }
    };
    unsigned int i;
    int j, ok;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset();
        plan_inf("rdcuxhcw.inf", ctlInf, sizeof(ctlInf));
        fx_pkg("rdcuxhci.sys", "fixture image");
        if (cases[i].set != 0)
            fx_pkg("rdcuaud.sys", "fixture image");
        if (cases[i].set >= 2) {
            plan_inf("rdcuauwn.inf", audioInf[0], sizeof(audioInf[0]));
            plan_inf("rdcumdwn.inf", audioInf[1], sizeof(audioInf[1]));
            fx_pkg("rdcumidi.sys", "fixture image")->state =
                cases[i].set == 2 ? NTI_UNREAD : NTI_PRESENT;
        }
        run.Audio = cases[i].audio;
        run.NoAudio = cases[i].noAudio;
        run.Yes = cases[i].yes;
        run.List = cases[i].list;
        run.Window = cases[i].window;
        answers[0] = cases[i].answer;
        answers[1] = "";
        if (cases[i].foreignImage) {
            fx_add("C:\\WIN\\SYSTEM32\\drivers\\rdcuaud.sys", "unrecorded image");
        }
        ok = plan_make(&run, &plan);
        CHECK_EQ(ok, cases[i].ok, "audio package plan outcome");
        CHECK_EQ(audioAsked, cases[i].asks, "only interactive complete audio asks");
        CHECK_EQ(writes, 0, "the plan makes no changes");
        if (ok) {
            CHECK_EQ(plan.AudioSet, cases[i].set ? NTI_PRESENT : NTI_ABSENT,
                     "audio plan availability");
            CHECK_EQ(plan.Audio, cases[i].selected, "audio plan selection");
            for (j = NTW_AUDIO_FIRST; j < NTW_DEFS; j++) {
                CHECK_EQ(plan.In[j], cases[i].selected,
                         "both hosted drivers follow the audio selection");
                CHECK_EQ(plan.D[j] != NULL, cases[i].set != 0,
                         "complete set provides both driver definitions");
            }
        } else if (cases[i].foreignImage) {
            CHECK(strstr(output, "unowned, changed or unreadable") != NULL,
                  "audio plan gives the ownership refusal reason");
        } else {
            CHECK(strstr(output, cases[i].set != 0 ? "incomplete or unreadable" :
                         "no hosted USB audio and MIDI set") != NULL,
                  "audio plan gives the package refusal reason");
        }
        plan_free(&plan);
    }
}

static int engine_audio_gate(const INST_OPTS opts, DWORD platform, DWORD major,
                             DWORD minor)
{
    struct { DWORD dwPlatformId, dwMajorVersion, dwMinorVersion, dwBuildNumber; } osv;
    INST_ENV envNow;
    osv.dwPlatformId = platform;
    osv.dwMajorVersion = major;
    osv.dwMinorVersion = minor;
    osv.dwBuildNumber = 2222;
    envNow.Major = major;
    envNow.Minor = minor;
#define out say
#define refusal_out say
#include "ext_audio_engine.h"
#undef refusal_out
#undef out
    return -1;
}

/* /dir: nt3-4, nt-x86 and, for a script written before nt3-4 replaced it,
 * winwdm; any other folder is refused. */
static void dir_alias(void)
{
    static char ctlInf[65536];
    static const struct { const char *dir; int ok; } cases[] = {
        { "", 1 }, { "nt3-4", 1 }, { "nt-x86", 1 }, { "winwdm", 1 },
        { "WINWDM", 1 }, { "95", 0 }, { "winwdm2", 0 }
    };
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset();
        plan_inf("rdcuxhcw.inf", ctlInf, sizeof(ctlInf));
        fx_pkg("rdcuxhci.sys", "fixture image");
        run.Dir = cases[i].dir;
        CHECK_EQ(plan_make(&run, &plan), cases[i].ok,
                 "/dir winwdm is the nt3-4 folder's alias; another folder is refused");
        CHECK_EQ(writes, 0, "the plan makes no changes");
    }
}

static void audio_engine(void)
{
    static const struct { DWORD platform, major, minor; int refused; } cases[] = {
        { VER_PLATFORM_WIN32_WINDOWS, 4, 0, 0 },
        { VER_PLATFORM_WIN32_NT, 3, 1, 0 },
        { VER_PLATFORM_WIN32_NT, 3, 50, 0 },
        { VER_PLATFORM_WIN32_NT, 3, 51, 0 },
        { VER_PLATFORM_WIN32_NT, 4, 0, 0 },
        { VER_PLATFORM_WIN32_WINDOWS, 4, 10, 1 },
        { VER_PLATFORM_WIN32_WINDOWS, 4, 90, 1 },
        { VER_PLATFORM_WIN32_NT, 5, 0, 1 }
    };
    static char *switches[] = { "/audio", "/noaudio" };
    char *argv[] = { "setup", "/list", NULL };
    char err[128];
    INST_OPTS opts;
    unsigned int i, j;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        for (j = 0; j < sizeof(switches) / sizeof(switches[0]); j++) {
            fx_reset();
            argv[2] = switches[j];
            CHECK_EQ(inst_parse_args(3, argv, &opts, err, sizeof(err)), 0, "parse audio switch");
            CHECK_EQ(engine_audio_gate(opts, cases[i].platform, cases[i].major,
                                       cases[i].minor),
                     cases[i].refused ? INST_EXIT_REFUSED : -1,
                     "engine refuses audio switches before dispatch on other systems");
            CHECK_EQ(strstr(output, "/audio and /noaudio require") != NULL,
                     cases[i].refused, "engine tells the user why it refused");
        }
    }
}

static void audio_uninstall(void)
{
    static const char hash[] =
        "0123456789012345678901234567890123456789012345678901234567890123";
    char paths[NTI_AUDIO_FILES][NTI_PATH], hosted[2][NTI_PATH], tail[80];
    int scenario, i, result;
    FX_FILE *f;

    enum { MISSING_RECORD, UNREADABLE_RECORD, OWNED, CHANGED_IMAGE,
           CHANGED_INF, KEY_DELETE_FAILED, BOOT_DISK, SCENARIOS };
    for (scenario = 0; scenario < SCENARIOS; scenario++) {
        int fallback = scenario <= UNREADABLE_RECORD;
        reset();
        for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
            const NTW_DEF *d = &ntwDefs[i];
            int j = i - NTW_AUDIO_FIRST;
            HKEY key;
            plan.In[i] = 1;
            CHECK(inst_nt_drv_key(d->Name, hosted[j], sizeof(hosted[j])),
                  "make hosted audio driver key name");
            CHECK(join(paths[2 * j], NTI_PATH, plan.Drv, d->Image) &&
                  join(paths[2 * j + 1], NTI_PATH, plan.Dir, d->Inf),
                  "make hosted audio file names");
            saved = 1;
            CHECK(key_make(HKEY_LOCAL_MACHINE, hosted[j], &key),
                  "make hosted audio driver key");
            fx_add(paths[2 * j], hash);
            fx_add(paths[2 * j + 1], hash);
            if (!fallback) {
                CHECK(rec_add(NTI_REC_KEY, hosted[j], 0, NULL) &&
                      rec_add(NTI_REC_FILE, paths[2 * j], 17, hash) &&
                      rec_add(NTI_REC_INF, paths[2 * j + 1], 17, hash),
                      "record hosted key, image and INF");
            }
        }
        if (scenario == CHANGED_IMAGE) fx_add(paths[0], "changed");
        if (scenario == CHANGED_INF) fx_add(paths[1], "changed");
        CHECK_EQ(audio_owned(&plan), !fallback && scenario != CHANGED_IMAGE &&
                 scenario != CHANGED_INF,
                 "keys, images and staged INFs require recorded ownership");
        if (!fallback) {
            CHECK(inst_nt_rec_footer(tail, sizeof(tail), 6),
                  "seal audio ownership record");
            strcat(recText, tail);
            f = fx_add("C:\\INSTALL\\" NTI_REC_NAME, "record");
            f->bytes = recText;
            f->size = strlen(recText);
        }
        if (scenario == UNREADABLE_RECORD)
            fx_add("C:\\INSTALL\\" NTI_REC_NAME, "record")->state = NTI_UNREAD;
        failKeyDelete = scenario == KEY_DELETE_FAILED;
        bootKey = scenario == BOOT_DISK;
        run.Yes = 1;
        result = run_uninstall(&run);
        CHECK_EQ(result, failKeyDelete ? INST_EXIT_FAILED : INST_EXIT_DONE,
                 "hosted audio uninstall result");
        if (fallback) {
            CHECK_EQ(key_there(hosted[0]), NTI_PRESENT, "fallback keeps the audio key");
            CHECK_EQ(key_there(hosted[1]), NTI_PRESENT, "fallback keeps the MIDI key");
            CHECK(strstr(output, "Hosted USB audio and MIDI keys and files are left in place.") != NULL,
                  "fallback explains why the hosted component stays");
            CHECK(strstr(output, "nothing of this package is installed") == NULL,
                  "fallback does not report the retained component as absent");
        }
        for (i = 0; i < NTI_AUDIO_FILES; i++) {
            int keep = fallback || scenario >= KEY_DELETE_FAILED ||
                       (scenario == CHANGED_IMAGE && i == 0) ||
                       (scenario == CHANGED_INF && i == 1);
            CHECK_EQ(file_state(paths[i]), keep ? NTI_PRESENT : NTI_ABSENT,
                     "only recorded audio bytes removed after keys are gone");
        }
        CHECK_EQ(file_state("C:\\INSTALL\\" NTI_REC_NAME),
                 scenario >= KEY_DELETE_FAILED ? NTI_PRESENT :
                 scenario == UNREADABLE_RECORD ? NTI_UNREAD : NTI_ABSENT,
                 "keep record when a key is active or could not be removed");
    }
}

static int window_take(void)
{
    CHECK(!guarded, "one guard acquisition for a live preview");
    takes++;
    guarded = 1;
    return 1;
}

static void window_give(void)
{
    CHECK(guarded, "return a live guard once");
    gives++;
    guarded = 0;
}

static int window_reading(void)
{
    return !stopRead;
}

static int window_ask(int kind, const char *text, int retry, int def,
                      char *answer, size_t cap)
{
    if (kind == INST_Q_CONFIRM || kind == INST_Q_REMOVE) {
        return ask(kind, text, retry, def, answer, cap);
    }
    return inst_ntwf_answer(&window, kind, retry, answer, cap);
}

static void window_begin(int uninstall)
{
    static const NTW_FRONT front = { fx_out, fx_out, window_ask, window_reading, NULL };
    static const int defaults[NTI_TYPES] = { 0, 0, 0, 0 };
    char found[] = "host path";
    int before = writes;

    run.Kind = WWDM_SYS_NT3;
    run.Major = 3;
    run.Minor = 51;
    run.Window = 1;
    run.Uninstall = uninstall;
    run.Found = found;
    run.Tick = run.Untick = defaults;
    CHECK(inst_ntwf_use(&run, 0), "NT 3.51 takes the hosted window route");
    run.Minor = 50;
    CHECK(inst_ntwf_use(&run, 0), "NT 3.5 takes the hosted window route");
    run.Minor = 10;
    CHECK(inst_ntwf_use(&run, 0), "NT 3.1 takes the hosted window route");
    run.Minor = 51;
    CHECK_EQ(inst_ntwf_begin(&window, &run, &front, window_take, window_give),
             -1, "begin schedules the held plan's read");
    found[0] = 'X';
    CHECK(!takes && writes == before && !window.Held, "begin makes no system changes");
}

static void window_package(void)
{
    static char ctlInf[65536], audioInf[2][8192];
    static char cmInf[16384], filterInf[16384], netInf[16384];

    plan_inf("rdcucmw.inf", cmInf, sizeof(cmInf));
    plan_inf("rdcucmf.inx", filterInf, sizeof(filterInf));
    plan_inf("rdcunetw.inf", netInf, sizeof(netInf));
    fx_pkg("rdcucm.sys", "fixture image");
    fx_pkg("rdcunet.sys", "fixture image");
    plan_inf("rdcuxhcw.inf", ctlInf, sizeof(ctlInf));
    plan_inf("rdcuauwn.inf", audioInf[0], sizeof(audioInf[0]));
    plan_inf("rdcumdwn.inf", audioInf[1], sizeof(audioInf[1]));
    fx_pkg("rdcuxhci.sys", "fixture image");
    fx_pkg("rdcuaud.sys", "fixture image");
    fx_pkg("rdcumidi.sys", "fixture image");
}

static void window_install(void)
{
    int selected[NTW_CHOICES];
    char answer[8];
    int scenario;

    for (scenario = 0; scenario < 7; scenario++) {
        reset();
        if (scenario != 5) window_package();
        window_begin(0);
        stopRead = scenario == 4;
        CHECK_EQ(inst_ntwf_read(&window), scenario == 4 || scenario == 5 ? INST_EXIT_REFUSED : -1,
                 "read prepares the hosted plan or releases a stopped read");
        if (scenario == 4 || scenario == 5) {
            CHECK(!guarded && gives == 1 && !window.Held,
                  "cancelled or refused read drops its plan and guard");
            continue;
        }
        CHECK(strstr(output, "(host path)") && strstr(output, "The plan:") &&
              strstr(output, "[ ] Class: USB audio and MIDI") && !writes,
              "read emits the plan and owns its begin-time input");
        CHECK_EQ(inst_ntwf_plan(&window, NULL), -1, "plan is ready for Summary");
        memcpy(selected, window.Choices.On, sizeof(selected));
        selected[NTI_T_XHCI] = selected[NTW_C_AUDIO] = selected[NTW_C_NET] = 1;
        if (scenario == 6) {
            fx_pkg("rdcuaud.sys", "missing")->state = NTI_ABSENT;
            CHECK_EQ(inst_ntwf_plan(&window, selected), INST_EXIT_REFUSED,
                     "an invalid edit refuses the replacement plan");
            CHECK(!guarded && takes == 1 && gives == 1 && !window.Held,
                  "refusal during replan drops the old plan and guard");
            continue;
        }
        output[0] = '\0';
        CHECK_EQ(inst_ntwf_plan(&window, selected), -1, "edits rebuild the plan");
        CHECK(strstr(output, "[x] Class: USB audio and MIDI") && takes == 1,
              "edited Summary text and uninterrupted guard");
        CHECK(window_ask(INST_Q_NTAUDIO, "", 0, 0, answer, sizeof(answer)) &&
              !strcmp(answer, "Y"), "ask uses recorded audio choice");
        CHECK(window_ask(INST_Q_TBNET, "", 0, 1, answer, sizeof(answer)) &&
              !strcmp(answer, "Y"), "ask uses recorded networking choice");
        CHECK(window_ask(INST_Q_TB, "", 0, 1, answer, sizeof(answer)) &&
              !strcmp(answer, "Y"), "ask uses recorded Thunderbolt choice");
        CHECK(!window_ask(999, "", 0, 0, answer, sizeof(answer)) &&
              strstr(output, "Summary could not answer"),
              "unknown questions are visibly declined");
        if (scenario == 1) {
            inst_ntwf_end(&window); /* Cancel or close before Install. */
        } else {
            answers[0] = scenario == 2 ? "N" : "Y";
            CHECK_EQ(inst_ntwf_ask(&window), scenario == 2 ? INST_EXIT_REFUSED : -1,
                     "backend confirmation decides whether apply can start");
            if (scenario != 2) {
                CHECK(guarded && !writes, "confirmation keeps the guard through apply");
                installResult = scenario == 3 ? INST_EXIT_FAILED : INST_EXIT_RESTART;
                CHECK_EQ(inst_ntwf_run(&window, 0), installResult,
                         "apply returns the backend's failure or restart status");
                CHECK_EQ(installCalls, 1, "apply runs once");
            }
        }
        inst_ntwf_end(&window);
        CHECK(!guarded && gives == 1 && !window.Held, "every exit releases once");
        CHECK_EQ(inst_ntwf_run(&window, 0), INST_EXIT_REFUSED, "ended plan cannot apply");
    }
}

static void window_uninstall(void)
{
    static const char key[] = "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuxhci";
    static const char file[] = "C:\\WIN\\SYSTEM32\\drivers\\rdcuxhci.sys";
    char footer[80];
    char hash[65];
    FX_FILE *f;
    HKEY h;
    int changed;

    inst_sha256((const unsigned char *)"original", 8, hash);
    for (changed = 0; changed < 2; changed++) {
        reset();
        CHECK(rec_add(NTI_REC_KEY, key, 0, NULL) &&
              rec_add(NTI_REC_FILE, file, 8, hash) && rec_save() &&
              key_make(HKEY_LOCAL_MACHINE, key, &h), "seed uninstall record");
        CHECK(inst_nt_rec_footer(footer, sizeof(footer), 2), "seal uninstall record");
        strcat(recText, footer);
        f = fx_add("C:\\INSTALL\\" NTI_REC_NAME, "record");
        f->bytes = recText;
        f->size = strlen(recText);
        f = fx_add(file, hash);
        f->bytes = "original";
        f->size = 8;
        window_begin(1);
        CHECK(inst_ntwf_read(&window) == -1 && inst_ntwf_un_route(&window) == -1 &&
              strstr(output, "The uninstall:") && strstr(output, file) &&
              guarded && file_state(file) == NTI_PRESENT, "uninstall holds removal preview");
        if (changed) fx_add(file, "changed")->bytes = "changed!";
        answers[0] = "REMOVE";
        CHECK_EQ(inst_ntwf_ask(&window), -1, "Remove confirms the held uninstall");
        CHECK_EQ(inst_ntwf_run(&window, 1), changed ? INST_EXIT_REFUSED : INST_EXIT_DONE,
                 "uninstall applies only its verified preview");
        CHECK_EQ(file_state(file), changed ? NTI_PRESENT : NTI_ABSENT,
                 "changed files survive, confirmed files are removed");
        CHECK(!guarded && gives == 1 && !window.Held, "uninstall releases the guard");
    }
}

static void console_routes(void)
{
    static const NTW_FRONT front = { fx_out, fx_out, ask, NULL, NULL };
    static const char expected[] =
        "Windows NT 4.0 with rdc-winwdm (found).\n\n"
        "No readable install record in C:\\INSTALL. Setup looks for other "
        "hosted drivers' keys by name and checks their files. "
        "Hosted USB audio and MIDI keys and files are left in place.\n"
        "The uninstall:\n  no entries found for removal\n\n";
    int unattended;

    for (unattended = 0; unattended < 2; unattended++) {
        reset();
        run.Kind = WWDM_SYS_NT4;
        run.Uninstall = 1;
        run.Yes = unattended;
        CHECK(!inst_ntwf_use(&run, unattended), "one-shot route bypasses held preview");
        CHECK_EQ(inst_ntw_run(&run, &front), INST_EXIT_DONE, "one-shot uninstall exit");
        if (strcmp(output, expected) != 0) {
            printf("One-shot transcript:\n%s", output);
        }
        CHECK(!strcmp(output, expected) && !writes, "one-shot uninstall output is unchanged");
    }
}

int main(void)
{
    static NTW_FRONT front = { fx_out, fx_out, ask, NULL, NULL };
    RdcuHostNoDialogs();
    fr = &front;
    boot_upgrade();
    base_receipt_uninstall(0);
    base_receipt_uninstall(1);
    audio_plans();
    dir_alias();
    audio_engine();
    audio_uninstall();
    window_install();
    window_uninstall();
    console_routes();
    printf("test_ext_ntw: %d checks, %d failures\n", checks, failures); return failures != 0;
}
