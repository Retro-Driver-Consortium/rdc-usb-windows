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
static int foreignKey, failRegistry, bootKey, failKeyDelete;
static int key_there(const char *p)
{
    int i;
    if (strcmp(p, NTI_BOOT_KEY) == 0) return bootKey ? NTI_PRESENT : NTI_ABSENT;
    if (foreignKey) return NTI_PRESENT;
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
static void window_note(int n) { (void)n; }
static int ask_remove(void) { return 1; }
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
#include "ext_ntw_body.h"

static NTW_RUN run;
static NTW_PLAN plan;
static void reset(void)
{
    FX_FILE *f;
    fx_reset(); memset(&run, 0, sizeof(run)); memset(&plan, 0, sizeof(plan));
    audioAsked = 0;
    keyCount = valCount = foreignKey = failRegistry = bootKey = failKeyDelete = 0;
    strcpy(recText, NTI_REC_HEAD "\r\n");
    strcpy(plan.Root, "C:\\PKG"); strcpy(plan.Drv, "C:\\WIN\\SYSTEM32\\drivers"); strcpy(plan.Dir, "C:\\INSTALL");
    /* Use table paths, so a changed candidate path is covered as well. */
    { char p[512]; sprintf(p, "C:\\PKG\\%s\\%s", INST_EXT_DIR, instExtOld[0].Rel); fx_add(p, instExtOld[0].Sha); }
    if (original) {
        char p[512]; sprintf(p, "C:\\PKG\\%s\\%s", INST_EXT_DIR, instExtOld[1].Rel); fx_add(p, instExtOld[1].Sha);
        sprintf(p, "C:\\PKG\\%s\\%s", INST_EXT_DIR, instExtOld[1].InfRel);
        f = fx_add(p, instExtOld[1].InfSha); f->bytes = original; f->size = originalSize;
    }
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
        fx_add("C:\\PKG\\winwdm\\rdcuboot.sys", "STALE");
        if (present) {
            FX_FILE *boot = fx_add(source, hash);
            boot->bytes = (char *)replacement;
            boot->size = sizeof(replacement) - 1;
        }

        CHECK(boot_plan_step(&run, &plan), "boot upgrade plan made");
        CHECK(strcmp(plan.BootSource, source) == 0, "NT 3.51 plan selects the full provider");
        plan_say(&plan);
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
    free(unHeld); unHeld = NULL;
}
/* Use the package INFs already staged by the host runner. */
static void plan_inf(const char *name, char *bytes, size_t cap)
{
    char path[NTI_PATH];
    FILE *in;
    FX_FILE *f;
    sprintf(path, "..\\winwdm\\%s", name);
    in = fopen(path, "rb");
    CHECK(in != NULL, "staged plan INF opens");
    if (in == NULL) return;
    sprintf(path, "C:\\PKG\\winwdm\\%s", name);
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
        fx_add("C:\\PKG\\winwdm\\rdcuxhci.sys", "fixture image");
        if (cases[i].set != 0)
            fx_add("C:\\PKG\\winwdm\\rdcuaud.sys", "fixture image");
        if (cases[i].set >= 2) {
            plan_inf("rdcuauwn.inf", audioInf[0], sizeof(audioInf[0]));
            plan_inf("rdcumdwn.inf", audioInf[1], sizeof(audioInf[1]));
            fx_add("C:\\PKG\\winwdm\\rdcumidi.sys", "fixture image")->state =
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
#include "ext_audio_engine.h"
#undef out
    return -1;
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
        free(unHeld);
        unHeld = NULL;
    }
}

int main(void)
{
    static NTW_FRONT front = { fx_out, fx_out, ask };
    int i, before;
    RdcuHostNoDialogs();
    fr = &front; fx_original();
    boot_upgrade();
    for (i = 0; i < 7; i++) {
        reset();
        if (i == 0) foreignKey = 1;
        if (i == 1) fx_add("C:\\WIN\\SYSTEM32\\drivers\\libusb0.sys", "foreign");
        if (i == 2) fx_add("C:\\INSTALL\\rdculib.inf", "foreign");
        if (i == 3) {
            char p[512]; FX_FILE *f;
            answers[0] = "2";
            sprintf(p, "C:\\PKG\\%s\\%s", INST_EXT_DIR, instExtOld[1].Rel);
            f = fx_file(p); if (f) f->state = 0;
        }
        if (i == 4) answers[0] = "bad";
        if (i == 5) answers[1] = "USB\\CLASS_02";
        if (i == 6) { FX_FILE *f = fx_add("C:\\INSTALL\\rdculib.inf", "foreign"); f->state = -1; }
        CHECK(external_plan(&run, &plan), "conflict continues the remaining install");
        CHECK(plan.External == NULL, "conflict leaves external unselected");
        CHECK(strstr(output, "External driver skipped:") != NULL, "clear skip message");
        CHECK_EQ(writes, 0, "conflict writes nothing");
    }
    for (i = 0; i < 3; i++) { reset(); run.Yes = i == 0; run.List = i == 1; run.Window = i == 2;
        CHECK(external_plan(&run, &plan) && !plan.External && !asked, "unattended/list/window never selects"); }
    reset(); answers[0] = ""; CHECK(external_plan(&run, &plan) && !plan.External, "Enter selects none");
    reset(); cancelAsk = 1; CHECK(!external_plan(&run, &plan), "cancellation still stops");
    for (i = 0; i < 2; i++) {
        reset(); CHECK(external_plan(&run, &plan), "libusb planned");
        CHECK(external_install(&run, &plan), "libusb route install");
        CHECK(run.Changed && keyCount > 1, "image and hosted registry written");
        { int j, found = 0; for (j = 0; j < valCount; j++) if (!strcmp(vals[j].name, "HardwareIds")) {
            found++; CHECK(!strcmp((char *)vals[j].data, answers[1]), "registry binds selected hardware id");
            CHECK_EQ(vals[j].n, strlen(answers[1]) + 2, "no extra registry hardware ids");
        } CHECK_EQ(found, 1, "one hosted HardwareIds value"); }
        { int j, found = 0; for (j = 0; j < valCount; j++) if (!strcmp(vals[j].name, "Function") && *(DWORD *)vals[j].data == 1) found = 1;
          CHECK(found, "selected model Function is one"); }
        free(plan.External); uninstall(i);
    }
    for (i = 0; i < 4; i++) {
        reset(); CHECK(external_plan(&run, &plan), "failure case planned");
        failCopy = i == 0; badCopy = i == 1; failSave = i == 2; failRegistry = i == 3;
        before = keyCount; CHECK(!external_install(&run, &plan), "copy/hash/record/registry failure reported");
        if (i != 3) CHECK_EQ(keyCount, before, "failed staging never binds");
        free(plan.External);
    }
    reset(); CHECK(external_install(&run, &plan) && !writes, "no selection installs nothing");
    reset(); CHECK(external_plan(&run, &plan), "race case planned");
    foreignKey = 1;
    CHECK(!external_install(&run, &plan) && !writes, "new foreign key prevents staging and binding");
    free(plan.External);
    if (original) {
        reset(); answers[0] = "2"; answers[1] = "USB\\VID_1234&PID_5678";
        CHECK(external_plan(&run, &plan) && !plan.External, "unsupported FTDI model skipped");
        CHECK(strstr(output, "External driver skipped:") != NULL, "unsupported model explained");
        reset(); answers[0] = "2";
        CHECK(external_plan(&run, &plan), "original FTDIBUS.INF parsed by route");
        CHECK(plan.External != NULL, "original FTDI plan exists");
        if (plan.External) {
            int j, kept = 0;
            for (j = 0; j < plan.External->IdCount; j++) if (plan.External->Ids[j].Kept) {
                kept++; CHECK(strcmp(plan.External->Ids[j].Id, answers[1]) == 0, "FTDI keeps selected id only");
            }
            CHECK_EQ(kept, 1, "one original FTDI model retained");
            CHECK(external_install(&run, &plan), "original FTDI writes through write_driver");
            free(plan.External);
        }
    }
    audio_plans();
    audio_engine();
    audio_uninstall();
    free(original);
    printf("test_ext_ntw: %d checks, %d failures\n", checks, failures); return failures != 0;
}
