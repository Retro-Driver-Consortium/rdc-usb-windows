/* rdcu_inst_left.c - what an uninstalled xHCI98 leaves behind, and its
 * removal (design record 0002, sections 4.4 and 6.4; task 11.18). The
 * header says what it is for and what it never touches.
 *
 * The known list is read from xHCI98 3.6.0.0's own install and uninstall
 * (xHCI98): the
 * services and images of xhciinst/inst_eng.c instServices, cddbOwn,
 * instFiles and instFiles2; the PCI-port filter's and the mark service's
 * images; the install folder's tools; the INFs it names; the record keys
 * of inst_core.h; and the uninstall's own order (design record 23 section
 * 9.2 steps 0 to 6a, 9.4, 9.6). The settings are the old names of the
 * rows of kind setting and setting-test-build of rdc-usb-core's rename
 * map that begin Xhci: the footprint notes say every Xhci* value of
 * xHCI98's driver and XhciCm* value of its connection manager may stand
 * in Services\USB; that each name of the list was written there is
 * inferred, not read, and a name never written there costs nothing. It
 * is a list of its own, kept in step by hand with
 * rdcu_inst_x98.c's table, which is private to that file and owned by the
 * upgrade's groundwork: nothing is read from it but its pure predicate
 * inst_x98_run_is_ours. Whether an INF is xHCI98's is read here, by the
 * INF's own directives (inf_is_ours).
 *
 * Nothing here is removed on an unknown: a read that is not present or
 * absent leaves the item alone and counts as unread. Every change is made
 * again only after the item is read once more, checked against the
 * never-touched list, and read back. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_left.h"

#define L_TEXT      2048
#define L_LIST_MAX  262144UL
#define L_KEYS_MAX  20000UL

#define L_SVC_ROOT  "SYSTEM\\CurrentControlSet\\Services\\"
#define L_USB_KEY   "System\\CurrentControlSet\\Services\\USB"
#define L_VXD_KEY   "System\\CurrentControlSet\\Services\\VxD\\XHCIPFW"
#define L_CDDB_KEY  "SYSTEM\\CurrentControlSet\\Control\\CriticalDeviceDatabase"
#define L_REC_KEY   "Software\\xhci98"
#define L_ARP_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\xhci98"
#define L_RUN_KEY   "Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define L_RUN_NAME  "xHCI98 USB Tree"
/* The copies a turned-off start at login leaves (rdcu_inst_upg.h,
 * UPG_TREE_OFF_NT, UPG_TREE_APPROVED and UPG_TREE_OFF_9X). */
#define L_OFF_NT \
    "SOFTWARE\\Microsoft\\Shared Tools\\MSConfig\\startupreg\\xHCI98 USB Tree"
#define L_OFF_CMD   "command"
#define L_APPROVED \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved" \
    "\\Run"
#define L_OFF_9X    "Software\\Microsoft\\Windows\\CurrentVersion\\Run-"
#define L_DEV_KEY   "Software\\Microsoft\\Windows\\CurrentVersion"
#define L_DEV_NAME  "DevicePath"
#define L_FOLDER    "XHCI98"
#define L_LIST_FILE "XHCIINST.LST"
#define L_DI_RESULT "XHCIDI.RES"

/* The services (instServices, cddbOwn, the filter's and the mark
 * service's). Cddb is 1 where xHCI98's own cddbOwn names it. */
typedef struct L_SVC {
    const char *Name;
    int Cddb;
} L_SVC;

static const L_SVC lSvc[] = {
    { "xhci98", 1 }, { "xhciuas", 1 }, { "xhcicm", 1 }, { "xhcihlpr", 1 },
    { "xhcimsi", 1 }, { "xhcinet", 1 }, { "xhcipfw", 0 }, { "xhcipff", 0 },
    { "xhcimark", 0 }
};
#define L_SVC_COUNT (sizeof(lSvc) / sizeof(lSvc[0]))

/* The image each service of the NT family loads, by the names of the file
 * tables below: an image is removed only once its service's key reads gone
 * or marked for deletion, so that no registration is left naming a file
 * that is gone (design record 0002, section 6.4, the row of the driver
 * files: "Deleted once the service is deleted or marked"). xhcinet6.sys is
 * xhcinet's second image (xHCI98's instFiles2), xhcipf2.sys a form of
 * xhcipfw's (its pfwsys_image); xhcipff2.sys is taken as xhcipff's by the
 * same pattern, inferred, not read. The .TMP and .DEL forms are an
 * image's replacement, kept with it. */
typedef struct L_IMG {
    const char *File;
    const char *Svc;
} L_IMG;

static const L_IMG lImg[] = {
    { "xhci98.sys", "xhci98" }, { "xhci98.tmp", "xhci98" },
    { "xhciuas.sys", "xhciuas" }, { "xhcicm.sys", "xhcicm" },
    { "xhcihlpr.sys", "xhcihlpr" }, { "xhcihlpr.tmp", "xhcihlpr" },
    { "xhcimsi.sys", "xhcimsi" }, { "xhcinet.sys", "xhcinet" },
    { "xhcinet6.sys", "xhcinet" }, { "xhcipfw.sys", "xhcipfw" },
    { "xhcipf2.sys", "xhcipfw" }, { "xhcipff.sys", "xhcipff" },
    { "xhcipff2.sys", "xhcipff" }, { "XHCIMARK.EXE", "xhcimark" },
    { "XHCIMARK.TMP", "xhcimark" }, { "XHCIMARK.DEL", "xhcimark" },
    { "XHCIMK64.EXE", "xhcimark" }, { "XHCIMK64.TMP", "xhcimark" },
    { "XHCIMK64.DEL", "xhcimark" }
};
#define L_IMG_COUNT (sizeof(lImg) / sizeof(lImg[0]))

/* The subkeys of a service's key that are xHCI98's or Windows' own for
 * it: nothing else (the mark service's Stor98 is Stor98's). */
static const char *const lSvcSub[] = {
    "Parameters", "Marks", "Enum", "Security"
};
#define L_SVCSUB_COUNT (sizeof(lSvcSub) / sizeof(lSvcSub[0]))

/* System32\Drivers (instFiles, instFiles2, the filter's two images). */
static const char *const lDrv[] = {
    "xhci98.sys", "xhci98.tmp", "xhciuas.sys", "xhcicm.sys", "xhcihlpr.sys",
    "xhcihlpr.tmp", "xhcimsi.sys", "xhcinet.sys", "xhcinet6.sys",
    "xhcipfw.sys", "xhcipf2.sys", "xhcipff.sys", "xhcipff2.sys"
};
#define L_DRV_COUNT (sizeof(lDrv) / sizeof(lDrv[0]))

/* %windir%\SYSTEM on 98 SE and ME. */
static const char *const lSys9x[] = {
    "XHCIPFW.VXD", "XHCIPFW.TMP", "xhcinet.sys"
};
#define L_SYS9X_COUNT (sizeof(lSys9x) / sizeof(lSys9x[0]))

/* %windir%\system32 on NT: the mark service's program, in its
 * replacement forms. */
static const char *const lMark[] = {
    "XHCIMARK.EXE", "XHCIMARK.TMP", "XHCIMARK.DEL", "XHCIMK64.EXE",
    "XHCIMK64.TMP", "XHCIMK64.DEL"
};
#define L_MARK_COUNT (sizeof(lMark) / sizeof(lMark[0]))

#define L_MARK_LOGDIR "\\system32\\LogFiles\\xhci98"
#define L_MARK_LOG    "XHCIMARK.LOG"

/* The install folder's tools, in their replacement forms, and its list. */
static const char *const lTool[] = {
    "XHCITR.EXE", "XHCITR.TMP", "XHCITR.BAK", "XHCITR.DEL", "XHCITR64.EXE",
    "XHCITR64.TMP", "XHCITR64.BAK", "XHCITR64.DEL", "XHCIINST.EXE",
    "XHCIIN64.EXE", "XHCIWIZ.EXE", "XHCIWZ64.EXE", "XHCIDI.EXE",
    "XHCIPF64.EXE", "XHCIMARK.EXE", "XHCIMK64.EXE", "XHCIINST.LST",
    "XHCIINST.OLD", "XHCIPERF.EXE", "XHCIPERF.TXT", INST_DI_JOB_NAME,
    L_DI_RESULT
};
#define L_TOOL_COUNT (sizeof(lTool) / sizeof(lTool[0]))

/* The INFs as xHCI98 names them; read by contents wherever they are. */
static const char *const lInf[] = {
    "xhci98.inf", "xhci98-amd64.inf", "xhciuas.inf", "xhciuas-amd64.inf",
    "xhcicm.inf", "xhcicm-amd64.inf", "xhcicmf.inf", "xhcicmf-amd64.inf",
    "xhcinet.inf", "xhcinet-amd64.inf"
};
#define L_INF_COUNT (sizeof(lInf) / sizeof(lInf[0]))

/* The record's values and subkeys that are xHCI98's to remove (Other,
 * Storage, Stor98 and Stor98Vxd stay: questions 38, 39 and 42). */
static const char *const lRecVal[] = {
    "InstallDir", "MoveFrom", "TrayFasterNotice"
};
#define L_RECVAL_COUNT (sizeof(lRecVal) / sizeof(lRecVal[0]))
static const char *const lRecKey[] = {
    "XhciPfw", "XhciPfwFilter", "Placed9x", "Takeover"
};
#define L_RECKEY_COUNT (sizeof(lRecKey) / sizeof(lRecKey[0]))

/* The settings of xHCI98's drivers in Services\USB. */
static const char *const lSet[] = {
    "XhciLogVerbosity", "XhciLogDebugView", "XhciForceBulkOnly",
    "XhciFastPollFsLs", "XhciFirstEnumWaitMs", "XhciFirstEnumPortMs",
    "XhciIntelPortSwitchSetup", "XhciIntelPortSwitchReady",
    "XhciIntelPortSwitch", "XhciIntelIrqRoute", "XhciIntelNoRouteIrq",
    "XhciTolerance", "XhciIntervalCap", "XhciAvgTrbEsit",
    "XhciMaxTransferKB", "XhciInterruptMode", "XhciMsiStrategy",
    "XhciMsiIsaIrq", "XhciMsiShare", "XhciMsiPools", "XhciMsiInputFirst",
    "XhciMsiInputLast", "XhciMsiInputBudget", "XhciPollIdleMs",
    "XhciPollActiveMs", "XhciPollFineTimer", "XhciWideMap",
    "XhciSelectiveSuspend", "XhciSilentInstall", "XhciUsb2HubSpeedFallback",
    "XhciAccept096", "XhciCommandCheck", "XhciCancelStatus",
    "XhciDeviceIsolation", "XhciUnplugComplete", "XhciFailedRetrySec",
    "XhciStreamDequeueRepair", "XhciAcpiTables", "XhciUsb2Bos",
    "XhciResumeKeep", "XhciLinkKeep", "XhciSsFlapFallback",
    "XhciEventRingTrbs", "XhciBulkOnlyOwnId", "XhciStagePoolKiB",
    "XhciDmaStaging", "XhciMsiAvoid", "XhciStreamsOff", "XhciResumeReinit",
    "XhciIntelShutdownToEhci", "XhciShutdownReset", "XhciSuspendHaltDelay",
    "XhciSuspendHaltTimeout", "XhciAsmediaFlowControl", "XhciTiIntervalCap",
    "XhciStuckLinkReset", "XhciStreamRingPad", "XhciControlLinkNoOp",
    "XhciIsochSpuriousSuccess", "XhciAmdSuspendBitClear",
    "XhciStreamDequeueAvoid", "XhciImodInterval250ns", "XhciResumeKeepBot",
    "XhciIntelPortSwitchResult", "XhciMode4Refusal", "XhciQemuBigRefuse",
    "XhciQemuBotDelayMs", "XhciQemuDeadLine", "XhciQemuEventRing",
    "XhciQemuHciVersion", "XhciQemuInject", "XhciQemuIsoRing",
    "XhciQemuLineConnectFail", "XhciQemuMapGrant", "XhciQemuMsg4Fail",
    "XhciQemuMsgConnectFail", "XhciQemuNoInterrupt", "XhciQemuNoRouteGsi",
    "XhciQemuNoRouteListed", "XhciQemuPinUnreadable", "XhciQemuPsiE460",
    "XhciQemuPswModel", "XhciQemuRetryScale", "XhciQemuStageFault",
    "XhciQemuStageMapProbe", "XhciQemuStagePool", "XhciQemuStartFailLate",
    "XhciQemuStartHold", "XhciQemuStripFail", "XhciQemuSuspHoldDx",
    "XhciQemuThreadExitOld", "XhciQemuThreadExitSleep",
    "XhciQemuThreadRefCb", "XhciQemuThreadRefCtl",
    "XhciQemuThreadRefReader", "XhciQemuTmrDelayMs", "XhciMsi86NoStrip",
    "XhciMsi86InjNoLine", "XhciCmMode", "XhciCmQueryName",
    "XhciCmEjectConfirm", "XhciCmApprove", "XhciCmApproveTimeoutMs",
    "XhciCmAsm4242Handover", "XhciCmAsm4242Reads",
    "XhciCmAsm4242Structural", "XhciCmAsmediaPcie7Credits",
    "XhciCmBridgeNumbering", "XhciCmBridgeReq", "XhciCmCmdTimeoutMs",
    "XhciCmGen4LinkRecovery", "XhciCmInferAtStart", "XhciCmLaneBonding",
    "XhciCmLogDebugView", "XhciCmLogVerbosity", "XhciCmNet", "XhciCmNetE2E",
    "XhciCmNetInterrupt", "XhciCmNetPollMs", "XhciCmNetRxFrames",
    "XhciCmNetTxFrames", "XhciCmPollIdleMs", "XhciCmPreOsCleanup",
    "XhciCmReenum", "XhciCmRingInterrupt", "XhciCmSafeEject",
    "XhciCmSleepEntry", "XhciCmUsb3Tunnel", "XhciCmUsb4V2",
    "XhciCmWakeOrder", "XhciCmWakePowerUp", "XhciUasNoAtaPassThrough",
    "XhciUasFastReset",
};
#define L_SET_COUNT (sizeof(lSet) / sizeof(lSet[0]))

/* The tool's own providers: an INF is xHCI98's only when it names one of
 * its services or ids and is by xHCI98's provider. */
#define L_PROVIDER "Yeo Kheng Meng"

/* ---- small text helpers ------------------------------------------------ */

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int eq_i(const char *a, const char *b)
{
    while (*a != '\0' && lower((unsigned char)*a) == lower((unsigned char)*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int starts_i(const char *s, const char *prefix)
{
    while (*prefix != '\0') {
        if (lower((unsigned char)*s) != lower((unsigned char)*prefix)) {
            return 0;
        }
        s++;
        prefix++;
    }
    return 1;
}

static int has_i(const char *s, const char *what)
{
    for (; *s != '\0'; s++) {
        if (starts_i(s, what)) {
            return 1;
        }
    }
    return 0;
}

static int in_table(const char *const *t, size_t n, const char *name)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (eq_i(t[i], name)) {
            return 1;
        }
    }
    return 0;
}

/* 1 when the parts fit, with a '\0'. */
static int cat(char *buf, size_t cap, const char *a, const char *b,
               const char *c)
{
    size_t na = strlen(a);
    size_t nb = b != NULL ? strlen(b) : 0;
    size_t nc = c != NULL ? strlen(c) : 0;

    if (na + nb + nc + 1 > cap) {
        if (cap > 0) {
            buf[0] = '\0';
        }
        return 0;
    }
    memmove(buf, a, na);
    if (nb != 0) {
        memcpy(buf + na, b, nb);
    }
    if (nc != 0) {
        memcpy(buf + na + nb, c, nc);
    }
    buf[na + nb + nc] = '\0';
    return 1;
}

static const char *base_of(const char *path)
{
    const char *b = path;
    const char *p;

    for (p = path; *p != '\0'; p++) {
        if (*p == '\\' || *p == '/') {
            b = p + 1;
        }
    }
    return b;
}

static void trim_slash(char *s)
{
    size_t n = strlen(s);

    while (n > 0 && (s[n - 1] == '\\' || s[n - 1] == ' ')) {
        s[--n] = '\0';
    }
}

static void log_line(const LEFT_IO *io, const char *a, const char *b,
                     const char *c)
{
    char line[L_TEXT];

    if (io->Log != NULL && cat(line, sizeof(line), a, b, c)) {
        io->Log(io->Ctx, line);
    }
}

/* ---- the never-touched list ------------------------------------------- */

/* A key the run never deletes or rewrites whatever the plan says: the
 * system's shared Services\USB (its values only by name, below), the
 * silent install's list, Stor98's and NUSB's records, the other drivers'
 * sets. */
int inst_left_never_key(const char *path)
{
    char p[LEFT_PATH + 1];

    if (path == NULL || !cat(p, sizeof(p), path, NULL, NULL)) {
        return 1;
    }
    trim_slash(p);
    if (has_i(p, "silentclasses") || has_i(p, "stor98") ||
        has_i(p, "\\storage") || has_i(p, "\\other") ||
        has_i(p, "uninstall\\usb20u") || has_i(p, "s98vsd")) {
        return 1;
    }
    return eq_i(p, L_USB_KEY) || eq_i(p, "Software") ||
           eq_i(p, "SYSTEM\\CurrentControlSet\\Services");
}

/* 1 when a name begins as this project's files do (the prefix is spelled
 * by letters so that no setting-name fragment stands in the source). */
static int is_ours(const char *b)
{
    return lower((unsigned char)b[0]) == 'r' &&
           lower((unsigned char)b[1]) == 'd' &&
           lower((unsigned char)b[2]) == 'c' &&
           lower((unsigned char)b[3]) == 'u';
}

/* A file name the run never deletes: Windows' own, NUSB's, Stor98's, the
 * installer's log, and anything of this project's. Every name of the
 * system's USB stack begins usb. */
int inst_left_never_file(const char *name)
{
    const char *b;

    if (name == NULL) {
        return 1;
    }
    b = base_of(name);
    if (b[0] == '\0' || starts_i(b, "usb") || starts_i(b, "stor98") ||
        starts_i(b, "s98vsd") || is_ours(b) ||
        starts_i(b, "xhciinst.log") || strstr(b, "..") != NULL) {
        return 1;
    }
    return 0;
}

int inst_left_is_setting(const char *name)
{
    return name != NULL && in_table(lSet, L_SET_COUNT, name);
}

int inst_left_is_service(const char *name)
{
    size_t i;

    for (i = 0; i < L_SVC_COUNT; i++) {
        if (name != NULL && eq_i(lSvc[i].Name, name)) {
            return 1;
        }
    }
    return 0;
}

/* A system file the known lists hold, by its name. */
static int known_file(const char *name)
{
    const char *b = base_of(name);

    return in_table(lDrv, L_DRV_COUNT, b) ||
           in_table(lSys9x, L_SYS9X_COUNT, b) ||
           in_table(lMark, L_MARK_COUNT, b) ||
           in_table(lInf, L_INF_COUNT, b) || eq_i(b, L_MARK_LOG);
}

/* A name the package's own list may name for removal: a bare file name,
 * not one the never list holds. */
static int plain_name(const char *n)
{
    size_t len = strlen(n);
    const char *p;

    for (p = n; *p != '\0'; p++) {
        if ((unsigned char)*p < 0x20) {
            return 0;   /* no file name holds a control byte */
        }
    }
    return len > 0 && strpbrk(n, "\\/:*?\"<>|") == NULL &&
           strstr(n, "..") == NULL && n[len - 1] != '.' && n[len - 1] != ' ';
}

static int list_name_ok(const char *name)
{
    if (!plain_name(name) || strlen(name) >= LEFT_NAME) {
        return 0;
    }
    return !inst_left_never_file(name);
}

/* ---- the plan ----------------------------------------------------------- */

static void add(const LEFT_IO *io, LEFT_PLAN *p, int kind, const char *path,
                const char *name, const char *what)
{
    LEFT_ITEM *it;
    unsigned long i;

    for (i = 0; i < p->Count; i++) {
        if (p->Item[i].Kind == kind && eq_i(p->Item[i].Path, path) &&
            eq_i(p->Item[i].Name, name != NULL ? name : "")) {
            return;
        }
    }
    if (p->Count >= LEFT_MAX) {
        p->Full = 1;
        return;
    }
    it = &p->Item[p->Count];
    it->Kind = kind;
    it->Done = 0;
    if (!cat(it->Path, sizeof(it->Path), path, NULL, NULL) ||
        !cat(it->Name, sizeof(it->Name), name != NULL ? name : "", NULL,
             NULL)) {
        it->Path[0] = '\0';
        it->Name[0] = '\0';
        p->Unread++;
        log_line(io, "xhci98: leftover not listed (name too long): ", path,
                 NULL);
        return;
    }
    p->Count++;
    log_line(io, "xhci98: leftover ", what, path);
}

static void unread(const LEFT_IO *io, LEFT_PLAN *p, const char *what)
{
    p->Unread++;
    log_line(io, "xhci98: not read, left alone: ", what, NULL);
}

/* A list text's entries ('\n' ended): 1 when one is name (any case). */
static int list_has(const char *text, const char *name)
{
    const char *p = text;
    size_t n = strlen(name);

    while (*p != '\0') {
        const char *e = strchr(p, '\n');
        size_t len = e != NULL ? (size_t)(e - p) : strlen(p);

        if (len > 0 && p[len - 1] == '\r') {
            len--;
        }
        if (len == n && starts_i(p, name)) {
            return 1;
        }
        if (e == NULL) {
            break;
        }
        p = e + 1;
    }
    return 0;
}

/* The program a Run value's text starts: its file's name. */
static int run_base(const char *text, char *out, size_t cap)
{
    const char *s = text;
    const char *e;
    const char *b;
    size_t n;

    while (*s == ' ' || *s == '\t') {
        s++;
    }
    if (*s == '"') {
        s++;
        e = strchr(s, '"');
        if (e == NULL) {
            return 0;
        }
    } else {
        e = s;
        while (*e != '\0') {
            if (*e == ' ' && e - s >= 4 && starts_i(e - 4, ".exe")) {
                break;
            }
            e++;
        }
    }
    b = s;
    {
        const char *q;

        for (q = s; q < e; q++) {
            if (*q == '\\' || *q == '/') {
                b = q + 1;
            }
        }
    }
    n = (size_t)(e - b);
    if (n == 0 || n + 1 > cap) {
        return 0;
    }
    memcpy(out, b, n);
    out[n] = '\0';
    return 1;
}

static int xhci_tree_value(const char *text)
{
    char b[LEFT_NAME];

    if (!run_base(text, b, sizeof(b))) {
        return 0;
    }
    return eq_i(b, "XHCITR.EXE") || eq_i(b, "XHCITR64.EXE");
}

static char lText[L_TEXT];
static char lInfText[L_LIST_MAX + 1];

/* A command line under xHCI98's Run value name: 1 xHCI98's Tree, 0 not
 * (this project's Tree, or another program: said). */
static int run_theirs(const LEFT_IO *io, const char *text, const char *where)
{
    if (inst_x98_run_is_ours(text)) {
        log_line(io, "xhci98: not a leftover: this project's Tree under "
                 "xHCI98's name: ", where, NULL);
        return 0;
    }
    if (!xhci_tree_value(text)) {
        log_line(io, "xhci98: not xHCI98's Tree under its name, left: ",
                 where, NULL);
        return 0;
    }
    return 1;
}

static void plan_run(const LEFT_IO *io, LEFT_PLAN *p)
{
    int r = io->Value(io->Ctx, L_RUN_KEY, L_RUN_NAME, lText, sizeof(lText));
    int runGone = r == X98_ABSENT;

    if (r == X98_UNREADABLE) {
        unread(io, p, L_RUN_KEY);
    } else if (r == X98_PRESENT && run_theirs(io, lText, L_RUN_NAME)) {
        add(io, p, LEFT_RUN, L_RUN_KEY, L_RUN_NAME,
            "xHCI98's Tree at login ");
        runGone = 1;
    }
    /* Its turned-off copies (design record 0002, section 6.4): xHCI98's by
     * the program they name, as the Run value is, whether that program is
     * there or not, as none of them starts it. */
    if (!io->Nt) {
        r = io->Value(io->Ctx, L_OFF_9X, L_RUN_NAME, lText, sizeof(lText));
        if (r == X98_UNREADABLE) {
            unread(io, p, L_OFF_9X);
        } else if (r == X98_PRESENT && run_theirs(io, lText, L_OFF_9X)) {
            add(io, p, LEFT_RUN, L_OFF_9X, L_RUN_NAME,
                "xHCI98's Tree at login, turned off ");
        }
        return;
    }
    r = io->Value(io->Ctx, L_OFF_NT, L_OFF_CMD, lText, sizeof(lText));
    if (r == X98_UNREADABLE) {
        unread(io, p, L_OFF_NT);
    } else if (r == X98_PRESENT && run_theirs(io, lText, L_OFF_NT)) {
        add(io, p, LEFT_RUNOFF, L_OFF_NT, "",
            "xHCI98's Tree at login, turned off ");
    } else if (r == X98_ABSENT && io->Key(io->Ctx, L_OFF_NT) != X98_ABSENT) {
        log_line(io, "xhci98: not xHCI98's Tree under its name (no command), "
                 "left: ", L_OFF_NT, NULL);
    }
    /* The approval goes with a Run value of xHCI98's, or alone; one beside
     * a Run value that stays is left with it. */
    r = io->Value(io->Ctx, L_APPROVED, L_RUN_NAME, lText, sizeof(lText));
    if (r == X98_UNREADABLE) {
        unread(io, p, L_APPROVED);
    } else if (r == X98_PRESENT && runGone) {
        add(io, p, LEFT_RUN, L_APPROVED, L_RUN_NAME,
            "xHCI98's Tree at login, its start-up approval ");
    }
}

static void plan_cddb(const LEFT_IO *io, LEFT_PLAN *p)
{
    /* xHCI98's cddb_service_scrub also enumerates into a full key name. */
    char name[LEFT_SUBKEY_CHARS];
    char path[LEFT_PATH];
    unsigned long i;
    size_t k;
    int r;

    if (!io->Nt) {
        return;
    }
    r = io->Key(io->Ctx, L_CDDB_KEY);
    if (r == X98_UNREADABLE) {
        unread(io, p, L_CDDB_KEY " (open key)");
        return;
    }
    if (r != X98_PRESENT) {
        return;
    }
    for (i = 0;; i++) {
        int own = 0;

        if (i >= L_KEYS_MAX) {
            unread(io, p, L_CDDB_KEY " (too many subkeys)");
            return;
        }
        r = io->Subkey(io->Ctx, L_CDDB_KEY, i, name, sizeof(name));
        if (r == X98_ABSENT) {
            return;
        }
        if (r != X98_PRESENT) {
            char where[sizeof(L_CDDB_KEY) + 48];

            sprintf(where, L_CDDB_KEY " (enumerate subkey index %lu)", i);
            unread(io, p, where);
            return;
        }
        if (!cat(path, sizeof(path), L_CDDB_KEY "\\", name, NULL)) {
            unread(io, p, name);
            continue;
        }
        r = io->Value(io->Ctx, path, "Service", lText, sizeof(lText));
        if (r == X98_UNREADABLE) {
            unread(io, p, path);
            continue;
        }
        if (r == X98_PRESENT) {
            for (k = 0; k < L_SVC_COUNT; k++) {
                if (lSvc[k].Cddb && eq_i(lText, lSvc[k].Name)) {
                    own = 1;
                }
            }
        }
        if (own) {
            add(io, p, LEFT_CDDB_KEY, path, "", "critical device entry ");
            continue;
        }
        {
            static const char *const filt[] = { "LowerFilters",
                                                "UpperFilters" };
            size_t f;

            for (f = 0; f < 2; f++) {
                r = io->Value(io->Ctx, path, filt[f], lText,
                              sizeof(lText));
                if (r == X98_UNREADABLE) {
                    unread(io, p, path);
                } else if (r == X98_PRESENT && list_has(lText, "xhcicm")) {
                    add(io, p, LEFT_CDDB_FILT, path, filt[f],
                        "critical device entry's filter list ");
                }
            }
        }
    }
}

typedef struct L_INFS {
    const LEFT_IO *Io;
    LEFT_PLAN *P;
    const char *Dir;
} L_INFS;

static char lInfClean[L_LIST_MAX + 1];

/* The text with every comment left out: from a ; outside a quoted string
 * to the end of its line. Every line stays where it was. */
static void strip_comments(const char *t, char *out, size_t cap)
{
    size_t n = 0;
    int skip = 0;
    int quote = 0;

    for (; *t != '\0' && n + 1 < cap; t++) {
        if (*t == '\n' || *t == '\r') {
            skip = 0;
            quote = 0;
            out[n++] = *t;
        } else if (skip) {
            continue;
        } else if (*t == '"') {
            quote = !quote;
            out[n++] = *t;
        } else if (*t == ';' && !quote) {
            skip = 1;
        } else {
            out[n++] = *t;
        }
    }
    out[n] = '\0';
}

/* An INF is read as Windows reads one: by sections and by the directives
 * in each. Only three kinds of line count, each in the section it belongs
 * to: the Provider of [Version], an AddService of a DDInstall.Services
 * section, and a model line of a section [Manufacturer] names. A string,
 * a description, a registry entry's data or a comment counts for
 * nothing, whatever it quotes. */
#define L_SEC_NONE      0   /* before any, or not known: nothing counts  */
#define L_SEC_OTHER     1
#define L_SEC_VERSION   2
#define L_SEC_STRINGS   3   /* [Strings] and [Strings.<language>]        */
#define L_SEC_MFG       4   /* [Manufacturer]                            */
#define L_SEC_SERVICES  5   /* a section whose name ends in .Services    */
#define L_SEC_MODELS    6   /* a section [Manufacturer] names            */

#define L_MODELS_MAX    32
#define L_FIELD         256

static char lModel[L_MODELS_MAX][LEFT_NAME];
static size_t lModelN;

typedef struct L_INFR {
    const char *T;              /* the next line                        */
    int Sec;                    /* L_SEC_* of the section it is in      */
    int Cont;                   /* 1 when the line before ended in \    */
    int Odd;                    /* 1 once a line was met that is not
                                   read whole: a continued line, a header
                                   not closed, empty or too long         */
} L_INFR;

/* The kind of the section a header line v..e ("[...]") opens. */
static int sec_kind(const char *v, const char *e)
{
    char name[LEFT_NAME];
    size_t n;
    size_t i;

    v++;
    e--;
    while (v < e && (*v == ' ' || *v == '\t')) {
        v++;
    }
    while (e > v && (e[-1] == ' ' || e[-1] == '\t')) {
        e--;
    }
    n = (size_t)(e - v);
    if (n == 0 || n >= sizeof(name)) {
        return L_SEC_NONE;
    }
    memcpy(name, v, n);
    name[n] = '\0';
    if (eq_i(name, "version")) {
        return L_SEC_VERSION;
    }
    if (eq_i(name, "strings") || starts_i(name, "strings.")) {
        return L_SEC_STRINGS;
    }
    if (eq_i(name, "manufacturer")) {
        return L_SEC_MFG;
    }
    for (i = 0; i < lModelN; i++) {
        if (eq_i(name, lModel[i])) {
            return L_SEC_MODELS;
        }
    }
    if (n > 9 && eq_i(name + n - 9, ".services")) {
        return L_SEC_SERVICES;
    }
    return L_SEC_OTHER;
}

/* The next directive of the text, trimmed, in v..e, and the section it is
 * in; 0 at the text's end. A header changes the section; a header that
 * is not closed, empty or too long, or a line that goes on from one ended
 * in \, leaves the section not known until the next header, and a line
 * that goes on into the next is not a directive. Each of them also marks
 * the text Odd: inf_is_ours then takes nothing of it as xHCI98's, since
 * a definition it could not read whole may say otherwise. */
static int inf_next(L_INFR *r, const char **v, const char **e)
{
    while (*r->T != '\0') {
        const char *a = r->T;
        const char *b;
        int cont = r->Cont;

        while (*r->T != '\0' && *r->T != '\n') {
            r->T++;
        }
        b = r->T;
        if (*r->T == '\n') {
            r->T++;
        }
        while (a < b && (*a == ' ' || *a == '\t' || *a == '\r')) {
            a++;
        }
        while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) {
            b--;
        }
        r->Cont = b > a && b[-1] == '\\';
        if (r->Cont) {
            r->Odd = 1;
        }
        if (cont) {
            r->Sec = L_SEC_NONE;
            continue;
        }
        if (a == b || r->Cont) {
            continue;
        }
        if (*a == '[') {
            r->Sec = (b - a >= 2 && b[-1] == ']') ? sec_kind(a, b)
                                                  : L_SEC_NONE;
            if (r->Sec == L_SEC_NONE) {
                r->Odd = 1;
            }
            continue;
        }
        *v = a;
        *e = b;
        return 1;
    }
    return 0;
}

static void inf_start(L_INFR *r, const char *t)
{
    r->T = t;
    r->Sec = L_SEC_NONE;
    r->Cont = 0;
    r->Odd = 0;
}

/* 1 when the text, as read from the file, has no line ended by a carriage
 * return alone and no end-of-file mark (^Z): lines are split here at line
 * feeds only, and a reader that stops at the mark would not read what
 * follows it. Read on the text before its comments are left out, since a
 * mark inside a comment stops such a reader all the same. */
static int inf_raw_ok(const char *t)
{
    const char *p;

    for (p = t; *p != '\0'; p++) {
        if ((*p == '\r' && p[1] != '\n') || *p == '\032') {
            return 0;
        }
    }
    return 1;
}

/* 1 when every line of the text is read whole (none Odd). */
static int inf_plain(const char *t)
{
    L_INFR r;
    const char *v;
    const char *e;

    inf_start(&r, t);
    while (inf_next(&r, &v, &e)) {
    }
    return !r.Odd;
}

/* 1 when the directive v..e has a key (before its first = outside a
 * quoted string) that is word, any case; *val then follows the =. */
static int key_is(const char *v, const char *e, const char *word,
                  const char **val)
{
    const char *p;
    const char *k;
    int q = 0;

    for (p = v; p < e; p++) {
        if (*p == '"') {
            q = !q;
        } else if (*p == '=' && !q) {
            for (k = p; k > v && (k[-1] == ' ' || k[-1] == '\t'); k--) {
            }
            *val = p + 1;
            return word == NULL ||
                   ((size_t)(k - v) == strlen(word) && starts_i(v, word));
        }
    }
    return 0;
}

/* Field idx (0 the first) of the list s..e, its fields between commas
 * outside quoted strings: trimmed and without one pair of quotes, in out.
 * 1 done; 0 it does not fit (out then ""); -1 the list has no such field. */
static int field(const char *s, const char *e, unsigned idx, char *out,
                 size_t cap)
{
    const char *a = s;
    const char *p;
    unsigned k = 0;
    int q = 0;

    out[0] = '\0';
    for (p = s;; p++) {
        if (p == e || (*p == ',' && !q)) {
            if (k == idx) {
                const char *b = p;
                size_t n;

                while (a < b && (*a == ' ' || *a == '\t')) {
                    a++;
                }
                while (b > a && (b[-1] == ' ' || b[-1] == '\t')) {
                    b--;
                }
                if (b - a >= 2 && *a == '"' && b[-1] == '"') {
                    a++;
                    b--;
                }
                n = (size_t)(b - a);
                if (n + 1 > cap) {
                    return 0;
                }
                memcpy(out, a, n);
                out[n] = '\0';
                return 1;
            }
            if (p == e) {
                return -1;
            }
            k++;
            a = p + 1;
        } else if (*p == '"') {
            q = !q;
        }
    }
}

/* 1 when every definition of %tok% in the [Strings] sections is the whole
 * value what, and there is one. */
static int strings_all(const char *t, const char *tok, const char *what)
{
    L_INFR r;
    const char *v;
    const char *e;
    const char *val;
    char f[L_FIELD];
    char key[LEFT_NAME];
    int n = 0;

    inf_start(&r, t);
    while (inf_next(&r, &v, &e)) {
        if (r.Sec != L_SEC_STRINGS || !key_is(v, e, NULL, &val)) {
            continue;
        }
        if (field(v, val - 1, 0, key, sizeof(key)) != 1 ||
            !eq_i(key, tok)) {
            continue;
        }
        n++;
        /* the whole value, commas and all */
        while (val < e && (*val == ' ' || *val == '\t')) {
            val++;
        }
        if ((size_t)(e - val) + 1 > sizeof(f)) {
            return 0;
        }
        memcpy(f, val, (size_t)(e - val));
        f[e - val] = '\0';
        if (strlen(f) >= 2 && f[0] == '"' && f[strlen(f) - 1] == '"') {
            f[strlen(f) - 1] = '\0';
            if (strcmp(f + 1, what) != 0) {
                return 0;
            }
        } else if (strcmp(f, what) != 0) {
            return 0;
        }
    }
    return n > 0;
}

/* 1 when [Version] has a Provider and each of its Provider lines is
 * xHCI98's, the whole value, written out or by one %token% of the
 * [Strings]. */
static int provider_ok(const char *t)
{
    L_INFR r;
    const char *v;
    const char *e;
    const char *val;
    char f[L_FIELD];
    char tok[LEFT_NAME];
    size_t n;
    int count = 0;

    inf_start(&r, t);
    while (inf_next(&r, &v, &e)) {
        if (r.Sec != L_SEC_VERSION || !key_is(v, e, "Provider", &val)) {
            continue;
        }
        count++;
        if (field(val, e, 1, f, sizeof(f)) != -1 ||
            field(val, e, 0, f, sizeof(f)) != 1) {
            return 0;
        }
        if (strcmp(f, L_PROVIDER) == 0) {
            continue;
        }
        n = strlen(f);
        if (n < 3 || f[0] != '%' || f[n - 1] != '%' || n - 2 >= sizeof(tok) ||
            memchr(f + 1, '%', n - 2) != NULL) {
            return 0;
        }
        memcpy(tok, f + 1, n - 2);
        tok[n - 2] = '\0';
        if (!strings_all(t, tok, L_PROVIDER)) {
            return 0;
        }
    }
    return count > 0;
}

static void model_add(const char *name)
{
    if (lModelN < L_MODELS_MAX && name[0] != '\0' &&
        strlen(name) < LEFT_NAME) {
        strcpy(lModel[lModelN++], name);
    }
}

/* The model sections [Manufacturer] names: each entry's section, and that
 * section with each of the entry's decorations. */
static void models_of(const char *t)
{
    L_INFR r;
    const char *v;
    const char *e;
    const char *val;
    char base[LEFT_NAME];
    char dec[LEFT_NAME];
    char name[LEFT_NAME];
    unsigned k;
    int fr;

    lModelN = 0;
    inf_start(&r, t);
    while (inf_next(&r, &v, &e)) {
        if (r.Sec != L_SEC_MFG || !key_is(v, e, NULL, &val) ||
            field(val, e, 0, base, sizeof(base)) != 1) {
            continue;
        }
        model_add(base);
        for (k = 1; k < 16; k++) {
            fr = field(val, e, k, dec, sizeof(dec));
            if (fr < 0) {
                break;
            }
            if (fr == 1 && dec[0] != '\0' &&
                cat(name, sizeof(name), base, ".", dec)) {
                model_add(name);
            }
        }
    }
}

static int id_ours(const char *id)
{
    return starts_i(id, "USB\\XHCI98_") || starts_i(id, "PCI\\XHCI98_");
}

/* 1 when an AddService directive of a .Services section names one of
 * xHCI98's services, or a model line names one of its ids as a hardware
 * or compatible id (the fields after the install section). */
static int inf_directive_ours(const char *t)
{
    L_INFR r;
    const char *v;
    const char *e;
    const char *val;
    char f[L_FIELD];
    unsigned k;
    int fr;

    inf_start(&r, t);
    while (inf_next(&r, &v, &e)) {
        if (r.Sec == L_SEC_SERVICES && key_is(v, e, "AddService", &val) &&
            field(val, e, 0, f, sizeof(f)) == 1 && inst_left_is_service(f)) {
            return 1;
        }
        if (r.Sec == L_SEC_MODELS && key_is(v, e, NULL, &val)) {
            for (k = 1; k < 64; k++) {
                fr = field(val, e, k, f, sizeof(f));
                if (fr < 0) {
                    break;
                }
                if (fr == 1 && id_ours(f)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* xHCI98's INF: every line read whole; xHCI98's provider, whole, in
 * [Version]; one of its services or ids by a directive that installs it;
 * and nothing of Stor98's or of this project's anywhere in its text,
 * comments included. The checks of the bytes and of the names are made on
 * the text as read, before its comments are left out. */
static int inf_is_ours(const char *text)
{
    if (!inf_raw_ok(text) || has_i(text, "stor98") ||
        has_i(text, "retro driver consortium")) {
        return 0;
    }
    strip_comments(text, lInfClean, sizeof(lInfClean));
    if (!inf_plain(lInfClean) || !provider_ok(lInfClean)) {
        return 0;
    }
    models_of(lInfClean);
    return inf_directive_ours(lInfClean);
}

/* What an INF in one of xHCI98's folders is, its text read now (a buffer
 * of its own: the folder's list may be in lInfText meanwhile). */
#define L_FINF_OURS     1
#define L_FINF_NOT      2   /* present, not xHCI98's                    */
#define L_FINF_GONE     3
#define L_FINF_UNREAD   4

static char lFInfText[L_LIST_MAX + 1];

static int finf_read(const LEFT_IO *io, const char *path)
{
    int r = io->Text(io->Ctx, path, lFInfText, sizeof(lFInfText));

    if (r == X98_ABSENT) {
        return L_FINF_GONE;
    }
    if (r != X98_PRESENT) {
        return L_FINF_UNREAD;
    }
    return inf_is_ours(lFInfText) ? L_FINF_OURS : L_FINF_NOT;
}

/* 1 when the path ends in ext (".inf", ".pnf"; any case). */
static int ends_i(const char *path, const char *ext)
{
    size_t n = strlen(path);
    size_t k = strlen(ext);

    return n > k && eq_i(path + n - k, ext);
}

/* The INF beside a .PNF (the same name, .inf), or the .PNF beside an INF:
 * 1 when it fits. */
static int sibling(const char *path, const char *ext, char *out, size_t cap)
{
    size_t n = strlen(path);

    if (n < 5 || !cat(out, cap, path, NULL, NULL)) {
        return 0;
    }
    memcpy(out + n - 3, ext, 3);
    return 1;
}

static void inf_one(void *arg, const char *name)
{
    L_INFS *s = (L_INFS *)arg;
    const LEFT_IO *io = s->Io;
    char path[LEFT_PATH];
    int r;

    if (inst_left_never_file(name)) {
        log_line(io, "xhci98: not a leftover: a name never removed: ", name,
                 NULL);
        return;
    }
    if (!cat(path, sizeof(path), s->Dir, "\\", name)) {
        return;
    }
    r = io->Text(io->Ctx, path, lInfText, sizeof(lInfText));
    if (r == X98_ABSENT) {
        return;
    }
    if (r != X98_PRESENT) {
        unread(io, s->P, path);
        return;
    }
    if (!inf_is_ours(lInfText)) {
        return;
    }
    if (io->InfInUse == NULL) {
        log_line(io, "xhci98: kept, not known to be unused: ", path, NULL);
        return;
    }
    r = io->InfInUse(io->Ctx, name);
    if (r == X98_UNREADABLE) {
        unread(io, s->P, path);
    } else if (r != 0) {
        log_line(io, "xhci98: kept, a device's driver names it: ", path,
                 NULL);
    } else {
        add(io, s->P, LEFT_INF, s->Dir, name, "staged INF ");
    }
}

typedef struct L_COUNT {
    const LEFT_IO *Io;
    const char *Dir;
    int N;
    int Unread;
} L_COUNT;

static void inf_count_one(void *arg, const char *name)
{
    L_COUNT *c = (L_COUNT *)arg;
    char path[LEFT_PATH];
    int r;

    if (!cat(path, sizeof(path), c->Dir, "\\", name)) {
        c->Unread++;
        return;
    }
    r = c->Io->Text(c->Io->Ctx, path, lInfText, sizeof(lInfText));
    if (r == X98_ABSENT) {
        return;
    }
    if (r != X98_PRESENT) {
        c->Unread++;
        return;
    }
    if (inf_is_ours(lInfText)) {
        log_line(c->Io, "xhci98: still there: ", path, NULL);
        c->N++;
    }
}

int inst_left_inf_is_x98(const LEFT_IO *io, const char *path)
{
    int r = io->Text(io->Ctx, path, lInfText, sizeof(lInfText));

    if (r == X98_ABSENT) {
        return 0;
    }
    if (r != X98_PRESENT) {
        return -1;
    }
    return inf_is_ours(lInfText) ? 1 : 0;
}

int inst_left_x98_infs(const LEFT_IO *io)
{
    char dir[LEFT_PATH];
    L_COUNT c;
    size_t i;

    if (!cat(dir, sizeof(dir), io->Windir, "\\INF", NULL)) {
        return -1;
    }
    c.Io = io;
    c.Dir = dir;
    c.N = 0;
    c.Unread = 0;
    if (io->Each(io->Ctx, dir, "oem*.inf", inf_count_one, &c) ==
            X98_UNREADABLE || c.Unread != 0) {
        return -1;
    }
    /* The names the leftover plan reads too (xhciuas.inf and the rest). */
    for (i = 0; i < L_INF_COUNT; i++) {
        inf_count_one(&c, lInf[i]);
    }
    if (c.Unread != 0) {
        return -1;
    }
    /* 98 SE and ME keep a device's INF under INF\OTHER as well. */
    if (!io->Nt) {
        if (!cat(dir, sizeof(dir), io->Windir, "\\INF\\OTHER", NULL) ||
            io->Each(io->Ctx, dir, "*.inf", inf_count_one, &c) ==
                X98_UNREADABLE || c.Unread != 0) {
            return -1;
        }
    }
    return c.N;
}

static void plan_infs(const LEFT_IO *io, LEFT_PLAN *p)
{
    char dir[LEFT_PATH];
    L_INFS s;
    size_t i;
    int r;

    s.Io = io;
    s.P = p;
    s.Dir = dir;
    if (cat(dir, sizeof(dir), io->Windir, "\\INF", NULL)) {
        r = io->Each(io->Ctx, dir, "oem*.inf", inf_one, &s);
        if (r == X98_UNREADABLE) {
            unread(io, p, dir);
        }
        for (i = 0; i < L_INF_COUNT; i++) {
            inf_one(&s, lInf[i]);
        }
    }
    if (!io->Nt && cat(dir, sizeof(dir), io->Windir, "\\INF\\OTHER", NULL)) {
        r = io->Each(io->Ctx, dir, "*.inf", inf_one, &s);
        if (r == X98_UNREADABLE) {
            unread(io, p, dir);
        }
    }
}

/* The PCI root buses for the filter's services, read now: X98_ABSENT when
 * no root bus names svc (or svc is not the filter's), X98_PRESENT when one
 * does or that is not known (no RootBusNames), X98_UNREADABLE. */
static int rootbus_names(const LEFT_IO *io, const char *svc)
{
    int r;

    if (!eq_i(svc, "xhcipfw") && !eq_i(svc, "xhcipff")) {
        return X98_ABSENT;
    }
    if (io->RootBusNames == NULL) {
        return X98_PRESENT;
    }
    r = io->RootBusNames(io->Ctx, svc);
    return r == 0 ? X98_ABSENT : r == 1 ? X98_PRESENT : X98_UNREADABLE;
}

static void plan_services(const LEFT_IO *io, LEFT_PLAN *p)
{
    char key[LEFT_PATH];
    size_t i;
    int r;

    if (io->Nt) {
        for (i = 0; i < L_SVC_COUNT; i++) {
            if (!cat(key, sizeof(key), L_SVC_ROOT, lSvc[i].Name, NULL)) {
                continue;
            }
            r = io->Key(io->Ctx, key);
            if (r == X98_UNREADABLE) {
                unread(io, p, key);
                continue;
            }
            if (r != X98_PRESENT) {
                continue;
            }
            r = io->Value(io->Ctx, key, "DeleteFlag", lText, sizeof(lText));
            if (r == X98_UNREADABLE) {
                unread(io, p, key);
                continue;
            }
            if (r == X98_PRESENT && eq_i(lText, "1")) {
                log_line(io, "xhci98: the system deletes it at the "
                         "restart, left: ", key, NULL);
                continue;
            }
            r = rootbus_names(io, lSvc[i].Name);
            if (r == X98_UNREADABLE) {
                unread(io, p, key);
            } else if (r != X98_ABSENT) {
                log_line(io, "xhci98: kept, a PCI root bus names it or may: ",
                         key, NULL);
            } else {
                add(io, p, LEFT_SVC, key, lSvc[i].Name, "service ");
            }
        }
        return;
    }
    r = io->Key(io->Ctx, L_VXD_KEY);
    if (r == X98_UNREADABLE) {
        unread(io, p, L_VXD_KEY);
    } else if (r == X98_PRESENT) {
        add(io, p, LEFT_VXDKEY, L_VXD_KEY, "XHCIPFW", "static VxD ");
    }
}

static void plan_file(const LEFT_IO *io, LEFT_PLAN *p, const char *dir,
                      const char *name)
{
    char path[LEFT_PATH];
    int r;

    if (!cat(path, sizeof(path), dir, "\\", name)) {
        return;
    }
    r = io->File(io->Ctx, path);
    if (r == X98_UNREADABLE) {
        unread(io, p, path);
    } else if (r == X98_PRESENT) {
        add(io, p, LEFT_FILE, path, "", "file ");
    }
}

static void plan_files(const LEFT_IO *io, LEFT_PLAN *p)
{
    char dir[LEFT_PATH];
    size_t i;

    if (cat(dir, sizeof(dir), io->Windir, "\\System32\\Drivers", NULL)) {
        for (i = 0; i < L_DRV_COUNT; i++) {
            plan_file(io, p, dir, lDrv[i]);
        }
    }
    if (!io->Nt) {
        if (cat(dir, sizeof(dir), io->Windir, "\\SYSTEM", NULL)) {
            for (i = 0; i < L_SYS9X_COUNT; i++) {
                plan_file(io, p, dir, lSys9x[i]);
            }
        }
        return;
    }
    if (cat(dir, sizeof(dir), io->Windir, "\\system32", NULL)) {
        for (i = 0; i < L_MARK_COUNT; i++) {
            plan_file(io, p, dir, lMark[i]);
        }
    }
    if (cat(dir, sizeof(dir), io->Windir, L_MARK_LOGDIR, NULL)) {
        int r;

        plan_file(io, p, dir, L_MARK_LOG);
        r = io->File(io->Ctx, dir);
        if (r == X98_PRESENT) {
            add(io, p, LEFT_DIR, dir, "", "folder ");
        } else if (r == X98_UNREADABLE) {
            unread(io, p, dir);
        }
    }
}

/* ---- the folders ------------------------------------------------------ */

typedef struct L_DIRS {
    const LEFT_IO *Io;
    LEFT_PLAN *P;
    const char *Parent;
} L_DIRS;

/* The package's own list, committed (its last line END): 1 and its text in
 * lInfText. */
static int read_list(const LEFT_IO *io, const char *dir, LEFT_PLAN *p)
{
    char path[LEFT_PATH];
    size_t n;
    int r;

    if (!cat(path, sizeof(path), dir, "\\" L_LIST_FILE, NULL)) {
        return 0;
    }
    r = io->Text(io->Ctx, path, lInfText, sizeof(lInfText));
    if (r == X98_UNREADABLE) {
        if (p != NULL) {
            unread(io, p, path);
        }
        return 0;
    }
    if (r != X98_PRESENT) {
        return 0;
    }
    n = strlen(lInfText);
    while (n > 0 && (lInfText[n - 1] == '\n' || lInfText[n - 1] == '\r')) {
        lInfText[--n] = '\0';
    }
    if (!((n == 3 && strcmp(lInfText, "END") == 0) ||
          (n > 3 && strcmp(lInfText + n - 4, "\nEND") == 0))) {
        if (p != NULL) {
            log_line(io, "xhci98: its list is not complete, only the known "
                     "files removed, and the list kept: ", path, NULL);
        }
        return 0;
    }
    return 1;
}

/* These names need more than the folder check. DIJOB.TXT is also used
 * by RDC Setup. The old console and Win16 helper have no version
 * resource to check. */
static int ffile_tool_ok(const LEFT_IO *io, const char *path)
{
    const char *name = base_of(path);
    char text[INST_DI_JOB_BYTES + 1];
    const char *end;
    int r;

    if (eq_i(name, "XHCIWIZ.EXE") || eq_i(name, "XHCIWZ64.EXE")) {
        return io->X98Wizard != NULL ? io->X98Wizard(io->Ctx, path) : 0;
    }
    if (!eq_i(name, INST_DI_JOB_NAME) && !eq_i(name, L_DI_RESULT)) {
        return 1;
    }
    r = io->Text(io->Ctx, path, text, sizeof(text));
    if (r != X98_PRESENT) {
        return r == X98_UNREADABLE ? X98_UNREADABLE : 0;
    }
    if (eq_i(name, INST_DI_JOB_NAME)) {
        end = text + sizeof("XHCIDI-JOB 1") - 1;
        return starts_i(text, "XHCIDI-JOB 1") &&
               (*end == '\r' || *end == '\n');
    }
    end = text + sizeof("XHCIDI ") - 1;
    return starts_i(text, "XHCIDI ") && *end >= '0' && *end <= '9';
}

/* A file of a folder, and its .PNF when it is an INF. An INF is taken only
 * when its text reads xHCI98's (inf_is_ours), whatever its name or the
 * list says, and a .PNF only when its INF does; any other answer keeps the
 * file, and the list with it (*inc). */
static void add_ffile(const LEFT_IO *io, LEFT_PLAN *p, const char *path,
                      int *inc)
{
    char pnf[LEFT_PATH];
    int r;

    if (ends_i(path, ".inf") || ends_i(path, ".pnf")) {
        char inf[LEFT_PATH];

        if (!sibling(path, "inf", inf, sizeof(inf))) {
            *inc = 1;
            return;
        }
        r = finf_read(io, inf);
        if (r == L_FINF_UNREAD) {
            unread(io, p, inf);
            *inc = 1;
            return;
        }
        if (r != L_FINF_OURS) {
            if (r == L_FINF_GONE && ends_i(path, ".inf")) {
                return;     /* gone since it was read present */
            }
            log_line(io, "xhci98: kept, not shown to be xHCI98's INF: ", path,
                     NULL);
            *inc = 1;
            return;
        }
    }
    r = ffile_tool_ok(io, path);
    if (r != 1) {
        if (r == X98_UNREADABLE) {
            unread(io, p, path);
            *inc = 1;
        } else {
            log_line(io, "xhci98: kept, not shown to be xHCI98's file: ",
                     path, NULL);
        }
        return;
    }
    add(io, p, LEFT_FFILE, path, "", "file ");
    if (ends_i(path, ".inf") && sibling(path, "PNF", pnf, sizeof(pnf))) {
        r = io->File(io->Ctx, pnf);
        if (r == X98_PRESENT) {
            add(io, p, LEFT_FFILE, pnf, "", "file ");
        } else if (r == X98_UNREADABLE) {
            unread(io, p, pnf);
            *inc = 1;
        }
    }
}

/* Keep the index local to one table. MSVC 6 /O2 can exit a combined
 * loop early when it folds the table boundaries into unsigned offsets. */
static void plan_folder_names(const LEFT_IO *io, LEFT_PLAN *p,
                              const char *dir, const char *const *names,
                              size_t count, int *inc)
{
    char path[LEFT_PATH];
    size_t i;
    int r;

    for (i = 0; i < count; i++) {
        const char *name = names[i];

        if (eq_i(name, L_LIST_FILE) ||
            !cat(path, sizeof(path), dir, "\\", name)) {
            continue;
        }
        r = io->File(io->Ctx, path);
        if (r == X98_UNREADABLE) {
            unread(io, p, path);
            *inc = 1;
        } else if (r == X98_PRESENT && !inst_left_never_file(name)) {
            add_ffile(io, p, path, inc);
        }
    }
}

/* A folder of xHCI98's: the known files in it and what its complete list
 * names, its list last and only when every file of it was read, and the
 * folder when empty. */
static void plan_folder(const LEFT_IO *io, LEFT_PLAN *p, const char *dir)
{
    char path[LEFT_PATH];
    char nm[LEFT_NAME + 2];
    const char *s;
    int inc = 0;
    int whole;
    int r;

    r = io->File(io->Ctx, dir);
    if (r == X98_UNREADABLE) {
        unread(io, p, dir);
        return;
    }
    if (r != X98_PRESENT) {
        return;
    }
    plan_folder_names(io, p, dir, lTool, L_TOOL_COUNT, &inc);
    plan_folder_names(io, p, dir, lDrv, L_DRV_COUNT, &inc);
    plan_folder_names(io, p, dir, lInf, L_INF_COUNT, &inc);
    whole = read_list(io, dir, p);
    if (whole) {
        s = lInfText;
        while (*s != '\0') {
            const char *e = strchr(s, '\n');
            size_t len = e != NULL ? (size_t)(e - s) : strlen(s);

            if (len > 0 && s[len - 1] == '\r') {
                len--;
            }
            if (len > 0 && len < sizeof(nm) && s[0] != '#') {
                memcpy(nm, s, len);
                nm[len] = '\0';
                /* the list itself only by the block below, last */
                if (strcmp(nm, "END") != 0 && !eq_i(nm, L_LIST_FILE) &&
                    list_name_ok(nm) &&
                    cat(path, sizeof(path), dir, "\\", nm)) {
                    r = io->File(io->Ctx, path);
                    if (r == X98_PRESENT) {
                        add_ffile(io, p, path, &inc);
                    } else if (r == X98_UNREADABLE) {
                        unread(io, p, path);
                        inc = 1;
                    }
                }
            }
            if (e == NULL) {
                break;
            }
            s = e + 1;
        }
    }
    /* Its own list last: while a file it names is there, or was not read,
     * it stays, so the next run finds that file again. */
    if (whole && !inc && cat(path, sizeof(path), dir, "\\" L_LIST_FILE,
                             NULL) &&
        io->File(io->Ctx, path) == X98_PRESENT) {
        add(io, p, LEFT_FFILE, path, "", "file ");
    }
    add(io, p, LEFT_DIR, dir, "", "folder ");
}

static int hex8(const char *n);
static void devpath_plan(const LEFT_IO *io, LEFT_PLAN *p, const char *dir);

static void hash_dir(void *arg, const char *name)
{
    L_DIRS *d = (L_DIRS *)arg;
    char path[LEFT_PATH];

    if (hex8(name) && cat(path, sizeof(path), d->Parent, "\\", name) &&
        (d->Io->DirSafe == NULL || d->Io->DirSafe(d->Io->Ctx, path) == 1) &&
        read_list(d->Io, path, d->P)) {
        plan_folder(d->Io, d->P, path);
        devpath_plan(d->Io, d->P, path);
    }
}

static int hex8(const char *n)
{
    size_t i;

    if (strlen(n) != 8) {
        return 0;
    }
    for (i = 0; i < 8; i++) {
        char c = n[i];

        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') ||
              (c >= 'a' && c <= 'f'))) {
            return 0;
        }
    }
    return 1;
}

/* A folder the record or the defaults name, taken only when it is a
 * place of its own: below a drive's root, not the Windows folder or a
 * system folder of it. */
static int folder_ok(const LEFT_IO *io, const char *dir)
{
    char win[LEFT_PATH];
    char own[LEFT_PATH];
    const char *p;
    const char *start;
    size_t n;

    if (strlen(dir) < 4 || dir[1] != ':' || dir[2] != '\\' ||
        dir[3] == '\\') {
        return 0;
    }
    /* Every part a plain name: no . or .. part, none ending in a dot or a
     * space, none with a character a path cannot hold, a second colon, a
     * slash, or the ~ of a short-name alias (xHCI98's record 23 section
     * 9.6 refuses the same). */
    start = dir + 3;
    for (p = start;; p++) {
        if (*p == '\\' || *p == '\0') {
            n = (size_t)(p - start);
            if (n == 0 || start[n - 1] == '.' || start[n - 1] == ' ') {
                return 0;
            }
            if (*p == '\0') {
                break;
            }
            start = p + 1;
        } else if (strchr("\"*?<>|;:/~", *p) != NULL) {
            return 0;
        }
    }
    cat(win, sizeof(win), io->Windir, NULL, NULL);
    trim_slash(win);
    if (eq_i(dir, win)) {
        return 0;
    }
    cat(own, sizeof(own), win, "\\" L_FOLDER, NULL);
    if (starts_i(dir, win) && dir[strlen(win)] == '\\' && !eq_i(dir, own)) {
        return 0;   /* inside Windows: only its own XHCI98 folder */
    }
    /* Junctions, substituted drives and short names the text cannot show:
     * the system's answer, where there is one. */
    return io->DirSafe == NULL || io->DirSafe(io->Ctx, dir) == 1;
}

/* 1 when dir is a top folder of xHCI98's: the default on the system
 * drive, the one in the Windows folder, or the record's InstallDir or
 * MoveFrom, read now. */
static int owned_top(const LEFT_IO *io, const char *dir)
{
    char fix[LEFT_PATH];
    char rec[LEFT_PATH];
    static const char *const rv[] = { "InstallDir", "MoveFrom" };
    size_t i;

    if (!folder_ok(io, dir)) {
        return 0;
    }
    if (cat(fix, sizeof(fix), io->SysDrive, "\\" L_FOLDER, NULL) &&
        eq_i(dir, fix)) {
        return 1;
    }
    if (cat(fix, sizeof(fix), io->Windir, "\\" L_FOLDER, NULL) &&
        eq_i(dir, fix)) {
        return 1;
    }
    for (i = 0; i < 2; i++) {
        if (io->Value(io->Ctx, L_REC_KEY, rv[i], rec, sizeof(rec)) ==
            X98_PRESENT) {
            trim_slash(rec);
            if (eq_i(dir, rec)) {
                return 1;
            }
        }
    }
    return 0;
}

/* 1 when dir is a top folder of xHCI98's or an eight-digit copy in one. */
static int owned_dir(const LEFT_IO *io, const char *dir)
{
    char top[LEFT_PATH];
    const char *b;

    if (!cat(top, sizeof(top), dir, NULL, NULL)) {
        return 0;
    }
    trim_slash(top);
    if (owned_top(io, top)) {
        return 1;
    }
    b = base_of(top);
    if (b > top && hex8(b)) {
        char child[LEFT_PATH];

        cat(child, sizeof(child), top, NULL, NULL);
        top[b - top - 1] = '\0';
        return owned_top(io, top) &&
               (io->DirSafe == NULL || io->DirSafe(io->Ctx, child) == 1);
    }
    return 0;
}

static void devpath_plan(const LEFT_IO *io, LEFT_PLAN *p, const char *dir)
{
    char want[LEFT_PATH];
    const char *s;
    int r;

    if (io->Nt) {
        return;
    }
    r = io->Value(io->Ctx, L_DEV_KEY, L_DEV_NAME, lText, sizeof(lText));
    if (r == X98_UNREADABLE) {
        unread(io, p, L_DEV_NAME);
        return;
    }
    if (r != X98_PRESENT) {
        return;
    }
    cat(want, sizeof(want), dir, NULL, NULL);
    trim_slash(want);
    s = lText;
    while (*s != '\0') {
        const char *e = strchr(s, ';');
        char ent[LEFT_PATH];
        size_t len = e != NULL ? (size_t)(e - s) : strlen(s);

        if (len > 0 && len < sizeof(ent)) {
            memcpy(ent, s, len);
            ent[len] = '\0';
            trim_slash(ent);
            if (eq_i(ent, want)) {
                add(io, p, LEFT_DEVPATH, dir, "", "search path entry ");
                return;
            }
        }
        if (e == NULL) {
            break;
        }
        s = e + 1;
    }
}

static void plan_folders(const LEFT_IO *io, LEFT_PLAN *p)
{
    char cand[4][LEFT_PATH];
    size_t n = 0;
    size_t i;
    size_t j;
    int r;
    char win[LEFT_PATH];

    for (i = 0; i < 4; i++) {
        cand[i][0] = '\0';
    }
    r = io->Key(io->Ctx, L_REC_KEY);
    if (r == X98_UNREADABLE) {
        unread(io, p, L_REC_KEY);
    } else if (r == X98_PRESENT) {
        static const char *const rv[] = { "InstallDir", "MoveFrom" };

        for (i = 0; i < 2; i++) {
            r = io->Value(io->Ctx, L_REC_KEY, rv[i], lText, sizeof(lText));
            if (r == X98_UNREADABLE) {
                unread(io, p, L_REC_KEY);
            } else if (r == X98_PRESENT && lText[0] != '\0' &&
                       cat(cand[n], LEFT_PATH, lText, NULL, NULL)) {
                trim_slash(cand[n]);
                n++;
            }
        }
    }
    cat(win, sizeof(win), io->SysDrive, "\\" L_FOLDER, NULL);
    cat(cand[n++], LEFT_PATH, win, NULL, NULL);
    cat(cand[n++], LEFT_PATH, io->Windir, "\\" L_FOLDER, NULL);

    for (i = 0; i < n; i++) {
        L_DIRS d;
        int dup = 0;

        for (j = 0; j < i; j++) {
            if (eq_i(cand[i], cand[j])) {
                dup = 1;
            }
        }
        if (dup) {
            continue;
        }
        if (!folder_ok(io, cand[i])) {
            if (cand[i][0] != '\0') {
                log_line(io, "xhci98: a folder not taken as xHCI98's: ",
                         cand[i], NULL);
            }
            continue;
        }
        d.Io = io;
        d.P = p;
        d.Parent = cand[i];
        if (io->File(io->Ctx, cand[i]) != X98_PRESENT) {
            if (io->File(io->Ctx, cand[i]) == X98_UNREADABLE) {
                unread(io, p, cand[i]);
            }
            continue;
        }
        if (io->Dirs != NULL) {
            r = io->Dirs(io->Ctx, cand[i], hash_dir, &d);
            if (r == X98_UNREADABLE) {
                unread(io, p, cand[i]);
            }
        }
        plan_folder(io, p, cand[i]);
        devpath_plan(io, p, cand[i]);
    }
}

static void plan_settings(const LEFT_IO *io, LEFT_PLAN *p)
{
    size_t i;
    int r = io->Key(io->Ctx, L_USB_KEY);

    if (r == X98_UNREADABLE) {
        unread(io, p, L_USB_KEY);
        return;
    }
    if (r != X98_PRESENT) {
        return;
    }
    for (i = 0; i < L_SET_COUNT; i++) {
        r = io->Value(io->Ctx, L_USB_KEY, lSet[i], lText, sizeof(lText));
        if (r == X98_UNREADABLE) {
            unread(io, p, lSet[i]);
        } else if (r == X98_PRESENT) {
            /* Said before it goes, so that a user who tuned it can set it
             * again (design record 0002, section 6.5). */
            log_line(io, "xhci98: setting ", lSet[i], NULL);
            log_line(io, "xhci98:   was set to ", lText, NULL);
            add(io, p, LEFT_VALUE, L_USB_KEY, lSet[i], "setting ");
        }
    }
}

static void plan_records(const LEFT_IO *io, LEFT_PLAN *p)
{
    char path[LEFT_PATH];
    size_t i;
    int r = io->Key(io->Ctx, L_ARP_KEY);

    if (r == X98_UNREADABLE) {
        unread(io, p, L_ARP_KEY);
    } else if (r == X98_PRESENT) {
        r = io->Value(io->Ctx, L_ARP_KEY, "DisplayName", lText,
                      sizeof(lText));
        if (r == X98_PRESENT && starts_i(lText, "xHCI98")) {
            add(io, p, LEFT_ARP, L_ARP_KEY, "", "uninstall entry ");
        } else if (r == X98_UNREADABLE) {
            unread(io, p, L_ARP_KEY);
        } else {
            log_line(io, "xhci98: the uninstall entry's name is not "
                     "xHCI98's, left: ", L_ARP_KEY, NULL);
        }
    }
    r = io->Key(io->Ctx, L_REC_KEY);
    if (r == X98_UNREADABLE) {
        unread(io, p, L_REC_KEY);
        return;
    }
    if (r != X98_PRESENT) {
        return;
    }
    for (i = 0; i < L_RECVAL_COUNT; i++) {
        r = io->Value(io->Ctx, L_REC_KEY, lRecVal[i], lText, sizeof(lText));
        if (r == X98_UNREADABLE) {
            unread(io, p, L_REC_KEY);
        } else if (r == X98_PRESENT) {
            add(io, p, LEFT_RECVAL, L_REC_KEY, lRecVal[i], "record value ");
        }
    }
    for (i = 0; i < L_RECKEY_COUNT; i++) {
        if (!cat(path, sizeof(path), L_REC_KEY "\\", lRecKey[i], NULL)) {
            continue;
        }
        r = io->Key(io->Ctx, path);
        if (r == X98_UNREADABLE) {
            unread(io, p, path);
        } else if (r == X98_PRESENT) {
            add(io, p, LEFT_RECKEY, path, "", "record key ");
        }
    }
    add(io, p, LEFT_RECROOT, L_REC_KEY, "", "record ");
}

/* The items in the order of their kinds, each kind in the order found. */
static void plan_sort(LEFT_PLAN *p)
{
    static LEFT_ITEM tmp;
    /* Count is bounded by LEFT_MAX. Keep the backward insertion bound
     * signed for MSVC 6 /O2, as in inst_upg_copy_sort. */
    int count = (int)p->Count;
    int i;
    int j;

    for (i = 1; i < count; i++) {
        tmp = p->Item[i];
        for (j = i; j > 0 && p->Item[j - 1].Kind > tmp.Kind; j--) {
            p->Item[j] = p->Item[j - 1];
        }
        p->Item[j] = tmp;
    }
}

static void plan_all(const LEFT_IO *io, LEFT_PLAN *plan);

void inst_left_plan(const LEFT_IO *io, int verdict, LEFT_PLAN *plan)
{
    memset(plan, 0, sizeof(*plan));
    if (verdict != X98_NONE) {
        log_line(io, "xhci98: leftovers not listed: it is installed or not "
                 "read", NULL, NULL);
        return;
    }
    plan_all(io, plan);
}

void inst_left_plan_upgrade(const LEFT_IO *io, LEFT_PLAN *plan)
{
    memset(plan, 0, sizeof(*plan));
    log_line(io, "xhci98: listed for the upgrade's removals", NULL, NULL);
    plan_all(io, plan);
}

static void plan_all(const LEFT_IO *io, LEFT_PLAN *plan)
{
    plan_run(io, plan);
    plan_cddb(io, plan);
    plan_infs(io, plan);
    plan_services(io, plan);
    plan_files(io, plan);
    plan_folders(io, plan);
    plan_settings(io, plan);
    plan_records(io, plan);
    plan_sort(plan);
    if (plan->Full) {
        log_line(io, "xhci98: more leftovers than listed: none is removed",
                 NULL, NULL);
    }
}

int inst_left_offer(int found, int uninstall, int list, int window, int yes,
                    int sw)
{
    /* This project's uninstall removes only this project's (task 11.19). */
    if (!found || uninstall) {
        return LEFT_O_NONE;
    }
    if (list) {
        return LEFT_O_LIST;
    }
    /* Where no one sees the offer, nothing of another project's is
     * removed unasked (Q1). */
    if (yes) {
        return sw ? LEFT_O_REMOVE : LEFT_O_KEEP;
    }
    /* The window's box stays the user's, ticked; on the console the
     * switch answers the question. */
    if (window) {
        return LEFT_O_BOX;
    }
    return sw ? LEFT_O_REMOVE : LEFT_O_ASK;
}

void inst_left_summary(const LEFT_PLAN *plan, char *buf, size_t cap)
{
    char num[16];
    char t[16];
    unsigned long v = plan->Count;
    int d = 0;
    int k;

    if (cap == 0) {
        return;
    }
    buf[0] = '\0';
    if (plan->Count == 0) {
        return;
    }
    do {
        t[d++] = (char)('0' + (int)(v % 10));
        v /= 10;
    } while (v != 0 && d < 15);
    for (k = 0; k < d; k++) {
        num[k] = t[d - 1 - k];
    }
    num[d] = '\0';
    cat(buf, cap, num, " leftovers of an uninstalled xHCI98", NULL);
}

/* ---- the removal -------------------------------------------------------- */

typedef struct L_RUN {
    const LEFT_IO *Io;
    LEFT_RESULT *R;
    int ListOnly;
    int FolderFailed;
    int FileFailed;
    char DevFailed[8][LEFT_PATH];
    int DevFailedN;
    /* The INFs of xHCI98's folders this run read as xHCI98's and then
     * removed: the .PNF beside one may follow it. */
    char InfOk[LEFT_MAX][LEFT_PATH];
    int InfOkN;
} L_RUN;

static void kept(L_RUN *x, const char *why, const char *what)
{
    x->R->Kept++;
    log_line(x->Io, "xhci98: kept, ", why, what);
}

/* Kept because a read could not be made, or where that is one of the two
 * reasons the kept line gives: the removal asked for is not known to be
 * done (design record 0051: a step left). */
static void kept_unread(L_RUN *x, const char *why, const char *what)
{
    x->R->Unread++;
    kept(x, why, what);
}

static void failed(L_RUN *x, const char *what, const char *path)
{
    x->R->Failed++;
    log_line(x->Io, "xhci98: not removed: ", what, path);
}

static void removed(L_RUN *x, const char *what, const char *path)
{
    x->R->Removed++;
    log_line(x->Io, "xhci98: removed ", what, path);
}

/* 1 when DevicePath (98 SE and ME) names dir, or cannot be read: a folder
 * the search path names, or may name, keeps its files. */
static int devpath_names(const LEFT_IO *io, const char *dir)
{
    static char text[L_TEXT];
    char want[LEFT_PATH];
    const char *s;
    int r;

    if (io->Nt) {
        return 0;
    }
    r = io->Value(io->Ctx, L_DEV_KEY, L_DEV_NAME, text, sizeof(text));
    if (r == X98_ABSENT) {
        return 0;
    }
    if (r != X98_PRESENT) {
        return 1;
    }
    cat(want, sizeof(want), dir, NULL, NULL);
    trim_slash(want);
    s = text;
    while (*s != '\0') {
        const char *e = strchr(s, ';');
        size_t len = e != NULL ? (size_t)(e - s) : strlen(s);
        char ent[LEFT_PATH];

        if (len >= sizeof(ent)) {
            return 1;
        }
        memcpy(ent, s, len);
        ent[len] = '\0';
        trim_slash(ent);
        if (eq_i(ent, want)) {
            return 1;
        }
        if (e == NULL) {
            break;
        }
        s = e + 1;
    }
    return 0;
}

/* The folder of a path (an item's file, or the folder itself) and its
 * parent when it is an eight-digit copy: any of them on DevicePath. */
static int devpath_blocks(const L_RUN *x, const char *path, int isDir)
{
    char d[LEFT_PATH];
    const char *b;

    if (!cat(d, sizeof(d), path, NULL, NULL)) {
        return 1;
    }
    if (!isDir) {
        b = base_of(d);
        if (b > d) {
            d[b - d - 1] = '\0';
        }
    }
    if (devpath_names(x->Io, d)) {
        return 1;
    }
    b = base_of(d);
    if (b > d && hex8(b)) {
        d[b - d - 1] = '\0';
        return devpath_names(x->Io, d);
    }
    return 0;
}

/* Deletes the key's own allowed subkeys; *foreign counts the others. */
static int key_tree(L_RUN *x, const char *key, int *foreign)
{
    const LEFT_IO *io = x->Io;
    char name[LEFT_SUBKEY_CHARS];
    char sub[LEFT_PATH];
    unsigned long i;
    int ok = 1;
    int r;

    *foreign = 0;
    for (i = 0;; i++) {
        if (i > 64) {
            return 0;
        }
        r = io->Subkey(io->Ctx, key, i, name, sizeof(name));
        if (r == X98_ABSENT) {
            break;
        }
        if (r != X98_PRESENT) {
            return 0;
        }
        if (!in_table(lSvcSub, L_SVCSUB_COUNT, name)) {
            (*foreign)++;
            continue;
        }
        if (!cat(sub, sizeof(sub), key, "\\", name) ||
            inst_left_never_key(sub)) {
            (*foreign)++;
            continue;
        }
        /* Read again right before it goes: only a subkey read present is
         * deleted; one read gone is passed, any other answer keeps it. */
        r = io->Key(io->Ctx, sub);
        if (r == X98_ABSENT) {
            continue;
        }
        if (r != X98_PRESENT) {
            ok = 0;
            continue;
        }
        if (!io->DelKey(io->Ctx, sub) ||
            io->Key(io->Ctx, sub) != X98_ABSENT) {
            ok = 0;
        } else {
            i--;    /* the list shifted */
        }
    }
    return ok;
}

static void run_key_item(L_RUN *x, LEFT_ITEM *it, const char *what)
{
    const LEFT_IO *io = x->Io;
    int foreign = 0;
    int r = io->Key(io->Ctx, it->Path);

    if (r == X98_ABSENT) {
        it->Done = LEFT_GONE;
        return;
    }
    if (r != X98_PRESENT || inst_left_never_key(it->Path)) {
        kept_unread(x, "not read or not xHCI98's: ", it->Path);
        return;
    }
    if (!key_tree(x, it->Path, &foreign)) {
        failed(x, what, it->Path);
        return;
    }
    if (foreign != 0) {
        kept(x, "it holds records that are not xHCI98's: ", it->Path);
        return;
    }
    if (!io->DelKey(io->Ctx, it->Path) ||
        io->Key(io->Ctx, it->Path) != X98_ABSENT) {
        failed(x, what, it->Path);
        return;
    }
    it->Done = LEFT_GONE;
    removed(x, what, it->Path);
}

/* 1 when dir is an eight-digit copy folder (not a top folder). */
static int is_copy(const LEFT_IO *io, const char *dir)
{
    const char *b = base_of(dir);

    return b > dir && hex8(b) && !owned_top(io, dir);
}

/* 1 when the complete list of dir names name (read now). */
static int list_names(const LEFT_IO *io, const char *dir, const char *name)
{
    const char *s;
    char nm[LEFT_NAME + 2];

    if (!read_list(io, dir, NULL)) {
        return 0;
    }
    s = lInfText;
    while (*s != '\0') {
        const char *e = strchr(s, '\n');
        size_t len = e != NULL ? (size_t)(e - s) : strlen(s);

        if (len > 0 && s[len - 1] == '\r') {
            len--;
        }
        if (len > 0 && len < sizeof(nm) && s[0] != '#') {
            memcpy(nm, s, len);
            nm[len] = '\0';
            if (strcmp(nm, "END") != 0 && eq_i(nm, name)) {
                return 1;
            }
        }
        if (e == NULL) {
            break;
        }
        s = e + 1;
    }
    return 0;
}

/* 1 when name in dir is a file of xHCI98's to remove: one the known list
 * holds, an INF's .PNF, or one the folder's own complete list names; in a
 * copy folder, only with its complete list there. */
static int ffile_ok(const LEFT_IO *io, const char *dir, const char *name)
{
    char inf[LEFT_NAME + 4];
    size_t n = strlen(name);

    if (eq_i(name, L_LIST_FILE)) {
        return read_list(io, dir, NULL);
    }
    if (is_copy(io, dir) && !read_list(io, dir, NULL)) {
        return 0;
    }
    if (in_table(lTool, L_TOOL_COUNT, name) ||
        in_table(lDrv, L_DRV_COUNT, name) ||
        in_table(lInf, L_INF_COUNT, name)) {
        return 1;
    }
    if (n > 4 && n < LEFT_NAME && eq_i(name + n - 4, ".pnf")) {
        memcpy(inf, name, n - 3);
        strcpy(inf + n - 3, "inf");
        return in_table(lInf, L_INF_COUNT, inf) || list_names(io, dir, inf) ||
               list_names(io, dir, name);
    }
    return list_names(io, dir, name);
}

/* 1 when every file the placement record names (xHCI98 records them by
 * name; inferred, not read on a system) is read gone from both places it
 * puts one; unreadable or present: 0. */
static int placed_clear(const LEFT_IO *io)
{
    char nm[LEFT_NAME];
    char dirs[2][LEFT_PATH];
    char path[LEFT_PATH];
    unsigned long i;
    int k;
    int r;

    if (!cat(dirs[0], LEFT_PATH, io->Windir, "\\SYSTEM32\\DRIVERS", NULL) ||
        !cat(dirs[1], LEFT_PATH, io->Windir, "\\SYSTEM", NULL)) {
        return 0;
    }
    for (i = 0; i < 64; i++) {
        r = io->ValueName(io->Ctx, L_REC_KEY "\\Placed9x", i, nm,
                          sizeof(nm));
        if (r == X98_ABSENT) {
            return 1;
        }
        if (r != X98_PRESENT) {
            return 0;
        }
        if (!known_file(nm)) {
            continue;
        }
        for (k = 0; k < 2; k++) {
            if (!cat(path, sizeof(path), dirs[k], "\\", nm) ||
                io->File(io->Ctx, path) != X98_ABSENT) {
                return 0;
            }
        }
    }
    return 0;
}

/* 1 when the item's path and name are what its kind says (a plan that was
 * altered, or built wrong, is not run). */
static int item_ok(const LEFT_IO *io, const LEFT_ITEM *it)
{
    char want[LEFT_PATH];
    char dir[LEFT_PATH];
    const char *b;
    size_t n;

    switch (it->Kind) {
    case LEFT_RUN:
        return (eq_i(it->Path, L_RUN_KEY) ||
                (!io->Nt && eq_i(it->Path, L_OFF_9X)) ||
                (io->Nt && eq_i(it->Path, L_APPROVED))) &&
               eq_i(it->Name, L_RUN_NAME);
    case LEFT_RUNOFF:
        return io->Nt && eq_i(it->Path, L_OFF_NT) && it->Name[0] == '\0';
    case LEFT_DEVPATH:
        return !io->Nt && owned_dir(io, it->Path);
    case LEFT_CDDB_KEY:
    case LEFT_CDDB_FILT:
        n = strlen(L_CDDB_KEY);
        return io->Nt && starts_i(it->Path, L_CDDB_KEY "\\") &&
               strlen(it->Path) > n + 1 &&
               strchr(it->Path + n + 1, '\\') == NULL;
    case LEFT_INF:
        if (!plain_name(it->Name) || inst_left_never_file(it->Name) ||
            strlen(it->Name) < 5 ||
            !eq_i(it->Name + strlen(it->Name) - 4, ".inf")) {
            return 0;
        }
        if (cat(want, sizeof(want), io->Windir, "\\INF", NULL) &&
            eq_i(it->Path, want)) {
            return 1;
        }
        return !io->Nt &&
               cat(want, sizeof(want), io->Windir, "\\INF\\OTHER", NULL) &&
               eq_i(it->Path, want);
    case LEFT_SVC:
        return io->Nt &&
               cat(want, sizeof(want), L_SVC_ROOT, it->Name, NULL) &&
               eq_i(it->Path, want);
    case LEFT_VXDKEY:
        return !io->Nt && eq_i(it->Path, L_VXD_KEY);
    case LEFT_FILE:
        if (!cat(dir, sizeof(dir), it->Path, NULL, NULL)) {
            return 0;
        }
        b = base_of(dir);
        if (b == dir || !known_file(b) || inst_left_never_file(b)) {
            return 0;
        }
        dir[b - dir - 1] = '\0';
        if (cat(want, sizeof(want), io->Windir, "\\System32\\Drivers",
                NULL) && eq_i(dir, want)) {
            return 1;
        }
        if (io->Nt) {
            return (cat(want, sizeof(want), io->Windir, "\\system32",
                        NULL) && eq_i(dir, want)) ||
                   (cat(want, sizeof(want), io->Windir, L_MARK_LOGDIR,
                        NULL) && eq_i(dir, want));
        }
        return cat(want, sizeof(want), io->Windir, "\\SYSTEM", NULL) &&
               eq_i(dir, want);
    case LEFT_FFILE:
        if (!cat(dir, sizeof(dir), it->Path, NULL, NULL)) {
            return 0;
        }
        b = base_of(dir);
        if (b == dir || inst_left_never_file(b) || !plain_name(b)) {
            return 0;
        }
        dir[b - dir - 1] = '\0';
        if (!owned_dir(io, dir)) {
            return 0;
        }
        return ffile_ok(io, dir, b);
    case LEFT_DIR:
        return (io->Nt && cat(want, sizeof(want), io->Windir,
                              L_MARK_LOGDIR, NULL) &&
                eq_i(it->Path, want)) ||
               owned_dir(io, it->Path);
    case LEFT_VALUE:
        return eq_i(it->Path, L_USB_KEY);
    case LEFT_ARP:
        return eq_i(it->Path, L_ARP_KEY);
    case LEFT_RECVAL:
    case LEFT_RECROOT:
        return eq_i(it->Path, L_REC_KEY);
    case LEFT_RECKEY:
        return starts_i(it->Path, L_REC_KEY "\\");
    default:
        return 0;
    }
}

/* 1 when nothing registered still loads the image path, read now: on the
 * NT family its service's key reads gone, or present and marked for
 * deletion (DeleteFlag 1); on 98 SE and ME the static VxD's key reads gone
 * for XHCIPFW's VxD. Any other answer keeps the image. A file of no
 * service's (the mark service's log), and on 98 SE and ME a WDM image,
 * which the system loads by a device's driver key that this file never
 * changes, has none to wait for. */
static int image_free(L_RUN *x, const char *path)
{
    const LEFT_IO *io = x->Io;
    const char *b = base_of(path);
    char key[LEFT_PATH];
    size_t i;
    int r;

    if (!io->Nt) {
        if (eq_i(b, "XHCIPFW.VXD") || eq_i(b, "XHCIPFW.TMP")) {
            return io->Key(io->Ctx, L_VXD_KEY) == X98_ABSENT;
        }
        return 1;
    }
    for (i = 0; i < L_IMG_COUNT; i++) {
        if (eq_i(b, lImg[i].File)) {
            break;
        }
    }
    if (i == L_IMG_COUNT) {
        return 1;
    }
    /* the filter's images also wait for every PCI root bus, read now,
     * whatever their service's key reads */
    if (!cat(key, sizeof(key), L_SVC_ROOT, lImg[i].Svc, NULL) ||
        rootbus_names(io, lImg[i].Svc) != X98_ABSENT) {
        return 0;
    }
    r = io->Key(io->Ctx, key);
    if (r == X98_ABSENT) {
        return 1;
    }
    if (r != X98_PRESENT) {
        return 0;
    }
    return io->Value(io->Ctx, key, "DeleteFlag", lText, sizeof(lText)) ==
               X98_PRESENT && eq_i(lText, "1");
}

/* 1 when the complete list of dir, read again now, names no file of the
 * folder that this run would remove (its own name aside) which is not read
 * gone: a list that gained an entry since the plan, or names a file put
 * back, is kept, so that the next run finds that file by it. */
static int list_clear(const LEFT_IO *io, const char *dir)
{
    char path[LEFT_PATH];
    char nm[LEFT_NAME + 2];
    const char *s;

    if (!read_list(io, dir, NULL)) {
        return 0;
    }
    s = lInfText;
    while (*s != '\0') {
        const char *e = strchr(s, '\n');
        size_t len = e != NULL ? (size_t)(e - s) : strlen(s);

        if (len > 0 && s[len - 1] == '\r') {
            len--;
        }
        if (len > 0 && s[0] != '#') {
            if (len >= sizeof(nm)) {
                return 0;
            }
            memcpy(nm, s, len);
            nm[len] = '\0';
            if (strcmp(nm, "END") != 0 && !eq_i(nm, L_LIST_FILE) &&
                list_name_ok(nm) &&
                (!cat(path, sizeof(path), dir, "\\", nm) ||
                 io->File(io->Ctx, path) != X98_ABSENT)) {
                return 0;
            }
        }
        if (e == NULL) {
            break;
        }
        s = e + 1;
    }
    return 1;
}

/* An INF or .PNF of xHCI98's folders, read now before it goes: an INF
 * only while its text reads xHCI98's; a .PNF only while its INF does, or
 * once this run removed that INF after reading it so. */
static int ffile_inf_ok(L_RUN *x, const char *path)
{
    /* 1 xHCI98's; 0 not shown to be; -1 its INF could not be read. */
    char inf[LEFT_PATH];
    int r;
    int k;

    if (!ends_i(path, ".inf") && !ends_i(path, ".pnf")) {
        return 1;
    }
    if (!sibling(path, "inf", inf, sizeof(inf))) {
        return 0;
    }
    r = finf_read(x->Io, inf);
    if (r == L_FINF_OURS) {
        return 1;
    }
    if (r == L_FINF_UNREAD) {
        return -1;
    }
    if (r == L_FINF_GONE && ends_i(path, ".pnf")) {
        for (k = 0; k < x->InfOkN; k++) {
            if (eq_i(x->InfOk[k], inf)) {
                return 1;
            }
        }
    }
    return 0;
}

/* 1 when the folder a record value names (its text in lText) reads gone
 * now, or the value names none; present, unreadable or too long: 0. */
static int rec_dir_gone(const LEFT_IO *io)
{
    char d[LEFT_PATH];

    if (!cat(d, sizeof(d), lText, NULL, NULL)) {
        return 0;
    }
    trim_slash(d);
    return d[0] == '\0' || io->File(io->Ctx, d) == X98_ABSENT;
}

static void run_item(L_RUN *x, LEFT_ITEM *it)
{
    const LEFT_IO *io = x->Io;
    char path[LEFT_PATH];
    int r;

    if (!item_ok(io, it)) {
        kept(x, "not an item of the known list: ", it->Path);
        if (it->Kind == LEFT_FFILE) {
            x->FolderFailed = 1;
        } else if (it->Kind == LEFT_FILE) {
            x->FileFailed = 1;
        }
        return;
    }
    switch (it->Kind) {
    case LEFT_RUN: {
        /* The approval holds no command: it goes once no Run value of
         * that name is left (the Run value's item runs first). */
        int approval = eq_i(it->Path, L_APPROVED);
        /* The Run value by its name, as before; a copy by its key. */
        const char *what = eq_i(it->Path, L_RUN_KEY) ? it->Name : it->Path;

        r = io->Value(io->Ctx, it->Path, it->Name, lText, sizeof(lText));
        if (r == X98_ABSENT) {
            it->Done = LEFT_GONE;
        } else if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", what);
        } else if (approval ?
                   io->Value(io->Ctx, L_RUN_KEY, L_RUN_NAME, lText,
                             sizeof(lText)) != X98_ABSENT :
                   inst_x98_run_is_ours(lText) || !xhci_tree_value(lText)) {
            kept(x, approval ? "its Run value is still there: "
                             : "not xHCI98's Tree: ", what);
        } else if (!io->DelValue(io->Ctx, it->Path, it->Name) ||
                   io->Value(io->Ctx, it->Path, it->Name, lText,
                             sizeof(lText)) != X98_ABSENT) {
            failed(x, "Run value ", what);
        } else {
            it->Done = LEFT_GONE;
            removed(x, "Run value ", what);
        }
        break;
    }

    case LEFT_RUNOFF:
        /* msconfig's copy: a key of values only (key, item, hkey,
         * command, inimapping, the date it was turned off); DelKey
         * refuses one with a subkey. */
        r = io->Key(io->Ctx, it->Path);
        if (r == X98_ABSENT) {
            it->Done = LEFT_GONE;
        } else if (r != X98_PRESENT ||
                   (r = io->Value(io->Ctx, it->Path, L_OFF_CMD, lText,
                                  sizeof(lText))) == X98_UNREADABLE) {
            kept_unread(x, "not read: ", it->Path);
        } else if (r != X98_PRESENT || inst_x98_run_is_ours(lText) ||
                   !xhci_tree_value(lText)) {
            kept(x, "not xHCI98's Tree: ", it->Path);
        } else if (!io->DelKey(io->Ctx, it->Path) ||
                   io->Key(io->Ctx, it->Path) != X98_ABSENT) {
            failed(x, "turned-off Run value ", it->Path);
        } else {
            it->Done = LEFT_GONE;
            removed(x, "turned-off Run value ", it->Path);
        }
        break;

    case LEFT_DEVPATH: {
        char out[L_TEXT];
        char want[LEFT_PATH];
        const char *s;
        size_t n = 0;
        int found = 0;
        int over = 0;

        if (io->Nt || io->SetValue == NULL) {
            kept(x, "not on this system: ", it->Path);
            break;
        }
        r = io->Value(io->Ctx, L_DEV_KEY, L_DEV_NAME, lText, sizeof(lText));
        if (r != X98_PRESENT) {
            if (r == X98_ABSENT) {
                it->Done = LEFT_GONE;
            } else {
                kept_unread(x, "DevicePath not read: ", it->Path);
            }
            break;
        }
        cat(want, sizeof(want), it->Path, NULL, NULL);
        trim_slash(want);
        out[0] = '\0';
        s = lText;
        while (*s != '\0') {
            const char *e = strchr(s, ';');
            size_t len = e != NULL ? (size_t)(e - s) : strlen(s);
            char ent[LEFT_PATH];
            int drop = 0;

            if (len > 0 && len < sizeof(ent)) {
                memcpy(ent, s, len);
                ent[len] = '\0';
                trim_slash(ent);
                drop = eq_i(ent, want);
            }
            if (drop) {
                found = 1;
            } else if (len > 0) {
                if (n + len + 2 > sizeof(out)) {
                    over = 1;
                } else {
                    if (n != 0) {
                        out[n++] = ';';
                    }
                    memcpy(out + n, s, len);
                    n += len;
                    out[n] = '\0';
                }
            }
            if (e == NULL) {
                break;
            }
            s = e + 1;
        }
        if (!found) {
            it->Done = LEFT_GONE;
            break;
        }
        if (over) {
            failed(x, "search path entry (the list is too long to rewrite) ",
                   it->Path);
            break;
        }
        if (!io->SetValue(io->Ctx, L_DEV_KEY, L_DEV_NAME, out) ||
            io->Value(io->Ctx, L_DEV_KEY, L_DEV_NAME, lText,
                      sizeof(lText)) != X98_PRESENT ||
            strcmp(lText, out) != 0) {
            failed(x, "search path entry ", it->Path);
            if (x->DevFailedN < 8) {
                cat(x->DevFailed[x->DevFailedN++], LEFT_PATH, it->Path,
                    NULL, NULL);
            }
        } else {
            it->Done = LEFT_GONE;
            removed(x, "search path entry ", it->Path);
        }
        break;
    }

    case LEFT_CDDB_KEY:
        r = io->Key(io->Ctx, it->Path);
        if (r == X98_ABSENT) {
            it->Done = LEFT_GONE;
            break;
        }
        if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", it->Path);
            break;
        }
        r = io->Value(io->Ctx, it->Path, "Service", lText, sizeof(lText));
        if (r == X98_ABSENT) {
            kept(x, "no longer names xHCI98's service: ", it->Path);
        } else if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", it->Path);
        } else if (!inst_left_is_service(lText) ||
                   !(eq_i(lText, "xhci98") || eq_i(lText, "xhciuas") ||
                     eq_i(lText, "xhcicm") || eq_i(lText, "xhcihlpr") ||
                     eq_i(lText, "xhcimsi") || eq_i(lText, "xhcinet")) ||
                   inst_left_never_key(it->Path)) {
            kept(x, "not xHCI98's service: ", it->Path);
        } else if (!io->DelKey(io->Ctx, it->Path) ||
                   io->Key(io->Ctx, it->Path) != X98_ABSENT) {
            failed(x, "critical device entry ", it->Path);
        } else {
            it->Done = LEFT_GONE;
            removed(x, "critical device entry ", it->Path);
        }
        break;

    case LEFT_CDDB_FILT: {
        char out[L_TEXT];
        const char *s;
        size_t n = 0;
        int over = 0;

        if (io->SetList == NULL || inst_left_never_key(it->Path) ||
            !(eq_i(it->Name, "LowerFilters") ||
              eq_i(it->Name, "UpperFilters"))) {
            kept(x, "filter list: ", it->Path);
            break;
        }
        r = io->Value(io->Ctx, it->Path, it->Name, lText, sizeof(lText));
        if (r != X98_PRESENT) {
            if (r == X98_ABSENT) {
                it->Done = LEFT_GONE;
            } else {
                kept_unread(x, "filter list not read: ", it->Path);
            }
            break;
        }
        out[0] = '\0';
        s = lText;
        while (*s != '\0') {
            const char *e = strchr(s, '\n');
            size_t len = e != NULL ? (size_t)(e - s) : strlen(s);

            if (len > 0 && s[len - 1] == '\r') {
                len--;
            }
            if (len > 0 && !(len == 6 && starts_i(s, "xhcicm"))) {
                if (n + len + 2 > sizeof(out)) {
                    over = 1;
                } else {
                    memcpy(out + n, s, len);
                    n += len;
                    out[n++] = '\n';
                    out[n] = '\0';
                }
            }
            if (e == NULL) {
                break;
            }
            s = e + 1;
        }
        if (!list_has(lText, "xhcicm")) {
            it->Done = LEFT_GONE;
            break;
        }
        if (over) {
            failed(x, "filter list (too long to rewrite) ", it->Path);
            break;
        }
        r = io->SetList(io->Ctx, it->Path, it->Name, out);
        if (!r) {
            failed(x, "filter list ", it->Path);
        } else {
            r = io->Value(io->Ctx, it->Path, it->Name, lText,
                          sizeof(lText));
            if (!((r == X98_PRESENT && strcmp(lText, out) == 0) ||
                  (r == X98_ABSENT && out[0] == '\0'))) {
                failed(x, "filter list ", it->Path);
            } else {
                it->Done = LEFT_GONE;
                removed(x, "xhcicm from the filter list of ", it->Path);
            }
        }
        break;
    }

    case LEFT_INF:
        if (inst_left_never_file(it->Name) ||
            !cat(path, sizeof(path), it->Path, "\\", it->Name)) {
            kept(x, "a name never removed, or too long: ", it->Name);
            break;
        }
        r = io->Text(io->Ctx, path, lInfText, sizeof(lInfText));
        if (r == X98_ABSENT) {
            it->Done = LEFT_GONE;
        } else if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", path);
        } else if (!inf_is_ours(lInfText) || io->InfInUse == NULL) {
            kept(x, "not xHCI98's or in use: ", path);
        } else if ((r = io->InfInUse(io->Ctx, it->Name)) != 0) {
            if (r == X98_UNREADABLE) {
                kept_unread(x, "whether a device uses it not read: ", path);
            } else {
                kept(x, "not xHCI98's or in use: ", path);
            }
        } else if (!io->DelInf(io->Ctx, it->Path, it->Name) ||
                   io->File(io->Ctx, path) != X98_ABSENT) {
            failed(x, "INF ", path);
        } else {
            it->Done = LEFT_GONE;
            removed(x, "INF ", path);
        }
        break;

    case LEFT_SVC:
        if (!inst_left_is_service(it->Name)) {
            kept(x, "not xHCI98's service: ", it->Name);
        } else if (rootbus_names(io, it->Name) != X98_ABSENT) {
            kept_unread(x, "a PCI root bus names it, may, or was not read: ",
                 it->Path);
        } else {
            run_key_item(x, it, "service ");
        }
        break;

    case LEFT_VXDKEY:
        run_key_item(x, it, "static VxD ");
        break;

    case LEFT_FILE:
    case LEFT_FFILE:
        if (it->Kind == LEFT_FILE ? !known_file(it->Path)
                                  : inst_left_never_file(it->Path)) {
            kept(x, "not on the known list: ", it->Path);
            break;
        }
        if (it->Kind == LEFT_FFILE && devpath_blocks(x, it->Path, 0)) {
            kept_unread(x, "its folder is on DevicePath, or that could not be "
                 "read: ", it->Path);
            x->FolderFailed = 1;
            break;
        }
        if (it->Kind == LEFT_FFILE && eq_i(base_of(it->Path), L_LIST_FILE) &&
            x->FolderFailed) {
            kept(x, "a file it names is still there: ", it->Path);
            break;
        }
        r = io->File(io->Ctx, it->Path);
        if (r == X98_ABSENT) {
            it->Done = LEFT_GONE;
            break;
        }
        if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", it->Path);
            x->FileFailed = 1;
            if (it->Kind == LEFT_FFILE) {
                x->FolderFailed = 1;
            }
            break;
        }
        if (it->Kind == LEFT_FILE && !image_free(x, it->Path)) {
            kept_unread(x, "its service or VxD is still registered, or that was "
                 "not read: ", it->Path);
            x->FileFailed = 1;
            break;
        }
        if (it->Kind == LEFT_FFILE && (r = ffile_tool_ok(io, it->Path)) != 1) {
            if (r == X98_UNREADABLE) {
                kept_unread(x, "its ownership could not be read: ", it->Path);
            } else {
                kept(x, "not shown to be xHCI98's file: ", it->Path);
            }
            x->FolderFailed = 1;
            break;
        }
        if (it->Kind == LEFT_FFILE && (r = ffile_inf_ok(x, it->Path)) != 1) {
            if (r < 0) {
                kept_unread(x, "its INF not read: ", it->Path);
            } else {
                kept(x, "not shown to be xHCI98's INF: ", it->Path);
            }
            x->FileFailed = 1;
            x->FolderFailed = 1;
            break;
        }
        if (it->Kind == LEFT_FFILE) {
            char d[LEFT_PATH];
            const char *b;

            if (!cat(d, sizeof(d), it->Path, NULL, NULL)) {
                kept(x, "too long: ", it->Path);
                x->FolderFailed = 1;
                break;
            }
            b = base_of(d);
            if (eq_i(b, L_LIST_FILE)) {
                d[b - d - 1] = '\0';
                if (!list_clear(io, d)) {
                    kept_unread(x, "a file it names is still there, or was not "
                         "read: ", it->Path);
                    x->FolderFailed = 1;
                    break;
                }
            }
        }
        r = io->DelFile(io->Ctx, it->Path);
        if (r == LEFT_PENDING) {
            it->Done = LEFT_PENDING;
            x->R->Pending++;
            x->FileFailed = 1;
            if (it->Kind == LEFT_FFILE) {
                x->FolderFailed = 1;
            }
            log_line(io, "xhci98: deleted at the restart: ", it->Path,
                     NULL);
        } else if (r != LEFT_GONE ||
                   io->File(io->Ctx, it->Path) != X98_ABSENT) {
            failed(x, "file ", it->Path);
            x->FileFailed = 1;
            if (it->Kind == LEFT_FFILE) {
                x->FolderFailed = 1;
            }
        } else {
            it->Done = LEFT_GONE;
            removed(x, "file ", it->Path);
            if (it->Kind == LEFT_FFILE && ends_i(it->Path, ".inf") &&
                x->InfOkN < LEFT_MAX) {
                cat(x->InfOk[x->InfOkN++], LEFT_PATH, it->Path, NULL, NULL);
            }
        }
        break;

    case LEFT_DIR:
        if (devpath_blocks(x, it->Path, 1)) {
            kept_unread(x, "on DevicePath, or it could not be read: ", it->Path);
            x->FolderFailed = 1;
            break;
        }
        r = io->File(io->Ctx, it->Path);
        if (r == X98_ABSENT) {
            it->Done = LEFT_GONE;
        } else if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", it->Path);
        } else if (io->DelDir(io->Ctx, it->Path) &&
                   io->File(io->Ctx, it->Path) == X98_ABSENT) {
            it->Done = LEFT_GONE;
            removed(x, "folder ", it->Path);
        } else {
            kept(x, "it holds other files: ", it->Path);
            if (!has_i(it->Path, "\\LogFiles\\")) {
                x->FolderFailed = 1;
            }
        }
        break;

    case LEFT_VALUE:
        if (!inst_left_is_setting(it->Name) ||
            !eq_i(it->Path, L_USB_KEY) || has_i(it->Path, "silentclasses")) {
            kept(x, "not one of xHCI98's settings: ", it->Name);
        } else {
            r = io->Value(io->Ctx, it->Path, it->Name, lText,
                          sizeof(lText));
            if (r == X98_ABSENT) {
                it->Done = LEFT_GONE;
            } else if (r != X98_PRESENT) {
                kept_unread(x, "not read: ", it->Name);
            } else {
                log_line(io, "xhci98: setting ", it->Name, NULL);
                log_line(io, "xhci98:   was set to ", lText, NULL);
                if (!io->DelValue(io->Ctx, it->Path, it->Name) ||
                    io->Value(io->Ctx, it->Path, it->Name, lText,
                              sizeof(lText)) != X98_ABSENT) {
                    failed(x, "setting ", it->Name);
                } else {
                    it->Done = LEFT_GONE;
                    removed(x, "setting ", it->Name);
                }
            }
        }
        break;

    case LEFT_ARP:
        r = io->Value(io->Ctx, it->Path, "DisplayName", lText,
                      sizeof(lText));
        if (io->Key(io->Ctx, it->Path) == X98_ABSENT) {
            it->Done = LEFT_GONE;
        } else if (io->Key(io->Ctx, it->Path) != X98_PRESENT) {
            kept_unread(x, "not read: ", it->Path);
        } else if (r != X98_PRESENT && r != X98_ABSENT) {
            kept_unread(x, "not read: ", it->Path);
        } else if (r != X98_PRESENT || !starts_i(lText, "xHCI98") ||
                   !eq_i(it->Path, L_ARP_KEY)) {
            kept(x, "not xHCI98's: ", it->Path);
        } else if (!io->DelKey(io->Ctx, it->Path) ||
                   io->Key(io->Ctx, it->Path) != X98_ABSENT) {
            failed(x, "uninstall entry ", it->Path);
        } else {
            it->Done = LEFT_GONE;
            removed(x, "uninstall entry ", it->Path);
        }
        break;

    case LEFT_RECVAL:
        if (!in_table(lRecVal, L_RECVAL_COUNT, it->Name) ||
            !eq_i(it->Path, L_REC_KEY)) {
            kept(x, "not xHCI98's record value: ", it->Name);
        } else if ((eq_i(it->Name, "InstallDir") ||
                    eq_i(it->Name, "MoveFrom")) && x->FolderFailed) {
            kept(x, "its folder is still there: ", it->Name);
        } else {
            r = io->Value(io->Ctx, it->Path, it->Name, lText,
                          sizeof(lText));
            if (r == X98_ABSENT) {
                it->Done = LEFT_GONE;
            } else if (r != X98_PRESENT) {
                kept_unread(x, "not read: ", it->Name);
            } else if ((eq_i(it->Name, "InstallDir") ||
                        eq_i(it->Name, "MoveFrom")) && !rec_dir_gone(io)) {
                /* the folder it names, read now: one the plan could not
                 * read, or that is back, keeps the value that finds it */
                kept_unread(x, "the folder it names is there, or was not read: ",
                     it->Name);
            } else if (!io->DelValue(io->Ctx, it->Path, it->Name) ||
                       io->Value(io->Ctx, it->Path, it->Name, lText,
                                 sizeof(lText)) != X98_ABSENT) {
                failed(x, "record value ", it->Name);
            } else {
                it->Done = LEFT_GONE;
                removed(x, "record value ", it->Name);
            }
        }
        break;

    case LEFT_RECKEY: {
        const char *b = base_of(it->Path);
        size_t n = strlen(L_REC_KEY);

        if (!in_table(lRecKey, L_RECKEY_COUNT, b) ||
            !starts_i(it->Path, L_REC_KEY "\\") ||
            strlen(it->Path) != n + 1 + strlen(b) ||
            inst_left_never_key(it->Path)) {
            kept(x, "not xHCI98's record: ", it->Path);
        } else if (eq_i(b, "Placed9x") &&
                   (x->FileFailed || !placed_clear(io))) {
            kept(x, "a file it records is still there: ", it->Path);
        } else if ((r = io->Key(io->Ctx, it->Path)) == X98_ABSENT) {
            it->Done = LEFT_GONE;
        } else if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", it->Path);
        } else if (!io->DelKey(io->Ctx, it->Path) ||
                   io->Key(io->Ctx, it->Path) != X98_ABSENT) {
            failed(x, "record key ", it->Path);
        } else {
            it->Done = LEFT_GONE;
            removed(x, "record key ", it->Path);
        }
        break;
    }

    case LEFT_RECROOT: {
        char nm[LEFT_SUBKEY_CHARS];
        int v;
        int k;

        r = io->Key(io->Ctx, it->Path);
        v = io->ValueName(io->Ctx, it->Path, 0, nm, sizeof(nm));
        k = io->Subkey(io->Ctx, it->Path, 0, nm, sizeof(nm));
        if (!eq_i(it->Path, L_REC_KEY) || inst_left_never_key(it->Path) ||
            x->FolderFailed) {
            kept(x, "a folder is still there: ", it->Path);
        } else if (r == X98_ABSENT) {
            it->Done = LEFT_GONE;
        } else if (r != X98_PRESENT) {
            kept_unread(x, "not read: ", it->Path);
        } else if (v == X98_ABSENT && k == X98_ABSENT) {
            if (!io->DelKey(io->Ctx, it->Path) ||
                io->Key(io->Ctx, it->Path) != X98_ABSENT) {
                failed(x, "record ", it->Path);
            } else {
                it->Done = LEFT_GONE;
                removed(x, "record ", it->Path);
            }
        } else {
            kept(x, "it holds records that are not xHCI98's: ", it->Path);
        }
        break;
    }

    default:
        break;
    }
}

void inst_left_run(const LEFT_IO *io, LEFT_PLAN *plan, int listOnly,
                   LEFT_RESULT *r)
{
    static L_RUN x;
    unsigned long i;

    memset(r, 0, sizeof(*r));
    memset(&x, 0, sizeof(x));
    x.Io = io;
    x.R = r;
    x.ListOnly = listOnly;
    if (plan->Full) {
        log_line(io, "xhci98: nothing removed: the list is incomplete",
                 NULL, NULL);
        return;
    }
    for (i = 0; i < plan->Count; i++) {
        LEFT_ITEM *it = &plan->Item[i];

        if (listOnly) {
            log_line(io, "xhci98: would remove ", it->Path, NULL);
            if (it->Name[0] != '\0') {
                log_line(io, "xhci98:   its name: ", it->Name, NULL);
            }
            continue;
        }
        run_item(&x, it);
    }
}
