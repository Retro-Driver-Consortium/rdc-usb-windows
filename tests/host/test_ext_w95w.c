/* Record 0083: Windows 95 route glue over file and devnode fixtures. */
#include "rdcu_nodialog.h"
#include "ext_route_fixture.h"
#include "../installer/rdcu_inst_w95w.h"
#define W95_PATH MAX_PATH
#include "ext_w95w_types.h"
static int failRename, failMidi, confirmed, question;
static int wuIni, wuCfg, wuOn;
static const INST_W95_OPS *ops;
static INST_OPTS options;
static int bound, ctlState, helperCalls, helperVerdict, changed, wrongLoader;
static char record[W95_REC_BYTES];
static int file_hash(const char *p, char *h, DWORD *n) { return fx_hash(p, n, h); }
static int ctl_read(W95_CTL *c, int *classOnly)
{
    *classOnly = 0; c->Facts.HasDriver = bound;
    strcpy(c->Service, bound ? "libusb0" : "");
    strcpy(c->DevLoader, wrongLoader ? "FOREIGN" : "*WDMKIT");
    return ctlState;
}
static int ask(int k, const char *p, char *b, size_t n)
{
    (void)p;
    question = k;
    return fx_answer(b, n);
}
static int confirm(const char *what) { (void)what; confirmed++; return 1; }
static int pfw_read(const char *pkg, int *present)
{
    (void)pkg;
    *present = 0;
    return 1;
}
static int ready(void) { return 1; }
static int stopped(void) { return 0; }
static void change(void) { changed++; }
static int job(int j, const char *id, const char *d, const char *inf, int force, int nocopy, char *detail, size_t cap)
{
    (void)d; (void)force; (void)detail; (void)cap;
    CHECK(saved, "record saved before helper job");
    CHECK(strcmp(id, extInstance) == 0, "helper uses selected instance");
    if (j == INST_DI_INSTALL) { CHECK(inf && strstr(inf, "rdculib.inf"), "helper receives installed INF"); CHECK(nocopy, "helper does not copy image again"); bound = 1; }
    else bound = 0;
    helperCalls++; return helperVerdict;
}
static int record_write(void)
{
    if (failSave) return 0;
    saved = inst_w95_rec_text(&rec, record, sizeof(record)); return saved;
}
static int record_read(int repair)
{ (void)repair; memset(&rec, 0, sizeof(rec)); return inst_w95_rec_parse(record, &rec) ? 1 : 0; }
static int put_file(const char *src, const char *to)
{
    char h[65]; CHECK(saved, "record saved before image copy");
    if (failCopy || (failMidi && strstr(src, "rdcumidi.sys")) ||
        !file_hash(src, h, NULL)) return 0;
    fx_add(to, badCopy ? "changed" : h); writes++; return 1;
}
static HANDLE fx_create(const char *p, DWORD a, DWORD s, void *sa, DWORD c, DWORD flags, HANDLE t)
{
    (void)a; (void)s; (void)sa; (void)c; (void)flags; (void)t;
    CHECK(saved, "record saved before INF creation"); return (HANDLE)fx_add(p, "pending");
}
static BOOL fx_write(HANDLE h, const void *b, DWORD n, DWORD *w, void *o)
{
    FX_FILE *f = (FX_FILE *)h; (void)o;
    inst_sha256(b, n, f->sha); f->size = n; *w = n; writes++; return TRUE;
}
static BOOL fx_handle(HANDLE h) { (void)h; return TRUE; }
static DWORD fx_short(const char *p, char *b, DWORD n) { inst_copy(b, p, n); return strlen(b); }
static BOOL fx_setattr(const char *p, DWORD a) { (void)p; (void)a; return TRUE; }
static int fx_copy(const char *src, const char *to, int exclusive)
{
    const FX_FILE *f = fx_file(src);
    (void)exclusive;
    CHECK(saved, "audio record saved before copy");
    if (!f || f->state != 1) return 0;
    if (failMidi && strstr(src, "rdcumidi.sys")) return 0;
    fx_add(to, failCopy || badCopy ? "changed" : f->sha);
    return !failCopy;
}
static int fx_move(const char *src, const char *to)
{
    FX_FILE *f = fx_file(src);
    if (!f || f->state != 1 || file_state(to) != 0) return 0;
    if (failRename && strstr(src, ".RD$")) return 0;
    if (strstr(to, "rdcuau95.inf") || strstr(to, "rdcumd95.inf")) {
        CHECK(file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.sys") == 1 &&
              file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.sys") == 1,
              "both audio images are in place before an INF is visible");
    }
    fx_add(to, f->sha);
    f->state = 0;
    return 1;
}
static void fx_seterror(DWORD e) { attrError = e; }
#define CopyFileA fx_copy
#define MoveFileA fx_move
#define SetLastError fx_seterror
#define CreateFileA fx_create
#define WriteFile fx_write
#define FlushFileBuffers fx_handle
#define CloseHandle fx_handle
#define GetShortPathNameA fx_short
#define SetFileAttributesA fx_setattr
static int scan(void) { nCtl = 0; return 1; }
static int record_full(void) { return 0; }
#define file_bytes file_read
#define note say
static DWORD fx_module(HANDLE h, char *p, DWORD n)
{
    (void)h;
    inst_copy(p, "C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE", n);
    return strlen(p);
}
#define GetModuleFileNameA fx_module
static UINT fx_windows(char *p, UINT n)
{
    inst_copy(p, "C:\\WIN", n);
    return strlen(p);
}
static BOOL fx_mkdir(const char *p, void *security)
{
    (void)p;
    (void)security;
    return TRUE;
}
#define GetWindowsDirectoryA fx_windows
#define CreateDirectoryA fx_mkdir
static void usbd_read(const char *p, W95_USBD_SEEN *s)
{
    memset(s, 0, sizeof(*s));
    s->State = file_state(p);
    s->VersionRead = s->Ours = s->State == 1;
}
/* These paths have no printer monitor, network, changed settings or
 * controllers to give back. Fail if the route unexpectedly reaches them. */
static int prn_owned(void) { CHECK(0, "unexpected printer check"); return 0; }
static int prn_register(void) { CHECK(0, "unexpected printer registration"); return 0; }
static int set_defaults_clear(void) { CHECK(0, "unexpected defaults"); return 0; }
static int set_write(const INST_OPTS *o)
{
    CHECK_EQ(o->SetCount, 0, "no settings in audio route");
    return 1;
}
static int net_write(void)
{
    CHECK(!netChoice && !options.TbNet && !options.NoTbNet,
          "no networking changes in audio route");
    return 1;
}
static int gb_run(int failed, int restart, int steps, int allOk)
{
    CHECK(!gbAny && allOk, "no controller give-back in audio route");
    return inst_exit_code(0, failed, restart, steps);
}
static int w95_set_delete(const char *p) { (void)p; return 1; }
static void record_paths(char *a, char *b, char *c)
{ strcpy(a, "C:\\WIN\\RDCUW95.REC"); strcpy(b, "C:\\WIN\\RDCUW95.TMP"); strcpy(c, "C:\\WIN\\RDCUW95.BAK"); }
/* The actual remove_copies loop sees only the matching fixture files. */
static char findDir[512], findPattern[80]; static int findAt;
static BOOL fx_next(HANDLE h, WIN32_FIND_DATAA *fd)
{
    (void)h;
    while (++findAt < fileCount) {
        FX_FILE *f = &files[findAt]; const char *base = strrchr(f->path, '\\');
        if (!base || f->state != 1 || (size_t)(base - f->path) != strlen(findDir) || strncmp(f->path, findDir, strlen(findDir))) continue;
        base++;
        if (!strcmp(findPattern, "*.INF")) { const char *dot = strrchr(base, '.'); if (!dot || _stricmp(dot, ".inf")) continue; }
        else if (_stricmp(base, findPattern)) continue;
        memset(fd, 0, sizeof(*fd)); strcpy(fd->cFileName, base); return TRUE;
    }
    attrError = ERROR_NO_MORE_FILES; return FALSE;
}
static HANDLE fx_first(const char *p, WIN32_FIND_DATAA *fd)
{
    char *slash; strcpy(findDir, p); slash = strrchr(findDir, '\\'); strcpy(findPattern, slash + 1); *slash = 0; findAt = -1;
    if (fx_next((HANDLE)1, fd)) return (HANDLE)1;
    attrError = ERROR_FILE_NOT_FOUND; return INVALID_HANDLE_VALUE;
}
#define FindFirstFileA fx_first
#define FindNextFileA fx_next
#define FindClose fx_handle
/* The fixture has no registered printer monitor. */
static int prn_unregister(void) { return 1; }
#include "ext_w95w_body.h"
static void reset(void)
{
    char p[512];
    fx_reset(); memset(&rec, 0, sizeof(rec)); memset(&options, 0, sizeof(options));
    extSelected = extAvailable = bound = helperCalls = changed = wrongLoader = 0;
    nInfNew = failRename = confirmed = question = 0;
    ctlState = 1; record[0] = 0; helperVerdict = INST_DI_V_INSTALLED;
    failMidi = audioAvailable = audioSelected = 0;
    strcpy(root, "C:\\PKG"); strcpy(winDir, "C:\\WIN");
    sprintf(p, "C:\\PKG\\%s\\%s", INST_EXT_DIR, instExtOld[0].Rel); fx_add(p, instExtOld[0].Sha);
    answers[0] = "1"; answers[1] = "USB\\VID_0403&PID_6001\\1-0000:00:05.0-1";
    CHECK(external_available(), "audited image offered");
}
static int pfw_run_for_uninstall(int mode)
{
    CHECK_EQ(mode, INST_VSD_UNINSTALL, "the hosted uninstall dispatches the VxD removal");
    return INST_EXIT_DONE;
}

static const char audio_folder[] = "C:\\PKG\\winwdm";
static const char wave_image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.sys";
static const char midi_image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.sys";
static const char wave_inf[] = "C:\\WIN\\INF\\OTHER\\rdcuau95.inf";
static const char midi_inf[] = "C:\\WIN\\INF\\OTHER\\rdcumd95.inf";
static const char copy_inf[] = "C:\\WIN\\INF\\OEM1.INF";
static const char kit_drv[] = "C:\\WIN\\SYSTEM\\WDMWAV16.DRV";
static const char kit_inf[] = "C:\\WIN\\INF\\OTHER\\WDMWAV16.INF";

static FX_FILE *audio_source(int i)
{
    static const char *const content[] = {"wave image", "midi image",
                                         "wave INF", "midi INF"};
    char path[W95_PATH];
    char hash[65];

    sprintf(path, "%s\\audio95\\%s", audio_folder, audioName[i]);
    inst_sha256((const unsigned char *)content[i], strlen(content[i]), hash);
    return fx_add(path, hash);
}

static void audio_nt_only(void)
{
    static const char *const present[] = {
        W95_INF_XHCI, "rdcuxhci.sys", W95_INF_EHCI, "rdcuehci.sys",
        W95_PAGE, W95_USBD_SRC, "rdcuauwn.inf", "rdcuaud.sys",
        "rdcumdwn.inf", "rdcumidi.sys"
    };
    char path[W95_PATH];
    unsigned int i;
    reset();
    for (i = 0; i < sizeof(present) / sizeof(present[0]); i++) {
        join(path, sizeof(path), audio_folder, present[i]);
        fx_add(path, "fixture file");
    }
    CHECK(package_read(0), "Windows 95 accepts a package with only NT audio");
    for (i = 0; i < sizeof(clsInfThere) / sizeof(clsInfThere[0]); i++) {
        CHECK(!clsInfThere[i], "NT audio does not enter the Windows 95 class list");
    }
    CHECK(audio_read(audio_folder) && !audioAvailable && !audioSelected,
          "Windows 95 does not offer the NT set");
    CHECK(audio_ask() && !asked && !writes, "NT audio triggers no question or writes");
}

static void audio_cases(void)
{
    const char *const installed[] = {wave_image, midi_image, wave_inf, midi_inf};
    char hash[65];
    int mask;
    int i;

    for (mask = 0; mask < 16; mask++) {
        reset();
        for (i = 0; i < W95_AUDIO_FILES; i++) {
            if (mask & (1 << i)) audio_source(i);
        }
        CHECK_EQ(audio_read(audio_folder), mask == 0 || mask == 15,
                 "audio95 accepts only an absent or complete payload");
        CHECK_EQ(audioAvailable, mask == 15, "offer only for a complete set");
        CHECK(!audioSelected, "audio defaults off");
    }

    for (i = 0; i < W95_AUDIO_FILES; i++) audio_source(i);
    audio_source(2)->state = -1;
    CHECK(!audio_read(audio_folder), "unreadable INF refuses the set");
    audio_source(2);

    options.Yes = 1;
    CHECK(audio_read(audio_folder) && audio_ask(), "unattended default");
    CHECK(!audioSelected && !asked, "/yes stays unchecked");
    options.Audio = 1;
    CHECK(audio_read(audio_folder) && audio_ask() && audioSelected && !asked,
          "/audio selects without asking");
    options.Audio = options.Yes = 0;
    options.NoAudio = 1;
    CHECK(audio_read(audio_folder) && audio_ask() && !audioSelected && !asked,
          "/noaudio skips without asking");
    options.NoAudio = 0;
    answers[0] = "";
    CHECK(audio_ask() && !audioSelected, "Enter leaves audio unchecked");
    asked = 0;
    answers[0] = "?";
    answers[1] = "y";
    CHECK(audio_ask() && audioSelected && asked == 2,
          "interactive choice retries an invalid answer");
    cancelAsk = 1;
    CHECK(!audio_ask(), "interactive cancel stops the run");

    fx_add(wave_inf, audioHash[2]);
    CHECK(!audio_record() && !rec.SumCount, "unrecorded INF blocks replacement");
    fx_file(wave_inf)->state = 0;
    fx_add(wave_image, audioHash[0]);
    CHECK(!audio_record() && !rec.SumCount,
          "same bytes alone do not grant ownership of an existing image");
    fx_delete(wave_image);
    fx_add("C:\\WIN\\INF\\OTHER\\rdcuau95.RD~", "foreign");
    CHECK(!audio_record() && !rec.SumCount, "foreign recovery file blocks install");
    fx_delete("C:\\WIN\\INF\\OTHER\\rdcuau95.RD~");
    fx_add(audioSrc[2], "different");
    CHECK(!audio_record() && !rec.SumCount, "source changed since plan");
    audio_source(2);

    CHECK(audio_record() && record_write(), "record all four hashes before writes");
    CHECK_EQ(rec.SumCount, 4, "exact audio ownership entries");
    failMidi = 1;
    CHECK(!audio_install(), "second image failure is reported");
    CHECK_EQ(file_state(wave_image), 1, "first image can be recovered on retry");
    CHECK(!file_state(wave_inf) && !file_state(midi_inf),
          "no hardware INF is exposed before both images are placed");
    CHECK_EQ(record_read(0), 1, "retry reads the original saved intent");
    failMidi = 0;
    CHECK(audio_record() && record_write() && audio_install(), "retry stages the set");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(file_hash(installed[i], hash, NULL) &&
              inst_w95_rec_ours_as(&rec, audioName[i], hash),
              "installed path holds the recorded image or INF");
    }
    fx_add(copy_inf, audioHash[2]);
    fx_add(wave_image, "foreign");
    fx_add(kit_drv, "kit driver");
    fx_add(kit_inf, "kit INF");
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.RD~", audioHash[1]);
    options.Yes = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "uninstall recorded set");
    CHECK_EQ(file_state(wave_image), 1, "changed image kept");
    CHECK(!file_state(midi_image) && !file_state(wave_inf) &&
          !file_state(midi_inf) && !file_state(copy_inf),
          "owned images and both INF locations are cleaned");
    CHECK(!file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumidi.RD~"),
          "owned recovery image cleaned");
    CHECK(file_state(kit_drv) && file_state(kit_inf), "external kit files kept");

    for (i = 0; i < 2; i++) {
        reset();
        strcpy(record, i ? "damaged" : "");
        options.Yes = 1;
        fx_add(wave_image, "old image");
        fx_add(wave_inf, "old INF");
        CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "legacy removal with lost record");
        CHECK(file_state(wave_image) && file_state(wave_inf),
              "no audio ownership inferred from filename");
        CHECK(strstr(output, "USB audio and MIDI files are left in place.") != NULL,
              "Windows 95 fallback explains audio retention");
    }
}

static void audio_retry(void)
{
    static const char temp[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.RD$";
    static const char backup[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuaud.RD~";
    char oldHash[65];
    int i;

    reset();
    for (i = 0; i < W95_AUDIO_FILES; i++) audio_source(i);
    CHECK(audio_read(audio_folder) && audio_record() && record_write(),
          "record precedes the first copy");
    failCopy = 1;
    CHECK(!audio_install() && !file_state(temp), "failed copy cleans its temporary file");
    failCopy = 0; badCopy = 1;
    CHECK(!audio_install() && !file_state(wave_image) && !file_state(temp),
          "changed bytes are never published");
    badCopy = 0; failRename = 1;
    CHECK(!audio_install() && !file_state(temp), "failed rename cleans its temporary file");
    failRename = 0;
    CHECK(audio_install(), "retry succeeds");

    strcpy(oldHash, audioHash[0]);
    fx_add(copy_inf, audioHash[2]);
    fx_add(audioSrc[0], "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
    fx_add(audioSrc[2], "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB");
    CHECK(audio_read(audio_folder) && audio_record() && record_write(), "record update");
    fx_add(backup, oldHash);
    fx_add(temp, audioHash[0]);
    fx_file(wave_image)->state = 0;
    CHECK(record_read(0), "read interrupted update record");
    sums_prune();
    CHECK(inst_w95_rec_ours_as(&rec, audioName[0], oldHash) &&
          inst_w95_rec_ours_as(&rec, audioName[0], audioHash[0]), "keep both recovery hashes");
    options.NoAudio = 1;
    CHECK(audio_read(audio_folder) && audio_ask() && !audioSelected &&
          file_state(backup) && file_state(copy_inf), "skipping update preserves owned files");
    options.NoAudio = 0;
    nInfNew = 0;
    CHECK(audio_record() && record_write() && audio_install(), "resume interrupted update");
    remove_older_infs();
    CHECK(!file_state(copy_inf), "updated INF retires an older SetupX copy");
}

static void audio_route(void)
{
    static const char *const required[] = {
        W95_INF_XHCI, "rdcuxhci.sys", W95_INF_EHCI, "rdcuehci.sys",
        W95_PAGE, W95_USBD_SRC
    };
    static const char *const destinations[] = {
        wave_image, midi_image, wave_inf, midi_inf
    };
    static char cleanIni[] = "[386Enh]\r\n";
    char path[W95_PATH], hash[65], oldHash[65];
    FX_FILE *f;
    unsigned int i;

    reset();
    /* An audio-only choice, with an already usable usbd.sys. */
    extAvailable = 0;
    for (i = 0; i < sizeof(required) / sizeof(required[0]); i++) {
        join(path, sizeof(path), audio_folder, required[i]);
        inst_sha256((const unsigned char *)required[i], strlen(required[i]), hash);
        fx_add(path, hash);
    }
    f = fx_add("C:\\WIN\\SYSTEM.INI", "clean INI");
    f->bytes = cleanIni;
    f->size = strlen(cleanIni);
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\" W95_USBD_NAME, "installed usbd");
    for (i = 0; i < W95_AUDIO_FILES; i++) audio_source(i);

    CHECK_EQ(inst_w95_read(), -1, "the route reads the complete audio package");
    answers[0] = "no";
    CHECK_EQ(inst_w95_ask(), INST_EXIT_DONE, "declining audio ends the route");
    CHECK(asked == 1 && question == INST_Q_NTAUDIO && !confirmed,
          "decline asks only the audio question");
    CHECK(strstr(output, "nothing is changed.") != NULL,
          "the audio decline explains the no-op");
    CHECK(!saved && !writes && !changed, "the skipped route leaves no writes");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(!file_state(destinations[i]), "the skipped route leaves no audio files");
    }

    inst_sha256((const unsigned char *)"old INF", 7, oldHash);
    fx_add(copy_inf, oldHash);
    CHECK(inst_w95_rec_sum(&rec, audioName[2], oldHash) && record_write(),
          "an earlier SetupX copy has recorded ownership");
    CHECK_EQ(inst_w95_read(), -1, "read the package for the selected route");
    asked = 0;
    answers[0] = "yes";
    CHECK_EQ(inst_w95_ask(), -1, "accepting audio continues to the run");
    CHECK(asked == 1 && question == INST_Q_NTAUDIO && confirmed == 1,
          "the route asks and confirms the audio selection");
    failMidi = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_FAILED, "the route reports a failed audio copy");
    CHECK(file_state(wave_image) && !file_state(midi_image) &&
          !file_state(wave_inf) && !file_state(midi_inf) && file_state(copy_inf),
          "failed audio staging keeps the earlier INF copy and publishes no new INF");
    CHECK(record_read(0) && inst_w95_rec_ours_as(&rec, audioName[0], audioHash[0]),
          "the interrupted run retains ownership of the first image");

    failMidi = 0;
    CHECK_EQ(inst_w95_read(), -1, "read the package again for retry");
    asked = 0;
    CHECK_EQ(inst_w95_ask(), -1, "confirm the retry");
    CHECK_EQ(inst_w95_run(), INST_EXIT_RESTART, "the audio-only route requests a restart");
    CHECK(record_read(0), "the route leaves a readable ownership record");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(file_hash(destinations[i], hash, NULL) &&
              _stricmp(hash, audioHash[i]) == 0 &&
              inst_w95_rec_ours_as(&rec, audioName[i], hash),
              "the route installs and records each exact audio file");
    }
    CHECK(!file_state(copy_inf), "the route retires the earlier SetupX copy");
    options.Yes = 1;
    CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "uninstall the route's saved files");
    for (i = 0; i < W95_AUDIO_FILES; i++) {
        CHECK(!file_state(destinations[i]), "uninstall takes the recorded audio file");
    }
}

int main(void)
{
    static INST_W95_OPS front;
    static const char page_path[] = "C:\\WIN\\SYSTEM\\rdcupg.dll";
    int i;
    RdcuHostNoDialogs();
    front.Ask = ask; front.Confirm = confirm; front.Guard = ready;
    front.PfwRead = pfw_read; front.HelperReady = ready; front.HelperJob = job;
    front.HelperStopped = stopped; front.Changed = change; front.Opts = &options; ops = &front;
    front.PfwRun = pfw_run_for_uninstall;
    front.SelfName = "RDCUINST.EXE";
    for (i = 0; i < 8; i++) {
        reset();
        if (i == 0) bound = 1;
        if (i == 1) ctlState = 0;
        if (i == 2) ctlState = -1;
        if (i == 3) answers[0] = "2";
        if (i == 4) answers[1] = "USB\\CLASS_02";
        if (i == 5) fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\libusb0.sys", "foreign");
        if (i == 6) fx_add("C:\\WIN\\INF\\OTHER\\rdculib.inf", "foreign");
        if (i == 7) { FX_FILE *f = fx_add("C:\\WIN\\INF\\OTHER\\rdculib.inf", "foreign"); f->state = -1; }
        CHECK(external_pick(), "optional conflict continues install");
        CHECK(!extSelected && !writes, "conflict leaves external alone");
        CHECK(strstr(output, "External driver skipped:") != NULL, "clear skip message");
    }
    reset(); options.Yes = 1; CHECK(external_pick() && !extSelected && !asked, "yes never selects");
    reset(); answers[0] = ""; CHECK(external_pick() && !extSelected, "Enter selects none");
    reset(); cancelAsk = 1; CHECK(!external_pick(), "cancel stops");
    for (i = 0; i < 4; i++) {
        reset(); CHECK(external_pick(), "unbound model selected");
        CHECK(external_install(), "route installs libusb");
        CHECK_EQ(helperCalls, 1, "helper binds once");
        CHECK_EQ(rec.CtlCount, 1, "selected instance recorded");
        CHECK_EQ(rec.SumCount, 2, "image and INF hashes recorded");
        CHECK(changed, "successful copy reported");
        if (i == 1) fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\libusb0.sys", "foreign");
        if (i == 2) wrongLoader = 1;
        fx_add(page_path, i == 1 ? "foreign" : instExtOld[0].Sha);
        if (i != 2) {
            CHECK(inst_w95_rec_sum(&rec, "rdcupg.dll", instExtOld[0].Sha) &&
                  record_write(), "page provider ownership recorded");
        }
        if (i == 3) strcpy(record, "broken");
        options.Yes = 1; helperCalls = 0; helperVerdict = INST_DI_V_REMOVED;
        CHECK_EQ(inst_w95_uninstall(), INST_EXIT_DONE, "uninstall from record");
        CHECK_EQ(helperCalls, i == 0 ? 1 : 0, "only recorded unchanged hosted binding removed");
        CHECK_EQ(file_state(page_path), i == 0 ? 0 : 1,
                 "only the recorded unchanged page provider is removed");
        CHECK_EQ(file_state("C:\\WIN\\SYSTEM32\\DRIVERS\\libusb0.sys"), i == 1 || i == 3 ? 1 : 0, "changed or unrecorded external image kept");
    }
    for (i = 0; i < 5; i++) {
        reset(); CHECK(external_pick(), "failure case selected");
        failCopy = i == 0; badCopy = i == 1; failSave = i == 2;
        if (i == 3) bound = 1;
        if (i == 4) fx_add("C:\\WIN\\INF\\OTHER\\rdculib.inf", "foreign");
        CHECK(!external_install(), "failed or raced install reported");
        CHECK_EQ(helperCalls, 0, "failed staging never binds");
    }
    audio_nt_only();
    audio_cases();
    audio_retry();
    audio_route();
    printf("test_ext_w95w: %d checks, %d failures\n", checks, failures); return failures != 0;
}

