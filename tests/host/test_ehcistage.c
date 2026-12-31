/* Confirmed installer routes with host fixtures in place of Windows I/O. */
#include <stdio.h>
#include <string.h>

#define STK_T_UHCI 0
#define STK_T_OHCI 1
#define STK_T_EHCI 2
#define STK_T_XHCI 3
#define INST_INF_XHCI 0
#define INST_INF_UAS 1
#define INST_INF_CM 2
#define INST_INF_CMF 3
#define INST_INF_S98 4
#define INST_INF_NET 5
#define INST_INF_COUNT 6
#define INF_BIT(k) (1U << (k))
#define INST_STAGE_ALL (INF_BIT(INST_INF_COUNT) - 1U)
#define INST_FIRST_WAIT_MS 60000UL
#define INST_INSTALL_WAIT_MS 600000UL
#define INST_BUSY_TRIES 3
#define INST_PATH_CHARS 80
#define INST_GROUP_OK 0
#define INST_EXIT_REFUSED 1
#define INST_EXIT_FAILED 2
#define INST_VE_UAS_DELETE 3
#define INST_VE_UAS_DELETE_CONFLICT 4
#define INST_VE_UNREAD 5

typedef void *HANDLE;
#define INST_ACT_ORPHAN 8
#define PK_COPY 0
#define INST_STEP_BEGIN 0
#define INST_STEP_FAILED 1
#define INST_STEP_DONE 2
#define INST_STEP_LEFT 3
static int staleRepairSkipped;
#define GetLastError() 5UL

#include "ehci_stage_vxd.h"
typedef unsigned long INST_U32;
typedef struct {
    int Usb, NoTbNet, CmOnly, StkTick[4], StkUntick[4], NoPfw;
} TEST_OPTS;
typedef struct {
    int Present, Inf, Runs, Done, Refused, Action;
    const char *Service, *Desc, *Id;
} DEVREC;

static TEST_OPTS opts;
static int unjUnattended, unjServiceContext;
static unsigned long settleLimit;
static DEVREC devs[INST_INF_COUNT];
static int devCount;
static struct { int Nt; } envNow;
static struct { int Offered; } stkEhci;
static int stkRead = 1, stkActs[4] = {0, 0, 1, 0}, ehciWindow = -1;
static int upgOn, upgUas, restagePending[INST_INF_COUNT], restageOk[INST_INF_COUNT];
static int infTrap[INST_INF_COUNT], infFailedRun[INST_INF_COUNT], groupStale[4], staleOwed[4];
static int pfwOnly, pfwRanOnly, tbDevice, tbImage, ehciNone9x, ehciFails, xhciFails;
static int usbInclude, usbFirst, usbOffered, usbWindowTick;
static int groupVerdict[2], pendingUas, queueDuringCopy, residentReads;
static int fnReady, fnUasOwn, fnChoice;
static int inst_eng_uas_follows_xhci(void) { return fnReady && !fnUasOwn; }
static int tbInclude, uasInclude, osKind;
static int flagFailed, flagRestart, flagSteps, runCancelled, runChanging;
static int firstSettle, allowUnsteady, consentAsked, planChanged, scanCount;
static int planChecks;
static struct { int (*WaitInstall)(unsigned long); } api;
static int progNextKind, dpLeftOff, helperRan, storChosen, lastScanOk;
static int takeover, absent, staleBus, xhciRepair, staleFiles, olderUas;
static int leftChosen, setting, directoryFails, moveRequested;
static int committedCopy;
static int errorShown, stepFailed, devicePathWrites, resultShown;
static int removed, settingsWritten, uasUpdated, staleFixed;
static int toolsInstalled, arpWritten, namesUpdated, managerOpened;
static unsigned flatStageMask = INST_STAGE_ALL, copied, applied;
static const char toolDir[] = "INSTDIR", oldToolDir[] = "OLDDIR";
static char srcDir[INST_PATH_CHARS];
static const char *staged[16];
static int count;
static const char *const instInfFile[INST_INF_COUNT] = {
    "rdcuxhci.inf", "rdcuas.inf", "rdcucm.inf", "rdcucmf.inf", "stor98.inf",
    "rdcunet.inf"
};
static const char *infText[INST_INF_COUNT], *infKeep[INST_INF_COUNT];

int inst_stk_ehci_in(int acts, int offered, int tick, int untick, int window);
const char *inst_confirm_text(int runs, int writes, int nt, int unsure);
const char *inst_summary_head(int runs, int writes, int other, int nt);
static int flat_inf_in_plan(const char *base);
static int stage_nt(unsigned mask);

static void stage_inf(const char *inf) { staged[count++] = inf; }
static int inst_eq(const char *a, const char *b) { return strcmp(a, b) == 0; }
static int any_runs(int inf, int controllers)
{
    return controllers != 1 && devs[inf].Runs && !devs[inf].Done;
}

static int take_planned(int usb) { return usb && takeover; }
static int uas_absent_count(void) { return absent; }
static int stale_bus_due(void) { return staleBus; }
static int x98_place_9x(void) { return xhciRepair; }
static int moving(void) { return moveRequested; }
static int local_committed(const char *dir)
{
    return inst_eq(dir, oldToolDir) && committedCopy;
}
static int make_dirs(const char *dir)
{
    return inst_eq(dir, toolDir) && !directoryFails;
}
static int ehci_run_nt(void)
{
    if (stkEhci.Offered && (ehciWindow < 0 ? !opts.StkUntick[STK_T_EHCI] :
                                           ehciWindow)) {
        stage_inf("rdcuehci.inf");
    }
    return 1;
}
static void ehci_run_9x(void)
{
    (void)ehci_run_nt();
    ehciNone9x = ehciFails;
    infFailedRun[INST_INF_XHCI] = xhciFails;
}
static void ehci_own_write(void) {}
static void ehci_handback_run(void) {}
static int make_local_copy(void)
{
    int k;

    strcpy(srcDir, toolDir);
    copied = 0;
    for (k = 0; k < INST_INF_COUNT; k++) {
        if (infText[k] != NULL && flat_inf_in_plan(instInfFile[k])) {
            copied |= INF_BIT(k);
        }
    }
    return 1;
}
static int devicepath_update(const char *dir)
{
    int k;

    if (!inst_eq(dir, srcDir)) return 0;
    devicePathWrites++;
    for (k = 0; k < INST_INF_COUNT; k++) {
        if (copied & INF_BIT(k)) {
            stage_inf(instInfFile[k]);
        }
    }
    return 1;
}

static int settle(unsigned long limit, unsigned long quiet,
                  unsigned long floor, int cancel)
{
    settleLimit = limit;
    (void)quiet; (void)floor;
    return cancel ? firstSettle : 1;
}
static int settle_first_consent(void)
{
    consentAsked++;
    return allowUnsteady;
}
static void settle_first_stopped(void) { flagSteps = 1; }
static INST_U32 devs_signature(void) { return 42 + planChanged * scanCount; }
static int scan(void)
{
    scanCount++;
    return 1;
}
/* Function choices are exercised by the section 9.7 host suites. */
#define INST_FN_UAS 0
static void inst_fn_tick(int *choice, const void *env, int row, int tick)
{
    (void)choice;
    (void)env;
    (void)row;
    (void)tick;
}
static void fn_replan(void) {}
static void plan(void) {}
static void settle_failed(int result, const char *wait)
{
    (void)result; (void)wait;
}
static int tmp_orphan_9x(int doit) { return doit; }
static void take_lock(void) {}
static void take_rec_tidy(void) {}
static int fn_trust_add(void) { return 1; }
static void left_remove(void) { removed += leftChosen; }
static void prog_copy_retire(void) {}
static void prog_retire_devices(void) {}
static void move_ready(void) {}
static int begin_move(void) { return 1; }
static int record_dir_locked(void) { return 1; }
static void out(const char *fmt, ...)
{
    if (strstr(fmt, "could not be created") != NULL) errorShown++;
}
static void logonly(const char *fmt, ...) { (void)fmt; }
static void step(int state, const char *fmt, ...)
{
    staleRepairSkipped += state == INST_STEP_LEFT &&
                          strcmp(fmt, "Skipped the disconnected USB binding repair") == 0;
    stepFailed += state == INST_STEP_FAILED;
}
static int inst_exit_code(int refused, int failed, int restart, int steps)
{
    return refused * 2 + failed + restart * 4 + steps * 8;
}
static int tools_only_run(void) { return 0; }
#define INST_ARCH_X86 0
#define INST_MY_ARCH INST_ARCH_X86
static int haveCm;
static void hlpr_resume_restart(void) {}
static const char *run_name(void) { return "Setup"; }
static int wait_available(unsigned long timeout) { (void)timeout; return 0; }
static int plan_still_holds(INST_U32 before)
{
    planChecks++;
    return before == 42 && !planChanged;
}
static int failStage1;
static unsigned stagedForUpgrade;

static int vmdLine;         /* SYSTEM.INI has mouse=*vmd (record 0292) */
static int vmdFirst;        /* it was put right before any driver      */
static int vmdWaits;        /* an earlier run's text waits for the start */
static int vmd_waits(void)
{
    flagRestart |= vmdWaits;
    return vmdWaits;
}
static int vmd_run(void)
{
    flagRestart |= vmdLine != 0;
    vmdFirst = vmdLine && !applied && !helperRan;
    return vmdLine >= 0;
}

static int upg_stage1(void)
{
    vmdLine = 0;
    stagedForUpgrade = devicePathWrites ? copied : 0;
    return !failStage1;
}
static int barrier(void) { return 1; }
static int go_on(void) { return !runCancelled; }
static int install_inf(int inf, int controllers)
{
    (void)controllers;
    applied |= INF_BIT(inf);
    devs[inf].Done = 1;
    return 1;
}
static int take_run(void) { return 1; }
static int uas_absent_nt(void) { return 1; }
static void stale_files_nt(void)
{
    staleFixed += staleFiles;
    uasUpdated += usbInclude && uasInclude && olderUas;
}
static void usbui_place_nt(void) {}
static const char *inst_action_text(int action) { (void)action; return ""; }
static void write_values(void) { settingsWritten += setting; }
static int pfwBoxMode, pfwSystem, pfwCarried, pfwRan;
static int tb_there(void) { return tbDevice; }
static int tb_image_9x(void) { return tbImage; }
int inst_pfw_decode_only(int mode, int runMode, int tbThere);
static int pfw_mode(int uninstall) { (void)uninstall; return pfwBoxMode; }
static int pfw_kind(void) { return pfwSystem; }
static int pfw_have(void) { return pfwCarried; }
static int pfw_run_mode(void);
int inst_pfw_usb_mode(int mode, int sysKind, int havePfw, int noSwitch, int usbIn);
static void pfw_run(int mode) { pfwRan = mode; pfwRanOnly = pfwOnly; }
static void cm_xhci_entries(void) {}
static void check_results(void) { resultShown++; }
static void check_results_9x(void) { resultShown++; }
static void psw_write_proposed(void) {}
static void restage_settle(void) {}
static int restage_write(void) { return 1; }
static void tray_install(void) { toolsInstalled++; }
static void own_install(void) {}
static void cls_install(void) {}
static int manualCopies, manualCopyFails, retireManual;
static int have_disk_copy(void)
{
    manualCopies++;
    return !manualCopyFails;
}
static unsigned flat_copy_mask_9x(unsigned mask) { return mask; }
static void old_dir_cleanup(int manualCopied) { retireManual = manualCopied; }
static void arp_write(int mode) { (void)mode; arpWritten++; }
static void names_reconcile(int mode) { (void)mode; namesUpdated++; }
static void tb_later_note(const char *dir) { (void)dir; }
static int run_tools_only_9x(void) { return -1; }
static int group_of_inf(int inf) { return inf == INST_INF_UAS; }
static int sys_9x_paths(const char *name, char *src, char *dst, size_t cap)
{
    (void)cap;
    sprintf(src, "INSTDIR\\%s", name);
    sprintf(dst, "C:\\WIN\\SYSTEM32\\DRIVERS\\%s", name);
    return 1;
}
static HANDLE sys_9x_lock(void) { return (HANDLE)1; }
static void sys_9x_unlock(HANDLE lock) { (void)lock; }
static void sys_9x_side(const char *dst, const char *ext, char *tmp, size_t cap)
{
    (void)cap;
    strcpy(tmp, dst);
    strcpy(strrchr(tmp, '.'), ext);
}
static int sys_9x_entry(const char *dst, const char *tmp)
{
    (void)dst; (void)tmp;
    residentReads++;
    return pendingUas ? INST_VE_UAS_DELETE : 0;
}
static void sys_9x_conflict(const char *dst, int entry)
{ (void)dst; (void)entry; }
static int sys_9x_uas_wait(const char *dst, int entry);
static void drivers_9x(void)
{
    if (queueDuringCopy && devicePathWrites) {
        sys_9x_uas_wait("rdcuas.sys", INST_VE_UAS_DELETE);
    }
}
static void helper_installs(unsigned mask)
{
    int k;

    for (k = 0; k < INST_INF_COUNT; k++) {
        if ((mask & INF_BIT(k)) && any_runs(k, -1)) install_inf(k, -1);
    }
    helperRan = applied != 0;
}
static int failAfterIndex, cancelAfterIndex;

static void pdr_install(void)
{
    flagFailed |= failAfterIndex;
    runCancelled |= cancelAfterIndex;
}
static int controllerRecoveryBlocked;
static int recover_controller_inf_9x(void) { return !controllerRecoveryBlocked; }
static void refresh_controller_inf_9x(void) {}
static int recover_storage_infs_9x(void) { return 1; }
static int recover_uas_inf_9x(void) { return 1; }
static int upgBegun, uasLateReady, uasFinish, staleReads, uasReadyAtRepair;

static int finish_uas_inf_9x(int commit)
{
    uasFinish = commit ? 1 : -1;
    uasLateReady = commit;
    return 1;
}
static void stale_usb_9x(int apply)
{
    staleReads += apply;
    uasReadyAtRepair = uasFinish == 1;
}
static int uas_considered_9x(int report) { (void)report; return 0; }
static void stor_front_install(void) {}
static const char *steps_why(const char *id) { (void)id; return NULL; }
static int steps_9x(const char *dir) { (void)dir; return 0; }
static void offer_devicepath_steps(const char *dir) { (void)dir; }
static void open_device_manager(int show) { (void)show; managerOpened++; }
static void inst_copy(char *path, const char *src, size_t cap)
{
    if (strlen(src) < cap) strcpy(path, src);
}
static int planned_runs(void) { return 0; }
static int values_to_write(void) { return setting; }
static const char *inst_tools_only_text(void) { return "tools"; }
static const char *upg_plan_text(void) { return "upgrade"; }

/* The older Windows INF copy fixtures. */
#define W95_INFS 3
#define W95_INF_MAX 16
#define NTI_REC_INF 0
static const struct { const char *Inf, *Inf2; } ntwDefs[] = {
    { "rdcuxhcw.inf", NULL }, { "rdcuehcw.inf", NULL },
    { "rdcucmw.inf", "rdcucmf.inx" }, { "rdcuhdu.inf", NULL },
    { "rdcumscw.inf", NULL },
    { "rdcuserw.inf", NULL }, { "rdcuprnw.inf", NULL }
};
#define NTW_DEFS ((int)(sizeof(ntwDefs) / sizeof(ntwDefs[0])))
typedef struct {
    int *D[NTW_DEFS];
    int In[NTW_DEFS], Boxes[4];
    const char *Dir;
} NTW_PLAN;
static int inst_nt_drv_filter(int *driver, const int *boxes)
{
    (void)boxes;
    return *driver;
}
static int inst_nt_drv_in(const int *driver) { return *driver; }
static int first[4], gbInf[2], cmInclude, mscThere;
static int nCtl;
static struct { struct { int Type; } Ctrl; int Install; } ctls[1];
static const char *winDir = "WINDOWS";
static const char *infName[] = { "rdcuxhcw.inf", "rdcuehcw.inf", "rdcucmw.inf" };
static const char *infSrc[] = { "xhci", "ehci", "cm" };
static const int clsInfThere[] = { 1, 1 };
static const char *clsInfName[] = { "rdcuhdu.inf", "rdcuserw.inf" };
static const char *clsInfSrc[] = { "hid", "serial" };
static const char *mscInfName[2], *mscInfSrc[2];
static int cls_in(int i) { return clsInfThere[i]; }
#ifndef INST_SET_STOR
#define INST_SET_STOR 0
#endif
static int set_in(int s) { return s == INST_SET_STOR && mscThere; }
static struct { int InfCount; char InfPath[W95_INF_MAX][40]; } rec;

static int pkg_path(const NTW_PLAN *p, const char *inf, char *path, size_t cap)
{
    (void)p;
    if (strlen(inf) >= cap) return 0;
    strcpy(path, inf);
    return 1;
}

static int install_file(const char *path, const char *dir, const char *inf,
                        const char *temp, int kind, unsigned long *n, char *sha)
{
    (void)path; (void)dir; (void)temp; (void)kind; (void)n; (void)sha;
    stage_inf(inf);
    return 1;
}

static int put_inf_new(const char *inf, const char *src, const char *to)
{
    (void)src; (void)to;
    stage_inf(inf);
    return 1;
}

static int join(char *path, size_t cap, const char *dir, const char *name)
{
    if (strlen(dir) + strlen(name) + 1 >= cap) return 0;
    sprintf(path, "%s\\%s", dir, name);
    return 1;
}

static void CreateDirectoryA(const char *path, void *security)
{
    (void)path; (void)security;
}

static void changed(void) {}
static const struct {
    const TEST_OPTS *Opts;
    void (*Changed)(void);
} oldOps = { &opts, changed };
#define ops (&oldOps)
#define say out

static int stScreens;
static int uas_boot_trigger(const char *command)
{
    return command == NULL;
}

static void net_write(void) {}
#include "ehci_stage_routes.h"

static int checks, failures;

static void expect(int ok, const char *scenario, const char *check)
{
    checks++;
    if (!ok) {
        fprintf(stderr, "%s: %s\n", scenario, check);
        failures++;
    }
}

static void reset(int nt)
{
    int k;

    controllerRecoveryBlocked = 0;
    upgBegun = uasLateReady = uasFinish = staleReads = uasReadyAtRepair = 0;
    staleRepairSkipped = failAfterIndex = cancelAfterIndex = runCancelled = 0;
    memset(&opts, 0, sizeof(opts));
    memset(devs, 0, sizeof(devs));
    memset(restagePending, 0, sizeof(restagePending));
    memset(restageOk, 0, sizeof(restageOk));
    envNow.Nt = nt;
    stkEhci.Offered = 1;
    ehciWindow = -1;
    usbInclude = usbFirst = usbOffered = 1;
    usbWindowTick = 0;
    for (k = 0; k < INST_INF_COUNT; k++) {
        infText[k] = k == INST_INF_XHCI ? "xhci" : NULL;
        infKeep[k] = NULL;
        devs[k].Inf = k;
        devs[k].Service = devs[k].Desc = devs[k].Id = "";
    }
    devCount = INST_INF_COUNT;
    upgOn = upgUas = takeover = absent = staleBus = xhciRepair = 0;
    moveRequested = committedCopy = 0;
    staleFiles = olderUas = uasInclude = groupStale[1] = 0;
    leftChosen = setting = directoryFails = 0;
    errorShown = stepFailed = devicePathWrites = resultShown = 0;
    removed = settingsWritten = uasUpdated = staleFixed = 0;
    toolsInstalled = arpWritten = namesUpdated = managerOpened = 0;
    count = flagFailed = flagSteps = helperRan = 0;
    failStage1 = 0;
    stagedForUpgrade = 0;
    manualCopies = manualCopyFails = retireManual = 0;
    firstSettle = 1;
    pendingUas = queueDuringCopy = residentReads = flagRestart = 0;
    groupVerdict[0] = groupVerdict[1] = INST_GROUP_OK;
    memset(infTrap, 0, sizeof(infTrap));
    memset(infFailedRun, 0, sizeof(infFailedRun));
    allowUnsteady = consentAsked = planChanged = scanCount = planChecks = 0;
    api.WaitInstall = wait_available;
    applied = 0;
    srcDir[0] = '\0';
}

/* Design record 0290: which mode an install run gives RDCUPFW's step. */
static void check_vxd(void)
{
    static const struct {
        int Nt, Usb, Ehci, CmOnly, NoPfw, Box, Want;
        const char *What;
        int TbDevice, TbImage, XhciFails, EhciFails, Only;
    } c[] = {
        { 0, 1, 0, 0, 0, INST_VSD_INACTIVE, INST_VSD_SELECTED, "98: the USB 3 driver alone", 0, 0, 0, 0, 1 },
        { 0, 0, 1, 0, 0, INST_VSD_INACTIVE, INST_VSD_SELECTED, "98: the USB 2 driver alone", 0, 0, 0, 0, 1 },
        { 0, 1, 1, 0, 0, INST_VSD_INACTIVE, INST_VSD_SELECTED, "98: the Thunderbolt driver there already", 1, 0, 0, 0, 0 },
        { 0, 1, 1, 0, 0, INST_VSD_INACTIVE, INST_VSD_SELECTED, "98: its controller not present now", 0, 1, 0, 0, 0 },
        { 0, 1, 1, 0, 0, INST_VSD_INACTIVE, INST_VSD_SELECTED, "98: the USB 3 driver failed, not the USB 2 one", 0, 0, 1, 0, 1 },
        { 0, 1, 1, 0, 0, INST_VSD_INACTIVE, INST_VSD_SELECTED, "98: the USB 2 driver failed, not the USB 3 one", 0, 0, 0, 1, 1 },
        { 0, 1, 1, 0, 0, INST_VSD_INACTIVE, INST_VSD_INACTIVE, "98: both failed", 0, 0, 1, 1, 0 },
        { 0, 1, 0, 0, 0, INST_VSD_INACTIVE, INST_VSD_INACTIVE, "98: the USB 3 driver alone failed", 0, 0, 1, 0, 0 },
        { 0, 1, 1, 0, 0, INST_VSD_SELECTED, INST_VSD_SELECTED, "98: the box ticked, both failed", 0, 0, 1, 1, 0 },
        { 0, 0, 0, 0, 0, INST_VSD_INACTIVE, INST_VSD_INACTIVE, "98: no USB driver" },
        { 0, 0, 1, 1, 0, INST_VSD_INACTIVE, INST_VSD_INACTIVE, "98: /cmonly" },
        { 0, 1, 1, 0, 1, INST_VSD_INACTIVE, INST_VSD_DESELECTED, "98: /nordcupfw" },
        { 0, 1, 1, 0, 0, INST_VSD_DESELECTED, INST_VSD_DESELECTED, "98: the box unticked" },
        { 0, 1, 1, 0, 0, INST_VSD_SELECTED, INST_VSD_SELECTED, "98: the box ticked" },
        { 1, 1, 1, 0, 0, INST_VSD_INACTIVE, INST_VSD_INACTIVE, "2000 and later" }
    };
    int i;

    for (i = 0; i < (int)(sizeof(c) / sizeof(c[0])); i++) {
        reset(c[i].Nt);
        pfwSystem = c[i].Nt ? INST_PFW_SYS_ALWAYS : INST_PFW_SYS_9X;
        pfwCarried = 1;
        pfwBoxMode = c[i].Box;
        pfwRan = -1;
        opts.CmOnly = c[i].CmOnly;
        opts.NoPfw = c[i].NoPfw;
        opts.StkUntick[STK_T_EHCI] = !c[i].Ehci;
        usbInclude = usbFirst = c[i].Usb;
        tbDevice = c[i].TbDevice;
        tbImage = c[i].TbImage;
        xhciFails = c[i].XhciFails;
        ehciFails = c[i].EhciFails;
        ehciNone9x = pfwOnly = pfwRanOnly = 0;
        (void)(c[i].Nt ? run_install_nt() : run_install_9x());
        expect(pfwRan == c[i].Want, c[i].What, "the VxD step's mode");
        expect(pfwRanOnly == c[i].Only, c[i].What, "the VxD's decode pass alone");
    }
    tbDevice = tbImage = xhciFails = ehciFails = ehciNone9x = 0;
    infFailedRun[INST_INF_XHCI] = 0;
    pfwBoxMode = INST_VSD_NONE;
    pfwCarried = 0;
}

static void device_work(int inf)
{
    infText[inf] = "selected";
    devs[inf].Present = devs[inf].Runs = 1;
}

static void check_run(const char *scenario, unsigned general, int ehci)
{
    int k, next = 0, rc;

    rc = envNow.Nt ? run_install_nt() : run_install_9x();
    expect(rc == 0, scenario, "unexpected install result");
    expect(manualCopies == 1 && retireManual, scenario,
           "copy Have Disk media even when there is no ordinary staging");
    for (k = 0; k < INST_INF_COUNT; k++) {
        if (general & INF_BIT(k)) {
            expect(next < count && inst_eq(staged[next], instInfFile[k]),
                   scenario, instInfFile[k]);
            next++;
        }
    }
    expect(count == next + ehci &&
           (!ehci || inst_eq(staged[next], "rdcuehci.inf")),
           scenario, "unexpected INF set or order");
    expect(devicePathWrites == (!envNow.Nt && general != 0),
           scenario, "unexpected DevicePath writes");
    expect(resultShown == 1 && toolsInstalled == 1 && arpWritten == 1 &&
           namesUpdated == (usbInclude || tbInclude) &&
           managerOpened == !envNow.Nt,
           scenario, "results, tools, ARP, names or Device Manager skipped");
}

static void check_modern(int nt)
{
    const char *name = nt ? "NT console default" : "9x console default";
    int k;

    reset(nt);
    leftChosen = setting = staleFiles = 1;
    expect(inst_eq(confirm_words(0, 1, nt, 0), "Install the drivers now"),
           name, "console confirmation must describe the install");
    check_run(name, 0, 1);
    expect(removed == 1 && settingsWritten == 1 &&
           staleFixed == nt, name, "confirmed work was skipped");

    reset(nt);
    ehciWindow = 1;
    opts.StkUntick[STK_T_EHCI] = 1;
    expect(inst_eq(inst_eng_confirm_text(), "Install the drivers now") &&
           inst_eq(inst_eng_summary_head(0, 0), "Install the drivers now"),
           "window tick", "window confirmation and Summary must describe the install");
    inst_eng_usb_choose(1);
    check_run("window EHCI tick with unchanged USB choice", 0, 1);

    reset(nt);
    ehciWindow = 1;
    opts.StkUntick[STK_T_XHCI] = 1;
    usb_apply(0);
    usbFirst = usbInclude;
    inst_eng_usb_choose(1);
    inst_eng_usb_choose(1);
    check_run("window USB tick over /noxhci", INF_BIT(INST_INF_XHCI), 1);
    inst_eng_usb_choose(0);
    expect(stage_plan() == 0, "window back to initial USB choice",
           "a withdrawn selection kept general staging");

    reset(nt);
    ehciWindow = 1;
    opts.Usb = 1;
    inst_eng_usb_choose(0);
    expect(stage_plan() == 0, "window USB untick over /xhci",
           "the overridden switch kept general staging");
    check_run("window USB untick over /xhci", 0, 1);

    reset(nt);
    ehciWindow = 0;
    opts.StkTick[STK_T_EHCI] = 1;
    check_run("window untick overrides switch", INF_BIT(INST_INF_XHCI), 0);

    reset(nt);
    opts.StkTick[STK_T_EHCI] = 1;
    device_work(INST_INF_XHCI);
    check_run("explicit EHCI with xHCI device work", INF_BIT(INST_INF_XHCI), 1);
    expect(applied == INF_BIT(INST_INF_XHCI), name, "xHCI device install skipped");

    reset(nt);
    opts.Usb = 1;
    check_run("explicit xHCI", INF_BIT(INST_INF_XHCI), 1);

    reset(nt);
    upgOn = 1;
    check_run("upgrade", INF_BIT(INST_INF_XHCI), 1);

    reset(nt);
    restagePending[INST_INF_XHCI] = 1;
    check_run("pending xHCI restage", INF_BIT(INST_INF_XHCI), 1);

    reset(nt);
    restageOk[INST_INF_XHCI] = 1;
    check_run("new xHCI restage", INF_BIT(INST_INF_XHCI), 1);

    reset(nt);
    device_work(INST_INF_UAS);
    check_run("UAS device without xHCI device work", INF_BIT(INST_INF_UAS), 1);
    expect(applied == INF_BIT(INST_INF_UAS), name, "UAS device install skipped");

    for (k = INST_INF_CM; k <= INST_INF_NET; k++) {
        if (k == INST_INF_S98 || (!nt && k == INST_INF_CMF)) continue;
        reset(nt);
        device_work(k);
        check_run(instInfFile[k], INF_BIT(k), 1);
        expect(applied == INF_BIT(k), instInfFile[k], "confirmed device skipped");
    }

    if (nt) {
        reset(nt);
        takeover = 1;
        check_run("xHCI takeover", INF_BIT(INST_INF_XHCI), 1);
        reset(nt);
        takeover = 1;
        inst_eng_usb_choose(0);
        check_run("xHCI takeover with USB unticked", 0, 1);
        reset(nt);
        absent = 1;
        infText[INST_INF_UAS] = "uas";
        check_run("absent UAS work", INF_BIT(INST_INF_UAS), 1);
        reset(nt);
        restagePending[INST_INF_UAS] = 1;
        infText[INST_INF_UAS] = "uas";
        check_run("pending UAS restage", INF_BIT(INST_INF_UAS), 1);
        reset(nt);
        uasInclude = olderUas = groupStale[1] = 1;
        infText[INST_INF_UAS] = "uas";
        devs[INST_INF_UAS].Service = "rdcuas";
        check_run("bound older UAS file", INF_BIT(INST_INF_UAS), 1);
        expect(uasUpdated == 1, "bound older UAS file", "UAS update skipped");
    } else {
        reset(nt);
        staleBus = 1;
        check_run("stale 9x bus", INF_BIT(INST_INF_XHCI), 1);
        reset(nt);
        xhciRepair = 1;
        check_run("9x xHCI repair", INF_BIT(INST_INF_XHCI), 1);
        reset(nt);
        moveRequested = committedCopy = 1;
        check_run("9x move of committed copy", INF_BIT(INST_INF_XHCI), 1);
        reset(nt);
        moveRequested = 1;
        check_run("9x move without committed copy", 0, 1);
        reset(nt);
        committedCopy = 1;
        check_run("9x committed copy without move", 0, 1);
        reset(nt);
        directoryFails = 1;
        expect(run_install_9x() == 9 && errorShown == 1 && stepFailed == 1 &&
               count == 0 && devicePathWrites == 0,
               "9x unwritable helper directory", "missing failure or diagnosis");
    }
}

static void check_first_settle(int nt)
{
    static const int strict[] = { 0, -1, -3 };
    int (*run)(void) = nt ? run_install_nt : run_install_9x;
    unsigned i;

    for (i = 0; i < sizeof(strict) / sizeof(strict[0]); i++) {
        reset(nt);
        firstSettle = strict[i];
        allowUnsteady = 1;
        (void)run();
        expect(consentAsked == 0 && count == 0 && devicePathWrites == 0,
               "strict first settle", "strict outcome reached staging");
    }
    reset(nt);
    firstSettle = -2;
    (void)run();
    expect(consentAsked == 1 && flagSteps && count == 0,
           "unsteady first settle refused", "refusal reached staging");

    reset(nt);
    firstSettle = -2;
    allowUnsteady = 1;
    check_run("unsteady first settle accepted", 0, 1);
    expect(consentAsked == 1 && (nt ? planChecks : scanCount) > 0,
           "unsteady first settle accepted", "plan was not read again");

    reset(nt);
    firstSettle = -2;
    allowUnsteady = planChanged = 1;
    (void)run();
    expect(consentAsked == 1 && (nt ? planChecks : scanCount) > 0 &&
           count == 0 && devicePathWrites == 0,
           "plan changed after consent", "changed plan reached staging");

    if (nt) {
        reset(nt);
        api.WaitInstall = NULL;
        allowUnsteady = 1;
        (void)run();
        expect(consentAsked == 0 && count == 0,
               "pending check missing", "missing check reached staging");
    }
}

static void check_old(int nt, int mixed, int serialStage)
{
    NTW_PLAN plan;
    int enabled = 1;
    int k, next = 0;
    const char *name = nt ? "NT with rdc-winwdm" : "Windows 95";

    reset(nt);
    memset(&plan, 0, sizeof(plan));
    plan.Dir = "INSTDIR";
    if (nt) {
        for (k = !mixed; k < NTW_DEFS; k++) plan.D[k] = &enabled;
        select_ntw(&plan);
        install_ntw(&plan);
        for (k = !mixed; k < NTW_DEFS; k++) {
            expect(next < count && inst_eq(staged[next], ntwDefs[k].Inf),
                   name, ntwDefs[k].Inf);
            next++;
            if (ntwDefs[k].Inf2 != NULL) {
                expect(next < count && inst_eq(staged[next], ntwDefs[k].Inf2),
                       name, ntwDefs[k].Inf2);
                next++;
            }
        }
        expect(count == next, name, "unexpected INF count");
    } else {
        first[STK_T_EHCI] = 1;
        first[STK_T_XHCI] = mixed;
        cmInclude = 1;
        rec.InfCount = 0;
        install_w95(serialStage);
        expect(count == 3 + mixed + serialStage &&
               (!mixed || inst_eq(staged[0], "rdcuxhcw.inf")) &&
               inst_eq(staged[mixed], "rdcuehcw.inf") &&
               inst_eq(staged[mixed + 1], "rdcucmw.inf") &&
               inst_eq(staged[mixed + 2], "rdcuhdu.inf") &&
               (!serialStage || inst_eq(staged[mixed + 3], "rdcuserw.inf")),
               name, "controller or class INF selection incorrect");
        if (!mixed) {           /* an xHCI controller updated under its unticked box */
            ctls[0].Ctrl.Type = STK_T_XHCI;
            ctls[0].Install = nCtl = 1;
            expect(!w95_skip_xhci_inf(), name, "the updated controller's INF was left out");
            nCtl = 0;
        }
    }
}

static void check_uas_pending(void)
{
    int blocked;
    const char *scenario = "9x UAS deletion before package copy";

    reset(0);
    uasInclude = pendingUas = 1;
    device_work(INST_INF_UAS);
    expect(run_install_9x() == INST_EXIT_REFUSED && residentReads == 1 &&
           flagRestart && infFailedRun[INST_INF_UAS] && !devicePathWrites &&
           !helperRan && !toolsInstalled && !arpWritten,
           scenario, "preflight must refuse before publishing or installing");

    for (blocked = 0; blocked < 2; blocked++) {
        reset(0);
        uasInclude = pendingUas = 1;
        device_work(INST_INF_UAS);
        groupVerdict[1] = blocked ? INST_GROUP_OK : 1;
        infTrap[INST_INF_UAS] = blocked;
        expect(run_install_9x() == 0 && !residentReads && !flagFailed &&
               devicePathWrites == 1,
               "9x blocked UAS group", "preflight must let other work proceed");
    }

    reset(0);
    uasInclude = queueDuringCopy = 1;
    device_work(INST_INF_UAS);
    expect(run_install_9x() == inst_exit_code(0, 1, 1, 1) && staleRepairSkipped == 1 &&
           residentReads == 1 && devicePathWrites == 1 && !helperRan &&
           !toolsInstalled && !arpWritten,
           "9x UAS deletion after preflight", "failure must stop before the helper");
}

static void check_stale_repair(void)
{
    reset(0);
    uasLateReady = 1;
    expect(run_install_9x() == 0 && staleReads == 1 && uasReadyAtRepair,
           "9x stale USB repair", "commit the indexed UAS INF before the repair");

    reset(0);
    upgBegun = uasLateReady = 1;
    expect(run_install_9x() == 0 && staleReads == 1 && uasFinish == 0,
           "9x upgrade stale USB repair", "offer repair and leave the INF journal open");

    reset(0);
    failAfterIndex = uasLateReady = 1;
    expect(run_install_9x() == inst_exit_code(0, 1, 0, 0) && staleReads == 1 &&
           uasFinish == -1 && !uasReadyAtRepair && !staleRepairSkipped,
           "9x failed install stale USB repair", "roll back the INF and offer general repair");

    reset(0);
    upgBegun = failAfterIndex = 1;
    expect(run_install_9x() == inst_exit_code(0, 1, 0, 0) && staleReads == 1 &&
           uasFinish == 0 && !staleRepairSkipped,
           "9x failed upgrade stale USB repair", "offer general repair before upgrade rollback");

    reset(0);
    cancelAfterIndex = 1;
    expect(run_install_9x() == inst_exit_code(0, 0, 0, 1) &&
           staleRepairSkipped == 1 && !staleReads && !uasFinish,
           "9x cancelled install stale USB repair", "report the skipped repair");
}

static void check_upgrade_headings(void)
{
    const char *ordinary =
        "All devices are up to date and no setting changes. Check "
        "the copied drivers\nand DevicePath now";

    reset(0);
    /* The route fixture normally offers and selects EHCI work. */
    stkEhci.Offered = 0;
    expect(inst_eq(inst_eng_confirm_text(), ordinary) &&
           inst_eq(inst_eng_summary_head(0, 0), ordinary),
           "ordinary 9x plan", "zero installs keeps the ordinary headings");
    upgOn = 1;
    expect(inst_eq(inst_eng_confirm_text(), "upgrade\nNext shows your choices, then the summary. "
                   "Install then upgrades xHCI98 and asks you to restart Windows.") &&
           inst_eq(inst_eng_summary_head(0, 0),
                   "Install upgrades xHCI98 and asks you to restart Windows"),
           "9x upgrade with zero ordinary installs",
           "the upgrade is work in both the confirmation and Summary");
    stkEhci.Offered = 1;
    ehciWindow = 1;
    expect(strstr(inst_eng_confirm_text(), "Copy the drivers and update DevicePath now") != NULL &&
           strstr(inst_eng_summary_head(0, 0), "Copy the drivers and update DevicePath now") != NULL,
           "9x upgrade with EHCI work", "both headings describe ordinary driver work");
}

static void check_finisher_wait(void)
{
    int mode;

    for (mode = 0; mode < 3; mode++) {
        reset(1);
        unjUnattended = mode != 0;
        inst_unj_set_service_context(mode == 2);
        settleLimit = 0;
        expect(nothing_pending() > 0 &&
               settleLimit == (mode == 2 ? INST_INSTALL_WAIT_MS : INST_FIRST_WAIT_MS),
               "first install wait", mode == 2 ? "finisher service needs ten minutes" :
               mode == 1 ? "hand-started finisher needs one minute" : "Setup needs one minute");
    }
    unjUnattended = 0;
    inst_unj_set_service_context(0);
}

int main(void)
{
    int nt;

    check_finisher_wait();
    check_vxd();
    for (nt = 0; nt <= 1; nt++) {
        check_modern(nt);
        check_old(nt, 0, 0);
        check_old(nt, 1, 0);
        if (!nt) check_old(nt, 1, 1);
        check_first_settle(nt);
        reset(nt);
        manualCopyFails = 1;
        expect((nt ? run_install_nt() : run_install_9x()) != 0 &&
               manualCopies == 1 && !retireManual,
               "Have Disk copy failure", "retain earlier media for a retry");
    }
    reset(1);
    upgOn = upgUas = uasInclude = 1;
    infText[INST_INF_UAS] = "rdcuas.inf";
    expect((stage_plan() & INF_BIT(INST_INF_UAS)) != 0,
           "NT xHCI98 upgrade with registry-only UAS",
           "stage rdcuas even with no ordinary device update");
    reset(0);
    upgOn = upgUas = uasInclude = failStage1 = queueDuringCopy = 1;
    infText[INST_INF_UAS] = "rdcuas.inf";
    infText[INST_INF_CM] = "rdcucm.inf";
    expect(run_install_9x() != 0 && flagFailed && !helperRan &&
           !infFailedRun[INST_INF_UAS],
           "9x upgrade helper failure", "stop before ordinary placement and helper jobs");
    expect(stagedForUpgrade ==
           (INF_BIT(INST_INF_XHCI) | INF_BIT(INST_INF_UAS) | INF_BIT(INST_INF_CM)),
           "9x stage 1", "publish the package sources before upgrade device jobs");
    for (nt = 0; nt < 3; nt++) {
        static const char *const what[] = { "a run that ends well",
            "a run whose first stage fails", "a run cancelled at a driver" };

        reset(0);
        vmdLine = 1;
        vmdFirst = 0;
        upgOn = failStage1 = nt == 1;
        cancelAfterIndex = nt == 2;
        expect((run_install_9x() == inst_exit_code(0, 0, 1, 0)) == (nt == 0), what[nt],
               "the run's own result");
        expect(vmdFirst && flagRestart, what[nt],
               "the mouse line goes before the drivers, and its restart stays");
    }
    reset(0);
    setting = 1;
    vmdLine = 1;
    expect(run_install_9x() == inst_exit_code(0, 0, 1, 0), "the mouse line alone",
           "ask for the restart");
    reset(0);
    vmdLine = -1;
    expect(run_install_9x() != 0 && flagRestart && vmdLine == -1 && !applied &&
           !helperRan && !arpWritten, "SYSTEM.INI waits for the next start",
           "nothing more is changed");
    reset(0);
    vmdLine = 0;
    vmdWaits = 1;
    expect(run_install_9x() != 0 && flagRestart && !devicePathWrites &&
           scanCount == 0, "SYSTEM.INI still waits for the next start",
           "nothing at all is changed");
    vmdWaits = 0;
    check_upgrade_headings();
    check_uas_pending();
    check_stale_repair();
    reset(0);
    controllerRecoveryBlocked = leftChosen = 1;
    expect(run_install_9x() == INST_EXIT_FAILED && !removed &&
           !devicePathWrites && !helperRan,
           "9x staged INF recovery", "recovery must finish before the driver run writes");
    printf("test_ehcistage: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
