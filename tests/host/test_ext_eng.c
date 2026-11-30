/* Setup's external update and function-removal routes under fixture IO. */
#include "rdcu_nodialog.h"
#include "ext_route_fixture.h"
#include "../installer/rdcu_inst_cls.h"
#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcu_inst_jrn.h"
#include "../installer/rdcu_inst_nusb.h"
#include "../installer/rdcu_inst_ntw.h"
#include "../installer/rdcu_inst_wwdm.h"
#include "../installer/rdcu_inst_wwdmw.h"
#include "../installer/rdcu_inst_parts.h"
#include "../installer/rdcu_inst_pdr.h"
#include "../installer/rdcu_inst_vid.h"
#include "../installer/rdcu_inst_stk.h"
#include "../include/rdcu_version.h"
#include "pinned_uas_inf.h"
#include "pinned_fd_cert.h"
#include "pinned_uas_release.h"

#define KEY_QUERY_VALUE 1
#define INFINFO_INF_NAME_IS_ABSOLUTE 2
#define WINAPI
typedef const void *LPCVOID;
typedef void *PVOID;
typedef DWORD *PDWORD;
typedef int (*FARPROC)(void);
#include "ext_eng_types.h"

#define KEY_READ 0x00020019UL
#define KEY_QUERY_VALUE 1
#define ERROR_NO_MORE_ITEMS 259
#define REG_EXPAND_SZ 2
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define INST_REG_CV "CurrentVersion"
#define SPOST_PATH 1
#define SP_COPY_REPLACEONLY 2
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_DELAY_UNTIL_REBOOT 4
#define ERROR_INVALID_FUNCTION 1
#define ERROR_INVALID_DATA 13
#define ERROR_FILE_EXISTS 80
#define ERROR_FILE_INVALID 1006
#define PK_FILE 1
#define FN_RETIRED_LIST "RDCURET.LST"
#define PAD_PENDING INST_DIR_KEY "\\Class\\GamepadRestart"
#define PAD_STATE INST_DIR_KEY "\\Class\\GamepadApplied"
#define TRUST_STATE INST_DIR_KEY "\\Class\\FunctionDriverTrust"
#define REG_OPTION_NON_VOLATILE 0
#define REG_OPTION_VOLATILE 1
#define DIGCF_PRESENT 2
#define INST_DI_ENUMSINGLEINF 0x00010000UL
#define INST_FLAGSEX_INSTALLEDDRIVER 0x04000000UL
#define INST_SPDIT_COMPATDRIVER 2
#define INST_DIF_SELECTBESTCOMPATDRV 0x17
#define DIF_INSTALLDEVICE 2
#define DI_FORCECOPY 0x20000000UL
#define DI_NOFILECOPY 0x00800000UL
#define DI_NOVCP 8
#define DI_NEEDRESTART 0x80
#define DI_NEEDREBOOT 0x100
#define SP_COPY_REPLACEONLY 2
#define INST_TRUST_FD (-1)
#define OTH_SYSTEM_STORE_LM 0x20000UL
#define OTH_ENCODING 0x10001UL
#define OTH_ADD_NEW 1UL
#define OTH_SHA1_PROP 3UL
#define OTH_E_EXISTS 0x80092005UL
#define OTH_E_NOT_FOUND 0x80092004UL
#define WINAPI
typedef HANDLE HMODULE;
typedef BOOL (*PFN_CERTFREECTX)(const void *);
typedef struct { DWORD Size; BYTE *Data; } OTHBLOB;
#define OTH_STORE_PROV_SYSTEM_A ((const char *)9)
#define SC_MANAGER_CONNECT 1
#define SERVICE_QUERY_STATUS 4
#define DELETE 0x10000UL
#define SERVICE_KERNEL_DRIVER 1
#define SERVICE_STOPPED 1
#define SERVICE_RUNNING 4
#define ERROR_SERVICE_DOES_NOT_EXIST 1060
#define ERROR_SERVICE_MARKED_FOR_DELETE 1072
typedef HANDLE SC_HANDLE;
typedef HANDLE HDEVINFO;
typedef char *PSTR;
typedef struct { DWORD cbSize; } SP_DEVINFO_DATA;
typedef struct { DWORD cbSize, Flags, FlagsEx; char DriverPath[260]; } SP_DEVINSTALL_PARAMS_A;
typedef struct { DWORD cbSize; } SP_DRVINFO_DATA_W;
typedef DWORD DI_FUNCTION;
#define DIGCF_ALLCLASSES 4
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_CALL_NOT_IMPLEMENTED 120

static void fixture_setup_marker(void) {}
static BOOL fixture_get_di(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DEVINSTALL_PARAMS_A *ip);
static BOOL fixture_call_ci(DI_FUNCTION code, HDEVINFO set, SP_DEVINFO_DATA *data);
static int find_in_set(HDEVINFO set, const char *id, SP_DEVINFO_DATA *data);
static HDEVINFO fixture_devices(const void *g, const char *e, HWND w, DWORD f)
{ (void)g; (void)e; (void)w; (void)f; return (HDEVINFO)1; }
static void fixture_destroy(HDEVINFO set) { (void)set; }
typedef struct {
    DWORD dwServiceType, dwCurrentState;
} SERVICE_STATUS;
#define out stage_log
#define logonly stage_log
#define logonly stage_log

typedef BOOL (*PFN_MOVEEX)(const char *, const char *, DWORD);
static struct {
    void *SetupApi;
    int (*CopyOem)(const char *, const char *, DWORD, DWORD, char *, DWORD,
                   DWORD *, char **);
    int (*UninstallOem)(const char *, DWORD, void *);
    int (*UpdateDriver)(HWND, const char *, const char *, DWORD, BOOL *);
    DWORD (*Locate)(DWORD *, char *, DWORD);
    DWORD (*Reenum)(DWORD, DWORD);
    DWORD (*Property)(DWORD, DWORD, DWORD *, char *, DWORD *, DWORD);
    void (*SetCiParams)(void), (*SetRegProp)(void);
    BOOL (*CallCi)(DI_FUNCTION, HDEVINFO, SP_DEVINFO_DATA *);
    BOOL (*GetDiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_DEVINSTALL_PARAMS_A *);
    int (*EnumInfo)(void), (*GetInstanceId)(void);
    HDEVINFO (*GetClassDevs)(const void *, const char *, HWND, DWORD);
    void (*Destroy)(HDEVINFO);
    int (*StoreLocation)(const char *, void *, const char *, char *, DWORD, DWORD *);
} api;
static struct {
    BOOL (*Build)(HDEVINFO, SP_DEVINFO_DATA *, DWORD);
    BOOL (*Destroy)(HDEVINFO, SP_DEVINFO_DATA *, DWORD);
    BOOL (*SetDi)(HDEVINFO, SP_DEVINFO_DATA *, SP_DEVINSTALL_PARAMS_A *);
    BOOL (*GetSelW)(HDEVINFO, SP_DEVINFO_DATA *, SP_DRVINFO_DATA_W *);
    BOOL (*DiInstall)(HWND, HDEVINFO, SP_DEVINFO_DATA *, SP_DRVINFO_DATA_W *, DWORD, BOOL *);
} s98dev;
static struct { HWND Owner; } front;
static OTHSET oth[INST_SET_COUNT];
static INST_ENV envNow;
static INST_OPTS opts;
static INST_FN_STATE fnChoice;
static int othRead = 1, fnReady = 1, othKeepFull, othRecBroken;
static int othSys, progNextKind, choiceTest, storHere, storHalf, storUsb20u;
static int usbInclude, fitLimited, fnUasOwn, staged9x;
static char stagedFolder[INST_PATH_CHARS];
static const char *othPairWhy;
static int storSt[INST_STOR_COUNT];
static int fnHad[INST_FN_COUNT], fnServed[INST_FN_COUNT], fnMissing[INST_FN_COUNT];
static int osKind = INST_OS_FULL, uasInclude, carriesUas;
static int infTrap[INST_INF_COUNT];
static int fnRecoveryBlocked[INST_FN_COUNT];
static int vidStaged, vidRead, vidWay, vidCarried;
static int clsPut[INST_CLS_COUNT + 2];
static int pendingRow, secondPending, pendingFails, holdCount, releaseCount;
#define INST_MY_ARCH envNow.Arch
#define INST_MY_NAME "RDCUINST.EXE"
#define INST_PE_MINE (envNow.Arch == INST_ARCH_AMD64 ? 0x8664UL : 0x014cUL)
#define XHCIINST_VERSION XHCI_VER_STR
#define INST_TBNET_WIRED 1
static int groupStale[INST_GROUPS], staleOwed[INST_GROUPS], catalogMarked, queueNt, uasQueued;
static int groupVerdict[INST_GROUPS], uasParentReady, uasImageKept, bridgeRuns;
static char root[INST_PATH_CHARS];
typedef struct {
    int Inf, Present, Action, Runs, Done, Refused, VersionState, RegOnly, Problem;
    INST_U32 Version[4];
    char Service[32], Id[32], Driver[32], Desc[64];
    int InfPathState;
    char InfPath[64];
} DEVREC;
static DEVREC devs[5];
static int devCount, haveCm, tbInclude, haveNet, netInclude, hlprStale, hlprOwed;
static int pkgFam, pkgSigned, pkgCmSigned;
static int scanOk, outQuiet, trapUnknown[INST_INF_COUNT], restageOk[INST_INF_COUNT];
static char trapOem[INST_INF_COUNT][INST_PATH_CHARS];
static int restagePending[INST_INF_COUNT], restageFixture, restageRecords;
static int restageWrites, restageBadCat, restageStoreUnread, restageInstalled;
static int tbStaged, netStaged, uasRefused, hlprState;
static char ehciPending[1024];
static DWORD ehciPendingSize;
static int ehciQueuedCount;
static char restageNew[INST_INF_COUNT][64], xhciStagedInf[64], cmStagedInf[64];
#define INST_SUOI_FORCEDELETE 1
static int unlocks, queue9x, realRecovery, residentFixture, renameEntry;
static int uasService, serviceRunning, frontPuts;
static int scanCalls, imageLocked, queueDeletes, serviceMarked, deferFails;
static char pendingDelete[INST_PATH_CHARS];
static char recoveryIntent[INST_PATH_CHARS + 144];
static int fnReleaseRow = -1;
static char srcDir[INST_PATH_CHARS] = "C:\\PKG";
static char *infText[INST_INF_COUNT], *netText;
static char infRel[INST_INF_COUNT][32];
static unsigned char pkgHave[INST_PKG_FILE_MAX];
static INST_U32 pkgVersion[4];
static INST_U32 uasVersion[4] = {0, 1, 0, 0};
static int helperPlaced[INST_INF_COUNT];
static char retiringValue[INST_PATH_CHARS + 144], placedHash[65];
static char selectedImageHash[65], previousImageHash[65], queuedFrom[INST_PATH_CHARS];
static int clsKeepOld, subRemoved, classRemoved, classStagingRefused, otherInf;
static char selectedPath[INST_PATH_CHARS], startedToken[9];
static int storBridgeOk, storFrontDone;
static char oldToolDir[INST_PATH_CHARS];
static INST_IDLIST fnMfrIds[INST_MFR_COUNT];
static int clsBase[INST_CLS_COUNT];
static char clsBy[INST_CLS_COUNT][64];
static int clsRead = 1;
static NUSB_RESULT nusbRes;
#define PK_SET 0
static int flagChanged, flagSteps, flagRestart, flagFailed, nusbHaveDriver;
static int stepsCapture;
static char stepsText[4096];
static int instWindow, instUnattended, ntwRan, ntwCalls;
static int infFailedRun[INST_INF_COUNT], storChosen, clsWay[INST_CLS_COUNT];
static char toolDir[INST_PATH_CHARS] = "C:\\RDC", pkgDir[INST_PATH_CHARS] = "C:\\PKG", uasStagedInf[64];
static const char *othDriver;
static char othDriverPath[INST_PATH_CHARS];
static OTHPKG pkgs[2];
static OTHREC ledger[2];
static int ledgerCount, stageCount, copies, withdrawAll;
static int completed[2], fnRemoved, fnBegan, fnRecovered, classOwned;
static LONG journalOpen, journalInfo, stagedOpen, journalDelete;
static LONG installDirStatus, transactionOpen, transactionQuery;
static DWORD transactionType;
static int failSetupCopy;
static const char *stageReadback;

static void stage_log(const char *fmt, ...)
{
    char text[4096];
    va_list args;

    /* The logging call can change the thread's last error. */
    if (failSetupCopy) {
        attrError = ERROR_SUCCESS;
    }
    va_start(args, fmt);
    vsprintf(text, fmt, args);
    va_end(args);
    if (stepsCapture && strlen(stepsText) + strlen(text) < sizeof(stepsText)) {
        strcat(stepsText, text);
    }
    fx_out(text);
}
static HKEY transactionHandle = (HKEY)&transactionOpen;
static int stagedRow;
static int releaseFixture, releaseCopyFailure, mediaPurges, mediaInventoryUnreadable;
static int devTruncated, lastScanOk, mediaDeletionBlocked;
static DWORD mediaScanSize;
static const char *padNtMpDriver, *padInfSection;
static const char *padImagePath;
static const char *applyImagePath, *monitorDriver;
static char applyQueuedNt[INST_PATH_CHARS], applyQueued9x[INST_PATH_CHARS * 2];
static int frontLocked, frontUndoFails, frontQueueFails, frontQueueRecovery, storageFixture;
static char frontQueued[130], frontOld[132], imageOldRecord[65];
static int videoFixture, videoBinds, videoStages;
static int mediaCopies[INST_FN_COUNT];
static char releaseSelection[INST_FN_COUNT][INST_PATH_CHARS + 144];
static const char releaseMedia[] = "C:\\LEGACY\\AABB1234";
static const char releaseList[] = "C:\\LEGACY\\AABB1234\\RDCUINST.LST";
static const char controllerList[] = "C:\\LEGACY\\AABB1235\\RDCUINST.LST";
static const struct {
    const char *Name;
    DWORD Attributes;
} releaseDirs[] = {
    { "AABB1234", FILE_ATTRIBUTE_DIRECTORY },
    { "AABB1235", FILE_ATTRIBUTE_DIRECTORY },
    { "AABB1236", FILE_ATTRIBUTE_DIRECTORY },
    { "EFAEE446", FILE_ATTRIBUTE_DIRECTORY },
    { "0CBFE02E", FILE_ATTRIBUTE_DIRECTORY },
    { "8DAF3924", FILE_ATTRIBUTE_DIRECTORY },
    { "2C600899", FILE_ATTRIBUTE_DIRECTORY },
    { "1BB14B62", FILE_ATTRIBUTE_DIRECTORY },
    { "06180254", FILE_ATTRIBUTE_DIRECTORY | 0x400UL },
    { "NOTATAGG", FILE_ATTRIBUTE_DIRECTORY }
};
static unsigned releaseDirIndex;
static int releaseFindFault;
static const char *mediaHashFault;
static char applyArchiveTag[9];
static HKEY transactionsHandle = (HKEY)&stagedRow;
static HKEY audioTokenHandle = (HKEY)&catalogMarked;
static HKEY selectionsHandle = (HKEY)&completed;
static const char *installDir;
static int txFixture, anchorWrites, intentWrites, selectionUnreadable;
static int uasRestageFixture, selectionWrites, pendingReadFault, pendingRename;
static int serviceKeyReadFault;
static HKEY uasServiceKey = (HKEY)&serviceKeyReadFault;
static char selection[FN_RECORD_CHARS], intent[FN_RECORD_CHARS];
static char oldRecord[65];
static DWORD journalValues, journalSubkeys;
static int stagedReads, journalQueries, journalCloses;
static HKEY journalHandle = (HKEY)&journalOpen;
static HKEY stagedHandle = (HKEY)&stagedOpen;
static char newHash[65], oldHash[65], devicePath[256];
static char sourcePath[64];
static int sourcePathWrites;
static const char chip[] = "serial/chip";
static const char sibling[] = "serial/sibling";
static const char rel[] = "serial/chip/w2k/driver.inf";
static const char keepRel[] = "serial/sibling/w2k/driver.inf";
static const char dir[] = "C:\\RDC\\EXTDRV";
static const char dst[] = "C:\\RDC\\EXTDRV\\serial\\chip\\w2k\\driver.inf";
static const char keepDst[] = "C:\\RDC\\EXTDRV\\serial\\sibling\\w2k\\driver.inf";
static const char folder[] = "C:\\RDC\\EXTDRV\\serial\\chip\\w2k";
static const char keepFolder[] = "C:\\RDC\\EXTDRV\\serial\\sibling\\w2k";
static char stageName[2][512], stageData[2][512];
static int inStore, storeRefuse, audioRetireReads;
static char tmpName[512];
static const char *shortToolDir;
static int shortToolCalls, failInfWrite, partialInfWrites;

static void join(char *to, size_t cap, const char *a, const char *b)
{
    char path[512];
    sprintf(path, "%s\\%s", a, b);
    inst_copy(to, path, cap);
}
static void other_path(char *to, size_t cap, const char *a, const char *b)
{
    char *p;
    join(to, cap, a, b);
    for (p = to; *p; p++) {
        if (*p == '/') { *p = '\\'; }
    }
}
static int other_hash_size(const char *path, char *hex, DWORD *size)
{
    return file_state(path) < 0 || (mediaHashFault != NULL && inst_eq(path, mediaHashFault)) ?
           -1 : fx_hash(path, size, hex);
}
static int other_hash(const char *path, char *hex)
{
    return other_hash_size(path, hex, NULL);
}
static char *read_file(const char *path, DWORD *n)
{
    DWORD size;
    return file_state(path) == 1 ? (char *)file_read(path, n != NULL ? n : &size) : NULL;
}
static int other_rec_load(int set, const char *p, const char *d, OTHREC **r, int *n)
{
    (void)set; (void)p; (void)d;
    *n = ledgerCount;
    *r = (OTHREC *)malloc(sizeof(ledger));
    memcpy(*r, ledger, sizeof(ledger));
    return 1;
}
static int other_rec_recover(const char *p, OTHREC *r, int n)
{ (void)p; (void)r; (void)n; return 1; }
static int other_rec_line(const char *p, char kind, const char *token,
                          const char *hash, const char *name)
{
    (void)p; (void)kind; (void)token; (void)hash; (void)name;
    return 1;
}
static void other_mkdirs(const char *path) { (void)path; }
static HANDLE CreateFileA(const char *p, DWORD a, DWORD b, void *c, DWORD d,
                           DWORD e, HANDLE f)
{
    (void)a; (void)b; (void)c; (void)e; (void)f;
    if (d == CREATE_NEW && file_state(p)) return INVALID_HANDLE_VALUE;
    strcpy(tmpName, p);
    return (HANDLE)1;
}
static int WriteFile(HANDLE h, const void *bytes, DWORD n, DWORD *put, void *o)
{
    char hex[65];
    (void)h; (void)o;
    if (failCopy) { return 0; }
    if (failInfWrite) {
        *put = n / 2;
        inst_sha256((const unsigned char *)bytes, *put, hex);
        fx_add(tmpName, hex)->size = *put;
        partialInfWrites++;
        return 0;
    }
    inst_sha256((const unsigned char *)bytes, n, hex);
    fx_add(tmpName, hex);
    *put = n;
    return 1;
}
static int FlushFileBuffers(HANDLE h) { (void)h; return 1; }
static int CloseHandle(HANDLE h) { (void)h; return 1; }
static int MoveFileA(const char *from, const char *to)
{
    FX_FILE *f = fx_file(from);
    if (f == NULL || !f->state || file_state(to)) { return 0; }
    {
        FX_FILE *dest = fx_add(to, f->sha);
        dest->bytes = f->bytes;
        dest->size = f->size;
    }
    f->state = 0;
    return 1;
}
static int replace_file(const char *from, const char *to, DWORD flags)
{
    if (queueNt) {
        if (flags == MOVEFILE_REPLACE_EXISTING) {
            return 0;
        }
        CHECK_EQ(flags, MOVEFILE_REPLACE_EXISTING | MOVEFILE_DELAY_UNTIL_REBOOT,
                 "loaded driver is queued with replacement at restart");
        inst_copy(queuedFrom, from, sizeof(queuedFrom));
        if (strstr(to, "rdcuehci.sys") != NULL) {
            ehciQueuedCount++;
        } else {
            inst_copy(applyQueuedNt, to, sizeof(applyQueuedNt));
        }
        return 1;
    }
    CHECK_EQ(flags, MOVEFILE_REPLACE_EXISTING, "atomic replacement is requested");
    if (badCopy) { return 0; }
    fx_delete(to);
    return MoveFileA(from, to);
}
static PFN_MOVEEX move_ex(void) { return &replace_file; }

static int helperRan, helperState;
static int stkCount, ehciInstalls, ehciLockFailed, stkRead;
static int stkActs[STK_TYPES], ehciRestagePlanned;
static STK_EHCI stkEhci;
static STK_CTRL stkCtrl[2];
static char stkId[2][32];
static int stepsCount, stale9xFailCount, stale9xRemoved, keyGoneFixed, stale9xMoreRun;
static int orphan_count(void) { return 0; }
static int stor_advice(void) { return 0; }
static void stor_advice_out(void) {}
static int ntmap_present(void) { return 1; }
static UN9X uasNodes[4], *un9x = uasNodes;
static int un9xCount, uasDisk;
static const char otherInfDir[] = "C:\\WIN\\INF\\OTHER";
static const char ownedUasInf[] = "Retro Driver Consortiumrdcuas.inf";
static int find9x, failPlacedDelete, unreadUasSelection;
static int delete_file(const char *path)
{
    if (imageLocked && inst_eq(path, "C:\\WIN\\System32\\drivers\\rdcuas.sys")) {
        return 0;
    }
    return fx_delete(path);
}
static int padPending, padPendingFault, padInstalls, padRename;
static char padReceiptId[INST_ID_CHARS], padReceipt[65];
static HKEY padReceiptKey = (HKEY)padReceipt;
static int certRead, certAdds, certMask, certOwned, certRemoves;
static int trustReadFault, receiptDeleteFault, receiptPruneFault;
static int certOpenError, certAddError, staleService;
static int receiptDeletes, trustDeletes;
static char padDriverPath[INST_PATH_CHARS];
static int padStageRefresh, padSelect, padBuild, padListDestroyed;

static void other_key(int set, char *key, size_t cap)
{
    char drivers[INST_PATH_CHARS];
    if (othDriver != NULL) {
        join(drivers, sizeof(drivers), INST_DIR_KEY "\\Class", "Drivers");
        join(key, cap, drivers, othDriver);
    } else if (set == INST_TRUST_FD) {
        inst_copy(key, TRUST_STATE, cap);
    } else {
        inst_copy(key, "Fixture", cap);
    }
}
static int other_key_text(int set, const char *value, char *buf, DWORD cap)
{ (void)set; inst_copy(buf, inst_eq(value, "Dir") ? dir : "fixture.rec", cap); return 1; }
static int other_pkg_index(const OTHSET *o, const char *id)
{
    int i;
    for (i = 0; i < o->PkgCount; i++) {
        if (inst_eq(o->Pkg[i].Id, id)) { return i; }
    }
    return -1;
}
static int other_staged_enum(int set, DWORD i, char *name, DWORD nc,
                             char *data, DWORD dc)
{
    (void)set;
    if (i >= (DWORD)stageCount) { return 0; }
    inst_copy(name, stageName[i], nc);
    inst_copy(data, stageData[i], dc);
    return 1;
}
static int reg_text(HKEY h, const char *key, const char *name, char *list,
                    DWORD cap, DWORD *type)
{
    (void)h;
    if (inst_eq(key, INST_PLACED9X_KEY) && inst_eq(name, "rdcuas.sys")) {
        *type = REG_SZ;
        inst_copy(list, placedHash, cap);
        return placedHash[0] != '\0';
    }
    if (inst_eq(name, "ImagePath")) {
        *type = REG_EXPAND_SZ;
        inst_copy(list, strstr(key, "rdcupad") != NULL ? padImagePath :
                  applyImagePath != NULL ? applyImagePath :
                  "System32\\Drivers\\rdcuas.sys", cap);
        return 1;
    }
    inst_copy(list, inst_eq(name, "SourcePath") ? sourcePath : devicePath, cap);
    return 1;
}
static unsigned refreshCalls;
static char refreshPending[6][64];
static const char *refreshBinding[6];
static const char *refreshOriginal;
static int refreshActive, refreshCancel, refreshHelperLost, refreshNoReadback;
static int refreshStoreOld;
static int legacyRefresh, legacyBinds, legacyUnstages;
static const char *refreshToken;
static unsigned refreshProofReads;
static char bindingKeys[6];
static HKEY refreshJournal = (HKEY)&refreshPending;

static LONG RegEnumValueA(HKEY key, DWORD index, char *name, DWORD *size,
                          DWORD *reserved, DWORD *type, BYTE *data, DWORD *bytes)
{
    int i;
    (void)reserved; (void)type; (void)data; (void)bytes;
    if (key != refreshJournal) {
        return ERROR_NO_MORE_ITEMS;
    }
    if (index == 0) {
        inst_copy(name, "Selection", *size);
        *size = 9;
        return ERROR_SUCCESS;
    }
    for (i = 1; i < 6; i++) {
        if (refreshPending[i][0] != '\0' && --index == 0) {
            sprintf(name, "InfRefresh:%d", i);
            *size = (DWORD)strlen(name);
            return ERROR_SUCCESS;
        }
    }
    return ERROR_NO_MORE_ITEMS;
}

static LONG RegDeleteValueA(HKEY key, const char *name)
{
    if (key == refreshJournal) {
        int i = atoi(name + sizeof("InfRefresh:") - 1);

        CHECK(inst_starts(name, "InfRefresh:") && i > 0 && i < 6,
              "clear only pending refresh values");
        refreshPending[i][0] = '\0';
        return ERROR_SUCCESS;
    }
    if (inst_eq(name, "rdcuas.sys")) {
        if (failPlacedDelete) {
            return ERROR_ACCESS_DENIED;
        }
        placedHash[0] = '\0';
        return ERROR_SUCCESS;
    }
    return ERROR_FILE_NOT_FOUND;
}

static const char *fnDriverKey;

static LONG RegOpenKeyExA(HKEY h, const char *key, DWORD z, DWORD access, HKEY *outKey)
{
    const char *leaf = strrchr(key, '\\');

    (void)z;
    (void)access;
    if (receiptPruneFault && certRemoves && inst_eq(key, INST_DIR_KEY "\\Class")) {
        return ERROR_ACCESS_DENIED;
    }
    if (refreshActive && leaf != NULL &&
        (inst_starts(key, INST_CLASS_ROOT_NT "\\") ||
         inst_starts(key, INST_CLASS_ROOT_9X "\\"))) {
        int i = atoi(leaf + 1);

        CHECK(i > 0 && i < 6, "open the instance's class driver key");
        *outKey = (HKEY)&bindingKeys[i];
        return ERROR_SUCCESS;
    }
    if (refreshActive && (access == KEY_QUERY_VALUE ||
                          access == (KEY_QUERY_VALUE | KEY_SET_VALUE)) &&
        inst_starts(key, INST_DIR_KEY "\\Class\\Drivers\\")) {
        *outKey = refreshJournal;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, INST_DIR_KEY "\\" INST_CLS_KEY_NAME)) {
        stagedReads++;
        *outKey = stagedHandle;
        return stagedOpen;
    }
    if (leaf != NULL && inst_eq(leaf, "\\Staged")) {
        if (uasRestageFixture) {
            char expected[INST_PATH_CHARS];

            sprintf(expected, INST_DIR_KEY "\\Class\\Drivers\\rdcuas\\Transactions\\%.8s\\Staged",
                    oldHash);
            CHECK(inst_eq(key, expected), "UAS reads Staged under the retained hash token");
            if (!inst_eq(key, expected)) {
                return ERROR_FILE_NOT_FOUND;
            }
        }
        *outKey = transactionHandle;
        return transactionOpen;
    }
    if (leaf != NULL && inst_eq(leaf, "\\Selections")) {
        *outKey = selectionsHandle;
        return ERROR_SUCCESS;
    }
    if (stagedRow >= 0 && strstr(key, INST_DIR_KEY "\\Class\\Drivers\\") == key) {
        const char *rowPath = key + strlen(INST_DIR_KEY "\\Class\\Drivers\\");
        size_t idLen = strlen(instFn[stagedRow].Id);

        if (strncmp(rowPath, instFn[stagedRow].Id, idLen) == 0) {
            const char *suffix = rowPath + idLen;

            if (inst_eq(suffix, "\\Transactions")) {
                *outKey = transactionsHandle;
                return stageCount ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
            }
            if (stagedRow == INST_FN_AUDIO && inst_eq(suffix, "\\Transactions\\00000000")) {
                *outKey = audioTokenHandle;
                return stageCount ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
            }
            if (suffix[0] == '\0' && stageCount) {
                *outKey = journalHandle;
                return ERROR_SUCCESS;
            }
        }
    }
    if (releaseFixture && leaf != NULL) {
        int row;
        for (row = INST_FN_GAMEPAD; row <= INST_FN_SERIAL; row++) {
            if (inst_eq(leaf + 1, instFn[row].Id) && releaseSelection[row][0]) {
                *outKey = journalHandle;
                return ERROR_SUCCESS;
            }
        }
    }
    if (strstr(key, INST_DIR_KEY "\\Class\\Drivers") == key) {
        *outKey = journalHandle;
        return journalOpen;
    }
    if (inst_eq(key, PAD_STATE)) {
        *outKey = padReceiptKey;
        return padReceiptId[0] ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (inst_eq(key, PAD_PENDING)) {
        *outKey = h;
        return padPendingFault ? ERROR_ACCESS_DENIED :
               padPending ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (inst_eq(key, TRUST_STATE)) {
        *outKey = h;
        return certOwned ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (inst_eq(key, INST_DIR_KEY "\\Class")) {
        *outKey = journalHandle;
        return certOwned ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (inst_eq(key, "SYSTEM\\CurrentControlSet\\Services\\rdcuas")) {
        *outKey = uasServiceKey;
        return serviceKeyReadFault ? ERROR_ACCESS_DENIED :
               uasService || serviceMarked ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (inst_starts(key, "SYSTEM\\CurrentControlSet\\Services\\")) {
        *outKey = h;
        return staleService ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    fnDriverKey = key;
    *outKey = h;
    return ERROR_SUCCESS;
}

static LONG RegQueryInfoKeyA(HKEY key, char *cls, DWORD *clsLen, DWORD *reserved,
                             DWORD *subkeys, DWORD *maxSubkey, DWORD *maxClass,
                             DWORD *values, DWORD *maxName, DWORD *maxValue,
                             DWORD *security, void *writeTime)
{
    (void)cls; (void)clsLen; (void)reserved; (void)maxSubkey; (void)maxClass;
    (void)maxName; (void)maxValue; (void)security; (void)writeTime;
    if (key == HKEY_LOCAL_MACHINE && certOwned) {
        *subkeys = *values = 0;
        return ERROR_SUCCESS;
    }
    if (key == transactionsHandle || key == transactionHandle || key == audioTokenHandle) {
        *subkeys = key != transactionHandle && stageCount ? 1 : 0;
        *values = key == transactionHandle ? (DWORD)stageCount : 0;
        return ERROR_SUCCESS;
    }
    CHECK(key == journalHandle, "query metadata on the opened journal");
    journalQueries++;
    if (journalInfo == ERROR_SUCCESS) {
        *subkeys = stagedRow >= 0 && stageCount ? 1 : journalSubkeys;
        *values = journalValues;
    }
    return journalInfo;
}

static LONG RegQueryValueExA(HKEY key, const char *name, DWORD *reserved,
                             DWORD *type, BYTE *data, DWORD *bytes)
{
    (void)reserved;
    if (key == uasServiceKey && inst_eq(name, "DeleteFlag")) {
        DWORD marked = 1;
        if (!serviceMarked) {
            return ERROR_FILE_NOT_FOUND;
        }
        *type = REG_DWORD;
        *bytes = sizeof(marked);
        memcpy(data, &marked, sizeof(marked));
        return ERROR_SUCCESS;
    }
    if (monitorDriver != NULL && inst_eq(name, "Driver")) {
        DWORD size = (DWORD)strlen(monitorDriver) + 1;
        if (*bytes < size) { return ERROR_MORE_DATA; }
        *type = REG_SZ;
        memcpy(data, monitorDriver, size);
        *bytes = size;
        return ERROR_SUCCESS;
    }
    if (refreshActive && inst_eq(name, "InfPath")) {
        int i;
        for (i = 1; i < 6; i++) {
            if (key == (HKEY)&bindingKeys[i]) {
                const char *value = refreshBinding[i];
                DWORD size = value == NULL ? 0 : (DWORD)strlen(value) + 1;
                if (value == NULL) {
                    return ERROR_FILE_NOT_FOUND;
                }
                if (size > *bytes) {
                    return ERROR_MORE_DATA;
                }
                memcpy(data, value, size);
                *bytes = size;
                *type = REG_SZ;
                return ERROR_SUCCESS;
            }
        }
    }
    if (txFixture && key == HKEY_LOCAL_MACHINE && inst_eq(name, INST_DIR_VALUE)) {
        DWORD size;
        if (installDirStatus != ERROR_SUCCESS) {
            return installDirStatus;
        }
        size = (DWORD)strlen(installDir) + 1;
        *type = REG_SZ;
        if (size > *bytes) {
            *bytes = size;
            return ERROR_MORE_DATA;
        }
        memcpy(data, installDir, size);
        *bytes = size;
        return ERROR_SUCCESS;
    }
    if (inst_eq(name, "InfPath") && fnDriverKey != NULL) {
        int i;
        for (i = 0; i < devCount; i++) {
            if (inst_eq(fnDriverKey, devs[i].Driver)) {
                DWORD size = (DWORD)strlen(devs[i].InfPath) + 1;
                if (*bytes < size) { return ERROR_MORE_DATA; }
                *type = REG_SZ;
                memcpy(data, devs[i].InfPath, size);
                *bytes = size;
                return ERROR_SUCCESS;
            }
        }
    }
    if ((inst_eq(name, "NTMPDriver") && padNtMpDriver != NULL) ||
        (inst_eq(name, "InfSection") && padInfSection != NULL)) {
        const char *value = inst_eq(name, "NTMPDriver") ? padNtMpDriver : padInfSection;
        DWORD size = (DWORD)strlen(value) + 1;
        if (*bytes < size) { return ERROR_MORE_DATA; }
        *type = REG_SZ;
        memcpy(data, value, size);
        *bytes = size;
        return ERROR_SUCCESS;
    }
    if (key == padReceiptKey) {
        if (!inst_eq(name, padReceiptId)) {
            return ERROR_FILE_NOT_FOUND;
        }
        if (*bytes < sizeof(padReceipt)) {
            *bytes = sizeof(padReceipt);
            return ERROR_MORE_DATA;
        }
        *type = REG_SZ;
        *bytes = sizeof(padReceipt);
        memcpy(data, padReceipt, *bytes);
        return ERROR_SUCCESS;
    }
    if (key == transactionHandle || key == selectionsHandle ||
        (txFixture && key == journalHandle)) {
        const char *value = NULL;
        DWORD size;
        int i;

        *type = REG_SZ;
        if (key == transactionHandle) {
            if (transactionQuery != ERROR_SUCCESS) {
                return transactionQuery;
            }
            *type = transactionType;
            for (i = 0; i < stageCount; i++) {
                if (inst_eq(stageName[i], name)) {
                    value = stageData[i];
                    if (stageReadback && inst_starts(value, "own ")) {
                        value = stageReadback;
                    }
                    break;
                }
            }
        } else if (key == journalHandle) {
            if (inst_eq(name, "Intent") && intent[0] != '\0') {
                value = intent;
            }
        } else {
            int state = completed[inst_eq(name, sibling)];
            if (state) {
                value = state == 1 ? "complete" : "withdraw";
            }
        }
        if (value == NULL) {
            return ERROR_FILE_NOT_FOUND;
        }
        size = (DWORD)strlen(value) + 1;
        if (size > *bytes) {
            *bytes = size;
            return ERROR_MORE_DATA;
        }
        memcpy(data, value, size);
        *bytes = size;
        return ERROR_SUCCESS;
    }
    CHECK(key == stagedHandle, "query the opened staging key");
    return ERROR_FILE_NOT_FOUND;
}

static LONG RegEnumKeyExA(HKEY key, DWORD index, char *name, DWORD *len,
                          DWORD *reserved, char *cls, DWORD *clsLen, void *time)
{
    (void)reserved; (void)cls; (void)clsLen; (void)time;
    if (key == transactionsHandle && index == 0 && stageCount) {
        audioRetireReads += stagedRow == INST_FN_AUDIO;
        if (uasRestageFixture) {
            sprintf(name, "%.8s", oldHash);
        } else {
            inst_copy(name, refreshToken != NULL ? refreshToken : "00000000", *len);
        }
        *len = 8;
        return ERROR_SUCCESS;
    }
    return ERROR_NO_MORE_ITEMS;
}

static LONG RegDeleteKeyA(HKEY root, const char *key)
{
    (void)root;
    if (inst_eq(key, PAD_PENDING)) {
        padPending = 0;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, PAD_STATE)) {
        if (receiptDeleteFault) { return ERROR_ACCESS_DENIED; }
        receiptDeletes += padReceiptId[0] != '\0';
        padReceiptId[0] = '\0';
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, TRUST_STATE)) {
        CHECK(certMask == 1, "the trust key is pruned after its owned store");
        certOwned = 0;
        trustDeletes++;
        return ERROR_SUCCESS;
    }
    return journalDelete;
}
static LONG RegSetValueExA(HKEY h, const char *n, DWORD z, DWORD t, const BYTE *b, DWORD count)
{
    (void)z;
    if (h == padReceiptKey) {
        if (t != REG_SZ || count != sizeof(padReceipt) || b[count - 1] != 0) {
            return ERROR_INVALID_DATA;
        }
        inst_copy(padReceiptId, n, sizeof(padReceiptId));
        memcpy(padReceipt, b, count);
        return ERROR_SUCCESS;
    }
    if (inst_eq(n, "SourcePath")) {
        memcpy(sourcePath, b, count);
        sourcePathWrites++;
    } else {
        memcpy(devicePath, b, count);
    }
    return ERROR_SUCCESS;
}
static LONG RegCloseKey(HKEY h)
{
    if (h == journalHandle) {
        journalCloses++;
    }
    return ERROR_SUCCESS;
}
static LONG RegFlushKey(HKEY h) { (void)h; return ERROR_SUCCESS; }

static int other_key_str(int set, const char *sub, const char *n, const char *v)
{
    (void)set;
    if (inst_eq(sub, "Selections")) {
        CHECK(inst_eq(v, "withdraw") || inst_eq(v, "complete"), "recognized selection state");
        completed[inst_eq(n, sibling)] = inst_eq(v, "complete") ? 1 : 2;
        return 1;
    }
    if (uasRestageFixture) {
        char expected[64];

        sprintf(expected, "rdcuas\\Transactions\\%.8s", oldHash);
        CHECK(othDriver != NULL && inst_eq(othDriver, expected),
              "UAS writes Staged under the retained hash token");
    }
    CHECK(stageCount == 0 || inst_eq(stageName[0], n), "update stays within its OEM value");
    if (!stageCount) { strcpy(stageName[stageCount++], n); }
    transactionOpen = ERROR_SUCCESS;
    strcpy(stageData[0], v);
    return 1;
}
static int other_key_del_value(int set, const char *sub, const char *n)
{
    int i;
    (void)set;
    if (inst_eq(sub, "Selections")) {
        completed[inst_eq(n, sibling)] = 0;
    } else {
        for (i = 0; i < stageCount; i++) {
            if (inst_eq(stageName[i], n)) {
                stageCount--;
                if (i < stageCount) {
                    strcpy(stageName[i], stageName[stageCount]);
                    strcpy(stageData[i], stageData[stageCount]);
                }
                break;
            }
        }
    }
    return 1;
}
static int other_store_holds(const char *n, const char *hash)
{
    if (restageFixture && inst_eq(n, "oem1.inf")) {
        FX_FILE *f = fx_file("C:\\STORE\\rdcuas.inf");
        return inStore != 0 && f != NULL && inst_eq(f->sha, hash);
    }
    return !inst_eq(n, "oem1.inf") || inStore == (inst_eq(hash, newHash) ? 2 : 1);
}
static int other_inf_named(const char *name, int uasPhantoms);
static void set_store_device(int present)
{
    devCount = 1;
    devs[0].Present = present;
    devs[0].InfPathState = 1;
    strcpy(devs[0].InfPath, "oem1.inf");
    strcpy(devs[0].Service, "rdcuas");
}
static int store_remove(const char *n, DWORD f, void *c)
{
    (void)c;
    CHECK_EQ(f, 0, "store removal is never forced");
    CHECK(!other_inf_named(n, 1), "in-use entries are untouched");
    if (storeRefuse) {
        attrError = ERROR_ACCESS_DENIED;
        return 0;
    }
    inStore = 0;
    return 1;
}
static int pnfPresent, deleteAt, rejectDelete;
static char deleteOrder[8];
static void SetLastError(DWORD error) { attrError = (int)error; }

static int store_delete(const char *path)
{
    int *present;

    if (mediaDeletionBlocked && inst_eq(path, "C:\\LEGACY\\EFAEE446\\rdcumidi.sys")) {
        SetLastError(ERROR_ACCESS_DENIED);
        return 0;
    }
    if (!envNow.Nt || (releaseFixture && inst_starts(path, "C:\\LEGACY\\"))) {
        return fx_delete(path);
    }
    present = strstr(path, ".pnf") != NULL ? &pnfPresent : &inStore;
    CHECK(inst_eq(path, present == &pnfPresent ? "C:\\WIN\\inf\\oem1.pnf" :
                                                "C:\\WIN\\inf\\oem1.inf"),
          "fallback deletes only the recorded OEM files");
    deleteOrder[deleteAt++] = present == &pnfPresent ? 'P' : 'I';
    if (rejectDelete == deleteAt || !*present) {
        SetLastError(rejectDelete == deleteAt ? ERROR_ACCESS_DENIED : ERROR_FILE_NOT_FOUND);
        return 0;
    }
    *present = 0;
    return 1;
}
static int other_inventory(const char *hash, DWORD size, char *names, size_t cap)
{
    char hex[65];
    const char *name = "oem41.inf";

    inst_copy(names, "", cap);
    if (releaseFixture) {
        DWORD actual;
        mediaScanSize = size;
        if (mediaInventoryUnreadable) {
            return 0;
        }
        if (other_hash_size("C:\\WIN\\inf\\oem41.inf", hex, &actual) == 1 &&
            (size == 0xFFFFFFFFUL || size == actual) && inst_eq(hex, hash)) {
            inst_copy(names, name, cap);
        }
    }
    return 1;
}
static int other_in_list(const char *list, const char *n) { return strstr(list, n) != NULL; }
static int ext_catalog(const char *p) { (void)p; return 1; }
static int CopyFileA(const char *src, const char *dst, BOOL fresh);
static int setup_copy(const char *p, const char *media, DWORD a, DWORD b,
                       char *dest, DWORD cap, DWORD *needed, char **component)
{
    (void)needed;
    if ((b == SP_COPY_REPLACEONLY && dest != NULL) ||
        (othDriver != NULL && inst_starts(othDriver, "rdcuaud\\Transactions\\"))) {
        char image[INST_PATH_CHARS];
        CHECK(a == SPOST_PATH && inst_eq(media, "C:\\RDC\\CLASS") &&
              inst_eq(p, "C:\\RDC\\CLASS\\rdcuaud.inf"),
              "Audio tells SetupAPI to bind from the owned install folder");
        join(image, sizeof(image), media, INST_AUDIO_SYS);
        CHECK(file_state(image) == 1, "Audio image is in place before staging");
        join(image, sizeof(image), media, INST_AUDIO_CAT);
        CHECK(envNow.Arch != INST_ARCH_AMD64 || file_state(image) == 1,
              "Audio catalog is in place before staging");
        if (b == SP_COPY_REPLACEONLY) {
            CHECK(selection[0] && selection[0] != '2' && inStore,
                  "refresh media only after the full set commits");
            if (failSetupCopy) {
                return 0;
            }
            inst_copy(dest, "oem1.inf", cap);
            *component = dest;
            copies++;
            return 1;
        }
    }
    if (b == SP_COPY_REPLACEONLY) {
        CHECK(inst_starts(p, srcDir) && inst_eq(media, srcDir) &&
              a == SPOST_PATH && dest == NULL && cap == 0 && component == NULL,
              "XP refreshes OEM source media before a targeted install");
        padStageRefresh++;
        return 1;
    }
    if (restageFixture && inst_eq(p, "C:\\LOCAL\\rdcucm.inf")) {
        copies++;
        inst_copy(dest, "oem2.inf", cap);
        *component = dest;
        return 1;
    }
    if (!restageFixture || restageRecords) {
        CHECK_EQ(inStore, 0, "old OEM copy is retired before SetupCopyOEMInf");
    }
    CHECK(stageCount == 1 && inst_starts(stageData[0], "pending ") &&
          strchr(stageData[0], '>') == NULL, "pending record precedes SetupCopyOEMInf");
    copies++;
    if (restageFixture) {
        CHECK(inst_eq(p, "C:\\LOCAL\\rdcuas.inf") &&
              inst_eq(media, "C:\\LOCAL") &&
              a == SPOST_PATH && b == 0,
              "automatic signed UAS restage passes the intact media directory to SetupAPI");
        CHECK(CopyFileA(p, "C:\\STORE\\rdcuas.inf", 0) &&
              CopyFileA("C:\\LOCAL\\rdcuas.sys",
                        "C:\\STORE\\rdcuas.sys", 0) &&
              CopyFileA("C:\\LOCAL\\rdcuas.cat",
                        "C:\\STORE\\rdcuas.cat", 0),
              "the store receives the INF, SYS and CAT from media");
        if (restageBadCat) {
            fx_add("C:\\STORE\\rdcuas.cat", oldHash);
        }
    }
    if (failSetupCopy) {
        attrError = ERROR_ACCESS_DENIED;
        return 0;
    }
    inst_copy(dest, "oem1.inf", cap);
    *component = dest;
    inStore = uasRestageFixture ? 1 : 2;
    return 1;
}
static int other_kept(const char *kept, const char *p) { (void)kept; (void)p; return 0; }
static void other_keep(char *kept, size_t cap, const char *d, const char *p)
{ (void)d; inst_copy(kept, p, cap); }
static int other_remove(int set) { CHECK_EQ(set, INST_SET_EXT, "only EXTDRV"); withdrawAll++; return 1; }
static int other_same_release(int set) { return oth[set].State == INST_OTHER_CARRIED; }
static int other_9x_replaced(int set, const char *d) { (void)set; (void)d; return 0; }
static void other_withdraw_devicepath(int set) { (void)set; }
static void other_9x_restore(int set) { (void)set; }
static void other_recover_only(int set) { (void)set; }
static int other_begin(int set, const char *path, char *rec, size_t cap)
{ (void)set; (void)path; inst_copy(rec, "fixture.rec", cap); return 1; }
static void step(int state, const char *format, ...) { (void)state; (void)format; }
static void other_trust_add(void) {}
static int other_folder_whole(OTHSET *o, const char *d, const char *f, char *why, size_t cap)
{ (void)o; (void)d; (void)f; (void)why; (void)cap; return 1; }
static int other_listed(const char *list, const char *name)
{ return other_in_list(list, name); }
static int other_9x_bar_left(int set, const char *id, char *why, size_t cap)
{ (void)set; (void)id; (void)why; (void)cap; return 0; }
static int other_stage_9x(int set, const char *folderPath)
{
    CHECK_EQ(set, INST_SET_EXT, "only the External folder is published");
    staged9x++;
    inst_copy(stagedFolder, folderPath, sizeof(stagedFolder));
    return 1;
}
static const char *other_set_tag(int set) { return inst_other_subkey(set); }
static const char *other_pkg_outcome(const OTHPKG *p) { (void)p; return ""; }
static int other_pair_excluded(int set, const char *id, int s2, const char *id2)
{ (void)set; (void)id; (void)s2; (void)id2; return 0; }
static int other_9x_fits(int set, int k, char *why, size_t cap)
{
    if (set == INST_SET_EXT && k == 1 && fitLimited && pkgs[0].Tick) {
        inst_copy(why, "DevicePath limit", cap);
        return 0;
    }
    return 1;
}

static int fixture_part_carried(int part)
{
    return part == INST_PART_UAS && carriesUas;
}

static int file_exists(const char *path, DWORD *size)
{
    FX_FILE *f = fx_file(path);
    if (f == NULL || f->state != 1) {
        return 0;
    }
    if (size != NULL) {
        *size = f->size;
    }
    return 1;
}

static int refuse(const char *a, const char *b)
{
    say("%s%s\n", a, b != NULL ? b : "");
    return 0;
}
static int go_on(void) { return !refreshCancel || !refreshCalls; }

static UINT GetWindowsDirectoryA(char *p, UINT cap)
{ inst_copy(p, "C:\\WIN", cap); return strlen(p); }
static int fn_unstage_row(int row, const char *token, const char *hash,
                          const char *name, const char *keep, int *gone);
static int cls_remove_in(const char *dir);
static int cls_folder(const char *from, const char *n, char *to, size_t cap)
{ join(to, cap, from, n); return INST_CLS_D_FOLDER; }
static int cls_path(const char *p) { (void)p; return INST_CLS_D_FOLDER; }
static char offerPruned[INST_PATH_CHARS], offerParent[INST_PATH_CHARS];
static int make_dirs(const char *path)
{
    inst_copy(offerParent, path, sizeof(offerParent));
    return 1;
}
static int record_dir_locked(void)
{
    anchorWrites++;
    installDir = toolDir;
    installDirStatus = ERROR_SUCCESS;
    return 1;
}
static DWORD copy_same(const char *from, const char *to, BOOL failIfExists)
{
    FX_FILE *f = fx_file(from);
    CHECK(failIfExists && !file_state(to), "backup must be new");
    fx_add(to, f->sha);
    return 0;
}
static int own_delete(const char *p) { return fx_delete(p); }
static void cls_move(void) {}
static int moving(void) { return oldToolDir[0] != '\0'; }
static int same_dir(const char *a, const char *b) { return inst_eq(a, b); }
static void own_variant(const char *p, const char *ext, char *to, size_t cap)
{ inst_copy(to, p, cap); strcpy(strrchr(to, '.'), ext); }
static int cls_unstage_all(void) { return !classStagingRefused; }
static void vid_uninstall_nodes(void) {}
static const char *cls_unit_rel(int u) { return u ? "TEST\\UAC1" : "CLASS"; }
static const char *cls_unit_file(int u, int k) { (void)u; (void)k; return NULL; }
static int remove_dir(const char *p)
{
    if (releaseFixture && inst_eq(p, releaseMedia)) {
        mediaPurges++;
    }
    if (!offerPruned[0]) { inst_copy(offerPruned, p, sizeof(offerPruned)); }
    if (inst_eq(p, "C:\\RDC\\USBDRV\\storage\\98-me")) { subRemoved = 1; }
    if (inst_eq(p, "C:\\RDC\\CLASS")) { classRemoved = subRemoved; }
    return 1;
}
#undef RemoveDirectoryA
#define RemoveDirectoryA remove_dir
static void find_inf_9x(WIN32_FIND_DATAA *data, const char *name)
{
    char path[INST_PATH_CHARS];
    FX_FILE *f;

    join(path, sizeof(path), otherInfDir, name);
    f = fx_file(path);
    data->dwFileAttributes = 0;
    data->nFileSizeHigh = 0;
    data->nFileSizeLow = f != NULL ? f->size : 0;
    data->cAlternateFileName[0] = '\0';
    inst_copy(data->cFileName, name, sizeof(data->cFileName));
}
static const char sweepDir[] = "C:\\WIN\\inf";
static const char sweepUas[] = "C:\\WIN\\inf\\oem21.inf";
static const char sweepXhci[] = "C:\\WIN\\inf\\oem22.inf";

static void find_release_dir(WIN32_FIND_DATAA *data)
{
    data->dwFileAttributes = releaseDirs[releaseDirIndex].Attributes;
    inst_copy(data->cFileName,
              releaseDirIndex == 0 && applyArchiveTag[0] ? applyArchiveTag :
              releaseDirs[releaseDirIndex].Name, sizeof(data->cFileName));
}

static HANDLE FindFirstFileA(const char *glob, WIN32_FIND_DATAA *data)
{
    if (inst_eq(glob, "C:\\WIN\\inf\\oem*.inf")) {
        if (restageFixture && inStore) {
            inst_copy(data->cFileName, "oem1.inf", sizeof(data->cFileName));
            return (HANDLE)5;
        }
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (inst_eq(glob, "C:\\LEGACY\\*.*")) {
        if (!releaseFixture && !applyArchiveTag[0]) {
            SetLastError(ERROR_PATH_NOT_FOUND);
            return INVALID_HANDLE_VALUE;
        }
        releaseDirIndex = 0;
        find_release_dir(data);
        return (HANDLE)4;
    }
    if (!envNow.Nt && inst_eq(glob, "C:\\WIN\\INF\\OTHER\\*.INF")) {
        find_inf_9x(data, ownedUasInf);
        find9x = 1;
        return (HANDLE)2;
    }
    if (!envNow.Nt && inst_eq(glob, "C:\\WIN\\INF\\*.INF")) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (envNow.Nt && inst_eq(glob, "C:\\WIN\\inf\\*.inf")) {
        if (releaseFixture) {
            SetLastError(ERROR_FILE_NOT_FOUND);
            return INVALID_HANDLE_VALUE;
        }
        data->dwFileAttributes = 0;
        inst_copy(data->cFileName, "oem21.inf", sizeof(data->cFileName));
        return (HANDLE)3;
    }
    if (!inst_eq(glob, "C:\\RDC\\USBDRV\\storage\\98-me\\*.inf")) {
        return INVALID_HANDLE_VALUE;
    }
    data->dwFileAttributes = 0;
    inst_copy(data->cFileName, otherInf ? "foreign.inf" : "rdcurtsm.inf",
              sizeof(data->cFileName));
    return (HANDLE)1;
}
static int FindNextFileA(HANDLE h, WIN32_FIND_DATAA *data)
{
    if (h == (HANDLE)4 && ++releaseDirIndex < sizeof(releaseDirs) / sizeof(releaseDirs[0])) {
        find_release_dir(data);
        return 1;
    }
    if (h == (HANDLE)2 && find9x == 1) {
        find9x++;
        find_inf_9x(data, "other.inf");
        return 1;
    }
    if (h == (HANDLE)3 && inst_eq(data->cFileName, "oem21.inf")) {
        inst_copy(data->cFileName, "oem22.inf", sizeof(data->cFileName));
        return 1;
    }
    SetLastError(h == (HANDLE)4 && releaseFindFault ? ERROR_ACCESS_DENIED :
                 ERROR_NO_MORE_FILES);
    return 0;
}
static void FindClose(HANDLE h) { (void)h; }
static int fn_front_begin(const FNCTX *c);
static int pdr_install_row(const INST_PDR *p)
{ bridgeRuns += p == &instPdr[INST_PDR_UAS]; return 1; }
static int pdr_remove_row(const INST_PDR *p, int list)
{
    (void)list;
    if (storageFixture && p == &instPdr[INST_PDR_STOR]) {
        return 1;
    }
    CHECK(p == &instPdr[INST_PDR_UAS], "only the UAS bridge is withdrawn");
    return delete_file("C:\\WIN\\INF\\rdcuasio.inf") &&
           delete_file("C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcuasio.pdr");
}
static void oem_name_forget(const char *p, const char *other)
{ (void)p; (void)other; }
static int un9x_scan(void)
{
    int i;
    for (i = 0; i < un9xCount;) {
        if (uasNodes[i].Id[0]) {
            i++;
        } else {
            memmove(&uasNodes[i], &uasNodes[i + 1],
                    (--un9xCount - i) * sizeof(uasNodes[0]));
        }
    }
    return 1;
}
static int helper_ready(void) { return 1; }
static int gate_9x(int first) { (void)first; return 1; }
static int scsi_disks_9x(const char *id)
{
    (void)id;
    uasDisk = 0;
    return 1;
}
static int un9x_remove(const char *id)
{
    int i;
    CHECK(!uasDisk, "withdraw the UAS disk before its unit and parent");
    for (i = 0; i < un9xCount; i++) {
        if (inst_eq(uasNodes[i].Id, id)) {
            uasNodes[i].Id[0] = '\0';
            flagChanged = 1;
            return 1;
        }
    }
    return 0;
}
static void stor_front_install(void);
static int fn_front_paths(char published[2][INST_PATH_CHARS])
{
    inst_copy(published[0], "C:\\WIN\\INF\\rdcumsc.inf", INST_PATH_CHARS);
    inst_copy(published[1], "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys", INST_PATH_CHARS);
    return 1;
}
static int fn_flush(const char *p) { (void)p; return txFixture || releaseFixture || frontLocked; }
static int fn_withdraw_storage(const FNCTX *c);
static int fn_record(int row, const char *phase, const char *n, FNCTX *c);
static int fn_carried(int row);
static int fn_recover_row(int row, int *hold);
static int fn_decode(const char *v, FNCTX *c);
static int fn_record_tx(int row, const char *phase, const char *name, FNCTX *c);
static int fn_value(int row, const char *phase, const char *name, char *v, size_t cap);
static int fn_write(int row, const char *name, const char *v);
static int fn_unstage_versions(int row, const FNCTX *c);
static int fn_retire_begin(const FNCTX *c);
static int fn_retire_versions(const FNCTX *c);
static int fn_decode(const char *text, FNCTX *c);
static int fn_recover(void *ctx, const char *phase);
static int fn_front_end(const FNCTX *c, int keep, const char *phase);
static int fn_apply_storage_pending(const char *target);
static int fn_apply_storage_owned(const FNCTX *previous, const char *hash);
static int fn_restore_copy(const char *path, const char *backup, const char *want, const char *old);
static int fn_uas_withdraw(void);
static void fn_replan(void);
static int fn_mfr_index(int row);
static int inf_only_clear_9x(int row);
static const char *inf_only_name(int row);
static int fn_pair(int row);
static const char *fn_folder(int row);
static void fn_image(int row, const char *inf, char *image, size_t cap);
static int fn_stage_io(void *ctx);
static int fn_complete_io(void *ctx);
static void copies_remove(const char *dir, int all);
static void fn_retire_media(int row, const char *current, int plan);
static void pkg_src(const char *rel, char *path, size_t cap);
static int fn_gamepad_media_hash(const char *media, char *hash);

static void local_copy_name(INST_U32 tag, char *name, size_t cap)
{ _snprintf(name, cap, "%08lX", (unsigned long)tag); name[cap - 1] = '\0'; }
static int fn_previous(int row, const char *phase);
static int fn_read_image(int row, const FNCTX *c);
static int fn_audio_oem(const FNCTX *old, char *oem, size_t cap, int owned);
static int fn_recorded_or_unread(int row);
static int fn_uas_previous_image(void);
static int fn_begin_image(FNCTX *c, int catalog, char *image, char *backup, char *old);
static int fn_copy_io_tx(void *v);
static int fn_complete_io_tx(void *v);
static int fn_remove_image_tx(int row, const FNCTX *c);
static int vid_leave_copy(void);
static void vid_stage(void);
static int cls_unit_copied(int u, int k);
static void cls_unit_from(int u, int k, char *from, size_t cap)
{ (void)u; (void)k; inst_copy(from, "", cap); }

static int fn_read_io(void *ctx);
void inst_eng_fn_devices(int r, char *line, size_t cap)
{ (void)r; inst_copy(line, "", cap); }
static void stor_out_wrapped(const char *lead, const char *line)
{ say("%s%s\n", lead, line); }
static int pkg_path(const char *n, char *p, size_t cap)
{
    const char *rel = root[0] ? inst_pkg_rel(pkgFam, n) : n;
    if (rel == NULL) {
        return 0;
    }
    join(p, cap, root[0] && inst_starts(rel, "USBDRV\\") ? root : pkgDir, rel);
    return 1;
}
static DWORD GetModuleFileNameA(HANDLE h, char *p, DWORD cap)
{
    (void)h;
    inst_copy(p, "C:\\PKG\\tools\\rdcuinst\\" INST_MY_NAME, cap);
    return strlen(p);
}
static DWORD GetFullPathNameA(const char *from, DWORD cap, char *to, char **part)
{
    inst_copy(to, from, cap);
    *part = strrchr(to, '\\');
    return strlen(to);
}
static DWORD package_attrs(const char *path)
{
    if (!root[0]) {
        return fx_attrs(path);
    }
    if (inst_eq(path, pkgDir)) {
        return FILE_ATTRIBUTE_DIRECTORY;
    }
    return file_exists(path, NULL) ? FILE_ATTRIBUTE_NORMAL : 0xFFFFFFFFUL;
}
static int pfwDesc;
static int vxd_check_package(const int *desc) { (void)desc; return 1; }
static int pfwsys_check_package(void) { return 1; }
static int inf_source(int k, int i, const char *base, char *path, size_t cap,
                      char *name, size_t nameCap);
static void pkg_mark(const char *name) { catalogMarked |= inst_eq(name, "rdcuas.cat"); }
static int group_of_inf(int inf);
static int group_of(const DEVREC *d) { return group_of_inf(d->Inf); }
static int is_controller(const DEVREC *d) { return d->Inf == INST_INF_XHCI; }
static const INST_U32 *group_version(int g) { return g == 1 ? uasVersion : pkgVersion; }
static int hlpr_service_state(void) { return hlprState; }
static int was_installed(const char *id)
{ return restageInstalled && inst_eq(id, devs[0].Id); }
static int uas_image_match(const char *p);
static void fn_install_row(int row);
static int fn_remove_row(int row);
static int fn_planned(int row);
static int same_file3(const char *a, const char *b)
{
    char ha[65], hb[65];
    return other_hash(a, ha) != 1 || other_hash(b, hb) != 1 ? -1 : inst_eq(ha, hb);
}
static int pkg_same(const char *p)
{
    char src[INST_PATH_CHARS];
    const char *leaf = strrchr(p, '\\');
    return pkg_path(leaf != NULL ? leaf + 1 : p, src, sizeof(src)) ?
           same_file3(p, src) : -1;
}
static int same_file(const char *a, const char *b) { return same_file3(a, b) == 1; }
static int versionedUas;
static int offeredImageVersion, installedImageVersion;
static int x98_place_9x(void) { return 0; }
static int file_version(const char *p, INST_U32 *v)
{
    if (!file_exists(p, NULL)) {
        return 0;
    }
    if (offeredImageVersion && installedImageVersion && strrchr(p, '\\') != NULL &&
        inst_eq(strrchr(p, '\\') + 1, "rdcumidi.sys")) {
        memset(v, 0, 4 * sizeof(*v));
        v[3] = inst_starts(p, "C:\\WIN\\") ? installedImageVersion : offeredImageVersion;
        return 1;
    }
    if (versionedUas) {
        memset(v, 0, 4 * sizeof(*v));
        v[0] = versionedUas - 1;
        return 1;
    }
    return -1;
}
static DWORD GetShortPathNameA(const char *p, char *buf, DWORD cap)
{
    if (inst_eq(p, toolDir)) {
        const char *alias = shortToolDir != NULL ? shortToolDir : p;
        DWORD len = (DWORD)strlen(alias);
        shortToolCalls++;
        if (len >= cap) return len + 1;
        inst_copy(buf, alias, cap);
        return len;
    }
    return 0;
}
static const char wininitIni[] = "C:\\WIN\\WININIT.INI";
static char wininitQueued[2048];
static char *wininit_text(const char *p, int *gone)
{
    const char *entry = NULL;
    char *text;
    DWORD n;

    if (renameEntry == INST_VE_EXACT) {
        entry = "[rename]\r\nC:\\WIN\\System32\\Drivers\\rdcuas.sys="
                "C:\\WIN\\System32\\Drivers\\rdcuas.IN$\r\n";
    } else if (renameEntry == INST_VE_CONFLICT) {
        entry = "[rename]\r\nC:\\WIN\\System32\\Drivers\\rdcuas.sys=C:\\OTHER.SYS\r\n";
    } else if (renameEntry == INST_VE_UAS_OTHER_DELETE) {
        entry = "[rename]\r\nNUL=C:\\WIN\\System32\\Drivers\\rdcuas.sys\r\n";
    }
    if (entry != NULL) {
        *gone = 0;
        text = (char *)malloc(strlen(entry) + 1);
        return text != NULL ? strcpy(text, entry) : NULL;
    }
    *gone = file_state(p) == 0;
    return *gone ? NULL : read_file(p, &n);
}
static const char *pending_path(const char *p);
static int pending_touches_nt(const char *p)
{ return inst_eq(p, applyQueuedNt) || (strstr(p, "rdcupad.sys") != NULL && padRename) ||
         (strstr(p, "rdcuehci.sys") != NULL && ehciPendingSize != 0); }
static int pending_names(const char *p) { (void)p; return 0; }
static int pending_read(char **buf, DWORD *size)
{
    if (pendingReadFault) {
        return -1;
    }
    if (ehciPendingSize != 0) {
        *size = ehciPendingSize;
        *buf = (char *)calloc(*size + 2, 1);
        memcpy(*buf, ehciPending, *size);
        return 1;
    }
    if (!pendingDelete[0]) {
        return 0;
    }
    *size = (DWORD)strlen(pendingDelete) + 2;
    if (pendingRename) {
        *size += sizeof("C:\\OTHER.SYS") - 1;
    }
    *buf = (char *)calloc(*size + 2, 1);
    strcpy(*buf, pendingDelete);
    if (pendingRename) {
        strcpy(*buf + strlen(pendingDelete) + 1, "C:\\OTHER.SYS");
    }
    return 1;
}
static int delete_at_restart(const char *p)
{
    queueDeletes++;
    if (deferFails) {
        return 0;
    }
    inst_copy(pendingDelete, p, sizeof(pendingDelete));
    return 1;
}
static int CopyFileA(const char *src, const char *dst, BOOL fresh)
{
    FX_FILE *file = fx_file(src);
    FX_FILE *copy;

    if (failCopy || !file || !file->state || (fresh && file_state(dst))) {
        return 0;
    }
    copy = fx_add(dst, file->sha);
    copy->bytes = file->bytes;
    copy->size = file->size;
    return 1;
}
static void SetFileAttributesA(const char *p, DWORD flags)
{ (void)p; (void)flags; }
static int fn_record(int row, const char *phase, const char *n, FNCTX *c)
{
    c->CatalogHash[0] = '\0';
    if (txFixture || (releaseFixture && inst_fn_release(row))) {
        return fn_record_tx(row, phase, n, c);
    }
    if (realRecovery && row == INST_FN_UAS && inst_eq(n, "Intent")) {
        return fn_decode(recoveryIntent, c);
    }
    if ((row != INST_FN_REALTEK && row != INST_FN_UAS && row != INST_FN_STORAGE) ||
        !selectedPath[0] || !inst_eq(n, "Selection")) {
        return 0;
    }
    inst_copy(c->Path, selectedPath, sizeof(c->Path));
    sprintf(c->Token, "%.8s", uasRestageFixture ? oldHash : "00000000");
    strcpy(c->Hash, oldHash);
    strcpy(c->ImageHash, selectedImageHash);
    c->Mode = 'S';
    return 1;
}
static DWORD GetTickCount(void) { return 0; }
static DWORD GetCurrentProcessId(void) { return 0; }
static char startedSource[INST_PATH_CHARS];
static int fn_begin_io_tx(void *v);
static int fn_begin_io(void *v)
{
    FNCTX *c = (FNCTX *)v;
    if (txFixture) {
        return fn_begin_io_tx(v);
    }
    inst_copy(startedToken, c->Token, sizeof(startedToken));
    inst_copy(startedSource, c->From, sizeof(startedSource));
    fnBegan++;
    if (releaseFixture && inst_fn_release(c->Row)) {
        /* The store fixture represents the transaction currently being staged. */
        if (c->Row == INST_FN_GAMEPAD) {
            stageCount = inStore = 0;
        }
        own_variant(c->Path, ".FBO", c->Backup, sizeof(c->Backup));
        return other_hash(c->From, c->Hash) == 1;
    }
    return 0;
}
static int boot_ordinary_ok(int touch) { return touch; }
static int run_guard_take(void) { return 1; }
static void ntw_out(const char *text) { (void)text; }
static void ntw_log(const char *text) { (void)text; }
static int ntw_ask(int kind, const char *text, int retry, int defaultYes,
                   char *answer, size_t cap)
{
    (void)kind; (void)text; (void)retry; (void)defaultYes; (void)answer; (void)cap;
    return 0;
}
int inst_wwdm_check(int kind, char *msg, size_t mcap, char *log, size_t lcap)
{
    (void)kind; (void)msg; (void)mcap; (void)log; (void)lcap;
    return WWDM_FOUND;
}
int inst_ntw_run(NTW_RUN *r, const NTW_FRONT *f)
{
    (void)r; (void)f;
    ntwCalls++;
    return 0;
}
static int mk_hold_acquire(void) { holdCount++; return 1; }
static void mk_hold_release(void) { releaseCount++; }
static char imageOldRecord[65], catalogOldRecord[65];
static int fn_recover_io(void *v)
{
    FNCTX *c = (FNCTX *)v;
    fnRecovered++;
    if (storageFixture && c->Row == INST_FN_STORAGE) {
        return !(frontUndoFails && intent[0]) && fn_recover(v, "recover");
    }
    if ((realRecovery && c->Row == INST_FN_UAS) || (txFixture && c->Row == INST_FN_AUDIO)) {
        return fn_recover(v, "recover");
    }
    if (pendingRow == c->Row + 1) {
        if (pendingFails) { return 0; }
        pendingRow = 0;
    }
    if (secondPending == c->Row + 1) {
        secondPending = 0;
    }
    return 1;
}
static int fn_value(int row, const char *phase, const char *name, char *v, size_t cap)
{
    if (inst_starts(name, "InfRefresh:")) {
        int i = atoi(name + sizeof("InfRefresh:") - 1);
        CHECK(i > 0 && i < 6, "the refresh journal uses a device instance");
        inst_copy(v, refreshPending[i], cap);
        return v[0] != '\0';
    }
    if (releaseFixture && inst_fn_release(row)) {
        inst_copy(v, inst_eq(name, "Selection") ? releaseSelection[row] : "", cap);
        return v[0] != '\0';
    }
    if (txFixture) {
        const char *text = NULL;
        if (inst_eq(name, "Selection")) {
            if (selectionUnreadable) {
                return -1;
            }
            text = selection;
        } else if (inst_eq(name, "Intent")) {
            text = intent;
        } else if (inst_eq(name, "OldHash")) {
            text = oldRecord;
        } else if (storageFixture && inst_eq(name, "FrontOld")) {
            text = frontOld;
        } else if (inst_eq(name, "ImageOldHash")) {
            text = imageOldRecord;
        } else if (storageFixture && inst_eq(name, "FrontQueued")) {
            text = frontQueued;
        } else if (inst_eq(name, "CatalogOldHash")) {
            text = catalogOldRecord;
        } else if (inst_eq(name, "Retiring") && row == INST_FN_AUDIO) {
            text = retiringValue;
        }
        if (text != NULL && text[0] != '\0') {
            inst_copy(v, text, cap);
            return 1;
        }
        return 0;
    }
    if (row == INST_FN_UAS && unreadUasSelection && inst_eq(name, "Selection")) {
        return -1;
    }
    if (row == INST_FN_UAS && inst_eq(name, "PreviousImage")) {
        inst_copy(v, previousImageHash, cap);
        return previousImageHash[0] != '\0';
    }
    if (row == INST_FN_REALTEK && inst_eq(name, "Retiring")) {
        inst_copy(v, retiringValue, cap);
        return retiringValue[0] != '\0';
    }
    if (realRecovery && row == INST_FN_UAS) {
        if (inst_eq(name, "Intent")) {
            inst_copy(v, recoveryIntent, cap);
            return recoveryIntent[0] != '\0';
        }
        if (inst_eq(name, "OldHash") || inst_eq(name, "ImageOldHash")) {
            inst_copy(v, oldHash, cap);
            return 1;
        }
    }
    if (inst_eq(name, "Intent")) {
        return pendingRow == row + 1 || secondPending == row + 1;
    }
    if (inst_eq(phase, "recover")) {
        return 0;
    }
    if (inst_eq(phase, "remove")) {
        fnRemoved++;
    }
    return (row == INST_FN_REALTEK || row == INST_FN_STORAGE || row == INST_FN_UAS) &&
           inst_eq(name, "Selection") &&
           selectedPath[0] != '\0';
}
static int cls_unstage(const char *inf, const char *name, int uninstall)
{
    (void)inf; (void)name; (void)uninstall;
    if (legacyRefresh) {
        legacyUnstages++;
        return 1;
    }
    return 0;
}
static int stor_front_inf(int list)
{ return list || file_state("C:\\WIN\\INF\\rdcumsc.inf") == 0 ||
         delete_file("C:\\WIN\\INF\\rdcumsc.inf"); }
static void stor_front_sys(int list)
{ if (!list) { delete_file("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys"); } }
static int fn_remove_image(int row, const FNCTX *c)
{
    char image[INST_PATH_CHARS];
    if (row == INST_FN_AUDIO) {
        return fn_remove_image_tx(row, c);
    }
    fn_image(row, c->Path, image, sizeof(image));
    return fx_delete(image);
}
static int fn_write(int row, const char *name, const char *v)
{
    if (inst_starts(name, "InfRefresh:")) {
        int i = atoi(name + sizeof("InfRefresh:") - 1);
        CHECK(i > 0 && i < 6, "the refresh journal records a device instance");
        inst_copy(refreshPending[i], v == NULL ? "" : v, sizeof(refreshPending[i]));
        return 1;
    }
    if (releaseFixture && inst_fn_release(row)) {
        if (inst_eq(name, "Selection")) {
            inst_copy(releaseSelection[row], v != NULL ? v : "", sizeof(releaseSelection[row]));
        }
        return 1;
    }
    if (txFixture) {
        CHECK_EQ(installDirStatus, ERROR_SUCCESS, "directory exists before journal writes");
        if (inst_eq(name, "Intent")) {
            inst_copy(intent, v != NULL ? v : "", sizeof(intent));
            intentWrites += v != NULL;
        } else if (inst_eq(name, "OldHash")) {
            inst_copy(oldRecord, v != NULL ? v : "", sizeof(oldRecord));
        } else if (inst_eq(name, "Selection")) {
            inst_copy(selection, v != NULL ? v : "", sizeof(selection));
            selectionWrites++;
        } else if (storageFixture && inst_eq(name, "FrontOld")) {
            inst_copy(frontOld, v != NULL ? v : "", sizeof(frontOld));
        } else if (inst_eq(name, "ImageOldHash")) {
            inst_copy(imageOldRecord, v != NULL ? v : "", sizeof(imageOldRecord));
        } else if (storageFixture && inst_eq(name, "FrontQueued")) {
            inst_copy(frontQueued, v != NULL ? v : "", sizeof(frontQueued));
        } else if (inst_eq(name, "CatalogOldHash")) {
            inst_copy(catalogOldRecord, v != NULL ? v : "", sizeof(catalogOldRecord));
        } else if (inst_eq(name, "Retiring") && row == INST_FN_AUDIO) {
            inst_copy(retiringValue, v != NULL ? v : "", sizeof(retiringValue));
        }
        return 1;
    }
    if (realRecovery && row == INST_FN_UAS && v == NULL) {
        if (inst_eq(name, "Intent")) {
            recoveryIntent[0] = '\0';
        }
        return 1;
    }
    if (row == INST_FN_UAS && inst_eq(name, "PreviousImage")) {
        inst_copy(previousImageHash, v != NULL ? v : "", sizeof(previousImageHash));
        return 1;
    }
    if (row == INST_FN_REALTEK && inst_eq(name, "Retiring")) {
        inst_copy(retiringValue, v != NULL ? v : "", sizeof(retiringValue));
        return 1;
    }
    if ((row == INST_FN_REALTEK || row == INST_FN_UAS) &&
        inst_eq(name, "Selection") && v == NULL) {
        selectedPath[0] = '\0';
        return 1;
    }
    return 0;
}
#define fn_undo_io fn_recover_io
static int fn_copy_io(void *v)
{
    int row = ((FNCTX *)v)->Row;
    return (txFixture && row == INST_FN_AUDIO) ||
           storageFixture || uasRestageFixture || (releaseFixture && inst_fn_release(row)) ? fn_copy_io_tx(v) : fn_recover_io(v);
}
static int fn_complete_io(void *v)
{
    int row = ((FNCTX *)v)->Row;
    return (txFixture && row == INST_FN_AUDIO) ||
           storageFixture || uasRestageFixture || (releaseFixture && inst_fn_release(row)) ? fn_complete_io_tx(v) : fn_recover_io(v);
}
static void cls_bind(const char *inf, const char *path, const char *const *ids);
static int fn_mfr_matches(int m, const DEVREC *d) { (void)m; (void)d; return 0; }

int inst_eng_ext_carried(void)
{
    return oth[INST_SET_EXT].State == INST_OTHER_CARRIED;
}

static void recorded_dir(char *text, size_t cap)
{
    if (txFixture) {
        inst_copy(text, installDirStatus == ERROR_SUCCESS ? installDir : "", cap);
    } else {
        inst_copy(text, classOwned ? toolDir : dir, cap);
    }
}
static void movefrom_get(char *text, size_t cap)
{ inst_copy(text, txFixture || classOwned ? oldToolDir : "", cap); }
static int fn_begin_image_tx(FNCTX *c, int catalog, char *image, char *backup, char *old);
static int fn_begin_image(FNCTX *c, int catalog, char *image, char *backup, char *old)
{ return (storageFixture || uasRestageFixture || (txFixture && c->Row == INST_FN_AUDIO)) &&
         fn_begin_image_tx(c, catalog, image, backup, old); }
static void usb_apply(int include) { (void)include; }
static void plan(void) {}
static int scan(void) { scanCalls++; return lastScanOk = scanOk; }
static int ctrl_disabled_left(const DEVREC *d) { (void)d; return 0; }
static int tunnel_filter(const DEVREC *d) { return inst_eq(d->Service, "pci"); }
static int cmf_port_left(void) { return 0; }
static const DEVREC *dev_by_id(const char *id)
{
    int i;
    for (i = 0; i < devCount; i++) {
        if (inst_eq(id, devs[i].Id)) {
            return &devs[i];
        }
    }
    return NULL;
}
static int restage_listed(const char *id) { (void)id; return 0; }
static int restage_record(int k)
{
    restageRecords++;
    restagePending[k] = 1;
    return 1;
}
static int restage_write(void) { restageWrites++; return 1; }
static int fn_stage_uas(const char *path, char *dest, size_t cap);
static int wininit_pending(const char *bin, const INST_U32 *want,
                           const char *source);
static INST_U32 devs_signature(void) { return 1; }
static HANDLE sys_9x_lock(void) { return ehciLockFailed ? NULL : (HANDLE)1; }
static void sys_9x_unlock(HANDLE h) { (void)h; unlocks++; }
static void sys_9x_side(const char *p, const char *ext, char *to, size_t cap)
{ own_variant(p, ext, to, cap); }
static void sys_9x_short(const char *path, char *out, size_t cap)
{
    inst_copy(out, strstr(path, "Consortiumrdcupad9.inf") != NULL ?
              "C:\\WIN\\INF\\OTHER\\RETROD~2.INF" : path, cap);
}
static int driver_key_path(const DEVREC *d, char *path, size_t cap)
{
    inst_copy(path, d->Driver, cap);
    return d->Driver[0] != '\0';
}
static int enum_driver(const char *id, char *driver);
static int reg9x_driver(const char *id, char *driver)
{
    int i;
    if (refreshActive) {
        return enum_driver(id, driver);
    }
    for (i = 0; i < devCount; i++) {
        if (inst_eq(id, devs[i].Id)) {
            strcpy(driver, devs[i].Driver);
            return driver[0] != '\0';
        }
    }
    return 0;
}

static int walk_enum_9x(int (*visit)(const char *, void *), void *context)
{
    int i;
    for (i = 0; i < devCount; i++) {
        if (!visit(devs[i].Id, context)) {
            return 0;
        }
    }
    return 1;
}

static int replace_image_nt(const char *src, const char *dst);
static int sys_9x_entry(const char *dst, const char *tmp);
static int fn_apply_image(int row, const char *inf, const char *oem);
static int fn_apply_flat_file(const char *rel, char *source);
static int fn_apply_monitor_9x(const char *dst);
static int fn_apply_result(const char *image, int state);
static int fn_gamepad_result(int state);
static void release_text(const char *path, char *text, const char *hash);
static const char *fn_9x_offer(int row);
static const char *fn_copy_inf(const char *dir, const char *name, int row);
static void fn_gamepad_9x(void);
static int fn_available(int row);
static int sys_9x_queue(const char *src, const char *dst, const char *tmp, int copy)
{
    queue9x++;
    if (!residentFixture || frontQueueFails || (copy && !CopyFileA(src, tmp, 1))) {
        return 0;
    }
    if (frontLocked) {
        frontQueueRecovery = fnRecovered;
        sprintf(applyQueued9x, "[rename]\r\n%s=%s\r\n", dst, tmp);
        release_text("C:\\WIN\\WININIT.INI", applyQueued9x, oldHash);
    }
    return 1;
}
static int WritePrivateProfileStringA(const char *section, const char *key,
                                      const char *value, const char *path)
{
    (void)path;
    if (section == NULL) {
        return 1;
    }
    if (inst_eq(section, "rename") && key != NULL && value == NULL &&
        renameEntry == INST_VE_EXACT) {
        renameEntry = INST_VE_ABSENT;
        return 1;
    }
    return 0;
}
static int sys_9x_entry(const char *dst, const char *tmp);
static int sys_9x_take_back(const char *dst, const char *tmp);
static void sys_9x_conflict(const char *dst, int entry);

static int enum_value(const char *id, const char *value, DWORD type, char *text,
                      DWORD cap, DWORD *bytes)
{
    int i;
    (void)value; (void)type; (void)bytes;
    for (i = 0; i < devCount; i++) {
        if (inst_eq(id, devs[i].Id)) {
            inst_copy(text, devs[i].Service, cap);
            return 1;
        }
    }
    return 0;
}
static int enum_driver(const char *id, char *driver)
{
    strcpy(driver, id);
    return 1;
}
static void dev_driver_values(DEVREC *d)
{
    int i;
    for (i = 0; i < devCount; i++) {
        if (inst_eq(d->Id, devs[i].Id)) {
            d->InfPathState = devs[i].InfPathState;
            strcpy(d->InfPath, devs[i].InfPath);
            return;
        }
    }
}
static int fixture_pad_store(const char *oem, void *alt, const char *locale,
                             char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, padInstalls ? "oem41.inf" : "oem1.inf") ||
          (opts.Uninstall && inst_eq(oem, "oem41.inf")),
          "the staging record and resulting binding identify the stored package");
    inst_copy(path, "C:\\STORE\\rdcupadx.inf", cap);
    return 1;
}
static int fixture_pad_install(const char *inf, BOOL *reboot)
{
    const char *live = "C:\\WIN\\System32\\Drivers\\rdcupad.sys";
    char p[INST_PATH_CHARS];
    char *slash;
    CHECK(inst_starts(inf, envNow.Major >= 6 ? "C:\\STORE\\" : srcDir),
          "SetupAPI uses the store INF on Vista and immutable media on XP");
    padInstalls++;
    inst_copy(p, inf, sizeof(p));
    slash = strrchr(p, '\\');
    if (slash == NULL) { return 0; }
    strcpy(slash + 1, "rdcupad.sys");
    *reboot = queueNt;
    if (*reboot) {
        inst_copy(queuedFrom, p, sizeof(queuedFrom));
        return 1;
    }
    CopyFileA(inf, "C:\\WIN\\INF\\oem41.inf", 0);
    return CopyFileA(p, live, 0);
}

static BOOL fixture_get_di(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DEVINSTALL_PARAMS_A *ip)
{
    (void)set; (void)data;
    ip->Flags = padInstalls ? (queueNt ? DI_NEEDREBOOT : 0) : DI_NOFILECOPY | DI_NOVCP;
    ip->FlagsEx = INST_FLAGSEX_INSTALLEDDRIVER;
    return 1;
}
static BOOL fixture_set_di(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DEVINSTALL_PARAMS_A *ip)
{
    (void)set; (void)data;
    CHECK((ip->Flags & (INST_DI_ENUMSINGLEINF | DI_FORCECOPY)) ==
          (INST_DI_ENUMSINGLEINF | DI_FORCECOPY) &&
          !(ip->Flags & (DI_NOFILECOPY | DI_NOVCP)) &&
          !(ip->FlagsEx & INST_FLAGSEX_INSTALLEDDRIVER),
          "SetupAPI selects one INF and enables copying from that package");
    inst_copy(padDriverPath, ip->DriverPath, sizeof(padDriverPath));
    return 1;
}
static BOOL fixture_build(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == INST_SPDIT_COMPATDRIVER && padDriverPath[0],
          "build the compatible list from the configured INF");
    padBuild++;
    return 1;
}
static BOOL fixture_destroy_list(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == INST_SPDIT_COMPATDRIVER, "release the compatible driver list");
    padListDestroyed++;
    return 1;
}
static BOOL fixture_call_ci(DI_FUNCTION code, HDEVINFO set, SP_DEVINFO_DATA *data)
{
    BOOL restart;
    (void)set; (void)data;
    if (code == INST_DIF_SELECTBESTCOMPATDRV) {
        CHECK(padBuild > padSelect, "select after building the compatible list");
        padSelect++;
        return 1;
    }
    CHECK(code == DIF_INSTALLDEVICE && envNow.Major < 6 && padSelect > padInstalls,
          "XP runs DIF_INSTALLDEVICE after selecting the compatible driver");
    return fixture_pad_install(padDriverPath, &restart);
}
static BOOL fixture_get_selected(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_W *driver)
{
    (void)set; (void)data;
    return driver->cbSize == sizeof(*driver) && padSelect > padInstalls;
}
static BOOL fixture_di_install(HWND owner, HDEVINFO set, SP_DEVINFO_DATA *data,
                               SP_DRVINFO_DATA_W *driver, DWORD flags, BOOL *reboot)
{
    (void)owner; (void)set; (void)data;
    CHECK(envNow.Major >= 6 && driver->cbSize == sizeof(*driver) && flags == 0 &&
          padSelect > padInstalls, "Vista installs the exact selected driver node");
    return fixture_pad_install(padDriverPath, reboot);
}
static int fixture_api_present(void) { return 1; }
static void uas_routines(void) {}

static const char *const othStores[] = { "Root", "TrustedPublisher" };
typedef struct {
    void *(*Open)(const char *, DWORD, void *, DWORD, const char *);
    int (*Close)(void *, DWORD);
    int (*Add)(void *, DWORD, const BYTE *, DWORD, DWORD, const void **);
    int (*Prop)(const void *, DWORD, void *, DWORD *);
    int (*Delete)(const void *);
    int (*Free)(const void *);
} OTHCRYPT;
static void *cert_open(const char *p, DWORD e, void *h, DWORD flags, const char *name)
{
    (void)p; (void)e; (void)h;
    CHECK(flags == OTH_SYSTEM_STORE_LM, "Setup uses the machine stores");
    if (certOpenError) {
        SetLastError(ERROR_ACCESS_DENIED);
        return NULL;
    }
    return (void *)(inst_eq(name, "Root") ? 1 : 2);
}
static int cert_close(void *st, DWORD flags) { (void)st; (void)flags; return 1; }
static int cert_free(const void *ctx) { (void)ctx; return 1; }
static int cert_add(void *st, DWORD enc, const BYTE *buf, DWORD n, DWORD flags,
                    const void **ctx)
{
    int bit = st == (void *)1 ? 1 : 2;
    CHECK(enc == OTH_ENCODING && n == 3 && memcmp(buf, "new", 3) == 0 &&
          flags == OTH_ADD_NEW, "only verified bytes reach ADD_NEW");
    certAdds++;
    if (certAddError) {
        SetLastError(ERROR_ACCESS_DENIED);
        return 0;
    }
    if (certMask & bit) {
        SetLastError(OTH_E_EXISTS);
        return 0;
    }
    certMask |= bit;
    *ctx = st;
    return 1;
}
static int cert_prop(const void *ctx, DWORD prop, void *sha, DWORD *n)
{
    (void)ctx;
    CHECK(prop == OTH_SHA1_PROP && *n == 20, "record each certificate thumbprint");
    memset(sha, 1, *n);
    return 1;
}
/* Unrecognized input is unsigned. The signed fixture has a foreign first
 * signer and either a valid FD signature, an invalid one, or a read error. */
static int fixtureSigner, signerClosed, signerFreed;
static BOOL signer_query(DWORD object, const void *data, DWORD content, DWORD format,
                         DWORD flags, DWORD *enc, DWORD *outContent, DWORD *outFormat,
                         void **store, HANDLE *msg, const void **context)
{
    const OTHBLOB *blob = (const OTHBLOB *)data;
    (void)flags; (void)enc; (void)outContent; (void)outFormat; (void)store; (void)context;
    CHECK(object == 2 && content == 256 && format == 2 && blob->Data != NULL,
          "read the binary catalog as signed PKCS7");
    if (!fixtureSigner) {
        SetLastError(0x80092009UL);
        return 0;
    }
    *msg = (HANDLE)1;
    return 1;
}
static BOOL signer_param(HANDLE msg, DWORD param, DWORD index, void *data, DWORD *size)
{
    (void)index;
    CHECK(msg != NULL && param == 5 && *size == sizeof(DWORD), "read the signer count");
    *(DWORD *)data = 2;
    return 1;
}
static BOOL signer_verify(HANDLE msg, DWORD stores, void **store, DWORD flags,
                           const FN_SIGNER **signer, DWORD *index)
{
    static const FN_SIGNER foreign = { 1, (const BYTE *)"foreign", 7, NULL, NULL };
#if HAVE_PINNED_FD_CERT
    static const FN_SIGNER fd = { 1, pinnedFdCert, sizeof(pinnedFdCert), NULL, NULL };
#endif
    (void)store;
    CHECK(msg != NULL && stores == 0 && flags == 4 && *index < 2,
          "verify the indexed signer using the message certificate");
    if (*index == 1 && fixtureSigner > 1) {
        SetLastError(fixtureSigner == 2 ? 0x80090006UL :
                     fixtureSigner == 4 ? 0x8009200EUL : ERROR_ACCESS_DENIED);
        return 0;
    }
#if HAVE_PINNED_FD_CERT
    *signer = *index == 1 ? &fd : &foreign;
#else
    *signer = &foreign;
#endif
    return 1;
}
static BOOL signer_close(HANDLE msg) { (void)msg; signerClosed++; return 1; }
static BOOL signer_free(const void *signer) { (void)signer; signerFreed++; return 1; }
static HMODULE inst_sys_load(const char *name)
{
    CHECK(inst_eq(name, "crypt32.dll"), "load the system CryptoAPI library");
    return (HMODULE)1;
}
typedef void (*FIXTURE_PROC)(void);
static FIXTURE_PROC GetProcAddress(HMODULE lib, const char *name)
{
    (void)lib;
    if (inst_eq(name, "CryptQueryObject")) { return (FIXTURE_PROC)signer_query; }
    if (inst_eq(name, "CryptMsgGetParam")) { return (FIXTURE_PROC)signer_param; }
    if (inst_eq(name, "CryptMsgGetAndVerifySigner")) { return (FIXTURE_PROC)signer_verify; }
    if (inst_eq(name, "CryptMsgClose")) { return (FIXTURE_PROC)signer_close; }
    if (inst_eq(name, "CertFreeCertificateContext")) { return (FIXTURE_PROC)signer_free; }
    return NULL;
}
static void FreeLibrary(HMODULE lib) { (void)lib; }

static int other_crypt(OTHCRYPT *c)
{
    certRead++;
    c->Open = cert_open; c->Add = cert_add; c->Close = cert_close;
    c->Free = cert_free; c->Delete = cert_free; c->Prop = cert_prop;
    return 1;
}
static int other_is64(void) { return envNow.Arch == INST_ARCH_AMD64; }
static int other_key_exists(int set)
{ return set == INST_TRUST_FD ? (trustReadFault ? -1 : certOwned != 0) : 0; }
static int other_trust_remove(int set)
{
    CHECK(set == INST_TRUST_FD, "uninstall uses the FD ownership record");
    certMask &= ~certOwned;
    certRemoves++;
    return 1;
}
static int trust_record(int set, const char *sub, const char *name, const char *value)
{
    if (set != INST_TRUST_FD) { return other_key_str(set, sub, name, value); }
    (void)sub;
    CHECK(set == INST_TRUST_FD && strlen(value) == 40, "FD store record has its own key");
    certOwned |= inst_eq(name, "TrustRoot") ? 1 : 2;
    return 1;
}

static int inst_jrnw_delete_uas_9x(const char *path)
{
    FX_FILE *f;
    int gone;
    char *text = wininit_text(wininitIni, &gone);
    int queued = (text != NULL || gone) &&
        inst_jrn_wininit_add_uas(text, path, wininitQueued, sizeof(wininitQueued));

    free(text);
    if (!queued || !delete_at_restart(path)) {
        return 0;
    }
    f = fx_add(wininitIni, oldHash);
    f->bytes = wininitQueued;
    f->size = (DWORD)strlen(wininitQueued);
    return 1;
}
static int own_put_as(const char *src, const char *dst, const char *ext)
{ (void)ext; return CopyFileA(src, dst, 1); }
static int own_put(const char *src, const char *dst)
{
    frontPuts++;
    if (frontLocked && inst_eq(dst, "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys")) {
        return 2;
    }
    return CopyFileA(src, dst, 0);
}
static UINT GetSystemDirectoryA(char *p, UINT cap)
{ inst_copy(p, "C:\\WIN\\System32", cap); return strlen(p); }
static SC_HANDLE OpenSCManagerA(const char *a, const char *b, DWORD access)
{ (void)a; (void)b; (void)access; return (SC_HANDLE)1; }
static SC_HANDLE OpenServiceA(SC_HANDLE scm, const char *name, DWORD access)
{
    (void)scm;
    (void)access;
    CHECK(inst_eq(name, "rdcuas"), "withdrawal opens only the UAS service");
    attrError = ERROR_SERVICE_DOES_NOT_EXIST;
    return uasService || serviceMarked ? (SC_HANDLE)2 : NULL;
}
static int QueryServiceStatus(SC_HANDLE service, SERVICE_STATUS *status)
{
    (void)service;
    status->dwServiceType = SERVICE_KERNEL_DRIVER;
    status->dwCurrentState = serviceRunning ? SERVICE_RUNNING : SERVICE_STOPPED;
    return 1;
}
static int DeleteService(SC_HANDLE service)
{
    (void)service;
    if (serviceMarked) {
        SetLastError(ERROR_SERVICE_MARKED_FOR_DELETE);
        return 0;
    }
    uasService = 0;
    serviceMarked = serviceRunning;
    return 1;
}
static void CloseServiceHandle(SC_HANDLE service) { (void)service; }
static int stScreens;
int inst_eng_cm_only_machine(void) { return 0; }
static void cm_xhci_plan_out(int uninstall) { (void)uninstall; }
static int ask(int kind, const char *text, int retry, int value,
               int defaultYes, const char *def, char *buf, size_t cap)
{
    (void)kind; (void)text; (void)retry; (void)value;
    (void)defaultYes; (void)def; (void)buf; (void)cap;
    return 0;
}
#define stor_hash other_hash
static LONG RegCreateKeyExA(HKEY k, const char *path, DWORD r, char *cls, DWORD opt,
                            DWORD access, void *sa, HKEY *outKey, DWORD *disp)
{
    (void)k; (void)r; (void)cls; (void)sa; (void)disp;
    if (inst_eq(path, PAD_STATE)) {
        *outKey = padReceiptKey;
        return ERROR_SUCCESS;
    }
    if (inst_eq(path, PAD_PENDING)) {
        CHECK(opt == REG_OPTION_VOLATILE && access == KEY_READ,
              "the SetupAPI restart record clears when the hive unloads");
        padPending = 1;
    }
    *outKey = journalHandle;
    return ERROR_SUCCESS;
}
void inst_eng_other_pkg_scope(int set, int row, const char *path, char *text, size_t cap)
{ (void)set; (void)row; (void)path; inst_copy(text, "", cap); }

/* Only the Windows operations needed to test refusal and an unrecordable
 * OEM name are implemented. Neither case may proceed to record or bind. */
static int fixture_stage_copy(const char *path, const char *media, DWORD how,
                              DWORD flags, char *dest, DWORD cap,
                              DWORD *needed, char **component)
{
    (void)needed;
    CHECK(how == SPOST_PATH && !flags && inst_eq(media, "C:\\RDC\\CLASS"),
          "stage the INF from the installed CLASS folder");
    copies++;
    if (failSetupCopy) {
        CHECK(inst_eq(path, "C:\\RDC\\CLASS\\rdcucdc.inf"), "stage the selected class INF");
        attrError = ERROR_ACCESS_DENIED;
        return 0;
    }
    CHECK(inst_eq(path, "C:\\RDC\\CLASS\\rdcuvdu.inf"), "stage the selected webcam INF");
    videoStages += videoFixture;
    inst_copy(dest, "camera.inf", cap);
    *component = dest;
    return 1;
}
static int fixture_update_driver(HWND w, const char *id, const char *path,
                                 DWORD flags, BOOL *reboot)
{
    (void)w; (void)id; (void)path; (void)flags; (void)reboot;
    CHECK(0, "the INF must not reach UpdateDriver");
    return 0;
}
static int cls_staged_set(const char *inf, const char *name)
{ (void)inf; (void)name; CHECK(0, "the INF must not be recorded"); return 0; }
static void cls_bind(const char *inf, const char *path, const char *const *ids)
{
    (void)inf; (void)path; (void)ids;
    if (videoFixture) {
        videoBinds++;
        return;
    }
    CHECK(legacyRefresh, "only the legacy refresh fixture binds normally");
    legacyBinds++;
}
static int vid_nodes_remove(const char *name, int *gone)
{ (void)name; (void)gone; CHECK(0, "the webcam fixture only stages"); return 0; }
static void vid_drop_class(void) { CHECK(0, "the webcam fixture only stages"); }

#define inst_part_carried fixture_part_carried
#undef GetFileAttributesA
#define GetFileAttributesA package_attrs
#undef DeleteFileA
#define DeleteFileA store_delete
#define INST_FLAT_LIST "RDCUINST.LST"
#define INST_FLAT_WORK "RDCUINST.NEW"
#define INST_FLAT_OLD "RDCUINST.OLD"
typedef struct { FILE *List; const char *Dir; int Count; } COPY_CTX;
typedef int (*PKG_EACH)(const char *rel, void *ctx);
static int tagTb = -1, tagNet = -1;
static unsigned flatStageMask = (1U << INST_INF_COUNT) - 1U;
static int offer_9x_selected(const char *rel);
static int fn_carried(int row);
static const char *offerCopy;
static char offerJournal[2048];
static int copiedNow;
static int copyWorkCreated;
static int CreateDirectoryA(const char *dir, void *attributes)
{
    (void)dir;
    (void)attributes;
    copyWorkCreated = 1;
    return 0;
}
static int devicepath_update(const char *dir)
{
    (void)dir;
    CHECK(0, "the up-to-date copy requires no DevicePath withdrawal");
    return 0;
}
static int legacy_dir(char *p, size_t n);
static void local_remove(const char *p);
static int fn_remove_needed(int row);
static int cls_unit_copied(int u, int k);
static int vid_leave_copy(void);
static void vid_stage(void);
static void cls_stage(void);
static int make_local_copy(void)
{
    int row = fnReleaseRow;
    CHECK(inst_fn_release(row), "copy loop scopes media to the current row");
    mediaCopies[row]++;
    sprintf(srcDir, "C:\\MEDIA\\%s", instFn[row].Id);
    return row != releaseCopyFailure;
}

static int fn_9x_offer_fits(const char *dir, const char *rel);
static int dp_9x_max(void) { return envNow.Minor == 90 ? 259 : 280; }
static int ehci_in(void) { return stkCount != 0; }
static void out_flush(void) {}
static int ehci_install_one(const char *id, const char *inf, const char *name,
                            const char *say, const char *want)
{
    (void)id; (void)inf; (void)name; (void)say; (void)want;
    ehciInstalls++;
    return 1;
}
#define other_key_str trust_record
static int releaseTableFixture;
static char oversizedReleaseName[81];
static const char *const extraReleaseMembers[] = {
    "rdcupadx.inf", "rdcupad.sys", "rdcupad.cat", "extra.cat"
};

static const char *fixture_release_file(int row, const INST_ENV *env, int i)
{
    if (releaseTableFixture == 1) {
        return NULL;
    }
    if (releaseTableFixture == 2) {
        return i < (int)(sizeof(extraReleaseMembers) / sizeof(extraReleaseMembers[0])) ?
               extraReleaseMembers[i] : NULL;
    }
    if (releaseTableFixture == 3) {
        return i == 0 ? oversizedReleaseName : NULL;
    }
    return inst_fn_release_file(row, env, i);
}

#define inst_fn_release_file fixture_release_file
#define INST_CM_DRP_DRIVER 0x0000000AUL
#define INST_DI_FLAGSEX_ALLOWEXCLUDEDDRVS 0x00000800UL
typedef DWORD ULONG;
static void s98_dev_routines(void) {}
static void inf_only_refresh_nt(int row, const char *inf, const char *oem);
static void inf_only_refresh_9x(int row, const char *inf);
static void fn_notify_io(void *ctx);
/* The route uses fixture bindings and install APIs, with real INF
 * comparisons, staging, applicability and dispatch. */
static const char *refreshCache;
static int refreshReboot, refreshFail, refreshMoved, refreshName, refreshLostOwner;
static unsigned refreshFail9x;

static BOOL refresh_inf_info(LPCVOID path, DWORD mode, PVOID buf, DWORD size, PDWORD need)
{
    const char *filename = (const char *)path;
    DWORD required = (DWORD)strlen(filename) + 1;

    CHECK(mode == INFINFO_INF_NAME_IS_ABSOLUTE, "query the live OEM INF by absolute path");
    if (need != NULL) {
        *need = required;
    }
    if (buf != NULL) {
        CHECK(size == required, "allocate the requested SetupAPI buffer");
        memcpy(buf, path, required);
    }
    return TRUE;
}

static BOOL refresh_query_original(PVOID buf, UINT index, PVOID alt, INF_ONLY_ORIGINAL *info)
{
    const char *filename = (const char *)buf;

    CHECK(index == 0 && alt == NULL && info->Size == sizeof(*info),
          "query the first INF in the SetupAPI information buffer");
    refreshProofReads++;
    if (!inst_eq(filename, "C:\\WIN\\INF\\oem11.inf")) {
        return FALSE;
    }
    inst_copy(info->Inf, refreshOriginal, sizeof(info->Inf));
    return TRUE;
}

static FARPROC proc(void *module, const char *dll, const char *name)
{
    (void)module;
    CHECK(inst_eq(dll, "setupapi"), "look up OEM INF metadata in SetupAPI");
    if (!refreshName) {
        return NULL;
    }
    if (inst_eq(name, "SetupGetInfInformationA")) {
        return (FARPROC)refresh_inf_info;
    }
    CHECK(inst_eq(name, "SetupQueryInfOriginalFileInformationA"), "look up the original INF query");
    return (FARPROC)refresh_query_original;
}
static int refresh_install(const char *id, const char *inf, BOOL *reboot)
{
    int index = atoi(id);

    CHECK(inst_eq(id, "1") || inst_eq(id, "2"),
          "NT refresh targets only an owned changed instance");
    CHECK(inst_starts(inf, "C:\\STORE\\") || inst_starts(inf, "C:\\RDC\\CLASS\\"),
          "NT refresh uses the verified selected INF");
    refreshCalls |= 1U << index;
    if (refreshFail) {
        return 0;
    }
    *reboot = refreshReboot;
    if (!refreshNoReadback) {
        refreshBinding[index] = "oem41.inf";
    }
    return 1;
}
static const char *refreshInstance;
static char refreshInf[INST_PATH_CHARS];
static unsigned refreshBuilt, refreshSelected, refreshReleased;
static BOOL refresh_get_di(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DEVINSTALL_PARAMS_A *ip)
{
    (void)set; (void)data;
    ip->FlagsEx = INST_FLAGSEX_INSTALLEDDRIVER;
    ip->Flags = DI_NOFILECOPY | DI_NOVCP | (refreshReboot ? DI_NEEDRESTART : 0);
    return 1;
}
static BOOL refresh_set_di(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DEVINSTALL_PARAMS_A *ip)
{
    (void)set; (void)data;
    CHECK((ip->Flags & INST_DI_ENUMSINGLEINF) &&
          !(ip->Flags & (DI_NOFILECOPY | DI_NOVCP)) &&
          (ip->FlagsEx & INST_DI_FLAGSEX_ALLOWEXCLUDEDDRVS) &&
          !(ip->FlagsEx & INST_FLAGSEX_INSTALLEDDRIVER),
          "only the selected INF is used for the device install");
    inst_copy(refreshInf, ip->DriverPath, sizeof(refreshInf));
    return 1;
}
static BOOL refresh_build(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == INST_SPDIT_COMPATDRIVER, "build a per-instance compatible list");
    refreshBuilt++;
    return 1;
}
static BOOL refresh_release(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == INST_SPDIT_COMPATDRIVER, "destroy the compatible list");
    refreshReleased++;
    return 1;
}
static BOOL refresh_get_selected(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_W *driver)
{
    (void)set; (void)data;
    return driver->cbSize == sizeof(*driver) && refreshSelected == refreshBuilt;
}
static BOOL refresh_call_ci(DI_FUNCTION fn, HDEVINFO set, SP_DEVINFO_DATA *data)
{
    BOOL restart;
    (void)set; (void)data;
    if (fn == INST_DIF_SELECTBESTCOMPATDRV) {
        CHECK(refreshBuilt == refreshSelected + 1, "select from the single INF list");
        refreshSelected++;
        if (refreshLostOwner) {
            refreshOriginal = "different.inf";
        }
        return 1;
    }
    CHECK(fn == DIF_INSTALLDEVICE && envNow.Major < 6 &&
          refreshSelected == refreshBuilt, "NT 5.x installs the selected driver");
    return refresh_install(refreshInstance, refreshInf, &restart);
}
static BOOL refresh_di_install(HWND owner, HDEVINFO set, SP_DEVINFO_DATA *data,
                               SP_DRVINFO_DATA_W *driver, DWORD flags, BOOL *reboot)
{
    (void)owner; (void)set; (void)data;
    CHECK(envNow.Major >= 6 && driver->cbSize == sizeof(*driver) &&
          flags == 0 && refreshSelected == refreshBuilt,
          "Vista and later install one explicitly selected driver node");
    return refresh_install(refreshInstance, refreshInf, reboot);
}
static int helper_job(int job, const DEVREC *d, const char *inf, int force,
                      INST_DI_RESULT *r)
{
    int index;

    (void)r;
    if (!refreshActive) {
        ehciInstalls++;
        return INST_DI_V_INSTALLED_RESTART;
    }
    index = atoi(d->Id);
    CHECK(job == INST_DI_INSTALL && force && (index == 1 || index == 2),
          "9x force targets only an owned changed instance");
    refreshCalls |= 1U << index;
    if (refreshHelperLost) {
        helperState = -1;
    }
    if (refreshFail9x & (1U << index)) {
        return INST_DI_V_FAILED;
    }
    if (!refreshNoReadback) {
        CHECK(CopyFileA(inf, refreshCache, 0), "SetupX can update a shared INF copy");
        fx_file(refreshCache)->bytes = fx_file(inf)->bytes;
        fx_file(refreshCache)->size = fx_file(inf)->size;
    }
    return refreshReboot ? INST_DI_V_INSTALLED_RESTART : INST_DI_V_INSTALLED;
}

#include "ext_eng_body.h"
#undef inst_fn_release_file
#undef other_key_str
#undef DeleteFileA
#define DeleteFileA fx_delete
#undef GetFileAttributesA
#define GetFileAttributesA fx_attrs
#undef inst_part_carried

static int runChanging, removedTree, cleanedSettings, keptRetry, forgotDir;
static int ownNames, serviceSweep, otherSweep, pfwSweep;
static int fixtureUasFailed, fixtureUasDeferred, fixtureOtherFailed;
typedef struct { char Exe[1], Bak[1], Tmp[1], Del[1]; } TRAY_PATHS;

static int legacy_dir(char *p, size_t n) { inst_copy(p, "C:\\LEGACY", n); return 1; }
static void tray_remove(void) { removedTree++; flagChanged = 1; }
static int tray_paths_in(const char *p, TRAY_PATHS *t) { (void)p; (void)t; return 0; }
static int mw_values_remove(void) { cleanedSettings++; return 1; }
static void arp_write(int incomplete) { keptRetry += incomplete; }
static int arp_remove(void) { return 1; }
static int forget_dir(void) { forgotDir++; return 1; }
static void dir_remove(const char *path) { (void)path; }
static int fixture_attrs_absent(const char *p) { (void)p; return -1; }

static int nothing_pending(void) { return 1; }
static void take_back_read(void) {}
static void take_back_lines(void) {}
static int cm_xhci_filters(int a, int b, void *c, int d)
{ (void)a; (void)b; (void)c; (void)d; return 0; }
static int mk_remove(void) { return 1; }
static int is_filter_host(const DEVREC *d) { (void)d; return 0; }
static int in_remove_set(const DEVREC *d) { (void)d; return 0; }
static int unfilter_nt(HDEVINFO s, DEVREC *d) { (void)s; (void)d; return 1; }
static int find_in_set(HDEVINFO s, const char *id, SP_DEVINFO_DATA *d)
{
    (void)s;
    if (refreshOriginal != NULL) {
        refreshInstance = id;
        d->cbSize = sizeof(*d);
        return inst_eq(id, "1") || inst_eq(id, "2");
    }
    CHECK(inst_eq(id, "owned"), "only the owned present instance reaches SetupAPI");
    d->cbSize = sizeof(*d);
    return inst_eq(id, "owned");
}
static int remove_nt(HDEVINFO s, DEVREC *d) { (void)s; (void)d; return 1; }
static int fixture_remove_uas(int *handled)
{
    *handled = fixtureUasFailed || fixtureUasDeferred;
    flagSteps |= fixtureUasFailed;
    flagRestart |= fixtureUasDeferred;
    return fixtureUasDeferred ? 2 : !fixtureUasFailed;
}
static int fixture_sweep_oem(const char *name, DWORD flags, void *unused)
{
    char path[INST_PATH_CHARS];
    (void)unused;
    CHECK_EQ(flags, 0, "the ordinary INF sweep never forces removal");
    join(path, sizeof(path), sweepDir, name);
    CHECK(file_state(path), "the ordinary sweep removes an existing OEM INF");
    return fx_delete(path);
}

static void sweep_inf(const char *path, char *bytes)
{
    FX_FILE *f = fx_add(path, oldHash);
    f->bytes = bytes;
    f->size = (DWORD)strlen(bytes);
}
static int mk_inventory(int a, int *left) { (void)a; *left = 0; return 1; }
static void remove_services_and_files(int handled)
{ CHECK_EQ(handled, fixtureUasFailed, "legacy service sweep respects UAS ownership"); serviceSweep++; }
static void hlpr_node_remove(void) {}
static int copies_remove_all(void)
{
    if (releaseFixture) {
        CHECK(!releaseSelection[INST_FN_GAMEPAD][0] && !inStore,
              "uninstall withdraws the release row before purging its media");
        copies_remove("C:\\LEGACY", 1);
    }
    return 1;
}
static int cddb_service_scrub(void) { return 1; }
static int fixture_other_uninstall(void) { otherSweep++; return !fixtureOtherFailed; }
static int pfw_run(int mode) { (void)mode; pfwSweep++; return 1; }
static int names_reconcile(int remove) { ownNames += remove; return 1; }

#undef GetFileAttributesA
#define GetFileAttributesA fixture_attrs_absent
#define fn_remove_owned_uas fixture_remove_uas
#define other_uninstall fixture_other_uninstall
#include "ext_eng_uninstall_body.h"
#undef other_uninstall
#undef fn_remove_owned_uas
#undef GetFileAttributesA
#define GetFileAttributesA fx_attrs

typedef struct {
    char text[8192];
} TEXTBUF;
static int storShown;
static char dirChoice[INST_PATH_CHARS] = "C:\\RDC";
static void tb_add(TEXTBUF *t, const char *s) { strcat(t->text, s); }
#include "ext_summary_body.h"

static void reset(int nt)
{
    int i;
    fixtureUasDeferred = 0;
    fx_reset();
    shortToolDir = NULL;
    shortToolCalls = failInfWrite = partialInfWrites = 0;
    un9xCount = uasDisk = failPlacedDelete = unreadUasSelection = 0;
    memset(uasNodes, 0, sizeof(uasNodes));
    strcpy(toolDir, "C:\\RDC");
    strcpy(dirChoice, toolDir);
    for (i = 0; i < INST_INF_COUNT; i++) {
        free(infText[i]);
        infText[i] = NULL;
    }
    root[0] = uasStagedInf[0] = '\0';
    versionedUas = uasImageKept = devCount = 0;
    offeredImageVersion = installedImageVersion = 0;
    hlprOwed = 0;
    scanOk = lastScanOk = 1;
    devTruncated = trustReadFault = receiptDeleteFault = receiptPruneFault = 0;
    padPending = padInstalls = padRename = padPendingFault = 0;
    padReceiptId[0] = '\0';
    padStageRefresh = padSelect = padBuild = padListDestroyed = 0;
    padDriverPath[0] = '\0';
    certRead = certAdds = certMask = certOwned = certRemoves = 0;
    certOpenError = certAddError = staleService = receiptDeletes = trustDeletes = 0;
    padNtMpDriver = padInfSection = NULL;
    padImagePath = "System32\\Drivers\\rdcupad.sys";
    applyImagePath = monitorDriver = NULL;
    applyQueuedNt[0] = applyQueued9x[0] = '\0';
    frontLocked = frontUndoFails = frontQueueFails = frontQueueRecovery = storageFixture = 0;
    videoFixture = videoBinds = videoStages = 0;
    frontQueued[0] = frontOld[0] = imageOldRecord[0] = applyArchiveTag[0] = '\0';
    unlocks = queue9x = realRecovery = residentFixture = renameEntry = 0;
    uasService = serviceRunning = frontPuts = 0;
    scanCalls = imageLocked = queueDeletes = serviceMarked = deferFails = storeRefuse = 0;
    pendingDelete[0] = '\0';
    recoveryIntent[0] = '\0';
    uasVersion[0] = uasVersion[2] = uasVersion[3] = 0;
    uasVersion[1] = 1;
    memset(groupVerdict, 0, sizeof(groupVerdict));
    memset(&opts, 0, sizeof(opts));
    memset(pkgs, 0, sizeof(pkgs));
    memset(&fnChoice, 0, sizeof(fnChoice));
    memset(fnHad, 0, sizeof(fnHad));
    memset(fnMissing, 0, sizeof(fnMissing));
    memset(fnServed, 0, sizeof(fnServed));
    memset(fnRecoveryBlocked, 0, sizeof(fnRecoveryBlocked));
    memset(infFailedRun, 0, sizeof(infFailedRun));
    memset(infTrap, 0, sizeof(infTrap));
    tbStaged = netStaged = 0;
    memset(clsBase, 0, sizeof(clsBase));
    strcpy(srcDir, "C:\\LOCAL");
    oldToolDir[0] = selectedPath[0] = startedToken[0] = startedSource[0] = '\0';
    fnReady = 1;
    vidStaged = vidRead = vidWay = vidCarried = 0;
    memset(clsPut, 0, sizeof(clsPut));
    clsKeepOld = subRemoved = classRemoved = classStagingRefused = otherInf = 0;
    pendingRow = secondPending = pendingFails = holdCount = releaseCount = 0;
    retiringValue[0] = placedHash[0] = selectedImageHash[0] = previousImageHash[0] = queuedFrom[0] = '\0';
    catalogMarked = queueNt = uasQueued = uasParentReady = bridgeRuns = 0;
    strcpy(pkgDir, "C:\\PKG");
    memset(groupStale, 0, sizeof(groupStale));
    memset(staleOwed, 0, sizeof(staleOwed));
    memset(autoRestage, 0, sizeof(autoRestage));
    memset(restagePending, 0, sizeof(restagePending));
    memset(restageNew, 0, sizeof(restageNew));
    memset(restageOk, 0, sizeof(restageOk));
    memset(trapOem, 0, sizeof(trapOem));
    memset(trapUnknown, 0, sizeof(trapUnknown));
    restageFixture = restageRecords = restageWrites = restageBadCat = 0;
    restageStoreUnread = restageInstalled = ehciQueuedCount = 0;
    ehciPendingSize = 0;
    hlprState = 1;
    stkRead = ehciRestagePlanned = 0;
    memset(stkActs, 0, sizeof(stkActs));
    memset(&stkEhci, 0, sizeof(stkEhci));
    stkCount = ehciInstalls = ehciLockFailed = helperState = helperRan = 0;
    storBridgeOk = storFrontDone = 0;
    nusbHaveDriver = uasInclude = carriesUas = 0;
    osKind = INST_OS_FULL;
    memset(&nusbRes, 0, sizeof(nusbRes));
    storHere = storHalf = choiceTest = fitLimited = staged9x = 0;
    stagedFolder[0] = '\0';
    usbInclude = clsRead = 1;
    memset(&envNow, 0, sizeof(envNow));
    envNow.Nt = nt; envNow.Major = 4; envNow.Minor = 10;
    envNow.Arch = INST_ARCH_X86;
    memset(oth, 0, sizeof(oth));
    oth[INST_SET_EXT].Pkg = pkgs;
    oth[INST_SET_EXT].State = INST_OTHER_CARRIED;
    oth[INST_SET_EXT].PkgCount = 2;
    oth[INST_SET_EXT].Include = 1;
    strcpy(pkgs[0].Id, chip);
    strcpy(pkgs[1].Id, sibling);
    pkgs[0].Eligible = pkgs[1].Eligible = pkgs[1].Tick = pkgs[1].Wanted = 1;
    completed[0] = completed[1] = 1;
    stageCount = copies = withdrawAll = fnRemoved = 0;
    stagedRow = -1;
    othDriver = NULL;
    txFixture = anchorWrites = intentWrites = selectionWrites = uasRestageFixture = 0;
    pendingReadFault = pendingRename = serviceKeyReadFault = releaseFindFault = 0;
    fixtureSigner = signerClosed = signerFreed = 0;
    mediaHashFault = NULL;
    releaseFixture = mediaPurges = mediaInventoryUnreadable = devTruncated = mediaDeletionBlocked = 0;
    releaseCopyFailure = -1;
    mediaScanSize = 0;
    memset(mediaCopies, 0, sizeof(mediaCopies));
    memset(releaseSelection, 0, sizeof(releaseSelection));
    installDirStatus = ERROR_FILE_NOT_FOUND;
    installDir = "";
    selection[0] = intent[0] = oldRecord[0] = imageOldRecord[0] = catalogOldRecord[0] = '\0';
    selectionUnreadable = 0;
    fnBegan = fnRecovered = classOwned = stagedReads = journalQueries = journalCloses = 0;
    stagedOpen = journalOpen = ERROR_FILE_NOT_FOUND;
    transactionOpen = transactionQuery = ERROR_SUCCESS;
    transactionType = REG_SZ;
    failSetupCopy = 0;
    stageReadback = NULL;
    journalInfo = journalDelete = ERROR_SUCCESS;
    journalValues = journalSubkeys = 0;
    flagChanged = flagSteps = flagRestart = flagFailed = 0;
    offerJournal[0] = '\0';
    inStore = 1;
    rejectDelete = deleteAt = pnfPresent = 0;
    memset(&api, 0, sizeof(api));
    api.CopyOem = setup_copy;
    api.UninstallOem = store_remove;
    api.EnumInfo = api.GetInstanceId = fixture_api_present;
    api.GetDiParams = fixture_get_di;
    api.CallCi = fixture_call_ci;
    api.GetClassDevs = fixture_devices;
    api.Destroy = fixture_destroy;
    s98dev.Build = fixture_build;
    s98dev.Destroy = fixture_destroy_list;
    s98dev.SetDi = fixture_set_di;
    s98dev.GetSelW = fixture_get_selected;
    s98dev.DiInstall = fixture_di_install;
    memset(ledger, 0, sizeof(ledger));
    ledgerCount = 2;
    strcpy(ledger[0].Path, dst); strcpy(ledger[0].Hash, oldHash); ledger[0].Done = 1;
    strcpy(ledger[1].Path, keepDst); strcpy(ledger[1].Hash, oldHash); ledger[1].Done = 1;
    fx_add(dst, oldHash);
    fx_add(keepDst, oldHash);
    devicePath[0] = '\0';
}

static void publication(int nt)
{
    stageCount = 2;
    if (nt) {
        strcpy(stageName[0], rel);
        strcpy(stageName[1], keepRel);
        sprintf(stageData[0], "own %s oem1.inf", oldHash);
        sprintf(stageData[1], "own %s oem2.inf", oldHash);
    } else {
        strcpy(stageName[0], folder);
        strcpy(stageName[1], keepFolder);
        strcpy(stageData[0], "DevicePath");
        strcpy(stageData[1], "DevicePath");
        sprintf(devicePath, "C:\\WIN\\INF;%s;%s", folder, keepFolder);
    }
}

static void summary_cases(void)
{
    char line[512];
    reset(1);
    strcpy(pkgs[1].Desc, "Sibling adapter");
    CHECK(!inst_eng_other_summary(0, 0, dir, line, sizeof(line)),
          "no external Summary section with USB drivers off");
    CHECK(inst_eng_other_summary(1, 0, "C:\\New", line, sizeof(line)) &&
          strstr(line, "copied to C:\\New\\EXTDRV.") != NULL,
          "selected external set has a destination");
    CHECK(inst_eng_other_summary(1, 1, dir, line, sizeof(line)) && !line[0],
          "unticked eligible package omitted");
    CHECK(inst_eng_other_summary(1, 2, dir, line, sizeof(line)) &&
          strcmp(line, "serial/sibling: Sibling adapter") == 0,
          "selected package described");
    pkgs[1].Eligible = 0;
    CHECK(inst_eng_other_summary(1, 2, dir, line, sizeof(line)) && !line[0],
          "package for another system omitted even with a retained tick");
    CHECK(!inst_eng_other_summary(1, 3, dir, line, sizeof(line)),
          "end of package lines");
    oth[INST_SET_EXT].Include = 0;
    CHECK(inst_eng_other_summary(1, 0, dir, line, sizeof(line)) &&
          strstr(line, "not copied.") != NULL, "carried set with no choices");
    oth[INST_SET_EXT].State = INST_OTHER_ABSENT;
    CHECK(!inst_eng_other_summary(1, 0, dir, line, sizeof(line)),
          "absent external set omitted");
}

static void copy_stage_cases(void)
{
    static const char missing[] = "serial/chip/companion.sys";
    OTHSET *o = &oth[INST_SET_EXT];
    OTHFILE files[3];
    INST_STAGE_LINE stages[2];
    FX_FILE *payload;

    reset(0);
    memset(files, 0, sizeof(files));
    memset(stages, 0, sizeof(stages));
    strcpy(files[0].Rel, rel);
    strcpy(files[1].Rel, missing);
    strcpy(files[2].Rel, keepRel);
    strcpy(files[0].Hash, oldHash);
    strcpy(files[1].Hash, newHash);
    strcpy(files[2].Hash, oldHash);
    strcpy(stages[0].Inf, rel);
    strcpy(stages[1].Inf, keepRel);
    stages[0].Stage = stages[1].Stage = 1;
    stages[0].Systems = stages[1].Systems = 1;
    o->Files = files;
    o->Count = 3;
    o->Stage = stages;
    o->StageCount = 2;
    o->StageOn = 1;
    strcpy(o->Src, "C:\\PKG");
    pkgs[0].Tick = pkgs[0].Wanted = 1;
    pkgs[0].Infs = pkgs[1].Infs = 1;
    fx_file(dst)->bytes = fx_file(keepDst)->bytes = "old";
    fx_file(dst)->size = fx_file(keepDst)->size = 3;

    other_run_set(INST_SET_EXT);
    CHECK(pkgs[0].CopyFailed && pkgs[0].Failed == 1 && !pkgs[0].Staged,
          "a failed companion copy bars even an intact INF from staging");
    CHECK(pkgs[1].Staged == 1 && !pkgs[1].Failed && o->StagedNow == 1,
          "the other package still stages");

    payload = fx_add("C:\\PKG\\serial\\chip\\companion.sys", newHash);
    payload->bytes = "new";
    payload->size = 3;
    other_run_set(INST_SET_EXT);
    CHECK(!pkgs[0].CopyFailed && !pkgs[0].Failed && pkgs[0].Staged == 1,
          "a successful retry clears the failure and stages the package");
}

static void storage_plan_cases(void)
{
    char line[240], note[240];
    int offered, tick;

    reset(0);
    storHere = 1;
    nusbHaveDriver = 0;
    CHECK(inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)) &&
          strstr(line, "not carried in this package") != NULL,
          "show an omission, rather than removal, without an earlier storage row");
    fnHad[INST_FN_STORAGE] = 1;
    fnChoice.Tick[INST_FN_STORAGE] = 1;
    CHECK(inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)) &&
          strstr(line, "selected for removal") != NULL,
          "the plan describes the earlier storage row's removal");
    CHECK(inst_eng_stor_state(&offered, &tick, note, sizeof(note)) &&
          !offered && !tick && inst_eq(note, line),
          "Components displays the removal without an install choice");
    inst_eng_stor_short(note, sizeof(note));
    CHECK(inst_eq(note, line) && inst_eng_stor_summary_final(),
          "the storage Summary line is final when it describes removal");
    nusbHaveDriver = 1;
    CHECK(!inst_eng_stor_summary_final(), "ordinary storage notes still appear in Summary");
}

static void nusb_kept_plan(void)
{
    static char *const switches[] = { "/storage", "/nostorage" };
    static const char kept[] = "NUSB's USB storage found and kept";
    char line[400];
    int i, offered, tick, tier, way;
    char *args[3];

    args[0] = "setup";
    args[2] = "/nouas";
    for (i = 0; i < 2; i++) {
        reset(0);
        storHere = storHalf = nusbHaveDriver = 1;
        nusbRes.Outcome = NUSB_COHERENT;
        nusbRes.Part[NUSB_PART_STOR] = NUSB_PS_WHOLE;
        fnServed[INST_FN_STORAGE] = 1;
        args[1] = switches[i];
        CHECK_EQ(inst_parse_args(3, args, &opts, line, sizeof(line)), 0,
                 "storage switch parses on 98 SE");
        CHECK(fn_read() && opts.ChoiceCount == 1 &&
              inst_eq(opts.Choice[0].Id, "rdcuas"),
              "Setup accepts the storage switch and preserves the UAS choice");
        sprintf(line, "storage: %s ignored", switches[i]);
        CHECK(strstr(output, line) != NULL, "the ignored switch is logged");
        CHECK(inst_eng_stor_state(&offered, &tick, line, sizeof(line)) ==
              INST_STOR_INFO && !offered && !tick && inst_eq(line, kept),
              "complete NUSB shows just the approved note, even with an old INF hint");
        CHECK(!inst_eng_fn_state(INST_FN_STORAGE, &tier, &tick, &way) &&
              !inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)),
              "storage is absent from the Function page, console questions and plan group");
        inst_eng_stor_summary(line, sizeof(line));
        CHECK(inst_eq(line, kept), "Summary uses the approved line without a heading");
        output[0] = '\0';
        stor_print_plan();
        sprintf(line, "%s\n\n", kept);
        CHECK(inst_eq(output, line), "console plan has one plain storage line");
        pdr_install();
        stor_front_install();
        CHECK(!fnBegan && !fnRemoved && !frontPuts && !storBridgeOk,
              "neither switch can start the storage transaction or publish its driver");
    }

    reset(0);
    txFixture = 1;
    nusbHaveDriver = storHere = 1;
    nusbRes.Outcome = NUSB_CLEAN;
    CHECK(fn_read() &&
          inst_eng_stor_state(&offered, &tick, line, sizeof(line)) ==
          INST_STOR_BOX && offered && tick && storChosen &&
          stor_will_install(), "absent NUSB selects the RDC storage front end");
    reset(0);
    txFixture = 1;
    nusbHaveDriver = storHere = 1;
    nusbRes.Outcome = NUSB_UNKNOWN;
    fnServed[INST_FN_STORAGE] = -1;
    CHECK(fn_read() && inst_eng_stor_state(&offered, &tick, line, sizeof(line)) ==
          INST_STOR_BOX && !offered && strstr(line, "incomplete or mixed") &&
          !stor_will_install(), "mixed storage still reports the finding and does not stage");
}

static void selection_seed_cases(void)
{
    OTHSET *o = &oth[INST_SET_EXT];
    INST_OTHPKG_VIEW v;
    char line[256];
    char *clear[] = { "setup", "/nodrv:serial/sibling" };
    char *select[] = { "setup", "/drv:serial/sibling" };
    int nt;

    reset(1);
    pkgs[1].Wanted = pkgs[1].Tick = 0;
    CHECK(fn_read() && !pkgs[1].Wanted && !pkgs[1].Tick,
          "a completion record without owned files does not seed a selection");

    reset(1);
    pkgs[1].Owned = 1;
    pkgs[1].Eligible = pkgs[1].Wanted = pkgs[1].Tick = 0;
    o->Include = o->StageOn = 0;
    CHECK(fn_read() && pkgs[1].Wanted && !pkgs[1].Tick &&
          !o->Include && !o->StageOn,
          "an owned selection for another system does not stage");
    CHECK_EQ(inst_parse_args(2, clear, &opts, line, sizeof(line)), 0,
             "parse individual clear for an other-system package");
    CHECK(!fn_read(), "individual clear still refuses another system's package");

    for (nt = 0; nt <= 1; nt++) {
        reset(nt);
        publication(nt);
        o->Include = o->StageOn = 0;
        pkgs[0].Owned = pkgs[1].Owned = 1;
        pkgs[1].Wanted = pkgs[1].Tick = 0;
        if (nt) {
            o->EarlierUnknown = 1;
        } else {
            fitLimited = 1;
            pkgs[0].Tick = pkgs[1].Tick = 1;
        }
        other_block();
        CHECK(pkgs[1].Blocked && (nt || pkgs[1].Unfit[0]),
              "fixture reads a staging bar before the choices are seeded");
        pkgs[0].Wanted = pkgs[0].Tick = pkgs[1].Wanted = pkgs[1].Tick = 0;
        CHECK(fn_read(), "engine reads the installed selections");
        CHECK(pkgs[1].Wanted && !pkgs[1].Tick,
              "an installed blocked or unfit package is retained without staging");
        CHECK(o->Include == !nt && o->StageOn == !nt && pkgs[0].Tick == !nt,
              "only a stageable earlier selection seeds staging and inclusion");
        CHECK(inst_eng_other_pkg(INST_SET_EXT, 1, &v) && v.Wanted && !v.Tick &&
              inst_eng_ext_line(1, line, sizeof(line)) &&
              strstr(line, "selection retained") != NULL,
              "the External page exposes the retained choice and its restriction");

        CHECK_EQ(inst_parse_args(2, select, &opts, line, sizeof(line)), 0,
                 "parse individual select");
        CHECK(!fn_read(), "the console refuses to select the barred package");
        CHECK(!inst_eng_other_pkg_tick(INST_SET_EXT, 1, 1),
              "the window cannot tick a barred package for staging");
        if (nt) {
            CHECK_EQ(inst_parse_args(2, clear, &opts, line, sizeof(line)), 0,
                     "parse individual clear");
            CHECK(fn_read() && !pkgs[1].Wanted && pkgs[0].Wanted,
                  "console clears only the named barred selection");
        } else {
            CHECK(inst_eng_other_pkg_tick(INST_SET_EXT, 1, 0) && !pkgs[1].Wanted,
                  "window clears the retained selection while it is still barred");
        }
        other_run();
        CHECK(!completed[1] && !file_state(keepDst) && completed[0] == 1,
              "explicit clear withdraws only the named package");
    }
}

static void cleared_basic_cases(void)
{
    int nt;
    for (nt = 0; nt <= 1; ++nt) {
        int row = nt ? 4 : 0;
        reset(nt);
        envNow.Major = nt ? 5 : 4;
        envNow.Minor = nt ? 1 : 10;
        inst_fn_first(&fnChoice, &envNow, fnServed, 0, NULL);
        CHECK_EQ(fnChoice.Tick[row], nt, "only the Basic NT floppy starts ticked");
        opts.ChoiceCount = 1;
        opts.Choice[0].Tier = INST_TIER_BASIC;
        inst_fn_apply(&fnChoice, &envNow, &opts, NULL);
        CHECK(!fnChoice.Tick[row], "/nobasic clears the Basic floppy");
        fn_install_row(row);
        CHECK(!fnBegan && !fnRecovered && !fnRemoved && !flagSteps && !flagFailed,
              "cleared fresh floppy skips recovery and removal");
    }
}

static void journal_cases(void)
{
    static const LONG missing[] = { ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND };
    const int row = 4;
    char copy[INST_PATH_CHARS], source[INST_PATH_CHARS], dir[INST_PATH_CHARS];
    int i, gone, hold = 0;

    join(dir, sizeof(dir), toolDir, INST_CLS_DIR);
    join(copy, sizeof(copy), dir, instCls[row].Inf);
    join(source, sizeof(source), pkgDir, instCls[row].Inf);
    for (i = 0; i < (int)(sizeof(missing) / sizeof(missing[0])); ++i) {
        reset(1);
        stagedOpen = journalOpen = missing[i];
        CHECK_EQ(fn_journal_state(row, "plan", 0), 0, "missing journal key is absent");
        fn_recover_row(row, &hold);
        fn_install_row(row);
        CHECK(stagedReads == 1 && !journalQueries && !journalCloses &&
              !fnRecovered && !fnRemoved && !flagSteps && output[0] == '\0',
              "cleared NT row skips removal when the journal and staging keys are absent");

        classOwned = 1;
        fx_add(copy, oldHash);
        fx_add(source, oldHash);
        fn_install_row(row);
        CHECK(fnRecovered == 1 && fnRemoved == 1 && !file_state(copy) &&
              !flagSteps && !journalQueries && !journalCloses,
              "missing transaction keys permit withdrawal of an owned CLASS copy");
    }

    reset(1);
    stagedOpen = ERROR_ACCESS_DENIED;
    fn_install_row(row);
    CHECK(stagedReads == 2 && fnRecovered == 1 && fnRemoved == 1 && flagSteps &&
          strstr(output, "kept; recovery remains"),
          "an unreadable staging key keeps the NT row on the removal path");

    reset(1);
    journalOpen = ERROR_ACCESS_DENIED;
    CHECK_EQ(fn_journal_state(row, "plan", 0), -1, "denied journal open is unreadable");
    CHECK(!journalQueries && !journalCloses && strstr(output, "journal plan: RegOpenKeyExA"),
          "log a failed open without querying or closing the key");
    fn_recover_row(row, &hold);
    CHECK(!fnRecovered, "pre-plan pass skips recovery on an unreadable key");
    CHECK(fn_remove_needed(row), "an unreadable journal still needs removal checks");
    CHECK(!fn_unstage_versions(row, NULL) && !fn_prune_key(INST_DIR_KEY "\\Class\\Drivers", &gone) &&
          !gone, "withdrawal preserves unreadable keys");

    reset(1);
    journalOpen = ERROR_SUCCESS;
    CHECK_EQ(fn_journal_state(row, "plan", 0), 0, "an empty journal key is absent");
    fn_recover_row(row, &hold);
    CHECK(!fnRecovered, "pre-plan pass skips an empty key");
    CHECK(!fn_remove_needed(row), "an empty journal needs no removal");
    journalSubkeys = 1;
    CHECK(fn_remove_needed(row), "journal subkeys require removal checks");
    journalSubkeys = 0;
    journalValues = 1;
    fn_recover_row(row, &hold);
    CHECK_EQ(fnRecovered, 1, "saved values trigger pre-plan recovery");
    journalInfo = ERROR_PATH_NOT_FOUND;
    CHECK_EQ(fn_journal_state(row, "plan", 0), -1, "a failed metadata query is unreadable");
    CHECK(journalQueries == 6 && journalCloses == journalQueries &&
          strstr(output, "journal plan: RegQueryInfoKeyA"),
          "open journal handles close even when metadata cannot be read");

    journalInfo = ERROR_SUCCESS;
    journalValues = 0;
    journalDelete = ERROR_PATH_NOT_FOUND;
    CHECK(fn_prune_key(INST_DIR_KEY "\\Class\\Drivers", &gone) && gone,
          "a key whose parent disappeared before deletion is already gone");

    reset(0);
    nusbHaveDriver = 1;
    fn_install_row(INST_FN_STORAGE);
    CHECK(!fnRecovered && !fnRemoved && !flagSteps,
          "unticked storage with no journal or legacy files skips removal");
}

static void test_function_plan(void)
{
    char line[400];
    TEXTBUF summary;
    const char *p;
    int rows = 0;

    reset(0);
    fnServed[INST_FN_STORAGE] = 1;
    nusbHaveDriver = 1;
    storHere = 1;
    clsBase[0] = INST_CLS_NOPACK;
    fnMissing[0] = 1;
    inst_fn_first(&fnChoice, &envNow, fnServed, 1, NULL);
    inst_fn_tick(&fnChoice, &envNow, INST_FN_REALTEK, 1);
    cls_print_plan();
    summary.text[0] = '\0';
    summary_fn_choices(&summary);
    for (p = summary.text; *p != '\0';) {
        const char *end = strchr(p, '\n');
        int len = end != NULL ? (int)(end - p) : (int)strlen(p);
        sprintf(line, "  %.*s\n", len - 2, p + 2);
        CHECK(strstr(output, line) != NULL, "each wizard Summary decision is in the log");
        rows++;
        p += len + (end != NULL);
    }
    CHECK_EQ(rows, INST_FN_COUNT + 2, "no function-driver decision is dropped by the wizard");
    CHECK(strstr(summary.text, "- CD/DVD: left out, not carried in this family\n") &&
          strstr(summary.text, "- HID: left out, not carried in this family\n"),
          "the log's CD/DVD and HID decisions appear in the wizard Summary");
    CHECK(strstr(summary.text, "- rdcurtsm: staged for Windows to bind\n") != NULL,
          "the wizard actually reports the selected manufacturer row");
    CHECK(strstr(summary.text, "- rdcuas: left out: not carried in this package\n") != NULL,
          "the wizard actually reports why UAS is unavailable");
    CHECK(strstr(output, "rdcumsc: left out: a driver already serves this"),
          "served Basic storage starts skipped");
    CHECK(strstr(output, "rdcurtsm: staged for Windows to bind"),
          "the selected manufacturer row reports staging");
    CHECK(strstr(output, "rdcuas: left out: not carried in this package"),
          "a release without UAS explains its omission");
    CHECK(!fnRecovered && !fnBegan && !fnRemoved,
          "rendering the decisions does not touch the driver transactions");
    inst_fn_tick(&fnChoice, &envNow, INST_FN_STORAGE, 1);
    CHECK(inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)) &&
          strstr(line, "copied only"), "explicit served storage is copy-only");
}

static void test_install_result(void)
{
    const int cdcRow = 5;

    reset(1);
    failSetupCopy = 1;
    api.CopyOem = fixture_stage_copy;
    api.UpdateDriver = fixture_update_driver;
    sweep_inf("C:\\RDC\\CLASS\\rdcucdc.inf", "old");
    CHECK(!cls_stage_one(instCls[cdcRow].Inf, 1, instCls[cdcRow].Ids, 0, ""),
          "a class INF refused by SetupCopyOEMInf cannot be staged");
    CHECK(copies == 1 && strstr(output, "rdcucdc.inf could not be staged"),
          "the refusal came from the class INF staging step");
    CHECK_EQ(nt_install_result(), 2, "a refused class INF returns exit 2");

    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    api.CopyOem = fixture_stage_copy;
    api.UpdateDriver = fixture_update_driver;
    vidRead = usbInclude = fnReady = fnChoice.Tick[INST_FN_VIDEO] = 1;
    vidWay = INST_VID_STAGE;
    vidCarried = INST_VID_P_BOTH;
    clsPut[INST_CLS_COUNT] = clsPut[INST_CLS_COUNT + 1] = 1;
    fx_add("C:\\RDC\\CLASS\\rdcuvdu.inf", oldHash);
    vid_stage();
    CHECK(copies == 1 && strstr(output, "rdcuvdu.inf was staged as camera.inf"),
          "the webcam INF was staged under a name Setup cannot record");
    CHECK_EQ(nt_install_result(), 4, "an unrecordable webcam INF returns exit 4");
}

static void test_function_routes(void)
{
    static char realtek[] = "[Manufacturer]\r\nM=Models\r\n[Models]\r\n"
                           "D=Driver,USB\\VID_0BDA&PID_0129\r\n";
    static const char *requests[] = { "/drv:rdcurtsm", "/drv:rdcuvdu", "/uas" };
    char line[400], image[INST_PATH_CHARS];
    char *argv[2];
    FNCTX c;
    FX_FILE *f;
    int i;

    for (i = 0; i < 3; i++) {
        reset(0);
        argv[0] = "setup";
        argv[1] = (char *)requests[i];
        CHECK_EQ(inst_parse_args(2, argv, &opts, line, sizeof(line)), 0, "parse the individual request");
        f = fx_add("C:\\PKG\\rdcurtsm.inf", oldHash);
        f->bytes = realtek;
        f->size = (DWORD)strlen(realtek);
        CHECK(!fn_read() && strstr(output, "left out: not carried in this package") &&
              !fnRecovered && !writes, "unavailable named driver is refused before writes");
    }
    fx_add("C:\\PKG\\USBDRV\\storage\\98-me\\rdcumsc.sys", oldHash);
    CHECK(!fn_read(), "the release still rejects UAS with unrelated files present");
    argv[1] = (char *)requests[0];
    CHECK_EQ(inst_parse_args(2, argv, &opts, line, sizeof(line)), 0,
             "parse the supported Realtek request");
    CHECK(fn_read() && fnChoice.Tick[INST_FN_REALTEK],
          "the Realtek INF and companion image qualify the request");

    for (i = 0; i < 2; i++) {
        reset(0);
        usbInclude = i;
        journalOpen = ERROR_SUCCESS;
        journalValues = 1;
        pendingRow = INST_FN_REALTEK + 1;
        strcpy(selectedPath, "C:\\RDC\\USBDRV\\storage\\98-me\\rdcurtsm.inf");
        strcpy(selectedImageHash, oldHash);
        fx_add(selectedPath, oldHash);
        fx_add("C:\\RDC\\USBDRV\\storage\\98-me\\rdcumsc.sys", oldHash);
        CHECK(!fn_previous(INST_FN_REALTEK, "plan"),
              "a pending journal prevents reuse before recovery");
        CHECK(fn_read() && !pendingRow && fnChoice.Tick[INST_FN_REALTEK] &&
              holdCount == 1 && releaseCount == 1,
              "recovery precedes the selection snapshot, even with USB off");
    }
    reset(0);
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    pendingRow = INST_FN_REALTEK + 1;
    pendingFails = 1;
    CHECK(fn_read() && fnRecoveryBlocked[INST_FN_REALTEK] && flagSteps,
          "a failed recovery leaves the row pending");
    i = fnRecovered;
    fn_install_row(INST_FN_REALTEK);
    CHECK(fnRecovered == i && !fnRemoved, "a pending row cannot fall into removal");

    for (i = 0; i < 2; i++) {
        reset(i);
        if (i) { envNow.Major = 5; envNow.Minor = 1; }
        vidStaged = 1;
        vidRead = 1;
        vidWay = INST_VID_STAGE;
        vidCarried = INST_VID_P_BOTH;
        CHECK(fn_read() && fnChoice.Tick[INST_FN_VIDEO] && !flagSteps,
              "an earlier webcam stage survives on XP and 9x");
        if (!i) {
            CHECK(offer_9x_selected("USBDRV\\video\\98-me\\rdcuvdu.inf"),
                  "the retained 9x stage stays in the local copy");
        }
    }
    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    fnServed[5] = 1;
    CHECK(inst_eng_fn_line(5, toolDir, line, sizeof(line)) && inst_eq(line, "rdcucdc: not selected"),
          "an unticked Class row reports the choice even with an effective driver");

    reset(0);
    fnHad[INST_FN_UAS] = fnChoice.Tick[INST_FN_UAS] = 1;
    CHECK(inst_eng_fn_line(INST_FN_UAS, toolDir, line, sizeof(line)) &&
          inst_eq(line, "rdcuas: kept"), "the plan keeps an owned UAS absent from the package");
    fn_install_row(INST_FN_UAS);
    CHECK(!fnBegan && !fnRemoved, "the release leaves an earlier UAS selection alone");
    fnChoice.Tick[INST_FN_UAS] = 0;
    CHECK(inst_eng_fn_line(INST_FN_UAS, toolDir, line, sizeof(line)) &&
          inst_eq(line, "rdcuas: remove if no device still needs it"),
          "the plan makes explicit UAS withdrawal conditional");

    reset(0);
    opts.Uninstall = 1;
    CHECK(cls_remove_in(toolDir) && subRemoved && classRemoved,
          "uninstall removes Realtek's empty folder before CLASS");
    memset(&c, 0, sizeof(c));
    c.Row = INST_FN_REALTEK;
    CHECK(fn_pair(c.Row) && inst_eq(fn_folder(c.Row), "USBDRV\\storage\\98-me"),
          "Realtek is an isolated pair");
    fn_image(c.Row, "C:\\RDC\\USBDRV\\storage\\98-me\\rdcurtsm.inf", image, sizeof(image));
    CHECK(inst_eq(image, "C:\\RDC\\USBDRV\\storage\\98-me\\rdcumsc.sys"),
          "the companion is the storage image in the same directory");
    attrError = ERROR_NO_MORE_FILES;
    CHECK(fn_stage_io(&c) && staged9x == 1 &&
          inst_eq(stagedFolder, "C:\\RDC\\USBDRV\\storage\\98-me"),
          "only the isolated Realtek folder is published");
    otherInf = 1;
    CHECK(!fn_stage_io(&c) && staged9x == 1, "a foreign INF blocks publication");
    c.Row = INST_FN_VIDEO;
    CHECK(!fn_stage_io(&c), "rows without a manufacturer index cannot use this route");
    fx_add("C:\\WIN\\SYSTEM\\HID.VXD", oldHash);
    CHECK(cls_image("C:\\WIN", "HID.VXD"), "native 9x VxD image can prove service");
    strcpy(selectedPath, "C:\\RDC\\USBDRV\\storage\\98-me\\rdcurtsm.inf");
    fnChoice.Tick[INST_FN_REALTEK] = 1;
    fn_install_row(INST_FN_REALTEK);
    CHECK(inst_eq(startedToken, "00000000"), "same-folder update keeps the stage record");
    strcpy(selectedPath, "C:\\OLD\\USBDRV\\storage\\98-me\\rdcurtsm.inf");
    fn_install_row(INST_FN_REALTEK);
    CHECK(startedToken[0] && !inst_eq(startedToken, "00000000"),
          "a move leaves the earlier selection in a different stage record");

    strcpy(stageName[0], "C:\\OLD\\USBDRV\\storage\\98-me");
    strcpy(stageName[1], "C:\\RDC\\USBDRV\\storage\\98-me");
    strcpy(stageData[0], "DevicePath");
    strcpy(stageData[1], "DevicePath");
    stageCount = 2;
    strcpy(devicePath, "C:\\OLD\\USBDRV\\storage\\98-me;C:\\RDC\\USBDRV\\storage\\98-me");
    CHECK(other_unstage(INST_SET_EXT, toolDir, image, sizeof(image), 1, NULL,
                        0, NULL, NULL, stageName[1]) &&
          inst_eq(devicePath, "C:\\RDC\\USBDRV\\storage\\98-me") && stageCount == 1,
          "retirement drops the old path even if both share a legacy token");

    CHECK(devicepath_compose("C:\\RDC\\CLASS\\rdcurtsm;C:\\RDC\\USBDRV\\storage\\98-me;C:\\RDC\\A1234567;C:\\INF",
                             toolDir, toolDir, line, sizeof(line), 1) &&
          inst_eq(line, "C:\\RDC\\CLASS\\rdcurtsm;C:\\RDC\\USBDRV\\storage\\98-me;C:\\INF;C:\\RDC"),
          "DevicePath maintenance preserves the Realtek entry in its original order");
}

static int capture_offer(const char *rel, void *ctx)
{
    int *count = (int *)ctx;
    if (inst_pkg_offer_file(rel)) {
        offerCopy = rel;
        strcat(offerJournal, rel);
        strcat(offerJournal, "\n");
        (*count)++;
    }
    return 1;
}

static int capture_release(const char *file, void *ctx)
{
    int *next = (int *)ctx;
    return inst_eq(file, inst_fn_release_file(fnReleaseRow, &envNow, (*next)++));
}

static void test_release_offers(void)
{
    static const struct {
        int Nt, Major, Minor, Arch;
        const char *Inf[4];
    } systems[] = {
        { 0, 4, 0, INST_ARCH_X86, { NULL } },
        { 0, 4, 10, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", "rdcuprn.inf", "rdcuser9.inf" } },
        { 0, 4, 90, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", NULL, "rdcuser9.inf" } },
        { 1, 4, 0, INST_ARCH_X86, { NULL } },
        { 1, 5, 0, INST_ARCH_X86, { "rdcupad2.inf", "rdcumidi.inf", NULL, "rdcuser2.inf" } },
        { 1, 5, 1, INST_ARCH_X86, { "rdcupadx.inf", "rdcumidi.inf", NULL, "rdcuser2.inf" } },
        { 1, 5, 2, INST_ARCH_X86, { NULL, "rdcumidi.inf" } },
        { 1, 5, 2, INST_ARCH_AMD64, { "rdcupadx.inf", "rdcumidi.inf" } },
        { 1, 6, 0, INST_ARCH_X86, { "rdcupadx.inf", "rdcumidi.inf" } },
        { 1, 6, 0, INST_ARCH_AMD64, { "rdcupadx.inf", "rdcumidi.inf" } },
        { 1, 6, 1, INST_ARCH_X86, { NULL, "rdcumidi.inf" } },
        { 1, 6, 2, INST_ARCH_AMD64, { NULL, "rdcumidi.inf" } },
        { 1, 6, 3, INST_ARCH_AMD64, { NULL, "rdcumidi.inf" } },
        { 1, 10, 0, INST_ARCH_X86, { NULL, "rdcumidi.inf" } },
        { 1, 10, 0, INST_ARCH_AMD64, { NULL, "rdcumidi.inf" } },
        { 1, 10, 0, 99, { NULL } }
    };
    static const char *const kind[] = { "gamepad", "midi", "printer", "serial" };
    static const char *const family[] = { "98-me", "nt-x86", "nt-x64" };
    int i, j, row, k, copies, count;
    const char *inf, *file, *rel;
    char expected[80], path[INST_PATH_CHARS];

    for (i = 0; i < (int)(sizeof(systems) / sizeof(systems[0])); i++) {
        reset(systems[i].Nt);
        envNow.Major = systems[i].Major;
        envNow.Minor = systems[i].Minor;
        envNow.Arch = systems[i].Arch;
        pkgFam = inst_family(envNow.Nt, envNow.Arch);
        strcpy(root, "C:\\PKG");
        usbInclude = fnReady = 1;
        inst_fn_first(&fnChoice, &envNow, fnServed, 0, NULL);
        inst_fn_group(&fnChoice, &envNow, INST_TIER_CLASS, 1);
        for (j = 0; j < 4; j++) {
            row = INST_FN_GAMEPAD + j;
            inf = systems[i].Inf[j];
            CHECK_EQ(inst_fn_for(row, &envNow), inf != NULL, "release offer OS and width");
            CHECK_EQ(fnChoice.Tick[row], inf != NULL && j != 0, "Class group skips gamepads");
        }
        inst_fn_first(&fnChoice, &envNow, fnServed, 0, NULL);
        for (j = 0; j < 4; j++) {
            row = INST_FN_GAMEPAD + j;
            CHECK_EQ(fnChoice.Tick[row], 0, "release offer starts unticked");
        }
        inst_fn_all(&fnChoice, &envNow, NULL, 1);
        for (j = 0; j < 4; j++) {
            row = INST_FN_GAMEPAD + j;
            inf = systems[i].Inf[j];
            CHECK_EQ(fnChoice.Tick[row], inf != NULL, "Select all selects eligible release offers");
            if (!inf) {
                continue;
            }
            CHECK(inst_eq(inst_fn_release_file(row, &envNow, 0), inf), "correct INF variant");
            count = (envNow.Arch == INST_ARCH_AMD64 || j == 2) ? 3 : 2;
            for (k = 0; k < count; k++) {
                if (k + 1 == count) {
                    fn_read_files();
                    CHECK(!fn_available(row), "an incomplete Have Disk set is unavailable");
                }
                file = inst_fn_release_file(row, &envNow, k);
                rel = file != NULL ? inst_pkg_rel(pkgFam, file) : NULL;
                if (file != NULL) {
                    sprintf(expected, "USBDRV\\%s\\%s\\%s", kind[j], family[pkgFam], file);
                }
                CHECK(rel != NULL && inst_eq(rel, expected), "Have Disk member uses its package path");
                if (rel != NULL) {
                    join(path, sizeof(path), root, rel);
                    fx_add(path, oldHash);
                }
            }
            CHECK(inst_fn_release_file(row, &envNow, count) == NULL, "only applicable media members");
            fn_read_files();
            CHECK(fn_available(row), "the complete set becomes individually checkable");
            if (envNow.Nt) {
                const char *const dir[] = { "C:\\PKG\\nt-x86", "C:\\PKG\\nt-x64" };
                strcpy(pkgDir, dir[envNow.Arch == INST_ARCH_AMD64]);
                fnReleaseRow = row;
                copies = 0;
                CHECK(package_files(capture_release, &copies) && copies == count,
                      "NT media contains the complete set for SetupCopyOEMInf");
                fnReleaseRow = -1;
            } else {
                CHECK(offer_9x_selected(fn_9x_offer(row)), "9x uses its selected INF on DevicePath");
            }
        }
        inst_fn_all(&fnChoice, &envNow, NULL, 0);
        for (j = 0; j < 4; j++) {
            CHECK_EQ(fnChoice.Tick[INST_FN_GAMEPAD + j], 0, "clearing Select all restores fresh choices");
        }
    }
}

static void release_text(const char *path, char *text, const char *hash)
{
    FX_FILE *f = fx_add(path, hash);
    f->bytes = text;
    f->size = (DWORD)strlen(text);
}

static void release_source(const char *dir, int row)
{
    char path[INST_PATH_CHARS];
    const char *file;
    int i;

    for (i = 0; (file = inst_fn_release_file(row, &envNow, i)) != NULL; i++) {
        join(path, sizeof(path), dir, file);
        release_text(path, "new", newHash);
    }
}

static void test_release_gamepad_recovery(void)
{
    FNCTX c, pending;

    reset(1);
    txFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    installDirStatus = ERROR_SUCCESS;
    installDir = "C:\\LEGACY";
    strcpy(srcDir, "C:\\MEDIA\\rdcupad");
    release_source(srcDir, INST_FN_GAMEPAD);
    memset(&c, 0, sizeof(c));
    c.Row = INST_FN_GAMEPAD;
    c.Mode = 'S';
    strcpy(c.Token, "12345678");
    join(c.From, sizeof(c.From), srcDir, "rdcupadx.inf");
    strcpy(c.Path, "C:\\LEGACY\\CLASS\\rdcupad.inf");

    CHECK(fn_gamepad_media_hash(srcDir, c.ImageHash) && fn_begin_io_tx(&c) &&
          fn_record(c.Row, "recover", "Intent", &pending) &&
          pending.ImageHash[0] && inst_eq(pending.ImageHash, c.ImageHash),
          "gamepad begin journals the media digest");
    CHECK(fn_copy_io_tx(&c) && file_state(c.Path) == 1,
          "gamepad transaction copies the CLASS INF before staging");
    inStore = 0;
    failSetupCopy = 1;
    CHECK(!fn_stage_io(&c) && copies == 1 && intent[0] && oldRecord[0],
          "gamepad staging failure leaves its journal for recovery");

    memset(&c, 0, sizeof(c));
    c.Row = INST_FN_GAMEPAD;
    CHECK(fn_recover(&c, "recover") && !intent[0] && !oldRecord[0] &&
          !file_state(pending.Path),
          "gamepad recovery rolls back a failed stage with only a media digest");
}

static void test_release_install(void)
{
    INST_FN_RECORD record;

    reset(1);
    releaseFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    fnChoice.Tick[INST_FN_GAMEPAD] = fnChoice.Tick[INST_FN_MIDI] =
        fnChoice.Tick[INST_FN_SERIAL] = 1;
    release_source(pkgDir, INST_FN_GAMEPAD);
    release_source("C:\\MEDIA\\rdcupad", INST_FN_GAMEPAD);
    release_source("C:\\MEDIA\\rdcumidi", INST_FN_MIDI);
    release_source("C:\\MEDIA\\rdcuser", INST_FN_SERIAL);
    cls_install();
    CHECK(inst_fn_record_parse(releaseSelection[INST_FN_GAMEPAD], &record) &&
          record.Mode == 'S' && copies == 1 && othDriver == NULL &&
          file_state("C:\\LEGACY\\CLASS\\rdcupad.inf") &&
          !file_state("C:\\RDC\\CLASS\\rdcupad.inf"),
          "real gamepad install stages from its media and copies its fixed CLASS marker");
    CHECK(inst_fn_record_parse(releaseSelection[INST_FN_MIDI], &record) &&
          record.Mode == 'C' && file_state("C:\\LEGACY\\CLASS\\rdcumidi.inf"),
          "real MIDI install records copy-only mode");
    CHECK(inst_fn_record_parse(releaseSelection[INST_FN_SERIAL], &record) &&
          record.Mode == 'C' && file_state("C:\\LEGACY\\CLASS\\rdcuser.inf"),
          "real serial install records copy-only mode");
    CHECK(mediaCopies[INST_FN_GAMEPAD] == 1 && mediaCopies[INST_FN_MIDI] == 1 &&
          mediaCopies[INST_FN_SERIAL] == 1 && fnReleaseRow == -1 &&
          inst_eq(srcDir, "C:\\LOCAL"),
          "NT copy loop copies each selected row and restores the controller source");

    reset(1);
    releaseFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    releaseCopyFailure = INST_FN_MIDI;
    fnChoice.Tick[INST_FN_MIDI] = fnChoice.Tick[INST_FN_SERIAL] = 1;
    release_source("C:\\MEDIA\\rdcumidi", INST_FN_MIDI);
    release_source("C:\\MEDIA\\rdcuser", INST_FN_SERIAL);
    cls_install();
    CHECK(flagFailed && mediaCopies[INST_FN_MIDI] == 1 &&
          !releaseSelection[INST_FN_MIDI][0] &&
          !file_state("C:\\LEGACY\\CLASS\\rdcumidi.inf") &&
          releaseSelection[INST_FN_SERIAL][0] && inst_eq(srcDir, "C:\\LOCAL"),
          "NT copy loop skips a failed media copy and continues with the next row");
}

static int release_stage_copy(const char *path, const char *media,
                              DWORD how, DWORD flags, char *dest, DWORD cap,
                              DWORD *need, char **component)
{
    char expect[INST_PATH_CHARS];
    join(expect, sizeof(expect), srcDir, "rdcupadx.inf");
    CHECK(inst_eq(path, expect) && inst_eq(media, srcDir) && how == SPOST_PATH,
          "gamepad stages the correct INF from its committed media directory");
    CHECK(othDriver != NULL && inst_starts(othDriver, "rdcupad\\Transactions\\"),
          "gamepad OEM stage has its own ownership journal");
    return setup_copy(path, media, how, flags, dest, cap, need, component);
}

static void test_release_reuse(void)
{
    reset(1);
    releaseFixture = 1;
    envNow.Major = 6;
    envNow.Minor = 0;
    envNow.Arch = INST_ARCH_AMD64;
    fnChoice.Tick[INST_FN_GAMEPAD] = 1;
    api.CopyOem = release_stage_copy;
    release_source(srcDir, INST_FN_GAMEPAD);
    fn_install_row(INST_FN_GAMEPAD);
    CHECK(copies == 1 && releaseSelection[INST_FN_GAMEPAD][0],
          "x64 gamepad stages and commits its media identity");
    strcpy(srcDir, "C:\\NEXT");
    release_source(srcDir, INST_FN_GAMEPAD);
    fn_install_row(INST_FN_GAMEPAD);
    CHECK_EQ(copies, 1, "the identical complete gamepad set is reused");
    release_text("C:\\NEXT\\rdcupad.sys", "old", oldHash);
    fn_install_row(INST_FN_GAMEPAD);
    CHECK_EQ(copies, 2, "a changed SYS with the same INF is staged again");
    release_text("C:\\NEXT\\rdcupad.cat", "old", oldHash);
    fn_install_row(INST_FN_GAMEPAD);
    CHECK_EQ(copies, 3, "a changed CAT with the same INF and SYS is staged again");
    sprintf(releaseSelection[INST_FN_GAMEPAD], "2 S 00000000 %s C:\\LEGACY\\CLASS\\rdcupad.inf",
            newHash);
    fn_install_row(INST_FN_GAMEPAD);
    CHECK_EQ(copies, 4, "an older INF-only gamepad selection is staged again");
}

static void test_release_hash_failure(void)
{
    char sys[INST_PATH_CHARS];
    char message[INST_PATH_CHARS + 32];

    reset(1);
    releaseFixture = 1;
    envNow.Major = 6;
    envNow.Minor = 0;
    envNow.Arch = INST_ARCH_AMD64;
    fnChoice.Tick[INST_FN_GAMEPAD] = 1;
    strcpy(pkgDir, "C:\\PKG");
    strcpy(oldToolDir, "C:\\OLD");
    release_source(pkgDir, INST_FN_GAMEPAD);
    join(sys, sizeof(sys), pkgDir, "rdcupad.sys");
    fx_file(sys)->state = -1;
    cls_install();
    sprintf(message, "%s cannot be read.\n", sys);
    CHECK(strstr(output, message) && strstr(output, "rdcupad: failed.\n"),
          "gamepad digest failure names the unreadable package file and reports the failed row");
    CHECK(flagFailed && clsKeepOld && !flagSteps && !flagChanged && !copies &&
          !mediaCopies[INST_FN_GAMEPAD] && !releaseSelection[INST_FN_GAMEPAD][0],
          "gamepad digest failure starts neither the media copy nor the transaction");
}

static void release_removal_fixture(int row)
{
    static char files[] = "rdcupadx.inf\r\nrdcupad.sys\r\nEND\r\n";
    static char controller[] = "rdcupadx.inf\r\nrdcupad.sys\r\nrdcuxhci.inf\r\nEND\r\n";
    char marker[INST_PATH_CHARS];

    reset(1);
    releaseFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    journalValues = 1;
    stagedRow = row;
    stageCount = 1;
    inStore = 2;
    sprintf(stageName[0], "%s.inf", instFn[row].Id);
    sprintf(stageData[0], "own %s oem1.inf", newHash);
    if (inst_fn_release(row)) {
        sprintf(marker, "C:\\LEGACY\\CLASS\\%s.inf", instFn[row].Id);
        sprintf(releaseSelection[row], "2 S 00000000 %s %s", newHash, marker);
        fx_add(marker, newHash);
    }
    release_text(releaseList, files, oldHash);
    release_text(controllerList, controller, oldHash);
    release_source(releaseMedia, INST_FN_GAMEPAD);
    fx_add("C:\\LEGACY\\AABB1234\\rdcupadx.PNF", oldHash);
}

static void release_tagged(const char *tag, char *list, char *bytes, const char *hash)
{
    char dir[INST_PATH_CHARS], path[INST_PATH_CHARS], name[32];
    const char *p = list;
    const char *end;

    join(dir, sizeof(dir), "C:\\LEGACY", tag);
    join(path, sizeof(path), dir, "RDCUINST.LST");
    release_text(path, list, hash);
    while (!inst_starts(p, "END") && (end = strchr(p, '\r')) != NULL) {
        memcpy(name, p, end - p);
        name[end - p] = '\0';
        join(path, sizeof(path), dir, name);
        release_text(path, bytes, hash);
        p = end + 2;
    }
}

static void test_release_media_bounds(void)
{
    char path[INST_PATH_CHARS], hash[65], list[96];
    size_t i;

    reset(1);
    releaseTableFixture = 1;
    CHECK(!fn_gamepad_media_hash(srcDir, hash),
          "an empty gamepad release table has no media digest");

    releaseTableFixture = 2;
    for (i = 0; i < sizeof(extraReleaseMembers) / sizeof(extraReleaseMembers[0]); i++) {
        join(path, sizeof(path), srcDir, extraReleaseMembers[i]);
        fx_add(path, newHash);
    }
    CHECK(!fn_gamepad_media_hash(srcDir, hash),
          "an over-capacity gamepad table cannot write another member digest");

    releaseTableFixture = 3;
    memset(oversizedReleaseName, 'x', sizeof(oversizedReleaseName) - 1);
    oversizedReleaseName[sizeof(oversizedReleaseName) - 1] = '\0';
    sprintf(list, "%s\r\nEND\r\n", oversizedReleaseName);
    join(path, sizeof(path), srcDir, FN_RETIRED_LIST);
    release_text(path, list, newHash);
    CHECK(fn_media_inf(srcDir, "00000000", INST_FN_GAMEPAD, 1, NULL) == NULL,
          "an oversized release member cannot overrun the expected media list");
    releaseTableFixture = 0;
}

static void test_release_upgrade(void)
{
    static char midi[] = "rdcumidi.inf\r\nrdcumidi.sys\r\nEND\r\n";
    static const char oldList[] = "C:\\LEGACY\\EFAEE446\\RDCUINST.LST";
    static const char oldSys[] = "C:\\LEGACY\\EFAEE446\\rdcumidi.sys";
    static const char currentList[] = "C:\\LEGACY\\0CBFE02E\\RDCUINST.LST";
    static const char otherList[] = "C:\\LEGACY\\8DAF3924\\RDCUINST.LST";
    static const char wrongTagList[] = "C:\\LEGACY\\AABB1235\\RDCUINST.LST";
    static char pad2k[] = "rdcupad2.inf\r\nrdcupad.sys\r\nEND\r\n";
    static char pad64[] = "rdcupadx.inf\r\nrdcupad.sys\r\nrdcupad.cat\r\nEND\r\n";
    static char padXp[] = "rdcupadx.inf\r\nrdcupad.sys\r\nEND\r\n";
    int keep;

    for (keep = 0; keep < 9; keep++) {
        reset(1);
        releaseFixture = 1;
        envNow.Major = 5;
        envNow.Minor = 1;
        fnChoice.Tick[INST_FN_MIDI] = 1;
        strcpy(srcDir, "C:\\LEGACY\\0CBFE02E");
        release_tagged("0CBFE02E", midi, "new", newHash);
        release_tagged("EFAEE446", midi, "old", oldHash);
        release_tagged("8DAF3924", pad2k, "old", oldHash);
        release_tagged("AABB1235", midi, "old", oldHash);
        sprintf(releaseSelection[INST_FN_MIDI],
                "2 C 00000000 %s C:\\LEGACY\\CLASS\\rdcumidi.inf", oldHash);
        fx_add("C:\\LEGACY\\CLASS\\rdcumidi.inf", oldHash);
        if (keep == 1) {
            release_text("C:\\WIN\\inf\\oem41.inf", "inf", oldHash);
        } else if (keep == 2) {
            devCount = 1;
            devs[0].InfPathState = 1;
            strcpy(devs[0].InfPath, "oem41.inf");
        } else if (keep == 3) {
            mediaInventoryUnreadable = 1;
        } else if (keep == 4) {
            devCount = 1;
            devs[0].InfPathState = -1;
        }
        if (keep == 5 || keep == 6) {
            scanOk = 0;
            devCount = keep == 6 ? 1 : 0;
            memset(&devs[0], 0, sizeof(devs[0]));
            scan();
        } else if (keep == 7) {
            devTruncated = 1;
        } else if (keep == 8) {
            mediaDeletionBlocked = 1;
        }
        fn_install_row(INST_FN_MIDI);
        CHECK(file_state(oldList) == (keep != 0 && keep != 8) && file_state(oldSys) == (keep != 0),
              keep == 5 ? "an empty failed scan keeps the old tag" :
              keep == 6 ? "a short failed scan keeps the old tag" :
              keep == 7 ? "a truncated scan keeps the old tag" :
              "NT upgrade retires old media only when its INF store and device references are clear");
        CHECK(file_state(currentList) && file_state(otherList) && file_state(wrongTagList),
              "NT upgrade keeps the current tag, another row and a tag that fails content proof");
        CHECK(strstr(releaseSelection[INST_FN_MIDI], newHash) != NULL,
              "NT upgrade reads the old Selection format and commits the new INF");
        if (keep == 0) {
            CHECK_EQ(mediaScanSize, 3, "retirement scans only INFs of the candidate's size");
        }
        if (keep == 8) {
            const char *retired = "C:\\LEGACY\\EFAEE446\\RDCURET.LST";
            CHECK(strstr(output, "some files could not be removed") != NULL &&
                  file_state(retired) && !file_state(oldList),
                  "partial retirement reports the failure and keeps its verified list");
            mediaDeletionBlocked = 0;
            fn_install_row(INST_FN_MIDI);
            CHECK(!file_state(retired) && !file_state(oldSys),
                  "retirement retries a partially deleted tag");
        }
        if (keep == 1) {
            fx_delete("C:\\WIN\\inf\\oem41.inf");
            fn_install_row(INST_FN_MIDI);
            CHECK(!file_state(oldList) && !file_state(oldSys),
                  "NT reuse retries old-media cleanup after the OEM INF is gone");
        }
    }

    for (keep = 0; keep < 3; keep++) {
        reset(1);
        releaseFixture = 1;
        envNow.Major = 5;
        envNow.Minor = 1;
        fnChoice.Tick[INST_FN_GAMEPAD] = 1;
        strcpy(srcDir, "C:\\LEGACY\\1BB14B62");
        release_tagged("1BB14B62", padXp, "new", newHash);
        release_tagged("8DAF3924", pad2k, "old", oldHash);
        release_tagged("2C600899", pad64, "old", oldHash);
        release_tagged("06180254", pad2k, "link", oldHash);
        release_tagged("NOTATAGG", padXp, "old", oldHash);
        if (keep == 1) {
            failSetupCopy = 1;
        } else if (keep == 2) {
            fnChoice.Tick[INST_FN_GAMEPAD] = 0;
            journalValues = 1;
            sprintf(releaseSelection[INST_FN_GAMEPAD],
                    "2 S 00000000 %s C:\\LEGACY\\CLASS\\rdcupad.inf", newHash);
            fx_add("C:\\LEGACY\\CLASS\\rdcupad.inf", newHash);
        }
        fn_install_row(INST_FN_GAMEPAD);
        if (keep == 2) {
            CHECK(!releaseSelection[INST_FN_GAMEPAD][0] && strstr(output, "rdcupad: removed."),
                  "untick exercises a successful withdrawal before checking media");
        }
        CHECK(file_state("C:\\LEGACY\\1BB14B62\\RDCUINST.LST") &&
              file_state(otherList) == (keep != 0) &&
              file_state("C:\\LEGACY\\2C600899\\RDCUINST.LST") == (keep != 0) &&
              file_state("C:\\LEGACY\\06180254\\RDCUINST.LST") &&
              file_state("C:\\LEGACY\\NOTATAGG\\RDCUINST.LST"),
              "gamepad retires other valid tags only after a successful selected row");
    }
}

static void test_fd_trust(void)
{
    const char *path = "C:\\PKG\\USBDRV\\rdc-usb-function-drivers.cer";

    char catalog[INST_PATH_CHARS];
    const char *fixtureHash =
        "11507A0E2F5E69D5DFA40A62A1BD7B6EE57E6BCD85C67C9B8431B36FFF21C437";

    reset(1);
    strcpy(root, "C:\\PKG");
    envNow.Major = 6;
    envNow.Minor = 1;
    envNow.Arch = INST_ARCH_AMD64;
    pkgFam = INST_FAM_NT64;
    CHECK(!fn_trust_needed(), "an empty x64 selection needs no FD trust");
    uasInclude = 1;
    CHECK(pkg_path("rdcuas.cat", catalog, sizeof(catalog)), "resolve the active UAS catalog");
    fx_add(catalog, newHash);
    CHECK(!fn_trust_needed() && fn_trust_add() && certRead == 0,
          "development UAS on Windows 7 x64 works without the release certificate");
    release_text(path, "new", newHash);
    CHECK(fn_trust_add() && !certAdds,
          "a certificate different from the pin does not block development UAS");
    fx_add(catalog, FN_TRUST_UAS_CAT_SHA256);
    CHECK(fn_trust_needed() && !fn_trust_add() && certRead == 0,
          "pinned UAS requires its certificate before staging");
    envNow.Major = 5;
    envNow.Minor = 2;
    CHECK(fn_trust_needed() && !fn_trust_add(),
          "XP x64 also requires the certificate for the pinned UAS catalog");
    envNow.Major = 6;
    envNow.Arch = INST_ARCH_X86;
    CHECK(!fn_trust_needed() && fn_trust_add(), "x86 needs no FD certificate");
    envNow.Arch = INST_ARCH_AMD64;
    uasInclude = 0;
    releaseFixture = 1;
    fnChoice.Tick[INST_FN_GAMEPAD] = 1;
    envNow.Minor = 0;
    release_source("C:\\PKG\\USBDRV\\gamepad\\nt-x64", INST_FN_GAMEPAD);
    CHECK(fn_trust_needed(), "selected Vista x64 gamepad requires FD trust");
    release_text(path, "new", newHash);
    CHECK(!fn_trust_add() && certAdds == 0, "reject a certificate that differs from the pin");
    certOpenError = 1;
    CHECK(!trust_add(INST_TRUST_FD, "FD", path, fixtureHash) && !certAdds &&
          strstr(output, "The Root store could not be opened (error 5): FD's certificate"),
          "store-open failure formats the store, error code and certificate label");
    certOpenError = 0;
    opts.Yes = 1;
    certAddError = 1;
    CHECK(!trust_add(INST_SET_FREE, "usb-wdm-free", path, fixtureHash) && !certMask &&
          strstr(output, "usb-wdm-free's certificate could not be added to the Root store") &&
          strstr(output, "error 0x00000005"),
          "add failure formats the certificate label, store and error code");
    certAddError = 0;
    certMask = 1;
    CHECK(trust_add(INST_TRUST_FD, "FD", path, fixtureHash) &&
          certMask == 3 && certOwned == 2, "record only the store Setup added");
    CHECK(trust_add(INST_TRUST_FD, "FD", path,
          "11507A0E2F5E69D5DFA40A62A1BD7B6EE57E6BCD85C67C9B8431B36FFF21C437") &&
          certMask == 3 && certOwned == 2, "repeat keeps ownership of the original add");
    staleService = 1;
    devCount = 1;
    strcpy(devs[0].Service, "rdcupad");
    fx_add("C:\\WIN\\System32\\Drivers\\rdcupad.sys", oldHash);
    CHECK(fn_gamepad_receipt("owned", oldHash, 1), "write the owned gamepad receipt");
    finish_remove(1);
    CHECK(!certRemoves && !receiptDeletes && keptRetry,
          "an incomplete withdrawal keeps owned trust, receipts and the retry entry");
    finish_remove(0);
    CHECK(certRemoves == 1 && certMask == 1 && receiptDeletes == 1 &&
          trustDeletes == 1 && forgotDir && staleService,
          "stale service, devnode and SYS do not keep Setup's certificate or receipts");
    CHECK(fn_trust_remove() && certRemoves == 1,
          "retry preserves a pre-existing store entry after Setup's trust record is gone");
}

static void test_fd_trust_bound(void)
{
    static char pad64[] = "rdcupadx.inf\r\nrdcupad.sys\r\nrdcupad.cat\r\nEND\r\n";
    const char *oem = "C:\\WIN\\INF\\oem41.inf";
    int mode;

    for (mode = 0; mode < 4; mode++) {
        release_removal_fixture(INST_FN_GAMEPAD);
        envNow.Arch = INST_ARCH_AMD64;
        envNow.Major = 6;
        envNow.Minor = 0;
        opts.Uninstall = 1;
        stageCount = 0;
        certMask = 3;
        certOwned = 2;
        devCount = 1;
        memset(devs, 0, sizeof(devs[0]));
        strcpy(devs[0].Service, "rdcupad");
        strcpy(devs[0].InfPath, "oem41.inf");
        devs[0].InfPathState = 1;
        release_tagged("2C600899", pad64, "old", oldHash);
        if (mode != 2) {
            release_text(oem, "old", oldHash);
            release_text("C:\\STORE\\rdcupadx.inf", "old", oldHash);
            release_text("C:\\STORE\\rdcupad.sys", "old", oldHash);
            release_text("C:\\STORE\\rdcupad.cat", mode ? "new" : "old",
                         mode ? newHash : oldHash);
            api.StoreLocation = fixture_pad_store;
        }
        trustReadFault = mode == 3;
        lastScanOk = 0;
        api.SetCiParams = api.SetRegProp = fixture_setup_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        CHECK(run_uninstall_nt() == INST_EXIT_REFUSED &&
              (strstr(output, "rdcupad: uninstall would keep the installed package") != NULL) == (mode == 0) &&
              (strstr(output, "rdcupad: would be removed") != NULL) == (mode == 1 || mode == 2) &&
              releaseSelection[INST_FN_GAMEPAD][0] && !certRemoves && !mediaPurges,
              "the REMOVE confirmation predicts whether the release row is kept");
        output[0] = '\0';
        opts.List = 1;
        CHECK(run_uninstall_nt() == INST_EXIT_DONE &&
              (strstr(output, "rdcupad: uninstall would keep the installed package") != NULL) == (mode == 0) &&
              (strstr(output, "rdcupad: would be removed") != NULL) == (mode == 1 || mode == 2) &&
              releaseSelection[INST_FN_GAMEPAD][0] && !certRemoves && !mediaPurges,
              "/list predicts the bound release row decision without removing anything");
        if (mode == 3) {
            CHECK(strstr(output, "FunctionDriverTrust could not be read") &&
                  strstr(output, "rdcupad: kept; function-driver withdrawal is incomplete"),
                  "/list names a kept release row when the trust key cannot be read");
        }
        opts.List = 0;
        CHECK(fn_remove_release(0) == (mode == 1 || mode == 2) &&
              (releaseSelection[INST_FN_GAMEPAD][0] != '\0') == (mode == 0 || mode == 3),
              "withdrawal keeps the row when its package is bound or trust is unreadable");
    }
}

static int fixture_midi_store(const char *oem, void *alt, const char *locale,
                              char *path, DWORD cap, DWORD *needed)
{
    (void)oem; (void)alt; (void)locale; (void)needed;
    inst_copy(path, "C:\\STORE\\rdcumidi.inf", cap);
    return 1;
}

static void test_fd_trust_without_journal(void)
{
    static const char oem[] = "C:\\WIN\\INF\\oem41.inf";
    static const char catalog[] = "C:\\STORE\\rdcumidi.cat";
    static const char image[] = "C:\\STORE\\rdcumidi.sys";
    const char *diagnostic;
    int mode;

    for (mode = 0; mode < 9; mode++) {
        reset(1);
        envNow.Arch = INST_ARCH_AMD64;
        envNow.Major = 10;
        releaseFixture = 1;
        inStore = keptRetry = 0;
        opts.Uninstall = opts.Yes = 1;
        certMask = 3;
        certOwned = 2;
        api.SetCiParams = api.SetRegProp = fixture_setup_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        api.StoreLocation = fixture_midi_store;
        if (mode < 6 || mode == 7) {
            devCount = 1;
            memset(devs, 0, sizeof(devs[0]));
            strcpy(devs[0].Service, "rdcumidi");
            strcpy(devs[0].InfPath, "oem41.inf");
            devs[0].InfPathState = 1;
            release_text(oem, "old", oldHash);
            release_text("C:\\STORE\\rdcumidi.inf", "old", oldHash);
            fx_add(image, oldHash);
            release_text(catalog, "old", mode == 5 ? newHash :
                   "0b734810d4b7dd5ae4c2bb792236d3bcac393993aa7869c54eea7a4153ba07dc");
        }
        trustReadFault = mode == 1;
        devTruncated = mode == 2;
        if (mode == 3) { fx_file(oem)->state = -1; }
        if (mode == 4) { fx_file(catalog)->state = -1; }
        receiptDeleteFault = mode == 6;
        receiptPruneFault = mode == 8;
        if (mode == 7) { fx_delete(image); }
        diagnostic = mode == 0 ? "rdcumidi: the installed package is kept" :
                     mode == 1 ? "FunctionDriverTrust could not be read" :
                     mode == 2 ? "the device list could not be read completely" :
                     mode == 3 ? "oem41.inf could not be read" :
                     mode == 4 ? "rdcumidi.cat could not be read" :
                     mode == 6 ? "GamepadApplied could not be removed" :
                     mode == 7 ? "rdcumidi: the installed package is kept" :
                     mode == 8 ? "Class could not be read or removed" : NULL;
        CHECK(!fn_remove_needed(INST_FN_MIDI), "Have Disk MIDI has no Selection");
        run_uninstall_nt();
        if (diagnostic != NULL && !strstr(output, diagnostic)) {
            printf("Trust mode %d output: %s\n", mode, output);
        }
        CHECK((mode == 5 ? !keptRetry : keptRetry != 0) &&
              (certRemoves == 0) == (mode < 5 || mode == 7) &&
              (diagnostic == NULL || strstr(output, diagnostic)) &&
              (strstr(output, "the installed package is kept") != NULL) == (mode == 0 || mode == 7),
              "FD uninstall distinguishes a bound package, read or receipt failure, and foreign store");
    }
}

static const char *trustStoreInf;
static int fixture_trust_store(const char *oem, void *alt, const char *locale,
                               char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, "oem41.inf"), "trust resolves the bound OEM package");
    inst_copy(path, trustStoreInf, cap);
    return 1;
}

static void trust_device(const char *service, const char *inf, const char *catalog,
                         const char *hash)
{
    devCount = 1;
    memset(devs, 0, sizeof(devs[0]));
    strcpy(devs[0].Id, "USB\\VID_1234&PID_5678\\DEVICE");
    strcpy(devs[0].Service, service);
    strcpy(devs[0].InfPath, "oem41.inf");
    devs[0].InfPathState = 1;
    release_text("C:\\WIN\\INF\\oem41.inf", "old", oldHash);
    release_text(inf, "old", oldHash);
    if (hash != NULL) {
        release_text(catalog, "old", hash);
    }
    trustStoreInf = inf;
    api.StoreLocation = fixture_trust_store;
}

static void test_fd_trust_release_evidence(void)
{
    static char pad64[] = "rdcupadx.inf\r\nrdcupad.sys\r\nrdcupad.cat\r\nEND\r\n";
    static const char padInf[] = "C:\\STORE\\rdcupadx.inf";
    static const char padCat[] = "C:\\STORE\\rdcupad.cat";
    static const char padSys[] = "C:\\STORE\\rdcupad.sys";
    static const char mediaSys[] = "C:\\LEGACY\\2C600899\\rdcupad.sys";
    int mode;

    for (mode = 0; mode < 13; mode++) {
        int keep = mode == 11 || mode == 0 || mode == 2 || mode == 4 || mode == 5 ||
                   mode == 6 || mode == 8 || mode == 9;
        reset(1);
        envNow.Arch = INST_ARCH_AMD64;
        envNow.Major = 10;
        releaseFixture = 1;
        inStore = keptRetry = 0;
        opts.Uninstall = opts.Yes = 1;
        certMask = 3;
        certOwned = 2;
        api.SetCiParams = api.SetRegProp = fixture_setup_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        if (mode == 9) {
            trust_device("rdcuaud", "C:\\STORE\\rdcuaud.inf", "C:\\STORE\\rdcuaud.cat",
                         "9f05b273668a037af134a5843ebaaf4768370c58b143d121ffbb0e3020d5f2be");
        } else {
            trust_device("rdcupad", padInf, padCat, mode == 7 ? NULL :
                         mode == 8 ? "a96d97f2b25e944dd9ff3090142b231144c6bb3497ff7227ba09039ddfed633e" :
                         oldHash);
        }
        if (mode == 0 || (mode >= 3 && mode <= 5)) {
            release_tagged("2C600899", pad64, "old", oldHash);
            release_text(padSys, "old", oldHash);
        }
        if (mode == 3) { fx_delete(mediaSys); }
        if (mode == 4) { mediaHashFault = mediaSys; }
        if (mode == 5) { fx_file(padSys)->state = -1; }
        if (mode == 6) { releaseFindFault = 1; }
        if (mode == 8) { release_text("C:\\WIN\\INF\\oem41.inf", "edited", newHash); }
        if (mode >= 10) { fixtureSigner = mode - 8; }
#if HAVE_PINNED_FD_CERT
        if (mode == 2) { fixtureSigner = 1; }
#else
        if (mode == 2) { puts("SKIP FD signer acceptance: no function-driver checkout."); continue; }
#endif
        CHECK(!fn_remove_needed(INST_FN_GAMEPAD), "the Have Disk binding has no journal");
        run_uninstall_nt();
        CHECK((keptRetry != 0) == keep && (certRemoves == 0) == keep,
              mode == 0 ? "complete older x64 media proves a binding with no journal" :
              mode == 1 ? "a different catalog without media or signer does not keep trust" :
              mode == 2 ? "older Have Disk signer keeps trust and ARP without Setup media" :
              mode == 3 ? "a missing tagged member does not block trust removal" :
              mode == 4 ? "unreadable tagged media retains trust" :
              mode == 5 ? "unreadable stored member retains trust" :
              mode == 6 ? "a failed media enumeration retains trust" :
              mode == 7 ? "an absent catalog does not block trust removal" :
              mode == 8 ? "editing the copied OEM INF does not change the pinned store binding" :
              mode == 9 ? "the pinned audio catalog retains trust without an offer or journal" :
              mode == 11 ? "an unreadable signer retains trust" :
                           "an invalid or absent signature does not retain trust");
        if (mode == 2 || mode >= 10) {
            CHECK(signerClosed == 2 && signerFreed == (mode == 2 ? 4 : 2),
                  "verified signer contexts and the catalog message are closed");
        }
        if (mode == 4 || mode == 5) {
            CHECK(strstr(output, mode == 4 ?
                       "C:\\LEGACY\\2C600899\\rdcupad.sys could not be read." :
                       "C:\\STORE\\rdcupad.sys could not be read."),
                  "the media comparison names the unreadable side");
        }
        if (mode == 3 || mode == 7) {
            CHECK(!strstr(output, "could not be read"), "missing evidence is not unreadable");
        }
    }
}

static void test_fd_trust_partial_uninstall(void)
{
    static char pad64[] = "rdcupadx.inf\r\nrdcupad.sys\r\nrdcupad.cat\r\nEND\r\n";
    static char midi[] = "rdcumidi.inf\r\nrdcumidi.sys\r\nEND\r\n";
    static const char midiMarker[] = "C:\\LEGACY\\CLASS\\rdcumidi.inf";
    static const char midiList[] = "C:\\LEGACY\\0CBFE02E\\RDCUINST.LST";
    static const char padList[] = "C:\\LEGACY\\2C600899\\RDCUINST.LST";
    int uas;

    for (uas = 0; uas < 2; uas++) {
        release_removal_fixture(INST_FN_GAMEPAD);
        envNow.Arch = INST_ARCH_AMD64;
        envNow.Major = 6;
        envNow.Minor = 0;
        opts.Uninstall = opts.List = 1;
        stageCount = inStore = keptRetry = 0;
        certMask = 3;
        certOwned = 2;
        api.SetCiParams = api.SetRegProp = fixture_setup_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        release_tagged("2C600899", pad64, "old", oldHash);
        release_tagged("0CBFE02E", midi, "new", newHash);
        sprintf(releaseSelection[INST_FN_MIDI], "2 C 00000000 %s %s", newHash, midiMarker);
        fx_add(midiMarker, newHash);
        if (uas) {
            trust_device("rdcuas", "C:\\STORE\\rdcuas.inf", "C:\\STORE\\rdcuas.cat",
                         "8c020486673013e21ca2650f35ab602c047020ff7b783dabde10bbdc87e23800");
            fx_add("C:\\STORE\\rdcuas.sys", oldHash);
        } else {
            trust_device("rdcupad", "C:\\STORE\\rdcupadx.inf", "C:\\STORE\\rdcupad.cat",
                         "a96d97f2b25e944dd9ff3090142b231144c6bb3497ff7227ba09039ddfed633e");
            fx_add("C:\\STORE\\rdcupad.sys", oldHash);
        }
        CHECK(run_uninstall_nt() == INST_EXIT_DONE &&
              !strstr(output, "rdcuas: the installed package is kept") &&
              (strstr(output, "rdcupad: would be removed") != NULL) == uas &&
              (strstr(output, "rdcupad: uninstall would keep the installed package") != NULL) == !uas &&
              strstr(output, "rdcumidi: would be removed") && !mediaPurges && !certRemoves,
              uas ? "/list projects removal of UAS devnodes before the release rows" :
                    "/list reports unaffected rows beside a retained gamepad");
        if (!uas) {
            opts.List = 0;
            opts.Yes = 1;
            CHECK(run_uninstall_nt() == INST_EXIT_FAILED && keptRetry && !certRemoves &&
                  releaseSelection[INST_FN_GAMEPAD][0] && file_state(padList) &&
                  !releaseSelection[INST_FN_MIDI][0] && !file_state(midiList),
                  "withdraw MIDI and its unused media while gamepad keeps trust and ARP");
        }
    }
}

static void test_gamepad_live_image(void)
{
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcupad.sys";
    static const char side[] = "C:\\WIN\\System32\\Drivers\\rdcupad.IN$";
    static const char newNt[] = "C:\\NEXT\\rdcupad.sys";
    static const char installedInf[] =
        "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcupad9.inf";
    static char list[] = "USBDRV\\gamepad\\98-me\\rdcupad9.inf\r\n"
                         "USBDRV\\gamepad\\98-me\\rdcupad.sys\r\nEND\r\n";
    static const char flatSys[] = "C:\\RDC\\USBDRV\\gamepad\\98-me\\rdcupad.sys";
    static const char flatInf[] = "C:\\RDC\\USBDRV\\gamepad\\98-me\\rdcupad9.inf";
    static const char padInf[] =
        "[Version]\r\nSignature=\"$CHICAGO$\"\r\nClass=HIDClass\r\n"
        "Provider=%%Provider%%\r\nDriverVer=%s\r\n"
        "[Manufacturer]\r\n%%Provider%%=Models\r\n"
        "[Models]\r\nPad=RDCUPAD,USB\\VID_045E&PID_028E\r\n"
        "[RDCUPAD]\r\n%s\r\n%s\r\n"
        "[RDCUPAD.Copy]\r\n%s\r\n"
        "[RDCUPAD.AddReg]\r\nHKR,,%s,,%s\r\nHKR,,DevLoader,,*ntkern\r\n"
        "[Strings]\r\nProvider=\"%s\"\r\n";
    char oldPadInf[512], newPadInf[512], oldInfHash[65], newInfHash[65];
    static char oldList[] = "rdcupad2.inf\r\nrdcupad.sys\r\nEND\r\n";
    int mode;

    for (mode = 0; mode < 5; mode++) {
        static const char oldTagList[] = "C:\\LEGACY\\8DAF3924\\RDCUINST.LST";
        static char newList[] = "rdcupadx.inf\r\nrdcupad.sys\r\nEND\r\n";
        reset(1);
        releaseFixture = 1;
        envNow.Major = 5;
        envNow.Minor = 1;
        fnChoice.Tick[INST_FN_GAMEPAD] = 1;
        if (mode == 1) {
            release_tagged("1BB14B62", newList, "new", newHash);
            release_tagged("8DAF3924", oldList, "old", oldHash);
            strcpy(srcDir, "C:\\LEGACY\\1BB14B62");
        } else {
            strcpy(srcDir, "C:\\NEXT");
            release_source(srcDir, INST_FN_GAMEPAD);
            release_text(newNt, "old", oldHash);
        }
        devCount = 2;
        memset(devs, 0, 2 * sizeof(devs[0]));
        devs[0].Present = 1;
        devs[0].InfPathState = 1;
        strcpy(devs[0].Id, "owned");
        strcpy(devs[0].Service, "rdcupad");
        strcpy(devs[0].InfPath, "oem41.inf");
        strcpy(devs[1].Id, "phantom");
        strcpy(devs[1].Service, "rdcupad");
        devs[1].Present = 0;
        if (mode != 2) {
            devs[1].InfPathState = 1;
            strcpy(devs[1].InfPath, "oem41.inf");
        }
        release_text("C:\\WIN\\INF\\oem41.inf", "new", newHash);
        fx_add(live, mode == 1 ? oldHash : newHash);
        queueNt = mode == 1;
        if (mode == 3) { padImagePath = "C:\\OTHER.SYS"; }
        if (mode == 4) { padRename = 1; }
        fn_install_row(INST_FN_GAMEPAD);
        if (mode == 1) {
            CHECK(flagRestart && !flagFailed && padInstalls == 1 &&
                  strstr(output, "image update pending restart") &&
                  file_state(oldTagList),
                  "pending SetupAPI install keeps old media under the actual tag root");
            fn_install_row(INST_FN_GAMEPAD);
            CHECK(padInstalls == 1 && file_state(oldTagList),
                  "a pre-restart reuse neither reinstalls nor retires media");
            CHECK(CopyFileA(queuedFrom, live, 0), "Windows applies the scheduled package");
            flagRestart = queueNt = padPending = 0;
            fn_install_row(INST_FN_GAMEPAD);
            CHECK(!flagFailed && !flagRestart && padInstalls == 1 &&
                  !file_state(oldTagList) && strstr(output, "installed package verified"),
                  "post-restart reuse verifies and can retire unused media");
        } else if (mode == 2 || mode == 3) {
            CHECK(flagFailed && padInstalls == 0,
                  "NT leaves a foreign phantom binding or foreign image path alone");
        } else if (mode == 4) {
            CHECK(flagRestart && !flagFailed && padInstalls == 0,
                  "a pre-existing NT rename prevents another install");
        } else {
            CHECK(!flagFailed && same_file(live, newNt) && padInstalls == 1,
                  "NT reinstalls the owned present gamepad and skips the phantom");
            fn_install_row(INST_FN_GAMEPAD);
            CHECK(!flagFailed && !flagRestart && padInstalls == 1 &&
                  strstr(output, "installed package verified"),
                  "NT reads the 64-digit receipt and skips reinstalling the current gamepad");
            CHECK(!fn_gamepad_receipt("phantom", padReceipt, 0),
                  "the receipt belongs to one device instance");
        }
    }
    for (mode = 0; mode < 2; mode++) {
        reset(1);
        releaseFixture = 1;
        envNow.Major = 6;
        envNow.Minor = 0;
        envNow.Arch = INST_ARCH_AMD64;
        api.StoreLocation = fixture_pad_store;
        fnChoice.Tick[INST_FN_GAMEPAD] = 1;
        release_source(srcDir, INST_FN_GAMEPAD);
        release_source("C:\\STORE", INST_FN_GAMEPAD);
        if (mode == 1) {
            release_text("C:\\STORE\\rdcupad.cat", "old", oldHash);
        }
        devCount = 1;
        memset(devs, 0, sizeof(devs[0]));
        devs[0].Present = 1;
        devs[0].InfPathState = 1;
        strcpy(devs[0].Id, "owned");
        strcpy(devs[0].Service, "rdcupad");
        strcpy(devs[0].InfPath, "oem41.inf");
        release_text("C:\\WIN\\INF\\oem41.inf", "inf", newHash);
        fx_add(live, oldHash);
        fn_install_row(INST_FN_GAMEPAD);
        CHECK(padInstalls == (mode == 0) && flagFailed == (mode != 0) &&
              padListDestroyed == padInstalls && !padStageRefresh,
              "x64 applies only a verified driver store package and releases the list");
    }
    sprintf(newPadInf, padInf, "11/30/2026,0.1.1.0", "CopyFiles=RDCUPAD.Copy",
            "AddReg=RDCUPAD.AddReg", "rdcupad.sys", "NTMPDriver",
            "rdcupad.sys", "Retro Driver Consortium");
    inst_sha256((const unsigned char *)newPadInf, strlen(newPadInf), newInfHash);
    for (mode = 0; mode < 18; mode++) {
        reset(0);
        strcpy(root, "C:\\PKG");
        strcpy(srcDir, "C:\\RDC");
        fnChoice.Tick[INST_FN_GAMEPAD] = mode != 5;
        release_text("C:\\RDC\\RDCUINST.LST", list, newHash);
        fx_add(flatSys, newHash);
        release_text(flatInf, newPadInf, newInfHash);
        fx_add("C:\\PKG\\USBDRV\\gamepad\\98-me\\rdcupad.sys",
               mode == 4 ? oldHash : newHash);
        release_text("C:\\PKG\\USBDRV\\gamepad\\98-me\\rdcupad9.inf", newPadInf, newInfHash);
        if (mode == 2 || mode >= 8) {
            sprintf(oldPadInf, padInf,
                    mode == 11 ? "12/01/2026,0.1.2.0" :
                    mode == 12 ? "01/01/2026,0.1.1.0" :
                    mode == 13 ? "01/01/2026,invalid" : "01/01/2026,0.1.0.0",
                    mode == 14 ? "CopyFiles=Other.Copy" : "CopyFiles=RDCUPAD.Copy",
                    mode == 17 ? "AddReg=Other.AddReg" : "AddReg=RDCUPAD.AddReg",
                    mode == 15 ? "other.sys" : "rdcupad.sys",
                    mode == 16 ? "OtherValue" : "NTMPDriver",
                    mode == 10 ? "other.sys" : "rdcupad.sys",
                    mode == 8 ? "Another Provider" : "Retro Driver Consortium");
            inst_sha256((const unsigned char *)oldPadInf, strlen(oldPadInf), oldInfHash);
            release_text(installedInf, oldPadInf, oldInfHash);
        } else {
            release_text(installedInf, newPadInf, newInfHash);
        }
        fx_add(live, oldHash);
        devCount = 1;
        devs[0].Present = 1;
        strcpy(devs[0].Service, "rdcupad");
        strcpy(devs[0].Id, "USB\\VID_045E&PID_028E\\9X");
        strcpy(devs[0].Driver, "HIDClass\\0000");
        strcpy(devs[0].InfPath, "RETROD~2.INF");
        devs[0].InfPathState = 1;
        padNtMpDriver = mode == 3 ? "rdcupad.sys,rdcupad.pdr" : "rdcupad.sys";
        padInfSection = mode == 9 ? "OtherInstall" : "RDCUPAD";
        residentFixture = mode != 1;
        if (mode == 6 || mode == 7) {
            fx_add(side, oldHash);
            renameEntry = mode == 7 ? INST_VE_EXACT : INST_VE_ABSENT;
        }
        cls_install();
        if (mode == 2 || mode == 12) {
            CHECK(queue9x == 1 && flagRestart && !flagFailed && same_file(side, flatSys) &&
                  !same_file(installedInf, flatInf),
                  "98 SE updates the SYS for an owned INF with an older or equal DriverVer");
        } else if (mode == 0 || mode == 6 || mode == 7) {
            CHECK(queue9x == 1 && flagRestart && !flagFailed && same_file(side, flatSys) &&
                  !same_file(live, flatSys) && strstr(output, "image update pending restart"),
                  "98 SE publishes the verified staged SYS beside the resident image");
            fx_delete(live);
            CHECK(MoveFileA(side, live), "WININIT applies the queued bytes");
            flagRestart = renameEntry = 0;
            cls_install();
            CHECK(queue9x == 1 && same_file(live, flatSys) && !flagRestart && !flagFailed,
                  "98 SE checks the installed bytes after a restart");
        } else {
            CHECK(queue9x == (mode == 1) && flagFailed == (mode != 5) &&
                  !flagRestart && !same_file(live, flatSys),
                  "98 SE leaves installed bytes alone on failure or an unticked offer");
            if (mode >= 8) {
                CHECK(strstr(output, "rdcupad: USB\\VID_045E&PID_028E\\9X has an "
                             "unverified binding; left in place.") != NULL,
                      "98 SE names the device with the unverified binding");
                if (mode == 17) {
                    CHECK(!queue9x && flagFailed && !file_state(side),
                          "98 SE rejects a different AddReg directive");
                }
                CHECK(!file_state(side),
                      mode == 11 ? "98 SE rejects a newer bound DriverVer" :
                      mode == 13 ? "98 SE rejects an unreadable bound DriverVer" :
                      mode == 14 ? "98 SE rejects a different CopyFiles directive" :
                      mode == 15 ? "98 SE rejects a different RDCUPAD.Copy payload" :
                      mode == 16 ? "98 SE requires the NTMPDriver AddReg value name" :
                      "98 SE rejects an older INF without matching ownership");
            }
        }
    }
}

static int fixture_midi_apply_store(const char *oem, void *alt, const char *locale,
                              char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, "oem41.inf"), "check the bound OEM INF's store package");
    inst_copy(path, "C:\\STORE\\rdcumidi.inf", cap);
    return 1;
}

static void test_function_image_nt(void)
{
    static const int rows[] = { INST_FN_MIDI, INST_FN_SERIAL, INST_FN_VIDEO };
    static char oldVideo[] = "[Version]\r\nDriverVer = 01/01/2001,0.1.0.0\r\n[Driver.NT]\r\n";
    static char newVideo[] = "[Version]\r\nDriverVer=01/01/2001,0.1.1.0\r\n[Driver.NT]\r\n";
    char live[INST_PATH_CHARS], source[INST_PATH_CHARS], inf[INST_PATH_CHARS];
    char imagePath[INST_PATH_CHARS];
    const FN_IMAGE *image;
    size_t i;
    int mode;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        for (mode = 0; mode < (rows[i] == INST_FN_MIDI ? 8 : 4); mode++) {
            reset(1);
            envNow.Major = mode >= 4 ? 6 : 5;
            if (mode >= 4) {
                envNow.Arch = INST_ARCH_AMD64;
                installedImageVersion = 1;
                offeredImageVersion = 2;
                release_source(srcDir, INST_FN_MIDI);
                release_source("C:\\STORE", INST_FN_MIDI);
                api.StoreLocation = mode == 7 ? NULL : fixture_midi_apply_store;
                if (mode == 5) {
                    fx_add("C:\\STORE\\rdcumidi.sys", oldHash);
                } else if (mode == 6) {
                    fx_add("C:\\STORE\\rdcumidi.cat", oldHash);
                }
            }
            envNow.Minor = 1;
            CHECK(fn_apply_info(rows[i], &image), "NT row supplies image metadata");
            join(inf, sizeof(inf), srcDir, rows[i] == INST_FN_VIDEO ? INST_VID_INF :
                 inst_fn_release_file(rows[i], &envNow, 0));
            join(source, sizeof(source), srcDir, image->Sys);
            join(imagePath, sizeof(imagePath), "System32\\Drivers", image->Sys);
            join(live, sizeof(live), "C:\\WIN", imagePath);
            fx_add(inf, newHash);
            fx_add(source, newHash);
            fx_add(live, oldHash);
            fx_add("C:\\WIN\\INF\\oem41.inf", newHash);
            fx_add("C:\\WIN\\INF\\oem42.inf", oldHash);
            if (rows[i] == INST_FN_VIDEO) {
                release_text(inf, newVideo, newHash);
                release_text("C:\\WIN\\INF\\oem41.inf", oldVideo, oldHash);
            }
            devCount = 2;
            memset(devs, 0, 2 * sizeof(devs[0]));
            strcpy(devs[0].Id, "owned");
            strcpy(devs[0].Service, image->Service);
            strcpy(devs[0].InfPath, "oem41.inf");
            devs[0].InfPathState = devs[0].Present = 1;
            strcpy(devs[1].Id, "other");
            strcpy(devs[1].Service, mode == 2 ? image->Service : "inbox");
            strcpy(devs[1].InfPath, "oem42.inf");
            devs[1].InfPathState = 1;
            devs[1].Present = mode != 2;
            applyImagePath = mode == 3 ? "C:\\OTHER.SYS" : imagePath;
            queueNt = mode == 1;
            if (mode == 2 || mode == 3) {
                CHECK(fn_apply_image(rows[i], inf, "oem41.inf") == -1 &&
                      flagFailed && !flagChanged && !flagRestart && !same_file(live, source),
                      "NT refuses a second foreign binding or redirected ImagePath");
            } else if (mode == 1) {
                CHECK(fn_apply_image(rows[i], inf, "oem41.inf") == -1 &&
                      flagRestart && !flagFailed && same_file(queuedFrom, source) &&
                      !same_file(live, source) && fn_apply_pending_nt() == 1,
                      "NT queues the verified image and retains the pending guard");
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 &&
                      CopyFileA(queuedFrom, live, 0), "NT waits for the queued rename");
                applyQueuedNt[0] = '\0';
                flagRestart = queueNt = 0;
                CHECK(fn_apply_image(rows[i], inf, NULL) == 1 && !flagRestart && !flagFailed,
                      "NT verifies the installed bytes after restart");
            } else if (mode >= 4) {
                CHECK(fn_apply_image(rows[i], inf, NULL) == 0 &&
                      !flagFailed && !flagRestart && !flagChanged && !same_file(live, source) &&
                      strstr(output, "rdcumidi.sys: use Device Manager Update Driver"),
                      "Vista leaves the bound image and advises a manual update");
                installedImageVersion = 3;
                output[0] = '\0';
                CHECK(fn_apply_image(rows[i], inf, NULL) == 0 && !output[0] &&
                      !same_file(live, source), "Vista has no advice for a newer installed image");
                installedImageVersion = offeredImageVersion;
                CHECK(fn_apply_image(rows[i], inf, NULL) == 0 && !output[0] &&
                      !same_file(live, source), "Vista has no advice for an equal-version rebuild");
                CHECK(CopyFileA(source, live, 0), "fixture updates the bound image");
                output[0] = '\0';
                CHECK(fn_apply_image(rows[i], inf, NULL) == 0 && !output[0],
                      "Vista has no advice for a current image");
            } else {
                CHECK(fn_apply_image(rows[i], inf, NULL) == 1 &&
                      flagRestart && !flagFailed && same_file(live, source),
                      "NT replaces the verified resident image and requests a restart");
            }
        }
    }
}

static void test_release_image_preview(void)
{
    static const char advice[] = "rdcumidi.sys: use Device Manager Update Driver";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcumidi.sys";
    const char *line;

    reset(1);
    opts.List = 1;
    envNow.Major = 6;
    envNow.Arch = INST_ARCH_AMD64;
    strcpy(root, "C:\\PKG");
    release_source("C:\\PKG\\USBDRV\\midi\\nt-x64", INST_FN_MIDI);
    fnChoice.Tick[INST_FN_MIDI] = 1;
    fx_add(live, oldHash);
    fx_add("C:\\WIN\\INF\\oem41.inf", oldHash);
    fx_add("C:\\WIN\\INF\\oem42.inf", newHash);
    devCount = 2;
    strcpy(devs[0].Id, "other");
    strcpy(devs[0].Service, "rdcumidi");
    strcpy(devs[0].InfPath, "oem41.inf");
    devs[0].InfPathState = devs[0].Present = 1;
    devs[1] = devs[0];
    strcpy(devs[1].Id, "owned");
    strcpy(devs[1].InfPath, "oem42.inf");
    applyImagePath = "System32\\Drivers\\rdcumidi.sys";
    installedImageVersion = 1;
    offeredImageVersion = 2;
    cls_print_plan();
    line = strstr(output, advice);
    CHECK(line && !strstr(line + 1, advice) && !flagChanged && !flagSteps &&
          !flagRestart && !flagFailed,
          "/list advises once for a verified later offer after a foreign first binding");
    devCount = 1;
    output[0] = '\0';
    cls_print_plan();
    CHECK(!strstr(output, advice), "/list has no advice for a foreign binding");
    devCount = 2;
    applyImagePath = "C:\\OTHER.SYS";
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, "rdcumidi.sys: Setup could not check whether") &&
          !strstr(output, advice) && !flagChanged && !flagSteps,
          "/list reports an unverified image path without suggesting an update");
    lastScanOk = 0;
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, "rdcumidi.sys: Setup could not check whether") &&
          !strstr(output, advice) && !flagChanged && !flagSteps,
          "/list reports incomplete device inventory without suggesting an update");
}

static void test_video_image_reuse(void)
{
    static char old[] = "[Version]\r\nDriverVer=12/31/2000,0.1.0.0\r\n";
    static char current[] = "[Version]\r\nDriverVer=01/01/2001,0.1.1.0\r\n";
    static char laterDate[] = "[Version]\r\nDriverVer=01/01/2002,0.1.1.0\r\n";
    static char laterVersion[] = "[Version]\r\nDriverVer=01/01/2001,0.1.2.0\r\n";
    static const char inf[] = "C:\\RDC\\CLASS\\rdcuvdu.inf";
    static const char oem[] = "C:\\WIN\\INF\\oem41.inf";
    static const char sys[] = "C:\\RDC\\CLASS\\rdcuvdu.sys";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcuvdu.sys";
    static const char *const ids[] = { "USB\\VID_0001&PID_0001", NULL };

    reset(1);
    videoFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    api.CopyOem = fixture_stage_copy;
    api.UpdateDriver = fixture_update_driver;
    release_text(oem, old, oldHash);
    release_text(inf, current, newHash);
    fx_add(sys, newHash);
    fx_add(live, oldHash);
    devCount = 1;
    memset(devs, 0, sizeof(devs[0]));
    strcpy(devs[0].Id, "owned");
    strcpy(devs[0].Service, "rdcuvdu");
    strcpy(devs[0].InfPath, "oem41.inf");
    devs[0].InfPathState = devs[0].Present = 1;
    applyImagePath = "System32\\Drivers\\rdcuvdu.sys";
    CHECK(inf_only_name(INST_FN_VIDEO) == NULL &&
          fn_apply_image(INST_FN_FLOPPY_NT, inf, "oem41.inf") == 0 &&
          !flagRestart && !flagChanged,
          "the class INF refresh and video image paths have distinct rows");
    CHECK(cls_stage_one(INST_VID_INF, 1, ids, 1, "oem41.inf") &&
          videoBinds == 1 && !videoStages && same_file(live, sys),
          "XP video reuses the old OEM INF and offers the selected package without force");
    fx_add(live, oldHash);
    flagRestart = 0;
    release_text(oem, laterDate, oldHash);
    CHECK(fn_apply_image(INST_FN_VIDEO, inf, NULL) == -1 && !flagRestart &&
          !same_file(live, sys), "NT refuses a later DriverVer date");
    release_text(oem, laterVersion, oldHash);
    CHECK(fn_apply_image(INST_FN_VIDEO, inf, NULL) == -1 && !flagRestart &&
          !same_file(live, sys), "NT refuses a later DriverVer version");
}

static void test_release_image_older_binding(void)
{
    static char list[] = "rdcumidi.inf\r\nrdcumidi.sys\r\nEND\r\n";
    static char old[] = "[Version]\r\nDriverVer=01/01/2000,0.1.0.0\r\n[Older]\r\n";
    static char current[] = "[Version]\r\nDriverVer=01/01/2001,0.1.1.0\r\n[Current]\r\n";
    static char rebuilt[] = "[Version]\r\nDriverVer = 01/01/2001,0.1.1.0\r\n[Rebuilt]\r\n";
    static char later[] = "[Version]\r\nDriverVer=01/01/2002,0.1.2.0\r\n[Later]\r\n";
    const char oem[] = "C:\\WIN\\INF\\oem41.inf";
    const char live[] = "C:\\WIN\\System32\\Drivers\\rdcumidi.sys";
    const char inf[] = "C:\\LOCAL\\rdcumidi.inf";
    const char sys[] = "C:\\LOCAL\\rdcumidi.sys";
    char path[INST_PATH_CHARS], hash[65];
    INST_U32 tag;
    int newer;

    for (newer = 0; newer <= 2; newer++) {
        char *archived = newer == 2 ? rebuilt : newer ? later : old;
        reset(1);
        envNow.Major = 5;
        envNow.Minor = 1;
        inst_sha256((const unsigned char *)archived, strlen(archived), hash);
        release_text(oem, archived, hash);
        release_text(inf, current, newHash);
        release_text(sys, "new", newHash);
        fx_add(live, oldHash);
        tag = 0;
        CHECK(tag_file("rdcumidi.inf", oem, &tag) && tag_file("rdcumidi.sys", sys, &tag),
              "hash the archived release fixture");
        local_copy_name(tag, applyArchiveTag, sizeof(applyArchiveTag));
        release_tagged(applyArchiveTag, list, "new", newHash);
        sprintf(path, "C:\\LEGACY\\%s\\rdcumidi.inf", applyArchiveTag);
        release_text(path, archived, hash);
        devCount = 1;
        memset(devs, 0, sizeof(devs[0]));
        strcpy(devs[0].Id, "disconnected");
        strcpy(devs[0].Service, "rdcumidi");
        strcpy(devs[0].InfPath, "oem41.inf");
        devs[0].InfPathState = 1;
        applyImagePath = "System32\\Drivers\\rdcumidi.sys";
        if (newer == 1) {
            CHECK(fn_apply_image(INST_FN_MIDI, inf, NULL) == -1 && !same_file(live, sys),
                  "NT refuses a newer disconnected binding even with a complete release tag");
        } else {
            CHECK(fn_apply_image(INST_FN_MIDI, inf, NULL) == 1 && same_file(live, sys),
                  "NT accepts a disconnected older binding proved by a complete release tag");
        }
    }
}

static void test_function_image_9x(void)
{
    static const int rows[] = {
        INST_FN_MIDI, INST_FN_PRINTER, INST_FN_SERIAL, INST_FN_VIDEO, INST_FN_UAC1
    };
    static const char monitor[] = "C:\\WIN\\SYSTEM\\rdcuprmn.dll";
    static const char monitorSide[] = "C:\\WIN\\SYSTEM\\rdcuprmn.IN$";
    const FN_IMAGE *image;
    const char *infRel, *sysRel, *name, *monRel;
    char live[INST_PATH_CHARS], side[INST_PATH_CHARS], source[INST_PATH_CHARS];
    char inf[INST_PATH_CHARS], installed[INST_PATH_CHARS], pkg[INST_PATH_CHARS];
    char list[512], text[512], hash[65], shared[64];
    size_t i;
    int mode;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        for (mode = 0; mode < 5; mode++) {
            reset(0);
            strcpy(root, "C:\\PKG");
            strcpy(srcDir, "C:\\RDC");
            CHECK(fn_apply_info(rows[i], &image), "9x row supplies image metadata");
            infRel = fn_9x_offer(rows[i]);
            sysRel = inst_pkg_rel(INST_FAM_9X, image->Sys);
            monRel = inst_pkg_rel(INST_FAM_9X, "rdcuprmn.dll");
            name = strrchr(infRel, '\\') + 1;
            sprintf(list, "%s\r\n%s\r\n%s\r\nEND\r\n", infRel, sysRel, monRel);
            release_text("C:\\RDC\\RDCUINST.LST", list, newHash);
            join(inf, sizeof(inf), srcDir, infRel);
            join(source, sizeof(source), srcDir, sysRel);
            join(pkg, sizeof(pkg), root, infRel);
            fx_add(inf, newHash);
            fx_add(pkg, newHash);
            join(pkg, sizeof(pkg), root, sysRel);
            fx_add(source, newHash);
            fx_add(pkg, mode == 3 ? oldHash : newHash);
            join(live, sizeof(live), "C:\\WIN\\System32\\Drivers", image->Sys);
            own_variant(live, ".IN$", side, sizeof(side));
            fx_add(live, oldHash);
            sprintf(text, "[Version]\r\nProvider=\"%s\"\r\n"
                    "[%s]\r\nCopyFiles=%s,Other.Copy\r\nAddReg=%s,Other.AddReg\r\n"
                    "[%s]\r\n%s\r\n[%s]\r\nHKR,,NTMPDriver,,%s\r\n",
                    mode == 2 ? "Foreign" : "Retro Driver Consortium",
                    image->Section9x, image->Copy9x, image->Add9x,
                    image->Copy9x, image->Sys, image->Add9x, image->Sys);
            inst_sha256((const unsigned char *)text, strlen(text), hash);
            sprintf(installed, "C:\\WIN\\INF\\OTHER\\Retro Driver Consortium%s", name);
            release_text(installed, text, hash);
            devCount = 1;
            memset(devs, 0, sizeof(devs[0]));
            devs[0].InfPathState = devs[0].Present = 1;
            strcpy(devs[0].Service, image->Service);
            strcpy(devs[0].Id, "printer-or-class");
            strcpy(devs[0].Driver, "Class\\0000");
            sprintf(devs[0].InfPath, "Retro Driver Consortium%s", name);
            sprintf(shared, "foreign.sys,%s", image->Sys);
            padNtMpDriver = mode == 1 ? shared : image->Sys;
            if (mode == 4) {
                devCount = 2;
                devs[1] = devs[0];
                devs[1].Present = 0;
                strcpy(devs[1].Id, "disconnected");
                strcpy(devs[1].Driver, "Class\\0001");
                strcpy(devs[1].InfPath, "foreign.inf");
            }
            padInfSection = image->Section9x;
            residentFixture = 1;
            if (rows[i] == INST_FN_PRINTER) {
                monitorDriver = "rdcuprmn.dll";
                join(pkg, sizeof(pkg), srcDir, monRel);
                fx_add(pkg, newHash);
                join(pkg, sizeof(pkg), root, monRel);
                fx_add(pkg, newHash);
                fx_add(monitor, oldHash);
            }
            if (mode == 0) {
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 &&
                      flagRestart && !flagFailed && same_file(side, source) &&
                      !same_file(live, source), "9x queues only the verified owned SYS bytes");
                if (rows[i] == INST_FN_PRINTER) {
                    CHECK(file_state(monitorSide) == 1 && queue9x == 2,
                          "9x stages the registered printer monitor under SYSTEM");
                    fx_delete(monitor);
                    CHECK(MoveFileA(monitorSide, monitor), "WININIT applies the monitor");
                }
                fx_delete(live);
                CHECK(MoveFileA(side, live), "WININIT applies the SYS");
                flagRestart = 0;
                CHECK(fn_apply_image(rows[i], inf, NULL) == 1 && !flagRestart && !flagFailed,
                      "9x verifies the resident byte hashes on the next run");
            } else {
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 &&
                      flagFailed && !flagRestart && !queue9x && file_state(side) == 0,
                      mode == 4 ? "9x refuses a disconnected foreign binding" :
                      "9x refuses unowned NTMPDriver or INF, and divergent flat media");
            }
        }
    }
}

static void test_unverified_printer_monitor(void)
{
    static const char monitor[] = "C:\\WIN\\SYSTEM\\rdcuprmn.dll";
    static const char *const drivers[] = {
        "foreign.dll",
        "rdcuprmn.dll, a Driver value that is too long for the registry read buffer"
    };
    int i;

    for (i = 0; i < 2; i++) {
        reset(0);
        strcpy(root, "C:\\PKG");
        strcpy(srcDir, "C:\\RDC");
        release_text("C:\\RDC\\RDCUINST.LST",
                     "USBDRV\\printer\\98-me\\rdcuprmn.dll\r\nEND\r\n", newHash);
        fx_add("C:\\RDC\\USBDRV\\printer\\98-me\\rdcuprmn.dll", newHash);
        fx_add("C:\\PKG\\USBDRV\\printer\\98-me\\rdcuprmn.dll", newHash);
        fx_add(monitor, oldHash);
        residentFixture = 1;
        monitorDriver = drivers[i];
        CHECK(fn_apply_monitor_9x(monitor) == -1 && flagFailed && !queue9x &&
              file_state("C:\\WIN\\SYSTEM\\rdcuprmn.IN$") == 0,
              "9x refuses a foreign or unreadable printer monitor Driver");
    }
}

static void test_storage_image_restart(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys";
    static const char side[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.IN$";
    static const char inf[] = "C:\\WIN\\INF\\rdcumsc.inf";
    static const char source[] = "C:\\PKG\\rdcumsc.sys";
    static const char sourceInf[] = "C:\\PKG\\rdcumsc.inf";
    char what[64], nextHash[65];
    int mode, puts;

    memset(nextHash, 'C', 64);
    nextHash[64] = '\0';
    for (mode = 0; mode < 7; mode++) {
        reset(0);
        storageFixture = txFixture = residentFixture = 1;
        installDirStatus = ERROR_SUCCESS;
        installDir = toolDir;
        nusbHaveDriver = storChosen = storHere = 1;
        fnChoice.Tick[INST_FN_STORAGE] = 1;
        nusbRes.Outcome = NUSB_CLEAN;
        fx_add(source, oldHash);
        fx_add(sourceInf, oldHash);
        fn_install_row(INST_FN_STORAGE);
        CHECK(storFrontDone && selection[0] && same_file(image, source) &&
              same_file(inf, sourceInf) && !flagFailed,
              "storage commits the baseline front-end selection");

        flagRestart = flagChanged = fnRecovered = 0;
        frontLocked = 1;
        frontUndoFails = mode == 1;
        frontQueueFails = mode == 6;
        fx_add(source, newHash);
        fx_add(sourceInf, newHash);
        fn_install_row(INST_FN_STORAGE);
        CHECK(fnStorageDeferred == 1 && !storFrontDone && fnRecovered == 2 &&
              !same_file(inf, sourceInf) && strstr(selection, oldHash),
              "locked storage defers queueing until the transaction unwinds");
        if (mode == 1) {
            CHECK(!queue9x && flagFailed && !flagRestart && !frontQueued[0],
                  "storage leaves WININIT alone when rollback fails");
            continue;
        }
        if (mode == 6) {
            CHECK(queue9x == 1 && flagFailed && !flagRestart &&
                  !frontQueued[0] && file_state(side) == 0,
                  "storage restores its previous receipt when the queue write failed");
            continue;
        }
        CHECK(frontQueueRecovery == 2 && flagRestart && !flagFailed &&
              queue9x == 1 && fn_apply_pending_9x("C:\\WIN", what, sizeof(what)) == 1 &&
              inst_eq(what, "rdcumsc.sys") && strstr(output, "then run Setup again"),
              "storage queues a verified side image after rollback");
        if (mode == 0) {
            opts.List = opts.Uninstall = 1;
            flagRestart = flagSteps = 0;
            output[0] = '\0';
            fn_remove_plan();
            CHECK(fn_remove_row(INST_FN_STORAGE) && !flagRestart && !flagFailed &&
                  !flagSteps && strstr(output, "Uninstall would keep") &&
                  !strstr(output, "rdcumsc: would be removed") &&
                  !strstr(output, "rdcumsc.sys would be removed") &&
                  !strstr(output, "rdcumsc.inf would be removed") && file_state(side) == 1 &&
                  file_state(inf) == 1 && file_state(image) == 1 && selection[0],
                  "/list keeps the storage pair and selection while WININIT is pending");
            opts.List = opts.Uninstall = 0;
        }
        puts = frontPuts;
        if (mode != 0) {
            fx_add(source, nextHash);
            fx_add(sourceInf, nextHash);
        }
        flagRestart = 0;
        fn_install_row(INST_FN_STORAGE);
        CHECK(flagRestart && !flagFailed && queue9x == 1 && frontPuts == puts &&
              !storFrontDone && !same_file(side, image),
              "an exact storage rename defers even a different package until restart");

        fx_delete(image);
        CHECK(MoveFileA(side, image), "WININIT applies the storage image");
        fx_delete("C:\\WIN\\WININIT.INI");
        flagRestart = frontLocked = 0;
        if (mode == 3) {
            fnChoice.Tick[INST_FN_STORAGE] = 0;
        } else if (mode == 4) {
            fx_add(image, nextHash);
            fx_add(source, oldHash);
        } else if (mode == 5) {
            frontLocked = 1;
            fn_install_row(INST_FN_STORAGE);
            CHECK(flagRestart && queue9x == 2 && same_file(side, source),
                  "storage can queue a second package after the first restart");
            fx_delete(side);
            fx_delete("C:\\WIN\\WININIT.INI");
            flagRestart = frontLocked = 0;
            fnChoice.Tick[INST_FN_STORAGE] = 0;
        }
        fn_install_row(INST_FN_STORAGE);
        if (mode == 3 || mode == 5) {
            CHECK(!flagFailed && !file_state(image) && !file_state(inf) &&
                  !selection[0] && !frontQueued[0],
                  "storage withdraws a landed queued SYS and clears the receipt");
        } else if (mode == 4) {
            CHECK(flagFailed && !same_file(image, source) && !same_file(inf, sourceInf),
                  "storage refuses a resident hash outside the selection and queue receipt");
        } else {
            CHECK(storFrontDone && !flagFailed && !frontQueued[0] &&
                  same_file(inf, sourceInf) && same_file(image, source),
                  mode == 0 ? "storage commits the pair through the transaction after restart" :
                  "a different package can replace the landed storage SYS after restart");
        }
    }
}

static void test_storage_front_preflight(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys";
    static const char src[] = "C:\\PKG\\rdcumsc.sys";
    int mode;

    for (mode = 0; mode < 4; mode++) {
        reset(0);
        nusbHaveDriver = storChosen = storHere = storBridgeOk = 1;
        nusbRes.Outcome = NUSB_CLEAN;
        fx_add(src, newHash);
        fx_add("C:\\PKG\\rdcumsc.inf", newHash);
        if (mode != 0) {
            fx_add(image, mode == 1 ? newHash : oldHash);
        }
        if (mode == 3) {
            release_text("C:\\WIN\\WININIT.INI",
                         "[rename]\r\nC:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys=C:\\OTHER.SYS\r\n",
                         oldHash);
        } else {
            devCount = 1;
            memset(devs, 0, sizeof(devs[0]));
            strcpy(devs[0].Id, "unverified");
            strcpy(devs[0].Driver, "Class\0000");
            padNtMpDriver = "rdcumsc.sys";
            padInfSection = "Unknown";
        }
        stor_front_install();
        if (mode < 2) {
            CHECK(storFrontDone && same_file(src, image) && !flagFailed,
                  "storage publishes without a binding proof when no SYS is replaced");
        } else {
            CHECK(!storFrontDone && flagFailed && !flagRestart && !frontPuts &&
                  !same_file(src, image),
                  mode == 2 ? "storage refuses replacement with an unverified binding" :
                  "storage refuses a foreign WININIT entry");
        }
    }
}

static void test_release_withdrawal(void)
{
    int blocked, row;
    for (blocked = 0; blocked < 2; blocked++) {
        release_removal_fixture(INST_FN_GAMEPAD);
        if (blocked) {
            set_store_device(1);
        }
        fn_install_row(INST_FN_GAMEPAD);
        CHECK(!mediaPurges && file_state(releaseList) &&
              file_state("C:\\LEGACY\\AABB1234\\rdcupad.sys") &&
              file_state("C:\\LEGACY\\AABB1234\\rdcupadx.PNF") &&
              file_state(controllerList) && !strstr(output, "run uninstall again"),
              "NT untick keeps the gamepad media whether withdrawal succeeds or fails");
    }
    for (row = INST_FN_MIDI; row <= INST_FN_SERIAL; row++) {
        const char *inf;
        const char *sys;
        char marker[INST_PATH_CHARS], path[INST_PATH_CHARS];
        char list[80];

        if (row == INST_FN_PRINTER) {
            continue;
        }
        reset(1);
        releaseFixture = 1;
        envNow.Major = 5;
        envNow.Minor = 1;
        journalValues = 1;
        inf = inst_fn_release_file(row, &envNow, 0);
        sys = inst_fn_release_file(row, &envNow, 1);
        sprintf(marker, "C:\\LEGACY\\CLASS\\%s.inf", instFn[row].Id);
        sprintf(releaseSelection[row], "2 C 00000000 %s %s", newHash, marker);
        fx_add(marker, newHash);
        sprintf(list, "%s\r\n%s\r\nEND\r\n", inf, sys);
        release_text(releaseList, list, oldHash);
        release_source(releaseMedia, row);
        join(path, sizeof(path), releaseMedia, sys);
        fn_install_row(row);
        CHECK(!mediaPurges && file_state(releaseList) && file_state(path) &&
              !releaseSelection[row][0],
              "NT untick keeps copy-only MIDI and serial media and clears their Selection");
    }
}

static void test_release_uninstall(void)
{
    int blocked;

    for (blocked = 0; blocked < 2; blocked++) {
        release_removal_fixture(INST_FN_GAMEPAD);
        opts.Uninstall = opts.List = 1;
        padPending = blocked == 0;
        padPendingFault = blocked != 0;
        keptRetry = 0;
        api.SetCiParams = api.SetRegProp = fixture_setup_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        CHECK(run_uninstall_nt() == INST_EXIT_STEPS &&
              strstr(output, blocked ? "restart record could not be read" : "update pending") &&
              !flagRestart && !strstr(output, "STOPPED") &&
              !strstr(output, "run uninstall again") && !strstr(output, "rdcupad: would be removed") &&
              !scanCalls && !keptRetry && !mediaPurges && file_state(releaseList),
              "/list stops at a pending or unreadable gamepad restart marker without changes");
    }
    release_removal_fixture(INST_FN_GAMEPAD);
    opts.Uninstall = opts.Yes = 1;
    padPending = 1;
    run_uninstall_nt();
    CHECK(flagRestart && strstr(output, "update pending") &&
          file_state(releaseList) && !mediaPurges,
          "NT uninstall stops while SetupAPI still needs a restart");
    padPending = flagRestart = 0;
    padPendingFault = 1;
    run_uninstall_nt();
    CHECK(!flagRestart && strstr(output, "restart record could not be read") &&
          file_state(releaseList) && !mediaPurges,
          "an unreadable restart record retains the uninstall without asking for reboot");
    for (blocked = 0; blocked < 3; blocked++) {
        release_removal_fixture(INST_FN_GAMEPAD);
        if (blocked) {
            set_store_device(1);
            strcpy(devs[0].Service, "rdcupad");
            devs[0].InfPathState = blocked == 1 ? 1 : -1;
        }
        opts.Uninstall = opts.Yes = 1;
        padRename = 1;
        api.SetCiParams = api.SetRegProp = fixture_setup_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        CHECK_EQ(run_uninstall_nt(), blocked ? INST_EXIT_FAILED : INST_EXIT_DONE,
                 "NT uninstall returns failure when release withdrawal is blocked");
        CHECK(mediaPurges == !blocked && file_state(releaseList) == (blocked != 0),
              "NT uninstall keeps the release media on withdrawal failure");
        CHECK((strstr(output, "Remove the USB gamepad in Device Manager and run uninstall again.") != NULL)
              == (blocked == 1), "gamepad retry message requires a confirmed device reference");
    }

    release_removal_fixture(INST_FN_GAMEPAD);
    opts.Uninstall = opts.Yes = 1;
    envNow.Arch = INST_ARCH_AMD64;
    envNow.Major = 6;
    envNow.Minor = 0;
    api.SetCiParams = api.SetRegProp = fixture_setup_marker;
    fixtureUasDeferred = 1;
    keptRetry = serviceSweep = 0;
    certMask = 3;
    certOwned = 2;
    CHECK(run_uninstall_nt() != INST_EXIT_DONE && keptRetry && flagRestart &&
          !certRemoves && !mediaPurges && !serviceSweep,
          "deferred UAS stops before releasing trust and keeps ARP for retry");

    fixtureUasDeferred = 0;
    release_removal_fixture(INST_FN_MFR);
    set_store_device(1);
    opts.Uninstall = 1;
    CHECK(!fn_remove_row(INST_FN_MFR) &&
          strstr(output, "Remove the device using the Manufacturer driver in Device Manager"),
          "the Manufacturer retry names Device Manager when its INF is in use");
}

static void test_release_9x_choices(void)
{
    static char prior[] = "USBDRV\\gamepad\\98-me\\rdcupad9.inf\r\n"
                          "USBDRV\\serial\\98-me\\rdcuser9.inf\r\nEND\r\n";
    reset(0);
    classOwned = 1;
    strcpy(root, "C:\\PKG");
    pkgFam = INST_FAM_9X;
    release_text("C:\\RDC\\RDCUINST.LST", prior, oldHash);
    release_source("C:\\PKG\\USBDRV\\gamepad\\98-me", INST_FN_GAMEPAD);
    release_source("C:\\PKG\\USBDRV\\midi\\98-me", INST_FN_MIDI);
    release_source("C:\\PKG\\USBDRV\\serial\\98-me", INST_FN_SERIAL);
    CHECK(fn_read() && fnHad[INST_FN_GAMEPAD] && fnChoice.Tick[INST_FN_GAMEPAD] &&
          fnHad[INST_FN_SERIAL] && fnChoice.Tick[INST_FN_SERIAL] &&
          !fnChoice.Tick[INST_FN_MIDI] && !fnChoice.Tick[INST_FN_PRINTER],
          "9x re-selects only the release rows in the earlier flat list");
    inst_fn_tick(&fnChoice, &envNow, INST_FN_SERIAL, 0);
    fx_delete("C:\\PKG\\USBDRV\\serial\\98-me\\rdcuser.sys");
    fn_read_files();
    inst_eng_fn_all(1);
    CHECK(fnChoice.Tick[INST_FN_GAMEPAD] && fnChoice.Tick[INST_FN_MIDI] &&
          !fnChoice.Tick[INST_FN_SERIAL] && !fnChoice.Tick[INST_FN_PRINTER],
          "Select all skips an incomplete release row and missing printer media");
    inst_eng_fn_all(0);
    CHECK(fnChoice.Tick[INST_FN_GAMEPAD] && !fnChoice.Tick[INST_FN_MIDI],
          "clearing Select all restores the independent gamepad and MIDI choices");
}

static void test_offer_9x(void)
{
    static const char floppy[] = "USBDRV\\floppy\\98-me\\rdcuflp9.inf";
    char list[256];
    int copies = 0;
    FX_FILE *journal;
    static char rows[] = "USBDRV\\floppy\\98-me\\rdcuflp9.inf\r\n"
                         "USBDRV\\floppy\\98-me\\rdcuflpm.inf\r\n";
    static char oldRows[] = "USBDRV\\retired\\98-me\\retired.inf\r\n";
    char nearLimit[256];

    reset(0);
    envNow.Major = 4;
    envNow.Minor = 10;
    pkgFam = INST_FAM_9X;
    strcpy(root, "C:\\PKG");
    strcpy(pkgDir, "C:\\PKG\\98-me");
    memset(pkgHave, 0, sizeof(pkgHave));
    fx_add("C:\\PKG\\98-me\\rdcuxhci.sys", oldHash);
    fx_add("C:\\PKG\\USBDRV\\floppy\\98-me\\rdcuflp9.inf", oldHash);
    fx_add("C:\\PKG\\USBDRV\\test\\uac1\\98-me\\rdcuuac1.inf", oldHash);
    usbInclude = fnReady = 1;
    uasInclude = 0;
    memset(&fnChoice, 0, sizeof(fnChoice));
    fnChoice.Tick[0] = 1;
    offerCopy = NULL;
    offerJournal[0] = '\0';
    CHECK(package_files(capture_offer, &copies) && copies == 1 &&
          offerCopy != NULL && inst_eq(offerCopy, floppy),
          "the copy walk selects only the ticked 98 SE offer");
    journal = fx_add("C:\\RDC\\RDCUINST.LST", oldHash);
    journal->bytes = rows;
    journal->size = (DWORD)strlen(rows);
    strcpy(oldToolDir, "C:\\OLD");
    journal = fx_add("C:\\OLD\\RDCUINST.LST", oldHash);
    journal->bytes = oldRows;
    journal->size = (DWORD)strlen(oldRows);
    CHECK(devicepath_compose("C:\\INF;C:\\OLD\\USBDRV\\retired\\98-me",
                             "C:\\LEGACY", toolDir, list, sizeof(list), 1) &&
          inst_eq(list, "C:\\INF;C:\\RDC;C:\\RDC\\USBDRV\\floppy\\98-me"),
          "DevicePath adds the shared folder once and drops the retired folder");
    memset(nearLimit, 'x', 248);
    nearLimit[248] = '\0';
    envNow.Minor = 90;
    CHECK(devicepath_compose(nearLimit, "C:\\LEGACY", toolDir, list, sizeof(list), 1) &&
          strlen(list) == 255 && inst_9x_devicepath_room(list, 259) &&
          strstr(list, ";C:\\RDC") != NULL && strstr(list, "USBDRV") == NULL,
          "ME gives the basic install folder priority over offers at the limit");
    envNow.Minor = 10;
    CHECK(devicepath_compose("C:\\INF;C:\\RDC;C:\\RDC\\USBDRV\\floppy\\98-me",
                             "C:\\LEGACY", NULL, list, sizeof(list), 0) &&
          inst_eq(list, "C:\\INF"), "uninstall withdraws the journaled offer");
    classOwned = 1;
    fnChoice.Tick[0] = 0;
    CHECK(fn_read() && fnChoice.Tick[0], "a rerun reads the selection from the source list");
    inst_fn_tick(&fnChoice, &envNow, 0, 0);
    CHECK(!offer_9x_selected(floppy), "an explicit untick supersedes the recorded selection");
    CHECK(devicepath_compose("C:\\INF;C:\\RDC;C:\\RDC\\USBDRV\\floppy\\98-me",
                             "C:\\LEGACY", toolDir, list, sizeof(list), 2) &&
          inst_eq(list, "C:\\INF;C:\\RDC"), "projection uses the unticked rerun choice");
    CHECK(inst_eng_fn_line(0, toolDir, list, sizeof(list)) &&
          inst_eq(list, "rdcuflp9: removed"),
          "the plan reports that the earlier 98 SE offer is withdrawn");
    offerCopy = NULL;
    offerJournal[0] = '\0';
}

static void test_video_and_audio_copy(void)
{
    static const char *const paths[] = {
        "USBDRV\\video\\98-me\\rdcuvdu.inf", "USBDRV\\video\\98-me\\rdcuvdu.sys",
        "USBDRV\\video\\98-me\\rdcucam.exe",
        "USBDRV\\test\\uac1\\98-me\\rdcuuac1.inf", "USBDRV\\test\\uac1\\98-me\\rdcuuac1.sys",
        "USBDRV\\test\\uac1\\98-me\\README.TXT"
    };
    static char rows[] = "USBDRV\\video\\98-me\\rdcuvdu.inf\n"
                         "USBDRV\\test\\uac1\\98-me\\rdcuuac1.inf\n";
    char path[INST_PATH_CHARS], line[INST_PATH_CHARS], projected[512];
    int i, copies;
    FX_FILE *f;
    TEXTBUF summary;

    reset(0);
    pkgFam = INST_FAM_9X;
    strcpy(root, "C:\\PKG");
    strcpy(pkgDir, "C:\\PKG\\98-me");
    memset(pkgHave, 0, sizeof(pkgHave));
    fx_add("C:\\PKG\\98-me\\rdcuxhci.sys", oldHash);
    for (i = 0; i < (int)(sizeof(paths) / sizeof(paths[0])); i++) {
        join(path, sizeof(path), root, paths[i]);
        fx_add(path, oldHash);
    }
    strcpy(devicePath, "C:\\INF");
    vidCarried = INST_VID_P_BOTH;
    fnChoice.Tick[INST_FN_VIDEO] = fnChoice.Tick[INST_FN_UAC1] = 1;
    vidRead = 1;
    fnServed[INST_FN_VIDEO] = 1;
    vidWay = INST_VID_KEEP;
    copies = 0;
    CHECK(package_files(capture_offer, &copies) && copies == 6 &&
          strstr(offerJournal, "USBDRV\\video\\98-me\\rdcucam.exe\n"),
          "a served webcam and selected UAC1 copy both sets, including the viewer");
    CHECK(inst_eng_fn_line(INST_FN_VIDEO, toolDir, line, sizeof(line)) &&
          strstr(line, "copied for the hardware wizard"),
          "a selected 9x webcam is offered to the wizard");
    CHECK(inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)) &&
          strstr(line, "copied for testing; the hardware wizard can find it"),
          "the UAC1 line describes its test copy");
    vidWay = INST_VID_UNREAD;
    fnServed[INST_FN_VIDEO] = -1;
    copies = 0;
    CHECK(package_files(capture_offer, &copies) && copies == 6,
          "a selected webcam is copied when the service read is inconclusive");
    vidStaged = fnHad[INST_FN_VIDEO] = 1;
    fnChoice.Tick[INST_FN_VIDEO] = 0;
    copies = 0;
    CHECK(package_files(capture_offer, &copies) && copies == 3 &&
          inst_eng_fn_line(INST_FN_VIDEO, toolDir, line, sizeof(line)) &&
          inst_eq(line, "rdcuvdu: removed"),
          "an untick withdraws the earlier webcam even after an inconclusive read");

    f = fx_add("C:\\RDC\\RDCUINST.LST", oldHash);
    f->bytes = rows;
    f->size = (DWORD)strlen(rows);
    fnChoice.Tick[INST_FN_VIDEO] = 1;
    for (i = 0; i < 2; i++) {
        /* The install folder fits in the first case and overflows in the second. */
        size_t n = i ? 277 : 265;
        char longList[INST_PATH_CHARS];
        memset(longList, 'x', n);
        longList[n] = '\0';
        /* The normal fixture DevicePath fits in 256 bytes. Use the real
         * compose and final journal walk for the longer values. */
        CHECK(devicepath_compose(longList, "C:\\LEGACY", toolDir,
                                 projected, sizeof(projected), 1) &&
              strstr(projected, "USBDRV") == NULL &&
              inst_9x_devicepath_room(projected, dp_9x_max()) == !i,
              "the base and offer limits are handled separately");
        CHECK(devicepath_compose(longList, "C:\\LEGACY", toolDir,
                                 projected, sizeof(projected), 2) &&
              strstr(projected, "USBDRV") == NULL &&
              inst_9x_devicepath_room(projected, dp_9x_max()) == !i,
              "the External offer projection still receives an oversized base");
    }
    memset(devicePath, 'x', 254);
    devicePath[254] = '\0';
    CHECK(inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)) &&
          strstr(line, "browse to its folder"),
          "the test-copy plan calls out manual browsing when its folder will not fit");
    flagSteps = 0;
    strcpy(stepsText, "Steps from a previous pass.");
    helperRan = 1;
    CHECK(steps_9x_after_helper() == 0 && stepsText[0] == 0,
          "the helper-only path clears the earlier Finish steps");
    helperRan = 0;
    offer_devicepath_steps(toolDir);
    CHECK(flagSteps && strstr(stepsText, "C:\\RDC\\USBDRV\\video\\98-me") &&
          strstr(stepsText, "C:\\RDC\\USBDRV\\test\\uac1\\98-me"),
          "the Finish steps name each omitted offer folder");
    CHECK(inst_starts(stepsText, "\nWhat to do now\n") &&
          strstr(stepsText + strlen("\nWhat to do now\n"), "What to do now") == NULL,
          "the first omitted offer opens the Finish steps once");

    fx_file("C:\\PKG\\USBDRV\\test\\uac1\\98-me\\rdcuuac1.sys")->state = 0;
    classOwned = 1;
    CHECK(fn_read() && fnHad[INST_FN_UAC1] && fnMissing[INST_FN_UAC1] &&
          !offer_9x_selected(paths[3]),
          "the earlier UAC1 copy is withdrawn when the test set is incomplete");
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, "Test:\n  rdcuuac1: removed"),
          "the plan reports the withdrawn UAC1 copy");
    summary.text[0] = '\0';
    summary_fn_choices(&summary);
    CHECK(strstr(summary.text, "- rdcuuac1: removed\n"),
          "the Summary reports the withdrawn UAC1 copy");
    usbInclude = 0;
    CHECK(!inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)),
          "a run without USB leaves the earlier UAC1 copy alone");
    usbInclude = 1;
    envNow.Minor = 90;
    CHECK(!inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)),
          "an earlier 98 SE UAC1 copy does not get a removal line on ME");
    classOwned = 1;
    CHECK(fn_read() && !fnHad[INST_FN_UAC1] &&
          !inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)),
          "ME ignores a 98 SE UAC1 journal entry");
}

static void test_offer_journal(void)
{
    static char rows[] = "#TAG 12345678\r\nUSBDRV\\retired\\98-me\\retired.inf\r\nEND\r\n";
    static const char copied[] = "C:\\RDC\\USBDRV\\retired\\98-me\\retired.inf";
    static const char work[] = "C:\\RDC\\RDCUINST.NEW";
    static const char workFile[] = "C:\\RDC\\RDCUINST.NEW\\USBDRV\\retired\\98-me\\retired.inf";
    static const char workList[] = "C:\\RDC\\RDCUINST.NEW\\RDCUINST.LST";
    FX_FILE *f;

    reset(0);
    strcpy(root, "C:\\PKG");
    f = fx_add(workList, oldHash);
    f->bytes = rows;
    f->size = (DWORD)strlen(rows);
    fx_add(workFile, oldHash);
    offerPruned[0] = offerParent[0] = '\0';
    CHECK(flat_move_in(work) && file_state(copied) == 1 && !file_state(workFile) &&
          inst_eq(offerParent, "C:\\RDC\\USBDRV\\retired\\98-me") &&
          inst_eq(offerPruned, "C:\\RDC\\RDCUINST.NEW\\USBDRV\\retired\\98-me"),
          "swap makes the destination parent and prunes nested staging");
    fx_add(work, oldHash);
    fx_add("C:\\RDC\\USBDRV\\retired\\98-me\\retired.PNF", oldHash);
    offerPruned[0] = '\0';
    CHECK(flat_drop_work(toolDir) && !file_state(copied) && !file_state(workList) &&
          inst_eq(offerPruned, "C:\\RDC\\USBDRV\\retired\\98-me"),
          "interrupted swap removes the orphaned copy and staging journal");

    f = fx_add("C:\\RDC\\RDCUINST.LST", oldHash);
    f->bytes = rows;
    f->size = (DWORD)strlen(rows);
    fx_add(copied, oldHash);
    offerPruned[0] = '\0';
    CHECK(flat_remove_list(toolDir, INST_FLAT_LIST) && !file_state(copied) &&
          !file_state("C:\\RDC\\USBDRV\\retired\\98-me\\retired.PNF") &&
          !file_state("C:\\RDC\\RDCUINST.LST") &&
          inst_eq(offerPruned, "C:\\RDC\\USBDRV\\retired\\98-me"),
          "uninstall deletes a no-longer-shipped offer, its PNF and journal");
}

static void test_max_journal_path(void)
{
    FNCTX saved, decoded;
    char key[INST_PATH_CHARS], value[FN_RECORD_CHARS];
    LONG status;
    const char *operation;

    reset(1);
    txFixture = 1;
    journalOpen = ERROR_SUCCESS;
    memset(&saved, 0, sizeof(saved));
    saved.Row = INST_FN_AUDIO;
    saved.Mode = 'S';
    strcpy(saved.Token, "00000001");
    strcpy(saved.Hash, oldHash);
    strcpy(saved.ImageHash, newHash);
    strcpy(saved.CatalogHash, oldHash);
    memset(saved.Path, 'a', sizeof(saved.Path) - 1);
    memcpy(saved.Path, "C:\\", 3);
    fn_encode(&saved, intent);
    fn_journal_path(saved.Row, key, sizeof(key));
    CHECK(fn_journal_read(key, "Intent", value, sizeof(value), &status, &operation) == 1 &&
          fn_decode(value, &decoded) && inst_eq(decoded.Path, saved.Path) &&
          inst_eq(decoded.CatalogHash, saved.CatalogHash),
          "read and decode a format-4 journal with a maximum-length path");
}

static void test_wizard_copy_source(void)
{
    static char original[] =
        "[Version]\r\nLayoutFile=layout.inf\r\n"
        "[SourceDisksNames]\r\n1=%Disk%,rdcuxhci.sys,,\r\n";
    static char projected[] =
        "[Version]\r\nLayoutFile=layout.inf\r\n"
        "[SourceDisksNames]\r\n1=%Disk%,rdcuxhci.sys,,\"C:\\RDC\"\r\n";
    static char unusual[] =
        "[SourceDisksNames]\r\n1=%Disk%,rdcuxhci.sys,,\r\n"
        "2=%Disk%,,,%path%\r\n";
    static const char rel[] = "rdcuxhci.inf";
    static const char installed[] = "C:\\RDC\\rdcuxhci.inf";
    static const char staged[] = "C:\\RDC\\RDCUINST.NEW\\rdcuxhci.inf";
    char expected[65], found[65];
    FX_FILE *file;
    COPY_CTX copy;

    reset(0);
    pkgFam = INST_FAM_9X;
    strcpy(pkgDir, "C:\\PKG\\98-me");
    strcpy(toolDir, "C:\\RDC");
    file = fx_add("C:\\PKG\\98-me\\rdcuxhci.inf", oldHash);
    file->bytes = original;
    file->size = sizeof(original) - 1;
    inst_sha256((const unsigned char *)projected, sizeof(projected) - 1,
                expected);
    copy.List = fopen("src9x-copy.lst", "w");
    CHECK(copy.List != NULL, "open the fixture's local copy journal");
    if (copy.List == NULL) {
        return;
    }
    copy.Dir = "C:\\RDC\\RDCUINST.NEW";
    copy.Count = 0;
    strcpy(sourcePath, "C:\\WIN98");
    sourcePathWrites = 0;
    failInfWrite = 1;
    CHECK(!copy_one(rel, &copy) && partialInfWrites == 1 &&
          file_state(staged) == 0 && copy.Count == 0,
          "a failed partial write removes the staged INF");
    /* CREATE_NEW must never delete a file it did not create. */
    fx_add(staged, oldHash);
    CHECK(!copy_one(rel, &copy) && partialInfWrites == 1 &&
          other_hash(staged, found) == 1 && inst_eq(found, oldHash),
          "a failed create leaves the existing INF in place");
    fx_delete(staged);
    CHECK(strcmp(sourcePath, "C:\\WIN98") == 0 && sourcePathWrites == 0,
          "the simulated interruption leaves Windows SourcePath intact");
    failInfWrite = 0;
    CHECK(copy_one(rel, &copy) &&
          other_hash(staged, found) == 1 && inst_eq(found, expected),
          "the real 9x copy writes the wizard's final media path");
    CHECK(strcmp(sourcePath, "C:\\WIN98") == 0 && sourcePathWrites == 0,
          "a retry leaves Windows SourcePath intact");

    file = fx_add(installed, oldHash);
    file->bytes = original;
    file->size = sizeof(original) - 1;
    CHECK(!flat_check_one(rel, NULL), "the fast path rejects a plain copy");
    file->bytes = projected;
    file->size = sizeof(projected) - 1;
    CHECK(flat_check_one(rel, NULL), "the fast path accepts the projected INF");

    file = fx_file("C:\\PKG\\98-me\\rdcuxhci.inf");
    file->bytes = unusual;
    file->size = sizeof(unusual) - 1;
    inst_sha256((const unsigned char *)unusual, file->size, file->sha);
    output[0] = '\0';
    fx_delete(staged);
    CHECK(copy_one(rel, &copy) &&
          strstr(output, "copying INF as is") != NULL &&
          fx_file(staged) != NULL && fx_file(staged)->size == file->size &&
          memcmp(fx_file(staged)->bytes, unusual, file->size) == 0,
          "an unusual later row logs fallback and copies the whole INF");
    CHECK(!flat_check_one(rel, NULL), "fallback rejects different bytes");
    CHECK(CopyFileA("C:\\PKG\\98-me\\rdcuxhci.inf", installed, FALSE) &&
          flat_check_one(rel, NULL), "fallback accepts an unchanged INF");
    fclose(copy.List);
    remove("src9x-copy.lst");
}

static void test_wizard_short_source(void)
{
    static char original[] = "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    static const char rel[] = "USBDRV\\storage\\98-me\\rdcurtsm.inf";
    static const struct {
        const char *Folder;
        const char *Alias;
        const char *Expected;
    } cases[] = {
        { "C:\\USB Tools", "C:\\USBTOO~1",
          "[SourceDisksNames]\r\n1=%Disk%,,,"
          "\"C:\\USBTOO~1\\USBDRV\\storage\\98-me\"\r\n" },
        { "D:\\LongInstallName", "D:\\LONGIN~1",
          "[SourceDisksNames]\r\n1=%Disk%,,,"
          "\"D:\\LONGIN~1\\USBDRV\\storage\\98-me\"\r\n" },
        { "C:\\USB%KEY", "C:\\USB%KEY", NULL },
        { "D:\\LongWithoutAlias", "D:\\LongWithoutAlias", NULL },
        { "D:\\NoAlias", "", NULL }
    };
    char *args[] = { "setup", "/to", NULL };
    char err[128], staged[INST_PATH_CHARS], from[INST_PATH_CHARS];
    char expected[65], found[65];
    const char *bytes;
    unsigned i;
    FX_FILE *file;
    COPY_CTX copy;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset(0);
        pkgFam = INST_FAM_9X;
        strcpy(root, "C:\\PKG");
        args[2] = (char *)cases[i].Folder;
        CHECK(inst_parse_args(3, args, &opts, err, sizeof(err)) == 0,
              "parse the /to path for the flat-copy fixture");
        strcpy(toolDir, opts.To);
        shortToolDir = cases[i].Alias;
        join(from, sizeof(from), root, rel);
        bytes = cases[i].Expected != NULL ? cases[i].Expected : original;
        inst_sha256((const unsigned char *)bytes, strlen(bytes), expected);
        inst_sha256((const unsigned char *)original, sizeof(original) - 1, found);
        file = fx_add(from, found);
        file->bytes = original;
        file->size = sizeof(original) - 1;
        copy.List = fopen("src9x-short.lst", "w");
        CHECK(copy.List != NULL, "open a copy journal for the /to fixture");
        if (copy.List == NULL) return;
        copy.Dir = "C:\\STAGE";
        copy.Count = 0;
        join(staged, sizeof(staged), copy.Dir, rel);
        CHECK(copy_one(rel, &copy) && shortToolCalls == 1 &&
              other_hash(staged, found) == 1 && inst_eq(found, expected),
              cases[i].Folder);
        CHECK((strstr(output, "copying INF as is") != NULL) ==
              (cases[i].Expected == NULL), "log only a plain-copy fallback");
        fclose(copy.List);
        remove("src9x-short.lst");
    }
}

static void test_offer_current(void)
{
    static char data[] = "fixture";
    static char original[] = "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    static char projected[] =
        "[SourceDisksNames]\r\n1=%Disk%,,,"
        "\"C:\\RDC\\USBDRV\\floppy\\98-me\"\r\n";
    char projectedHash[65];
    static char journalRows[160];
    static const char rel[] = "USBDRV\\floppy\\98-me\\rdcuflp9.inf";
    char src[INST_PATH_CHARS], dst[INST_PATH_CHARS];
    FX_FILE *f;
    INST_U32 tag;

    reset(0);
    envNow.Major = 4;
    envNow.Minor = 10;
    pkgFam = INST_FAM_9X;
    strcpy(root, "C:\\PKG");
    strcpy(pkgDir, "C:\\PKG\\98-me");
    usbInclude = fnReady = 1;
    fnChoice.Tick[0] = 1;
    f = fx_add("C:\\PKG\\98-me\\rdcuxhci.sys", oldHash);
    f->bytes = data;
    f->size = sizeof(data) - 1;
    fx_add("C:\\RDC\\rdcuxhci.sys", oldHash)->size = f->size;
    join(src, sizeof(src), root, rel);
    join(dst, sizeof(dst), toolDir, rel);
    f = fx_add(src, oldHash);
    f->bytes = original;
    f->size = sizeof(original) - 1;
    fx_add(dst, oldHash)->size = f->size;
    fx_file(dst)->bytes = original;
    CHECK(package_tag(&tag), "the copy tag includes the selected offer");
    sprintf(journalRows, "#TAG %08lX\r\nrdcuxhci.sys\r\n%s\r\nEND\r\n",
            (unsigned long)tag, rel);
    f = fx_add("C:\\RDC\\RDCUINST.LST", oldHash);
    f->bytes = journalRows;
    f->size = (DWORD)strlen(journalRows);

    copyWorkCreated = copiedNow = 0;
    CHECK(!make_flat_copy() && copyWorkCreated && !copiedNow,
          "an unprojected installed offer starts a new copy");
    inst_sha256((const unsigned char *)projected, sizeof(projected) - 1,
                projectedHash);
    f = fx_add(dst, projectedHash);
    f->bytes = projected;
    f->size = sizeof(projected) - 1;
    copyWorkCreated = 0;
    CHECK(make_flat_copy() && !copyWorkCreated && !copiedNow &&
          strstr(output, "is up to date") != NULL,
          "the projected installed offer takes the up-to-date path");

    fnChoice.Tick[0] = 0;
    CHECK(!make_flat_copy() && copyWorkCreated && !copiedNow,
          "unticking the offer invalidates the tag and starts a new copy");
}

static void test_nt_allclass_gate(void)
{
    static const int kinds[] = { WWDM_SYS_NT3, WWDM_SYS_NT4 };
    char *args[] = { "setup", "/allclass" };
    char err[160];
    int i;

    reset(1);
    CHECK_EQ(inst_parse_args(2, args, &opts, err, sizeof(err)), 0,
             "parse the NT /allclass refusal fixture");
    ntwCalls = 0;
    for (i = 0; i < (int)(sizeof(kinds) / sizeof(kinds[0])); i++) {
        output[0] = '\0';
        CHECK(wwdm_gate(kinds[i]) == INST_EXIT_REFUSED && ntwCalls == 0 &&
              strstr(output, "/allclass requires Windows 98 SE through Windows 10."),
              "the rdc-winwdm gate refuses /allclass before starting NT Setup");
    }
    opts.AllClass = 0;
    opts.List = 1;
    CHECK(wwdm_gate(WWDM_SYS_NT4) == 0 && ntwCalls == 1,
          "the NT gate reaches the runner when /allclass is clear");
}

static void test_audio_systems(void)
{
    static const int systems[][4] = {
        {0, 4, 0, 0}, {0, 4, 10, 1}, {0, 4, 90, 1},
        {1, 4, 0, 0}, {1, 5, 0, 1}, {1, 5, 1, 1}, {1, 5, 2, 1},
        {1, 6, 0, 1}, {1, 6, 3, 1}, {1, 10, 0, 1}, {1, 10, 1, 0}
    };
    INST_ENV e;
    unsigned i;

    memset(&e, 0, sizeof(e));
    e.Arch = INST_ARCH_X86;
    for (i = 0; i < sizeof(systems) / sizeof(systems[0]); i++) {
        e.Nt = systems[i][0];
        e.Major = systems[i][1];
        e.Minor = systems[i][2];
        CHECK_EQ(inst_fn_for(INST_FN_AUDIO, &e), systems[i][3], "x86 Audio version range");
    }
}

static void test_audio_rollback(void)
{
    FNCTX c;
    char catalog[INST_PATH_CHARS];

    reset(1);
    txFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 2;
    envNow.Arch = INST_ARCH_AMD64;
    memset(&c, 0, sizeof(c));
    c.Row = INST_FN_AUDIO;
    c.Mode = 'S';
    strcpy(c.Token, "00000000");
    strcpy(c.From, "C:\\PKG\\rdcuaud.inf");
    strcpy(c.Path, "C:\\RDC\\CLASS\\rdcuaud.inf");
    strcpy(catalog, "C:\\RDC\\CLASS\\rdcuaud.cat");
    fx_add(c.From, newHash);
    fx_add("C:\\PKG\\rdcuaud.sys", newHash);
    fx_add("C:\\PKG\\rdcuaud.cat", newHash);
    CHECK(fn_begin_io(&c) && inst_starts(intent, "4 ") &&
          inst_eq(imageOldRecord, "-") && inst_eq(catalogOldRecord, "-"),
          "x64 intent records the complete set before copying");
    CHECK(fn_copy_io(&c) && fn_read_io(&c), "complete x64 set reads back");
    fx_add(catalog, oldHash);
    CHECK(!fn_read_io(&c) && !fn_recover(&c, "recover") && intent[0],
          "changed catalog prevents commit or deletion of unproved bytes");
    fx_add(catalog, newHash);
    CHECK(fn_recover(&c, "recover") && !intent[0] && !file_state(catalog) &&
          !file_state(c.Path) && !file_state("C:\\RDC\\CLASS\\rdcuaud.sys"),
          "recovering the abandoned x64 copy withdraws every journaled member");

    sprintf(selection, "4 S 00000001 %s %s %s %s",
            oldHash, oldHash, oldHash, c.Path);
    fx_add(c.Path, oldHash);
    fx_add("C:\\RDC\\CLASS\\rdcuaud.sys", oldHash);
    fx_add(catalog, oldHash);
    CHECK(fn_begin_io(&c) && inst_eq(catalogOldRecord, oldHash) &&
          file_state("C:\\RDC\\CLASS\\rdcuaud.FBC"),
          "version 4 upgrade backs up the previous catalog");
    CHECK(fn_copy_io(&c) && fn_read_io(&c) && fn_recover(&c, "recover") &&
          !intent[0] && !file_state("C:\\RDC\\CLASS\\rdcuaud.FBC") &&
          other_hash(catalog, c.CatalogHash) == 1 && inst_eq(c.CatalogHash, oldHash),
          "abandoned version 4 upgrade restores the previous catalog");
}

static void test_audio_shared_oem(void)
{
    FNCTX current;
    FX_FILE *inf;
    char oem[64], proof[sizeof(stageData[0])];

    reset(1);
    txFixture = 1;
    envNow.Arch = INST_ARCH_AMD64;
    stagedRow = INST_FN_AUDIO;
    memset(&current, 0, sizeof(current));
    current.Row = INST_FN_AUDIO;
    current.Mode = 'S';
    strcpy(current.Token, "00000001");
    strcpy(current.Hash, newHash);
    strcpy(current.CatalogHash, newHash);
    strcpy(current.Path, "C:\\RDC\\CLASS\\rdcuaud.inf");
    sprintf(retiringValue, "4 S 00000000 %s %s %s %s",
            newHash, oldHash, oldHash, current.Path);
    stageCount = 1;
    inStore = 2;
    strcpy(stageName[0], INST_AUDIO_INF);
    sprintf(stageData[0], "own %s oem1.inf", newHash);
    CHECK(fn_unstage_versions(INST_FN_AUDIO, &current) && inStore == 2,
          "an identical INF with a new catalog keeps the current OEM entry");

    stageCount = inStore = 0;
    strcpy(current.ImageHash, newHash);
    inf = fx_add(current.Path, current.Hash);
    inf->bytes = "new";
    inf->size = 3;
    fx_add("C:\\RDC\\CLASS\\rdcuaud.sys", current.ImageHash);
    fx_add("C:\\RDC\\CLASS\\rdcuaud.cat", current.CatalogHash);
    CHECK(fn_audio_refresh(&current, &current) && copies == 1 &&
          inStore == 2 && inst_starts(stageData[0], "own "),
          "refresh stages the verified installed set when the OEM entry vanished");

    memset(oem, '7', sizeof(oem));
    memcpy(oem, "oem", 3);
    strcpy(oem + sizeof(oem) - sizeof(".inf"), ".inf");
    sprintf(proof, "own %s %s", newHash, oem);
    stageReadback = proof;
    CHECK(fn_audio_refresh(&current, &current) && copies == 1 &&
          strcmp(stageData[0], proof) == 0,
          "refresh carries forward the longest accepted OEM name");
    stageReadback = NULL;
}

static void test_audio_migrate_stage(int move)
{
    const char *media = move ? "C:\\OLD\\CLASS\\rdcuaud.inf" :
                               "C:\\RDC\\CLASS\\rdcuaud.inf";
    FX_FILE *f;

    reset(1);
    txFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    pkgFam = INST_FAM_NT86;
    strcpy(root, "C:\\PKG");
    installDir = toolDir;
    installDirStatus = ERROR_SUCCESS;
    if (move) {
        strcpy(oldToolDir, "C:\\OLD");
    }
    sprintf(selection, "2 S 00000000 %s %s", newHash, media);
    stageCount = 1;
    inStore = 2;
    stagedRow = INST_FN_AUDIO;
    strcpy(stageName[0], INST_AUDIO_INF);
    sprintf(stageData[0], "own %s oem1.inf", newHash);
    f = fx_add("C:\\PKG\\USBDRV\\audio\\nt-x86\\rdcuaud.inf", newHash);
    f->bytes = "new";
    f->size = 3;
    fx_add("C:\\PKG\\USBDRV\\audio\\nt-x86\\rdcuaud.sys", oldHash);
    fx_add(media, newHash);
    CHECK(fn_read() && fnHad[INST_FN_AUDIO], "the earlier INF-only Audio selection is recognized");
    failSetupCopy = 1;
    cls_install();
    CHECK(selection[0] == '3' && retiringValue[0] == '2' && !intent[0] && inStore &&
          file_state("C:\\RDC\\CLASS\\rdcuaud.sys"),
          "failed source refresh keeps the committed pair and earlier staging for retry");
    CHECK(!move || (fn_audio_keeps(oldToolDir) && file_state(media)),
          "a failed source refresh keeps the earlier install folder and INF");
    failSetupCopy = 0;
    CHECK(fn_read() && !retiringValue[0] && !fnRecoveryBlocked[INST_FN_AUDIO] &&
          copies == 1 && fnHad[INST_FN_AUDIO],
          "recovery refreshes the old OEM entry from the committed local pair");
    CHECK(!move || (!fn_audio_keeps(oldToolDir) && !file_state(media)),
          "a move retires the earlier INF after the OEM source refresh");
}

static void test_audio_offer(void)
{
    static const char *const paths[] = {
        "C:\\PKG\\USBDRV\\audio\\98-me",
        "C:\\PKG\\USBDRV\\audio\\nt-x86",
        "C:\\PKG\\USBDRV\\audio\\nt-x64"
    };
    char *args[] = { "setup", "/allclass" };
    char *drv[] = { "setup", "/drv:rdcuaud" };
    char *cls[] = { "setup", "/class" };
    char path[INST_PATH_CHARS], err[160], line[160];
    int family, tier, selected, way;
    FX_FILE *inf;

    for (family = INST_FAM_9X; family <= INST_FAM_NT64; family++) {
        reset(family != INST_FAM_9X);
        txFixture = 1;   /* no recorded install directory */
        envNow.Major = family == INST_FAM_9X ? 4 : 5;
        envNow.Minor = family == INST_FAM_9X ? 10 : family == INST_FAM_NT86 ? 1 : 2;
        envNow.Arch = family == INST_FAM_NT64 ? INST_ARCH_AMD64 : INST_ARCH_X86;
        pkgFam = family;
        strcpy(root, "C:\\PKG");
        CHECK_EQ(inst_parse_args(2, args, &opts, err, sizeof(err)), 0,
                 "parse /allclass for Audio");
        CHECK(fn_read() && !fn_available(INST_FN_AUDIO) && !fnChoice.Tick[INST_FN_AUDIO],
              "/allclass excludes absent Audio");

        join(path, sizeof(path), paths[family], INST_AUDIO_INF);
        inf = fx_add(path, newHash);
        inf->bytes = "new";
        inf->size = 3;
        CHECK(fn_read() && !fn_available(INST_FN_AUDIO), "Audio requires its image");
        join(path, sizeof(path), paths[family], INST_AUDIO_SYS);
        fx_add(path, oldHash);
        if (family == INST_FAM_NT64) {
            CHECK(fn_read() && !fn_available(INST_FN_AUDIO),
                  "x64 Audio requires its catalog");
            join(path, sizeof(path), paths[family], INST_AUDIO_CAT);
            fx_add(path, oldHash);
        }
        CHECK(fn_read() && fn_available(INST_FN_AUDIO) && fnChoice.Tick[INST_FN_AUDIO],
              "/allclass selects the complete Audio offer");
        inst_eng_fn_all(0);
        CHECK(!fnChoice.Tick[INST_FN_AUDIO], "clearing Select all restores Audio");

        CHECK_EQ(inst_parse_args(1, args, &opts, err, sizeof(err)), 0,
                 "parse first install defaults for Audio");
        CHECK(fn_read() && inst_eng_fn_state(INST_FN_AUDIO, &tier, &selected, &way) &&
              tier == INST_TIER_CLASS && !selected && way == INST_CLS_OUT,
              "Audio is an unticked Class offer on a first install");
        CHECK(strcmp(inst_eng_fn_label(INST_FN_AUDIO), "USB Audio (rdcuaud)") == 0,
              "Audio has a plain Class label");
        inst_eng_fn_group(INST_TIER_CLASS, 1);
        CHECK(fnChoice.Tick[INST_FN_AUDIO], "wizard Class group selects Audio");
        inst_eng_fn_group(INST_TIER_CLASS, 0);
        CHECK(!fnChoice.Tick[INST_FN_AUDIO], "clearing the wizard Class group clears Audio");
        inst_eng_fn_all(1);
        CHECK(fnChoice.Tick[INST_FN_AUDIO], "wizard Select all selects eligible Audio");
        CHECK(inst_parse_args(2, drv, &opts, err, sizeof(err)) == 0 &&
              fn_read() && fnChoice.Tick[INST_FN_AUDIO],
              "/drv:rdcuaud selects the Audio row");
        CHECK(inst_parse_args(2, cls, &opts, err, sizeof(err)) == 0 &&
              fn_read() && fnChoice.Tick[INST_FN_AUDIO],
              "/class selects Audio with its Class group");
        if (family == INST_FAM_9X) {
            FX_FILE *journal;
            CHECK(offer_9x_selected(inst_pkg_rel(pkgFam, INST_AUDIO_INF)) &&
                  offer_9x_selected(inst_pkg_rel(pkgFam, INST_AUDIO_SYS)),
                  "9x publishes the selected Audio INF and image together");
            installDir = toolDir;
            installDirStatus = ERROR_SUCCESS;
            journal = fx_add("C:\\RDC\\RDCUINST.LST", oldHash);
            journal->bytes = "USBDRV\\audio\\98-me\\rdcuaud.inf\r\n";
            journal->size = (DWORD)strlen(journal->bytes);
            CHECK(inst_parse_args(1, args, &opts, err, sizeof(err)) == 0 &&
                  fn_read() && fnHad[INST_FN_AUDIO] && fnChoice.Tick[INST_FN_AUDIO],
                  "9x reselects Audio from its committed flat list");
            envNow.Minor = 0;
            CHECK(fn_read() && !fnHad[INST_FN_AUDIO] && !fnChoice.Tick[INST_FN_AUDIO],
                  "Windows 95 ignores the Audio flat list");
        } else {
            CHECK(inst_eng_fn_line(INST_FN_AUDIO, NULL, line, sizeof(line)) &&
                  strstr(line, "staged for Windows to bind"),
                  "NT plan describes normal Windows binding");
            stagedRow = INST_FN_AUDIO;
            inStore = 0;
            cls_install();
            CHECK(copies == 1 && selection[0] == (family == INST_FAM_NT64 ? '4' : '3') &&
                  inst_starts(stageData[0], "own ") && !intent[0],
                  "NT class install commits the staged Audio set");
            CHECK(fn_read() && fnHad[INST_FN_AUDIO], "the installed Audio set is readable");
            audioRetireReads = 0;
            cls_install();
            CHECK_EQ(copies, 1, "unchanged Audio reuses its durable staging");
            CHECK(audioRetireReads > 0, "Audio reuse revisits older OEM entries");
            join(path, sizeof(path), paths[family], INST_AUDIO_SYS);
            fx_delete(path);
            CHECK(fn_read() && !fn_planned(INST_FN_AUDIO) &&
                  inst_eng_fn_line(INST_FN_AUDIO, NULL, line, sizeof(line)) &&
                  inst_eq(line, "rdcuaud: kept"),
                  "NT update keeps staging when the new kit lacks Audio");
            fnChoice.Tick[INST_FN_AUDIO] = 0;
            cls_install();
            CHECK(selection[0] && inStore, "missing Audio does not withdraw the earlier set");
            fnHad[INST_FN_AUDIO] = 0;
            fnRecoveryBlocked[INST_FN_AUDIO] = 1;
            CHECK(inst_eng_fn_line(INST_FN_AUDIO, NULL, line, sizeof(line)) &&
                  strstr(line, "kept: recovery remains"),
                  "blocked Audio remains visible without a previous readable selection");
            fnRecoveryBlocked[INST_FN_AUDIO] = 0;
            fn_remove_plan();
            CHECK(strstr(output, "rdcuaud: would be removed."),
                  "uninstall plan includes Audio");
            set_store_device(1);
            CHECK(!fn_remove_all(0) && stageCount && selection[0],
                  "ordinary withdrawal retains an in-use Audio stage");
            opts.Uninstall = 1;
            CHECK(fn_remove_all(0) && !stageCount && inStore && !selection[0] &&
                  !file_state("C:\\RDC\\CLASS\\rdcuaud.sys") &&
                  !file_state("C:\\RDC\\CLASS\\rdcuaud.cat") &&
                  !file_state("C:\\RDC\\CLASS\\rdcuaud.inf"),
                  "final Class uninstall forgets an in-use OEM entry and removes private media");
        }
    }
}

static void test_select_all(void)
{
    static char mfrInf[] = "[Manufacturer]\nR=Models\n"
                           "[Models]\nDevice=Driver,USB\\VID_0BDA&PID_0158\n";
    static const char *const family[] = { "98-me", "nt-x86" };
    static const char *const floppy[] = { "rdcuflp9.inf", "rdcuflpn.inf" };
    static const char *const floppyRel[] = {
        "USBDRV\\floppy\\98-me\\rdcuflp9.inf",
        "rdcuflpn.inf"
    };
    char *args[] = { "setup", "/allclass" };
    char *bad[] = { "setup", "/allclass", "/uninstall" };
    char *boot[] = { "setup", "/convert", "/allclass" };
    char *choices[] = { "setup", NULL, "/allclass" };
    static char *const clears[] = { "/nodrv:rdcuflp9", "/noclass", "/nouas" };
    char path[INST_PATH_CHARS], err[160], list[512];
    int k;
    INST_FN_STATE all, before;
    FX_FILE *inf;
    int nt, i, row, carried, selected, copyCount;

    CHECK(inst_parse_args(3, bad, &opts, err, sizeof(err)) != 0,
          "/allclass is an install choice");
#ifndef RDCU_SCOPE_98UP
    CHECK(inst_parse_args(3, boot, &opts, err, sizeof(err)) != 0,
          "the boot route rejects ordinary install switches");
#else
    (void)boot;
#endif
    for (nt = 0; nt <= 1; nt++) {
        reset(nt);
        txFixture = 1;   /* no recorded install directory */
        envNow.Major = nt ? 5 : 4;
        envNow.Minor = nt ? 1 : 10;
        pkgFam = inst_family(nt, INST_ARCH_X86);
        strcpy(root, "C:\\PKG");
        join(pkgDir, sizeof(pkgDir), root, family[nt]);
        for (i = 0; i < INST_FN_COUNT; i++) {
            fnMissing[i] = 1;
        }
        inst_eng_fn_all(1);
        CHECK(!inst_eng_fn_can_all() && !inst_eng_fn_all_state(),
              "the engine leaves Select all clear without eligible offers");
        carriesUas = 1;
        pkg_path("rdcuxhci.sys", path, sizeof(path));
        fx_add(path, oldHash);
        for (i = 0; i < INST_CLS_COUNT; i++) {
            int missing = i == (nt ? 5 : 2);
            clsBase[i] = missing ? INST_CLS_NOPACK : INST_CLS_STAGE;
            if (!missing && inst_fn_for(i, &envNow)) {
                pkg_path(instCls[i].Inf, path, sizeof(path));
                fx_add(path, oldHash);
            }
        }
        for (i = INST_FN_MFR; i <= INST_FN_REALTEK; i++) {
            int m = fn_mfr_index(i);
            if (m >= 0 && inst_fn_for(i, &envNow)) {
                pkg_path(instMfr[m].Inf, path, sizeof(path));
                inf = fx_add(path, oldHash);
                inf->bytes = mfrInf;
                inf->size = (DWORD)strlen(mfrInf);
            }
        }
        if (!nt) {
            fx_add("C:\\PKG\\USBDRV\\storage\\98-me\\rdcumsc.sys", oldHash);
        }
        row = nt ? INST_FN_FLOPPY_NT : 0;
        CHECK(fn_read() && inst_eng_fn_can_all() &&
              !inst_eng_fn_all_state() && inst_eng_uas_state(),
              "fresh wizard starts with Select all clear and the UAS default");
        for (i = 0; i < INST_FN_COUNT; i++) {
            if (inst_fn_offer(i)) {
                CHECK_EQ(fnChoice.Tick[i], i == INST_FN_UAS,
                         "fresh wizard stages only its default UAS offer");
            }
        }
        inst_fn_tick(&fnChoice, &envNow, row, 1);
        inst_fn_tick(&fnChoice, &envNow, INST_FN_UAS, 0);
        before = fnChoice;
        inst_eng_fn_all(1);
        CHECK(inst_eng_fn_all_state(), "wizard checks Select all");
        all = fnChoice;
        for (i = 0; i < INST_FN_COUNT; i++) {
            carried = fn_available(i);
            selected = inst_fn_offer(i) && carried;
            CHECK_EQ(fnChoice.Tick[i], selected || before.Tick[i],
                     "bulk choice marks applicable offers and skips unavailable rows");
            CHECK_EQ(fnChoice.BeforeAll[i] != 0, selected,
                     "bulk choice covers only selected offers");
        }
        CHECK_EQ(all.Tick[INST_FN_REALTEK], !nt,
                 "the eligible 98 SE manufacturer offer is selected");
        CHECK(!all.Tick[INST_FN_MFR],
              "the Windows 2000-only manufacturer is skipped on both targets");
        CHECK_EQ(inst_eng_fn_can_choose(row), nt, "bulk choice leaves Basic editable");
        inst_eng_fn_all(1);
        inst_eng_fn_all(0);
        CHECK(memcmp(&before, &fnChoice, sizeof(before)) == 0,
              "clearing Select all restores the exact per-driver choices");

        CHECK_EQ(inst_parse_args(1, args, &opts, err, sizeof(err)), 0,
                 "parse unattended defaults");
        inst_una_opts(&opts);
        CHECK(fn_read() && !inst_eng_fn_all_state(),
              "unattended and script default leaves Select all off");
        for (i = 0; i < INST_FN_COUNT; i++) {
            if (inst_fn_offer(i)) {
                CHECK_EQ(fnChoice.Tick[i], i == INST_FN_UAS,
                         "unattended and script use the same UAS default");
            }
        }
        copyCount = 0;
        offerCopy = NULL;
        offerJournal[0] = '\0';
        if (!nt) {
            pkg_path("rdcuas.sys", path, sizeof(path));
            fx_add(path, oldHash);
            CHECK(package_files(capture_offer, &copyCount) && copyCount == 1 &&
                  inst_eq(offerCopy, "USBDRV\\uas\\98-me\\rdcuas.sys"),
                  "unattended 98 SE default copies the UAS offer");
        } else {
            CHECK(fnChoice.Tick[row] && !fnChoice.BeforeAll[row],
                  "unattended defaults keep the eligible Basic NT floppy selected");
        }
        CHECK_EQ(inst_parse_args(2, args, &opts, err, sizeof(err)), 0,
                 "parse /allclass");
        inst_una_opts(&opts);
        CHECK(fn_read() && inst_eng_fn_all_state() &&
              memcmp(all.Tick, fnChoice.Tick, sizeof(all.Tick)) == 0,
              "the unattended and script switch selects the same rows");
        CHECK(inst_eq(inst_pkg_rel(pkgFam, floppy[nt]), floppyRel[nt]) &&
              clsWay[row] == INST_CLS_STAGE, "the staged floppy comes from its family or offer folder");
        if (!nt) {
            pkg_path("rdcuas.inf", path, sizeof(path));
            fx_add(path, oldHash);
            offerJournal[0] = '\0';
            copyCount = 0;
            CHECK(package_files(capture_offer, &copyCount) &&
                  offer_9x_selected(floppyRel[nt]) && copyCount > 1,
                  "the 98 SE copy walk includes the selected USBDRV offers");
            inf = fx_add("C:\\RDC\\RDCUINST.LST", oldHash);
            inf->bytes = offerJournal;
            inf->size = (DWORD)strlen(offerJournal);
            CHECK(devicepath_compose("C:\\INF", "C:\\LEGACY", toolDir, list, sizeof(list), 1) &&
                  strstr(list, "C:\\RDC\\USBDRV\\uas\\98-me") != NULL,
                  "compose DevicePath from the selected 98 SE offers, including UAS");
            for (i = 0; i < INST_FN_COUNT; i++) {
                const char *rel = fn_9x_offer(i);
                char folder[INST_PATH_CHARS];
                char unused[512];
                if (rel != NULL && fnChoice.Tick[i]) {
                    CHECK(inst_pkg_offer_devicepath("", toolDir, rel, 1, folder, sizeof(folder)) &&
                          inst_path_remove(list, folder, unused, sizeof(unused)) > 0,
                          "DevicePath contains each selected flat-copy offer folder");
                }
            }
            for (k = 0; k < (int)(sizeof(clears) / sizeof(clears[0])); k++) {
                choices[1] = clears[k];
                CHECK(inst_parse_args(3, choices, &opts, err, sizeof(err)) == 0 &&
                      fn_read() && inst_eng_fn_all_state() &&
                      fnChoice.Tick[k == 0 ? row : INST_FN_UAS],
                      "/allclass wins over an earlier individual or group clear");
                inst_eng_fn_all(0);
                CHECK(!fnChoice.Tick[k == 0 ? row : INST_FN_UAS],
                      "clearing Select all restores the earlier switch");
            }
            fnHad[INST_FN_REALTEK] = fnChoice.Tick[INST_FN_REALTEK] = 1;
            fnMissing[INST_FN_REALTEK] = 1;
            CHECK(inst_eng_fn_line(INST_FN_REALTEK, toolDir, list, sizeof(list)) &&
                  inst_eq(list, "rdcurtsm: left out: not carried in this package"),
                  "a ticked Realtek row missing from the package does not claim removal");
            CHECK(inst_parse_args(2, args, &opts, err, sizeof(err)) == 0,
                  "parse the USB-off refusal fixture");
            usbInclude = 0;
            CHECK(!fn_read() && strstr(output, "requires the USB drivers"),
                  "/allclass without USB drivers is refused");
            usbInclude = 1;
        } else {
            txFixture = 0;
            fn_install_row(row);
            join(path, sizeof(path), pkgDir, floppyRel[nt]);
            CHECK(fnBegan && inst_eq(startedSource, path) && file_state(path) == 1,
                  "NT staging starts with the selected flat Basic INF");
        }
        offerCopy = NULL;
        offerJournal[0] = '\0';
    }
}

static void test_uas_package_and_choice(void)
{
    static const unsigned long windows[][3] = {
        { 6, 2, 9200 }, { 6, 3, 9600 }, { 10, 0, 19045 }
    };
    char *args[] = { "setup", "/nouas" };
    char line[160];
    int present;
    int i;

    reset(0);
    CHECK(uas_package(&present) && !present, "a build without UAS accepts its empty set");
    carriesUas = 1;
    CHECK(!uas_package(&present) && strstr(output, "UAS disk driver is incomplete"),
          "a carried UAS pair cannot be absent");
    fx_add("C:\\PKG\\rdcuas.inf", oldHash);
    CHECK(!uas_package(&present), "the INF alone is incomplete");
    fx_add("C:\\PKG\\rdcuas.sys", oldHash);
    CHECK(!uas_package(&present) && strstr(output, "rdcuasio.inf"),
          "the 9x package requires the UAS bridge INF");
    fx_add("C:\\PKG\\rdcuasio.inf", oldHash);
    CHECK(!uas_package(&present) && strstr(output, "rdcuasio.pdr"),
          "the 9x package requires the UAS port driver");
    fx_add("C:\\PKG\\rdcuasio.pdr", oldHash);
    CHECK(uas_package(&present) && present, "the complete 9x UAS set is accepted");
    carriesUas = 0;
    CHECK(!uas_package(&present) && strstr(output, "This release has no UAS disk driver"),
          "the omitted build rejects an unexpected pair");

    for (i = 0; i < 2; i++) {
        reset(1);
        envNow.Major = 5;
        envNow.Minor = 1;
        carriesUas = 1;
        usbInclude = i;
        fx_add("C:\\PKG\\rdcuas.inf", oldHash);
        fx_add("C:\\PKG\\rdcuas.sys", oldHash);
        CHECK(uas_package(&present) && present, "an NT package needs no IOS bridge");
        CHECK(fn_read() && inst_eng_uas_offered() && inst_eng_uas_state() == i,
              "the offered UAS default follows the initial xHCI choice");
    }
    CHECK(inst_parse_args(2, args, &opts, line, sizeof(line)) == 0 &&
          fn_read() && !inst_eng_uas_state(), "/nouas clears the xHCI default");
    for (i = 0; i < (int)(sizeof(windows) / sizeof(windows[0])); i++) {
        envNow.Major = windows[i][0];
        envNow.Minor = windows[i][1];
        osKind = inst_os_kind(1, envNow.Major, envNow.Minor, windows[i][2]);
        fnChoice.Tick[INST_FN_UAS] = 1;
        CHECK(!inst_eng_uas_offered() && !inst_eng_uas_state(),
              "Windows 8, 8.1 and 10 exclude UAS even with a carried pair");
    }
}


#if HAVE_PINNED_UAS
static void package_fixture(const char *family, int nt, int arch)
{
    static char ordinaryX86[] = "[Version]\r\nDriverVer=01/01/2000," XHCIINST_VERSION
                                "\r\n[Manufacturer]\r\nM=Models\r\n[Models]\r\n";
    static char ordinaryAmd64[] = "[Version]\r\nDriverVer=01/01/2000," XHCIINST_VERSION
                                  "\r\n[Manufacturer]\r\nM=Models,NTamd64\r\n[Models.NTamd64]\r\n";
    static char image[0x47];
    char dir[INST_PATH_CHARS], path[INST_PATH_CHARS], subdir[INST_PATH_CHARS];
    FX_FILE *f;
    int i, j, fam;

    reset(nt);
    envNow.Arch = arch;
    envNow.Major = nt ? 5 : 4;
    envNow.Minor = nt ? 2 : 10;
    carriesUas = 1;
    fam = inst_family(nt, arch);
    join(dir, sizeof(dir), pkgDir, family);
    for (i = 0; i < INST_INF_COUNT; i++) {
        const char *rel;
        if (i == INST_INF_CM || i == INST_INF_CMF ||
            i == INST_INF_NET || i == INST_INF_S98) {
            continue;
        }
        rel = inst_pkg_rel(fam, instInfFile[i]);
        if (rel == NULL) {
            continue;
        }
        join(path, sizeof(path), inst_starts(rel, "USBDRV\\") ? pkgDir : dir, rel);
        f = fx_add(path, oldHash);
        f->bytes = i == INST_INF_UAS ? pinnedUas :
                   arch == INST_ARCH_AMD64 ? ordinaryAmd64 : ordinaryX86;
        f->size = (DWORD)strlen(f->bytes);
    }
    image[0] = 'M';
    image[1] = 'Z';
    image[0x3c] = 0x40;
    image[0x40] = 'P';
    image[0x41] = 'E';
    image[0x44] = (char)(INST_PE_MINE & 0xff);
    image[0x45] = (char)(INST_PE_MINE >> 8);
    join(path, sizeof(path), pkgDir, inst_pkg_rel(fam, "rdcuas.sys"));
    f = fx_add(path, oldHash);
    f->bytes = image;
    f->size = sizeof(image) - 1;
    if (!nt) {
        join(path, sizeof(path), pkgDir, inst_pkg_rel(fam, "rdcuasio.inf"));
        fx_add(path, oldHash);
        join(path, sizeof(path), pkgDir, inst_pkg_rel(fam, "rdcuasio.pdr"));
        fx_add(path, oldHash);
    }
    for (i = 0; i < INST_CLS_COUNT; i++) {
        if (inst_cls_carried(&instCls[i], nt)) {
            const char *rel = inst_pkg_rel(fam, instCls[i].Inf);
            join(path, sizeof(path), inst_starts(rel, "USBDRV\\") ? pkgDir : dir, rel);
            fx_add(path, oldHash);
        }
    }
    for (i = 0; i < INST_TST_COUNT; i++) {
        if (!inst_tst_carried(&instTst[i], nt)) {
            continue;
        }
        join(subdir, sizeof(subdir), pkgDir, instTst[i].Pkg);
        for (j = 0; j < INST_TST_FILES; j++) {
            join(path, sizeof(path), subdir, instTst[i].File[j]);
            fx_add(path, oldHash);
        }
    }
}
#endif

static void test_pinned_uas_package(void)
{
#if HAVE_PINNED_UAS
    static const char *const families[] = { "98-me", "nt-x86", "nt-x64" };
    static const char catPath[] = "C:\\PKG\\USBDRV\\uas\\nt-x64\\rdcuas.cat";
    static const char infPath[] = "C:\\PKG\\USBDRV\\uas\\nt-x64\\rdcuas.inf";
    char edited[sizeof(pinnedUas)];
    int i;
    for (i = 0; i < 3; i++) {
        package_fixture(families[i], i != 0, i == 2 ? INST_ARCH_AMD64 : INST_ARCH_X86);
        if (i == 2) {
            CHECK(!check_package() && strstr(output, "rdcuas.cat"),
                  "check_package refuses the pinned amd64 INF without its catalog");
            package_fixture(families[i], 1, INST_ARCH_AMD64);
            fx_add(catPath, oldHash)->size = 0;
            CHECK(!check_package() && strstr(output, "rdcuas.cat"),
                  "check_package refuses an empty UAS catalog");
            package_fixture(families[i], 1, INST_ARCH_AMD64);
            fx_add(catPath, oldHash);
        }
        CHECK(check_package() && (i != 2 || catalogMarked),
              "check_package accepts the pinned UAS INF in its real family");
    }
    for (i = 0; i < 2; i++) {
        char *key, *end;
        FX_FILE *inf;
        package_fixture("nt-x64", 1, INST_ARCH_AMD64);
        strcpy(edited, pinnedUas);
        key = strstr(edited, "\nCatalogFile.NTamd64=");
        CHECK(key != NULL, "the pinned INF has the decorated catalog key");
        if (key == NULL) {
            break;
        }
        key++;
        end = i == 0 ? strchr(key, '\n') + 1 : key + strlen("CatalogFile.NTamd64");
        if (i != 0) {
            key += strlen("CatalogFile");
        }
        memmove(key, end, strlen(end) + 1);
        inf = fx_file(infPath);
        inf->bytes = edited;
        inf->size = (DWORD)strlen(edited);
        CHECK(!check_package() && strstr(output, "rdcuas.cat"),
              "without a decorated catalog key, amd64 UAS still needs a catalog");
    }
    {
        char *value;
        FX_FILE *inf;
        package_fixture("nt-x64", 1, INST_ARCH_AMD64);
        strcpy(edited, pinnedUas);
        value = strstr(edited, "\nCatalogFile.NTamd64=rdcuas.cat");
        if (value != NULL) {
            value += strlen("\nCatalogFile.NTamd64=");
        }
        CHECK(value != NULL, "the pinned INF names rdcuas.cat");
        if (value != NULL) {
            memcpy(value, "rdczzz.cat", strlen("rdcuas.cat"));
            inf = fx_file(infPath);
            inf->bytes = edited;
            inf->size = (DWORD)strlen(edited);
            fx_add(catPath, oldHash);
            CHECK(!check_package() && strstr(output, "rdcuas.cat"),
                  "check_package calls the UAS declaration check even with a catalog present");
        }
    }
    puts("Pinned UAS INF: exercised check_package for 98-me, nt-x86 and nt-x64.");
#else
    puts(PINNED_UAS_SKIP);
#endif
}

static void test_uas_group_verdict(void)
{
    static const char binary[] = "C:\\WIN\\System32\\Drivers\\rdcuas.sys";
    int force;

    for (force = 0; force <= 1; force++) {
        reset(1);
        opts.Force = force;
        uasInclude = 1;
        devCount = 1;
        memset(devs, 0, sizeof(devs));
        devs[0].Inf = INST_INF_UAS;
        devs[0].Present = 1;
        devs[0].Action = INST_ACT_CURRENT;
        fx_add(binary, oldHash);
        fx_add("C:\\PKG\\rdcuas.sys", oldHash);
        group_verdicts();
        CHECK(groupVerdict[1] == INST_GROUP_OK && !groupStale[1] &&
              !devs[0].Refused && !devs[0].Runs,
              "the real UAS verdict keeps the current unversioned image");

        fx_add("C:\\PKG\\rdcuas.sys", newHash);
        group_verdicts();
        CHECK(groupVerdict[1] == INST_GROUP_REFUSED_UNKNOWN && !groupStale[1] &&
              devs[0].Refused && strstr(output, "even with /force"),
              "an unowned unversioned image is refused even with force");

        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
        strcpy(selectedImageHash, oldHash);
        group_verdicts();
        CHECK(groupVerdict[1] == INST_GROUP_OK && groupStale[1] && staleOwed[1] &&
              devs[0].Runs && !devs[0].Refused,
              "the real UAS verdict makes different owned bytes replaceable");

        selectedPath[0] = '\0';
        versionedUas = 1;
        group_verdicts();
        CHECK(groupVerdict[1] == INST_GROUP_OK && groupStale[1],
              "an older versioned UAS image is scheduled for replacement");
    }
}

static void test_uas_install_row(void)
{
    static const char binary[] = "C:\\WIN\\System32\\Drivers\\rdcuas.sys";
    static const char classInf[] = "C:\\RDC\\CLASS\\rdcuas.inf";
    static const char classSys[] = "C:\\RDC\\CLASS\\rdcuas.sys";
    TEXTBUF summary;
    enum { UNQUEUED, VISTA_UNQUEUED, VISTA_QUEUED, NO_INF, NO_SYS, QUEUED,
           STORE, STORE_FAILED, STORE_HELD };
    int scenario;

    for (scenario = UNQUEUED; scenario <= STORE_HELD; scenario++) {
        reset(1);
        envNow.Major = scenario >= STORE || scenario == VISTA_UNQUEUED ||
                       scenario == VISTA_QUEUED ? 6 : 5;
        envNow.Minor = 1;
        carriesUas = uasInclude = 1;
        fnChoice.Tick[INST_FN_UAS] = 1;
        strcpy(uasStagedInf, "oem1.inf");
        if (envNow.Nt) {
            stagedRow = INST_FN_UAS;
            strcpy(stageName[0], "rdcuas.inf");
            sprintf(stageData[0], "own %s oem1.inf", oldHash);
            stageCount = inStore = 1;
        }
        strcpy(selectedPath, classInf);
        strcpy(selectedImageHash, scenario == VISTA_UNQUEUED ? oldHash : newHash);
        fx_add("C:\\PKG\\rdcuas.inf", oldHash);
        fx_add("C:\\PKG\\rdcuas.sys", newHash);
        fx_add(binary, oldHash);
        if (scenario != NO_INF && scenario < STORE) {
            fx_add(classInf, oldHash);
        }
        if (scenario != NO_SYS) {
            fx_add(classSys, newHash);
        }
        groupStale[1] = 1;
        if (scenario >= STORE) {
            opts.Restage = restagePending[INST_INF_UAS] = 1;
            devCount = devs[0].Present = devs[0].InfPathState = devs[0].Runs = 1;
            devs[0].Inf = INST_INF_UAS;
            strcpy(devs[0].Service, "rdcuas");
            strcpy(devs[0].InfPath, "oem1.inf");
            release_text("C:\\WIN\\INF\\oem1.inf",
                         "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                         "[Install.Services]\r\nAddService=rdcuas,2,Service\r\n",
                         oldHash);
            infFailedRun[INST_INF_UAS] = scenario == STORE_FAILED;
            infTrap[INST_INF_UAS] = scenario == STORE_HELD;
            CHECK(auto_restage_group_covered(1) == (scenario == STORE) && !uasQueued,
                  "only a usable UAS store route covers the image");
        } else if (scenario != UNQUEUED && scenario != VISTA_UNQUEUED) {
            uasQueued = 1;
        } else {
            summary.text[0] = '\0';
            summary_fn_choices(&summary);
            CHECK(strstr(summary.text, scenario == VISTA_UNQUEUED ?
                         "otherwise run INSTALL.BAT /restage" :
                         "rdcuas: copy, stage and bind if its image") &&
                  !strstr(summary.text, "rdcuas: copied, staged and bound"),
                  "the pre-install Summary makes a stale UAS update conditional");
        }
        fn_install_row(INST_FN_UAS);
        if (scenario == UNQUEUED || scenario == VISTA_UNQUEUED) {
            summary.text[0] = '\0';
            summary_fn_choices(&summary);
            CHECK(!fnBegan && !uasParentReady && flagSteps &&
                  strstr(output, "rdcuas: kept: its image could not be replaced") &&
                  strstr(summary.text, "rdcuas: kept: its image could not be replaced") &&
                  !strstr(summary.text, "rdcuas: copied, staged and bound"),
                  "the stale guard reports the skipped UAS transaction in the log and Summary");
            if (scenario == VISTA_UNQUEUED) {
                FNCTX previous;

                CHECK(!fn_uas_current(classInf, oldHash, &previous) &&
                      strstr(output, "rdcuas: run INSTALL.BAT /restage"),
                      "normal Vista Setup keeps the prior UAS selection and advises restage");
                fn_install_row(INST_FN_UAS);
                CHECK(!fnBegan && !uasParentReady,
                      "a repeated Vista run still declines the stale UAS selection");
            }
        } else if (scenario >= STORE_FAILED) {
            CHECK(!fnBegan && !uasImageKept,
                  "failed store staging still blocks the UAS row before its transaction");
        } else if (scenario == STORE) {
            CHECK(fnBegan == 1 && !uasImageKept &&
                  !strstr(output, "rdcuas: kept: its image could not be replaced"),
                  "the covered UAS row runs with different live bytes and no raw queue");
        } else if (scenario == QUEUED || scenario == VISTA_QUEUED) {
            CHECK(!fnBegan && uasParentReady,
                  "the UAS row reuses an intact CLASS pair after queuing the image");
        } else {
            CHECK(fnBegan == 1 && !uasParentReady,
                  "a missing CLASS INF or image sends UAS through the copy transaction");
        }
    }
}

static void test_uas_repeat_preview(void)
{
    TEXTBUF summary;

    int nt;

    for (nt = 0; nt <= 1; nt++) {
        reset(nt);
        envNow.Major = nt ? 5 : 4;
        envNow.Minor = nt ? 0 : 10;
        carriesUas = uasInclude = fnHad[INST_FN_UAS] = fnChoice.Tick[INST_FN_UAS] = 1;
        strcpy(uasStagedInf, "oem1.inf");
        if (envNow.Nt) {
            stagedRow = INST_FN_UAS;
            strcpy(stageName[0], "rdcuas.inf");
            sprintf(stageData[0], "own %s oem1.inf", oldHash);
            stageCount = inStore = 1;
        }
        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
        strcpy(selectedImageHash, oldHash);
        fx_add(selectedPath, oldHash);
        fx_add("C:\\RDC\\CLASS\\rdcuas.sys", oldHash);
        fx_add("C:\\PKG\\rdcuas.inf", oldHash);
        fx_add("C:\\PKG\\rdcuas.sys", oldHash);
        strcpy(dirChoice, "C:\\MOVE");
        summary.text[0] = '\0';
        summary_fn_choices(&summary);
        CHECK(!strstr(summary.text, "rdcuas: reuse current selection"),
              "/to a different CLASS destination cannot reuse the selection");
        strcpy(dirChoice, "C:\\RDC");
        output[0] = '\0';
        cls_print_plan();
        CHECK(strstr(output, "rdcuas: reuse current selection"),
              "the log uses reuse wording on 2000 and 98 SE");
        summary.text[0] = '\0';
        summary_fn_choices(&summary);
        CHECK(strstr(summary.text, "rdcuas: reuse current selection") &&
              !strstr(summary.text, "rdcuas: copied, staged and bound") && !flagChanged,
              "the Summary reports reuse at the chosen CLASS destination");
        fn_install_row(INST_FN_UAS);
        CHECK(!fnBegan && uasParentReady && !flagChanged,
              "the repeat takes the same reuse path as the preview");

        fx_add("C:\\PKG\\rdcuas.sys", newHash);
        summary.text[0] = '\0';
        summary_fn_choices(&summary);
        CHECK(!strstr(summary.text, "rdcuas: reuse current selection"),
              "a different package image cannot take the UAS reuse preview");
        fnChoice.Tick[INST_FN_UAS] = 0;
        summary.text[0] = '\0';
        summary_fn_choices(&summary);
        CHECK(strstr(summary.text, "rdcuas: remove if no device still needs it") &&
              !strstr(summary.text, "rdcuas: removed") && selectedPath[0] && !flagChanged,
              "the untick preview makes withdrawal conditional before consent");
    }
}

static void test_kept_storage_recovery(void)
{
    int mode, tier, tick, way;
    char line[400];
    TEXTBUF summary;

    for (mode = 0; mode < 4; mode++) {
        reset(0);
        storHere = nusbHaveDriver = 1;
        nusbRes.Outcome = NUSB_COHERENT;
        nusbRes.Part[NUSB_PART_STOR] = NUSB_PS_WHOLE;
        fnServed[INST_FN_STORAGE] = 1;
        journalOpen = ERROR_SUCCESS;
        journalValues = 1;
        opts.List = mode == 3;
        pendingRow = mode ? INST_FN_STORAGE + 1 : 0;
        pendingFails = mode == 2;
        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcumsc.inf");
        strcpy(selectedImageHash, oldHash);
        fx_add(selectedPath, oldHash);
        fx_add("C:\\RDC\\CLASS\\rdcumsc.sys", oldHash);

        CHECK(fn_read(), "kept NUSB can be planned with an earlier RDC journal");
        CHECK(!inst_eng_fn_state(INST_FN_STORAGE, &tier, &tick, &way),
              "earlier ownership never offers a storage choice");
        if (mode == 3) {
            CHECK(!holdCount && pendingRow && !fnHad[INST_FN_STORAGE],
                  "list does not recover an interrupted storage update");
        } else {
            const char *status = mode == 2 ? "rdcumsc: kept: recovery remains" :
                                            "rdcumsc: kept";
            CHECK(pendingRow == (mode == 2 ? INST_FN_STORAGE + 1 : 0) &&
                  holdCount == (mode != 0) && releaseCount == holdCount,
                  "storage recovery uses the hold and clears only a recovered intent");
            CHECK(fnHad[INST_FN_STORAGE] == (mode != 2) &&
                  fnRecoveryBlocked[INST_FN_STORAGE] == (mode == 2),
                  "the selection snapshot follows storage recovery");
            CHECK(mode != 2 || (flagSteps && strstr(output,
                  "rdcumsc: an interrupted update could not be recovered.")),
                  "failed storage recovery is reported before the plan");
            cls_print_plan();
            summary.text[0] = '\0';
            storShown = INST_STOR_INFO;
            summary_fn_choices(&summary);
            CHECK(inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)) &&
                  inst_eq(line, status) && strstr(output, status) &&
                  strstr(summary.text, status),
                  "the console plan and Summary report earlier RDC storage");
            usbInclude = 0;
            CHECK(inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)) ==
                  (mode == 2) && inst_eq(line, mode == 2 ? status : ""),
                  "with USB drivers out of the run, report only blocked storage recovery");
            usbInclude = 1;
        }
        if (!opts.List) {
            pdr_install();
            stor_front_install();
            CHECK(!fnBegan && !fnRemoved && !frontPuts && !storBridgeOk,
                  "kept NUSB never starts a new storage transaction");
        }
    }
}

static void test_unchanged_storage(void)
{
    reset(0);
    nusbHaveDriver = storChosen = storHere = 1;
    nusbRes.Outcome = NUSB_CLEAN;
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    fnChoice.Tick[INST_FN_STORAGE] = 1;
    strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcumsc.inf");
    strcpy(selectedImageHash, oldHash);
    fx_add(selectedPath, oldHash);
    fx_add("C:\\RDC\\CLASS\\rdcumsc.sys", oldHash);
    fx_add("C:\\PKG\\rdcumsc.inf", oldHash);
    fx_add("C:\\PKG\\rdcumsc.sys", oldHash);
    fx_add("C:\\PKG\\rdcumsio.inf", oldHash);
    fx_add("C:\\PKG\\rdcumsio.pdr", oldHash);
    fx_add("C:\\WIN\\INF\\rdcumsc.inf", oldHash);
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys", oldHash);
    fx_add("C:\\WIN\\INF\\rdcumsio.inf", oldHash);
    fx_add("C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcumsio.pdr", oldHash);
    fn_install_row(INST_FN_STORAGE);
    CHECK(!fnBegan && !flagChanged && !flagRestart && !flagFailed &&
          storBridgeOk && storFrontDone && !strstr(output, "rdcumsc: completed"),
          "matching selected storage pair and bridge need no new transaction");
    journalSubkeys = 1;
    fn_install_row(INST_FN_STORAGE);
    CHECK_EQ(fnBegan, 1, "storage with a stale transaction cannot take the reuse path");
    journalSubkeys = 0;
    journalValues = 2;
    fn_install_row(INST_FN_STORAGE);
    CHECK_EQ(fnBegan, 2, "storage with another journal value cannot take the reuse path");
    journalValues = 1;
    journalInfo = ERROR_ACCESS_DENIED;
    fn_install_row(INST_FN_STORAGE);
    CHECK_EQ(fnBegan, 3, "storage with unread journal metadata cannot take the reuse path");
    journalInfo = ERROR_SUCCESS;
    pendingRow = INST_FN_STORAGE + 1;
    fn_install_row(INST_FN_STORAGE);
    CHECK_EQ(fnBegan, 4, "pending storage row still takes the transaction path");
    fx_add("C:\\PKG\\rdcumsc.sys", newHash);
    fn_install_row(INST_FN_STORAGE);
    CHECK_EQ(fnBegan, 5, "changed storage payload still takes the transaction path");
    flagChanged = 0;
    stor_front_install();
    CHECK(storFrontDone && frontPuts == 1 && flagChanged &&
          !strstr(output, "Copied rdcumsc.inf"),
          "repair copies only the changed published image");
    flagChanged = 0;
    stor_front_install();
    CHECK(storFrontDone && frontPuts == 1 && !flagChanged,
          "matching published files do not count as changes");
}

static void test_resident_preview(void)
{
    static const char installed[] = "C:\\WIN\\System32\\Drivers\\rdcuas.sys";
    static const char local[] = "C:\\LOCAL\\USBDRV\\uas\\98-me\\rdcuas.sys";
    static const char pending[] = "C:\\WIN\\System32\\Drivers\\rdcuas.IN$";

    reset(0);
    residentFixture = uasInclude = 1;
    groupVerdict[1] = INST_GROUP_OK;
    fx_add(local, newHash);
    fx_add("C:\\LOCAL\\rdcuas.sys", oldHash);
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) &&
          !flagFailed && file_state(installed) == 1 &&
          inst_eq(fx_file(installed)->sha, newHash),
          "fresh 9x placement reads the USBDRV copy even if flat bytes exist");

    reset(0);
    residentFixture = uasInclude = 1;
    groupVerdict[1] = INST_GROUP_OK;
    fx_add("C:\\PKG\\rdcuas.sys", newHash);
    fx_add(installed, oldHash);
    CHECK(inst_eng_resident_plan(0), "genuine UAS replacement is previewed before staging");
    fx_add(local, newHash);
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) && queue9x == 1 &&
          flagRestart && inst_eq(fx_file(pending)->sha, newHash),
          "genuine UAS update queues the payload and requires restart");

    reset(0);
    residentFixture = uasInclude = 1;
    groupVerdict[1] = INST_GROUP_OK;
    fx_add("C:\\PKG\\rdcuas.sys", newHash);
    fx_add(installed, newHash);
    CHECK(!inst_eng_resident_plan(0), "matching installed UAS is previewed without staging");
    fx_add(local, newHash);
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) && !queue9x &&
          !flagChanged && !flagRestart, "matching UAS does not queue another replacement");
    fx_add(installed, oldHash)->state = -1;
    CHECK(!inst_eng_resident_plan(0), "unread resident image is not a known difference");
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) && flagFailed &&
          !queue9x && file_state(installed) == -1,
          "execution refuses an unread destination without queuing a file");
    fx_add(installed, newHash);
    fx_add(local, newHash)->state = -1;
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) && !queue9x &&
          strstr(output, "package copy") && file_state(installed) == 1,
          "execution identifies that the package copy can be unreadable");
    fx_add(local, newHash);
    fx_add(pending, newHash);
    CHECK(!inst_eng_resident_plan(0), "an orphan matching side file is not a pending rename");
    renameEntry = INST_VE_EXACT;
    CHECK(inst_eng_resident_plan(0), "an exact matching rename is pending");
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) && flagRestart &&
          !queue9x && !flagChanged, "execution keeps an exact rename and asks for restart");
    renameEntry = INST_VE_CONFLICT;
    fx_add(installed, oldHash);
    flagRestart = 0;
    CHECK(!inst_eng_resident_plan(0), "a conflicting rename blocks the replacement preview");
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) && !queue9x &&
          !flagRestart && !flagChanged && inst_eq(fx_file(installed)->sha, oldHash),
          "execution leaves a conflicting rename and its destination alone");
    usbInclude = 1;
    renameEntry = INST_VE_ABSENT;
    flagFailed = flagRestart = 0;
    output[0] = '\0';
    CHECK(sys_9x_uas_preflight(), "UAS preflight passes before a foreign deletion");
    renameEntry = INST_VE_UAS_OTHER_DELETE;
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) &&
          inst_exit_code(0, flagFailed, flagRestart, flagSteps) == INST_EXIT_FAILED &&
          !flagRestart && !flagChanged && !queue9x &&
          renameEntry == INST_VE_UAS_OTHER_DELETE &&
          inst_eq(fx_file(installed)->sha, oldHash) &&
          strstr(output, "A WININIT.INI deletion is already queued for") &&
          strstr(output, "Restart Windows first."),
          "placement refuses a late unmarked deletion and tells the user to restart");

    renameEntry = INST_VE_EXACT;
    fx_add(installed, newHash);
    fx_add(pending, oldHash);
    CHECK(!inst_eng_resident_plan(0), "an exact rename for other bytes does not qualify");
}

static void test_uas_install_after_deferred_withdrawal(void)
{
    static const char installed[] = "C:\\WIN\\System32\\drivers\\rdcuas.sys";
    FNCTX committed;
    int handled;

    reset(1);
    uasRestageFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    carriesUas = uasInclude = fnHad[INST_FN_UAS] = fnChoice.Tick[INST_FN_UAS] = 1;
    strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
    strcpy(selectedImageHash, oldHash);
    fx_add(selectedPath, oldHash);
    fx_add("C:\\RDC\\CLASS\\rdcuas.sys", oldHash);
    release_text("C:\\PKG\\rdcuas.inf", "old", oldHash);
    fx_add("C:\\PKG\\rdcuas.sys", oldHash);
    fx_add(installed, oldHash);
    uasService = serviceRunning = 1;
    stagedRow = INST_FN_UAS;
    strcpy(stageName[0], "rdcuas.inf");
    sprintf(stageData[0], "own %s oem1.inf", oldHash);
    stageCount = inStore = 1;
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    opts.Uninstall = 1;
    CHECK(fn_remove_owned_uas(&handled) == 2 && handled && serviceMarked &&
          pendingDelete[0] && !stageCount && !inStore && selectedPath[0],
          "deferred withdrawal unstages UAS and keeps the Selection");

    opts.Uninstall = 0;
    CHECK(!fn_uas_plan_reuse(toolDir),
          "install planning refuses UAS reuse while withdrawal is pending");
    stageCount = inStore = 1;
    serviceMarked = 0;
    CHECK(!fn_uas_plan_reuse(toolDir),
          "restaging cannot make a pending UAS deletion reusable");
    pendingRename = 1;
    CHECK(!fn_uas_plan_reuse(toolDir), "a conflicting rename blocks UAS reuse");
    pendingRename = 0;
    pendingDelete[0] = '\0';
    pendingReadFault = 1;
    CHECK(!fn_uas_plan_reuse(toolDir), "an unreadable rename queue blocks UAS reuse");
    pendingReadFault = 0;
    fx_add("C:\\WIN\\System32\\drivers\\rdcuas.X01", oldHash);
    strcpy(ehciPending, "C:\\WIN\\System32\\drivers\\rdcuas.X01");
    ehciPendingSize = (DWORD)strlen(ehciPending) + 1;
    strcpy(ehciPending + ehciPendingSize, "!C:\\WIN\\System32\\drivers\\rdcuas.sys");
    ehciPendingSize += (DWORD)strlen(ehciPending + ehciPendingSize) + 1;
    CHECK(fn_uas_plan_reuse(toolDir),
          "a queued verified UAS replacement preserves the current transaction");
    strcpy(uasStagedInf, "oem1.inf");
    fx_add(installed, newHash);
    flagChanged = 0;
    stale_fix_nt(installed);
    CHECK(uasQueued && flagRestart && !flagChanged && !queuedFrom[0],
          "a verified queued replacement does not create another side file");
    fn_install_row(INST_FN_UAS);
    CHECK(uasParentReady && !selectionWrites && !fnBegan,
          "rerunning Setup while a UAS replacement is queued reuses staging");
    ehciPendingSize = 0;
    flagRestart = uasQueued = 0;
    fx_add(installed, oldHash);
    serviceMarked = 1;
    CHECK(!fn_uas_plan_reuse(toolDir),
          "an openable marked UAS service blocks reuse without a queued deletion");
    serviceMarked = 0;
    serviceKeyReadFault = 1;
    CHECK(!fn_uas_plan_reuse(toolDir), "an unreadable service key blocks UAS reuse");
    serviceKeyReadFault = 0;

    stageCount = inStore = 0;
    fx_delete(installed);
    flagRestart = 0;
    CHECK(!fn_uas_plan_reuse(toolDir),
          "restart leaves a private UAS copy but no reusable staging record");
    txFixture = 1;
    installDirStatus = ERROR_SUCCESS;
    installDir = toolDir;
    sprintf(selection, "3 S %.8s %s %s %s", oldHash, oldHash, oldHash, selectedPath);
    CHECK(fn_stage_uas("C:\\PKG\\rdcuas.inf", uasStagedInf, sizeof(uasStagedInf)) &&
          stageCount == 1 && inStore == 1 && copies == 1 &&
          inst_starts(stageData[0], "own ") && inst_eq(stageName[0], "rdcuas.inf"),
          "the retained token can stage a fresh OEM INF after restart");
    fn_install_row(INST_FN_UAS);
    CHECK(uasParentReady && !flagFailed && !flagSteps && !flagRestart &&
          !selectionWrites && fn_uas_plan_reuse(toolDir),
          "fresh staging revalidates the unchanged private copies and Selection");
    /* Also exercise a fresh commit when withdrawal already removed one copy. */
    fx_delete("C:\\RDC\\CLASS\\rdcuas.sys");
    uasParentReady = 0;
    fn_install_row(INST_FN_UAS);
    CHECK(uasParentReady && !flagFailed && !flagSteps && !flagRestart &&
          strstr(output, "rdcuas: completed.") && selectionWrites == 1 &&
          fn_record(INST_FN_UAS, "reuse", "Selection", &committed) &&
          inst_eqn(committed.Token, oldHash, 8) && inst_eq(committed.Hash, oldHash) &&
          inst_eq(committed.ImageHash, oldHash) && inst_eq(committed.Path, selectedPath) &&
          !intent[0] && !oldRecord[0] && fn_uas_plan_reuse(toolDir),
          "post-restart restaging commits Selection and verifies reuse under the retained token");
}

static void test_uas_withdrawal(void)
{
    static const char installed[] = "C:\\WIN\\System32\\drivers\\rdcuas.sys";
    static const char copy[] = "C:\\RDC\\CLASS\\rdcuas.sys";
    int scenario;

    for (scenario = 0; scenario < 10; scenario++) {
        reset(1);
        fnHad[INST_FN_UAS] = 1;
        journalOpen = ERROR_SUCCESS;
        journalValues = 1;
        uasService = 1;
        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
        strcpy(selectedImageHash, oldHash);
        fx_add(selectedPath, oldHash);
        fx_add(copy, oldHash);
        fx_add(installed, scenario == 3 ? newHash : oldHash);
        if (scenario == 1) {
            serviceRunning = 1;
        } else if (scenario == 2 || scenario == 5) {
            devCount = 1;
            devs[0].Present = scenario == 2;
            strcpy(devs[0].Service, "rdcuas");
        } else if (scenario == 6) {
            scanOk = 0;
        } else if (scenario >= 7) {
            serviceRunning = scenario != 8;
            imageLocked = 1;
            deferFails = scenario == 9;
        }
        {
            const char *row;
            const char *consent;
            opts.Yes = 1;
            CHECK(warn_uninstall(), "unattended uninstall accepts /yes");
            row = strstr(output, "rdcuas: would be removed");
            consent = strstr(output, "/yes given");
            CHECK(row != NULL && consent != NULL && row < consent &&
                  uasService && file_state(installed) && selectedPath[0] &&
                  !flagChanged,
                  "unattended uninstall previews the function row before consent");
        }
        if (scenario == 0 || scenario == 6 || scenario >= 7) {
            int handled;
            int result = scenario == 9 ? 0 : scenario >= 7 ? 2 : 1;
            opts.Uninstall = 1;
            CHECK_EQ(fn_remove_owned_uas(&handled), result,
                     "uninstall distinguishes deferred and completed UAS withdrawal");
            CHECK(handled && !scanCalls, "uninstall reuses its verified device scan");
        } else {
            fn_install_row(INST_FN_UAS);
        }
        if (scenario == 0 || scenario == 4 || scenario == 5 || scenario == 6) {
            CHECK(!uasService && !file_state(installed) && !file_state(copy) &&
                  !selectedPath[0] && flagChanged && strstr(output, "rdcuas: removed"),
                  "unused owned UAS withdraws the service, installed image and Selection");
        } else if (scenario == 7 || scenario == 8) {
            CHECK(!uasService && serviceMarked == (scenario == 7) &&
                  file_state(installed) && file_state(copy) && selectedPath[0] &&
                  queueDeletes == 1 && flagRestart && flagChanged && !flagSteps &&
                  strstr(output, "rdcuas: removal waits for restart"),
                  "a queued UAS deletion preserves the files proving ownership");
            {
                int handled;
                CHECK(fn_remove_owned_uas(&handled) == 2 && queueDeletes == 1,
                      "a retry before restart leaves the original deletion queued");
                fx_delete(installed);
                serviceMarked = imageLocked = flagRestart = 0;
                pendingDelete[0] = '\0';
                CHECK(fn_remove_owned_uas(&handled) == 1 && handled &&
                      !file_state(copy) && !selectedPath[0] && !flagRestart,
                      "after restart, retry verifies deletion and clears the UAS record");
            }
        } else if (scenario == 9) {
            CHECK(serviceMarked && file_state(installed) && file_state(copy) &&
                  selectedPath[0] && flagSteps && !pendingDelete[0],
                  "a failed restart deletion keeps the UAS Selection and copy");
            {
                int handled;
                deferFails = flagSteps = 0;
                CHECK(fn_remove_owned_uas(&handled) == 2 && handled && !scanCalls &&
                      selectedPath[0] && file_state(copy) && pendingDelete[0] &&
                      queueDeletes == 2 && flagRestart && !flagSteps,
                      "uninstall retries the image for a service already marked for deletion");
            }
        } else {
            CHECK(uasService && file_state(installed) && file_state(copy) &&
                  selectedPath[0] && flagSteps && strstr(output, "kept; recovery remains"),
                  "running, bound or foreign UAS assets retain the Selection");
        }
    }
}

static const char meSys[] = "C:\\WIN\\System32\\drivers\\rdcuas.sys";
static const char meSide[] = "C:\\WIN\\System32\\drivers\\rdcuas.IN$";
static const char meCopy[] = "C:\\RDC\\CLASS\\rdcuas.sys";
static const char mePublished[] = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuas.inf";
static const char mePnf[] = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuas.PNF";

static void me_selection(void)
{
    reset(0);
    envNow.Minor = 90;
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
    strcpy(selectedImageHash, oldHash);
}

static void test_me_uas_withdrawal_edges(void)
{
    int installed[INST_FN_COUNT];
    int scenario;
    static char longRename[2048];
    enum { QUEUED, PRESENT, FOREIGN, PLACED, OTHER_HASH, CONFLICT,
           UNREAD_INI, LONG_INI, UNREAD_OTHER, UNREAD_MATCH, QUEUE_FAILED,
           UNMARKED };

    me_selection();
    fn_initial(installed);
    CHECK(installed[INST_FN_UAS] && fnHad[INST_FN_UAS],
          "a completed 9x Selection without its CLASS pair permits next-process retry");
    fn_install_row(INST_FN_UAS);
    CHECK(!selectedPath[0], "retry clears the Selection after the private pair is gone");

    me_selection();
    unreadUasSelection = 1;
    fx_add(meSys, oldHash);
    fn_initial(installed);
    CHECK(!installed[INST_FN_UAS] && !fnHad[INST_FN_UAS],
          "an unreadable 9x journal cannot establish an installed choice");
    fn_remove_row(INST_FN_UAS);
    CHECK(file_state(meSys) && selectedPath[0], "withdrawal refuses an unreadable Selection");

    for (scenario = QUEUED; scenario <= UNMARKED; scenario++) {
        me_selection();
        fx_add(selectedPath, oldHash);
        fx_add(meCopy, oldHash);
        fx_add(meSys, scenario == FOREIGN ? newHash : oldHash);
        strcpy(placedHash, oldHash);
        fx_add(mePublished, scenario == OTHER_HASH ? newHash : oldHash);
        fx_add(mePnf, newHash);
        if (scenario == OTHER_HASH) {
            FX_FILE *uas = fx_add(mePublished, newHash);
            FX_FILE *other = fx_add("C:\\WIN\\INF\\OTHER\\other.inf", newHash);
            uas->bytes = "[Version]\r\nSignature=\"$CHICAGO$\"\r\n"
                         "Provider=\"Retro Driver Consortium\"\r\n"
                         "[Install.Services]\r\nAddService=rdcuas,2,UasService\r\n";
            other->bytes = "[Version]\r\nSignature=\"$CHICAGO$\"\r\n";
            uas->size = (DWORD)strlen(uas->bytes);
            other->size = (DWORD)strlen(other->bytes);
        }
        if (scenario == UNMARKED) {
            renameEntry = INST_VE_UAS_OTHER_DELETE;
        }
        if (scenario == QUEUED || scenario == CONFLICT) {
            renameEntry = scenario == QUEUED ? INST_VE_EXACT : INST_VE_CONFLICT;
            fx_add(meSide, oldHash);
        }
        if (scenario == UNREAD_INI || scenario == LONG_INI) {
            FX_FILE *f = fx_add(wininitIni, oldHash);
            if (scenario == LONG_INI) {
                memset(longRename, 'x', sizeof(longRename) - 1);
                f->bytes = longRename;
                f->size = sizeof(longRename) - 1;
            }
        }
        if (scenario == PRESENT) {
            un9xCount = 1;
            strcpy(uasNodes[0].Id, "RDCUUAS\\IosDisk\\1");
            uasNodes[0].Present = 1;
        }
        failPlacedDelete = scenario == PLACED;
        deferFails = scenario == QUEUE_FAILED;
        imageLocked = deferFails || scenario == UNMARKED;
        if (scenario == UNREAD_MATCH) {
            fx_add(mePublished, oldHash)->state = -1;
        }
        if (scenario == UNREAD_OTHER) {
            FX_FILE *f = fx_add("C:\\WIN\\INF\\OTHER\\other.inf", newHash);
            f->state = -1;
            f->size = 42;
        }
        fn_initial(installed);
        fn_install_row(INST_FN_UAS);
        switch (scenario) {
        case QUEUED:
            CHECK(renameEntry == INST_VE_ABSENT && !file_state(meSide) &&
                  !file_state(meSys) && !selectedPath[0] &&
                  strstr(output, "Withdrew the queued replacement"),
                  "the owned queued replacement is taken back before withdrawal");
            break;
        case PRESENT:
            CHECK(file_state(meSys) && file_state(mePublished) && selectedPath[0] &&
                  strstr(output, "a present device still uses the driver"),
                  "a present IOS device stops withdrawal");
            break;
        case FOREIGN:
            CHECK(file_state(meSys) && file_state(mePublished) && selectedPath[0] &&
                  strstr(output, "the installed image could not be verified"),
                  "an unverifiable resident image stops withdrawal");
            break;
        case PLACED:
            CHECK(!file_state(meSys) && placedHash[0] && selectedPath[0] &&
                  strstr(output, "placement record") && !strstr(output, "still in use"),
                  "failed Placed9x deletion identifies the record after the image is gone");
            fn_install_row(INST_FN_UAS);
            CHECK(placedHash[0] && selectedPath[0] && strstr(output, "placement record"),
                  "a placement-only retry reports the remaining record");
            break;
        case OTHER_HASH:
            CHECK(file_state(mePublished) && file_state(mePnf) && !selectedPath[0],
                  "a different-hash published INF and its PNF are kept without failing");
            CHECK(strstr(output, "Retained published INF") &&
                  strstr(output, mePublished) && strstr(output, fx_file(mePublished)->sha),
                  "the log identifies the retained INF and its hash");
            CHECK(file_state("C:\\WIN\\INF\\OTHER\\other.inf") &&
                  !strstr(output, "other.inf"),
                  "the retained INF log omits unrelated readable INFs");
            break;
        case CONFLICT:
            CHECK(file_state(meSys) && file_state(meSide) && selectedPath[0] &&
                  flagRestart && strstr(output, "Another program's WININIT.INI line names"),
                  "a conflicting WININIT entry is reported and kept");
            break;
        case UNMARKED:
            CHECK(file_state(meSys) && selectedPath[0] && !queueDeletes &&
                  flagRestart && strstr(output, "A WININIT.INI deletion is already queued for"),
                  "an unmarked deletion is reported and left to its original entry");
            output[0] = '\0';
            CHECK(!file_remove_9x(meSys, "rdcuas.sys", 0, fx_file(meSys)->sha) &&
                  !queueDeletes && flagSteps && file_state(meSys) &&
                  strstr(output, "A WININIT.INI deletion is already queued for"),
                  "queue refusal identifies the existing unmarked deletion");
            break;
        case UNREAD_INI:
        case LONG_INI:
            CHECK(file_state(meSys) && selectedPath[0] && flagRestart &&
                  strstr(output, "WININIT.INI could not be read in full") &&
                  !strstr(output, "Another program's"),
                  "an unreadable or overlong WININIT entry leaves the image and selection");
            break;
        case UNREAD_OTHER:
            CHECK(!selectedPath[0] && !file_state(mePublished) &&
                  !strstr(output, "Retained published INF") &&
                  file_state("C:\\WIN\\INF\\OTHER\\other.inf") == -1,
                  "an unrelated unreadable INF of a different size does not block withdrawal");
            break;
        case UNREAD_MATCH:
            CHECK(selectedPath[0] && file_state(mePnf) && file_state(meSys),
                  "an unreadable INF of the same size could be ours and stops withdrawal");
            break;
        case QUEUE_FAILED:
            CHECK(queueDeletes == 1 && !pendingDelete[0] && selectedPath[0] &&
                  file_state(meSys) && flagRestart && flagSteps &&
                  strstr(output, "Run Setup again"),
                  "failed queue publication retains the Selection for a retry");
            break;
        }
    }
}

static void test_me_uas_pending_delete(void)
{
    int uninstall;
    for (uninstall = 0; uninstall <= 2; uninstall++) {
        reset(0);
        envNow.Minor = 90;
        fnHad[INST_FN_UAS] = 1;
        journalOpen = ERROR_SUCCESS;
        journalValues = 1;
        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
        strcpy(selectedImageHash, oldHash);
        strcpy(placedHash, oldHash);
        fx_add(selectedPath, oldHash);
        fx_add(meCopy, oldHash);
        fx_add(meSys, oldHash);
        imageLocked = 1;
        fn_install_row(INST_FN_UAS);
        CHECK(!selectedPath[0] && inst_eq(pendingDelete, meSys),
              "ME untick queues a held resident image");

        /* A new invocation sees the same disk and registry before reboot. */
        output[0] = '\0';
        flagChanged = flagRestart = flagFailed = flagSteps = 0;
        opts.Uninstall = uninstall;
        usbInclude = uasInclude = !uninstall;
        if (uninstall) {
            if (uninstall == 1) {
                fx_add(meSide, oldHash);
                CHECK(sys_9x_withdraw() && !file_state(meSide),
                      "uninstall takes back a side file that no rename references");
                CHECK(file_remove_9x(meSys, "rdcuas.sys", 0, NULL) &&
                      flagRestart && !flagSteps && !flagFailed && queueDeletes == 1 &&
                      !placedHash[0] && !strstr(output, "Another program's"),
                      "uninstall leaves the held image to its existing deletion and clears Placed9x");
            } else {
                fx_delete(meSys);
                CHECK(file_remove_9x(meSys, "rdcuas.sys", 0, NULL) &&
                      !placedHash[0] && !flagRestart &&
                      !strstr(output, "will be deleted at the next start"),
                      "an already absent image clears Placed9x without a deletion notice");
                continue;
            }
        } else {
            CHECK(!sys_9x_uas_preflight() && flagFailed && flagRestart,
                  "reselecting UAS stops before publishing the package source");
            output[0] = '\0';
            flagFailed = flagRestart = 0;
            CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) &&
                  flagFailed && flagRestart && infFailedRun[INST_INF_UAS] &&
                  strstr(output, "UAS is in this run's plan.") &&
                  strstr(output, "Leave UAS out or restart Windows first.") &&
                  !strstr(output, "Another program's") && !queue9x &&
                  inst_eq(fx_file(meSys)->sha, oldHash),
                  "reselecting UAS asks for restart before replacing the pending image");
        }
        CHECK(file_state(meSys) && inst_eq(pendingDelete, meSys),
              "rerunning Setup leaves the queued deletion intact");
        /* An unmarked entry and a marked entry with an additional
         * touching line are both conflicts. */
        strcat(wininitQueued, "NUL=");
        strcat(wininitQueued, meSys);
        strcat(wininitQueued, "\r\n");
        fx_file(wininitIni)->size = (DWORD)strlen(wininitQueued);
        CHECK(sys_9x_entry(meSys, meSide) == INST_VE_UAS_DELETE_CONFLICT,
              "another line naming the image defeats ownership");
        usbInclude = uasInclude = 1;
        CHECK(!sys_9x_uas_preflight() && !sys_9x_withdraw() &&
              strstr(output, "More than one WININIT.INI line names"),
              "an ambiguous marked deletion blocks both operations");
        renameEntry = INST_VE_UAS_OTHER_DELETE;
        CHECK(sys_9x_entry(meSys, meSide) == INST_VE_UAS_OTHER_DELETE,
              "an existing unmarked NUL line does not prove ownership");
        renameEntry = 0;
        fx_delete(wininitIni);
        fx_delete(meSys);
        CHECK(sys_9x_entry(meSys, meSide) == INST_VE_ABSENT,
              "a consumed queue leaves no ownership entry after reboot");
    }
}

static void test_me_uas_list_intent(void)
{
    int installed[INST_FN_COUNT];
    reset(0);
    envNow.Minor = 90;
    opts.List = 1;
    journalOpen = ERROR_SUCCESS;
    realRecovery = 1;
    strcpy(recoveryIntent, "interrupted update");
    fn_initial(installed);
    CHECK(fnRecoveryBlocked[INST_FN_UAS] && !installed[INST_FN_UAS] &&
          !flagSteps && strstr(output, "rdcuas: an interrupted update is pending") &&
          !strstr(output, "selection record could not be verified"),
          "/list reports pending UAS recovery without adding a step");
}

static void test_me_uas_untick(void)
{
    static const char bridge[] = "C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcuasio.pdr";
    static const char bridgeInf[] = "C:\\WIN\\INF\\rdcuasio.inf";
    char other[INST_PATH_CHARS];
    static const char host[] = "C:\\WIN\\System32\\drivers\\rdcuxhci.sys";
    static const char bot[] = "C:\\WIN\\INF\\USBSTOR.INF";
    int locked;

    for (locked = 0; locked <= 1; locked++) {
        reset(0);
        envNow.Minor = 90;
        fnHad[INST_FN_UAS] = 1;
        journalOpen = ERROR_SUCCESS;
        journalValues = 1;
        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
        strcpy(selectedImageHash, oldHash);
        strcpy(placedHash, oldHash);
        fx_add(selectedPath, oldHash);
        fx_add(meCopy, oldHash);
        fx_add(meSys, oldHash);
        fx_add(mePublished, oldHash);
        fx_add(mePnf, newHash);
        fx_add(bridge, newHash);
        fx_add(bridgeInf, newHash);
        fx_add(host, newHash);
        fx_add(bot, newHash);
        join(other, sizeof(other), otherInfDir, "other.inf");
        fx_add(other, newHash);
        un9xCount = 3;
        uasDisk = 1;
        strcpy(uasNodes[0].Id, "USB\\VID_1\\1");
        strcpy(uasNodes[0].Service, "rdcuas");
        strcpy(uasNodes[1].Id, "RDCUUAS\\IosDisk\\1");
        strcpy(uasNodes[2].Id, "PCI\\VEN_1\\1");
        strcpy(uasNodes[2].Service, "rdcuxhci");
        imageLocked = locked;
        fn_install_row(INST_FN_UAS);
        CHECK(!selectedPath[0] && !file_state(meCopy) &&
              !file_state(mePublished) && !file_state(mePnf) &&
              !file_state(bridge) && !file_state(bridgeInf),
              "ME withdraws the owned published INF/PNF, IOS pair and private selection");
        if (locked) {
            CHECK(file_state(meSys) && placedHash[0] && !flagSteps && flagRestart &&
                  inst_eq(pendingDelete, meSys) &&
                  strstr(output, "deleted at the next start") &&
                  !strstr(output, "Run Setup again"),
                  "a held owned image is queued for restart with its placement hash retained");
        } else {
            CHECK(!file_state(meSys) && !placedHash[0] && !pendingDelete[0],
                  "an idle owned image and its placement record are deleted immediately");
        }
        CHECK(!uasDisk && un9xCount == 1 && inst_eq(uasNodes[0].Service, "rdcuxhci"),
              "ME withdraws only the stale UAS parent, unit and disk entries");
        CHECK(file_state(host) && file_state(bot) && file_state(other),
              "ME leaves the host, inbox BOT and unowned INF alone");
    }
}

static void test_nt50_store_fallback(void)
{
    char kept[INST_PATH_CHARS];
    int fail;

    for (fail = 0; fail <= 2; fail++) {
        reset(1);
        envNow.Major = 5;
        envNow.Minor = 0;
        opts.Uninstall = 1;
        api.UninstallOem = NULL;
        othDriver = "rdcuas\\Transactions\\00000000";
        strcpy(stageName[0], "rdcuas.inf");
        sprintf(stageData[0], "own %s oem1.inf", oldHash);
        stageCount = pnfPresent = inStore = 1;
        deleteAt = 0;
        deleteOrder[0] = deleteOrder[1] = deleteOrder[2] = '\0';
        rejectDelete = fail;
        kept[0] = '\0';
        CHECK_EQ(other_unstage(INST_SET_EXT, toolDir, kept, sizeof(kept),
                              1, NULL, 0, NULL, NULL, NULL), !fail,
                 "Windows 2000 withdraws an unused owned INF without SetupAPI");
        CHECK(inst_eq(deleteOrder, fail == 1 ? "P" : "PI"),
              "fallback deletes the PNF before attempting the INF");
        CHECK(fail ? kept[0] && inStore && stageCount && flagSteps &&
                     strstr(output, "(error 5)") :
                     !kept[0] && !pnfPresent && !inStore && !stageCount && flagChanged,
              "fallback reports the delete error and keeps failed withdrawal recoverable");
        if (fail == 2) {
            CHECK(!pnfPresent, "failed INF deletion does not bring its PNF back");
            deleteAt = rejectDelete = 0;
            kept[0] = '\0';
            CHECK(other_unstage(INST_SET_EXT, toolDir, kept, sizeof(kept),
                                1, NULL, 0, NULL, NULL, NULL) &&
                  !kept[0] && !inStore && !stageCount,
                  "retry succeeds after a previous run deleted the PNF");
        }
    }
    strcpy(stageName[0], "rdcuas.inf");
    sprintf(stageData[0], "own %s invalid.inf", oldHash);
    stageCount = 1;
    deleteAt = 0;
    kept[0] = '\0';
    CHECK(!other_unstage(INST_SET_EXT, toolDir, kept, sizeof(kept),
                         1, NULL, 0, NULL, NULL, NULL) &&
          !deleteAt && stageCount && kept[0] &&
          strstr(output, "its staging record cannot be read"),
          "an invalid store name stays recorded without file deletion");
}

static void test_nt_uninstall_continues(void)
{
    static char xhci[] =
        "[Version]\r\nProvider=%P%\r\n"
        "[Xhci.Services]\r\nAddService=rdcuxhci,2,Xhci.AddService\r\n"
        "[Strings]\r\nP=\"Retro Driver Consortium\"\r\n";
#if !HAVE_PINNED_UAS
    static char pinnedUas[] =
        "[Version]\r\nProvider=%P%\r\n"
        "[Uas.Services]\r\nAddService=rdcuas,2,Uas.AddService\r\n"
        "[Strings]\r\nP=\"Retro Driver Consortium\"\r\n";
#endif
    static const char console[] = "C:\\RDC\\RDCUINST.EXE";
    int scenario;
    for (scenario = 0; scenario < 3; scenario++) {
        int code;
        reset(1);
        opts.Uninstall = opts.Yes = 1;
        api.SetCiParams = api.SetRegProp = fixture_setup_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        api.UninstallOem = fixture_sweep_oem;
        sweep_inf(sweepUas, pinnedUas);
        sweep_inf(sweepXhci, xhci);
        fixtureUasFailed = scenario == 1;
        fixtureOtherFailed = scenario == 2;
        removedTree = cleanedSettings = keptRetry = forgotDir = 0;
        ownNames = serviceSweep = otherSweep = pfwSweep = 0;
        fx_add(console, oldHash);

        code = run_uninstall_nt();
        CHECK_EQ(code, scenario ? INST_EXIT_FAILED : INST_EXIT_DONE,
                 "failed withdrawal returns partial failure");
        CHECK(serviceSweep && otherSweep && pfwSweep && ownNames,
              "independent NT uninstall phases still run");
        CHECK(removedTree && cleanedSettings && !file_state(console),
              "failed withdrawal still permits Tree, settings and installer file cleanup");
        CHECK(scenario ? keptRetry && !forgotDir : !keptRetry && forgotDir,
              "the install path remains only when needed for recovery");
        CHECK_EQ(file_state(sweepUas), fixtureUasFailed,
                 "the real INF sweep keeps the UAS OEM INF when its transaction fails");
        CHECK(!file_state(sweepXhci), "the real INF sweep still removes another owned INF");
        if (fixtureUasFailed) {
            CHECK(strstr(output, "rdcuas is kept; recovery remains"),
                  "uninstall logs the retained UAS row");
        }
        if (fixtureOtherFailed) {
            CHECK(strstr(output, "a staged INF of them, could not be removed"),
                  "uninstall logs the external withdrawal failure");
        }
    }
}

static void stage_owned_row(int row, const char *inf)
{
    stagedRow = row;
    strcpy(stageName[0], inf);
    sprintf(stageData[0], "own %s oem1.inf", oldHash);
    stageCount = inStore = 1;
}

static void test_class_store_refusal(void)
{
    const int cdcRow = 5;
    int scenario;

    for (scenario = 0; scenario < 3; scenario++) {
        int xpFinal = scenario == 0;
        int gone;

        reset(1);
        envNow.Major = 5;
        envNow.Minor = scenario == 2 ? 0 : 1;
        opts.Uninstall = scenario != 1;
        if (scenario == 2) {
            api.UninstallOem = NULL;
            rejectDelete = 1;
            pnfPresent = 1;
        }
        storeRefuse = 1;
        stage_owned_row(cdcRow, instCls[cdcRow].Inf);
        CHECK_EQ(fn_unstage_row(stagedRow, "00000000", NULL, NULL, NULL, &gone),
                 xpFinal, "only final class removal may complete after an API refusal");
        CHECK(inStore && flagSteps && !flagChanged,
              "a failed class INF withdrawal leaves the INF and reports a step");
        CHECK_EQ(stageCount, !xpFinal, "only a final API refusal forgets the class record");
        CHECK(strstr(output, "error 5)"), "the INF refusal prints its error in decimal");
    }
    reset(1);
    CHECK(!rejectDelete && !deleteAt && !pnfPresent,
          "reset clears the Windows 2000 deletion fixture");
}

static void test_staged_uas_without_selection(void)
{
    int handled;

    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    opts.Uninstall = 1;
    stage_owned_row(INST_FN_UAS, "rdcuas.inf");
    storeRefuse = 1;

    CHECK(!fn_remove_owned_uas(&handled) && !handled &&
          stageCount == 1 && inStore && flagSteps,
          "final UAS removal without Selection keeps the refused staging record");
    flagSteps = 0;
    storeRefuse = 0;
    CHECK(fn_remove_owned_uas(&handled) && !handled &&
          !stageCount && !inStore && !flagSteps,
          "the no-Selection retry withdraws UAS staging without claiming Selection");
}

static void test_fn_remove_all(void)
{
    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    opts.Uninstall = 1;
    stage_owned_row(INST_FN_UAS, "rdcuas.inf");
    storeRefuse = 1;

    CHECK(fn_remove_all(1) && stageCount == 1 && inStore && !fnRecovered &&
          !flagFailed && !flagSteps, "the class sweep skips separately handled UAS");
    CHECK(!fn_remove_all(0) && stageCount == 1 && inStore && flagFailed &&
          fnRecovered == 1, "an NT row removal failure is reported");
}

static void test_own_remove_after_class_failure(void)
{
    static const char console[] = "C:\\RDC\\RDCUINST.EXE";
    static const char window[] = "C:\\RDC\\RDCUWIZ.EXE";
    int finalWindow;

    for (finalWindow = 0; finalWindow <= 1; finalWindow++) {
        reset(1);
        opts.Uninstall = 1;
        classStagingRefused = 1;
        fx_add(console, oldHash);
        fx_add(window, oldHash);

        CHECK(!own_remove_in(toolDir, finalWindow) && file_state(window) &&
              file_state(console) == finalWindow,
              "an NT class failure still cleans other Setup files on the non-window pass");
    }
}

static void test_phantom_uas_stage(void)
{
    char kept[INST_PATH_CHARS];
    int refuse;

    for (refuse = 0; refuse < 2; refuse++) {
        reset(1);
        othDriver = "rdcuas\\Transactions\\00000000";
        strcpy(stageName[0], "rdcuas.inf");
        sprintf(stageData[0], "own %s oem1.inf", oldHash);
        stageCount = inStore = 1;
        set_store_device(0);
        storeRefuse = refuse;
        kept[0] = '\0';
        CHECK_EQ(other_unstage(INST_SET_EXT, toolDir, kept, sizeof(kept),
                              1, NULL, 0, NULL, NULL, NULL), !refuse,
                 "an absent UAS device does not preempt the system's OEM INF decision");
        CHECK(refuse ? kept[0] && inStore && stageCount && flagSteps :
              !kept[0] && !inStore && !stageCount,
              "a refused OEM withdrawal retains its staging record and dependencies");
    }
}

static void test_uas_replacement(void)
{
    static const char binary[] = "C:\\WIN\\System32\\Drivers\\rdcuas.sys";
    static const char package[] = "C:\\PKG\\rdcuas.sys";
    static const char pending[] = "C:\\WIN\\System32\\Drivers\\rdcuas.tmp";
    static char rename[] = "[rename]\r\nC:\\WIN\\System32\\Drivers\\rdcuas.sys="
                           "C:\\WIN\\System32\\Drivers\\rdcuas.tmp\r\n";
    int nt;
    for (nt = 0; nt <= 1; nt++) {
        int force;
        reset(nt);
        fx_add(binary, oldHash);
        fx_add(package, oldHash);
        CHECK_EQ(uas_image_match(binary), 1, "same unversioned image is current");
        fx_add(package, newHash);
        CHECK_EQ(uas_image_match(binary), -1, "different bytes alone do not prove ownership");
        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
        strcpy(selectedImageHash, oldHash);
        for (force = 0; force <= 1; force++) {
            int match = uas_image_match(binary);
            CHECK(match == 0 &&
                  inst_group_verdict(0, 0, match < 0 ? 2 : 0, force) == INST_GROUP_OK,
                  "owned older unversioned image is eligible with or without force");
        }
        if (nt) {
            queueNt = 1;
            stale_fix_nt(binary);
            CHECK(flagRestart && !flagFailed && queuedFrom[0] &&
                  same_file(queuedFrom, package) && !same_file(binary, package),
                  "NT keeps the loaded image and queues the package bytes");
            CHECK(uasQueued && fn_uas_previous_image() &&
                  inst_eq(previousImageHash, oldHash),
                  "the queued replacement records the previously owned image");
            strcpy(selectedImageHash, newHash);
            CHECK_EQ(uas_image_match(binary), 0, "old bytes remain owned while the replacement is queued");
            fx_delete(binary);
            CHECK(MoveFileA(queuedFrom, binary),
                  "Windows can move the staged source over the running image at restart");
        } else {
            INST_DEV device;
            FX_FILE *ini = fx_add("C:\\WIN\\WININIT.INI", oldHash);
            ini->bytes = rename;
            ini->size = (DWORD)strlen(rename);
            selectedPath[0] = '\0';
            strcpy(placedHash, oldHash);
            CHECK_EQ(uas_image_match(binary), 0, "9x placement hash also proves ownership");
            fx_add(pending, oldHash);
            CHECK(!wininit_pending(binary, NULL, package), "foreign pending bytes do not qualify");
            fx_add(pending, newHash);
            CHECK(wininit_pending(binary, NULL, package), "WININIT.INI accepts unversioned package bytes");
            fx_add("C:\\LOCAL\\USBDRV\\uas\\98-me\\rdcuas.sys", newHash);
            CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL) &&
                  flagRestart && !flagFailed && unlocks == 1 && !queue9x &&
                  same_file(pending, package) && !same_file(binary, package),
                  "9x accepts the existing WININIT replacement without queuing a second copy");
            fx_add(binary, newHash);
            memset(&device, 0, sizeof(device));
            device.OwnService = device.HasService = 1;
            device.VersionState = INST_VS_ABSENT;
            plan_version_9x(INST_INF_UAS, &device);
            CHECK(device.VersionState == INST_VS_HAVE &&
                  !inst_action_runs(inst_action(&device, uasVersion), 0),
                  "a current 9x UAS device does not reinstall on the next run");
        }
        CHECK_EQ(uas_image_match(binary), 1, "post-restart image is current on the next run");
        CHECK(fn_uas_previous_image() && !previousImageHash[0],
              "a placed package image clears the previous image record");
        fx_add(package, oldHash);
        if (!nt) {
            strcpy(placedHash, newHash);
        }
        CHECK_EQ(uas_image_match(binary), 0, "the replacement is owned for the next update");
    }
}

static void test_recovery_outcome(void)
{
    static const char classInf[] = "C:\\RDC\\CLASS\\rdcuas.inf";
    static const char classSys[] = "C:\\RDC\\CLASS\\rdcuas.sys";
    char backup[INST_PATH_CHARS], hash[65];
    FNCTX c;
    int installed[INST_FN_COUNT], finalLine;

    reset(1);
    realRecovery = 1;
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    memset(&c, 0, sizeof(c));
    c.Row = INST_FN_UAS;
    strcpy(c.Path, classInf);
    strcpy(c.Hash, newHash);
    strcpy(c.ImageHash, newHash);
    strcpy(c.Token, "00000000");
    c.Mode = 'S';
    fn_encode(&c, recoveryIntent);
    fx_add(classInf, newHash);
    fx_add(classSys, newHash);
    own_variant(classInf, ".FBO", backup, sizeof(backup));
    fx_add(backup, oldHash);
    own_variant(classSys, ".FBS", backup, sizeof(backup));
    fx_add(backup, oldHash);
    fn_initial(installed);
    CHECK(!fnRecoveryBlocked[INST_FN_UAS] && !recoveryIntent[0] && flagChanged &&
          other_hash(classInf, hash) == 1 && inst_eq(hash, oldHash) &&
          other_hash(classSys, hash) == 1 && inst_eq(hash, oldHash),
          "pre-plan journal rollback restores both files and records a change");
    scanOk = 0;
    CHECK(!plan_still_holds(1) && flagFailed &&
          strstr(output, "The devices could not be read again.") &&
          !strstr(output, "nothing was changed"),
          "a failed rescan can follow recovery without claiming nothing changed");
    scanOk = 1;
    CHECK(!plan_still_holds(0) && flagSteps && strstr(output, "Run INSTALL.BAT") &&
          !strstr(output, "Nothing was changed"),
          "a changed plan can follow recovery without claiming nothing changed");
    CHECK(inst_final(flagChanged, opts.List, INST_EXIT_REFUSED, &finalLine) ==
          INST_EXIT_FAILED && finalLine == INST_FINAL_UNFINISHED,
          "a refusal after recovery reports an unfinished run with changes");
}

static void test_move_retirement(void)
{
    static const char *const oldDir = "C:\\OLD";
    static const char *const oldInf = "C:\\OLD\\CLASS\\rdcurtsm\\rdcurtsm.inf";
    static const char *const oldImage = "C:\\OLD\\CLASS\\rdcurtsm\\rdcumsc.sys";
    static const char *const newInf = "C:\\RDC\\USBDRV\\storage\\98-me\\rdcurtsm.inf";
    static const char *const newImage = "C:\\RDC\\USBDRV\\storage\\98-me\\rdcumsc.sys";
    FNCTX next;
    int scenario, hold;

    for (scenario = 0; scenario < 7; scenario++) {
        reset(0);
        classOwned = 1;
        journalOpen = ERROR_SUCCESS;
        journalValues = 1;
        strcpy(oldToolDir, oldDir);
        strcpy(selectedPath, oldInf);
        strcpy(selectedImageHash, oldHash);
        CHECK(fn_realtek_keeps(oldDir), "the old folder is kept while its selection is active");
        memset(&next, 0, sizeof(next));
        next.Row = INST_FN_REALTEK;
        strcpy(next.Path, newInf);
        CHECK(fn_retire_begin(&next) && retiringValue[0],
              "a move records the old selection for retirement");
        strcpy(selectedPath, newInf);
        fx_add(oldInf, oldHash);
        if (scenario != 1) {
            fx_add(oldImage, scenario == 2 ? newHash : oldHash);
        }
        if (scenario == 3) {
            classOwned = 0;
        }
        hold = 0;
        if (scenario >= 5) {
            FX_FILE *unread = fx_file(scenario == 5 ? oldInf : oldImage);
            unread->state = -1;
            CHECK(!fn_recover_row(INST_FN_REALTEK, &hold) && retiringValue[0] &&
                  clsKeepOld && file_state(oldInf) && file_state(oldImage),
                  "a read error preserves both files and the old folder for retry");
            unread->state = 1;
            CHECK(fn_recover_row(INST_FN_REALTEK, &hold) && !retiringValue[0] &&
                  !file_state(oldInf) && !file_state(oldImage),
                  "recovery retries the retirement after the file can be read");
        } else if (scenario != 4) {
            CHECK(fn_recover_row(INST_FN_REALTEK, &hold) && !retiringValue[0],
                  "recovery clears a retired record even when old ownership is lost");
            CHECK(!fn_realtek_keeps(oldDir), "the committed move releases the old folder");
            CHECK(file_state(oldInf) == (scenario >= 2) &&
                  file_state(oldImage) == (scenario >= 2),
                  "only a proven old pair is deleted, including a partially missing pair");
        } else {
            opts.Uninstall = 1;
            fx_add(oldImage, newHash);
            fx_add(newInf, oldHash);
            fx_add(newImage, oldHash);
            CHECK(fn_remove_io(&next) && !retiringValue[0] && !selectedPath[0] &&
                  !file_state(newInf) && !file_state(newImage) && file_state(oldImage),
                  "uninstall removes the active pair and leaves changed retirement files");
        }
    }
}

static void test_choice_repairs(void)
{
    char line[160];
    char *args[] = { "setup", "/drv:rdcurtsm" };
    FX_FILE *f;
    static char realtek[] = "[Manufacturer]\r\nM=Models\r\n"
                            "[Models]\r\nD=Install,USB\\VID_0BDA&PID_0129\r\n";
    reset(0);
    f = fx_add("C:\\PKG\\rdcurtsm.inf", oldHash);
    f->bytes = realtek;
    f->size = (DWORD)strlen(realtek);
    fx_add("C:\\PKG\\USBDRV\\storage\\98-me\\rdcumsc.sys", oldHash);
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    pendingRow = INST_FN_REALTEK + 1;
    secondPending = INST_FN_UAS + 1;
    pendingFails = 1;
    CHECK(inst_parse_args(2, args, &opts, line, sizeof(line)) == 0 &&
          !fn_read() && !secondPending && holdCount == 1 && releaseCount == 1 &&
          strstr(output, "kept: recovery remains"),
          "two pending rows share a hold and a named failed recovery refuses the run");

    {
        static const char *const exclusions[] = { "/nouas", "/nostorage", "/nodrv:rdcurtsm" };
        static const int rows[] = { INST_FN_UAS, INST_FN_STORAGE, INST_FN_REALTEK };
        int i;
        for (i = 0; i < 3; i++) {
            reset(0);
            args[1] = (char *)exclusions[i];
            journalOpen = ERROR_SUCCESS;
            journalValues = 1;
            pendingRow = rows[i] + 1;
            pendingFails = 1;
            CHECK(inst_parse_args(2, args, &opts, line, sizeof(line)) == 0 &&
                  fn_read() && fnRecoveryBlocked[rows[i]] && !fnChoice.Tick[rows[i]],
                  "explicit exclusion permits the run with a recovery-blocked row");
        }
    }

    reset(0);
    uasInclude = 1;
    fx_add("C:\\PKG\\rdcuas.inf", oldHash);
    fx_add("C:\\PKG\\rdcuas.sys", oldHash);
    uasParentReady = 1;
    pdr_install();
    CHECK(!bridgeRuns, "a package without UAS carriage cannot publish the bridge");
    carriesUas = 1;
    fnMissing[INST_FN_UAS] = 0;
    fnRecoveryBlocked[INST_FN_UAS] = 1;
    pdr_install();
    CHECK(!bridgeRuns, "a recovery-blocked UAS parent cannot publish the bridge");
    fnRecoveryBlocked[INST_FN_UAS] = 0;
    uasParentReady = 0;
    pdr_install();
    CHECK(!bridgeRuns, "an incomplete UAS parent cannot publish the bridge");
    uasParentReady = 1;
    pdr_install();
    CHECK_EQ(bridgeRuns, 1, "a completed carried UAS parent can publish the bridge");

    reset(0);
    args[1] = "/nomfr";
    strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcurtsm\\rdcurtsm.inf");
    strcpy(selectedImageHash, oldHash);
    fx_add(selectedPath, oldHash);
    fx_add("C:\\RDC\\CLASS\\rdcurtsm\\rdcumsc.sys", oldHash);
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    CHECK(inst_parse_args(2, args, &opts, line, sizeof(line)) == 0 &&
          fn_read() && fnHad[INST_FN_REALTEK] && !fnChoice.Tick[INST_FN_REALTEK],
          "a tier exclusion clears an earlier selection even without its package");

    reset(1);
    fnChoice.Tick[INST_FN_VIDEO] = 1;
    vidCarried = INST_VID_P_BOTH;
    vidRead = 1;
    vidWay = INST_VID_STAGE;
    CHECK(cls_unit_copied(0, INST_CLS_COUNT), "XP copies the video pair for staging");
    vidWay = INST_VID_KEEP;
    CHECK(!cls_unit_copied(0, INST_CLS_COUNT), "XP leaves the pair out of the KEEP copy pass");
    vidWay = INST_VID_REMOVE;
    CHECK(!cls_unit_copied(0, INST_CLS_COUNT) && vid_leave_copy(),
          "XP leaves the old pair in place until removal succeeds");
}

static void orphaned_selection_cases(void)
{
    FNCTX c;
    int row;

    for (row = 0; row < INST_CLS_COUNT && !inst_eq(instFn[row].Id, "rdcuflpn"); row++) {
    }
    CHECK(row < INST_CLS_COUNT, "find the NT USB floppy row");
    if (row == INST_CLS_COUNT) {
        return;
    }
    memset(&c, 0, sizeof(c));
    c.Row = row;
    c.Mode = 'C';
    strcpy(c.Token, "87654321");
    join(c.From, sizeof(c.From), pkgDir, instCls[row].Inf);
    join(c.Path, sizeof(c.Path), toolDir, INST_CLS_DIR);
    join(c.Path, sizeof(c.Path), c.Path, instCls[row].Inf);

    reset(1);
    txFixture = 1;
    attrs = FILE_ATTRIBUTE_NORMAL;
    fx_add(c.From, oldHash);
    fx_add(c.Path, oldHash);
    sprintf(selection, "2 C 12345678 %s %s", oldHash, c.Path);
    CHECK(fn_begin_io(&c), "same floppy copy can supersede Selection without InstallDir");
    CHECK(anchorWrites == 1 && intentWrites == 1 &&
          inst_eq(c.Old, oldHash) && file_state(c.Backup) == 1 &&
          strstr(output, "recovered InstallDir for Selection"),
          "record directory, write intent and retain the old copy for rollback");
    CHECK(fx_delete(c.Path), "simulate interruption with only the backup present");
    CHECK(fn_recover(&c, "recover") && !intent[0] && !oldRecord[0] &&
          file_state(c.Path) == 1 && !file_state(c.Backup) &&
          fn_record(row, "reuse", "Selection", &c) && inst_eq(c.Hash, oldHash),
          "recovery restores the old copy and makes the earlier Selection reusable");

    reset(1);
    txFixture = 1;
    attrs = FILE_ATTRIBUTE_NORMAL;
    fx_add(c.From, newHash);
    fx_add(c.Path, oldHash);
    sprintf(selection, "2 C 12345678 %s %s", oldHash, c.Path);
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "orphaned Selection does not authorize replacing different bytes");
    fx_add(c.From, oldHash);
    selectionUnreadable = 1;
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "an unreadable Selection cannot be treated as absent");
    selectionUnreadable = 0;
    strcpy(selection, "corrupt");
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "a malformed Selection cannot establish ownership");
    sprintf(selection, "2 C 12345678 %s C:\\OTHER\\CLASS\\rdcuflpn.inf", oldHash);
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "same bytes at a different recorded path do not establish ownership");
    sprintf(selection, "2 S 12345678 %s %s", oldHash, c.Path);
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "staged selections need a recorded owner");
    sprintf(selection, "2 C 12345678 %s %s", oldHash, c.Path);
    attrs = FILE_ATTRIBUTE_NORMAL | 0x400UL;
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "matching bytes reached through a link cannot anchor the journal");
    attrs = FILE_ATTRIBUTE_NORMAL;
    installDirStatus = ERROR_ACCESS_DENIED;
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "unreadable InstallDir cannot be treated as absent");
    installDir = "C:\\OTHER";
    installDirStatus = ERROR_SUCCESS;
    strcpy(oldToolDir, toolDir);
    CHECK(fn_record(row, "reuse", "Selection", &c),
          "the earlier move directory remains valid for recovery");
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites &&
          strstr(output, "unusable record InstallDir"),
          "InstallDir at a different directory cannot authorize the copy");

    installDir = toolDir;
    CHECK(fn_begin_io(&c) && !anchorWrites && intentWrites == 1,
          "valid InstallDir already covers the selected path");

    reset(0);
    txFixture = 1;
    attrs = FILE_ATTRIBUTE_NORMAL;
    fx_add(c.From, oldHash);
    fx_add(c.Path, oldHash);
    sprintf(selection, "2 C 12345678 %s %s", oldHash, c.Path);
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "a 9x Selection cannot establish the missing directory");

    reset(1);
    txFixture = 1;
    fx_add(c.From, oldHash);
    CHECK(fn_begin_io(&c) && anchorWrites == 1 && intentWrites == 1,
          "the first CLASS intent already has a recoverable directory");

    reset(1);
    txFixture = 1;
    attrs = FILE_ATTRIBUTE_NORMAL;
    fx_add(c.From, newHash);
    fx_add(c.Path, newHash);
    sprintf(selection, "2 C 12345678 %s %s", oldHash, c.Path);
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "matching incoming and existing INF bytes still need the same Selection hash");

    reset(1);
    txFixture = 1;
    attrs = FILE_ATTRIBUTE_NORMAL;
    fx_add(c.From, newHash);
    fx_add(c.Path, oldHash);
    sprintf(selection, "2 C 12345678 %s %s", newHash, c.Path);
    CHECK(!fn_begin_io(&c) && !anchorWrites && !intentWrites,
          "matching incoming and Selection hashes still need the same existing INF bytes");
}

static int stage_nt_route(int row, const char *path, const char *inf)
{
    char dest[INST_PATH_CHARS];
    FNCTX ctx;
    INST_STAGE_LINE line;

    if (row == INST_FN_UAS) {
        if (!fn_stage_uas(path, dest, sizeof(dest))) {
            return 0;
        }
        CHECK(inst_eq(dest, "C:\\WIN\\INF\\oem1.inf"), "UAS returns the verified OEM path");
        return 1;
    }
    if (row >= 0) {
        memset(&ctx, 0, sizeof(ctx));
        ctx.Row = row;
        inst_copy(ctx.Token, newHash, sizeof(ctx.Token));
        inst_copy(ctx.Hash, newHash, sizeof(ctx.Hash));
        if (row < INST_CLS_COUNT) {
            clsWay[row] = INST_CLS_STAGE;
        }
        return fn_stage_io(&ctx);
    }
    memset(&line, 0, sizeof(line));
    line.Stage = 1;
    inst_copy(line.Inf, inf, sizeof(line.Inf));
    return other_stage_nt(INST_SET_EXT, dir, &line, newHash);
}

static void test_nt_staging_row(int row, const char *inf)
{
    char path[INST_PATH_CHARS];
    char folderPath[INST_PATH_CHARS];
    FX_FILE *source;
    int scenario;

    for (scenario = 0; scenario < (row == INST_FN_UAS ? 10 : 8); scenario++) {
        reset(1);
        inStore = 0;
        if (row == INST_FN_UAS || row < 0) {
            inst_copy(folderPath, dir, sizeof(folderPath));
        } else {
            join(folderPath, sizeof(folderPath), toolDir, fn_folder(row));
        }
        other_path(path, sizeof(path), folderPath, inf);
        source = fx_add(path, newHash);
        source->bytes = "new";
        source->size = 3;
        switch (scenario) {
        case 0:
            transactionOpen = ERROR_FILE_NOT_FOUND;
            break;
        case 1:
            transactionOpen = ERROR_ACCESS_DENIED;
            break;
        case 2:
            transactionQuery = ERROR_ACCESS_DENIED;
            break;
        case 3:
            transactionType = REG_DWORD;
            strcpy(stageName[stageCount++], inf);
            strcpy(stageData[0], "invalid");
            break;
        case 4:
            strcpy(stageName[stageCount++], inf);
            strcpy(stageData[0], "invalid");
            break;
        case 5:
            failSetupCopy = 1;
            CHECK(!stage_nt_route(row, path, inf) && copies == 1 && !inStore &&
                  stageCount == 1 && inst_starts(stageData[0], "pending "),
                  "failed SetupCopyOEMInf leaves the pending record");
            CHECK(strstr(output, "SetupCopyOEMInfA failed (error 0x00000005)") &&
                  strstr(output, "could not be staged (error 0x00000005)"),
                  "both staging messages retain the SetupCopyOEMInf error after logging");
            failSetupCopy = copies = 0;
            break;
        case 6:
            strcpy(stageName[stageCount++], inf);
            sprintf(stageData[0], "pending %s >oem1.inf", newHash);
            inStore = 2;
            break;
        }
        if (scenario >= 8) {
            char wrongHashReadback[sizeof(stageData[0])];

            sprintf(wrongHashReadback, "own %s oem1.inf", oldHash);
            stageReadback = scenario == 8 ? "invalid" : wrongHashReadback;
            CHECK(!stage_nt_route(row, path, inf) && copies == 1 && inStore == 2 &&
                  stageCount == 1 && inst_starts(stageData[0], "own "),
                  scenario == 8 ? "UAS rejects a malformed owned record on readback" :
                                  "UAS rejects a valid owned record with a different hash");
            CHECK(strstr(output, "rdcuas.inf: validate Staged readback (status 13)") &&
                  !strstr(output, "SetupCopyOEMInfA failed"),
                  "UAS identifies readback validation as the staging failure");
            stageReadback = NULL;
        } else if (scenario >= 1 && scenario <= 4) {
            CHECK(!stage_nt_route(row, path, inf) && !copies && !inStore,
                  "unreadable or invalid staging record prevents SetupCopyOEMInf");
            CHECK(strstr(output, scenario == 1 ? "read Staged, RegOpenKeyExA (status 5)" :
                                 scenario == 2 ? "read Staged, RegQueryValueExA (status 5)" :
                                 scenario == 3 ? "read Staged, RegQueryValueExA (status 13)" :
                                                 "validate Staged (status 13)") != NULL,
                  "staging diagnostic records the phase and status");
        } else {
            int expectedCopies = scenario == 6 ? 0 : 1;
            CHECK(stage_nt_route(row, path, inf) && copies == expectedCopies &&
                  inStore == 2 && stageCount == 1 && inst_starts(stageData[0], "own "),
                  "absent or recoverable staging record produces the verified owned OEM copy");
            CHECK(stage_nt_route(row, path, inf) && copies == expectedCopies,
                  "the completed OEM stage is reused");
        }
    }
}

static int restage_fixture_store(const char *oem, void *alt, const char *locale,
                                 char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, "oem1.inf"), "restage verifies the store by OEM basename");
    inst_copy(path, "C:\\STORE\\rdcuas.inf", cap);
    return inStore != 0 && !restageStoreUnread;
}

static int restage_fixture_remove(const char *oem, DWORD flags, void *reserved)
{
    (void)reserved;
    CHECK(restageRecords == 1 && inst_eq(oem, "oem1.inf") &&
          flags == INST_SUOI_FORCEDELETE, "the restage journal precedes removal");
    inStore = 0;
    return 1;
}

static void test_auto_restage(void)
{
#if HAVE_PINNED_UAS_RELEASE
    char *uasInf = pinnedUasRelease;
    const char *sysHash = pinnedUasSys;
    const char *catHash = pinnedUasCat;
#else
    static char uasInf[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                           "[SourceDisksFiles]\r\nrdcuas.sys=1\r\n"
                           "[Install.Services]\r\nAddService=rdcuas,2,Service\r\n";
    const char *sysHash = newHash, *catHash = newHash;
#endif
    static char oldInf[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                           "[Install.Services]\r\nAddService=rdcuas,2,Service\r\n";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcuas.sys";
    char infHash[65];
    int scenario;
    enum { TRAP, MATCH, FOREIGN_SERVICE, BAD_CAT, UNREAD_IMAGE, STORE_MATCH,
           OLDER_INF, FOREIGN_INF, PHANTOM, UNOWNED_REF, NO_RUN_TRAP,
           UNREAD_STAGE, UNKNOWN_UAS };

    inst_sha256((const unsigned char *)uasInf, strlen(uasInf), infHash);
    for (scenario = TRAP; scenario <= UNKNOWN_UAS; scenario++) {
        int trapped = scenario <= UNREAD_IMAGE || scenario == PHANTOM ||
                      scenario == UNOWNED_REF || scenario == NO_RUN_TRAP;
        reset(1);
        restageFixture = 1;
        envNow.Major = 6;
        instWindow = scenario % 2;
        instUnattended = !instWindow;
        envNow.Arch = INST_ARCH_AMD64;
        pkgFam = INST_FAM_NT64;
        strcpy(root, "C:\\PKG");
        api.StoreLocation = restage_fixture_store;
        api.UninstallOem = restage_fixture_remove;
        infText[INST_INF_UAS] = uasInf;
        strcpy(infRel[INST_INF_UAS], "rdcuas.inf");
        release_text("C:\\WIN\\INF\\oem1.inf",
                     scenario == FOREIGN_INF ?
                     "[Version]\r\nProvider=Another Vendor\r\n"
                     "[Install.Services]\r\nAddService=rdcuas,2,Service\r\n" :
                     trapped || scenario == STORE_MATCH ? uasInf : oldInf, infHash);
        release_text("C:\\PKG\\USBDRV\\uas\\nt-x64\\rdcuas.inf", uasInf, infHash);
        release_text("C:\\STORE\\rdcuas.inf", uasInf, infHash);
        release_text("C:\\LOCAL\\rdcuas.inf", uasInf, infHash);
        fx_add("C:\\PKG\\USBDRV\\uas\\nt-x64\\rdcuas.sys", sysHash);
        fx_add("C:\\PKG\\USBDRV\\uas\\nt-x64\\rdcuas.cat", catHash);
        fx_add("C:\\STORE\\rdcuas.sys", scenario == STORE_MATCH ? sysHash : oldHash);
        fx_add("C:\\STORE\\rdcuas.cat", catHash);
        fx_add("C:\\LOCAL\\rdcuas.sys", sysHash);
        fx_add("C:\\LOCAL\\rdcuas.cat", catHash);
        fx_add(live, scenario == MATCH ? sysHash : oldHash);
        uasInclude = 1;
        if (scenario != UNKNOWN_UAS) {
            strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
            strcpy(selectedImageHash, oldHash);
        }
        devCount = 1;
        devs[0].Inf = INST_INF_UAS;
        devs[0].Present = devs[0].InfPathState = 1;
        strcpy(devs[0].Id, "UAS DEVICE");
        strcpy(devs[0].Service, scenario == FOREIGN_SERVICE ? "usbstor" : "rdcuas");
        strcpy(devs[0].InfPath, "oem1.inf");
        if (scenario == UNREAD_IMAGE) {
            fx_file(live)->state = -1;
        }
        if (scenario == PHANTOM || scenario == UNOWNED_REF) {
            devCount = 2;
            devs[1] = devs[0];
            devs[1].Present = scenario == UNOWNED_REF;
            strcpy(devs[1].Service, "usbstor");
            strcpy(devs[1].Id, "OTHER DISK");
        }

        trap_scan();
        CHECK((strstr(output, "run INSTALL.BAT /restage") != NULL) == trapped,
              "Vista trap advice directs the user to explicit restage");
        CHECK((trapOem[INST_INF_UAS][0] != '\0') == trapped,
              "the same INF reports a trap only when store files differ");
        CHECK(!auto_restage_needed(INST_INF_UAS) && !restage_requested(INST_INF_UAS),
              "Vista normal Setup cannot request a store restage");
        if (trapped) {
            CHECK(stage_nt(1U << INST_INF_UAS) && infTrap[INST_INF_UAS] &&
                  !restageRecords && !copies,
                  "normal staging preserves the trap without removing the store copy");
        }
        if (scenario == TRAP || scenario == BAD_CAT) {
            opts.Restage = 1;
            infTrap[INST_INF_UAS] = 0;
            restageOk[INST_INF_UAS] = restage_movable(INST_INF_UAS);
            restageBadCat = scenario == BAD_CAT;
            CHECK(restageOk[INST_INF_UAS] &&
                  stage_nt(1U << INST_INF_UAS) == !restageBadCat &&
                  copies == 1 && restageRecords == 1 &&
                  restageWrites == !restageBadCat,
                  "explicit restage verifies all three signed UAS members");
        }

    }
}

static void test_windows_restage(void)
{
    static const struct {
        int Inf;
        int Major, Minor;
        const char *Service, *Image;
    } cases[] = {
        { INST_INF_XHCI, 6, 0, "rdcuxhci", "rdcuxhci.sys" },
        { INST_INF_XHCI, 6, 1, "rdcuxhci", "rdcuhlpr.sys" },
        { INST_INF_CM,   6, 1, "rdcucm",   "rdcucm.sys" },
        { INST_INF_CMF,  6, 2, "pci",      "rdcucm.sys" },
        { INST_INF_NET,  6, 1, "rdcunet",  "rdcunet.sys" },
        { INST_INF_NET, 10, 0, "rdcunet",  "rdcunet6.sys" }
    };
    static char inf[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n";
    char live[INST_PATH_CHARS], media[INST_PATH_CHARS];
    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int slot = cases[i].Inf;
        reset(1);
        envNow.Major = cases[i].Major;
        envNow.Minor = cases[i].Minor;
        versionedUas = 1;
        memset(pkgVersion, 0, sizeof(pkgVersion));
        infText[slot] = inf;
        strcpy(trapOem[slot], "oem5.inf");
        strcpy(devs[0].InfPath, trapOem[slot]);
        strcpy(devs[0].Service, cases[i].Service);
        strcpy(devs[0].Id, i == 0 ? "USB HUB" : "DEVICE");
        devs[0].Present = devs[0].InfPathState = devCount = 1;
        join(live, sizeof(live), "C:\\WIN\\System32\\Drivers", cases[i].Image);
        join(media, sizeof(media), pkgDir, cases[i].Image);
        fx_add(media, newHash);
        fx_add(live, oldHash);
        CHECK(!auto_restage_needed(slot), "Vista Windows driver or helper mismatches require explicit restage");
        if (i == 1) {
            hlprState = 2;
            CHECK(!auto_restage_needed(slot), "a helper marked for deletion cannot request restage");
            hlprState = 1;
        } else {
            versionedUas = 2;
            CHECK(!auto_restage_needed(slot), "a newer live driver cannot request restage");
            versionedUas = 1;
        }
        opts.Restage = 1;
        CHECK(restage_requested(slot), "explicit restage remains available");
        CHECK(restage_movable(slot), "a present owned store reference can move");
        devs[0].Present = 0;
        CHECK(!restage_movable(slot), "a phantom binding prevents store removal");
        devs[0].Present = 1;
        fx_add(live, newHash);
        CHECK(!auto_restage_needed(slot), "the matching Windows image needs no restage");
    }
}

static void test_restage_coverage(void)
{
    static char owned[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                          "[Install.Services]\r\nAddService=rdcuxhci,2,Service\r\n";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcuxhci.sys";
    static const char package[] = "C:\\PKG\\rdcuxhci.sys";
    static const char helper[] = "C:\\WIN\\System32\\Drivers\\rdcuhlpr.sys";
    static const char packageHelper[] = "C:\\PKG\\rdcuhlpr.sys";
    DEVREC *d = &devs[0];
    int major;

    for (major = 5; major <= 6; major++) {
        reset(1);
        envNow.Major = major;
        autoRestage[INST_INF_XHCI] = major == 6;
        groupStale[0] = hlprOwed = 1;
        haveCm = tbInclude = 1;
        d->Inf = INST_INF_XHCI;
        d->Present = d->InfPathState = d->Runs = devCount = 1;
        d->Action = INST_ACT_CURRENT;
        strcpy(d->Id, "XHCI DEVICE");
        strcpy(d->InfPath, "oem1.inf");
        strcpy(d->Service, "rdcuxhci");
        release_text("C:\\WIN\\INF\\oem1.inf", owned, oldHash);
        fx_add(live, oldHash);
        fx_add(package, newHash);
        fx_add(helper, oldHash);
        fx_add(packageHelper, newHash);
        CHECK(!restage_requested(INST_INF_XHCI), "normal Setup rejects a latched restage request");
        CHECK(!auto_restage_group_covered(0), "normal Setup rejects latched NT store coverage");
        opts.List = 1;
        CHECK(stale_plan(1) == 2 &&
              strstr(output, "rdcuxhci.sys: same version, other bytes") &&
              strstr(output, "rdcuhlpr.sys: same version, other bytes"),
              "XP and Vista both show ordinary stale-image replacements in /list");
        stale_files_nt();
        CHECK(!same_file(package, live) && !same_file(packageHelper, helper) &&
              !flagChanged, "/list leaves both installed images intact");
        opts.List = 0;
        stale_files_nt();
        CHECK(flagRestart && !strstr(output, "/restage") &&
              same_file(package, live) && same_file(packageHelper, helper),
              "XP and Vista replace eligible resident images without /restage");
    }
}

static void ehci_pending_pair(const char *from, const char *to)
{
    strcpy(ehciPending + ehciPendingSize, from);
    ehciPendingSize += (DWORD)strlen(from) + 1;
    strcpy(ehciPending + ehciPendingSize, to);
    ehciPendingSize += (DWORD)strlen(to) + 1;
}

static void test_ehci_image(void)
{
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcuehci.sys";
    static const char media[] = "C:\\PKG\\rdcuehci.sys";
    static const char inf[] = "C:\\PKG\\rdcuehci.inf";
    int nt;
    for (nt = 0; nt < 2; nt++) {
        reset(nt);
        envNow.Major = nt ? 5 : 4;
        versionedUas = residentFixture = 1;
        memset(pkgVersion, 0, sizeof(pkgVersion));
        devCount = 1;
        devs[0].Present = 1;
        strcpy(devs[0].Id, "EHCI DEVICE");
        strcpy(devs[0].Service, "rdcuehci");
        fx_add(live, newHash);
        fx_add(media, newHash);
        CHECK(!auto_restage_ehci(devs[0].Id, inf) && !flagRestart && !queue9x,
              "matching EHCI bytes leave the ordinary install path available");
        fx_add(live, oldHash);
        pkgVersion[0] = 1;
        CHECK(!auto_restage_ehci(devs[0].Id, inf) && !flagRestart,
              "a different EHCI FileVersion uses ordinary installation");
        pkgVersion[0] = 0;
        strcpy(devs[0].Service, "usbehci");
        CHECK(!auto_restage_ehci(devs[0].Id, inf) && !flagRestart,
              "a foreign EHCI service uses ordinary installation");
        strcpy(devs[0].Service, "rdcuehci");
        if (nt) {
            envNow.Major = 6;
            CHECK(!auto_restage_ehci(devs[0].Id, inf) && !flagRestart,
                  "Vista does not use the legacy EHCI image path");
            envNow.Major = 5;
        }
        queueNt = nt;
        CHECK(auto_restage_ehci(devs[0].Id, inf) && flagRestart && !flagFailed &&
              !same_file(live, media) &&
              same_file(nt ? queuedFrom : "C:\\WIN\\System32\\Drivers\\rdcuehci.IN$", media),
              "a same-version EHCI mismatch queues the exact package image");
        if (nt) {
            char from[INST_PATH_CHARS], to[INST_PATH_CHARS];

            sprintf(from, "\\??\\%s", queuedFrom);
            sprintf(to, "!\\??\\%s", live);
            ehci_pending_pair(from, to);
            flagChanged = flagRestart = 0;
            CHECK(auto_restage_ehci(devs[0].Id, inf) && ehciQueuedCount == 1 &&
                  flagRestart && !flagChanged && !flagFailed,
                  "an intact final NT queue entry is reused on a rerun");
            ehci_pending_pair("\\??\\C:\\OTHER.SYS", from);
            CHECK(auto_restage_ehci(devs[0].Id, inf) && ehciQueuedCount == 2,
                  "a queue that also touches the replacement source cannot be reused");
            ehciPendingSize = 0;
            ehci_pending_pair(from, to);
            sprintf(to, "\\??\\%s", live);
            ehci_pending_pair(to, "");
            CHECK(auto_restage_ehci(devs[0].Id, inf) && ehciQueuedCount == 3,
                  "a later operation on the live image invalidates queue reuse");
            ehciPendingSize = 0;
            flagRestart = queueNt = 0;
            CHECK(!auto_restage_ehci(devs[0].Id, inf) && flagRestart &&
                  same_file(live, media),
                  "an unlocked NT driver is replaced and requests restart");
        }
    }
}

static void test_shared_image_queue(void)
{
    static char midiPending[] =
        "[rename]\r\nC:\\WIN\\System32\\Drivers\\rdcumidi.sys="
        "C:\\WIN\\System32\\Drivers\\rdcumidi.IN$\r\n";
    static char conflict[] =
        "[rename]\r\nC:\\WIN\\System32\\Drivers\\rdcumidi.sys="
        "C:\\WIN\\System32\\Drivers\\rdcuehci.IN$\r\n";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcuehci.sys";
    static const char side[] = "C:\\WIN\\System32\\Drivers\\rdcuehci.IN$";
    static const char midiSide[] = "C:\\WIN\\System32\\Drivers\\rdcumidi.IN$";
    char what[80];
    int competing;

    for (competing = 0; competing <= 1; competing++) {
        reset(0);
        envNow.Major = 4;
        versionedUas = residentFixture = 1;
        memset(pkgVersion, 0, sizeof(pkgVersion));
        devCount = devs[0].Present = 1;
        strcpy(devs[0].Id, "EHCI DEVICE");
        strcpy(devs[0].Service, "rdcuehci");
        fx_add(live, oldHash);
        fx_add(midiSide, newHash);
        fx_add("C:\\PKG\\rdcuehci.sys", newHash);
        release_text(wininitIni, competing ? conflict : midiPending, oldHash);
        CHECK(auto_restage_ehci(devs[0].Id, "C:\\PKG\\rdcuehci.inf") &&
              flagRestart == !competing && flagFailed == competing &&
              queue9x == !competing && file_state(side) == !competing &&
              same_file(midiSide, "C:\\PKG\\rdcuehci.sys"),
              "EHCI preserves a function-driver queue and refuses a shared side file");
        CHECK(fn_apply_pending_9x("C:\\WIN", what, sizeof(what)) == 1 &&
              inst_eq(what, "rdcumidi.sys"),
              "a queued or competing function-driver rename holds withdrawal");
    }
}

static void test_ehci_callers(void)
{
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcuehci.sys";
    static const char media[] = "C:\\PKG\\rdcuehci.sys";
    static char wininitExact[] =
        "[rename]\r\nC:\\WIN\\System32\\Drivers\\rdcuehci.sys="
        "C:\\WIN\\System32\\Drivers\\rdcuehci.IN$\r\n";
    static char wininitConflict[] =
        "[rename]\r\nC:\\WIN\\System32\\Drivers\\rdcuehci.sys=C:\\OTHER.SYS\r\n";
    enum { QUEUE, LOCK_FAIL, EQUAL, PENDING, UNREAD, CONFLICT_EQUAL,
           UNREAD_ENTRY, CONFLICT_DIFF };
    int nt, scenario;

    for (nt = 0; nt < 2; nt++) {
        for (scenario = QUEUE; scenario <= (nt ? EQUAL : CONFLICT_DIFF); scenario++) {
            int helper = scenario == EQUAL || scenario == UNREAD;
            int fails = scenario == LOCK_FAIL || scenario == CONFLICT_DIFF ||
                        scenario == CONFLICT_EQUAL || scenario == UNREAD_ENTRY;
            reset(nt);
            envNow.Major = nt ? 5 : 4;
            versionedUas = residentFixture = 1;
            memset(pkgVersion, 0, sizeof(pkgVersion));
            stkCount = devCount = 1;
            memset(stkCtrl, 0, sizeof(stkCtrl));
            stkCtrl[0].Type = STK_T_EHCI;
            stkCtrl[0].Owner = STK_O_OURS;
            stkCtrl[0].State = STK_S_SERVED;
            devs[0].Present = 1;
            strcpy(devs[0].Id, "EHCI DEVICE");
            strcpy(devs[0].Driver, "DRIVER KEY");
            strcpy(devs[0].Service, "rdcuehci");
            strcpy(stkId[0], devs[0].Id);
            fx_add(live, scenario == EQUAL || scenario == CONFLICT_EQUAL ||
                         scenario == UNREAD_ENTRY ? newHash : oldHash);
            fx_add(media, newHash);
            if (nt) {
                char line[120];

                queueNt = stkRead = stkEhci.Offered = stkActs[STK_T_EHCI] = 1;
                ehciRestagePlanned = ehci_restage_plan();
                inst_eng_stk_ehci_line(1, line, sizeof(line));
                CHECK((strstr(line, "replaces rdcuehci.sys") != NULL) ==
                      (scenario != EQUAL),
                      "NT confirm plan and Summary describe a verified EHCI mismatch");
                if (scenario == QUEUE) {
                    CHECK(plan_still_holds(1), "the confirmed EHCI replacement still holds");
                    fx_add(live, newHash);
                    CHECK(!plan_still_holds(1) && flagSteps,
                          "the confirmed plan stops if the EHCI mismatch disappears while waiting");
                    fx_add(live, oldHash);
                }
                if (scenario != 0) {
                    fx_add("C:\\WIN\\System32\\drivers\\usbd.sys", newHash);
                }
                CHECK(ehci_run_nt() == 1 &&
                      strstr(output, "after install:") &&
                      (strstr(output, "Windows did not copy usbd.sys") != NULL) ==
                      (scenario == 0) && flagFailed == (scenario == 0),
                      "NT checks usbd.sys after a queued replacement and ordinary install");
                CHECK(ehciInstalls == (scenario == 2) &&
                      flagRestart == (scenario != 2),
                      "a handled NT image skips only the ordinary device install");
            } else {
                if (scenario == PENDING) {
                    release_text(wininitIni, wininitExact, oldHash);
                    fx_add("C:\\WIN\\System32\\Drivers\\rdcuehci.IN$", newHash);
                } else if (scenario == UNREAD) {
                    fx_file(media)->state = -1;
                } else if (scenario == CONFLICT_EQUAL || scenario == CONFLICT_DIFF) {
                    release_text(wininitIni, wininitConflict, oldHash);
                } else if (scenario == UNREAD_ENTRY) {
                    fx_add(wininitIni, oldHash)->state = -1;
                }
                if (scenario == LOCK_FAIL) {
                    ehciLockFailed = 1;
                    helperState = -1;
                    stkCount = devCount = 2;
                    stkCtrl[1] = stkCtrl[0];
                    devs[1].Present = 1;
                    strcpy(devs[1].Id, "SECOND EHCI DEVICE");
                    strcpy(stkId[1], devs[1].Id);
                }
                ehci_run_9x();
                CHECK((strstr(output, "Installing the RDC EHCI driver") != NULL) ==
                      helper && ehciInstalls == helper,
                      "9x prints install progress only when the ordinary helper is used");
                CHECK(flagChanged == (helper || scenario == QUEUE) &&
                      flagRestart == !fails && flagFailed == fails &&
                      queue9x == (scenario == QUEUE) &&
                      strstr(output, helper ? "done, restart needed." :
                                     fails ? "could not be replaced." :
                                             "at the next start."),
                      "9x reports the result of the path that handled the controller");
            }
        }
    }
}

static char refreshOld[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n; old\r\n";
static char refreshNew[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n; new\r\n";
static char refreshForeign[] = "[Version]\r\nProvider=\"Microsoft\"\r\n";
static const char refreshOem[] = "C:\\WIN\\INF\\oem41.inf";

static void refresh_text(const char *path, char *text)
{
    char hash[65];

    inst_sha256((const unsigned char *)text, strlen(text), hash);
    release_text(path, text, hash);
}

static void refresh_dev(int index, const char *binding, int present)
{
    DEVREC *d = &devs[index - 1];

    memset(d, 0, sizeof(*d));
    sprintf(d->Id, "%d", index);
    d->Present = present;
    d->InfPathState = 1;
    strcpy(d->InfPath, binding);
    refreshBinding[index] = binding;
    devCount = index;
}

static void refresh_end(void)
{
    refreshActive = refreshCancel = refreshHelperLost = refreshNoReadback = 0;
    legacyRefresh = legacyBinds = legacyUnstages = 0;
    refreshToken = NULL;
    refreshProofReads = 0;
    refreshStoreOld = 0;
}

static void refresh_reset(int nt)
{
    int i;
    reset(nt);
    refresh_end();
    refreshActive = 1;
    for (i = 0; i < 6; i++) {
        refreshBinding[i] = NULL;
    }
    memset(refreshPending, 0, sizeof(refreshPending));
    refreshOriginal = refreshCache = NULL;
    refreshFail9x = 0;
    refreshCalls = refreshBuilt = refreshSelected = refreshReleased = 0;
    refreshReboot = refreshFail = refreshMoved = refreshName = 0;
    refreshLostOwner = 0;
    helperRan = helperState = 0;
}

static int refresh_store(const char *oem, void *alt, const char *locale,
                         char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    if (refreshStoreOld && inst_eq(oem, "oem11.inf")) {
        join(path, cap, "C:\\PREV", refreshOriginal);
        return 1;
    }
    if (!inst_eq(oem, "oem41.inf")) {
        return 0;
    }
    join(path, cap, "C:\\STORE", refreshOriginal);
    return 1;
}

static int refresh_copy_oem(const char *p, const char *media, DWORD a, DWORD b,
                            char *dest, DWORD cap, DWORD *needed, char **component)
{
    (void)media; (void)a; (void)b; (void)needed;
    CHECK(stageCount == 1 && inst_starts(stageData[0], "pending "),
          "INF-only staging uses the existing transaction intent");
    copies++;
    inst_copy(dest, "oem41.inf", cap);
    *component = dest;
    if (refreshMoved) {
        refreshBinding[1] = "usbser.inf";
    }
    return CopyFileA(p, refreshOem, 0);
}

static void test_inf_only_nt(void)
{
    FNCTX record;
    char proposed[INST_PATH_CHARS], store[INST_PATH_CHARS];
    int row, scenario;

    for (row = 0; row < INST_FN_COUNT; row++) {
        if (!(row < INST_CLS_COUNT && instCls[row].Nt) && row != INST_FN_MFR) {
            continue;
        }
        for (scenario = 0; scenario < 18; scenario++) {
            refresh_reset(1);
            envNow.Major = scenario == 5 || scenario == 7 ? 6 : 5;
            envNow.Minor = row == INST_FN_MFR ? 0 : 1;
            if (row == INST_FN_MFR && envNow.Major >= 6) {
                continue;
            }
            refreshOriginal = inf_only_name(row);
            join(proposed, sizeof(proposed), "C:\\RDC\\CLASS", refreshOriginal);
            refresh_dev(1, scenario == 7 ? "C:\\WIN\\INF\\oem11.inf" : "oem11.inf", 1);
            refresh_dev(2, "oem12.inf", 1);
            refresh_dev(3, "oem13.inf", 1);
            refresh_dev(4, "usbser.inf", 1);
            refresh_dev(5, "oem11.inf", 0);
            refresh_text(proposed, refreshNew);
            refresh_text("C:\\WIN\\INF\\oem11.inf", refreshOld);
            refresh_text("C:\\WIN\\INF\\oem12.inf", refreshNew);
            refresh_text("C:\\WIN\\INF\\oem13.inf", refreshForeign);
            refresh_text("C:\\WIN\\INF\\usbser.inf", refreshOld);
            refreshName = scenario != 10;

            txFixture = 1;
            installDir = toolDir;
            installDirStatus = ERROR_SUCCESS;
            memset(&record, 0, sizeof(record));
            record.Mode = 'C';
            strcpy(record.Token, "01234567");
            strcpy(record.Path, proposed);
            CHECK(other_hash(proposed, record.Hash) == 1, "fixture has selected INF bytes");
            fn_encode(&record, selection);
            api.GetDiParams = refresh_get_di;
            api.CallCi = refresh_call_ci;
            s98dev.SetDi = refresh_set_di;
            s98dev.Build = refresh_build;
            s98dev.Destroy = refresh_release;
            s98dev.GetSelW = refresh_get_selected;
            s98dev.DiInstall = refresh_di_install;
            api.CopyOem = refresh_copy_oem;
            api.StoreLocation = refresh_store;
            api.UninstallOem = NULL;
            refreshReboot = scenario == 1 || scenario == 15;
            refreshFail = scenario == 2 || scenario == 16;
            refreshMoved = scenario == 3;
            refreshLostOwner = scenario == 8;
            refreshNoReadback = scenario == 9;
            if (scenario == 10) {
                char old[65];

                stagedRow = row;
                stageCount = 1;
                transactionOpen = ERROR_SUCCESS;
                strcpy(stageName[0], refreshOriginal);
                CHECK(other_hash("C:\\WIN\\INF\\oem11.inf", old) == 1,
                      "hash the previous installer-owned INF");
                sprintf(stageData[0], "own %s oem11.inf", old);
            }
            if (scenario == 11 || scenario == 12) {
                static char older[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
                                      "DriverVer=01/01/2000,0.1.0.0\r\n";
                static char newer[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
                                      "DriverVer=01/01/2000,0.1.1.0\r\n";

                refresh_text(proposed, older);
                refresh_text("C:\\WIN\\INF\\oem11.inf", scenario == 11 ? newer : refreshOld);
                refresh_text("C:\\WIN\\INF\\oem12.inf", older);
                CHECK(other_hash(proposed, record.Hash) == 1, "record the selected version");
                fn_encode(&record, selection);
            }
            if (scenario == 4) {
                opts.List = 1;
            }
            if (envNow.Major >= 6) {
                join(store, sizeof(store), "C:\\STORE", refreshOriginal);
                refresh_text(store, scenario == 5 ? refreshOld : refreshNew);
            }
            if (scenario == 6) {
                refreshOriginal = "different.inf";
            }
            record.Row = row;
            if (scenario == 17) {
                fx_file("C:\\WIN\\INF\\oem11.inf")->state = -1;
                fn_notify_io(&record);
                CHECK(flagSteps && !refreshCalls && !copies,
                      "NT reports an unreadable binding instead of silently skipping it");
                continue;
            }
            if (scenario >= 13) {
                char digest[65];

                devCount = 1;
                devs[0].Present = scenario != 14;
                stagedRow = row;
                stageCount = 1;
                transactionOpen = ERROR_SUCCESS;
                strcpy(stageName[0], refreshOriginal);
                CHECK(other_hash("C:\\WIN\\INF\\oem11.inf", digest) == 1,
                      "hash the old staged INF");
                sprintf(stageData[0], "own %s oem11.inf", digest);
                refresh_text(refreshOem, refreshNew);
                api.UninstallOem = store_remove;
                inf_only_refresh_nt(row, proposed, "oem41.inf");
                fn_notify_io(&record);
                CHECK(refreshCalls == (scenario == 14 ? 0U : 2U) &&
                      stageCount == (scenario != 13) && flagSteps == (scenario == 16) &&
                      flagRestart == (scenario == 15),
                      "retirement preserves absent, failed and restart-dependent bindings");
                if (scenario != 13) {
                    strcpy(devs[0].InfPath, "oem41.inf");
                    flagSteps = 0;
                    CHECK(fn_retire_versions(&record) && !stageCount && !flagSteps,
                          "an older OEM copy retires once its last reference is gone");
                }
                continue;
            }
            if (scenario == 10) {
                CHECK(inf_only_owned(row, "C:\\WIN\\INF\\oem11.inf"),
                      "an installer-owned OEM receipt proves the family without original-name metadata");
                CHECK(!inf_only_owned(row, "C:\\WIN\\INF\\usbser.inf"),
                      "the recorded OEM name must match even with identical bytes");
                stageData[0][4] = stageData[0][4] == 'a' ? 'b' : 'a';
                CHECK(!inf_only_owned(row, "C:\\WIN\\INF\\oem11.inf"),
                      "the recorded hash must match the live copy");
                continue;
            }
            if (scenario == 8) {
                stepsCapture = 1;
            }
            if (opts.List) {
                inf_only_refresh_nt(row, proposed, NULL);
            } else {
                fn_notify_io(&record);
            }
            stepsCapture = 0;
            if (scenario < 3 || scenario == 7 || scenario == 9 || scenario == 12) {
                CHECK(refreshBuilt == 1 && refreshReleased == 1,
                      "the per-device compatible list is destroyed");
                CHECK(copies == 1 && refreshCalls == 2,
                      "only the present changed owned OEM binding is reinstalled");
                CHECK(flagRestart == (scenario == 1) && flagSteps == (scenario == 2 || scenario == 9),
                      "NT refresh propagates restart and failure");
                if (scenario == 9) {
                    CHECK(flagSteps && refreshCalls == 2 && inst_eq(refreshBinding[1], "oem11.inf"),
                          "NT requires successful post-install binding readback");
                }
                if (scenario == 0) {
                    CHECK(refreshProofReads != 0, "check original-name metadata from SetupAPI");
                    refreshCalls = 0;
                    inf_only_refresh_nt(row, proposed, NULL);
                    CHECK(copies == 1 && !refreshCalls, "the current INF is not installed again");
                }
            } else if (scenario == 8) {
                CHECK(copies == 1 && refreshBuilt == 1 && refreshReleased == 1 &&
                      !refreshCalls && !flagSteps && strstr(stepsText, "SetupAPI error") == NULL,
                      "NT refresh rechecks INF ownership after selecting the new driver");
            } else if (scenario == 11) {
                CHECK(!refreshCalls && !copies && !flagSteps, "keep an explicitly newer bound INF");
            } else {
                CHECK(!refreshCalls && copies == (scenario == 3 || scenario == 5),
                      "NT skips a moved binding, preview, store mismatch or another RDC INF");
            }
        }
    }
    refreshOriginal = NULL;
    api.StoreLocation = NULL;
    refresh_end();
}

static void test_inf_only_9x(void)
{
    char local[INST_PATH_CHARS], other[INST_PATH_CHARS], name[64];
    char list[INST_PATH_CHARS], listText[INST_PATH_CHARS];
    int row, scenario;

    for (row = 0; row < INST_FN_COUNT; row++) {
        if (!(row < INST_CLS_COUNT && !instCls[row].Nt) && row != INST_FN_REALTEK) {
            continue;
        }
        for (scenario = 0; scenario < 15; scenario++) {
            refresh_reset(0);
            envNow.Minor = row == 0 || row == INST_FN_REALTEK ? 10 : 90;
            fnChoice.Tick[row] = scenario != 4;
            join(local, sizeof(local), "C:\\LOCAL", inf_only_name(row));
            sprintf(name, "Retro Driver Consortium%s", inf_only_name(row));
            join(other, sizeof(other), "C:\\WIN\\INF\\OTHER", name);
            refresh_dev(1, name, 1);
            refresh_dev(2, name, 1);
            refresh_dev(3, "usbprint.inf", 1);
            refresh_dev(4, name, 0);
            refresh_text(other, scenario == 3 ? refreshNew :
                                scenario == 5 ? refreshForeign : refreshOld);
            refresh_text(local, refreshNew);
            CHECK(pkg_path(inf_only_name(row), local, sizeof(local)), "9x fixture has media");
            refresh_text(local, scenario == 6 ? refreshOld : refreshNew);
            join(local, sizeof(local), "C:\\LOCAL", inf_only_name(row));

            if (row != INST_FN_REALTEK && scenario != 7) {
                join(list, sizeof(list), srcDir, INST_FLAT_LIST);
                sprintf(listText, "%s\r\n", fn_9x_offer(row));
                refresh_text(list, listText);
            } else if (row == INST_FN_REALTEK && scenario == 7) {
                continue;
            }
            refreshCache = other;
            refreshReboot = scenario == 1;
            refreshFail9x = scenario == 2 ? 4 : 0;
            refreshNoReadback = scenario == 11;
            refreshCancel = scenario == 8;
            refreshHelperLost = scenario == 9;
            if (scenario == 10) {
                strcpy(refreshPending[1], name);
                strcpy(refreshPending[3], name);
                strcpy(refreshPending[4], name);
                strcpy(refreshPending[5], name);
                refresh_text(other, refreshNew);
            }
            if (scenario == 13) {
                strcpy(refreshPending[1], name);
                refreshBinding[1] = NULL;
                CHECK(inf_only_pending_values(row, INF_REFRESH_PRUNE) && refreshPending[1][0],
                      "a devnode left without a driver keeps its retry receipt");
                continue;
            }
            if (scenario == 14) {
                static char newer[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                                      "DriverVer = 01/01/2001,0.1.1.0\r\n";
                static char older[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                                      "DriverVer = 01/01/2000,0.1.0.0\r\n";

                refresh_text(other, newer);
                refresh_text(local, older);
                inf_only_refresh_9x(row, local);
                CHECK(!refreshCalls && strcmp(fx_file(other)->bytes, newer) == 0 && !flagSteps,
                      "9x keeps an owned binding with a newer DriverVer");
                continue;
            }
            if (scenario == 12) {
                FNCTX current;

                memset(&current, 0, sizeof(current));
                current.Row = row;
                strcpy(refreshPending[2], name);
                journalOpen = ERROR_SUCCESS;
                journalValues = 1;
                inf_only_sweep_9x(row);
                CHECK(strstr(output, "removed.") == NULL && !fnRemoved && refreshPending[2][0],
                      "a selected 9x retry journal does not trigger legacy withdrawal");
                fnChoice.Tick[row] = 0;
                journalOpen = ERROR_ACCESS_DENIED;
                CHECK(!fn_remove_io(&current) && refreshPending[2][0],
                      "failed withdrawal keeps 9x retry evidence");
                journalOpen = ERROR_FILE_NOT_FOUND;
                CHECK(fn_remove_io(&current) && !refreshPending[2][0],
                      "successful withdrawal clears 9x retry evidence");
                continue;
            }
            inf_only_refresh_9x(row, local);
            if (scenario == 11) {
                CHECK(refreshCalls == 6 && flagSteps && refreshPending[1][0] &&
                      refreshPending[2][0], "9x requires binding readback before clearing retry evidence");
            } else if (scenario == 8 || scenario == 9) {
                CHECK(refreshCalls == 2 && flagSteps && refreshPending[2][0],
                      "9x reports recorded work left when helper processing stops");
            } else if (scenario == 10) {
                CHECK(refreshCalls == 2 && !refreshPending[1][0] && !refreshPending[3][0] &&
                      refreshPending[4][0] && !refreshPending[5][0],
                      "9x discards removed and replaced bindings and keeps disconnected instances");
                CHECK(inf_only_clear_9x(row) && refreshPending[4][0],
                      "legacy cleanup keeps pending work for an enabled 9x row");
                fnChoice.Tick[row] = 0;
                CHECK(inf_only_clear_9x(row) && !refreshPending[4][0],
                      "9x deselection clears pending entries");
            } else if (scenario < 3) {
                CHECK(refreshCalls == 6, "both current devnodes sharing the changed 9x copy are tried");
                CHECK(flagRestart == (scenario == 1) && flagSteps == (scenario == 2),
                      "9x refresh propagates restart and failure");
                if (scenario == 1) {
                    CHECK(refreshPending[1][0] && refreshPending[2][0],
                          "9x keeps pending receipts until a refresh completes without restart");
                    refreshReboot = 0;
                    inf_only_refresh_9x(row, local);
                    CHECK(!refreshPending[1][0] && !refreshPending[2][0],
                          "a verified retry clears restart receipts");
                }
                if (scenario == 2) {
                    refreshCalls = refreshFail9x = 0;
                    flagSteps = 0;
                    inf_only_refresh_9x(row, local);
                    CHECK(refreshCalls == 4 && !flagSteps && !refreshPending[2][0],
                          "9x retries the failed instance after the shared INF changes");
                }
            } else {
                CHECK(!refreshCalls, "9x skips an identical, unselected or unverified INF");
            }
        }
    }
    refresh_end();
}

static void test_inf_only_legacy(void)
{
    char path[INST_PATH_CHARS];
    char hash[65], token[9];
    int row = 3;
    const char *name = instCls[row].Inf;

    refresh_reset(1);
    envNow.Major = 5;
    legacyRefresh = 1;
    stagedRow = row;
    join(path, sizeof(path), "C:\\RDC\\CLASS", name);
    refresh_text(path, refreshNew);
    CHECK(other_hash(path, hash) == 1, "hash the legacy CLASS media");
    inst_copy(token, hash, sizeof(token));
    refreshToken = token;
    api.CopyOem = refresh_copy_oem;
    api.UpdateDriver = fixture_update_driver;
    refresh_dev(1, "oem11.inf", 0);
    CHECK(cls_stage_one(name, 1, instCls[row].Ids, 1, "oem11.inf") &&
          !legacyUnstages && !flagSteps,
          "legacy CLASS retains a copy referenced by an absent device without a step");
    devCount = 0;
    CHECK(cls_stage_one(name, 1, instCls[row].Ids, 1, "oem11.inf"),
          "legacy CLASS upgrade is staged in the transaction journal");
    CHECK(cls_stage_one(name, 1, instCls[row].Ids, 0, ""),
          "legacy CLASS retry reuses the transaction after the old receipt is gone");
    CHECK(copies == 1 && stageCount == 1 && legacyUnstages == 1 && legacyBinds == 3,
          "legacy CLASS retry has one owning receipt and stages only once");
    refresh_end();
}

static void test_inf_only_retirement(void)
{
    FNCTX current;
    char backup[INST_PATH_CHARS] = "C:\\RDC\\CLASS\\unused.bak";
    int row = 5;

    refresh_reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    txFixture = 1;
    installDir = toolDir;
    installDirStatus = ERROR_SUCCESS;
    stagedRow = row;
    stageCount = 1;
    transactionOpen = ERROR_SUCCESS;
    strcpy(stageName[0], instCls[row].Inf);
    sprintf(stageData[0], "own %s oem11.inf", oldHash);
    memset(&current, 0, sizeof(current));
    current.Mode = 'C';
    current.Row = row;
    strcpy(current.Token, "00000000");
    strcpy(current.Hash, oldHash);
    join(current.Path, sizeof(current.Path), "C:\\RDC\\CLASS", instCls[row].Inf);

    CHECK(fn_unstage_versions(row, &current) && stageCount == 1,
          "retirement keeps the matching copy-only NT receipt");
    strcpy(current.Token, "12345678");
    strcpy(current.Hash, newHash);
    CHECK(fn_finish(&current, backup, "commit") && stageCount == 1,
          "commit keeps previous INF receipts until refresh");
    CHECK(fn_finish(&current, backup, "recover") && stageCount == 1,
          "recovery without notification retains previous INF receipts");
    fn_notify_io(&current);
    CHECK(stageCount == 0, "notify retires previous INF receipts after refresh");
    fnReady = 0;
    stageCount = 1;
    cls_stage();
    CHECK(stageCount == 0, "legacy deselection retires its transaction receipt");
    refresh_end();
}

static void test_inf_only_original(void)
{
    char store[INST_PATH_CHARS];
    int row = 5;

    refresh_reset(1);
    envNow.Major = 6;
    refreshStoreOld = 1;
    refreshOriginal = instCls[row].Inf;
    api.StoreLocation = refresh_store;
    join(store, sizeof(store), "C:\\PREV", refreshOriginal);
    refresh_text(store, refreshOld);
    refresh_text("C:\\WIN\\INF\\oem11.inf", refreshOld);
    CHECK(inf_only_owned(row, "C:\\WIN\\INF\\oem11.inf"),
          "equal Driver Store bytes and original name identify the bound INF");
    refresh_text(store, refreshNew);
    CHECK(!inf_only_owned(row, "C:\\WIN\\INF\\oem11.inf"),
          "Driver Store metadata does not prove an OEM copy with other bytes");
    api.StoreLocation = NULL;
    refresh_end();
}

static void test_inf_only_prior(void)
{
    static const struct { const char *Name; const char *Text; } prior[] = {
#include "prior_refresh_infs.h"
        { NULL, NULL }
    };
    int i;

    if (prior[0].Name == NULL) {
        puts("SKIP previous INF digests: no function-driver checkout.");
    }
    for (i = 0; prior[i].Name != NULL; i++) {
        CHECK(inf_only_prior(prior[i].Name, prior[i].Text, (DWORD)strlen(prior[i].Text)),
              "pinned release-1 INF bytes prove the owned family");
        CHECK(!inf_only_prior(prior[i].Name, prior[i].Text, (DWORD)strlen(prior[i].Text) - 1),
              "a changed release-1 INF does not pass the digest check");
    }
}

int main(void)
{
    INST_STAGE_LINE line;
    int nt, made;
    RdcuHostNoDialogs();
    inst_sha256((const unsigned char *)"new", 3, newHash);
    inst_sha256((const unsigned char *)"old", 3, oldHash);
    test_auto_restage();
    test_windows_restage();
    test_restage_coverage();
    test_ehci_image();
    test_ehci_callers();
    test_shared_image_queue();
    test_inf_only_prior();
    test_inf_only_original();
    test_inf_only_retirement();
    test_inf_only_legacy();
    test_inf_only_nt();
    test_inf_only_9x();
    test_nt_staging_row(INST_FN_UAS, "rdcuas.inf");
    test_nt_staging_row(INST_FN_MFR, instMfr[0].Inf);
    test_nt_staging_row(-1, rel);
    for (nt = 0; nt < INST_CLS_COUNT; nt++) {
        if (instCls[nt].Nt) {
            test_nt_staging_row(nt, instCls[nt].Inf);
        }
    }
    test_function_plan();
    test_function_routes();
    test_release_offers();
    test_release_gamepad_recovery();
    test_release_install();
    test_release_reuse();
    test_release_hash_failure();
    test_release_withdrawal();
    test_release_media_bounds();
    test_release_upgrade();
    test_fd_trust();
    test_fd_trust_bound();
    test_fd_trust_without_journal();
    test_fd_trust_release_evidence();
    test_fd_trust_partial_uninstall();
    test_gamepad_live_image();
    test_function_image_nt();
    test_release_image_preview();
    test_video_image_reuse();
    test_release_image_older_binding();
    test_function_image_9x();
    test_unverified_printer_monitor();
    test_storage_image_restart();
    test_storage_front_preflight();
    test_release_uninstall();
    test_release_9x_choices();
    test_offer_9x();
    test_video_and_audio_copy();
    test_offer_journal();
    test_max_journal_path();
    test_wizard_copy_source();
    test_wizard_short_source();
    test_offer_current();
    test_nt_allclass_gate();
    test_select_all();
    test_audio_systems();
    test_audio_offer();
    test_audio_rollback();
    test_audio_shared_oem();
    test_audio_migrate_stage(0);
    test_audio_migrate_stage(1);
    test_install_result();
    test_uas_package_and_choice();
    test_pinned_uas_package();
    test_uas_group_verdict();
    test_uas_install_row();
    test_uas_repeat_preview();
    test_uas_withdrawal();
    test_uas_install_after_deferred_withdrawal();
    test_me_uas_untick();
    test_me_uas_pending_delete();
    test_me_uas_list_intent();
    test_me_uas_withdrawal_edges();
    test_phantom_uas_stage();
    test_nt50_store_fallback();
    test_class_store_refusal();
    test_staged_uas_without_selection();
    test_fn_remove_all();
    test_own_remove_after_class_failure();
    test_nt_uninstall_continues();
    test_resident_preview();
    test_kept_storage_recovery();
    test_unchanged_storage();
    test_uas_replacement();
    test_recovery_outcome();
    test_move_retirement();
    test_choice_repairs();
    for (nt = 0; nt <= 1; nt++) {
        reset(nt);
        publication(nt);
        CHECK(!other_9x_keeps(INST_SET_EXT, chip), "projection excludes cleared selection");
        other_run();
        CHECK_EQ(stageCount, 1, "run withdraws the unticked publication");
        CHECK(!completed[0] && completed[1], "only withdrawn selection is cleared");
        CHECK(!file_state(dst) && file_state(keepDst), "only unticked copies are removed");
        if (nt) {
            CHECK_EQ(inStore, 0, "owned INF is removed from the store");
        } else {
            CHECK(strstr(devicePath, folder) == NULL, "unticked path is withdrawn");
            CHECK(strstr(devicePath, keepFolder) != NULL, "selected path is retained");
        }
        reset(nt);
        publication(nt);
        oth[INST_SET_EXT].Include = pkgs[1].Tick = pkgs[1].Wanted = 0;
        other_run();
        CHECK_EQ(stageCount, 0, "withdrawal also runs when all boxes are clear");
    }
    selection_seed_cases();
    for (nt = 0; nt <= 1; nt++) {
        OTHFILE file;
        INST_STAGE_LINE stage;
        OTHSET *o = &oth[INST_SET_EXT];

        reset(nt);
        publication(nt);
        pkgs[0].Tick = 1;
        pkgs[0].Wanted = pkgs[1].Wanted = 1;
        if (nt) {
            pkgs[1].Tick = 0;
            oth[INST_SET_EXT].EarlierUnknown = 1;
            other_block();
        } else {
            /* Only the sibling was published before this run. */
            strcpy(stageName[0], keepFolder);
            sprintf(devicePath, "C:\\WIN\\INF;%s", keepFolder);
            stageCount = 1;
            completed[0] = 0;
            pkgs[0].Tick = pkgs[0].Wanted = 0;
            fitLimited = 1;
            CHECK(inst_eng_other_pkg_tick(INST_SET_EXT, 0, 1),
                  "the new package is selected in the window");
            other_block(); /* The final directory can be read again before the run. */
            CHECK(!pkgs[1].Tick && pkgs[1].Unfit[0],
                  "earlier candidate leaves no room for this package to stage");
            CHECK(ext_copy_file(&oth[INST_SET_EXT], "serial/sibling/manual.sys"),
                  "the selected package still supplies files for manual setup");
            CHECK(other_9x_keeps(INST_SET_EXT, sibling),
                  "projection reserves the installed package when its new folder cannot fit");
            memset(&file, 0, sizeof(file));
            memset(&stage, 0, sizeof(stage));
            strcpy(file.Rel, rel);
            strcpy(file.Hash, oldHash);
            strcpy(stage.Inf, rel);
            stage.Stage = stage.Systems = 1;
            o->Files = &file;
            o->Count = 1;
            o->Stage = &stage;
            o->StageCount = 1;
            pkgs[0].Infs = 1;
        }
        other_run();
        CHECK(completed[1] == 1 && file_state(keepDst),
              "a staging restriction keeps the installed package and choice");
        CHECK(nt || strstr(devicePath, keepFolder) != NULL,
              "the installed package keeps its DevicePath entry");
        if (!nt) {
            CHECK(staged9x == 1 && inst_eq(stagedFolder, folder) &&
                  o->StagedNow == 1 && pkgs[0].Staged == 1 && !pkgs[1].Staged,
                  "the newly selected package stages while the unfit sibling stays put");
            fitLimited = 0;
            other_block();
            CHECK(pkgs[1].Tick && !pkgs[1].Blocked, "a shorter path restores staging");
            inst_eng_other_pkg_tick(INST_SET_EXT, 1, 0);
            other_run();
            CHECK(!completed[1] && !file_state(keepDst), "an explicit untick still withdraws");
        }
    }
    reset(1);
    publication(1);
    set_store_device(1);
    other_run();
    CHECK(stageCount == 2 && completed[0] == 2 && file_state(dst) && flagSteps,
          "an in-use INF keeps ownership and withdraw intent, with its dependencies");
    devCount = 0;
    other_run();
    CHECK(stageCount == 1 && !completed[0] && !file_state(dst),
          "a following run completes the pending withdrawal");
    reset(1);
    oth[INST_SET_EXT].State = INST_OTHER_ABSENT;
    oth[INST_SET_EXT].Include = 0;
    opts.ChoiceCount = 1; opts.Choice[0].Tier = INST_TIER_EXT;
    other_run();
    CHECK_EQ(withdrawAll, 1, "/noext withdraws an earlier set even from a lean download");

    reset(1);
    CHECK(other_copy_file(INST_SET_EXT, &oth[INST_SET_EXT], dir, "fixture.rec", dst,
                          rel, newHash, "12345678", "new", 3, &made) && made &&
          inst_eq(fx_file(dst)->sha, newHash), "replacement publishes verified new bytes");
    reset(1);
    badCopy = 1;
    CHECK(!other_copy_file(INST_SET_EXT, &oth[INST_SET_EXT], dir, "fixture.rec", dst,
                           rel, newHash, "12345678", "new", 3, &made) &&
          inst_eq(fx_file(dst)->sha, oldHash), "failed publish preserves the old bytes");
    reset(1);
    publication(1);
    set_store_device(1);
    CHECK(!other_copy_file(INST_SET_EXT, &oth[INST_SET_EXT], dir, "fixture.rec", dst,
                           rel, newHash, "12345678", "new", 3, &made) &&
          inst_eq(fx_file(dst)->sha, oldHash), "in-use OEM retains its old source");
    reset(1);
    ledgerCount = 0;
    CHECK(!other_copy_file(INST_SET_EXT, &oth[INST_SET_EXT], dir, "fixture.rec", dst,
                           rel, newHash, "12345678", "new", 3, &made) &&
          inst_eq(fx_file(dst)->sha, oldHash), "foreign destination is kept");

    reset(1);
    publication(1);
    stageCount = 1;
    memset(&line, 0, sizeof(line)); strcpy(line.Inf, rel);
    fx_file(dst)->bytes = "old"; fx_file(dst)->size = 3;
    CHECK(!other_stage_nt(INST_SET_EXT, dir, &line, newHash) && !copies && inStore == 1,
          "stale source is refused before changing the OEM store");
    fx_file(dst)->bytes = "new";
    CHECK(other_stage_nt(INST_SET_EXT, dir, &line, newHash) && copies == 1 && inStore == 2,
          "old owned OEM record is retired and new INF staged");

    reset(0);
    nusbHaveDriver = 1;
    fx_add("C:\\WIN\\INF\\rdcumsc.inf", oldHash);
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys", oldHash);
    fx_add("C:\\WIN\\INF\\rdcumsio.inf", oldHash);
    fx_add("C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcumsio.pdr", oldHash);
    fn_install_row(INST_FN_STORAGE);
    CHECK_EQ(fnRemoved, 1, "unticked storage reaches legacy removal");
    CHECK(flagSteps && strstr(output, "rdcumsc: kept") && !strstr(output, "rdcumsc: removed"),
          "unowned legacy publication is reported as kept");
    CHECK(strstr(output, "rdcumsc.inf: legacy") && strstr(output, "rdcumsc.sys: legacy") &&
          strstr(output, "rdcumsio.inf: legacy") && strstr(output, "rdcumsio.pdr: legacy"),
          "report both legacy pairs");

    reset(0);
    nusbHaveDriver = 0; storChosen = 1;
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    fnChoice.Tick[INST_FN_STORAGE] = 1;
    fn_install_row(INST_FN_STORAGE);
    CHECK_EQ(fnRemoved, 1, "missing storage payload selects the earlier row's removal");
    CHECK(!fnBegan && !flagFailed, "no attempted install from absent payload");
    cleared_basic_cases();
    journal_cases();
    orphaned_selection_cases();
    summary_cases();
    copy_stage_cases();
    nusb_kept_plan();
    storage_plan_cases();
    printf("test_ext_eng: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
