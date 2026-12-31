/* Record 0083: NT route glue with a file store and registry fixture. */
#include "rdcu_nodialog.h"
#define FX_FILE_MAX 64
#include "ext_route_fixture.h"
#include "../installer/rdcu_inst_ntw.h"
#include "../installer/rdcu_inst_stk.h"
#include "../installer/rdcu_inst_wwdm.h"
#include "../installer/rdcu_release.h"
#include "../installer/rdcu_inst_regstr.h"
#include "ext_ntw_types.h"

#define KEY_QUERY_VALUE 1
#define KEY_READ 0x20019
#define ERROR_NO_MORE_ITEMS 259
#ifndef REG_EXPAND_SZ
#define REG_EXPAND_SZ 2
#endif
#define ERROR_ALREADY_EXISTS 183
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3
#define FILE_SHARE_READ 1
#define ERROR_INVALID_DATA 13
#define VER_PLATFORM_WIN32_WINDOWS 1
#define VER_PLATFORM_WIN32_NT 2

typedef struct FX_KEY { char path[1024]; } FX_KEY;
typedef struct FX_VAL { HKEY key; char name[128]; DWORD type, n; BYTE data[8192]; } FX_VAL;
static FX_KEY keys[2048]; static int keyCount;
static FX_VAL vals[4096]; static int valCount;
static char recText[16384], savedRec[16384];
static char recPath[MAX_PATH + 1], recDir[MAX_PATH + 1];
static int ntwDeferred, hostScm, watchStart, startWrites;
static int failStartWrite, failStartReadback, failStartRecord, failNetRecord, failNetWrite;
static int failFinalSave, netWrites, startVerified, editStartOnSave;
static void seed_host_start(DWORD type, DWORD value);
static const NTW_FRONT *fr;
static int failRegistry, bootKey, failKeyDelete;
static const char *unreadableKey;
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
    if (failKeyDelete == 1 && strstr(p, "\\Drivers\\rdcuaud") != NULL) return 0;
    if (failKeyDelete == 3 && strstr(p, "\\Drivers\\rdcuser") != NULL) return 0;
    if (failKeyDelete == 2 && strstr(p, "\\RdcUsbSerialPorts") != NULL) return 0;
    for (i = 0; i < keyCount; i++) if (strstr(keys[i].path, p)) keys[i].path[0] = 0;
    return 1;
}
static LONG fx_set(HKEY k, const char *name, DWORD zero, DWORD t, const BYTE *b, DWORD n)
{
    FX_VAL *v; (void)zero;
    if (failRegistry) return ERROR_ACCESS_DENIED;
    if (watchStart && strcmp(name, "RdcUsbCmNet") == 0) {
        if (b[0] == 1 && startWrites == 1) {
            CHECK(startVerified, "Setup verifies system start before writing networking");
        }
        if (failNetWrite) {
            failNetWrite = 0;
            return ERROR_ACCESS_DENIED;
        }
        netWrites++;
    }
    if (watchStart && k != NULL &&
        strcmp(((FX_KEY *)k)->path, NTI_HOST_KEY) == 0 &&
        strcmp(name, "Start") == 0) {
        if (b[0] == 1) {
            if (failStartWrite) {
                failStartWrite = 0;
                return ERROR_ACCESS_DENIED;
            }
            CHECK(inst_nt_host_prior(savedRec) == 2 || inst_nt_host_prior(savedRec) == 3,
                  "prior Start on disk before writing system start");
            CHECK(file_state("C:\\INSTALL\\tbnet\\oemsetup.inf") == NTI_PRESENT,
                  "native adapter staged before promotion");
        }
        startWrites++;
        startVerified = 0;
    }
    v = &vals[valCount++];
    v->key = k; strcpy(v->name, name); v->type = t; v->n = n; memcpy(v->data, b, n); writes++; return 0;
}
static LONG fx_query(HKEY k, const char *name, LPDWORD reserved, LPDWORD t, LPBYTE b, LPDWORD n)
{
    int i; (void)reserved;
    if (failStartReadback && startWrites == 1 &&
        strcmp(((FX_KEY *)k)->path, NTI_HOST_KEY) == 0 &&
        strcmp(name, "Start") == 0) {
        failStartReadback = 0;
        return ERROR_ACCESS_DENIED;
    }
    for (i = valCount - 1; i >= 0; i--) if (vals[i].key == k && strcmp(vals[i].name, name) == 0) {
        if (*n < vals[i].n) return ERROR_MORE_DATA;
        *t = vals[i].type; *n = vals[i].n; memcpy(b, vals[i].data, *n);
        if (watchStart && startWrites == 1 && strcmp(name, "Start") == 0 &&
            strcmp(((FX_KEY *)k)->path, NTI_HOST_KEY) == 0 && b[0] == 1) {
            startVerified = 1;
        }
        return 0;
    }
    return ERROR_FILE_NOT_FOUND;
}
static LONG fx_delval(HKEY k, const char *name)
{
    int i;
    LONG result = ERROR_FILE_NOT_FOUND;

    for (i = 0; i < valCount; i++) {
        if (vals[i].key == k && strcmp(vals[i].name, name) == 0) {
            vals[i].name[0] = '\0';
            result = ERROR_SUCCESS;
        }
    }
    return result;
}
static LONG fx_close(HKEY k) { (void)k; return 0; }
static LONG fx_open(HKEY parent, const char *leaf, DWORD reserved, DWORD access, HKEY *out)
{
    char path[1024];
    int i;
    (void)reserved; (void)access;
    if (parent == HKEY_LOCAL_MACHINE) strcpy(path, leaf);
    else sprintf(path, "%s\\%s", ((FX_KEY *)parent)->path, leaf);
    if (unreadableKey != NULL && strcmp(path, unreadableKey) == 0) return ERROR_ACCESS_DENIED;
    for (i = 0; i < keyCount; i++) {
        if (strcmp(keys[i].path, path) == 0) {
            *out = &keys[i];
            return ERROR_SUCCESS;
        }
    }
    return ERROR_FILE_NOT_FOUND;
}
static LONG fx_create_key(HKEY parent, const char *p, DWORD reserved, char *cls,
                          DWORD options, DWORD access, void *sa, HKEY *out, DWORD *disp)
{
    (void)reserved; (void)cls; (void)options; (void)access; (void)sa; (void)disp;
    return key_make(parent, p, out) ? ERROR_SUCCESS : ERROR_ACCESS_DENIED;
}
static LONG fx_reg_info(HKEY k, char *cls, DWORD *cl, DWORD *r, DWORD *sub,
                        DWORD *ms, DWORD *mc, DWORD *values, DWORD *mv,
                        DWORD *mvl, DWORD *sd, void *ft)
{
    int i;
    (void)cls; (void)cl; (void)r; (void)ms; (void)mc; (void)mv; (void)mvl; (void)sd; (void)ft;
    *sub = *values = 0;
    for (i = 0; i < valCount; i++) {
        if (vals[i].key == k && vals[i].name[0]) (*values)++;
    }
    return ERROR_SUCCESS;
}
#define RegCreateKeyExA fx_create_key
#define RegQueryInfoKeyA fx_reg_info
#define RegDeleteKeyA(h, p) (key_delete_tree(h, p) ? ERROR_SUCCESS : ERROR_ACCESS_DENIED)
#define RegFlushKey fx_close
#define REG_OPTION_NON_VOLATILE 0
#define RegSetValueExA fx_set
#define RegQueryValueExA fx_query
#define RegDeleteValueA fx_delval
#define RegCloseKey fx_close
#define RegOpenKeyExA fx_open
static int file_hash(const char *p, unsigned long *n, char *h) { return fx_hash(p, n, h); }
static int rec_add(int kind, const char *p, unsigned long n, const char *h)
{
    return inst_nt_rec_text_add(recText, sizeof(recText), kind, p, n, h);
}
static int rec_save(void)
{
    if (failStartRecord && inst_nt_host_prior(recText) != 0) {
        failStartRecord = 0;
        return 0;
    }
    if (failNetRecord && startWrites == 1 &&
        strstr(recText, "\\RdcUsbCmNet|") != NULL) {
        CHECK(startVerified, "Setup verifies system start before recording networking");
        failNetRecord = 0;
        return 0;
    }
    if (failFinalSave && netWrites != 0) {
        failFinalSave = 0;
        if (editStartOnSave) {
            seed_host_start(REG_DWORD, (DWORD)editStartOnSave);
        }
        return 0;
    }
    saved = !failSave;
    if (saved) strcpy(savedRec, recText);
    return saved;
}
static int rec_save_cb(void *ctx) { (void)ctx; return rec_save(); }
static BOOL fx_mkdir(const char *path, void *security)
{ (void)path; (void)security; return TRUE; }
#define CreateDirectoryA fx_mkdir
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
    fx_add(p, badCopy ? "changed" : h)->size = *n; writes++; return 1;
}
static const char *fxPrev = "";
static int fxCarry;
static void install_dir(const NTW_RUN *r, char *d, size_t n, char *p, size_t m, int *c)
{ (void)r; inst_copy(d, "C:\\INSTALL", n); inst_copy(p, fxPrev, m); *c = fxCarry; }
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
static const char bootPath[] = "C:\\WIN\\SYSTEM32\\drivers\\rdcuboot.sys";
static int boot_read(char *path, size_t cap)
{
    inst_copy(path, bootKey ? bootPath : "", cap);
    return bootKey;
}
static int scm_state(const char *name) { (void)name; return hostScm; }
static void ver_read(const char *p, NTW_VER *v) { (void)p; memset(v, 0, sizeof(*v)); }
static int ver_ours(const NTW_VER *v, const char *a, const char *b) { (void)v; (void)a; (void)b; return 0; }
static int delete_later(const char *p) { (void)p; return 0; }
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
static int guard_take(void) { ntwGuard = (HANDLE)1; return 1; }

static int run_install(NTW_RUN *r, NTW_PLAN *p, int held)
{
    installCalls++;
    if (held) {
        CHECK(guarded && p == window.Held->Install,
              "install receives the confirmed Summary plan under the guard");
        CHECK(p->Boxes[NTI_T_XHCI] && p->Audio && p->In[2] &&
              p->In[NTW_AUDIO_FIRST], "edited selections reach install");
    }
    r->Changed = installResult != INST_EXIT_FAILED;
    writes += r->Changed;
    return installResult;
}

static LONG fx_enum_key(HKEY key, DWORD index, char *name, LPDWORD len,
                        void *reserved, void *cls, void *size, void *time)
{
    const char *parent = ((FX_KEY *)key)->path;
    size_t prefix = strlen(parent);
    int i;

    (void)reserved; (void)cls; (void)size; (void)time;
    for (i = 0; i < keyCount; i++) {
        const char *path = keys[i].path;
        if (strncmp(path, parent, prefix) == 0 && path[prefix] == '\\' &&
            strchr(path + prefix + 1, '\\') == NULL && index-- == 0) {
            DWORD n = (DWORD)strlen(path + prefix + 1);
            if (*len <= n) return ERROR_MORE_DATA;
            strcpy(name, path + prefix + 1);
            *len = n;
            return ERROR_SUCCESS;
        }
    }
    return ERROR_NO_MORE_ITEMS;
}

#define RegEnumKeyExA fx_enum_key

/* Record 0097: the kit's HOSTCTL and the [Drivers32] section, as fixtures. */
static int hcFound, hcCode, hcRuns, soundWave, soundMidi, soundMixer;
static int hcNeeded;
static char hcRan[64];
static int hostctl_find(int needDll, char *out, size_t cap)
{
    hcNeeded = needDll;
    if (!hcFound) return 0;
    inst_copy(out, "C:\\WIN\\WINWDM\\HOST\\HOSTCTL.EXE", cap);
    return 1;
}
static int hostctl_run(const char *path, const char *arguments)
{
    (void)path;
    hcRuns++;
    inst_copy(hcRan, arguments, sizeof(hcRan));
    if (hcCode == 0 && strcmp(arguments, "winmm remove") == 0)
        soundWave = soundMidi = soundMixer = 0;
    return hcCode;
}
static int sound_entry(const char *kind)
{
    return strcmp(kind, "wave") == 0 ? soundWave :
           strcmp(kind, "midi") == 0 ? soundMidi : soundMixer;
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
    unreadableKey = NULL;
    watchStart = startWrites = ntwDeferred = 0;
    failStartWrite = failStartReadback = failStartRecord = 0;
    failNetRecord = failNetWrite = 0;
    failFinalSave = netWrites = startVerified = editStartOnSave = 0;
    hostScm = NTI_SCM_STOPPED;
    savedRec[0] = '\0';
    installResult = INST_EXIT_DONE;
    strcpy(recText, NTI_REC_HEAD "\r\n");
    strcpy(plan.Root, "C:\\PKG"); strcpy(plan.Drv, "C:\\WIN\\SYSTEM32\\drivers"); strcpy(plan.Dir, "C:\\INSTALL");
    answers[0] = "1"; answers[1] = "USB\\VID_0403&PID_6001";
    /* Other route tests start with the ordinary demand-start host. */
    {
        DWORD start = 3;
        HKEY key;

        strcpy(keys[keyCount].path, NTI_HOST_KEY);
        key = &keys[keyCount++];
        fx_set(key, "Start", 0, REG_DWORD, (const BYTE *)&start, sizeof(start));
        writes--;
    }
}
static void native_net_install(void)
{
    static const char hosted[] = NTI_HOST_KEY "\\Drivers\\rdcunet";
    static const char image[] = "C:\\WIN\\SYSTEM32\\drivers\\rdcunet.sys";
    static const char media[] = "C:\\INSTALL\\tbnet\\oemsetup.inf";
    char path[NTI_PATH], hash[65];
    unsigned long size;
    int kind;
    HKEY key;

    reset();
    run.Major = 4;
    run.Yes = 1;
    run.TbNet = 1;
    CHECK(!net_plan(&run, &plan), "/tbnet refuses absent media");
    run.TbNet = 0;
    run.NoTbNet = 1;
    CHECK(net_plan(&run, &plan) && !plan.Net.Write,
          "/notbnet without media or an installed CM changes nothing");
    plan.D[2] = (NTI_DRV *)1;
    inst_sha256((const unsigned char *)"native", 6, hash);
    fx_pkg("rdcunet.sys", hash)->size = 6;
    CHECK(!net_plan(&run, &plan), "a native image without the INF is incomplete");
    inst_sha256((const unsigned char *)"script", 6, hash);
    fx_pkg("oemsetup.inf", hash)->size = 6;
    run.NoTbNet = 0;
    run.TbNet = 1;
    CHECK(!net_plan(&run, &plan) && !plan.Net.Value && !plan.Net.Write,
          "carrying the CM alone cannot enable networking");
    plan.In[2] = 1;
    run.TbNet = 0;
    CHECK(net_plan(&run, &plan) && plan.Net.Enabled && !plan.Net.Value &&
          !plan.Net.Write, "/yes leaves a new install off");
    run.TbNet = 1;
    CHECK(net_plan(&run, &plan) && plan.Net.Value == 1 && plan.Net.Write,
          "NT requests mode 1");
    plan.In[2] = 0;
    CHECK(rec_save() && key_make(HKEY_LOCAL_MACHINE, NTI_HOST_KEY "\\Drivers\\rdcucm", &key) &&
          !net_plan(&run, &plan),
          "an installed CM alone cannot enable networking without the package CM");
    plan.In[2] = 1;
    CHECK(net_plan(&run, &plan) && plan.Net.Value == 1,
          "include the package CM when enabling networking on an installed CM");
    CHECK(rec_save() && key_make(HKEY_LOCAL_MACHINE, hosted, &key), "seed the hosted binding");
    CHECK(!net_stage(&run, &plan) && file_state(image) == NTI_ABSENT,
          "staging refuses while the hosted key exists");
    CHECK(retire_net(&run, &plan) && key_there(hosted) == NTI_ABSENT,
          "retirement removes the hosted key first");
    failCopy = 1;
    CHECK(!net_stage(&run, &plan) && key_there(hosted) == NTI_ABSENT &&
          net_current(INST_MW_KEY) < 0, "failed copy leaves the hosted key gone and networking off");
    failCopy = 0;
    CHECK(net_stage(&run, &plan) && net_current(INST_MW_KEY) < 0,
          "stage the image and INF before enabling networking");
    CHECK(net_finish(&run, &plan, 0) == INST_EXIT_RESTART &&
          net_current(INST_MW_KEY) == 1, "write NT mode after staging");
    CHECK(rec_find(image, &kind, &size, hash) && kind == NTI_REC_FILE &&
          rec_find(media, &kind, &size, hash) && kind == NTI_REC_INF &&
          inst_nt_set_key("RdcUsbCmNet", path, sizeof(path)) &&
          rec_find(path, &kind, &size, hash) && kind == NTI_REC_SET,
          "record the image, OEMSETUP and setting");
    run.TbNet = 0;
    CHECK(net_plan(&run, &plan) && plan.Net.Value == 1 && !plan.Net.Write,
          "/yes preserves enabled networking on update");
    CHECK(key_make(HKEY_LOCAL_MACHINE, hosted, &key) &&
          net_plan(&run, &plan) && plan.Net.Value == 1 && plan.Net.Write,
          "a hosted upgrade rewrites the saved value even when it was already enabled");
    CHECK(key_delete_tree(HKEY_LOCAL_MACHINE, hosted), "remove the hosted key for the next run");
    run.NoTbNet = 1;
    strcpy(plan.Prev, plan.Dir);
    strcpy(plan.Dir, "C:\\NEW");
    CHECK(net_plan(&run, &plan) && !plan.Net.Value && plan.Net.Write &&
          retire_net(&run, &plan) && net_finish(&run, &plan, 0) == INST_EXIT_DONE &&
          net_current(INST_MW_KEY) == 0 && file_state(image) == NTI_PRESENT &&
          file_state(media) == NTI_PRESENT,
          "/notbnet after moving Setup saves 0 and keeps the native image and INF");
    strcpy(plan.Prev, plan.Dir);
    strcpy(plan.Dir, "C:\\NEXT");
    CHECK(retire_net(&run, &plan) && file_state(image) == NTI_PRESENT,
          "a second move still protects the native image from retirement");
    run.Major = 3;
    run.Minor = 10;
    run.TbNet = 1;
    run.NoTbNet = 0;
    CHECK(!net_plan(&run, &plan), "NT 3.1 requires its own pair");
    fx_pkg("rdcun31.sys", "mac")->size = 3;
    fx_pkg("nt31\\oemsetup.inf", "nt31")->size = 4;
    CHECK(net_plan(&run, &plan) && inst_eq(plan.NetImage, "rdcun31.sys") &&
          inst_eq(plan.NetInf, "nt31\\oemsetup.inf") && plan.Net.Value == 1,
          "NT 3.1 uses its pair and mode 1");
}

static void seed_host_start(DWORD type, DWORD value)
{
    HKEY key;
    int watch = watchStart;

    watchStart = 0;
    if (fx_open(HKEY_LOCAL_MACHINE, NTI_HOST_KEY, 0, 0, &key) == ERROR_SUCCESS)
        fx_set(key, "Start", 0, type, (const BYTE *)&value, sizeof(value));
    watchStart = watch;
}

static unsigned long current_host_start(void)
{
    unsigned long value;
    int key, start;
    unsigned long type;

    key_start(NTI_HOST_KEY, &key, &start, &type, &value);
    return start == NTI_PRESENT && type == REG_DWORD ? value : 99;
}

static void check_net_state(int mode)
{
    char path[NTI_PATH];
    char line[NTI_REC_LINE];
    DWORD value = (DWORD)mode;

    CHECK_EQ(net_current(INST_MW_KEY), mode, "machine-wide networking after Setup");
    CHECK(inst_nt_set_key("RdcUsbCmNet", path, sizeof(path)), "network record path");
    if (mode < 0) {
        CHECK(strstr(savedRec, path) == NULL && strstr(recText, path) == NULL,
              "no networking row after rollback");
    } else {
        CHECK(inst_nt_set_line(line, sizeof(line), path, REG_DWORD,
                               sizeof(value), (const BYTE *)&value) &&
              strstr(savedRec, line) != NULL && strstr(recText, line) != NULL,
              "previous networking row survives rollback");
    }
}

static void boot_net_setup(int major, DWORD start)
{
    char hash[65];

    reset();
    run.Major = major;
    run.Minor = major == 3 ? 10 : 0;
    run.Yes = run.TbNet = 1;
    plan.In[2] = 1;
    inst_sha256((const unsigned char *)"image", 5, hash);
    fx_pkg(major == 3 ? "rdcun31.sys" : "rdcunet.sys", hash)->size = 5;
    inst_sha256((const unsigned char *)"script", 6, hash);
    fx_pkg(major == 3 ? "nt31\\oemsetup.inf" : "oemsetup.inf", hash)->size = 6;
    seed_host_start(REG_DWORD, start);
    watchStart = 1;
}

static void net_saved_record(char *record)
{
    char footer[32];
    FX_FILE *file;

    strcpy(record, savedRec);
    CHECK(inst_nt_rec_footer(footer, sizeof(footer), inst_nt_rec_text_count(record)),
          "seal the saved networking record");
    strcat(record, footer);
    file = fx_add("C:\\INSTALL\\" NTI_REC_NAME, "record");
    file->bytes = record;
    file->size = strlen(record);
}

static void net_prompt_off(void)
{
    DWORD prior;

    for (prior = 2; prior <= 3; prior++) {
        boot_net_setup(4, prior);
        CHECK(net_plan(&run, &plan) && net_finish(&run, &plan, 0) == INST_EXIT_RESTART,
              "enable networking before the console opt-out");
        CHECK_EQ(current_host_start(), 1, "Setup promoted the host to system start");
        CHECK_EQ(inst_nt_host_prior(savedRec), prior, "Setup recorded the prior Start");

        run.TbNet = run.Yes = 0;
        answers[0] = "N";
        CHECK(net_plan(&run, &plan) && asked == 1 && plan.Net.First &&
              plan.Net.Write && plan.Net.Value == 0,
              "the console answer turns enabled networking off");
        CHECK(net_finish(&run, &plan, 0) != INST_EXIT_FAILED, "console opt-out succeeds");
        CHECK_EQ(net_current(INST_MW_KEY), 0, "console opt-out saves networking off");
        CHECK_EQ(current_host_start(), prior, "console opt-out restores the prior Start");
        CHECK_EQ(startWrites, 2, "console opt-out writes Start once after promotion");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "console opt-out drops the Start row");
    }
}

static void net_host_start(void)
{
    int major;
    int i;
    char record[16384];

    for (major = 3; major <= 4; major++) {
        DWORD prior = major == 3 ? 3 : 2;
        int writesBefore;
        const char *restore = prior == 3 ?
            "Setup set the rdc-winwdm host back to demand start." :
            "Setup set the rdc-winwdm host back to automatic start.";

        boot_net_setup(major, prior);
        CHECK(net_plan(&run, &plan), "accept a readable, enabled host");
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART, "stopped host needs restart");
        CHECK_EQ(current_host_start(), 1, "promote to system start");
        CHECK_EQ(inst_nt_host_prior(savedRec), prior, "save pre-install Start");
        CHECK(strstr(output, "stopped and starts on demand") == NULL, "omit demand-start note");

        run.HostChanged = 0;
        hostScm = NTI_SCM_ACTIVE;
        CHECK_EQ(end_code(0, 1, run.HostChanged), INST_EXIT_RESTART,
                 "a pending host still needs a restart");
        hostScm = NTI_SCM_RUNNING;
        CHECK(net_plan(&run, &plan) && plan.Net.Value == 1, "repeat /tbnet keeps networking");
        writesBefore = writes;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_DONE,
                 "unchanged /tbnet repeat on a running system-start host is done");
        CHECK_EQ(run.HostChanged, 0, "repeat leaves the staged files and networking value alone");
        CHECK_EQ(writes, writesBefore, "repeat makes no fixture registry or file writes");
        ntwDeferred = 1;
        CHECK_EQ(end_code(0, 1, run.HostChanged), INST_EXIT_RESTART,
                 "deferred work still needs a restart");
        ntwDeferred = 0;
        CHECK_EQ(startWrites, 1, "repeat does not write Start again");
        CHECK_EQ(inst_nt_host_prior(savedRec), prior, "repeat keeps the first prior Start");

        hostScm = NTI_SCM_STOPPED;
        run.TbNet = 0;
        run.NoTbNet = 1;
        CHECK(net_plan(&run, &plan) && !plan.Net.Value, "/notbnet plans release");
        CHECK(net_finish(&run, &plan, 0) != INST_EXIT_FAILED, "/notbnet succeeds");
        CHECK_EQ(current_host_start(), prior, "/notbnet restores the prior Start");
        CHECK(strstr(output, restore) != NULL, "/notbnet reports the restored Start");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "/notbnet drops the Start row");

        run.TbNet = 1;
        run.NoTbNet = 0;
        CHECK(net_plan(&run, &plan) && net_finish(&run, &plan, 0) == INST_EXIT_RESTART,
              "enable again before full uninstall");
        net_saved_record(record);
        output[0] = '\0';
        CHECK(run_uninstall(&run) != INST_EXIT_FAILED, "remove the installed networking package");
        CHECK_EQ(current_host_start(), prior, "full uninstall restores the prior Start");
        CHECK(strstr(output, restore) != NULL, "uninstall reports the restored Start");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "uninstall drops the Start row");

        boot_net_setup(major, 3);
        CHECK(net_plan(&run, &plan), "plan the failure cases");
        failCopy = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "staging failure blocks promotion");
        check_net_state(-1);
        failCopy = 0;
        failStartRecord = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "record save failure blocks promotion");
        CHECK_EQ(startWrites, 0, "no write before a successful prior-state save");
        check_net_state(-1);
        failStartWrite = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "Start write fails install");
        CHECK_EQ(current_host_start(), 3, "failed promotion leaves Start alone");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "failed promotion drops the Start row");
        check_net_state(-1);
        failStartReadback = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "failed Start readback fails install");
        CHECK_EQ(current_host_start(), 3, "rollback on readback failure");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "drop the rolled-back promotion");
        check_net_state(-1);
        CHECK_EQ(netWrites, 0, "failed Start readback never writes networking");

        startWrites = 0;
        failNetRecord = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "network record save fails install");
        CHECK_EQ(current_host_start(), 3, "network record failure restores Start");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "network record failure drops the Start row");
        check_net_state(-1);

        startWrites = 0;
        failNetWrite = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "network value write fails install");
        CHECK_EQ(current_host_start(), 3, "network write failure restores Start");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "network write failure drops the Start row");
        check_net_state(-1);

        startWrites = 0;
        failFinalSave = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "final save failure fails install");
        CHECK_EQ(current_host_start(), 3, "rollback on final save failure");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "final save failure drops the Start row");
        check_net_state(-1);

        plan.Net.Value = 0;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_DONE, "seed a recorded opt-out");
        plan.Net.Value = 1;
        startWrites = netWrites = 0;
        failFinalSave = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "final save fails over existing value");
        CHECK_EQ(current_host_start(), 3, "restore Start with a previous networking value");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "restore the previous Start record");
        check_net_state(0);

        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART, "retry the network enable");
        run.NoTbNet = 1;
        plan.Net.Value = 0;
        netWrites = 0;
        failFinalSave = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED, "final save fails on opt-out");
        CHECK_EQ(current_host_start(), 1, "failed opt-out restores system start");
        CHECK_EQ(inst_nt_host_prior(savedRec), 3, "failed opt-out keeps the prior Start row");
        check_net_state(1);

        startWrites = netWrites = 0;
        editStartOnSave = 4;
        failFinalSave = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED,
                 "failed opt-out save with an administrative edit");
        CHECK_EQ(current_host_start(), 4, "opt-out rollback preserves the new Start");
        CHECK_EQ(startWrites, 1, "Setup only wrote the prior Start during opt-out");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "completed opt-out clears the Start row");
        check_net_state(0);

        boot_net_setup(major, 3);
        CHECK(net_plan(&run, &plan), "plan promotion with an administrative edit");
        editStartOnSave = 4;
        failFinalSave = 1;
        CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_FAILED,
                 "failed promotion save with an administrative edit");
        CHECK_EQ(current_host_start(), 4, "promotion rollback preserves the new Start");
        CHECK_EQ(startWrites, 1, "Setup only wrote system start during promotion");
        check_net_state(-1);
    }

    for (i = 0; i <= 1; i++) {
        boot_net_setup(4, (DWORD)i);
        CHECK(net_plan(&run, &plan) && net_finish(&run, &plan, 0) == INST_EXIT_RESTART,
              "installer accepts an existing boot or system start");
        run.TbNet = 0;
        run.NoTbNet = 1;
        CHECK(net_plan(&run, &plan) && net_finish(&run, &plan, 0) != INST_EXIT_FAILED,
              "/notbnet accepts a host Setup did not promote");
        CHECK_EQ(startWrites, 0, "Setup never writes an unowned boot or system Start");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "Setup records no prior Start");
    }

    for (i = 0; i < 4; i++) {
        boot_net_setup(4, 4);
        if (i == 1) seed_host_start(REG_SZ, 3);
        if (i == 2) unreadableKey = NTI_HOST_KEY;
        if (i == 3) key_delete_tree(HKEY_LOCAL_MACHINE, NTI_HOST_KEY);
        CHECK(!net_plan(&run, &plan), "refuse disabled, wrong-type, unreadable or absent Start");
        CHECK_EQ(startWrites, 0, "refused plan leaves Start alone");
    }

    for (i = 0; i < 3; i++) {
        boot_net_setup(4, 3);
        CHECK(net_plan(&run, &plan) && net_finish(&run, &plan, 0) == INST_EXIT_RESTART,
              "promote before relinquishing ownership");
        if (i == 2) key_delete_tree(HKEY_LOCAL_MACHINE, NTI_HOST_KEY);
        else seed_host_start(REG_DWORD, 2);
        if (i == 0) {
            run.TbNet = 0;
            run.NoTbNet = 1;
            CHECK(net_plan(&run, &plan) && net_finish(&run, &plan, 0) != INST_EXIT_FAILED,
                  "/notbnet gives up ownership after a change");
        } else {
            net_saved_record(record);
            CHECK(run_uninstall(&run) != INST_EXIT_FAILED, "uninstall gives up ownership");
        }
        CHECK_EQ(startWrites, 1, "restore leaves the administrator's value or absent key alone");
        CHECK(strstr(output, "host back to") == NULL, "no restore message without a Start write");
        CHECK_EQ(current_host_start(), i == 2 ? 99 : 2, "administrator's change survives");
        CHECK_EQ(inst_nt_host_prior(savedRec), 0, "release drops the saved prior value");
    }
}

static void net_restart(void)
{
    static NTI_DRV cm;
    HKEY key;

    boot_net_setup(4, 1);
    hostScm = NTI_SCM_RUNNING;
    strcpy(cm.Name, "rdcucm");
    strcpy(cm.Image, "rdcucm.sys");
    CHECK(net_plan(&run, &plan), "plan the first /tbnet install on a running system-start host");
    CHECK(rec_save() && write_driver(&run, &cm), "register the hosted connection manager");
    CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART,
             "first /tbnet install on a running system-start host needs a restart");
    CHECK_EQ(startWrites, 0, "the host was already configured for system start");

    run.HostChanged = 0;
    CHECK(write_driver(&run, &cm), "rewrite the hosted connection manager registration");
    CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART,
             "writing a hosted registration alone needs a restart");

    run.HostChanged = 0;
    CHECK(fx_delete("C:\\INSTALL\\tbnet\\oemsetup.inf"), "remove a staged INF");
    CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART,
             "restaging the adapter files alone needs a restart");

    run.HostChanged = 0;
    CHECK(fx_open(HKEY_LOCAL_MACHINE, INST_MW_KEY, 0, 0, &key) == ERROR_SUCCESS &&
          fx_delval(key, "RdcUsbCmNet") == ERROR_SUCCESS,
          "remove the saved networking setting");
    CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART,
             "writing the networking setting alone needs a restart");

    run.HostChanged = 0;
    seed_host_start(REG_DWORD, 3);
    CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART,
             "promoting a running host alone needs a restart");
    CHECK_EQ(startWrites, 1, "write only the promoted Start");

    boot_net_setup(4, 3);
    hostScm = NTI_SCM_RUNNING;
    run.TbNet = 0;
    CHECK(net_plan(&run, &plan) && plan.Net.Value == 0, "plan with networking off");
    CHECK_EQ(net_finish(&run, &plan, 0), INST_EXIT_RESTART,
             "a running demand-start host still needs a restart");
    CHECK_EQ(current_host_start(), 3, "leaving networking off preserves demand start");
}

static void native_net_applet(void)
{
    static const char cards[] = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards";
    HKEY list, card;
    int before;

    reset();
    CHECK(!network_adapter_configured(), "no warning when the adapter is absent");
    CHECK(rec_save() && key_make(HKEY_LOCAL_MACHINE, cards, &list) &&
          key_make(list, "1", &card), "seed the applet's card list");
    CHECK(fx_set(card, "ServiceName", 0, REG_SZ, (const BYTE *)"foreign", 8) == ERROR_SUCCESS &&
          !network_adapter_configured(), "ignore another manufacturer's card");
    CHECK(fx_set(card, "ServiceName", 0, REG_SZ, (const BYTE *)"RdcuNet1",
                 sizeof("RdcuNet1")) == ERROR_SUCCESS, "seed the NT miniport card service");
    before = writes;
    CHECK(network_adapter_configured() && writes == before,
          "detect the miniport instance without editing its entry");
    CHECK(fx_set(card, "ServiceName", 0, REG_SZ, (const BYTE *)"RDCUNET311",
                 sizeof("RDCUNET311")) == ERROR_SUCCESS, "seed the NT 3.1 MAC card service");
    before = writes;
    CHECK(network_adapter_configured() && writes == before,
          "detect the NT 3.1 MAC instance case-insensitively");
}

static void retired_net_upgrade(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM32\\drivers\\rdcunet.sys";
    static const char inf[] = "C:\\INSTALL\\rdcunetw.inf";
    char key[NTI_PATH];
    char cm[NTI_PATH];
    char hash[65];
    char changed[65];
    HKEY k;

    reset();
    inst_sha256((const unsigned char *)"old", 3, hash);
    inst_sha256((const unsigned char *)"changed", 7, changed);
    inst_nt_drv_key(retiredNet.Name, key, sizeof(key));
    inst_nt_drv_key("rdcucm", cm, sizeof(cm));
    CHECK(rec_add(NTI_REC_FILE, image, 3, hash) &&
          rec_add(NTI_REC_INF, inf, 3, hash) &&
          rec_add(NTI_REC_KEY, key, 0, NULL) && rec_save(), "record the old install");
    fx_add(image, hash)->size = 3;
    fx_add(inf, hash)->size = 3;
    CHECK(key_make(HKEY_LOCAL_MACHINE, key, &k) &&
          key_make(HKEY_LOCAL_MACHINE, cm, &k), "seed older hosted keys");
    CHECK(retire_net(&run, &plan) && run.Changed, "upgrade takes out legacy networking");
    CHECK(!file_state(image) && !file_state(inf) && key_there(key) == NTI_ABSENT &&
          key_there(cm) == NTI_PRESENT, "remove miniport files and key while keeping CM");
    CHECK(rec_add(NTI_REC_FILE, image, 3, hash), "record the old image bytes again");
    fx_add(image, changed)->size = 7;
    CHECK(retire_net(&run, &plan) && file_state(image) == NTI_PRESENT,
          "a changed image survives the upgrade");
}

static void retired_net_registry(void)
{
    static const char param[] = NTI_HOST_KEY "\\Drivers\\rdcucm\\Parameters";
    static const char addReg[] = NTI_HOST_KEY "\\Drivers\\rdcucm\\AddReg";
    static const char *const settingKeys[] = {
        param, NTI_HOST_KEY "\\Drivers\\rdcucm\\AddReg\\First\\Driver",
        NTI_HOST_KEY "\\Drivers\\rdcucm\\AddReg\\Second\\Driver", INST_MW_KEY
    };
    HKEY k[4], ids, id;
    DWORD value = 1;
    DWORD type, n;
    char path[NTI_PATH], hash[65], line[1024];
    int i, kind;
    unsigned long size;

    reset();
    CHECK(rec_save(), "save the old install record");
    CHECK(key_make(HKEY_LOCAL_MACHINE, addReg, &ids) &&
          key_make(ids, "First", &id) && key_make(ids, "Second", &id),
          "seed AddReg IDs for enumeration");
    for (i = 0; i < 4; i++) {
        CHECK(key_make(HKEY_LOCAL_MACHINE, settingKeys[i], &k[i]) &&
              fx_set(k[i], "RdcUsbCmNet", 0, REG_DWORD, (BYTE *)&value, sizeof(value)) == ERROR_SUCCESS,
              "seed the saved networking value");
    }
    CHECK(fx_set(k[3], "Other", 0, REG_DWORD, (BYTE *)&value, sizeof(value)) == ERROR_SUCCESS,
          "seed an unrelated machine-wide setting");
    CHECK(inst_nt_set_key("RdcUsbCmNet", path, sizeof(path)) &&
          inst_nt_set_line(line, sizeof(line), path, REG_DWORD, sizeof(value),
                           (const BYTE *)&value), "record the machine-wide value");
    strcat(recText, line);

    unreadableKey = settingKeys[2];
    CHECK_EQ(install_dir_step(&run, &plan), INST_EXIT_FAILED, "unreadable AddReg driver key fails install");
    CHECK(key_there(INST_DIR_KEY) == NTI_ABSENT && rec_find(path, &kind, &size, hash),
          "failed retirement neither writes InstallDir nor drops the SET row");

    unreadableKey = NULL;
    CHECK_EQ(install_dir_step(&run, &plan), INST_EXIT_DONE, "retry completes retirement and writes InstallDir");
    CHECK(key_there(INST_DIR_KEY) == NTI_PRESENT && !rec_find(path, &kind, &size, hash),
          "successful retirement drops the SET row");
    for (i = 0; i < 4; i++) {
        n = sizeof(value);
        CHECK_EQ(fx_query(k[i], "RdcUsbCmNet", NULL, &type, (BYTE *)&value, &n),
                 ERROR_FILE_NOT_FOUND, "retired setting removed");
    }
    n = sizeof(value);
    CHECK_EQ(fx_query(k[3], "Other", NULL, &type, (BYTE *)&value, &n),
             ERROR_SUCCESS, "unrelated machine-wide setting survives");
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
    sprintf(path, "../nt3-4/%s", name);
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

static void sound_reset(int found, int code, int wave, int midi)
{
    reset();
    hcFound = found; hcCode = code; hcRuns = 0; hcRan[0] = '\0';
    soundWave = wave; soundMidi = midi; soundMixer = 0;
}

static DWORD mark_of(const char *path, const char *name)
{
    HKEY key;
    DWORD type, value = 0, size = sizeof(value);

    if (fx_open(HKEY_LOCAL_MACHINE, path, 0, 0, &key) != ERROR_SUCCESS ||
        fx_query(key, name, NULL, &type, (LPBYTE)&value, &size) != ERROR_SUCCESS ||
        type != REG_DWORD) return 0;
    return value;
}

/* The host's key with a hosted driver's key of another name, marked or not,
 * and the automatic step's record. */
static void sound_keys(const char *other, DWORD mark, DWORD made)
{
    HKEY key;
    char path[NTI_PATH];

    saved = 1;
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTI_HOST_KEY, &key), "host key");
    if (made) fx_set(key, "WinMMAuto", 0, REG_DWORD, (const BYTE *)&made, sizeof(made));
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTI_HOST_KEY "\\Drivers", &key), "drivers key");
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTI_HOST_KEY "\\Drivers\\rdcuaud", &key), "audio key");
    fx_set(key, "WinMM", 0, REG_DWORD, (const BYTE *)&made, sizeof(made));
    if (other != NULL) {
        sprintf(path, "%s\\Drivers\\%s", NTI_HOST_KEY, other);
        CHECK(key_make(HKEY_LOCAL_MACHINE, path, &key), "other driver key");
        if (mark) fx_set(key, "WinMM", 0, REG_DWORD, (const BYTE *)&mark, sizeof(mark));
    }
}

static void audio_marks(void)
{
    static char ctlInf[65536], audioInf[2][8192];
    char path[NTI_PATH];
    static NTI_DRV cm;
    int i, wrote = 0;

    reset();
    plan_inf("rdcuxhcw.inf", ctlInf, sizeof(ctlInf));
    fx_pkg("rdcuxhci.sys", "fixture image");
    plan_inf("rdcuauwn.inf", audioInf[0], sizeof(audioInf[0]));
    plan_inf("rdcumdwn.inf", audioInf[1], sizeof(audioInf[1]));
    fx_pkg("rdcuaud.sys", "fixture image");
    fx_pkg("rdcumidi.sys", "fixture image");
    run.Audio = 1;
    CHECK(plan_make(&run, &plan), "plan with the audio pair");
    saved = 1;
    for (i = NTW_AUDIO_FIRST; i < NTW_DEFS; i++) {
        CHECK(plan.D[i] != NULL && write_driver(&run, plan.D[i]),
              "audio driver key written");
        CHECK(inst_nt_drv_key(plan.D[i]->Name, path, sizeof(path)), "key name");
        CHECK_EQ(mark_of(path, "WinMM"), 1, "the audio and MIDI keys are marked");
        wrote++;
    }
    CHECK_EQ(wrote, 2, "both audio keys were written");
    strcpy(cm.Name, "rdcucm");
    strcpy(cm.Image, "rdcucm.sys");
    CHECK(write_driver(&run, &cm), "another driver's key written");
    CHECK(inst_nt_drv_key(cm.Name, path, sizeof(path)), "key name");
    CHECK_EQ(mark_of(path, "WinMM"), 0, "no other driver is marked");
    plan_free(&plan);
}

static void audio_connects(void)
{
    static const struct {
        int found, code, wave, midi;
        const char *says;
    } c[] = {
        { 0, 0, 0, 0, "cannot do it from Setup" },
        { 0, 0, 1, 1, "cannot do it from Setup" },
        { 1, 0, 1, 1, "Sound and MIDI are connected" },
        { 1, 0, 1, 0, "MIDI is not connected" },
        { 1, 3, 0, 1, "sound is not connected to" },
        { 1, -1, 0, 0, "sound is not connected to" },
        { 1, 3, 1, 1, "HOSTCTL reported an error" },
        { 1, -1, 1, 0, "HOSTCTL reported an error" }
    };
    int i;

    for (i = 0; i < (int)(sizeof(c) / sizeof(c[0])); i++) {
        sound_reset(c[i].found, c[i].code, c[i].wave, c[i].midi);
        audio_connect();
        CHECK_EQ(hcNeeded, 1, "connecting needs WDMWAVE.DLL beside HOSTCTL");
        CHECK_EQ(hcRuns, c[i].found, "no HOSTCTL is started without a pair");
        CHECK(!c[i].found || !strcmp(hcRan, "winmm auto"), "the command run");
        CHECK(strstr(output, c[i].says) != NULL, "what Setup says of sound");
    }
}

static void audio_disconnects(void)
{
    static const struct {
        const char *other;
        DWORD mark, made;
        int found, code, left, ok, runs;
        const char *says;
    } c[] = {
        { NULL,  0, 7, 1, 0, 0, 1, 1, NULL },
        { "hda", 0, 7, 1, 0, 0, 1, 1, NULL },
        { "hda", 1, 7, 1, 0, 1, 1, 0, NULL },
        { NULL,  0, 0, 1, 0, 0, 1, 0, NULL },
        { NULL,  0, 0, 1, 0, 1, 1, 0, "still set up for" },
        { NULL,  0, 7, 1, 1, 1, 0, 1, "could not be removed" },
        { NULL,  0, 7, 1, -1, 1, 0, 1, "could not be removed" },
        { NULL,  0, 7, 0, 0, 1, 1, 0, "was not found" },
        { "?",   0, 7, 1, 0, 1, 1, 0, "could not tell whether" }
    };
    int i;

    for (i = 0; i < (int)(sizeof(c) / sizeof(c[0])); i++) {
        sound_reset(c[i].found, c[i].code, c[i].left || c[i].made, 0);
        if (!c[i].left && !c[i].made) soundWave = 0;
        /* "?": another driver's key that cannot be opened. */
        sound_keys(c[i].other, c[i].mark, c[i].made);
        if (c[i].other != NULL && c[i].other[0] == '?')
            unreadableKey = NTI_HOST_KEY "\\Drivers\\?";
        CHECK_EQ(audio_disconnect(), c[i].ok, "whether the audio keys may go");
        CHECK_EQ(hcRuns, c[i].runs, "when winmm remove is run");
        CHECK(!c[i].runs || (!strcmp(hcRan, "winmm remove") && hcNeeded == 0),
              "removing needs no WDMWAVE.DLL");
        CHECK(c[i].says == NULL ? strstr(output, "HOSTCTL") == NULL :
              strstr(output, c[i].says) != NULL, "what the uninstall says of sound");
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
    static char cmInf[16384], filterInf[16384];

    plan_inf("rdcucmw.inf", cmInf, sizeof(cmInf));
    plan_inf("rdcucmf.inx", filterInf, sizeof(filterInf));
    fx_pkg("rdcucm.sys", "fixture image");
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
              strstr(output, "[ ] Class: USB audio and MIDI") &&
              !strstr(output, "Thunderbolt networking") && !writes,
              "read emits the plan and owns its begin-time input");
        CHECK_EQ(inst_ntwf_plan(&window, NULL), -1, "plan is ready for Summary");
        memcpy(selected, window.Choices.On, sizeof(selected));
        selected[NTI_T_XHCI] = selected[NTW_C_AUDIO] = 1;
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

/* rdcuser.sys's kept COM numbers, Services\WDMHOST\RdcUsbSerialPorts (FD
 * record 0038, section 12): taken out with the hosted serial driver's key,
 * values and any subkey, and nothing else of the host's key or of another
 * vendor's serial driver. Modes: 0 both keys there; 1 the table absent;
 * 2 the boot exception; 3 no serial driver in the record; 4 no record (the
 * fallback); 5 a refused delete, then the next run. */
static void hosted_serial_ports_uninstall(void)
{
    static const char drv[] = NTI_HOST_KEY "\\Drivers\\rdcuser";
    static const char table[] = NTI_HOST_KEY "\\RdcUsbSerialPorts";
    static const char sub[] = NTI_HOST_KEY "\\RdcUsbSerialPorts\\Sub";
    static const char other[] = NTI_HOST_KEY "\\Drivers\\rdcuxhci";
    static const char params[] = NTI_HOST_KEY "\\Parameters";
    static const char com[] = "COM5";
    static char saved[4096];
    /* Another vendor's: a hosted driver, a serial service, the port map. */
    static const char *const foreign[] = {
        NTI_HOST_KEY "\\Drivers\\vndserial", NTI_HOST_KEY "\\VndSerialPorts",
        "SYSTEM\\CurrentControlSet\\Services\\VndSer\\Ports",
        "HARDWARE\\DEVICEMAP\\SERIALCOMM"
    };
    int mode, i;

    for (mode = 0; mode <= 5; mode++) {
        char tail[80], *q;
        HKEY host, k;
        DWORD start = 0, type = 0, n = sizeof(start);
        int entries = 0, result;

        reset();
        CHECK(rec_save(), "serial ports: record saved before the seed");
        if (mode != 3) {
            CHECK(rec_add(NTI_REC_KEY, drv, 0, NULL) && key_make(HKEY_LOCAL_MACHINE, drv, &k),
                  "serial ports: seed the hosted serial driver's key");
        }
        CHECK(rec_add(NTI_REC_KEY, other, 0, NULL) && key_make(HKEY_LOCAL_MACHINE, other, &k) &&
              key_make(HKEY_LOCAL_MACHINE, params, &k),
              "serial ports: seed another hosted driver's key and the host's Parameters");
        fx_set(k, "Other", 0, REG_SZ, (const BYTE *)"x", 2);
        for (i = 0; i < 4; i++) {
            CHECK(key_make(HKEY_LOCAL_MACHINE, foreign[i], &k),
                  "serial ports: seed another vendor's serial key");
        }
        if (mode != 1) {
            CHECK(key_make(HKEY_LOCAL_MACHINE, table, &k), "serial ports: seed the table");
            fx_set(k, "USB\\VID_9710&PID_7843\\A1#00", 0, REG_SZ, (const BYTE *)com, sizeof(com));
            CHECK(key_make(HKEY_LOCAL_MACHINE, sub, &k), "serial ports: seed a subkey");
        }
        bootKey = mode == 2;
        if (mode != 4) {
            for (q = recText; (q = strchr(q, '\n')) != NULL; q++) entries++;
            CHECK(inst_nt_rec_footer(tail, sizeof(tail), entries - 1), "serial ports: seal the record");
            strcat(recText, tail);
            /* A copy: the uninstall empties recText before it reads the file. */
            inst_copy(saved, recText, sizeof(saved));
            fx_add("C:\\INSTALL\\" NTI_REC_NAME, "record")->bytes = saved;
            fx_file("C:\\INSTALL\\" NTI_REC_NAME)->size = strlen(saved);
        }
        failKeyDelete = mode == 5 ? 2 : 0;
        run.Uninstall = run.Yes = 1;
        result = run_uninstall(&run);
        if (mode == 5) {
            CHECK(result != INST_EXIT_DONE && key_there(table) == NTI_PRESENT &&
                  strstr(output, "RdcUsbSerialPorts: could not be removed.") != NULL,
                  "serial ports: a refused delete is reported and not taken as done");
            CHECK(key_there(drv) == NTI_ABSENT, "serial ports: the driver's own key went first");
            failKeyDelete = 0;
            result = run_uninstall(&run);
        }
        CHECK(result == INST_EXIT_DONE || result == INST_EXIT_RESTART,
              "serial ports: the uninstall finishes");
        if (mode == 0 || mode == 5) {
            CHECK(key_there(table) == NTI_ABSENT && key_there(sub) == NTI_ABSENT &&
                  key_there(drv) == NTI_ABSENT &&
                  strstr(output, "WDMHOST\\RdcUsbSerialPorts: removed") != NULL,
                  "serial ports: the table goes with the serial driver's key, values and subkey");
        } else if (mode == 1) {
            CHECK(key_there(table) == NTI_ABSENT && key_there(drv) == NTI_ABSENT &&
                  strstr(output, "RdcUsbSerialPorts") == NULL,
                  "serial ports: an absent table is no error and is not named");
        } else {
            CHECK(key_there(table) == NTI_PRESENT && key_there(sub) == NTI_PRESENT,
                  mode == 2 ? "serial ports: the boot exception keeps the table with the keys" :
                  mode == 4 ? "serial ports: without a record nothing shows the table is Setup's" :
                              "serial ports: no serial driver in the record leaves the table");
            CHECK(mode == 3 || strstr(output, "WDMHOST\\RdcUsbSerialPorts: kept") != NULL,
                  "serial ports: the kept table is said");
        }
        CHECK(fx_open(HKEY_LOCAL_MACHINE, NTI_HOST_KEY, 0, KEY_READ, &host) == ERROR_SUCCESS &&
              fx_query(host, "Start", NULL, &type, (BYTE *)&start, &n) == ERROR_SUCCESS &&
              start == 3 && key_there(params) == NTI_PRESENT,
              "serial ports: the host's key, its values and its other subkeys stay");
        for (i = 0; i < 4; i++) {
            CHECK(key_there(foreign[i]) == NTI_PRESENT,
                  "serial ports: another vendor's serial keys stay");
        }
    }
}

#include "test_inst_net_nt.h"

/* The class driver sets' boxes (design record 0057, section 19). */
#define SETS_KEY NTI_HOST_KEY "\\Drivers\\"
static const char *const setNames[INST_SETS] = { "rdcumsc", "rdcuser", "rdcuprn" };
static const char *const setInfs[INST_SETS] = { "rdcumscw.inf", "rdcuserw.inf", "rdcuprnw.inf" };

static void sets_package(void)
{
    static char ctlInf[65536], inf[INST_SETS][65536];
    char name[32];
    int i;

    plan_inf("rdcuxhcw.inf", ctlInf, sizeof(ctlInf));
    fx_pkg("rdcuxhci.sys", "fixture image");
    for (i = 0; i < INST_SETS; i++) {
        plan_inf(setInfs[i], inf[i], sizeof(inf[i]));
        sprintf(name, "%s.sys", setNames[i]);
        fx_pkg(name, "fixture image");
    }
    fx_pkg("rdcuprmn.dll", "fixture image");
}

/* The saved record as the next Setup finds it in a folder. */
static void sets_seal(const char *folder)
{
    static char whole[2][16384];
    static int slot;
    char path[NTI_PATH], tail[80];
    char *text = whole[slot ^= 1], *p;
    FX_FILE *f;
    int n = -1;

    strcpy(text, recText);
    for (p = text; (p = strchr(p, '\n')) != NULL; p++) n++;
    CHECK(inst_nt_rec_footer(tail, sizeof(tail), n), "seal the record");
    strcat(text, tail);
    CHECK_EQ(inst_nt_rec_whole(text, strlen(text)), n, "the record is whole, by the form older Setups read");
    sprintf(path, "%s\\" NTI_REC_NAME, folder);
    f = fx_add(path, "record"); f->bytes = text; f->size = strlen(text);
}

static int firstImage, firstKey; /* the first record saved names rdcuser's */

/* The parts of an install that touch the sets: 1 done, 0 not whole, -1
 * refused. */
static int sets_run(int set, int value)
{
    char path[NTI_PATH], hash[65];
    static const char image[] = "ours";
    HKEY k;
    int i, ok = 1;

    memset(&plan, 0, sizeof(plan));
    memset(run.Sets, 0, sizeof(run.Sets));
    if (set >= 0) run.Sets[set] = value;
    run.Yes = 1;
    output[0] = '\0';
    if (!plan_make(&run, &plan)) { if (!bootKey) CHECK(0, output); plan_free(&plan); return -1; }
    plan_say(&plan, 1);
    CHECK(rec_save(), "the choice is saved first");
    firstImage = strstr(recText, "\\rdcuser.sys|") != NULL;
    firstKey = strstr(recText, "Drivers\\rdcuser|") != NULL || strstr(recText, "Drivers\\rdcuser\r") != NULL;
    inst_sha256((const unsigned char *)image, sizeof(image) - 1, hash);
    for (i = 0; i < INST_SETS; i++) {
        CHECK_EQ(plan.In[NTW_SETS + i], plan.Set[i], "a set goes in with its box");
        if (!plan.In[NTW_SETS + i]) continue;
        sprintf(path, "%s\\%s.sys", plan.Drv, setNames[i]);
        fx_add(path, hash)->size = sizeof(image) - 1;
        CHECK(rec_add(NTI_REC_FILE, path, sizeof(image) - 1, hash), "image");
        sprintf(path, "%s\\%s", plan.Dir, setInfs[i]);
        fx_add(path, hash)->size = sizeof(image) - 1;
        CHECK(rec_add(NTI_REC_INF, path, sizeof(image) - 1, hash), "INF");
        sprintf(path, SETS_KEY "%s", setNames[i]);
        CHECK(rec_add(NTI_REC_KEY, path, 0, NULL) && rec_save() && write_driver(&run, plan.D[NTW_SETS + i]), "key");
        CHECK(key_make(HKEY_LOCAL_MACHINE, path, &k), "the key is there");
    }
    for (i = 0; ok && i < INST_SETS; i++)
        if (plan.SetOut[i]) ok = set_out(&run, &plan, i);
    plan_free(&plan);
    sets_seal("C:\\INSTALL");
    return ok;
}

static int set_state(int set)
{
    char path[NTI_PATH];
    int n;

    sprintf(path, "C:\\WIN\\SYSTEM32\\drivers\\%s.sys", setNames[set]);
    n = file_state(path) == NTI_PRESENT;
    sprintf(path, "C:\\INSTALL\\%s", setInfs[set]);
    n += file_state(path) == NTI_PRESENT;
    sprintf(path, SETS_KEY "%s", setNames[set]);
    return n + (key_there(path) == NTI_PRESENT);
}

static int set_row(int set)
{
    char path[NTI_PATH], sha[65];
    unsigned long size;
    int kind;

    CHECK(inst_nt_set_key(inst_set_off_name(set), path, sizeof(path)), "the row's name");
    return inst_nt_rec_text_find(recText, path, &kind, &size, sha) && kind == NTI_REC_SET;
}

static void sets_start(void)
{
    reset();
    fxPrev = "C:\\INSTALL";
    sets_package();
}

static void class_sets(void)
{
    char path[NTI_PATH];
    HKEY k;
    int set, i;

    for (set = 0; set < INST_SETS; set++) {
        sets_start();
        CHECK_EQ(sets_run(set, 1), 1, "a first install without the set");
        for (i = 0; i < INST_SETS; i++) CHECK_EQ(set_state(i), i == set ? 0 : 3, "only that set is missing");
        CHECK(set_row(set) && !set_row((set + 1) % 3), "the record says so");
        CHECK_EQ(sets_run(-1, 0), 1, "an update");
        CHECK(set_state(set) == 0 && set_row(set), "an update does not bring it back");
        CHECK(strstr(output, "unticked: left out") != NULL, "the plan says it is left out");
        CHECK_EQ(sets_run(set, 2), 1, "ticked later");
        CHECK(set_state(set) == 3 && !set_row(set), "it is installed, the row is gone");
        if (set == INST_SET_SER) CHECK(key_make(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS, &k), "COM numbers");
        CHECK_EQ(sets_run(set, 1), 1, "unticked later");
        CHECK(set_state(set) == 0 && set_row(set), "it is taken away");
        CHECK(strstr(output, inst_set_away(set)) != NULL && strstr(output, "taken away") != NULL, "the plan said so");
        CHECK_EQ(key_there(NTW_SERIAL_PORTS), NTI_ABSENT, "the COM numbers go with serial");
        for (i = 0; i < INST_SETS; i++) if (i != set) CHECK_EQ(set_state(i), 3, "the others stay");
        CHECK(!set_entry(recText, &ntwDefs[NTW_SETS + set], path, sizeof(path), 0), "the record names none of it");
        CHECK_EQ(sets_run(-1, 0), 1, "the next run");
        CHECK(!plan.SetOut[set], "has nothing to take away");
    }
    /* A key that is another's now stays and leaves the record; the file of
     * ours goes. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    CHECK(key_make(HKEY_LOCAL_MACHINE, SETS_KEY "rdcuser", &k), "open the key");
    fx_set(k, "ImagePath", 0, REG_SZ, (const BYTE *)"other\\their.sys", 16);
    CHECK_EQ(sets_run(INST_SET_SER, 1), 1, "serial left out");
    CHECK(set_state(INST_SET_SER) == 1 && key_there(SETS_KEY "rdcuser") == NTI_PRESENT, "the changed key stays, our files go");
    CHECK(!firstKey, "the first record saved does not name it either");
    CHECK(strstr(recText, "Drivers\\rdcuser|") == NULL && strstr(recText, "Drivers\\rdcuser\r") == NULL,
          "the uninstall no longer names it");
    /* The COM table cannot be removed: the key stays, the next run ends it. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS, &k), "COM numbers");
    failKeyDelete = 2;
    CHECK_EQ(sets_run(INST_SET_SER, 1), 0, "a removal that stops is reported");
    CHECK(set_state(INST_SET_SER) == 2 && key_there(NTW_SERIAL_PORTS) == NTI_PRESENT, "with the driver's key gone, the files not");
    failKeyDelete = 0;
    CHECK_EQ(sets_run(-1, 0), 1, "the next run");
    CHECK(set_state(INST_SET_SER) == 0 && key_there(NTW_SERIAL_PORTS) == NTI_ABSENT, "takes it away without a switch");
    /* The driver's key cannot be removed: its COM numbers stay with it. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS, &k), "COM numbers");
    failKeyDelete = 3;
    CHECK_EQ(sets_run(INST_SET_SER, 1), 0, "a key that cannot be removed is reported");
    CHECK(set_state(INST_SET_SER) == 3 && key_there(NTW_SERIAL_PORTS) == NTI_PRESENT, "the driver and its COM numbers stay");
    failKeyDelete = 0;
    /* A changed key that still names our file keeps it. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    CHECK(key_make(HKEY_LOCAL_MACHINE, SETS_KEY "rdcumsc", &k), "open the key");
    fx_set(k, "ImagePath", 0, REG_SZ, (const BYTE *)"\\??\\C:\\WIN\\SYSTEM32\\drivers\\rdcumsc.sys", 40);
    CHECK_EQ(sets_run(INST_SET_STOR, 1), 1, "storage left out");
    CHECK_EQ(file_state("C:\\WIN\\SYSTEM32\\drivers\\rdcumsc.sys"), NTI_PRESENT, "the image stays for that key");
    CHECK(!set_entry(recText, &ntwDefs[NTW_SETS + INST_SET_STOR], path, sizeof(path), 1) &&
          file_state("C:\\INSTALL\\rdcumscw.inf") == NTI_ABSENT, "and is no entry for the uninstall");
    /* An install stopped before the key named its image. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    key_delete_tree(HKEY_LOCAL_MACHINE, SETS_KEY "rdcuser");
    CHECK(key_make(HKEY_LOCAL_MACHINE, SETS_KEY "rdcuser", &k), "the bare key");
    CHECK_EQ(sets_run(INST_SET_SER, 1), 1, "serial left out");
    CHECK_EQ(set_state(INST_SET_SER), 0, "the key and the files go");
    /* The key is gone already, its entry and the table are not. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS, &k), "COM numbers");
    key_delete_tree(HKEY_LOCAL_MACHINE, SETS_KEY "rdcuser");
    CHECK_EQ(sets_run(INST_SET_SER, 1), 1, "serial left out");
    CHECK(key_there(NTW_SERIAL_PORTS) == NTI_ABSENT && set_state(INST_SET_SER) == 0, "the COM numbers go by the entry");
    /* More folders than one in the record: every INF of the set goes. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    for (i = 0; i < 70; i++) {
        sprintf(path, "C:\\F%d\\%s", i, setInfs[INST_SET_PRN]);
        CHECK(rec_add(NTI_REC_INF, path, 4, "0000000000000000000000000000000000000000000000000000000000000001"), "an INF of an earlier folder");
    }
    sets_seal("C:\\INSTALL");
    CHECK_EQ(sets_run(INST_SET_PRN, 1), 1, "printer left out");
    CHECK(!set_entry(recText, &ntwDefs[NTW_SETS + INST_SET_PRN], path, sizeof(path), 1), "no entry of it is left");
    /* An install stopped after its record: only the row is there. */
    sets_start();
    strcpy(recText, NTI_REC_HEAD "\r\n");
    CHECK(inst_nt_set_key(inst_set_off_name(INST_SET_STOR), path, sizeof(path)) &&
          inst_nt_rec_set_put(recText, sizeof(recText), path, REG_DWORD, 4, (const BYTE *)"\1\0\0", rec_save_cb, NULL) == 1,
          "the row alone");
    sets_seal("C:\\INSTALL");
    run.Yes = 1;
    CHECK(run_uninstall(&run) != INST_EXIT_FAILED, "the uninstall");
    CHECK_EQ(file_state("C:\\INSTALL\\" NTI_REC_NAME), NTI_ABSENT, "takes the record away");
    /* Files put before a stop, no key yet. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed");
    inst_nt_rec_text_drop(recText, SETS_KEY "rdcumsc");
    key_delete_tree(HKEY_LOCAL_MACHINE, SETS_KEY "rdcumsc");
    sets_seal("C:\\INSTALL");
    CHECK_EQ(sets_run(INST_SET_STOR, 1), 1, "storage left out after a stopped install");
    CHECK_EQ(set_state(INST_SET_STOR), 0, "its files go as well");
    /* Two records (/to): the registered folder's row counts. */
    sets_start();
    CHECK_EQ(sets_run(INST_SET_STOR, 1), 1, "storage left out in the old folder");
    fxCarry = 1;
    fxPrev = "C:\\OTHER";
    strcpy(recText, NTI_REC_HEAD "\r\n");
    sets_seal("C:\\OTHER");
    CHECK_EQ(sets_run(-1, 0), 1, "back into the old folder");
    CHECK(set_state(INST_SET_STOR) == 3 && !set_row(INST_SET_STOR), "an old folder's row does not count");
    fxCarry = 0;
    /* Serial was taken away after a move to another folder, and another
     * installer's key of that name came: the first folder's old record does
     * not make it ours. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed in the first folder");
    fxCarry = 1;
    fxPrev = "C:\\OTHER";
    strcpy(recText, NTI_REC_HEAD "\r\n");
    CHECK(inst_nt_set_key(inst_set_off_name(INST_SET_SER), path, sizeof(path)) &&
          inst_nt_rec_set_put(recText, sizeof(recText), path, REG_DWORD, 4, (const BYTE *)"\1\0\0", rec_save_cb, NULL) == 1,
          "the second folder's row");
    sets_seal("C:\\OTHER");
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS, &k), "its COM numbers");
    CHECK_EQ(sets_run(-1, 0), 1, "back into the first folder");
    CHECK(key_there(SETS_KEY "rdcuser") == NTI_PRESENT && key_there(NTW_SERIAL_PORTS) == NTI_PRESENT &&
          file_state("C:\\WIN\\SYSTEM32\\drivers\\rdcuser.sys") == NTI_PRESENT, "the other installer's driver stays whole");
    CHECK(!set_entry(recText, &ntwDefs[NTW_SETS + INST_SET_SER], path, sizeof(path), 0), "and is in no record");
    /* The same with the second folder's record lost. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed in the first folder");
    fxCarry = 1;
    fxPrev = "C:\\LOST";
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS, &k), "COM numbers");
    CHECK_EQ(sets_run(INST_SET_SER, 1), 1, "back into the first folder, serial left out");
    CHECK(key_there(SETS_KEY "rdcuser") == NTI_PRESENT && key_there(NTW_SERIAL_PORTS) == NTI_PRESENT, "a key without proof stays");
    fxCarry = 0;
    /* The second folder's install was uninstalled: no folder is registered,
     * the first one's record is still there. */
    sets_start();
    CHECK_EQ(sets_run(-1, 0), 1, "everything installed in the first folder");
    CHECK_EQ(sets_run(-1, 0), 1, "twice");
    CHECK(firstImage && firstKey, "the record names the image and the key");
    fxPrev = "";
    CHECK(key_make(HKEY_LOCAL_MACHINE, NTW_SERIAL_PORTS, &k), "COM numbers");
    CHECK_EQ(sets_run(INST_SET_SER, 1), 1, "back into the first folder, serial left out");
    CHECK(key_there(SETS_KEY "rdcuser") == NTI_PRESENT && key_there(NTW_SERIAL_PORTS) == NTI_PRESENT &&
          file_state("C:\\WIN\\SYSTEM32\\drivers\\rdcuser.sys") == NTI_PRESENT, "another installer's driver stays whole");
    CHECK(firstImage == 0, "the first record saved does not name its image");
    fxPrev = "C:\\INSTALL";
    /* Installed from the RDC driver disk. */
    sets_start();
    bootKey = 1;
    CHECK_EQ(sets_run(INST_SET_STOR, 1), -1, "storage cannot be left out where Windows may start through it");
    CHECK(strstr(output, "RDC USB driver disk") != NULL, "and Setup says why");
    CHECK_EQ(sets_run(-1, 0), 1, "the install without the switch");
    CHECK(set_state(INST_SET_STOR) == 3 && strstr(output, "Always installed here") != NULL, "puts it in and says so");
    fxPrev = "";
    reset();
}

/* The page's boxes, each its own switch. */
static void class_set_boxes(void)
{
    int selected[NTW_CHOICES];
    int set, i;

    for (set = 0; set < INST_SETS; set++) {
        reset();
        sets_package();
        window_begin(0);
        CHECK_EQ(inst_ntwf_read(&window), -1, "the plan is held");
        for (i = 0; i < INST_SETS; i++)
            CHECK(window.Choices.Offered[NTW_C_SETS + i] && window.Choices.On[NTW_C_SETS + i], "a box, ticked");
        memcpy(selected, window.Choices.On, sizeof(selected));
        selected[NTW_C_SETS + set] = 0;
        CHECK_EQ(inst_ntwf_plan(&window, selected), -1, "a box cleared");
        for (i = 0; i < INST_SETS; i++) CHECK_EQ(window.Choices.On[NTW_C_SETS + i], i != set, "that box alone");
        CHECK(!window.Run.Audio && !window.Run.NoAudio, "sound is not touched");
        selected[NTW_C_SETS + set] = 1;
        CHECK_EQ(inst_ntwf_plan(&window, selected), -1, "and ticked again");
        CHECK(window.Choices.On[NTW_C_SETS + set], "it is on");
        inst_ntwf_end(&window);
    }
    reset(); bootKey = 1; sets_package(); window_begin(0);
    CHECK_EQ(inst_ntwf_read(&window), -1, "a system from the driver disk");
    CHECK(!window.Choices.Offered[NTW_C_SETS + INST_SET_STOR] && window.Choices.On[NTW_C_SETS + INST_SET_STOR],
          "has no storage box, storage goes in");
    inst_ntwf_end(&window);
    reset();
}

int main(void)
{
    static NTW_FRONT front = { fx_out, fx_out, ask, NULL, NULL };
    RdcuHostNoDialogs();
    fr = &front;
    native_net_install();
    net_prompt_off();
    net_host_start();
    net_restart();
    native_net_applet();
    native_net_refuses_uninstall();
    native_net_selects_nt_cm();
    retired_net_upgrade();
    retired_net_registry();
    boot_upgrade();
    base_receipt_uninstall(0);
    base_receipt_uninstall(1);
    hosted_serial_ports_uninstall();
    audio_plans();
    dir_alias();
    audio_engine();
    audio_uninstall();
    audio_marks();
    audio_connects();
    audio_disconnects();
    window_install();
    window_uninstall();
    console_routes();
    class_sets();
    class_set_boxes();
    printf("test_ext_ntw: %d checks, %d failures\n", checks, failures); return failures != 0;
}
