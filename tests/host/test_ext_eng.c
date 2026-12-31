/* Setup function-driver routes and legacy receipt removal under fixture IO. */
#include "rdcu_nodialog.h"
#define FX_FILE_MAX 160
#include "ext_route_fixture.h"
#include <errno.h>
#include <io.h>
#include "../installer/rdcu_inst_cls.h"
#include "../installer/rdcu_inst_left.h"
#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcu_inst_ext.h"
#include "../installer/rdcu_inst_jrn.h"
#include "../installer/rdcu_inst_upg.h"
#include "../installer/rdcu_inst_bdk.h"
#include "../installer/rdcu_inst_jrnw.h"
#include "../installer/rdcu_inst_una.h"
#include "../installer/rdcu_inst_nusb.h"
#include "../installer/rdcu_inst_ntw.h"
#include "../installer/rdcu_inst_w95w.h"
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
#define VER_PLATFORM_WIN32_WINDOWS 1
typedef char CHAR;
typedef unsigned short WORD;
typedef const void *LPCVOID;
typedef void *PVOID;
typedef DWORD *PDWORD;
typedef int (*FARPROC)(void);
#include "ext_eng_types.h"

#define KEY_READ 0x00020019UL
#define KEY_QUERY_VALUE 1
#define ERROR_NO_MORE_ITEMS 259
#define REG_NONE 0
#define REG_EXPAND_SZ 2
#define FILE_SHARE_READ 1
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3
#define INST_REG_CV "CurrentVersion"
#define SPOST_PATH 1
#define SP_COPY_REPLACEONLY 2
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_DELAY_UNTIL_REBOOT 4
#define ERROR_INVALID_FUNCTION 1
#define ERROR_INVALID_DATA 13
#define ERROR_FILE_EXISTS 80
#define ERROR_FILENAME_EXCED_RANGE 206
#define ERROR_FILE_INVALID 1006
#define ERROR_SHARING_VIOLATION 32UL
#define ERROR_LOCK_VIOLATION 33UL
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
#define INST_SPDIT_COMPATDRIVER 2UL
#define INST_SPDIT_CLASSDRIVER 1UL
#define INST_DI_FLAGSEX_NO_CLASSLIST_NODE_MERGE 0x08000000UL
#define INST_ERROR_NO_COMPAT_DRIVERS 0xE0000228UL
#define INST_INF_STYLE_WIN4 2
#define ERROR_CANCELLED 1223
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
#define VER_PLATFORM_WIN32_WINDOWS 1
typedef char CHAR;
typedef unsigned short WORD;
typedef HANDLE HMODULE;
typedef BOOL (*PFN_CERTFREECTX)(const void *);
typedef struct { DWORD Size; BYTE *Data; } OTHBLOB;
#define OTH_STORE_PROV_SYSTEM_A ((const char *)9)
#define SC_MANAGER_CONNECT 1
#define SERVICE_QUERY_STATUS 4
#define DELETE 0x10000UL
#define SERVICE_KERNEL_DRIVER 1
#define SERVICE_BOOT_START 0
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
typedef struct { DWORD cbSize, Index; char Description[64], ProviderName[64]; } SP_DRVINFO_DATA_A;
typedef struct { const char *Next; char Value[128]; } INFCONTEXT;
typedef struct { DWORD cbSize; char InfFileName[260], SectionName[64], HardwareID[200]; }
    SP_DRVINFO_DETAIL_DATA_A, *PSP_DRVINFO_DETAIL_DATA_A;
typedef DWORD DI_FUNCTION;
#define DIGCF_ALLCLASSES 4
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_NO_SUCH_DEVINST 0xE000020BUL
#define INST_CR_NO_SUCH_DEVINST 0x0000000DUL
#define ERROR_CALL_NOT_IMPLEMENTED 120

static void fixture_setup_marker(void) {}
#define SPDRP_CLASSGUID 8
#ifndef FILE_WRITE_ATTRIBUTES
#define FILE_WRITE_ATTRIBUTES 0x100
#endif
#ifndef FILE_SHARE_WRITE
#define FILE_SHARE_WRITE 2
#endif
#ifndef FILE_READ_ATTRIBUTES
#define FILE_READ_ATTRIBUTES 0x80
#endif
#ifndef ERROR_PATH_NOT_FOUND
#define ERROR_PATH_NOT_FOUND 3
#endif
typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
/* The staged INF's date renewal (other_stage_fresh_nt): the clock, the PNF's
 * date and the dates set, by path. */
static FILETIME fakeNow, fakePnfTime;
static int fakePnfDated, fakeSetTimes;
static char fakeTimedPath[260];
static FILETIME fakeTimedValue;
static void GetSystemTimeAsFileTime(FILETIME *t) { *t = fakeNow; }
static int fakeInfDated = 1, fakeSetFails;
static DWORD fakeReadbackShift;
static int fakeStoredValid;
static FILETIME fakeStoredTime;
static FILETIME fakeInfTime;
static BOOL fake_get_file_time(HANDLE h, FILETIME *c, FILETIME *a, FILETIME *w);
static BOOL fake_set_file_time(HANDLE h, const FILETIME *c, const FILETIME *a, const FILETIME *w);
static HMODULE GetModuleHandleA(const char *name)
{
    CHECK(inst_eq(name, "kernel32.dll"), "the file-time routines come from kernel32");
    return (HMODULE)5;
}
#define REG_BINARY 3UL
static BOOL fixture_reg_marker(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD prop,
                               const BYTE *buf, DWORD size)
{
    (void)set; (void)data; (void)prop; (void)buf; (void)size;
    return FALSE;
}
static BOOL fixture_get_di(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DEVINSTALL_PARAMS_A *ip);
static BOOL fixture_call_ci(DI_FUNCTION code, HDEVINFO set, SP_DEVINFO_DATA *data);
static int find_in_set(HDEVINFO set, const char *id, SP_DEVINFO_DATA *data);
static DWORD fixtureDeviceFlags;
static HDEVINFO fixture_devices(const void *g, const char *e, HWND w, DWORD f)
{ (void)g; (void)e; (void)w; fixtureDeviceFlags = f; return (HDEVINFO)1; }
static void fixture_destroy(HDEVINFO set) { (void)set; }
typedef struct {
    DWORD dwServiceType, dwCurrentState;
} SERVICE_STATUS;
#define out stage_log
#define logonly stage_log

typedef BOOL (*PFN_MOVEEX)(const char *, const char *, DWORD);
static struct {
    void *SetupApi, *CfgMgr;
    int (*CopyOem)(const char *, const char *, DWORD, DWORD, char *, DWORD,
                   DWORD *, char **);
    int (*UninstallOem)(const char *, DWORD, void *);
    int (*UpdateDriver)(HWND, const char *, const char *, DWORD, BOOL *);
    DWORD (*Locate)(DWORD *, char *, DWORD);
    DWORD (*Status)(DWORD *, DWORD *, DWORD, DWORD);
    DWORD (*Reenum)(DWORD, DWORD);
    DWORD (*Property)(DWORD, DWORD, DWORD *, char *, DWORD *, DWORD);
    void (*SetCiParams)(void);
    BOOL (*SetRegProp)(HDEVINFO, SP_DEVINFO_DATA *, DWORD, const BYTE *, DWORD);
    BOOL (*CallCi)(DI_FUNCTION, HDEVINFO, SP_DEVINFO_DATA *);
    BOOL (*GetDiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_DEVINSTALL_PARAMS_A *);
    int (*EnumInfo)(void), (*GetInstanceId)(void);
    HDEVINFO (*GetClassDevs)(const void *, const char *, HWND, DWORD);
    void (*Destroy)(HDEVINFO);
    int (*StoreLocation)(const char *, void *, const char *, char *, DWORD, DWORD *);
    DWORD (*WaitInstall)(DWORD);
} api;
static struct {
    BOOL (*Build)(HDEVINFO, SP_DEVINFO_DATA *, DWORD);
    BOOL (*Destroy)(HDEVINFO, SP_DEVINFO_DATA *, DWORD);
    BOOL (*SetDi)(HDEVINFO, SP_DEVINFO_DATA *, SP_DEVINSTALL_PARAMS_A *);
    BOOL (*EnumDrv)(HDEVINFO, SP_DEVINFO_DATA *, DWORD, DWORD, SP_DRVINFO_DATA_A *);
    BOOL (*Select)(HDEVINFO, SP_DEVINFO_DATA *, SP_DRVINFO_DATA_A *);
    BOOL (*Detail)(HDEVINFO, SP_DEVINFO_DATA *, SP_DRVINFO_DATA_A *,
                   SP_DRVINFO_DETAIL_DATA_A *, DWORD, DWORD *);
    BOOL (*GetSelW)(HDEVINFO, SP_DEVINFO_DATA *, SP_DRVINFO_DATA_W *);
    BOOL (*DiInstall)(HWND, HDEVINFO, SP_DEVINFO_DATA *, SP_DRVINFO_DATA_W *, DWORD, BOOL *);
} s98dev;
static struct { HWND Owner; } front;
static INST_ENV envNow;
static INST_OPTS opts;
static OSVERSIONINFOA osv; /* the engine's version report, read by wwdm_log_system */
static INST_FN_STATE fnChoice;
static const char *fnMidiResult;
static int fnReady = 1, othKeepFull, othRecBroken;
static int progNextKind, choiceTest, storHere, storHalf, storUsb20u;
static int usbInclude, staged9x, upgUas, upgBegun, upgNeedsDriver;
static int haveDiskCopy;
static JRN upgJ;
static LEFT_PLAN leftPlan;
static int leftChosen, leftHow;
static char stagedFolder[INST_PATH_CHARS];
static int storSt[INST_STOR_COUNT];
static int fnHad[INST_FN_COUNT], fnServed[INST_FN_COUNT], fnMissing[INST_FN_COUNT];
static int osKind = INST_OS_FULL, uasInclude, carriesUas;
static int infTrap[INST_INF_COUNT];
static int fnRecoveryBlocked[INST_FN_COUNT];
static int fnInterrupted[INST_FN_COUNT];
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
    unsigned long Status;
    char Service[32], Id[32], Driver[32], Desc[64], VersionText[32];
    char Upper[32];
    DWORD UpperBytes;
    int InfPathState, KeyGone;
    char InfPath[64];
    const char *Hw, *Compat;
    DWORD HwBytes, CompatBytes;
} DEVREC;

typedef struct {
    const char *Hw, *Compat;
    DWORD HwBytes, CompatBytes;
} DEVIDS;

static DEVIDS dev_ids(const DEVREC *d)
{
    DEVIDS ids;

    ids.Hw = d->Hw;
    ids.HwBytes = d->HwBytes;
    ids.Compat = d->Compat;
    ids.CompatBytes = d->CompatBytes;
    return ids;
}
static DEVREC devs[5];
static int devCount, haveCm, tbInclude, haveNet, netInclude, hlprStale, hlprOwed;
static int pkgFam, pkgSigned, pkgCmSigned;
static int scanOk, outQuiet, trapUnknown[INST_INF_COUNT], restageOk[INST_INF_COUNT];
static char trapOem[INST_INF_COUNT][INST_PATH_CHARS];
static int restagePending[INST_INF_COUNT], restageFixture, restageRecords;
#define INST_MAX_RDEV 64
#define INST_SP_COPY_NOOVERWRITE 0x00000008UL
static int restageDevCount, restageDevInf[INST_MAX_RDEV];
static char restageDevId[INST_MAX_RDEV][INST_ID_CHARS];
static char restagePkg[INST_PATH_CHARS], restageOem[INST_INF_COUNT][INST_PATH_CHARS];
static char imageRestart[64], videoRecorded[64];
static int imageMarkerDenied, imageBadComponent, imageSecondFailure, imageSecondUnread;
static unsigned imageUnreadReads;
static int imageRemoves, imageRemoveRefused, imageCancel;
static int restageWrites, restageBadCat, restageStoreUnread, restageInstalled, restageUnplug;
static int restageStoreChanged, restageUnreadOnScan, restageOemChanged;
static int tbStaged, netStaged, uasRefused, hlprState;
static int hlprStatus, hlprRestart, hlprLoadPending, hlprLoadSaid;
static DWORD hlprLoadValue, hlprReplaceValue, hlprStartType;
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
static int uasLateReady, lateIndexCalls, lateIndexFail, lateFixture, runCancelled;
static int uasInfMarker = INST_PDR_NONE;
static int lateIndexParent, lateKept, lateRollbackIndexFailed, staleOtherImage;
static const char *lockedInf;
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
static NUSB_INPUT nusbIn;
#define PK_SET 0
static int flagChanged, flagSteps, flagRestart, flagFailed, nusbHaveDriver;
static int stepsCapture;
static char stepsText[4096];
static int instWindow, instUnattended, ntwRan, ntwCalls;
static NTW_WINDOW ntwWindow;
static int infFailedRun[INST_INF_COUNT], storChosen, clsWay[INST_CLS_COUNT];
static char toolDir[INST_PATH_CHARS] = "C:\\RDC", pkgDir[INST_PATH_CHARS] = "C:\\PKG", uasStagedInf[64];
static const char *othDriver;
static char othDriverPath[INST_PATH_CHARS];
static int stageCount, copies;
static int completed[2], fnRemoved, fnBegan, fnRecovered, classOwned;
static LONG journalOpen, journalInfo, stagedOpen, journalDelete;
static LONG installDirStatus, transactionOpen, transactionQuery;
static DWORD transactionType;
static int failSetupCopy, failCopyTimes, waitCalls, sleepCalls;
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
static char xpRefreshReceipt[144];
static int stagedRow;
static int releaseFixture, releaseCopyFailure, mediaPurges, mediaInventoryUnreadable;
static int serialNt, serialClassSet, serialRefuse, serialInstalled, serialReleased;
static INF_SERIAL_MOVE serialReceipt;
static int serialReceiptPresent, serialReceiptRefuse, serialReceiptFlushed;
static int serialFailInstall, serialFailBuild, serialUnreadable, serialOther, serialPending;
static int serialMissingInfPath, serialInfReads, serialFailInfRead;
static int serialDriverReadError, serialSettingReadError, serialPortReadError;
static int serialPortDeleteError, serialReleaseError, serialUnstageError, serialKeepEmptyRow;
static int serialOpened, serialPortName, serialSetCount, serialCopyFail;
static int serialCompat, serialPeerPort;
/* rdcuser.sys's kept COM numbers under its service key (FD record 0038,
 * section 12): 1 present; the error a delete returns; deletes seen; 1
 * the row records a delete still owed. */
#define SERIAL_PORTS_NT "SYSTEM\\CurrentControlSet\\Services\\rdcuser\\RdcUsbSerialPorts"
static int serialPortsTable, serialPortsDeletes, serialPortsOwed, serialOwedFail;
static LONG serialPortsError;
static DWORD serialOldValues[] = { 5, 8, 8192 };
static DWORD serialNewValues[3];
static const char serialOldBinding[] = "C:\\WIN\\INF\\oem11.inf";
static const char serialChildOem[] = "C:\\WIN\\INF\\oem90.inf";
static const char serialNextOem[] = "C:\\WIN\\INF\\oem92.inf";
static char serialOldToken[16], serialOldStage[512];
static HKEY serialOldStageKey = (HKEY)913, serialPeerParams = (HKEY)914;
static const char serialParentOem[] = "C:\\WIN\\INF\\oem91.inf";
static const char serialPortKey[] = "SYSTEM\\CurrentControlSet\\Enum\\1\\Device Parameters";
static HKEY serialOldKey = (HKEY)910, serialNewKey = (HKEY)911, serialParams = (HKEY)912;
static int devTruncated, lastScanOk, mediaDeletionBlocked;
static DWORD mediaScanSize;
static const char *padNtMpDriver, *padInfSection, *hostedLoader;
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
static char oldRecord[65], catalogOldRecord[65];
static DWORD journalValues, journalSubkeys;
static int stagedReads, journalQueries, journalCloses;
static HKEY journalHandle = (HKEY)&journalOpen;
static HKEY stagedHandle = (HKEY)&stagedOpen;
static char newHash[65], oldHash[65], devicePath[512];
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
static char stageName[4][512], stageData[4][512];
static int retryDevicePath;
static int inStore, storeRefuse, audioRetireReads;
static const char midiOem[] = "C:\\WIN\\INF\\oem87.inf";
static const char midiNewOem[] = "C:\\WIN\\INF\\oem88.inf";
static char tmpName[512];
static const char *shortToolDir;
static int shortToolCalls, failInfWrite, partialInfWrites;
static char *writtenBytes[32];
static unsigned writtenCount;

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
static int other_rec_trim(const char *p, DWORD size)
{ (void)p; (void)size; return 0; }
static int other_rec_recover(const char *p, OTHREC *r, int n)
{ (void)p; (void)r; (void)n; return 1; }
static int other_rec_line(const char *p, char kind, const char *token,
                          const char *hash, const char *name)
{
    (void)p; (void)kind; (void)token; (void)hash; (void)name;
    return 1;
}
static int WriteFile(HANDLE h, const void *bytes, DWORD n, DWORD *put, void *o)
{
    char hex[65];
    char *copy;
    FX_FILE *file;

    (void)h; (void)o;
    if (failCopy || writtenCount == sizeof(writtenBytes) / sizeof(writtenBytes[0])) {
        return 0;
    }
    *put = failInfWrite ? n / 2 : n;
    copy = (char *)malloc(*put + 1);
    if (copy == NULL) { return 0; }
    memcpy(copy, bytes, *put);
    copy[*put] = '\0';
    writtenBytes[writtenCount++] = copy;
    inst_sha256((const unsigned char *)bytes, *put, hex);
    file = fx_add(tmpName, hex);
    file->bytes = copy;
    file->size = *put;
    if (failInfWrite) { partialInfWrites++; }
    return !failInfWrite;
}
static int ReadFile(HANDLE h, void *bytes, DWORD cap, DWORD *got, void *o)
{
    FX_FILE *f = fx_file(tmpName);

    (void)h; (void)o;
    if (f == NULL || f->state != 1 || f->bytes == NULL || f->size > cap) {
        if (got != NULL) {
            *got = 0;
        }
        return 0;
    }
    if (got != NULL) {
        *got = f->size;
    }
    memcpy(bytes, f->bytes, f->size);
    return 1;
}
static int FlushFileBuffers(HANDLE h) { (void)h; return 1; }
static void SetLastError(DWORD error);
static int fakePnfMissing = 1;
static HANDLE CreateFileA(const char *p, DWORD a, DWORD b, void *c, DWORD d,
                           DWORD e, HANDLE f)
{
    (void)a; (void)b; (void)c; (void)e; (void)f;
    if (fakePnfMissing && strlen(p) > 4 && inst_eq(p + strlen(p) - 4, ".pnf")) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (d == CREATE_NEW && file_state(p)) return INVALID_HANDLE_VALUE;
    if (lateFixture && d == CREATE_NEW) {
        FX_FILE *entry = fx_add(p, oldHash);
        entry->bytes = "";
        entry->size = 0;
    }
    strcpy(tmpName, p);
    return (HANDLE)1;
}

static int CloseHandle(HANDLE h) { (void)h; return 1; }
static BOOL fake_get_file_time(HANDLE h, FILETIME *c, FILETIME *a, FILETIME *w)
{
    int inf = strlen(tmpName) > 4 && inst_eq(tmpName + strlen(tmpName) - 4, ".inf");

    (void)h; (void)c; (void)a;
    if (inf && fakeStoredValid && inst_eq(tmpName, fakeTimedPath)) {
        *w = fakeStoredTime;
        return TRUE;
    }
    if (inf ? !fakeInfDated : !fakePnfDated) {
        return FALSE;
    }
    *w = inf ? fakeInfTime : fakePnfTime;
    return TRUE;
}
static BOOL fake_set_file_time(HANDLE h, const FILETIME *c, const FILETIME *a, const FILETIME *w)
{
    (void)h; (void)c; (void)a;
    if (fakeSetFails) {
        return FALSE;
    }
    fakeSetTimes++;
    strcpy(fakeTimedPath, tmpName);
    fakeTimedValue = *w;
    /* What the file system keeps for this path only: the value set, or
     * one moved back by fakeReadbackShift (rounding, or a value it did not
     * take), with the borrow. */
    fakeStoredValid = 1;
    fakeStoredTime = *w;
    if (fakeStoredTime.dwLowDateTime < fakeReadbackShift) {
        fakeStoredTime.dwHighDateTime--;
    }
    fakeStoredTime.dwLowDateTime -= fakeReadbackShift;
    return TRUE;
}
static const char *imageInf, *imageInfShort, *imageInfSource, *imageInfMedia;
static const char *imageInfNewShort;
static int imageInfMoves, imageInfCopies, refreshUnavailable, refreshLoseInf;
static int refreshReplaceShared, refreshChangeDriver, refreshClearFails;
static int imageInfRow;

static int image_inf_path(const char *path)
{
    return imageInf != NULL &&
           (inst_eq(path, imageInf) || inst_eq(path, imageInfShort) ||
            inst_eq(path, imageInfSource) || inst_eq(path, imageInfMedia));
}
static void SetLastError(DWORD error);

static int MoveFileA(const char *from, const char *to)
{
    FX_FILE *f = fx_file(from);
    imageInfMoves += image_inf_path(from) || image_inf_path(to);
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
#define INST_MAX_STEPDEVS 4
static char stepsId[INST_MAX_STEPDEVS][INST_ID_CHARS];
static char stepsWhy[INST_MAX_STEPDEVS][192];
static DEVREC stale9xFail[1];
static const char *stale9xWhy[1];
static int orphan_count(void) { return 0; }
static int stor_advice(void) { return 0; }
static void stor_advice_out(void) {}
static int fixtureNtmap;
static int fixtureStorHalf;
static int ntmap_present(void) { return fixtureNtmap; }
static int stor_inf_found(int i) { return fixtureStorHalf && i == INST_STOR_IDX_USBSTOR_INF; }
static UN9X uasNodes[4], *un9x = uasNodes;
static int un9xCount, uasDisk;
static const char otherInfDir[] = "C:\\WIN\\INF\\OTHER";
static const char ownedUasInf[] = "Retro Driver Consortiumrdcuas.inf";
static const char *const otherInfNames[] = {
    ownedUasInf, "other.inf", "rdcuxhci.inf",
    "Retro Driver Consortiumrdcuser9.inf", "kit.inf", "shipped.inf"
};
static unsigned find9x;
static int failPlacedDelete, unreadUasSelection;
static const char unaCabsGlob[] = "\\\\SERVER\\WIN98\\*.CAB";
static int unaFixtureCabs, unaFixtureTimeout, unaFixtureStarts;
static DWORD unaFixtureWait;
/* The USB Printer Port (RDC) monitor and its receipt (record 0250). */
#define PRN_KEY_PATH "System\\CurrentControlSet\\Control\\Print\\Monitors\\USB Printer Port (RDC)"
#define PRN_DLL_NAME "rdcuprmn.dll"
static int prnFixture, prnDeletes, prnReceiptWrites, prnLocked, prnSwapOnDelete;
static LONG prnKeyOpen, prnDriverQuery, prnInfo, prnDelete;
static LONG prnReceiptQuery, prnReceiptSet, prnForget, prnPlacedOpen;
static const char *prnDriver;
static DWORD prnSubkeys;
static char prnReceipt[80];
static HKEY prnKey = (HKEY)&prnSubkeys, prnPlacedKey = (HKEY)prnReceipt;
static const char prnDll[] = "C:\\WIN\\SYSTEM\\rdcuprmn.dll";
static int delete_file(const char *path)
{
    if (prnLocked && inst_eq(path, prnDll)) {
        return 0;
    }
    if (imageLocked && inst_eq(path, "C:\\WIN\\System32\\drivers\\rdcuas.sys")) {
        return 0;
    }
    return fx_delete(path);
}
static int padPending, padPendingFault, padInstalls, padRename;
static const char *padLiveInf;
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
static const char legacyRecord[] = "C:\\RDC\\EXTDRV.REC";
static int other_key_text(int set, const char *value, char *buf, DWORD cap)
{ (void)set; inst_copy(buf, inst_eq(value, "Dir") ? dir : legacyRecord, cap); return 1; }
static int serial_old_token(const char *path)
{
    return serialOldToken[0] && path != NULL && strstr(path, serialOldToken) != NULL;
}
static int other_staged_enum(int set, DWORD i, char *name, DWORD nc,
                             char *data, DWORD dc)
{
    (void)set;
    if (serial_old_token(othDriver)) {
        if (i || !serialOldStage[0]) {
            return 0;
        }
        inst_copy(name, "rdcuserc.inf", nc);
        inst_copy(data, serialOldStage, dc);
        return 1;
    }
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
static int refreshActive, refreshCancel, refreshHelperLost, refreshNoReadback, refreshWaits;
static int refreshStoreOld;
static int legacyRefresh, legacyBinds, legacyUnstages;
static const char *refreshToken;
static unsigned refreshProofReads;
static char bindingKeys[6];
static HKEY refreshJournal = (HKEY)&refreshPending;

#define STALE_USB_KEY INST_DIR_KEY "\\StaleUsbBindings"

static const char staleId[] = "USB\\VID_1234&PID_5678\\1";
static char staleBackup[INST_DRIVER_BYTES];
static HKEY staleJournal = (HKEY)&staleBackup;
static HKEY staleEnum = (HKEY)&staleId;
static int staleWrites, staleFlushed, staleDeletes, staleReturned, staleArrives;
static int staleFlushFailed, staleWasDurable;

enum {
    STALE_UNDO_UNBOUND, STALE_UNDO_GONE, STALE_UNDO_PATH_GONE,
    STALE_UNDO_BOUND, STALE_UNDO_UNREAD, STALE_UNDO_COUNT
};
static struct {
    const char *Id;
    LONG Open;
    LONG Driver;
    int Saved;
} staleUndo[STALE_UNDO_COUNT] = {
    { "USB\\VID_1234&PID_5678\\KEEP", ERROR_SUCCESS, ERROR_FILE_NOT_FOUND, 1 },
    { "USB\\VID_1234&PID_5678\\GONE", ERROR_FILE_NOT_FOUND, ERROR_SUCCESS, 1 },
    { "USB\\VID_1234&PID_0000\\1", ERROR_PATH_NOT_FOUND, ERROR_SUCCESS, 1 },
    { "USB\\VID_1234&PID_5678\\BOUND", ERROR_SUCCESS, ERROR_SUCCESS, 1 },
    { "USB\\VID_1234&PID_5678\\UNREAD", ERROR_SUCCESS, ERROR_ACCESS_DENIED, 1 }
};
static int stalePruneActive, staleJournalGone;
static DWORD staleJournalSubkeys;

static LONG RegEnumValueA(HKEY key, DWORD index, char *name, DWORD *size,
                          DWORD *reserved, DWORD *type, BYTE *data, DWORD *bytes)
{
    int i;
    (void)reserved; (void)type; (void)data; (void)bytes;
    if (stalePruneActive && key == staleJournal) {
        for (i = 0; i < STALE_UNDO_COUNT; i++) {
            if (staleUndo[i].Saved && index-- == 0) {
                inst_copy(name, staleUndo[i].Id, *size);
                *size = (DWORD)strlen(name);
                return ERROR_SUCCESS;
            }
        }
        return ERROR_NO_MORE_ITEMS;
    }
    if (serialNt && key == journalHandle && index == 0 && serialReceiptPresent) {
        inst_copy(name, INF_SERIAL_RECEIPT "1", *size);
        *size = (DWORD)strlen(name);
        return ERROR_SUCCESS;
    }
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

static char uasRunCommand[2 * INST_PATH_CHARS + 40];
static HKEY uasRunKey = (HKEY)&uasRunCommand;
static int uasRunWrites, uasNoncePresent;
static int uasRunEmpty, uasRunDeleteFault;
static DWORD uasRunType;
static const char uasRunName[] = "RDC USB disk check";

static const char *const uasMwNames[] = {
    "RdcUsbUasMaxCommands", "RdcUsbUasFixedTag", "RdcUsbUasMaxPieceKB",
    "RdcUsbUasPerf", "RdcUsbXhciUasMapPump", "RdcUsbUasMaxRequestKB"
};
static unsigned uasMwSaved;
static int uasMwKeyPresent;
static HKEY uasMwKey = (HKEY)&uasMwSaved;

static unsigned uas_mw_bit(const char *name)
{
    unsigned i;

    for (i = 0; i < sizeof(uasMwNames) / sizeof(uasMwNames[0]); i++) {
        if (inst_eq(uasMwNames[i], name)) {
            return 1U << i;
        }
    }
    return 0;
}

static LONG RegDeleteValueA(HKEY key, const char *name)
{
    if (serialNt && key == journalHandle && inst_eq(name, INF_SERIAL_RECEIPT "1")) {
        serialReceiptPresent = serialReceiptFlushed = 0;
        return ERROR_SUCCESS;
    }
    if (key == serialParams && inst_eq(name, "PortName")) {
        CHECK(serialInstalled, "clear the old parent PortName after successful install");
        if (serialPortDeleteError) {
            return ERROR_ACCESS_DENIED;
        }
        serialPortName = 0;
        return ERROR_SUCCESS;
    }
    if (key == prnPlacedKey && inst_eq(name, PRN_DLL_NAME)) {
        if (prnForget != ERROR_SUCCESS) {
            return prnForget;
        }
        if (!prnReceipt[0]) {
            return ERROR_FILE_NOT_FOUND;
        }
        prnReceipt[0] = '\0';
        return ERROR_SUCCESS;
    }
    if (key == uasMwKey) {
        unsigned bit = uas_mw_bit(name);
        if ((uasMwSaved & bit) == 0) {
            return ERROR_FILE_NOT_FOUND;
        }
        uasMwSaved &= ~bit;
        return ERROR_SUCCESS;
    }
    if (key == uasRunKey && inst_eq(name, uasRunName) &&
        (uasRunCommand[0] || uasRunEmpty)) {
        if (uasRunDeleteFault) {
            return ERROR_ACCESS_DENIED;
        }
        uasRunCommand[0] = '\0';
        uasRunEmpty = 0;
        return ERROR_SUCCESS;
    }
    if (stalePruneActive) {
        int i;

        CHECK(key == staleJournal, "prune only deletes values in StaleUsbBindings");
        if (key != staleJournal) {
            return ERROR_ACCESS_DENIED;
        }
        for (i = 0; i < STALE_UNDO_COUNT; i++) {
            if (staleUndo[i].Saved && inst_eq(name, staleUndo[i].Id)) {
                staleUndo[i].Saved = 0;
                return ERROR_SUCCESS;
            }
        }
        return ERROR_FILE_NOT_FOUND;
    }
    if (key == staleEnum && inst_eq(name, "Driver")) {
        staleWasDurable = staleFlushed && inst_eq(staleBackup, "USB\\0001");
        staleDeletes++;
        return ERROR_SUCCESS;
    }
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
static const char *classFixtureDescription;

#define INST_CDDB_KEY "SYSTEM\\CurrentControlSet\\Control\\CriticalDeviceDatabase"
static const char *const cddbFixtureNames[] = {"rdcuas", "rdcuxhci", "foreign"};
static int cddbFixtureRows[3];
static int cddbFixture;
static HKEY cddbFixtureRoot = (HKEY)901;
static HKEY hlprRestartKey = (HKEY)902, hlprServiceKey = (HKEY)903;
static HKEY readbackEnumKey = (HKEY)904, readbackDriverKey = (HKEY)905;
static const char readbackId[] = "PCI\\VEN_1234&DEV_5678\\1";
static const char *readbackInf;
static const char hlprRestartPath[] = "SYSTEM\\CurrentControlSet\\Control\\RdcUsbHelperRestart";
static const char hlprServicePath[] = "SYSTEM\\CurrentControlSet\\Services\\rdcuhlpr";

static LONG RegOpenKeyExA(HKEY h, const char *key, DWORD z, DWORD access, HKEY *outKey)
{
    const char *leaf = strrchr(key, '\\');

    (void)z;
    (void)access;
    if (h == HKEY_LOCAL_MACHINE && inst_eq(key, SERIAL_PORTS_NT)) {
        *outKey = (HKEY)&serialPortsTable;
        return serialPortsTable ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (serialNt && inst_eq(key, INST_DIR_KEY "\\Class\\Drivers\\rdcuser")) {
        *outKey = journalHandle;
        return stageCount || serialReceiptPresent || selection[0] || serialKeepEmptyRow || serialPortsOwed ?
               ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (serialNt && serialPeerPort &&
        inst_eq(key, "SYSTEM\\CurrentControlSet\\Enum\\2\\Device Parameters")) {
        *outKey = serialPeerParams;
        return ERROR_SUCCESS;
    }
    if (serialNt && inst_eq(key, serialPortKey)) {
        *outKey = serialParams;
        return ERROR_SUCCESS;
    }
    if (serialNt && inst_eq(key, INST_CLASS_ROOT_NT "\\1")) {
        *outKey = serialInstalled ? serialNewKey : serialOldKey;
        if (serialDriverReadError && access == KEY_QUERY_VALUE) {
            return ERROR_ACCESS_DENIED;
        }
        return serialUnreadable || (serialClassSet && !serialInstalled && !serialMissingInfPath && !serialOther) ?
               ERROR_FILE_NOT_FOUND : ERROR_SUCCESS;
    }
    if (inst_eq(key, PRN_KEY_PATH) && (prnFixture || monitorDriver == NULL)) {
        if (!prnFixture || prnKeyOpen != ERROR_SUCCESS) {
            return prnFixture ? prnKeyOpen : ERROR_FILE_NOT_FOUND;
        }
        *outKey = prnKey;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, INST_PLACED9X_KEY)) {
        *outKey = prnPlacedKey;
        return prnPlacedOpen;
    }
    if (h == HKEY_LOCAL_MACHINE && inst_eq(key, INST_MW_KEY)) {
        if (!uasMwKeyPresent) {
            return ERROR_FILE_NOT_FOUND;
        }
        *outKey = uasMwKey;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, hlprRestartPath)) {
        if (!hlprLoadValue && !hlprReplaceValue) {
            return ERROR_FILE_NOT_FOUND;
        }
        *outKey = hlprRestartKey;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, hlprServicePath)) {
        if (hlprState != 1) {
            return ERROR_FILE_NOT_FOUND;
        }
        *outKey = hlprServiceKey;
        return ERROR_SUCCESS;
    }
    if (readbackInf != NULL &&
        inst_eq(key, "SYSTEM\\CurrentControlSet\\Enum\\PCI\\VEN_1234&DEV_5678\\1")) {
        *outKey = readbackEnumKey;
        return ERROR_SUCCESS;
    }
    if (readbackInf != NULL &&
        inst_eq(key, "SYSTEM\\CurrentControlSet\\Control\\Class\\USB\\0001")) {
        *outKey = readbackDriverKey;
        return ERROR_SUCCESS;
    }
    if (cddbFixture && inst_eq(key, INST_CDDB_KEY)) {
        *outKey = cddbFixtureRoot;
        return ERROR_SUCCESS;
    }
    if (h == cddbFixtureRoot) {
        int i;
        for (i = 0; i < 3; i++) {
            if (cddbFixtureRows[i] && inst_eq(key, cddbFixtureNames[i])) {
                *outKey = (HKEY)&cddbFixtureRows[i];
                return ERROR_SUCCESS;
            }
        }
        return ERROR_FILE_NOT_FOUND;
    }
    if (inst_eq(key, INST_TRAY_RUN_KEY)) {
        *outKey = uasRunKey;
        return ERROR_SUCCESS;
    }
    if (stalePruneActive && inst_starts(key, "Enum\\")) {
        int i;

        CHECK(h == HKEY_LOCAL_MACHINE && access == KEY_QUERY_VALUE,
              "prune opens device Enum keys read-only");
        for (i = 0; i < STALE_UNDO_COUNT; i++) {
            if (inst_eq(key + sizeof("Enum\\") - 1, staleUndo[i].Id)) {
                if (staleUndo[i].Open == ERROR_SUCCESS) {
                    *outKey = (HKEY)&staleUndo[i];
                }
                return staleUndo[i].Open;
            }
        }
        return ERROR_FILE_NOT_FOUND;
    }
    if (inst_eq(key, "Enum\\USB\\VID_1234&PID_5678\\1")) {
        *outKey = staleEnum;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, STALE_USB_KEY)) {
        if (stalePruneActive && staleJournalGone) {
            return ERROR_FILE_NOT_FOUND;
        }
        *outKey = staleJournal;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, INST_REG_CV)) {
        *outKey = h;
        return ERROR_SUCCESS;
    }
    if (receiptPruneFault && certRemoves && inst_eq(key, INST_DIR_KEY "\\Class")) {
        return ERROR_ACCESS_DENIED;
    }
    if (classFixtureDescription != NULL && inst_eq(key, INST_CLASS_ROOT_NT "\\1")) {
        *outKey = (HKEY)&classFixtureDescription;
        return ERROR_SUCCESS;
    }
    if (releaseFixture && !refreshActive && inst_starts(key, INST_CLASS_ROOT_NT "\\")) {
        int i;

        for (i = 0; i < devCount && devs[i].Id[0]; i++) {
            if (inst_eq(leaf + 1, devs[i].Id)) {
                *outKey = (HKEY)&devs[i];
                return ERROR_SUCCESS;
            }
        }
        return ERROR_FILE_NOT_FOUND;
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
        if (imageInf != NULL && !inst_eq(leaf + 1, instFn[imageInfRow].Id)) {
            return ERROR_FILE_NOT_FOUND;
        }
        *outKey = refreshJournal;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, INST_DIR_KEY "\\" INST_CLS_KEY_NAME)) {
        stagedReads++;
        *outKey = stagedHandle;
        return stagedOpen;
    }
    if (serial_old_token(key)) {
        *outKey = serialOldStageKey;
        return serialOldStage[0] ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }
    if (leaf != NULL && inst_eq(leaf, "\\Staged")) {
        if (xpRefreshReceipt[0] && strstr(key, "\\12345678\\Staged") != NULL) {
            *outKey = (HKEY)&xpRefreshReceipt;
            return ERROR_SUCCESS;
        }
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
            if ((stagedRow == INST_FN_AUDIO && inst_eq(suffix, "\\Transactions\\00000000")) ||
                (serialNt && inst_starts(suffix, "\\Transactions\\"))) {
                *outKey = audioTokenHandle;
                return stageCount ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
            }
            if (suffix[0] == '\0' && (stageCount || serialReceiptPresent)) {
                *outKey = journalHandle;
                return ERROR_SUCCESS;
            }
        }
    }
    if (inst_starts(key, INST_DIR_KEY "\\Class\\ImageRestart\\")) {
        *outKey = h;
        return inst_eq(strrchr(key, '\\') + 1, imageRestart) ?
               ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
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
        return storageFixture ? ERROR_SUCCESS : journalOpen;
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
    if (key == prnPlacedKey) {
        if (subkeys != NULL) {
            *subkeys = 0;
        }
        if (values != NULL) {
            *values = prnReceipt[0] != '\0' || prnReceiptQuery != ERROR_SUCCESS;
        }
        return ERROR_SUCCESS;
    }
    if (key == prnKey) {
        if (prnInfo != ERROR_SUCCESS) {
            return prnInfo;
        }
        *subkeys = prnSubkeys;
        if (values != NULL) {
            *values = 2;
        }
        return ERROR_SUCCESS;
    }
    if (key == uasMwKey) {
        unsigned i;
        *subkeys = *values = 0;
        for (i = 0; i < sizeof(uasMwNames) / sizeof(uasMwNames[0]); i++) {
            if (uasMwSaved & (1U << i)) {
                ++*values;
            }
        }
        return ERROR_SUCCESS;
    }
    if (stalePruneActive && key == staleJournal) {
        *subkeys = staleJournalSubkeys;
        return ERROR_SUCCESS;
    }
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
        *values = journalValues + (serialNt && serialReceiptPresent) + (serialNt && serialPortsOwed);
    }
    return journalInfo;
}

static LONG mock_reg_query(const void *value, DWORD size, DWORD valueType,
                          DWORD *type, BYTE *data, DWORD *bytes)
{
    if (type != NULL) {
        *type = valueType;
    }
    if (data != NULL && *bytes < size) {
        *bytes = size;
        return ERROR_MORE_DATA;
    }
    if (data != NULL) {
        memcpy(data, value, size);
    }
    if (bytes != NULL) {
        *bytes = size;
    }
    return ERROR_SUCCESS;
}

static LONG mock_reg_text(const char *text, DWORD *type, BYTE *data, DWORD *bytes)
{
    return mock_reg_query(text, (DWORD)strlen(text) + 1, REG_SZ, type, data, bytes);
}

static LONG RegQueryValueExA(HKEY key, const char *name, DWORD *reserved,
                             DWORD *type, BYTE *data, DWORD *bytes)
{
    (void)reserved;
    if (serialNt && key == journalHandle && inst_eq(name, INF_SERIAL_RECEIPT "1")) {
        return serialReceiptPresent ?
               mock_reg_query(&serialReceipt, sizeof(serialReceipt), REG_BINARY, type, data, bytes) :
               ERROR_FILE_NOT_FOUND;
    }
    if (serialNt && key == serialPeerParams && inst_eq(name, "PortName")) {
        return serialPeerPort == 2 ? ERROR_ACCESS_DENIED :
               mock_reg_text(serialPeerPort == 1 ? "com5" : "COM6", type, data, bytes);
    }
    if (key == serialParams && inst_eq(name, "PortName")) {
        return serialPortReadError ? ERROR_ACCESS_DENIED :
               serialPortName ? mock_reg_text("COM5", type, data, bytes) : ERROR_FILE_NOT_FOUND;
    }
    if (key == serialOldKey || key == serialNewKey) {
        unsigned i;
        if (inst_eq(name, "InfPath")) {
            if (++serialInfReads == serialFailInfRead) {
                return ERROR_ACCESS_DENIED;
            }
            if (serialMissingInfPath && !serialInstalled) {
                return ERROR_FILE_NOT_FOUND;
            }
            return mock_reg_text(serialOther ? "oem93.inf" : key == serialOldKey ? "oem11.inf" : "oem91.inf",
                                 type, data, bytes);
        }
        for (i = 0; i < 3; i++) {
            if (inst_eq(name, infSerialValues[i])) {
                const DWORD *values = key == serialOldKey ? serialOldValues : serialNewValues;
                if (key == serialOldKey && i == 1 && serialSettingReadError) {
                    return ERROR_ACCESS_DENIED;
                }
                return mock_reg_query(&values[i], sizeof(values[i]),
                                      key == serialOldKey && i == 2 ? REG_BINARY : REG_DWORD,
                                      type, data, bytes);
            }
        }
    }
    if (key == prnKey && inst_eq(name, "Driver")) {
        if (prnDriverQuery != ERROR_SUCCESS) {
            return prnDriverQuery;
        }
        return prnDriver == NULL ? ERROR_FILE_NOT_FOUND :
               mock_reg_query(prnDriver, (DWORD)strlen(prnDriver) + 1,
                              REG_EXPAND_SZ, type, data, bytes);
    }
    if (key == prnPlacedKey) {
        if (!inst_eq(name, PRN_DLL_NAME)) {
            return ERROR_FILE_NOT_FOUND;
        }
        if (prnReceiptQuery != ERROR_SUCCESS) {
            return prnReceiptQuery;
        }
        return prnReceipt[0] ? mock_reg_text(prnReceipt, type, data, bytes) :
                               ERROR_FILE_NOT_FOUND;
    }
    if (key == uasMwKey) {
        DWORD value = 0;
        if ((uasMwSaved & uas_mw_bit(name)) == 0) {
            return ERROR_FILE_NOT_FOUND;
        }
        return mock_reg_query(&value, sizeof(value), REG_DWORD, type, data, bytes);
    }
    if (key == hlprRestartKey) {
        DWORD value = inst_eq(name, "Load") ? hlprLoadValue : hlprReplaceValue;

        return value ? mock_reg_query(&value, sizeof(value), REG_DWORD, type, data, bytes)
                     : ERROR_FILE_NOT_FOUND;
    }
    if (key == hlprServiceKey) {
        DWORD value = inst_eq(name, "Start") ? hlprStartType : SERVICE_KERNEL_DRIVER;
        static const char image[] = "System32\\Drivers\\rdcuhlpr.sys";

        if (inst_eq(name, "ImagePath")) {
            return mock_reg_query(image, sizeof(image), REG_SZ, type, data, bytes);
        }
        return mock_reg_query(&value, sizeof(value), REG_DWORD, type, data, bytes);
    }
    if (key == readbackEnumKey) {
        if (inst_eq(name, "Driver")) {
            return mock_reg_text("USB\\0001", type, data, bytes);
        }
        if (inst_eq(name, "Service")) {
            return mock_reg_text(devs[0].Service, type, data, bytes);
        }
    }
    if (key == readbackDriverKey && inst_eq(name, "InfPath")) {
        return mock_reg_text(readbackInf, type, data, bytes);
    }
    if (cddbFixture && inst_eq(name, "Service")) {
        int i;
        for (i = 0; i < 3; i++) {
            if (key == (HKEY)&cddbFixtureRows[i]) {
                const char *service = cddbFixtureNames[i];
                return mock_reg_query(service, (DWORD)strlen(service) + 1,
                                      REG_SZ, type, data, bytes);
            }
        }
    }
    if (key == uasRunKey && inst_eq(name, uasRunName)) {
        if (!uasRunCommand[0] && !uasRunEmpty) {
            return ERROR_FILE_NOT_FOUND;
        }
        return mock_reg_query(uasRunCommand, (DWORD)strlen(uasRunCommand) + 1,
                              uasRunType, type, data, bytes);
    }
    if (stalePruneActive && inst_eq(name, "Driver")) {
        int i;

        for (i = 0; i < STALE_UNDO_COUNT; i++) {
            if (key == (HKEY)&staleUndo[i]) {
                return staleUndo[i].Driver;
            }
        }
    }
    if (key == staleJournal && inst_eq(name, staleId)) {
        if (!staleBackup[0]) {
            return ERROR_FILE_NOT_FOUND;
        }
        return mock_reg_text(staleBackup, type, data, bytes);
    }
    if (key == uasServiceKey && inst_eq(name, "DeleteFlag")) {
        DWORD marked = 1;
        if (!serviceMarked) {
            return ERROR_FILE_NOT_FOUND;
        }
        return mock_reg_query(&marked, sizeof(marked), REG_DWORD, type, data, bytes);
    }
    if (monitorDriver != NULL && inst_eq(name, "Driver")) {
        return mock_reg_text(monitorDriver, type, data, bytes);
    }
    if (releaseFixture && !refreshActive && inst_eq(name, "InfPath")) {
        int i;

        for (i = 0; i < devCount; i++) {
            if (key == (HKEY)&devs[i]) {
                const char *binding = i == 0 && padLiveInf != NULL ?
                                      padLiveInf : devs[i].InfPath;
                return mock_reg_text(binding, type, data, bytes);
            }
        }
    }
    if (refreshActive && inst_eq(name, "InfPath")) {
        int i;
        for (i = 1; i < 6; i++) {
            if (key == (HKEY)&bindingKeys[i]) {
                return refreshBinding[i] == NULL ? ERROR_FILE_NOT_FOUND :
                       mock_reg_text(refreshBinding[i], type, data, bytes);
            }
        }
    }
    if (txFixture && key == HKEY_LOCAL_MACHINE && inst_eq(name, INST_DIR_VALUE)) {
        if (installDirStatus != ERROR_SUCCESS) {
            return installDirStatus;
        }
        return mock_reg_text(installDir, type, data, bytes);
    }
    if (inst_eq(name, "InfPath") && fnDriverKey != NULL) {
        int i;
        for (i = 0; i < devCount; i++) {
            if (inst_eq(fnDriverKey, devs[i].Driver)) {
                return mock_reg_text(devs[i].InfPath, type, data, bytes);
            }
        }
    }
    if (key == (HKEY)&classFixtureDescription && inst_eq(name, "DriverDesc")) {
        return mock_reg_text(classFixtureDescription, type, data, bytes);
    }
    if (imageInf != NULL && key == (HKEY)&bindingKeys[2] &&
        inst_eq(name, "NTMPDriver") && inst_eq(refreshBinding[2], "different.inf")) {
        return ERROR_FILE_NOT_FOUND;
    }
    if (imageInf != NULL && key == (HKEY)&bindingKeys[1] &&
        inst_eq(name, "InfSection") && padInfSection == NULL) {
        return ERROR_ACCESS_DENIED;
    }
    if (inst_eq(name, "DevLoader") && hostedLoader != NULL) {
        return hostedLoader[0] == '\0' ? ERROR_ACCESS_DENIED :
               mock_reg_text(hostedLoader, type, data, bytes);
    }
    if ((inst_eq(name, "NTMPDriver") && padNtMpDriver != NULL) ||
        (inst_eq(name, "InfSection") && padInfSection != NULL)) {
        const char *value = inst_eq(name, "NTMPDriver") ? padNtMpDriver : padInfSection;
        return mock_reg_text(value, type, data, bytes);
    }
    if (key == padReceiptKey) {
        if (!inst_eq(name, padReceiptId)) {
            return ERROR_FILE_NOT_FOUND;
        }
        return mock_reg_query(padReceipt, sizeof(padReceipt), REG_SZ,
                              type, data, bytes);
    }
    if (key == (HKEY)&xpRefreshReceipt) {
        return mock_reg_text(xpRefreshReceipt, type, data, bytes);
    }
    if (key == serialOldStageKey && inst_eq(name, "rdcuserc.inf")) {
        return mock_reg_text(serialOldStage, type, data, bytes);
    }
    if (key == transactionHandle || key == selectionsHandle ||
        (txFixture && key == journalHandle)) {
        const char *value = NULL;
        DWORD valueType = REG_SZ;
        int i;

        if (key == transactionHandle) {
            if (transactionQuery != ERROR_SUCCESS) {
                return transactionQuery;
            }
            valueType = transactionType;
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
            if (inst_eq(name, "Selection")) {
                if (selectionUnreadable) {
                    return ERROR_ACCESS_DENIED;
                }
                value = selection;
            } else if (inst_eq(name, "Intent")) {
                value = intent;
            } else if (inst_eq(name, "OldHash")) {
                value = oldRecord;
            } else if (inst_eq(name, "FrontOld")) {
                value = frontOld;
            } else if (inst_eq(name, "FrontQueued")) {
                value = frontQueued;
            } else if (inst_eq(name, "ImageOldHash")) {
                value = imageOldRecord;
            } else if (inst_eq(name, "CatalogOldHash")) {
                value = catalogOldRecord;
            } else if (inst_eq(name, "Retiring")) {
                value = retiringValue;
            }
            if (value != NULL && value[0] == '\0') {
                value = NULL;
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
        return mock_reg_query(value, (DWORD)strlen(value) + 1, valueType,
                              type, data, bytes);
    }
    CHECK(key == stagedHandle, "query the opened staging key");
    return ERROR_FILE_NOT_FOUND;
}

static LONG RegEnumKeyExA(HKEY key, DWORD index, char *name, DWORD *len,
                          DWORD *reserved, char *cls, DWORD *clsLen, void *time)
{
    (void)reserved; (void)cls; (void)clsLen; (void)time;
    if (key == cddbFixtureRoot) {
        if (index >= 3) {
            return ERROR_NO_MORE_ITEMS;
        }
        inst_copy(name, cddbFixtureNames[index], *len);
        *len = (DWORD)strlen(name);
        return ERROR_SUCCESS;
    }
    if (key == transactionsHandle && serialOldToken[0]) {
        if (index != 0 || !serialOldStage[0]) {
            return ERROR_NO_MORE_ITEMS;
        }
        inst_copy(name, serialOldToken, *len);
        *len = 8;
        return ERROR_SUCCESS;
    }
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
    if (inst_eq(key, SERIAL_PORTS_NT)) {
        CHECK(root == HKEY_LOCAL_MACHINE && envNow.Nt,
              "the kept COM number table is deleted from HKLM on NT only");
        serialPortsDeletes++;
        if (serialPortsError != ERROR_SUCCESS) {
            return serialPortsError;
        }
        if (!serialPortsTable) {
            return ERROR_FILE_NOT_FOUND;
        }
        serialPortsTable = 0;
        return ERROR_SUCCESS;
    }
    CHECK(!inst_starts(key, "SYSTEM\\CurrentControlSet\\Services\\rdcuser"),
          "nothing else under the rdcuser service key is deleted");
    if (serialKeepEmptyRow && inst_eq(key, INST_DIR_KEY "\\Class\\Drivers\\rdcuser")) {
        CHECK(!serialReceiptPresent && !stageCount && !selection[0] && !serialPortsOwed,
              "prune the serial row after withdrawal and receipt deletion");
        serialKeepEmptyRow = 0;
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, INST_PLACED9X_KEY)) {
        CHECK(!prnReceipt[0] && prnReceiptQuery == ERROR_SUCCESS,
              "the placement key goes only when empty");
        return ERROR_SUCCESS;
    }
    if (inst_eq(key, PRN_KEY_PATH)) {
        CHECK(prnFixture && prnSubkeys == 0 && prnKeyOpen == ERROR_SUCCESS,
              "only a monitor key without subkeys is deleted");
        prnDeletes++;
        if (prnDelete != ERROR_SUCCESS) {
            return prnDelete;
        }
        prnKeyOpen = ERROR_FILE_NOT_FOUND;
        if (prnSwapOnDelete && fx_file(prnDll) != NULL) {
            strcpy(fx_file(prnDll)->sha, oldHash);
        }
        return ERROR_SUCCESS;
    }
    if (root == HKEY_LOCAL_MACHINE && inst_eq(key, INST_MW_KEY)) {
        CHECK(uasMwKeyPresent && !uasMwSaved, "remove only the empty machine key");
        uasMwKeyPresent = 0;
        return ERROR_SUCCESS;
    }
    if (root == cddbFixtureRoot) {
        int i;
        for (i = 0; i < 3; i++) {
            if (inst_eq(key, cddbFixtureNames[i])) {
                cddbFixtureRows[i] = 0;
                return ERROR_SUCCESS;
            }
        }
        return ERROR_FILE_NOT_FOUND;
    }
    if (stalePruneActive) {
        int own = root == HKEY_LOCAL_MACHINE && inst_eq(key, STALE_USB_KEY);

        CHECK(own, "prune only deletes the StaleUsbBindings key");
        if (!own) {
            return ERROR_ACCESS_DENIED;
        }
        staleJournalGone = 1;
        return ERROR_SUCCESS;
    }
    if (inst_starts(key, INST_DIR_KEY "\\Class\\ImageRestart\\")) {
        CHECK(root == HKEY_LOCAL_MACHINE &&
              inst_eq(strrchr(key, '\\') + 1, imageRestart),
              "clear only the marker armed for this image");
        imageRestart[0] = '\0';
        return ERROR_SUCCESS;
    }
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
    if (serialNt && h == journalHandle && inst_eq(n, INF_SERIAL_RECEIPT "1")) {
        if (serialReceiptRefuse) {
            return ERROR_ACCESS_DENIED;
        }
        CHECK(t == REG_BINARY && count == sizeof(serialReceipt), "write the serial receipt in one value");
        memcpy(&serialReceipt, b, count);
        serialReceiptPresent = 1;
        serialReceiptFlushed = 0;
        return ERROR_SUCCESS;
    }
    if (h == serialNewKey) {
        unsigned i;
        for (i = 0; i < 3; i++) {
            if (inst_eq(n, infSerialValues[i]) && t == REG_DWORD && count == sizeof(DWORD)) {
                CHECK(serialReceiptFlushed && (serialReceipt.Flags & INF_SERIAL_RESTART_OWED),
                      "persist restart before carrying the first setting");
                memcpy(&serialNewValues[i], b, sizeof(DWORD));
                serialSetCount++;
                return ERROR_SUCCESS;
            }
        }
        return ERROR_INVALID_DATA;
    }
    if (h == prnPlacedKey && inst_eq(n, PRN_DLL_NAME)) {
        CHECK(count > 0 && t == REG_SZ && b[count - 1] == 0,
              "the monitor receipt is one REG_SZ hash");
        prnReceiptWrites++;
        if (prnReceiptSet != ERROR_SUCCESS) {
            return prnReceiptSet;
        }
        inst_copy(prnReceipt, (const char *)b, sizeof(prnReceipt));
        return ERROR_SUCCESS;
    }
    if (h == hlprRestartKey) {
        DWORD *value = inst_eq(n, "Load") ? &hlprLoadValue : &hlprReplaceValue;
        CHECK(t == REG_DWORD && count == sizeof(*value),
              "helper restart is stored as a DWORD");
        memcpy(value, b, sizeof(*value));
        return ERROR_SUCCESS;
    }
    if (h == uasRunKey && inst_eq(n, uasRunName)) {
        uasRunWrites++;
        if (count >= sizeof(uasRunCommand)) {
            return ERROR_MORE_DATA;
        }
        memcpy(uasRunCommand, b, count);
        uasRunCommand[count] = '\0';
        uasRunEmpty = !uasRunCommand[0];
        uasRunType = t;
        return ERROR_SUCCESS;
    }
    if (h == staleJournal && inst_eq(n, staleId)) {
        staleWrites++;
        inst_copy(staleBackup, (const char *)b, sizeof(staleBackup));
        return ERROR_SUCCESS;
    }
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
static void refresh_foreign_inf(void)
{
    static char foreign[] = "[Version]\r\nProvider=Foreign\r\n";
    FX_FILE *file = fx_file(imageInf);

    file->bytes = foreign;
    file->size = sizeof(foreign) - 1;
    inst_sha256((const unsigned char *)foreign, file->size, file->sha);
}

static LONG RegFlushKey(HKEY h)
{
    if (serialNt && h == journalHandle && serialReceiptPresent) {
        serialReceiptFlushed = 1;
    }
    if (h == HKEY_LOCAL_MACHINE && refreshPending[1][0]) {
        if (refreshLoseInf) {
            refresh_foreign_inf();
            refreshLoseInf = 0;
        }
        if (refreshChangeDriver) {
            padNtMpDriver = "foreign.sys";
            refreshChangeDriver = 0;
        }
    }
    if (h == staleJournal) {
        if (staleFlushFailed) {
            return ERROR_ACCESS_DENIED;
        }
        staleFlushed = 1;
        staleReturned = staleArrives;
    }
    return ERROR_SUCCESS;
}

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
    if (inst_eq(v, "DevicePath")) {
        int i;
        for (i = 0; i < stageCount && !inst_eq(stageName[i], n); i++) {
        }
        if (i >= (int)(sizeof(stageName) / sizeof(stageName[0]))) {
            return 0;
        }
        if (i == stageCount) {
            stageCount++;
        }
        strcpy(stageName[i], n);
        strcpy(stageData[i], v);
        staged9x++;
        inst_copy(stagedFolder, n, sizeof(stagedFolder));
        return 1;
    }
    if (serialNt) {
        int i;
        if (serialCopyFail == 2 && inst_eq(n, "rdcuserc.inf") && inst_starts(v, "own ")) {
            serialCopyFail = 0;
            return 0;
        }
        for (i = 0; i < stageCount && !inst_eq(stageName[i], n); i++) {
        }
        if (i >= (int)(sizeof(stageName) / sizeof(stageName[0]))) {
            return 0;
        }
        if (i == stageCount) {
            stageCount++;
        }
        strcpy(stageName[i], n);
        strcpy(stageData[i], v);
        transactionOpen = ERROR_SUCCESS;
        return 1;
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
    if (serial_old_token(othDriver) && inst_eq(n, "rdcuserc.inf")) {
        serialOldStage[0] = '\0';
    } else if (inst_eq(sub, "Selections")) {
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
    if (serialNt && (inst_eq(n, "oem90.inf") || inst_eq(n, "oem91.inf") ||
                     inst_eq(n, "oem92.inf"))) {
        char actual[65];
        const char *path = inst_eq(n, "oem90.inf") ? serialChildOem :
                           inst_eq(n, "oem91.inf") ? serialParentOem : serialNextOem;
        int r = other_hash(path, actual);
        return r == 1 ? inst_eq(actual, hash) : r;
    }
    if (inst_eq(n, "oem87.inf") || inst_eq(n, "oem88.inf")) {
        char actual[65];
        const char *path = inst_eq(n, "oem87.inf") ? midiOem : midiNewOem;

        return other_hash(path, actual) == 1 && inst_eq(actual, hash);
    }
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

    if (serialNt && inst_starts(path, "C:\\WIN\\inf\\oem9")) {
        if (fx_delete(path)) {
            return 1;
        }
        SetLastError(ERROR_FILE_NOT_FOUND);
        return 0;
    }
    if (mediaDeletionBlocked && inst_eq(path, "C:\\LEGACY\\EFAEE446\\rdcumidi.sys")) {
        SetLastError(ERROR_ACCESS_DENIED);
        return 0;
    }
    if (lockedInf != NULL && inst_eq(path, lockedInf)) {
        SetLastError(ERROR_ACCESS_DENIED);
        return 0;
    }
    if (haveDiskCopy || !envNow.Nt ||
        (releaseFixture && inst_starts(path, "C:\\LEGACY\\"))) {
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
    if (serialNt) {
        if (other_store_holds("oem90.inf", hash) == 1) {
            inst_copy(names, "oem90.inf", cap);
        } else if (other_store_holds("oem91.inf", hash) == 1) {
            inst_copy(names, "oem91.inf", cap);
        } else if (other_store_holds("oem92.inf", hash) == 1) {
            inst_copy(names, "oem92.inf", cap);
        }
        return 1;
    }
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
    if (failCopyTimes > 0) {
        failCopyTimes--;
        attrError = 255;
        return 0;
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
static void step(int state, const char *format, ...)
{
    (void)state;
    lateKept += inst_starts(format, "Kept the newer RDC staged UAS INF:");
    lateRollbackIndexFailed += inst_eq(format,
        "The driver index could not be rebuilt after UAS INF rollback");
}

static int carriesTb;

static int fixture_part_carried(int part)
{
    return part == INST_PART_UAS ? carriesUas : carriesTb && inst_part_carried(part);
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
static int go_on(void)
{
    refreshWaits++;
    return !imageCancel && (!refreshCancel || !refreshCalls);
}

static UINT GetWindowsDirectoryA(char *p, UINT cap)
{ inst_copy(p, "C:\\WIN", cap); return strlen(p); }
static int fn_unstage_row(int row, const char *token, const char *hash,
                          const char *name, const char *keep, const char *childHash, int *gone);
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
static char lastDirRemoved[INST_PATH_CHARS];
static int remove_dir(const char *p)
{
    inst_copy(lastDirRemoved, p, sizeof(lastDirRemoved));
    if (releaseFixture && inst_eq(p, releaseMedia)) {
        mediaPurges++;
    }
    if (!offerPruned[0]) { inst_copy(offerPruned, p, sizeof(offerPruned)); }
    if (inst_eq(p, "C:\\RDC\\USBDRV\\storage\\RDC-STG")) { subRemoved = 1; }
    if (inst_eq(p, "C:\\RDC\\CLASS")) { classRemoved = subRemoved; }
    return 1;
}
#undef RemoveDirectoryA
#define RemoveDirectoryA remove_dir
static int find_inf_9x(WIN32_FIND_DATAA *data, const char *name)
{
    char path[INST_PATH_CHARS];
    FX_FILE *f;

    join(path, sizeof(path), otherInfDir, name);
    f = fx_file(path);
    if (f == NULL || f->state == 0) {
        return 0;
    }
    data->dwFileAttributes = 0;
    data->nFileSizeHigh = 0;
    data->nFileSizeLow = f->size;
    data->cAlternateFileName[0] = '\0';
    inst_copy(data->cFileName, name, sizeof(data->cFileName));
    return 1;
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
    if (inst_eq(glob, unaCabsGlob)) {
        return unaFixtureCabs ? (HANDLE)6 : INVALID_HANDLE_VALUE;
    }
    if (inst_eq(glob, "C:\\WIN\\inf\\oem*.inf")) {
        if (restageFixture && inStore) {
            inst_copy(data->cFileName, restageOemChanged ? "oem2.inf" : "oem1.inf",
                      sizeof(data->cFileName));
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
        for (find9x = 0; find9x < sizeof(otherInfNames) / sizeof(otherInfNames[0]);
             find9x++) {
            if (find_inf_9x(data, otherInfNames[find9x])) return (HANDLE)2;
        }
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (!envNow.Nt && inst_eq(glob, "C:\\WIN\\INF\\*.INF")) {
        if (file_state("C:\\WIN\\INF\\rdcuser9.inf") == 1) {
            memset(data, 0, sizeof(*data));
            inst_copy(data->cFileName, "rdcuser9.inf", sizeof(data->cFileName));
            return (HANDLE)7;
        }
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (envNow.Nt && inst_eq(glob, "C:\\WIN\\inf\\*.inf")) {
        if (releaseFixture) {
            SetLastError(ERROR_FILE_NOT_FOUND);
            return INVALID_HANDLE_VALUE;
        }
        data->dwFileAttributes = 0;
        if (file_state(sweepUas) == 1) {
            inst_copy(data->cFileName, "oem21.inf", sizeof(data->cFileName));
        } else if (file_state(sweepXhci) == 1) {
            inst_copy(data->cFileName, "oem22.inf", sizeof(data->cFileName));
        } else {
            SetLastError(ERROR_FILE_NOT_FOUND);
            return INVALID_HANDLE_VALUE;
        }
        return (HANDLE)3;
    }
    if (!inst_eq(glob, "C:\\RDC\\USBDRV\\storage\\RDC-STG\\*.inf")) {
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
    if (h == (HANDLE)2) {
        while (++find9x < sizeof(otherInfNames) / sizeof(otherInfNames[0])) {
            if (find_inf_9x(data, otherInfNames[find9x])) return 1;
        }
    }
    if (h == (HANDLE)3 && inst_eq(data->cFileName, "oem21.inf") && file_state(sweepXhci) == 1) {
        inst_copy(data->cFileName, "oem22.inf", sizeof(data->cFileName));
        return 1;
    }
    SetLastError(h == (HANDLE)4 && releaseFindFault ? ERROR_ACCESS_DENIED :
                 ERROR_NO_MORE_FILES);
    return 0;
}
static void FindClose(HANDLE h) { (void)h; }
static int boot_mark(unsigned long *nonce)
{
    *nonce = 42;
    uasNoncePresent = 1;
    return 1;
}

static void atom_release(const char *name)
{
    CHECK(inst_eq(name, INST_UNA_ATOM_PREFIX "0000002A"),
          "release only the disk check nonce, preserving shared helper atoms");
    uasNoncePresent = 0;
}
static int fn_front_begin(const FNCTX *c);
static int fn_front_by_windows(void);
static int fn_front_paths(char path[2][INST_PATH_CHARS]);
static int fn_front_installed_9x(const char *win, const char *inf);
static int fn_front_inf_owned_9x(const char *text);
static int stor_inf_paths(int i, char *to, char *old);
static int stor_infs_drop(void);
static int stor_infs_forget(void);
static int pdr_install_real_row(const INST_PDR *p);
static int pdr_install_row(const INST_PDR *p)
{
    bridgeRuns += p == &instPdr[INST_PDR_UAS];
    return !lateFixture || p != &instPdr[INST_PDR_UAS] || pdr_install_real_row(p);
}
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
static int helper_ready(void) { return !refreshUnavailable; }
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
static int fn_flush(const char *p) { (void)p; return txFixture || releaseFixture || frontLocked || lateFixture; }
static int fn_withdraw_storage(const FNCTX *c);
static int fn_record(int row, const char *phase, const char *n, FNCTX *c);
static int fn_carried(int row);
static int fn_recover_row(int row, int *hold);
static int fn_decode(const char *v, FNCTX *c);
static int fn_record_tx(int row, const char *phase, const char *name, FNCTX *c);
static int fn_value(int row, const char *phase, const char *name, char *v, size_t cap);
static int fn_value_tx(int row, const char *phase, const char *name,
                       char *v, size_t cap);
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
static const char *fn_media_inf(const char *dir, const char *name, int row,
                                int retry, char *unread, int *members);
static const char *flatList = "RDCUINST.LST";
static const char *flatOld = "RDCUINST.OLD";
static const char *flatWork = "RDCUINST.NEW";
static INST_IDLIST fnGamepadIds;
static int have_disk_offer(const char *local, const char *rel);
static const char *have_disk_rel(const char *local, const char *rel);
static int stor_outcome(void);
static int stor_nusb_detected(void);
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
static const char *package_file_rel(const char *rel);
#include "ext_eng_pkg_path.h"

static int fixture_pkg_path(const char *name, char *path, size_t cap)
{
    if (root[0]) {
        return pkg_path(name, path, cap);
    }
    /* Smaller fixtures use a flat media directory without a package root. */
    join(path, cap, pkgDir, name);
    return 1;
}
#define pkg_path fixture_pkg_path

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
    if (file_exists(path, NULL)) return FILE_ATTRIBUTE_NORMAL;
    if (haveDiskCopy) SetLastError(ERROR_FILE_NOT_FOUND);
    return 0xFFFFFFFFUL;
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
static int hlpr_service_state(int *status)
{
    if (status != NULL) {
        *status = hlprStatus;
    }
    return hlprState;
}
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
static const char *rebindSys, *imageLiveInf[2];
static int rebindRow, rebindLostOwner;
static int x98_place_9x(void) { return 0; }
static int packageImageVersion;
static int storageImageVersion;     /* the one in place; the package's is 3 */
static int file_version(const char *p, INST_U32 *v)
{
    if (!file_exists(p, NULL)) {
        return 0;
    }
    if (storageImageVersion && strrchr(p, '\\') != NULL &&
        inst_eq(strrchr(p, '\\') + 1, "rdcumsc.sys")) {
        memset(v, 0, 4 * sizeof(*v));
        v[1] = inst_starts(p, "C:\\WIN\\") ? storageImageVersion : 3;
        return 1;
    }
    if (packageImageVersion && inst_eq(p, "C:\\PKG\\98-me\\rdcuxhci.sys")) {
        return inst_ver_parse(XHCIINST_VERSION, v);
    }
    if (offeredImageVersion && installedImageVersion && strrchr(p, '\\') != NULL &&
        (inst_eq(strrchr(p, '\\') + 1, "rdcumidi.sys") ||
         inst_eq(strrchr(p, '\\') + 1, INST_AUDIO_SYS))) {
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

    imageInfCopies += image_inf_path(src) || image_inf_path(dst);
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
    if (restageFixture && row == INST_FN_UAS && file_state(selectedPath) == 1) {
        strcpy(c->Hash, fx_file(selectedPath)->sha);
    } else {
        strcpy(c->Hash, oldHash);
    }
    strcpy(c->ImageHash, selectedImageHash);
    c->Mode = 'S';
    return 1;
}
static DWORD GetTickCount(void) { return 0; }
static void Sleep(DWORD ms) { (void)ms; sleepCalls++; }
static DWORD fixture_wait_install(DWORD ms) { (void)ms; waitCalls++; return 0; }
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
        if (c->Row == INST_FN_GAMEPAD || c->Row == INST_FN_MIDI ||
            c->Row == INST_FN_SERIAL) {
            stageCount = inStore = 0;
        }
        own_variant(c->Path, ".FBO", c->Backup, sizeof(c->Backup));
        return other_hash(c->From, c->Hash) == 1;
    }
    return 0;
}
static int boot_ordinary_ok(int touch) { return touch; }
static HANDLE runGuard;
static int guardBusy, guardAttemptsUntilFree, relaunchWaited;
static int run_guard_acquire(int quiet)
{
    (void)quiet;
    if (guardBusy) {
        return INST_GUARD_BUSY;
    }
    if (guardAttemptsUntilFree) {
        guardAttemptsUntilFree--;
        return INST_GUARD_BUSY;
    }
    runGuard = (HANDLE)1;
    return INST_GUARD_TAKEN;
}
static int run_guard_take(void)
{
    return run_guard_acquire(0) == INST_GUARD_TAKEN;
}
static void run_guard_give(void) { runGuard = NULL; }
static int ntw_window_reading(void) { return 1; }
static void ntw_out(const char *text) { (void)text; }
static void ntw_log(const char *text) { (void)text; }
static int ntw_ask(int kind, const char *text, int retry, int defaultYes,
                   char *answer, size_t cap)
{
    (void)kind; (void)text; (void)retry; (void)defaultYes; (void)answer; (void)cap;
    return 0;
}
static int wwdmFound = 1;
int inst_wwdm_check(int kind, char *msg, size_t mcap, char *log, size_t lcap)
{
    (void)kind;
    inst_copy(log, "", lcap);
    if (wwdmFound) return WWDM_FOUND;
    inst_copy(msg, "no rdc-winwdm", mcap);
    return WWDM_NO_KEY;
}
static const char *wwdmVersion95 = "1.7";   /* NULL: not read */
int inst_wwdm_version_95(char *text, size_t cap)
{
    inst_copy(text, wwdmVersion95 != NULL ? wwdmVersion95 : "", cap);
    return inst_wwdm_version_from(text, WWDM_95_MAJOR, WWDM_95_MINOR);
}
int inst_ntw_run(NTW_RUN *r, const NTW_FRONT *f)
{
    (void)r; (void)f;
    ntwCalls++;
    return 0;
}
int inst_ntw_prepare(NTW_RUN *r, const NTW_FRONT *f, NTW_PREPARED **held,
                     NTW_CHOICES_STATE *choices)
{
    (void)r; (void)f; (void)held; (void)choices;
    return INST_EXIT_REFUSED;
}
int inst_ntw_confirm(const NTW_RUN *r, const NTW_FRONT *f,
                     const NTW_PREPARED *held)
{
    (void)r; (void)f; (void)held;
    return INST_EXIT_REFUSED;
}
int inst_ntw_apply(NTW_RUN *r, const NTW_FRONT *f, NTW_PREPARED *held)
{
    (void)r; (void)f; (void)held;
    return INST_EXIT_REFUSED;
}
void inst_ntw_discard(NTW_PREPARED *held) { (void)held; }
#include "ext_ntwf_body.h"
static int holdRefused;
static int mk_hold_acquire(void) { holdCount++; return !holdRefused; }
static void mk_hold_release(void) { releaseCount++; }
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
    if (releaseFixture && !serialNt && inst_fn_release(row)) {
        inst_copy(v, inst_eq(name, "Selection") ? releaseSelection[row] : "", cap);
        return v[0] != '\0';
    }
    if (txFixture) {
        const char *text = NULL;

        if (storageFixture && row == INST_FN_STORAGE) {
            return fn_value_tx(row, phase, name, v, cap);
        }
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
    if (inst_eq(name, "PortsOwed")) {
        CHECK(row == INST_FN_SERIAL && envNow.Nt, "only the NT serial row owes the COM number table");
        if (v != NULL && serialOwedFail) {
            return 0;
        }
        serialPortsOwed = v != NULL;
        return 1;
    }
    if (inst_starts(name, "InfRefresh:")) {
        int i = atoi(name + sizeof("InfRefresh:") - 1);
        CHECK(i > 0 && i < 6, "the refresh journal records a device instance");
        if (v == NULL && refreshClearFails) {
            return 0;
        }
        inst_copy(refreshPending[i], v == NULL ? "" : v, sizeof(refreshPending[i]));
        return 1;
    }
    if (releaseFixture && !serialNt && inst_fn_release(row)) {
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
static int fn_undo_io(void *ctx)
{
    FNCTX *c = (FNCTX *)ctx;

    if (serialNt || (storageFixture && c->Row == INST_FN_STORAGE)) {
        fnRecovered++;
        return !frontUndoFails && fn_recover(ctx, "undo");
    }
    return fn_recover_io(ctx);
}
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

static void recorded_dir(char *text, size_t cap)
{
    if (txFixture) {
        inst_copy(text, installDirStatus == ERROR_SUCCESS ? installDir : "", cap);
    } else {
        inst_copy(text, classOwned ? toolDir : dir, cap);
    }
}
static int arpAbsent;   /* a first install that stopped before its end */
static int arp_listed(void) { return !arpAbsent; }
static void movefrom_get(char *text, size_t cap)
{ inst_copy(text, txFixture || classOwned ? oldToolDir : "", cap); }
static int fn_begin_image_tx(FNCTX *c, int catalog, char *image, char *backup, char *old);
static int fn_begin_image(FNCTX *c, int catalog, char *image, char *backup, char *old)
{ return (storageFixture || uasRestageFixture || (txFixture && c->Row == INST_FN_AUDIO)) &&
         fn_begin_image_tx(c, catalog, image, backup, old); }
static void usb_apply(int include) { (void)include; }
static void plan(void) {}
static int scan(void)
{
    scanCalls++;
    if (restageUnplug) {
        devs[0].Present = 0;
    }
    if (restageStoreChanged) {
        CHECK(CopyFileA("C:\\LOCAL\\rdcuas.sys", "C:\\STORE\\rdcuas.sys", 0),
              "Windows updates the stored SYS during the staging rescan");
    }
    if (restageUnreadOnScan) {
        restageStoreUnread = 1;
    }
    return lastScanOk = scanOk;
}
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
static int restage_listed(const char *id)
{
    int i;

    for (i = 0; i < restageDevCount; i++) {
        if (inst_eq(id, restageDevId[i])) {
            return 1;
        }
    }
    return 0;
}
static int package_identity(char *id, size_t cap)
{
    inst_copy(id, "test-release", cap);
    return 1;
}
static int restage_write(void)
{
    if (!restageRecords && restageOem[INST_INF_UAS][0] && !restageNew[INST_INF_UAS][0]) {
        restageRecords++;
    } else {
        restageWrites++;
    }
    return 1;
}
static int restage_result_ok(const DEVREC *d, int inf) { return d->Done && d->Inf == inf; }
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
    if (imageInf != NULL && inst_eq(path, imageInf)) {
        inst_copy(out, imageInfShort, cap);
        return;
    }
    if (imageInfMedia != NULL && inst_eq(path, imageInfMedia)) {
        inst_copy(out, imageInfSource, cap);
        return;
    }
    inst_copy(out, strstr(path, "Consortiumrdcupad9.inf") != NULL ?
              "C:\\WIN\\INF\\OTHER\\RETROD~2.INF" : path, cap);
}
static const char *serialEnumMfg;
static int keygone_ours(const DEVREC *d)
{
    return inst_keygone_ours9x(d->Id, serialEnumMfg);
}

static int driver_key_path(const DEVREC *d, char *path, size_t cap)
{
    if (refreshActive) {
        return inst_driver_key_path(path, cap, envNow.Nt, d->Driver);
    }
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

static int replace_image_nt(const char *src, const char *dst, int *replaced);
static int sys_9x_entry(const char *dst, const char *tmp);
static int fn_apply_image(int row, const char *inf, const char *oem);
static int inf_only_prior(const char *name, const char *text, DWORD bytes);
static int fn_apply_flat_file(const char *rel, char *source);
static int fn_apply_serial_port_9x(const char *win);
static int serial_port_blocked_9x(int report);
static int serial_inf_shipped(const char *hash);
static int serial_image_file_9x(const char *win, const char *dir, int list);
static int serial_adapter_binding_9x(const DEVREC *d);
static int serialPortBlocked;
static int serial_port_file_9x(const char *win, int list);
static int inf_only_serial_sweep(int clear);
static int fn_serial_ports_there(void);
static int fn_serial_ports_remove(void);
static int file_remove_9x(const char *path, const char *fn, int list, const char *proof);
static int fn_apply_monitor_9x(const char *dst);
static int fn_apply_result(const char *image, int state);
static int fn_gamepad_result(int state);
static void release_text(const char *path, char *text, const char *hash);
static int project_offer_9x(const char *rel, const char *inf);
static void refresh_dev(int index, const char *binding, int present);
static void refresh_end(void);
static void refresh_reset(int nt);
static const char *fn_9x_offer(int row);
static const char *fn_copy_inf(const char *dir, const char *name, int row);
static void fn_gamepad_9x(void);
static int fn_available(int row);
static int ehciNone9x, pfwOnly;
static const char *vmdLeft;
static int vmd_waits(void) { return 0; }
static int tb_there(void) { return 0; }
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
    (void)type; (void)bytes;
    if (serialNt && inst_eq(value, "ClassGUID")) {
        inst_copy(text, serialClassSet || serialInstalled ? INF_MULTIPORT_GUID : INF_PORTS_GUID, cap);
        return 1;
    }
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
    if (serialCompat && serialClassSet && !serialInstalled && inst_eq(id, "1") &&
        serialCompat != 3) {
        return serialCompat == 1 ? 0 : -1;
    }
    strcpy(driver, serialNt && inst_starts(id, "RDCUSER\\PORT\\") ? "2" : id);
    return 1;
}
static void dev_driver_values(DEVREC *d)
{
    int i;
    for (i = 0; i < devCount; i++) {
        if (inst_eq(d->Id, devs[i].Id)) {
            d->InfPathState = devs[i].InfPathState;
            if (imageSecondUnread && i == 1 && d->InfPathState < 0) {
                imageUnreadReads++;
            }
            if (padLiveInf != NULL && inst_eq(d->Id, "owned")) {
                inst_copy(d->InfPath, padLiveInf, sizeof(d->InfPath));
                d->InfPathState = 1;
            } else if (i < 2 && imageLiveInf[i] != NULL) {
                inst_copy(d->InfPath, imageLiveInf[i], sizeof(d->InfPath));
                d->InfPathState = 1;
            } else {
                strcpy(d->InfPath, devs[i].InfPath);
            }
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
    if (padLiveInf != NULL) {
        padLiveInf = "oem41.inf";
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
static BOOL fixture_compatible_node(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type,
                                    DWORD index, SP_DRVINFO_DATA_A *node)
{
    (void)set; (void)data; (void)node;
    return type == INST_SPDIT_COMPATDRIVER && index == 0;
}

static void uas_routines(void) {}
static struct {
    BOOL (*GetSel)(HDEVINFO, SP_DEVINFO_DATA *, SP_DRVINFO_DATA_A *);
    void *(*OpenInf)(const char *, const char *, DWORD, unsigned *);
    void (*CloseInf)(void *);
} uasApi;
static int selectedExcluded, selectedInstalled;
static DWORD selectedFlags;
static char selectedPathSeen[INST_PATH_CHARS];

static BOOL selected_params(HDEVINFO set, SP_DEVINFO_DATA *d, SP_DEVINSTALL_PARAMS_A *ip)
{
    (void)set; (void)d;
    ip->FlagsEx = 0x00000800UL;
    return 1;
}

static BOOL selected_set(HDEVINFO set, SP_DEVINFO_DATA *d, SP_DEVINSTALL_PARAMS_A *ip)
{
    (void)set; (void)d;
    selectedExcluded = (ip->FlagsEx & 0x00000800UL) != 0;
    selectedFlags = ip->Flags;
    inst_copy(selectedPathSeen, ip->DriverPath, sizeof(selectedPathSeen));
    return 1;
}

static BOOL selected_get(HDEVINFO set, SP_DEVINFO_DATA *d, SP_DRVINFO_DATA_A *drv)
{
    (void)set; (void)d;
    return drv->cbSize == sizeof(*drv);
}

static BOOL selected_detail(HDEVINFO set, SP_DEVINFO_DATA *d, SP_DRVINFO_DATA_A *drv,
                            SP_DRVINFO_DETAIL_DATA_A *detail, DWORD size, DWORD *need)
{
    (void)set; (void)d; (void)drv; (void)size; (void)need;
    inst_copy(detail->InfFileName, selectedPathSeen, sizeof(detail->InfFileName));
    return 1;
}

static BOOL selected_call(DI_FUNCTION fn, HDEVINFO set, SP_DEVINFO_DATA *d)
{
    (void)set; (void)d;
    selectedInstalled += fn == DIF_INSTALLDEVICE;
    return 1;
}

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
    if (serialNt && inst_eq(name, "msports.dll")) {
        return (HMODULE)2;
    }
    CHECK(inst_eq(name, "crypt32.dll"), "load the system CryptoAPI library");
    return (HMODULE)1;
}
static LONG WINAPI serial_com_open(HANDLE *db)
{
    *db = (HANDLE)3;
    return ERROR_SUCCESS;
}

static LONG WINAPI serial_com_release(HANDLE db, DWORD port)
{
    CHECK(db == (HANDLE)3 && port == 5 && !serialInstalled && serialPortName,
          "release the old parent's COM claim before starting the adapter");
    CHECK(serialReceiptFlushed && (serialReceipt.Flags & INF_SERIAL_RELEASE_ATTEMPTED),
          "persist release attempt before calling ComDB");
    serialReleased++;
    return serialReleaseError ? ERROR_ACCESS_DENIED : ERROR_SUCCESS;
}

static LONG WINAPI serial_com_close(HANDLE db)
{
    CHECK(db == (HANDLE)3, "close the opened COM name database");
    return ERROR_SUCCESS;
}

typedef void (*FIXTURE_PROC)(void);
static FIXTURE_PROC GetProcAddress(HMODULE lib, const char *name)
{
    if (lib == (HMODULE)5) {
        if (inst_eq(name, "GetFileTime")) { return (FIXTURE_PROC)fake_get_file_time; }
        if (inst_eq(name, "SetFileTime")) { return (FIXTURE_PROC)fake_set_file_time; }
        if (inst_eq(name, "GetSystemTimeAsFileTime")) { return (FIXTURE_PROC)GetSystemTimeAsFileTime; }
        return NULL;
    }
    if (lib == (HMODULE)2) {
        if (inst_eq(name, "ComDBOpen")) { return (FIXTURE_PROC)serial_com_open; }
        if (inst_eq(name, "ComDBReleasePort")) { return (FIXTURE_PROC)serial_com_release; }
        if (inst_eq(name, "ComDBClose")) { return (FIXTURE_PROC)serial_com_close; }
        return NULL;
    }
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
static int legacyReceipt;
static DWORD legacyMade;
static int legacyFolderRemoved;
static int legacyMadeWrites;
static int other_key_exists(int set)
{
    if (set == INST_SET_EXT && othDriver == NULL) return legacyReceipt;
    if (set != INST_TRUST_FD && othDriver == NULL) return 0;
    if (set == INST_TRUST_FD) {
        return trustReadFault ? -1 : certOwned != 0;
    }
    return set == INST_SET_EXT && stageCount != 0;
}
static int other_trust_remove(int set)
{
    /* Legacy FREE certificate removal is outside this fixture's trust store. */
    if (set == INST_SET_FREE) { return 1; }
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

static void upg_log(const char *line)
{
    (void)line;
}

static int flatCopyFixture;
static int flatListCopies, flatNtCopies, flatNtFlushes;
static char flatCommitted[4096];

/* The name below the staging folder when path is in it, else NULL. */
static const char *flat_work_name(const char *path)
{
    char work[INST_PATH_CHARS];
    size_t n;

    if (!flatCopyFixture) return NULL;
    join(work, sizeof(work), toolDir, flatWork);
    n = strlen(work);
    return strlen(path) > n && _strnicmp(path, work, n) == 0 &&
           path[n] == '\\' ? path + n + 1 : NULL;
}

/* 1 when the list as last committed to the disk has a line for name. */
static int flat_line_committed(const char *name)
{
    const char *p = flatCommitted;
    size_t n = strlen(name);

    while (p != NULL && *p != '\0') {
        if (_strnicmp(p, name, n) == 0 && strchr("|\r\n", p[n]) != NULL &&
            p[n] != '\0') return 1;
        p = strchr(p, '\n');
        if (p != NULL) p++;
    }
    return 0;
}

int inst_jrnw_copy(const char *from, const char *to, int failIfExists, int nt)
{
    const char *name = flat_work_name(to);

    if (name != NULL) {
        CHECK(flat_line_committed(name),
              "a file's line is on the disk before the file is copied");
        flatListCopies++;
        if (nt) flatNtCopies++;
    }
    return CopyFileA(from, to, failIfExists);
}

int inst_jrnw_flush_name(const char *path, int nt)
{
    if (nt && flat_work_name(path) != NULL) flatNtFlushes++;
    return 1;
}

int inst_jrnw_delete_uas_9x(const char *path, void (*log)(const char *))
{
    FX_FILE *f;
    int gone;
    char *text = wininit_text(wininitIni, &gone);
    int queued = (text != NULL || gone) &&
        inst_jrn_wininit_add_uas(text, path, wininitQueued, sizeof(wininitQueued));

    (void)log;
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
static int uasServiceUnreadable, uasServiceOpens, otherServiceOpens;

static SC_HANDLE OpenServiceA(SC_HANDLE scm, const char *name, DWORD access)
{
    (void)scm;
    (void)access;
    if (cddbFixture && !inst_eq(name, "rdcuas")) {
        otherServiceOpens++;
        SetLastError(ERROR_SERVICE_DOES_NOT_EXIST);
        return NULL;
    }
    CHECK(inst_eq(name, "rdcuas"), "withdrawal opens only the UAS service");
    uasServiceOpens++;
    attrError = uasServiceUnreadable ? ERROR_ACCESS_DENIED : ERROR_SERVICE_DOES_NOT_EXIST;
    if (uasServiceUnreadable) {
        return NULL;
    }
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
/* steps_9x names the other USB 3 driver Setup keeps; no box is read here. */
int inst_eng_stk_keeps(void) { return 0; }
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
    if (inst_eq(path, INST_PLACED9X_KEY)) {
        *outKey = prnPlacedKey;
        return ERROR_SUCCESS;
    }
    if (inst_eq(path, hlprRestartPath)) {
        CHECK(opt == REG_OPTION_VOLATILE && access == KEY_SET_VALUE,
              "helper restart values expire at boot");
        *outKey = hlprRestartKey;
        return ERROR_SUCCESS;
    }
    if (inst_eq(path, INST_TRAY_RUN_KEY)) {
        *outKey = uasRunKey;
        return ERROR_SUCCESS;
    }
    if (inst_eq(path, STALE_USB_KEY)) {
        *outKey = staleJournal;
        return ERROR_SUCCESS;
    }
    if (inst_eq(path, PAD_STATE)) {
        *outKey = padReceiptKey;
        return ERROR_SUCCESS;
    }
    if (inst_starts(path, INST_DIR_KEY "\\Class\\ImageRestart\\")) {
        CHECK(opt == REG_OPTION_VOLATILE && access == KEY_READ,
              "the image restart latch expires at reboot");
        if (imageMarkerDenied) {
            return ERROR_ACCESS_DENIED;
        }
        inst_copy(imageRestart, strrchr(path, '\\') + 1, sizeof(imageRestart));
    }
    if (inst_eq(path, PAD_PENDING)) {
        CHECK(opt == REG_OPTION_VOLATILE && access == KEY_READ,
              "the SetupAPI restart record clears when the hive unloads");
        padPending = 1;
    }
    *outKey = journalHandle;
    return ERROR_SUCCESS;
}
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
    inst_copy(dest, videoFixture && envNow.Major == 5 ? "oem41.inf" : "camera.inf", cap);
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
{
    if (videoFixture && inst_eq(inf, INST_VID_INF) && name != NULL) {
        inst_copy(videoRecorded, name, sizeof(videoRecorded));
        return 1;
    }
    CHECK(0, "the INF must not be recorded");
    return 0;
}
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
static int copyWorkCreated, flatCopyFixture;
static char flatJournal[2][4096];
static const char flatJournalPath[] = "ext-eng-flat-journal.tmp";

static FILE *flat_journal_open(const char *path, const char *mode)
{
    char journal[INST_PATH_CHARS];

    join(journal, sizeof(journal), toolDir, flatWork);
    join(journal, sizeof(journal), journal, flatList);
    if (flatCopyFixture && inst_eq(path, journal)) {
        /* MSVC 6 tmpfile writes at the drive root. */
        return fopen(flatJournalPath, "w+b");
    }
    return fopen(path, mode);
}

/* _commit's place: what the disk holds of the list from here on. */
static int flat_list_commit(int fd)
{
    FILE *f;
    size_t n;

    (void)fd;
    if (!flatCopyFixture) return 0;
    f = fopen(flatJournalPath, "rb");
    CHECK(f != NULL, "read the committed flat-copy journal");
    if (f == NULL) return -1;
    n = fread(flatCommitted, 1, sizeof(flatCommitted) - 1, f);
    flatCommitted[n] = '\0';
    fclose(f);
    return 0;
}

static int flat_journal_close(FILE *stream)
{
    size_t n;
    char hash[65];
    char journal[INST_PATH_CHARS];
    FX_FILE *file;
    int result;

    if (flatCopyFixture) {
        rewind(stream);
        n = fread(flatJournal[haveDiskCopy], 1,
                  sizeof(flatJournal[haveDiskCopy]) - 1, stream);
        CHECK(feof(stream) && !ferror(stream), "read the staged flat-copy journal");
        flatJournal[haveDiskCopy][n] = '\0';
        CHECK(strcmp(flatCommitted, flatJournal[haveDiskCopy]) == 0,
              "the whole list is on the disk before the copy is put in place");
        CHECK_EQ(flatNtFlushes, flatNtCopies, "every NT copy is on the disk before the list ends");
        flatCommitted[0] = '\0';
        inst_sha256((const unsigned char *)flatJournal[haveDiskCopy], n, hash);
        join(journal, sizeof(journal), toolDir, flatWork);
        join(journal, sizeof(journal), journal, flatList);
        file = fx_add(journal, hash);
        CHECK(writtenCount < sizeof(writtenBytes) / sizeof(writtenBytes[0]),
              "fixture space for immutable journal bytes");
        file->bytes = _strdup(flatJournal[haveDiskCopy]);
        if (file->bytes != NULL) {
            writtenBytes[writtenCount++] = (char *)file->bytes;
        }
        file->size = (DWORD)n;
    }
    result = fclose(stream);
    if (flatCopyFixture) {
        CHECK(remove(flatJournalPath) == 0, "remove the staged flat-copy fixture journal");
    }
    return result;
}

static int CreateDirectoryA(const char *dir, void *attributes)
{
    (void)dir;
    (void)attributes;
    copyWorkCreated = 1;
    return flatCopyFixture;
}
static int make_flat_copy(void);
static int devicepath_write(const char *dir);
static int dpLeftOff;
static int devicepath_update(const char *dir)
{
    if (flatCopyFixture || retryDevicePath) { return devicepath_write(dir); }
    CHECK(0, "the up-to-date copy requires no DevicePath withdrawal");
    return 0;
}
static int legacy_dir(char *p, size_t n);
static int placed9x_forget(const char *fn);
static void local_remove(const char *p);
static int fn_remove_needed(int row);
static int cls_unit_copied(int u, int k);
static int vid_leave_copy(void);
static void vid_stage(void);
static void cls_stage(void);
static int make_local_copy(void)
{
    int row = fnReleaseRow;
    if (!envNow.Nt) {
        return make_flat_copy();
    }
    CHECK(inst_fn_release(row), "copy loop scopes media to the current row");
    mediaCopies[row]++;
    sprintf(srcDir, "C:\\MEDIA\\%s", instFn[row].Id);
    return row != releaseCopyFailure;
}

static int fn_9x_offer_fits(const char *dir, const char *rel);
static int devicepath_compose(const char *list, const char *rootDir,
                              const char *addDir, char *out, size_t cap, int mode);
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
static const char *inf_only_nt_name(int row);
static int fn_apply_older_inf(const char *old, const char *current);
static const char *first_hw(const DEVREC *d);
static int dev_has_id(const DEVREC *d, const char *id);
#define INST_INSTALLFLAG_FORCE 0x00000001UL
static void inf_only_refresh_nt(int row, const char *inf, const char *oem);
static int inf_only_refresh_9x(int row, const char *inf);
static int inf_only_pending_values(int row, int action);
static const char *inf_only_leaf(const char *path);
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

static FARPROC class_fixture_proc(const char *name);

static FARPROC proc(void *module, const char *dll, const char *name)
{
    (void)module;
    CHECK(inst_eq(dll, "setupapi"), "look up OEM INF metadata in SetupAPI");
    if (inst_starts(name, "SetupDiGetActualSection") ||
        inst_starts(name, "SetupFind") || inst_starts(name, "SetupGetStringField") ||
        inst_starts(name, "SetupGetIntField")) {
        return class_fixture_proc(name);
    }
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
    if (refreshFail || (index == 2 && imageSecondFailure)) {
        return 0;
    }
    *reboot = refreshReboot;
    if (index == 1 && imageSecondUnread) {
        devs[1].InfPathState = -1;
    }
    if (!refreshNoReadback && rebindSys != NULL && !*reboot) {
        char from[INST_PATH_CHARS], to[INST_PATH_CHARS];

        join(from, sizeof(from), "C:\\STORE", rebindSys);
        join(to, sizeof(to), "C:\\WIN\\System32\\Drivers", rebindSys);
        if (!CopyFileA(from, to, 0)) {
            return 0;
        }
        imageLiveInf[index - 1] = "oem42.inf";
    } else if (!refreshNoReadback) {
        refreshBinding[index] = "oem41.inf";
    }
    return 1;
}
#define INST_DI_DONOTCALLCONFIGMG 0x00020000UL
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
    CHECK(!!(ip->Flags & INST_DI_DONOTCALLCONFIGMG) == !devs[0].Present,
          "absent devices install without calling Configuration Manager");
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
    CHECK(fn == DIF_INSTALLDEVICE && (envNow.Major < 6 || !devs[0].Present) &&
          refreshSelected == refreshBuilt, "NT 5.x installs the selected driver");
    return refresh_install(refreshInstance, refreshInf, &restart);
}
static BOOL refresh_di_install(HWND owner, HDEVINFO set, SP_DEVINFO_DATA *data,
                               SP_DRVINFO_DATA_W *driver, DWORD flags, BOOL *reboot)
{
    (void)owner; (void)set; (void)data;
    CHECK(envNow.Major >= 6 && devs[0].Present && driver->cbSize == sizeof(*driver) &&
          flags == 0 && refreshSelected == refreshBuilt,
          "Vista and later install one explicitly selected driver node");
    return refresh_install(refreshInstance, refreshInf, reboot);
}
static int helper_job(int job, const DEVREC *d, const char *inf, int force,
                      INST_DI_RESULT *r)
{
    int index;

    (void)r;
    if (job == INST_DI_INDEX) {
        lateIndexCalls++;
        CHECK(d == NULL && inf == NULL && !envNow.Nt, "indexing names no device");
        lateIndexParent = file_state("C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuas.inf");
        CHECK(file_state("C:\\WIN\\INF\\rdcuasio.inf") == 1 &&
              file_state("C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcuasio.pdr") == 1,
              "the IOS INF and image exist before indexing");
        if (lateIndexFail > 0) {
            lateIndexFail--;
            return INST_DI_V_NONE;
        }
        return INST_DI_V_PROBED;
    }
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
    if (imageInf != NULL) {
        FX_FILE *media = fx_file(imageInfMedia);
        FX_FILE *installed;

        CHECK(inst_eq(inf, imageInfSource) && refreshPending[index][0],
              "helper gets the package short path and the device has a receipt");
        installed = fx_add(imageInf, media->sha);
        installed->bytes = media->bytes;
        installed->size = media->size;
        if (imageInfNewShort != NULL && !inst_eq(imageInfShort, imageInfNewShort)) {
            fx_delete(imageInfShort);
            installed = fx_add(imageInfNewShort, media->sha);
            installed->bytes = media->bytes;
            installed->size = media->size;
            imageInfShort = imageInfNewShort;
        }
        refreshBinding[index] = strrchr(imageInfShort, '\\') + 1;
        if (refreshReplaceShared && index == 1) {
            refresh_foreign_inf();
        }
    } else if (!refreshNoReadback) {
        CHECK(CopyFileA(inf, refreshCache, 0), "SetupX can update a shared INF copy");
        fx_file(refreshCache)->bytes = fx_file(inf)->bytes;
        fx_file(refreshCache)->size = fx_file(inf)->size;
    }
    return refreshReboot ? INST_DI_V_INSTALLED_RESTART : INST_DI_V_INSTALLED;
}

#define fopen flat_journal_open
#define fclose flat_journal_close
#define _commit flat_list_commit
static int stale_usb_read(const char *id, char *driver, char *image, size_t cap)
{
    inst_copy(image, staleOtherImage ? "another.sys" : "xhciuas.sys", cap);
    return reg9x_driver(id, driver) == 1 ? INST_USB_STALE : 0;
}

int inst_bdk_has(const BDK_PATH *boot, const char *id)
{
    (void)id;
    return boot->State != BDK_PRESENT;
}

static DWORD fixture_stale_locate(DWORD *dn, char *id, DWORD flags)
{
    (void)dn;
    (void)id;
    (void)flags;
    return staleReturned ? INST_CR_SUCCESS : INST_CR_NO_SUCH_DEVNODE;
}

static const char *iosParents[5];
static const char *iosLetters[5];
static unsigned iosLetterReads;

static void parent_id(const char *id, char *parent, size_t cap)
{
    int i;

    *parent = '\0';
    for (i = 0; i < devCount; i++) {
        if (inst_eq(id, devs[i].Id) && iosParents[i] != NULL) {
            inst_copy(parent, iosParents[i], cap);
            return;
        }
    }
}

static int inst_bdk_letters(const char *id, char *letters, size_t cap)
{
    int i;

    *letters = '\0';
    for (i = 0; i < devCount; i++) {
        if (inst_eq(id, devs[i].Id)) {
            iosLetterReads |= 1U << i;
            if (iosLetters[i] != NULL) {
                inst_copy(letters, iosLetters[i], cap);
                return BDK_PRESENT;
            }
        }
    }
    return BDK_ABSENT;
}

#include "../installer/rdcu_inst_regstr.h"
static void steps_add_id(const char *id, const char *why);
static int finish_controller_inf_9x(int commit) { return !commit; }
static int walk_enum_bus_9x(const char *bus, int (*visit)(const char *, void *), void *ctx)
{
    CHECK(inst_eq(bus, "USB"), "ordinary repair walks USB instances");
    return visit(staleId, ctx);
}

static void inst_bdk_read_module(HMODULE module, char letter, BDK_PATH *boot,
                                 void (*log)(const char *))
{
    (void)module; (void)log;
    boot->State = letter == 'C' ? BDK_PRESENT : BDK_UNREADABLE;
}

static int reg_dword(HKEY root, const char *key, const char *name, DWORD *value)
{
    (void)root;
    if (!legacyReceipt || !inst_eq(key, "Fixture") ||
        !inst_eq(name, "RecordMade")) return 0;
    *value = legacyMade;
    return 1;
}
static int other_key_made(int set, DWORD made)
{
    if (set != INST_SET_EXT || !legacyReceipt) return 0;
    legacyMade = made;
    legacyMadeWrites++;
    return 1;
}
static int other_key_delete(int set)
{
    if (set != INST_SET_EXT || stageCount != 0) return 0;
    legacyReceipt = 0;
    return 1;
}
static int other_adoptable(int set) { (void)set; return 0; }
static int other_adopt(int set) { (void)set; return 0; }
static int other_key_bare(int set) { (void)set; return 0; }
static int other_adopted(int set) { (void)set; return 0; }
static int other_adopted_keep(int set, const char *d, const OTHREC *r,
                              int n, char *kept, size_t cap)
{
    (void)set; (void)d; (void)r; (void)n; (void)kept; (void)cap;
    return 0;
}
static int legacy_remove_directory(const char *path)
{
    legacyFolderRemoved |= inst_eq(path, dir);
    return remove_dir(path);
}
#undef RemoveDirectoryA
#define RemoveDirectoryA legacy_remove_directory
static int inst_unj_fin_supported(void)
{
    return envNow.Nt && envNow.Arch == INST_ARCH_X86 &&
           envNow.Major == 5 && envNow.Minor <= 1;
}

static int unjManaged;
#define INST_STAGE_ALL ((1U << INST_INF_COUNT) - 1U)
static void fn_journal_path(int row, char *key, size_t cap);
static int other_stage_record(const char *key, const char *name, char *data,
                              DWORD cap, const char *op, int required);
static int other_staged_data(const char *data, int *own, char *hex,
                            char *name, size_t cap);
#include "../installer/rdcu_inst_fnstage.h"
#define result_ok restage_result_ok
static char refusalText[8192];

static void refusal_out(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    _vsnprintf(refusalText, sizeof(refusalText) - 1, fmt, args);
    va_end(args);
    refusalText[sizeof(refusalText) - 1] = '\0';
    out("%s", refusalText);
}

static int rdcu_inst_os_read(OSVERSIONINFOA *v)
{
    *v = osv;
    return 1;
}

static int tbIntel, tbNhiPresent, tbAlone, tbPorts, tbPortKnown, upgTb;
static int netBox = -1, sbState;
static char tbIntelName[INST_ID_CHARS], tbNhiName[INST_ID_CHARS];
static char *infKeep[INST_INF_COUNT];
static INST_IDLIST infIds[INST_INF_COUNT];
static void sb_read(void) { sbState = INST_SB_UNKNOWN; }

#include "ext_eng_body.h"

#define XHCIINST_VERSION XHCI_VER_STR
static int w95Route, w95ReadCode, w95PlanCode, w95StopRead;
static int tbChoice, netChoice, w95AudioChoice, w95Declines;
static int upgOn, planResult;
static const char *planRefusal;
static INST_W95_OPS w95Ops;

static void wiz_line(void *ctx, const char *line)
{
    (void)ctx;
    w95Declines += line[0] != '\0';
    out("%s", line);
}
static int waiting(int kind, DWORD elapsed, DWORD bound, const char *what)
{
    (void)kind; (void)elapsed; (void)bound; (void)what;
    return !w95StopRead;
}
static int confirm(const char *what) { (void)what; return 1; }
static int w95_helper_ready(void) { return 1; }
static int w95_helper_stopped(void) { return 0; }
static int w95_clear_refused(const char *inf, int *restart) { (void)inf; (void)restart; return 0; }
static int w95_helper_job(int job, const char *id, const char *desc,
                          const char *inf, const char *classId, int force,
                          int nocopy, char *detail, size_t cap)
{
    (void)job; (void)id; (void)desc; (void)inf; (void)classId; (void)force; (void)nocopy;
    (void)detail; (void)cap;
    return 0;
}
static int w95_helper_pci(const char *id, const char *desc, INST_U32 *config,
                          char *detail, size_t cap)
{
    (void)id; (void)desc; (void)config; (void)detail; (void)cap;
    return 0;
}
static int w95_pfw_read(const char *root, int *present)
{
    (void)root;
    *present = 0;
    return 1;
}
static INST_VSDFACTS w95PfwFacts;
static int w95PfwRegistered;
static int pfw_run(int mode);
static int pfw_key_is_set(void) { return w95PfwRegistered; }
static int vsd_facts(const int *d, int mode, INST_VSDFACTS *f,
                     char *file, char *pend, size_t cap)
{
    (void)file; (void)pend; (void)cap;
    CHECK(d == &pfwDesc && mode == INST_VSD_SELECTED,
          "verify the selected RDCUPFW.VXD");
    *f = w95PfwFacts;
    return 1;
}
static void w95_changed(void) {}
static void w95_out(const char *line) { out("%s", line); }
static void w95_log(const char *line) { (void)line; }
static int w95_ask(int kind, const char *line, char *answer, size_t cap);
const char *inst_w95_switches(const INST_OPTS *o)
{
    return o->Takeover ? "unsupported switch" : NULL;
}
void inst_w95_start(const INST_W95_OPS *ops)
{
    CHECK(ops == &w95Ops, "Windows 95 begins with the route's operations");
}
static int eng_read_body(void)
{
    if (!w95Ops.Guard() || (w95Ops.Waiting != NULL &&
                          !w95Ops.Waiting(INST_WAIT_POINT, 0, 0, NULL))) {
        return INST_EXIT_REFUSED;
    }
    return w95ReadCode;
}
int inst_w95_plan_out(void)
{
    CHECK(runGuard != NULL, "Windows 95 builds its plan under the read guard");
    return w95PlanCode;
}
static const char *upg_plan_text(void) { return ""; }
static void left_plan_out(void) {}
static int plan_nt(void) { return INST_EXIT_REFUSED; }
static int plan_9x(void) { return INST_EXIT_REFUSED; }
#include "ext_eng_w95_window.h"

static int w95_ask(int kind, const char *line, char *answer, size_t cap)
{
    INST_ASK q;

    memset(&q, 0, sizeof(q));
    q.Kind = kind;
    q.Text = line;
    return w95_wiz_ask(&q, answer, cap);
}
#undef result_ok

typedef void *LPVOID;
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define INST_REG_SETUP "Software\\Microsoft\\Windows\\CurrentVersion\\Setup"

static HANDLE una_fixture_thread(void *security, size_t stack,
                                 DWORD (WINAPI *probe)(LPVOID), LPVOID context,
                                 DWORD flags, DWORD *id)
{
    (void)security; (void)stack; (void)flags;
    *id = 1;
    unaFixtureStarts++;
    if (!unaFixtureTimeout) {
        probe(context);
    }
    return (HANDLE)6;
}

static DWORD una_fixture_wait(HANDLE thread, DWORD ms)
{
    (void)thread;
    unaFixtureWait = ms;
    return unaFixtureTimeout ? WAIT_TIMEOUT : WAIT_OBJECT_0;
}

static LONG una_fixture_exchange(volatile LONG *target, LONG value)
{
    LONG old = *target;
    *target = value;
    return old;
}

static int inst_win_path(char *out, size_t cap, const char *name)
{ join(out, cap, "C:\\WIN", name); return 1; }
static int inst_sys_path(char *out, size_t cap, const char *name)
{ join(out, cap, "C:\\WIN\\SYSTEM", name); return 1; }
static int file_starts_readable(const char *path) { return file_state(path) == 1; }
#define w95Route 0
#define CreateThread una_fixture_thread
#define WaitForSingleObject una_fixture_wait
#define InterlockedExchange una_fixture_exchange
#include "ext_eng_una_check.h"
#undef InterlockedExchange
#undef WaitForSingleObject
#undef CreateThread
#undef w95Route

static STK_EHCI_SYS stkEhciSys;
static BOOL GetVersionExA(OSVERSIONINFOA *version) { *version = osv; return TRUE; }
static int stk_ehci_cache(const char *win) { (void)win; return STK_R_SKIPPED; }
#include "ext_eng_ehci_offer.h"
#undef RemoveDirectoryA
#define RemoveDirectoryA remove_dir

#define DIF_REMOVE 5
#define DI_REMOVEDEVICE_GLOBAL 1
#define UPG_ABSENT (-1)
#define UPG_UNREAD (-2)
typedef struct { DWORD cbSize, InstallFunction; } SP_CLASSINSTALL_HEADER;
typedef struct {
    SP_CLASSINSTALL_HEADER ClassInstallHeader;
    DWORD Scope;
} SP_REMOVEDEVICE_PARAMS;
#define UPG_X98_LEGACY 16
#define UPG_X98_ENTRIES 64
static int upgEntries, upgEntriesFull, upgLegacies;
static char upgEntry[UPG_X98_ENTRIES][INST_ID_CHARS];
static char upgLegacy[UPG_X98_LEGACY][INST_ID_CHARS];
static char upgLegacySvc[UPG_X98_LEGACY][64];
static struct { unsigned long DevLeft; } upgRm;
static int removalStarted, removalCount, removalParamsRead, removalLegacyPresent;
static int upg_walk_nt(int (*visit)(const char *, void *), void *ctx)
{
    return visit("unrelated", ctx) &&
           (!removalLegacyPresent || visit("owned", ctx));
}

static int upg_x98_entry(const char *id, char *service, size_t cap)
{
    if (!inst_eq(id, "owned")) {
        return 0;
    }
    inst_copy(service, "xhcihlpr", cap);
    return 2;
}
static int removal_started(const char *id) { (void)id; return removalStarted; }
static int removal_uas_child(const char *id) { return inst_eq(id, "owned"); }

static BOOL removal_params(HDEVINFO h, SP_DEVINFO_DATA *d,
                           SP_CLASSINSTALL_HEADER *params, DWORD size)
{
    (void)h; (void)d;
    return params->InstallFunction == DIF_REMOVE && size == sizeof(SP_REMOVEDEVICE_PARAMS);
}

static BOOL removal_call(DI_FUNCTION fn, HDEVINFO h, SP_DEVINFO_DATA *d)
{
    (void)h; (void)d;
    if (fn != DIF_REMOVE) {
        return 0;
    }
    removalCount++;
    removalLegacyPresent = 0;
    return 1;
}

static BOOL removal_get(HDEVINFO h, SP_DEVINFO_DATA *d, SP_DEVINSTALL_PARAMS_A *ip)
{
    (void)h; (void)d;
    if (!removalParamsRead) {
        return 0;
    }
    memset(ip, 0, sizeof(*ip));
    ip->cbSize = sizeof(*ip);
    return 1;
}

static const struct {
    HDEVINFO (*GetClassDevs)(const void *, const char *, HWND, DWORD);
    BOOL (*SetCiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_CLASSINSTALL_HEADER *, DWORD);
    BOOL (*CallCi)(DI_FUNCTION, HDEVINFO, SP_DEVINFO_DATA *);
    BOOL (*GetDiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_DEVINSTALL_PARAMS_A *);
    void (*Destroy)(HDEVINFO);
} removalApi = { fixture_devices, removal_params, removal_call, removal_get,
                 fixture_destroy };
#define api removalApi
#define upg_started removal_started
#define inst_upg_x98_uas_child removal_uas_child
/* Issue 0089: set only around a UAS drive's reinstall (record 0056, section
 * 11); never here. */
static int upgRedoForce;
#include "ext_eng_upgrade_removal.h"
#undef inst_upg_x98_uas_child
#undef upg_started
#undef api
#undef fclose
#undef fopen
#undef inst_fn_release_file
#undef other_key_str
#undef DeleteFileA
#define DeleteFileA fx_delete
#undef GetFileAttributesA
#define GetFileAttributesA fx_attrs
#undef inst_part_carried

#include "../installer/rdcu_inst_unj.h"

static int unjUnattended, unjIntentFails, unjIntents, unjArms;
static int unjArmFails, unjExtraQueue;
static int unjGateFixture, unjIntentDrops, unjCheckpoints, unjCheckpointFails;
static const char *unjGate, *unjStopWhy;
static UNJ unj;
static struct { UNJ_IO Io; } unjW;

static int unj_begin(void)
{
    unjIntents++;
    if (unjGateFixture) {
        unj.State = UNJ_INTENDED;
        unj.OwnIntent = 1;
    }
    return !unjIntentFails;
}

static int unj_first_change(void)
{
    unjCheckpoints++;
    if (unjCheckpointFails) {
        return 0;
    }
    unj.Changing = 1;
    return 1;
}

int inst_unj_abort_intent(UNJ *j, const UNJ_IO *io)
{
    (void)io;
    if (j->OwnIntent && !j->Changing) {
        unjIntentDrops++;
        memset(j, 0, sizeof(*j));
    }
    return 1;
}
static int upg_op_flush_all(void *ctx) { (void)ctx; return 1; }

static int unj_user_clean(void *ctx) { (void)ctx; return 1; }

static int unj_queue(void *ctx, const char *dir, char *buf, size_t cap)
{
    (void)ctx;
    (void)dir;
    buf[0] = '\0';
    if (pendingDelete[0] && !pendingRename && cap > strlen(pendingDelete) + 1) {
        sprintf(buf, "%s\n", pendingDelete);
    }
    if (unjExtraQueue) {
        strcat(buf, "C:\\WIN\\System32\\drivers\\rdcuxhci.sys\n");
    }
    return !pendingReadFault;
}

int inst_unj_manual(UNJ *j, const UNJ_IO *io)
{
    (void)j;
    (void)io;
    return INST_EXIT_STEPS;
}

int inst_unj_arm_exit(UNJ *j, const UNJ_IO *io, const char *gate)
{
    (void)j;
    (void)io;
    CHECK(inst_eq(gate, unjGate), "arm reports the gate that stopped the run");
    unjArms++;
    return unjArmFails ? INST_EXIT_STEPS : INST_EXIT_RESTART;
}

static int runChanging, removedTree, cleanedSettings, keptRetry, forgotDir;
static int ownNames, serviceSweep, otherSweep, pfwSweep;
static int fixtureUasFailed, fixtureUasDeferred, fixtureOtherFailed;
static int fixtureProofNode, fixtureProofTruncated, fixtureTunnelDeferred;
static int genericKeptUas, cddbKeptUas, copySweeps;

#define SERVICE_NO_CHANGE 0xFFFFFFFFUL
#define SERVICE_CHANGE_CONFIG 2
typedef BOOL (*PFN_CHANGESVC)(SC_HANDLE, DWORD, DWORD, DWORD, const char *,
                              const char *, DWORD *, const char *, const char *,
                              const char *, const char *);
static BOOL probe_service(SC_HANDLE svc, DWORD type, DWORD start, DWORD error,
                          const char *image, const char *group, DWORD *tag,
                          const char *depends, const char *account,
                          const char *password, const char *display)
{
    (void)svc; (void)image; (void)group; (void)tag; (void)depends;
    (void)account; (void)password; (void)display;
    CHECK(type == SERVICE_NO_CHANGE && start == SERVICE_NO_CHANGE &&
          error == SERVICE_NO_CHANGE, "SCM probe leaves the configuration alone");
    SetLastError(ERROR_SERVICE_MARKED_FOR_DELETE);
    return !serviceMarked;
}
static FARPROC adv_proc(const char *name)
{
    return inst_eq(name, "ChangeServiceConfigA") ? (FARPROC)probe_service : NULL;
}

typedef struct { char Exe[1], Bak[1], Tmp[1], Del[1], Dir[1]; } TRAY_PATHS;

static int legacy_dir(char *p, size_t n) { inst_copy(p, "C:\\LEGACY", n); return 1; }
static void tray_remove(void) { removedTree++; flagChanged = 1; }
static int tray_paths_in(const char *p, TRAY_PATHS *t) { (void)p; (void)t; return 0; }
static int trayCleanupCalls;
static int maint_lock(void) { trayCleanupCalls++; return 1; }
static void maint_unlock(void) {}
static int tray_remove_in(const TRAY_PATHS *t) { (void)t; return 1; }
static int tray_old_exe_remove(const char *p) { (void)p; return 1; }
static int machineTreeRun, machineOldRun, machineTreeRunFault;
static int tray_run_delete(void)
{
    int present = machineTreeRun;

    if (machineTreeRunFault) {
        return -1;
    }
    machineTreeRun = 0;
    return present;
}
static int tray_old_run_clear(void) { machineOldRun = 0; return 1; }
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
static int is_filter_host(const DEVREC *d)
{ return fixtureTunnelDeferred && inst_eq(d->Service, "pci"); }
static int in_remove_set(const DEVREC *d) { (void)d; return 0; }
static int unfilter_nt(HDEVINFO s, DEVREC *d)
{ (void)s; (void)d; flagRestart |= fixtureTunnelDeferred; return 1; }
static int pairRebind;          /* the 64-bit serial adapter and its child */
static int find_in_set(HDEVINFO s, const char *id, SP_DEVINFO_DATA *d)
{
    (void)s;
    if (pairRebind) {
        refreshInstance = id;
        d->cbSize = sizeof(*d);
        return inst_eq(id, "1") || inst_eq(id, "RDCUSER\\PORT\\1");
    }
    if (refreshOriginal != NULL || serialNt) {
        refreshInstance = id;
        if (inst_eq(id, "1") && !devs[0].Present &&
            (fixtureDeviceFlags & DIGCF_PRESENT)) {
            return 0;
        }
        d->cbSize = sizeof(*d);
        return inst_eq(id, "1") || inst_eq(id, "2");
    }
    CHECK(inst_eq(id, "owned"), "only the owned present instance reaches SetupAPI");
    d->cbSize = sizeof(*d);
    return inst_eq(id, "owned");
}
static const DEVREC *firstNtRemoval, *lastNtRemoval;
static int ntRemovalCount, ntRemovalFails;

static int remove_nt(HDEVINFO s, const DEVREC *d)
{
    (void)s;
    if (ntRemovalCount++ == 0) {
        firstNtRemoval = d;
    }
    lastNtRemoval = d;
    if (ntRemovalFails == 2) {
        flagRestart = 1;
    }
    return !ntRemovalFails;
}
static int fixture_remove_uas(int *handled)
{
    *handled = fixtureUasFailed || fixtureUasDeferred;
    flagSteps |= fixtureUasFailed;
    flagRestart |= fixtureUasDeferred;
    if (fixtureProofNode) {
        memset(&devs[0], 0, sizeof(*devs));
        devCount = 1;
        if (fixtureProofNode == 1) {
            devs[0].Present = 1;
            strcpy(devs[0].Service, "rdcuas");
        } else {
            strcpy(devs[0].Id, "RDCUUAS\\Disk&Ven_QEMU\\PHANTOM&0");
            strcpy(devs[0].Service, "disk");
        }
    }
    devTruncated |= fixtureProofTruncated;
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
static void fixture_remove_services_and_files(int handled)
{ genericKeptUas = handled; serviceSweep++; }
static void hlpr_node_remove(void) {}
static int copies_remove_all(void)
{
    copySweeps++;
    if (releaseFixture) {
        CHECK(!releaseSelection[INST_FN_GAMEPAD][0] && !inStore,
              "uninstall withdraws the release row before purging its media");
        copies_remove("C:\\LEGACY", 1);
    }
    return 1;
}
static int fixture_cddb_service_scrub(int keepUas) { cddbKeptUas = keepUas; return 1; }
static int fixture_other_uninstall(void) { otherSweep++; return !fixtureOtherFailed; }
static int pfw_run(int mode) { (void)mode; pfwSweep++; return 1; }
static int names_reconcile(int remove) { ownNames += remove; return 1; }

#define INST_MK_LOG_DIR "LogFiles\\RdcUsb"
#undef GetFileAttributesA
#define GetFileAttributesA fixture_attrs_absent
#define fn_remove_owned_uas fixture_remove_uas
#define remove_services_and_files fixture_remove_services_and_files
#define cddb_service_scrub fixture_cddb_service_scrub
#define other_uninstall fixture_other_uninstall
#include "ext_eng_uninstall_body.h"
#undef other_uninstall
#undef fn_remove_owned_uas
#undef remove_services_and_files
#undef cddb_service_scrub
#undef GetFileAttributesA
#define GetFileAttributesA fx_attrs

#define SC_MANAGER_ALL_ACCESS 0xF003FUL
#include "ext_eng_uninstall_sweep.h"

static char tempCopyDir[INST_PATH_CHARS];
static int routeQueueWrites, routeQueueUnguarded, upgradeTookUp, setupQueueChecks;
static int setupUpgradeOpen;
static const char *mk_exe(void) { return "RDCUMARK.EXE"; }
static int inst_unjw_last_dir(char *p, size_t cap) { (void)p; (void)cap; return 0; }
static int upg_take_up(void)
{
    upgradeTookUp++;
    setupUpgradeOpen = 0;
    return -1;
}
static int real_unj_queue(void *ctx, const char *dir, char *buf, size_t cap);
static int unj_setup_guard(int checkQueue)
{
    char queue[UNJ_QUEUE];

    CHECK(checkQueue && !setupUpgradeOpen, "rule R reads the queue after upgrade replay");
    setupQueueChecks++;
    return real_unj_queue(NULL, toolDir, queue, sizeof(queue)) && !queue[0];
}
static int route_queue(const char *from, const char *to, DWORD flags)
{
    (void)from;
    CHECK(!to && flags == MOVEFILE_DELAY_UNTIL_REBOOT, "cleanup only queues deletions");
    routeQueueWrites++;
    routeQueueUnguarded += runGuard == NULL;
    return 1;
}
static PFN_MOVEEX route_move_ex(void) { return &route_queue; }
static int route_delete_locked(const char *p)
{
    (void)p;
    SetLastError(ERROR_SHARING_VIOLATION);
    return 0;
}
static int route_dir_locked(const char *p) { (void)p; return 0; }

static int unjUpgradeRollback;
static const UNJ_OPS unjOps;
static int unj_machine_close(void *ctx, const UNJ *j);
#define PK_FINISH 0
static void prog_begin_as(int kind, const char *item, int last)
{
    (void)kind; (void)item; (void)last;
}
static void prog_start(int uninstall) { (void)uninstall; }
static void prog_end_last(void) {}
static void prog_done(void) {}
static void helper_files_gone(void) {}
static void cm_start_end_of_run(void) {}
static int mk_hold_begin(void) { return mk_hold_acquire(); }
static void mk_hold_end(void) { mk_hold_release(); }
static int run_uninstall_9x(void) { return INST_EXIT_DONE; }
static int real_uninstall_phases(void);

static int uninstall_phases(void)
{
    if (unjGateFixture && envNow.Nt) {
        return real_uninstall_phases();
    }
    unj.State = UNJ_INTENDED;
    inst_copy(unj.Dir, toolDir, sizeof(unj.Dir));
    return INST_EXIT_DONE;
}
int inst_unj_close(UNJ *j, const UNJ_IO *io, const UNJ_OPS *ops)
{
    (void)io;
    (void)ops;
    return unj_machine_close(NULL, j);
}

#define SPDRP_DRIVER 9
typedef BYTE *PBYTE;
static int webcamRestartRead;
static BOOL webcam_enum(HDEVINFO set, DWORD index, SP_DEVINFO_DATA *data)
{
    (void)set;
    (void)data;
    SetLastError(ERROR_NO_MORE_ITEMS);
    return index == 0;
}
static BOOL webcam_id(HDEVINFO set, SP_DEVINFO_DATA *data, char *id,
                      DWORD cap, DWORD *needed)
{
    (void)set; (void)data; (void)needed;
    inst_copy(id, "camera", cap);
    return 1;
}
static BOOL webcam_driver(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD prop,
                          DWORD *type, PBYTE value, DWORD cap, DWORD *needed)
{
    (void)set; (void)data; (void)type; (void)needed;
    CHECK(prop == SPDRP_DRIVER, "camera removal reads the driver key");
    inst_copy((char *)value, "{E0CBF06C-CD8B-4647-BB8A-263B43F0F974}\\0001", cap);
    return 1;
}
static int webcam_reg_text(HKEY root, const char *key, const char *name, char *text,
                     size_t cap)
{
    CHECK(root == HKEY_LOCAL_MACHINE && inst_eq(name, "InfPath") &&
          strstr(key, "0001"), "camera removal matches the staged INF");
    inst_copy(text, "camera.inf", cap);
    return 1;
}
static int unj_quiet_remove(HDEVINFO set, SP_DEVINFO_DATA *data)
{
    (void)set; (void)data;
    return 1;
}
static BOOL webcam_restart(HDEVINFO set, SP_DEVINFO_DATA *data,
                           SP_DEVINSTALL_PARAMS_A *params)
{
    (void)set; (void)data;
    params->Flags = webcamRestartRead == 2 ? DI_NEEDRESTART : 0;
    return webcamRestartRead != 0;
}
static const struct {
    HDEVINFO (*GetClassDevs)(const void *, const char *, HWND, DWORD);
    BOOL (*EnumInfo)(HDEVINFO, DWORD, SP_DEVINFO_DATA *);
    BOOL (*GetInstanceId)(HDEVINFO, SP_DEVINFO_DATA *, char *, DWORD, DWORD *);
    BOOL (*GetRegProp)(HDEVINFO, SP_DEVINFO_DATA *, DWORD, DWORD *, PBYTE,
                       DWORD, DWORD *);
    BOOL (*SetCiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_CLASSINSTALL_HEADER *, DWORD);
    BOOL (*CallCi)(DI_FUNCTION, HDEVINFO, SP_DEVINFO_DATA *);
    BOOL (*GetDiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_DEVINSTALL_PARAMS_A *);
    void (*Destroy)(HDEVINFO);
} webcamApi = { fixture_devices, webcam_enum, webcam_id, webcam_driver,
                removal_params, removal_call, webcam_restart, fixture_destroy };

#define api webcamApi
#define reg_text3 webcam_reg_text
#include "ext_eng_webcam_removal.h"
#undef reg_text3
#undef api

static const char finNodeInstance[] = "root\\legacy_rdcufin\\0000";
static const char *finNodeId;
static int finNodeFails, finNodeStays, finNodeQuiet, finNodeCalls, finNodeDestroys;
static int finNodeAppears, finNodeSleeps;

static void fin_node_sleep(DWORD ms)
{
    CHECK(ms == 500, "the finisher polls at half-second intervals");
    finNodeSleeps++;
    if (finNodeSleeps == finNodeAppears) {
        finNodeId = finNodeInstance;
    }
}

static BOOL fin_node_enum(HDEVINFO set, DWORD index, SP_DEVINFO_DATA *data)
{
    return webcam_enum(set, index, data) && finNodeId != NULL;
}

static BOOL fin_node_id(HDEVINFO set, SP_DEVINFO_DATA *data, char *id,
                        DWORD cap, DWORD *needed)
{
    (void)set; (void)data; (void)needed;
    inst_copy(id, finNodeId, cap);
    return 1;
}

static int quiet_device_remove(HDEVINFO set, SP_DEVINFO_DATA *data)
{
    (void)set; (void)data;
    finNodeQuiet++;
    return 1;
}

static BOOL fin_node_params(HDEVINFO set, SP_DEVINFO_DATA *data,
                            SP_CLASSINSTALL_HEADER *header, DWORD size)
{
    SP_REMOVEDEVICE_PARAMS *params = (SP_REMOVEDEVICE_PARAMS *)header;

    return removal_params(set, data, header, size) &&
           params->Scope == DI_REMOVEDEVICE_GLOBAL;
}

static BOOL fin_node_call(DI_FUNCTION fn, HDEVINFO set, SP_DEVINFO_DATA *data)
{
    (void)set; (void)data;
    CHECK(fn == DIF_REMOVE && finNodeQuiet == finNodeCalls + 1,
          "the finisher calls DIF_REMOVE with quiet installation");
    finNodeCalls++;
    if (finNodeFails) {
        SetLastError(ERROR_SHARING_VIOLATION);
        return 0;
    }
    if (!finNodeStays) {
        finNodeId = NULL;
    }
    return 1;
}

static void fin_node_destroy(HDEVINFO set)
{
    (void)set;
    finNodeDestroys++;
}

static const struct {
    HDEVINFO (*GetClassDevs)(const void *, const char *, HWND, DWORD);
    BOOL (*EnumInfo)(HDEVINFO, DWORD, SP_DEVINFO_DATA *);
    BOOL (*GetInstanceId)(HDEVINFO, SP_DEVINFO_DATA *, char *, DWORD, DWORD *);
    BOOL (*SetCiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_CLASSINSTALL_HEADER *, DWORD);
    BOOL (*CallCi)(DI_FUNCTION, HDEVINFO, SP_DEVINFO_DATA *);
    BOOL (*GetDiParams)(HDEVINFO, SP_DEVINFO_DATA *, SP_DEVINSTALL_PARAMS_A *);
    void (*Destroy)(HDEVINFO);
} finNodeApi = { fixture_devices, fin_node_enum, fin_node_id, fin_node_params,
                 fin_node_call, webcam_restart, fin_node_destroy };

#define PSP_DEVINFO_DATA SP_DEVINFO_DATA *
#define api finNodeApi
#define find_in_set fin_node_find
#define Sleep fin_node_sleep
#include "ext_eng_fin_node.h"
#undef Sleep
#undef find_in_set
#undef api
#undef PSP_DEVINFO_DATA

static void test_fin_node(void)
{
    finNodeId = "ROOT\\LEGACY_RDCUFIN\\0001";
    inst_unj_remove_fin_node();
    CHECK(finNodeCalls == 0 && finNodeSleeps == 0,
          "the immediate close skips other legacy instances");

    finNodeId = finNodeInstance;
    finNodeFails = 1;
    output[0] = '\0';
    inst_unj_wait_remove_fin_node();
    CHECK(finNodeCalls == 1 && finNodeId == finNodeInstance &&
          finNodeSleeps == 0 && strstr(output, "not removed"),
          "the waiting close logs a failed DIF_REMOVE without retrying it");

    finNodeFails = 0;
    webcamRestartRead = 2;
    flagRestart = 0;
    output[0] = '\0';
    inst_unj_remove_fin_node();
    CHECK(finNodeCalls == 2 && finNodeId == NULL && !flagRestart &&
          fixtureDeviceFlags == DIGCF_ALLCLASSES && finNodeSleeps == 0 &&
          strstr(output, "requested a restart"),
          "the immediate all-device removal logs the restart flag without owing a restart");

    output[0] = '\0';
    inst_unj_remove_fin_node();
    CHECK(finNodeCalls == 2 && finNodeDestroys == 4 && finNodeSleeps == 0 &&
          strstr(output, "absent"),
          "the immediate close reports absence without waiting");

    webcamRestartRead = 1;
    finNodeAppears = 2;
    output[0] = '\0';
    inst_unj_wait_remove_fin_node();
    CHECK(finNodeCalls == 3 && finNodeDestroys == 8 && finNodeSleeps == 2 &&
          finNodeId == NULL && strstr(output, "verified absent after removal"),
          "fresh device sets find the late node and verify its removal");

    finNodeAppears = finNodeSleeps = 0;
    output[0] = '\0';
    inst_unj_wait_remove_fin_node();
    CHECK(finNodeCalls == 3 && finNodeDestroys == 29 && finNodeSleeps == 20 &&
          strstr(output, "absent after waiting") && !flagRestart,
          "a node that never appears is logged as absent after the bounded wait");

    finNodeId = finNodeInstance;
    finNodeStays = 1;
    output[0] = '\0';
    inst_unj_wait_remove_fin_node();
    CHECK(finNodeCalls == 4 && finNodeDestroys == 31 && finNodeSleeps == 20 &&
          strstr(output, "still present after removal"),
          "a successful DIF_REMOVE is checked against a fresh list");
    finNodeStays = 0;
    finNodeId = NULL;
}

#define delete_file route_delete_locked
#define move_ex route_move_ex
#undef DeleteFileA
#define DeleteFileA route_delete_locked
#undef RemoveDirectoryA
#define RemoveDirectoryA route_dir_locked
#include "ext_eng_uninstall_regressions.h"
#undef delete_file
#undef move_ex
#undef DeleteFileA
#define DeleteFileA fx_delete
#undef RemoveDirectoryA
#define RemoveDirectoryA remove_dir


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
    fixtureUasDeferred = flatCopyFixture = 0;
    fixtureProofNode = fixtureProofTruncated = fixtureTunnelDeferred = 0;
    uasServiceUnreadable = genericKeptUas = cddbKeptUas = copySweeps = unjExtraQueue = 0;
    memset(&unj, 0, sizeof(unj));
    holdRefused = unjGateFixture = unjIntentDrops = unjCheckpoints = unjCheckpointFails = 0;
    cddbFixture = uasServiceOpens = otherServiceOpens = svcGoneCount = trayCleanupCalls = 0;
    flat_select(0);
    uasLateReady = lateIndexCalls = lateIndexFail = lateFixture = storInfRestored = storageImageVersion = 0;
    lateIndexParent = lateKept = lateRollbackIndexFailed = staleOtherImage = 0;
    upgBegun = upgUas = upgNeedsDriver = 0;
    lockedInf = NULL;
    uasInfMarker = INST_PDR_NONE;
    memset(helperPlaced, 0, sizeof(helperPlaced));
    retryDevicePath = 0;
    fx_reset();
    while (writtenCount) { free(writtenBytes[--writtenCount]); }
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
    packageImageVersion = versionedUas = uasImageKept = devCount = 0;
    offeredImageVersion = installedImageVersion = 0;
    hlprOwed = 0;
    hlprRestart = hlprLoadPending = hlprLoadSaid = 0;
    hlprLoadValue = hlprReplaceValue = 0;
    hlprStatus = INST_HLPR_RUNNING;
    hlprStartType = SERVICE_BOOT_START;
    readbackInf = NULL;
    scanOk = lastScanOk = 1;
    devTruncated = trustReadFault = receiptDeleteFault = receiptPruneFault = 0;
    padPending = padInstalls = padRename = padPendingFault = 0;
    rebindSys = padLiveInf = NULL;
    imageLiveInf[0] = imageLiveInf[1] = NULL;
    rebindLostOwner = imageRemoves = imageRemoveRefused = imageCancel = 0;
    imageRestart[0] = videoRecorded[0] = '\0';
    imageMarkerDenied = imageBadComponent = imageSecondFailure = imageSecondUnread = 0;
    imageUnreadReads = 0;
    padReceiptId[0] = '\0';
    padStageRefresh = padSelect = padBuild = padListDestroyed = 0;
    padDriverPath[0] = '\0';
    certRead = certAdds = certMask = certOwned = certRemoves = 0;
    certOpenError = certAddError = staleService = receiptDeletes = trustDeletes = 0;
    padNtMpDriver = padInfSection = classFixtureDescription = NULL;
    padImagePath = "System32\\Drivers\\rdcupad.sys";
    applyImagePath = monitorDriver = NULL;
    prnFixture = prnDeletes = prnReceiptWrites = prnLocked = prnSwapOnDelete = 0;
    prnKeyOpen = ERROR_FILE_NOT_FOUND;
    prnDriverQuery = prnInfo = prnDelete = ERROR_SUCCESS;
    prnReceiptQuery = prnReceiptSet = prnForget = prnPlacedOpen = ERROR_SUCCESS;
    prnDriver = NULL;
    prnSubkeys = 0;
    prnReceipt[0] = '\0';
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
    memset(&fnChoice, 0, sizeof(fnChoice));
    fnMidiResult = NULL;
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
    uasRunCommand[0] = '\0';
    uasRunWrites = uasNoncePresent = 0;
    uasRunEmpty = uasRunDeleteFault = 0;
    uasRunType = REG_SZ;
    stScreens = 0;
    strcpy(pkgDir, "C:\\PKG");
    memset(groupStale, 0, sizeof(groupStale));
    memset(staleOwed, 0, sizeof(staleOwed));
    memset(autoRestage, 0, sizeof(autoRestage));
    memset(restagePending, 0, sizeof(restagePending));
    memset(restageNew, 0, sizeof(restageNew));
    memset(restageOem, 0, sizeof(restageOem));
    memset(restageOk, 0, sizeof(restageOk));
    memset(trapOem, 0, sizeof(trapOem));
    memset(trapUnknown, 0, sizeof(trapUnknown));
    restageFixture = restageRecords = restageWrites = restageBadCat = restageDevCount = 0;
    restageStoreUnread = restageInstalled = restageUnplug = ehciQueuedCount = 0;
    restageStoreChanged = restageUnreadOnScan = restageOemChanged = 0;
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
    inst_nusb_input_clear(&nusbIn);
    storHere = storHalf = choiceTest = staged9x = 0;
    leftChosen = leftHow = leftPlan.Full = 0;
    leftPlan.Count = 0;
    stagedFolder[0] = '\0';
    usbInclude = clsRead = 1;
    memset(&envNow, 0, sizeof(envNow));
    envNow.Nt = nt; envNow.Major = 4; envNow.Minor = 10; envNow.Build = 2222;
    serialPortBlocked = 0;
    envNow.Arch = INST_ARCH_X86;
    memset(&osv, 0, sizeof(osv));
    osv.dwPlatformId = nt ? VER_PLATFORM_WIN32_NT : VER_PLATFORM_WIN32_WINDOWS;
    osv.dwMajorVersion = 4;
    osv.dwMinorVersion = 10;
    osv.dwBuildNumber = 2222;
    fixtureNtmap = 1;
    fixtureStorHalf = 0;
    stageCount = copies = fnRemoved = 0;
    stagedRow = -1;
    xpRefreshReceipt[0] = '\0';
    othDriver = NULL;
    txFixture = anchorWrites = intentWrites = selectionWrites = uasRestageFixture = 0;
    pendingReadFault = pendingRename = serviceKeyReadFault = releaseFindFault = 0;
    fixtureSigner = signerClosed = signerFreed = 0;
    mediaHashFault = NULL;
    releaseFixture = mediaPurges = mediaInventoryUnreadable = devTruncated = mediaDeletionBlocked = 0;
    serialNt = serialClassSet = serialRefuse = serialInstalled = serialReleased = 0;
    serialReceiptPresent = serialReceiptRefuse = serialReceiptFlushed = 0;
    serialOldToken[0] = serialOldStage[0] = '\0';
    serialFailInstall = serialFailBuild = serialUnreadable = serialOther = serialPending = 0;
    serialMissingInfPath = serialInfReads = serialFailInfRead = 0;
    serialDriverReadError = serialSettingReadError = serialPortReadError = 0;
    serialPortDeleteError = serialReleaseError = serialUnstageError = serialKeepEmptyRow = 0;
    serialOpened = serialPortName = serialSetCount = serialCopyFail = 0;
    serialCompat = serialPeerPort = 0;
    serialPortsTable = serialPortsDeletes = serialPortsOwed = serialOwedFail = 0;
    serialPortsError = ERROR_SUCCESS;
    serialNewValues[0] = 3;
    serialNewValues[1] = 8;
    serialNewValues[2] = 4096;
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
    legacyReceipt = legacyFolderRemoved = legacyMadeWrites = 0;
    legacyMade = 0;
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
    s98dev.EnumDrv = fixture_compatible_node;
    s98dev.Build = fixture_build;
    s98dev.Destroy = fixture_destroy_list;
    s98dev.SetDi = fixture_set_di;
    s98dev.GetSelW = fixture_get_selected;
    s98dev.DiInstall = fixture_di_install;
    fx_add(dst, oldHash);
    fx_add(keepDst, oldHash);
    devicePath[0] = '\0';
}

static void storage_plan_cases(void)
{
    char line[320], note[320], compNote[200];
    const char *warning = inst_page_text(INST_PT_STOR_HALF);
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
    inst_eng_stor_comp_note(note, sizeof(note));
    CHECK(inst_eq(note, line), "Components shows the removal without a lone INF");

    storHalf = 1;
    nusbRes.Outcome = NUSB_UNKNOWN;
    nusbRes.StorByNusb = 1;
    sprintf(line, "%s %s", fnStorageWithdraw, warning);
    inst_eng_stor_comp_note(compNote, sizeof(compNote));
    CHECK(inst_eq(compNote, line),
          "Components fits removal first and the lone-INF warning second");
    inst_eng_stor_comp_note(note, strlen(fnStorageWithdraw) + 1);
    CHECK(inst_eq(note, fnStorageWithdraw),
          "a short buffer preserves the removal text");
    sprintf(line, "%s %s %s", fnStorageWithdraw, warning,
            inst_page_text(INST_PT_STOR_T));
    inst_eng_stor_comp_note(note, sizeof(note));
    CHECK(inst_eq(note, line), "the NUSB note follows both messages when it fits");

    nusbHaveDriver = 1;
    CHECK(!inst_eng_stor_summary_final(), "ordinary storage notes still appear in Summary");
}

static void test_98_storage_advice(void)
{
    char note[400];
    unsigned i;
    static const DWORD builds[] = { 0x040007CEUL, 0x040008AEUL, 3000 };

    for (i = 0; i < sizeof(builds) / sizeof(builds[0]); i++) {
        reset(0);
        osv.dwBuildNumber = builds[i];
        if (i == 2) osv.dwMinorVersion = envNow.Minor = 90;
        storHere = storHalf = fixtureStorHalf = 1;
        inst_eng_stor_comp_note(note, sizeof(note));
        CHECK(strstr(note, i == 0 ? "INF pair is incomplete" :
                     "NTMAP.INF may take a disk") != NULL &&
              (i != 0 || !strstr(note, "stop Windows")),
              "Components shows the edition-specific lone-INF warning");
        inst_eng_stor_note(note, sizeof(note));
        CHECK(strstr(note, "without USBNTMAP.INF") != NULL &&
              (strstr(note, "would stop Windows") != NULL) == (i != 0),
              "the storage detail uses the edition-specific lone-INF warning");
        CHECK(stor_pair_left() &&
              strstr(output, i == 0 ? "pair is incomplete" : "NTMAP.INF would take it") &&
              (strstr(output, "stop Windows") != NULL) == (i != 0),
              "console shows the edition-specific lone-INF warning");

        output[0] = '\0';
        fixtureNtmap = 0;
        devs[0].Present = 1;
        devs[0].Inf = INST_INF_UAS;
        devs[0].Problem = 2;
        strcpy(devs[0].Driver, "DiskDrive\\0000");
        padInfSection = "Uas.MapDev";
        print_uas_fix(uas_fix(&devs[0]), "    ");
        CHECK(strstr(output, i == 0 ? "RDC UAS storage bridge" :
                     i == 1 ? "Install NUSB's mass-storage part" :
                              "Plug in any USB stick once") &&
              (i != 0 || !strstr(output, "NUSB")),
              "Uas.MapDev Code 2 recovery follows the Windows edition");
    }
}

static void test_98_ehci_offer(void)
{
    static const char ids[] = "PCI\\CC_0C0320\0";
    STK_FACTS found;
    STK_ENV env;

    reset(0);
    osv.dwBuildNumber = 0x040007CEUL;
    storHere = 1;
    nusbRes.Part[NUSB_PART_USB2] = NUSB_PS_UNREAD;
    devCount = stkCount = 1;
    devs[0].Present = 1;
    devs[0].Compat = ids;
    devs[0].CompatBytes = sizeof(ids);

    memset(&env, 0, sizeof(env));
    memset(&found, 0, sizeof(found));
    found.Type = STK_T_EHCI;
    found.Present = found.StatusRead = 1;
    found.Problem = 28;
    found.Service = "";
    inst_stk_classify(&found, &env, &stkCtrl[0]);
    read_ehci_offer();
    CHECK(stkEhciSys.Family == STK_EF_98 && stkEhciSys.NusbUsb2 == NUSB_PS_ABSENT &&
          stkEhci.State == STK_E_FREE && stkEhci.Offered,
          "first edition offers free EHCI despite unread SE-only NUSB state");

    found.HasDriver = found.FileState = 1;
    found.Status = STK_DN_STARTED;
    found.Problem = 0;
    found.Service = "otherhci";
    inst_stk_classify(&found, &env, &stkCtrl[0]);
    read_ehci_offer();
    CHECK(stkEhci.State == STK_E_OTHER && !stkEhci.Offered,
          "first edition withholds the offer for third-party EHCI");
}

static void test_nusb_override(void)
{
    static char *const switches[] = { "/storage", "/nostorage" };
    static const char warning[] =
        "USBSTOR.INF found alone. NTMAP.INF may take a disk and stop Windows.";
    char line[400];
    char warningOnly[sizeof(warning)];
    int i, offered, tick, file;
    char *args[3];

    args[0] = "setup";
    args[2] = "/nouas";
    for (i = 0; i < 2; i++) {
        reset(0);
        storHere = nusbHaveDriver = 1;
        nusbRes.Outcome = i ? NUSB_LEFT : NUSB_COHERENT;
        fnServed[INST_FN_STORAGE] = 1;
        CHECK(fn_read() && inst_eng_stor_state(&offered, &tick, line, sizeof(line)) ==
              INST_STOR_BOX && offered && !tick && !stor_will_install() &&
              strstr(line, inst_page_text(INST_PT_STOR_T)),
              "complete and partial NUSB show an unticked box with a reason");
        args[1] = switches[0];
        CHECK(inst_parse_args(3, args, &opts, line, sizeof(line)) == 0 &&
              fn_read() && inst_eng_stor_state(&offered, &tick, line, sizeof(line)) ==
              INST_STOR_BOX && offered && tick && stor_will_install(),
              "/storage explicitly selects RDC with NUSB already present");
        args[1] = switches[1];
        CHECK(inst_parse_args(3, args, &opts, line, sizeof(line)) == 0 &&
              fn_read() && !stor_will_install(),
              "/nostorage leaves RDC staging off");
    }

    reset(0);
    txFixture = 1;
    nusbHaveDriver = storHere = 1;
    nusbRes.Outcome = NUSB_CLEAN;
    CHECK(fn_read() &&
          inst_eng_stor_state(&offered, &tick, line, sizeof(line)) ==
          INST_STOR_BOX && offered && tick && storChosen &&
          stor_will_install(), "absent NUSB selects the RDC storage front end");
    inst_eng_stor_comp_note(line, sizeof(line));
    CHECK(strstr(line, "NUSB") == NULL, "clean Components text does not name NUSB");
    reset(0);
    txFixture = 1;
    nusbHaveDriver = storHere = 1;
    nusbRes.Outcome = NUSB_UNKNOWN;
    fnServed[INST_FN_STORAGE] = -1;
    CHECK(fn_read() && inst_eng_stor_state(&offered, &tick, line, sizeof(line)) ==
          INST_STOR_BOX && offered && !tick && strstr(line, "Setup cannot tell") &&
          !stor_will_install(), "mixed storage still reports the finding and does not stage");
    inst_eng_stor_comp_note(line, sizeof(line));
    CHECK(strstr(line, "NUSB") == NULL, "unattributed mixed storage does not name NUSB");
    /* An earlier run that ended without the storage driver keeps it out; a
     * first install a power cut stopped, or a later run's interrupted
     * storage install, does not. */
    for (i = 0; i < 3; i++) {
        reset(0);
        nusbHaveDriver = storHere = 1;
        nusbRes.Outcome = NUSB_CLEAN;
        arpAbsent = i == 1;
        if (i == 2) {
            journalOpen = ERROR_SUCCESS;
            journalValues = 1;
            pendingRow = INST_FN_STORAGE + 1;
        }
        CHECK(fn_read() && storChosen == (i != 0) &&
              fnChoice.Tick[INST_FN_STORAGE] == (i != 0) &&
              stor_will_install() == (i != 0),
              "only a run that stopped part way keeps its storage choice");
    }
    arpAbsent = 0;
    reset(0);
    txFixture = 1;
    nusbHaveDriver = storHere = 1;
    nusbRes.Outcome = NUSB_UNKNOWN;
    fnServed[INST_FN_STORAGE] = -1;
    CHECK(fn_read(), "read the mixed storage again");
    file = inst_nusb_index("USBSTOR.SYS");
    inst_nusb_file(&nusbIn, file, NUSB_PRESENT, instNusbFile[file].Hash[NUSB_P_33]);
    inst_eng_stor_comp_note(line, sizeof(line));
    CHECK(inst_eq(line, inst_page_text(INST_PT_STOR_T)) && !tick,
          "a partial NUSB install is named and the box stays unticked");

    storHalf = 1;
    inst_eng_stor_comp_note(line, sizeof(line));
    CHECK(strncmp(line, warning, sizeof(warning) - 1) == 0 &&
          line[sizeof(warning) - 1] == ' ' &&
          inst_eq(line + sizeof(warning), inst_page_text(INST_PT_STOR_T)),
          "the lone-INF warning comes before the NUSB note");
    inst_eng_stor_comp_note(warningOnly, sizeof(warningOnly));
    CHECK(inst_eq(warningOnly, warning), "a short buffer preserves the warning");

    storHalf = 0;
    nusbHaveDriver = 0;
    fnHad[INST_FN_STORAGE] = 1;
    inst_eng_stor_comp_note(line, sizeof(line));
    CHECK(inst_eq(line, fnStorageWithdraw),
          "withdrawal without a replacement does not invite ticking storage");

    reset(0);
    storHere = storUsb20u = storHalf = nusbHaveDriver = 1;
    nusbRes.Outcome = NUSB_UNKNOWN;
    CHECK(!stor_nusb_detected() && stor_outcome() == NUSB_UNKNOWN,
          "a USB 2.0 marker and a lone INF cannot authorize a storage override");

    inst_nusb_input_clear(&nusbIn);
    inst_eng_stor_comp_note(line, sizeof(line));
    CHECK(inst_eq(line, warning), "a lone INF can warn without NUSB evidence");
    nusbRes.StorByNusb = 1;
    inst_eng_stor_comp_note(line, sizeof(line));
    CHECK(strncmp(line, warning, sizeof(warning) - 1) == 0 &&
          line[sizeof(warning) - 1] == ' ' &&
          inst_eq(line + sizeof(warning), inst_page_text(INST_PT_STOR_T)),
          "a binding alone suffices to append the NUSB note");
}

static void test_legacy_external_uninstall(int nt)
{
    char journal[2048];
    char projected[512];
    FX_FILE *receipt;

    reset(nt);
    legacyReceipt = 1;
    legacyMade = 1;
    /* other_rec_load parses these bytes; append and recovery are stubbed. */
    sprintf(journal, "XHCI98 SET RECORD 1 Ext %s\r\n"
                     "F 12345678 %s %s\r\nD 12345678 %s\r\n",
            dir, oldHash, dst, dst);
    receipt = fx_add(legacyRecord, oldHash);
    receipt->bytes = journal;
    receipt->size = strlen(journal);
    fx_add("C:\\RDC\\EXTDRV\\foreign.bin", newHash);
    stageCount = 1;
    if (nt) {
        envNow.Major = 5;
        envNow.Minor = 1;
        strcpy(stageName[0], rel);
        sprintf(stageData[0], "own %s oem1.inf", oldHash);
    } else {
        strcpy(stageName[0], folder);
        strcpy(stageData[0], "DevicePath");
        sprintf(devicePath, "C:\\WIN\\INF;%s", folder);
    }
    CHECK(fn_read(), "main package keeps an earlier external receipt");
    CHECK(legacyReceipt && legacyMade == 1 && !legacyMadeWrites &&
          stageCount == 1 && file_state(dst) && file_state(legacyRecord) &&
          (nt ? inStore == 1 : strstr(devicePath, folder) != NULL),
          "upgrade planning preserves external publications, journal and copies");
    if (!nt) {
        CHECK(devicepath_compose(devicePath, toolDir, toolDir, projected,
                                 sizeof(projected), 2) == DP_COMPOSED &&
              strstr(projected, folder) != NULL,
              "98 SE shared function-folder publication keeps the external DevicePath entry");
        inst_copy(devicePath, projected, sizeof(devicePath));
    }
    opts.Uninstall = 1;
    opts.List = 1;
    CHECK(other_uninstall() && legacyReceipt && !legacyMadeWrites &&
          stageCount == 1 && file_state(dst) && file_state(legacyRecord),
          "uninstall preview preserves the legacy publication and copies");
    opts.List = 0;
    CHECK(other_uninstall(), "explicit uninstall withdraws the recorded external package");
    CHECK(!legacyReceipt && legacyMade == 2 && legacyMadeWrites == 1 &&
          stageCount == 0 && !file_state(legacyRecord) && !file_state(dst) &&
          legacyFolderRemoved,
          "uninstall removes the owned staging receipt and copy");
    CHECK(nt ? inStore == 0 : strstr(devicePath, folder) == NULL,
          "uninstall removes the OEM INF or the DevicePath entry");
    CHECK(file_state("C:\\RDC\\EXTDRV\\foreign.bin"),
          "uninstall preserves a file outside the receipt");
}

static void cleared_basic_cases(void)
{
    int nt;
    for (nt = 0; nt <= 1; ++nt) {
        int row = nt ? 4 : 0;
        reset(nt);
        envNow.Major = nt ? 5 : 4;
        envNow.Minor = nt ? 1 : 10;
        inst_fn_first(&fnChoice, &envNow, fnServed, NULL);
        CHECK(fnChoice.Tick[row], "Class floppy starts selected");
        opts.ChoiceCount = 1;
        opts.Choice[0].Tier = nt ? INST_TIER_BASIC : INST_TIER_CLASS;
        inst_fn_apply(&fnChoice, &envNow, &opts, NULL);
        CHECK(!fnChoice.Tick[row], "the old group switch clears its floppy variant");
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
    inst_fn_first(&fnChoice, &envNow, fnServed, NULL);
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
    CHECK_EQ(rows, INST_FN_COUNT - 1, "the Summary omits the two internal rows and adds one Basic decision");
    CHECK(strstr(summary.text, "- rdcuaud and rdcumidi:") &&
          !strstr(summary.text, "\n- rdcumidi:") && !strstr(summary.text, "rdcuuac1"),
          "the Summary has one Audio and MIDI line and no test-set line");
    CHECK(!strstr(summary.text, "CD/DVD: left out") &&
          strstr(summary.text, "- HID: left out, not carried in this family\n"),
          "the wizard Summary has the log's HID decision and no CD/DVD line");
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
    CHECK(copies == 3 && strstr(output, "rdcucdc.inf could not be staged"),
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
    CHECK(fn_pair(c.Row) && inst_eq(fn_folder(c.Row), "USBDRV\\storage\\RDC-STG"),
          "Realtek is an isolated pair");
    fn_image(c.Row, "C:\\RDC\\USBDRV\\storage\\RDC-STG\\rdcurtsm.inf", image, sizeof(image));
    CHECK(inst_eq(image, "C:\\RDC\\USBDRV\\storage\\RDC-STG\\rdcumsc.sys"),
          "the companion is the storage image in the same directory");
    attrError = ERROR_NO_MORE_FILES;
    CHECK(fn_stage_io(&c) && staged9x == 1 &&
          inst_eq(stagedFolder, "C:\\RDC\\USBDRV\\storage\\RDC-STG"),
          "only the isolated Realtek folder is published");
    otherInf = 1;
    CHECK(!fn_stage_io(&c) && staged9x == 1, "a foreign INF blocks publication");
    c.Row = INST_FN_VIDEO;
    CHECK(!fn_stage_io(&c), "rows without a manufacturer index cannot use this route");
    fx_add("C:\\WIN\\SYSTEM\\HID.VXD", oldHash);
    CHECK(cls_image("C:\\WIN", "HID.VXD"), "native 9x VxD image can prove service");
    strcpy(selectedPath, "C:\\RDC\\USBDRV\\storage\\RDC-STG\\rdcurtsm.inf");
    fnChoice.Tick[INST_FN_REALTEK] = 1;
    fn_install_row(INST_FN_REALTEK);
    CHECK(inst_eq(startedToken, "00000000"), "same-folder update keeps the stage record");
    strcpy(selectedPath, "C:\\RDC\\USBDRV\\storage\\98-me\\rdcurtsm.inf");
    fn_install_row(INST_FN_REALTEK);
    CHECK(startedToken[0] && !inst_eq(startedToken, "00000000"),
          "a base upgrade keeps the earlier stage record for retirement");

    strcpy(stageName[0], "C:\\RDC\\USBDRV\\storage\\98-me");
    strcpy(stageName[1], "C:\\RDC\\USBDRV\\storage\\RDC-STG");
    strcpy(stageData[0], "DevicePath");
    strcpy(stageData[1], "DevicePath");
    stageCount = 2;
    strcpy(devicePath, "C:\\RDC\\USBDRV\\storage\\98-me;C:\\RDC\\USBDRV\\storage\\RDC-STG");
    CHECK(other_unstage(INST_SET_EXT, toolDir, image, sizeof(image), 1, NULL,
                        0, NULL, stageName[1], NULL) &&
          inst_eq(devicePath, "C:\\RDC\\USBDRV\\storage\\RDC-STG") && stageCount == 1,
          "retirement drops the old path even if both share a legacy token");

    CHECK(devicepath_compose("C:\\RDC\\CLASS\\rdcurtsm;C:\\RDC\\USBDRV\\storage\\RDC-STG;C:\\RDC\\A1234567;C:\\INF",
                             toolDir, toolDir, line, sizeof(line), 1) &&
          inst_eq(line, "C:\\RDC\\CLASS\\rdcurtsm;C:\\RDC\\USBDRV\\storage\\RDC-STG;C:\\RDC\\A1234567;C:\\INF;C:\\RDC"),
          "DevicePath maintenance preserves the Realtek entry in its original order");
}

static int capture_offer(const char *rel, void *ctx)
{
    int *count = (int *)ctx;
    if (inst_pkg_offer_file(rel)) {
        char staged[INST_PATH_CHARS];
        offerCopy = rel;
        strcat(offerJournal, inst_pkg_stage_rel(rel, staged, sizeof(staged)));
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
        unsigned long Build;
    } systems[] = {
        { 0, 4, 0, INST_ARCH_X86, { NULL }, 0 },
        { 0, 4, 10, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", "rdcuprn.inf", "rdcuser9.inf" }, 1998 },
        { 0, 4, 10, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", "rdcuprn.inf", "rdcuser9.inf" }, 2222 },
        { 0, 4, 10, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", "rdcuprn.inf", NULL }, 1999 },
        { 0, 4, 10, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", "rdcuprn.inf", NULL }, 2221 },
        { 0, 4, 10, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", "rdcuprn.inf", NULL }, 0 },
        { 0, 4, 90, INST_ARCH_X86, { "rdcupad9.inf", "rdcumidi.inf", NULL, "rdcuser9.inf" } },
        { 1, 4, 0, INST_ARCH_X86, { NULL } },
        { 1, 5, 0, INST_ARCH_X86, { "rdcupad2.inf", "rdcumidi.inf", NULL, "rdcuser2.inf" } },
        { 1, 5, 1, INST_ARCH_X86, { "rdcupadx.inf", "rdcumidi.inf", NULL, "rdcuser2.inf" } },
        { 1, 5, 2, INST_ARCH_X86, { NULL, "rdcumidi.inf" } },
        { 1, 5, 2, INST_ARCH_AMD64, { "rdcupadx.inf", "rdcumidi.inf", NULL, "rdcuser2.inf" } },
        { 1, 6, 0, INST_ARCH_X86, { "rdcupadx.inf", "rdcumidi.inf" } },
        { 1, 6, 0, INST_ARCH_AMD64, { "rdcupadx.inf", "rdcumidi.inf", NULL, "rdcuser2.inf" } },
        { 1, 6, 1, INST_ARCH_X86, { NULL, "rdcumidi.inf" } },
        { 1, 6, 1, INST_ARCH_AMD64, { NULL, "rdcumidi.inf", NULL, "rdcuser2.inf" } },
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
        envNow.Build = systems[i].Build;
        pkgFam = inst_family(envNow.Nt, envNow.Arch);
        strcpy(root, "C:\\PKG");
        for (k = 0; k < 3; k++) {
            const char *local = k == 0 ? INST_AUDIO_INF : k == 1 ? INST_AUDIO_SYS : INST_AUDIO_CAT;
            if (pkg_path(local, path, sizeof(path))) fx_add(path, oldHash);
        }
        usbInclude = fnReady = 1;
        inst_fn_first(&fnChoice, &envNow, fnServed, NULL);
        inst_fn_group(&fnChoice, &envNow, INST_TIER_CLASS, 1);
        for (j = 0; j < 4; j++) {
            row = INST_FN_GAMEPAD + j;
            inf = systems[i].Inf[j];
            CHECK_EQ(inst_fn_for(row, &envNow), inf != NULL, "release offer OS and width");
            CHECK_EQ(fnChoice.Tick[row], inf != NULL && j != 0, "Class group skips gamepads");
        }
        inst_fn_first(&fnChoice, &envNow, fnServed, NULL);
        for (j = 0; j < 4; j++) {
            row = INST_FN_GAMEPAD + j;
            CHECK_EQ(fnChoice.Tick[row], systems[i].Inf[j] != NULL && j != 0,
                     "release Class starts ticked and Manufacturer starts clear");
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
            /* The 64-bit serial set adds its catalog to the three. */
            count = envNow.Arch == INST_ARCH_AMD64 && j == 3 ? 4 :
                    (envNow.Arch == INST_ARCH_AMD64 || j == 2 || j == 3) ? 3 : 2;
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
            /* The game pad row is for removal only (design record 0288). */
            CHECK(fn_available(row) == (row != INST_FN_GAMEPAD),
                  "the complete set becomes individually checkable, but for the game pad");
            if (envNow.Nt) {
                const char *const dir[] = { "C:\\PKG\\nt-x86", "C:\\PKG\\nt-x64" };
                strcpy(pkgDir, dir[envNow.Arch == INST_ARCH_AMD64]);
                fnReleaseRow = row;
                copies = 0;
                CHECK(package_files(capture_release, &copies) && copies == count,
                      "NT media contains the complete set for SetupCopyOEMInf");
                fnReleaseRow = -1;
            } else {
                CHECK(offer_9x_selected(fn_9x_offer(row)) == (row != INST_FN_GAMEPAD),
                      "9x uses its selected INF on DevicePath, but for the game pad");
                if (row == INST_FN_SERIAL) {
                    for (k = 0; k < count; ++k) {
                        file = inst_fn_release_file(row, &envNow, k);
                        CHECK(offer_9x_selected(inst_pkg_rel(pkgFam, file)),
                              "98 FE, SE and ME select all three serial files for staging");
                    }
                }
            }
        }
        inst_fn_all(&fnChoice, &envNow, NULL, 0);
        for (j = 0; j < 4; j++) {
            CHECK_EQ(fnChoice.Tick[INST_FN_GAMEPAD + j], systems[i].Inf[j] != NULL && j != 0,
                     "clearing Select all restores fresh choices");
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
    CHECK(!fn_stage_io(&c) && copies == 3 && intent[0] && oldRecord[0],
          "gamepad staging failure leaves its journal for recovery");

    memset(&c, 0, sizeof(c));
    c.Row = INST_FN_GAMEPAD;
    CHECK(fn_recover(&c, "recover") && !intent[0] && !oldRecord[0] &&
          !file_state(pending.Path),
          "gamepad recovery rolls back a failed stage with only a media digest");
}

static void test_release_install(void)
{
    static const char midiCopyFailed[] = "rdcumidi: failed: could not copy installation files.\n";
    INST_FN_RECORD record;
    const char *result;

    reset(1);
    releaseFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    fnChoice.Tick[INST_FN_GAMEPAD] = fnChoice.Tick[INST_FN_SERIAL] = 1;
    inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 1);
    fnMissing[INST_FN_AUDIO] = 0;
    release_source(pkgDir, INST_FN_GAMEPAD);
    release_source("C:\\MEDIA\\rdcupad", INST_FN_GAMEPAD);
    release_source("C:\\MEDIA\\rdcumidi", INST_FN_MIDI);
    release_source("C:\\MEDIA\\rdcuser", INST_FN_SERIAL);
    cls_install();
    CHECK(inst_fn_record_parse(releaseSelection[INST_FN_GAMEPAD], &record) &&
          record.Mode == 'S' && copies == 3 && othDriver == NULL &&
          file_state("C:\\LEGACY\\CLASS\\rdcupad.inf") &&
          !file_state("C:\\RDC\\CLASS\\rdcupad.inf"),
          "real gamepad install stages from its media and copies its fixed CLASS marker");
    CHECK(inst_fn_record_parse(releaseSelection[INST_FN_MIDI], &record) &&
          record.Mode == 'S' && file_state("C:\\LEGACY\\CLASS\\rdcumidi.inf"),
          "the Audio and MIDI choice stages MIDI through its release transaction");
    CHECK(inst_fn_record_parse(releaseSelection[INST_FN_SERIAL], &record) &&
          record.Mode == 'C' && file_state("C:\\LEGACY\\CLASS\\rdcuser.inf") &&
          stageCount == 1 && inst_eq(stageName[0], "rdcuserc.inf"),
          "serial stages the child and keeps copy-only mode for the parent");
    CHECK(mediaCopies[INST_FN_GAMEPAD] == 1 && mediaCopies[INST_FN_MIDI] == 1 &&
          mediaCopies[INST_FN_SERIAL] == 1 && fnReleaseRow == -1 &&
          inst_eq(srcDir, "C:\\LOCAL"),
          "NT copy loop copies each selected row and restores the controller source");

    reset(1);
    releaseFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    releaseCopyFailure = INST_FN_MIDI;
    inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 1);
    fnChoice.Tick[INST_FN_SERIAL] = 1;
    release_source("C:\\MEDIA\\rdcumidi", INST_FN_MIDI);
    release_source("C:\\MEDIA\\rdcuser", INST_FN_SERIAL);
    cls_install();
    CHECK(flagFailed && mediaCopies[INST_FN_MIDI] == 1 &&
          !releaseSelection[INST_FN_MIDI][0] &&
          !file_state("C:\\LEGACY\\CLASS\\rdcumidi.inf") &&
          releaseSelection[INST_FN_SERIAL][0] && inst_eq(srcDir, "C:\\LOCAL"),
          "NT copy loop skips a failed media copy and continues with the next row");
    result = strstr(output, midiCopyFailed);
    CHECK(result && !strstr(result + strlen(midiCopyFailed), midiCopyFailed),
          "the run log reports the MIDI copy failure once");
}

static BOOL midi_stage_copy(const char *inf, const char *media, DWORD type,
                            DWORD flags, char *dest, DWORD cap, DWORD *needed,
                            char **leaf)
{
    int occupied = file_state(midiOem) == 1;

    (void)needed;
    CHECK(inst_eq(inf, "C:\\LOCAL\\rdcumidi.inf") && inst_eq(media, srcDir) &&
          type == SPOST_PATH && flags == 0 &&
          inst_starts(othDriver, "rdcumidi\\Transactions\\"),
          "MIDI stages from its release media in a new transaction");
    copies++;
    inst_copy(dest, occupied ? "oem88.inf" : "oem87.inf", cap);
    *leaf = dest;
    return CopyFileA(inf, occupied ? midiNewOem : midiOem, 1);
}

static void test_nt_midi_oem_reuse(void)
{
    static const char marker[] = "C:\\LEGACY\\CLASS\\rdcumidi.inf";
    int state;

    for (state = 0; state < 3; state++) {
        reset(1);
        classOwned = releaseFixture = 1;
        envNow.Major = 5;
        envNow.Minor = 1;
        pkgFam = INST_FAM_NT86;
        strcpy(root, "C:\\PKG");
        release_text("C:\\PKG\\USBDRV\\audio\\nt-x86\\rdcuaud.inf", "new", newHash);
        release_text("C:\\PKG\\USBDRV\\audio\\nt-x86\\rdcuaud.sys", "new", newHash);
        release_source("C:\\PKG\\USBDRV\\midi\\nt-x86", INST_FN_MIDI);
        release_source(srcDir, INST_FN_MIDI);
        release_text(marker, "new", newHash);
        sprintf(releaseSelection[INST_FN_MIDI], "2 S 00000000 %s %s", newHash, marker);
        stageCount = 1;
        strcpy(stageName[0], "rdcumidi.inf");
        sprintf(stageData[0], "own %s oem87.inf", newHash);
        if (state != 0) {
            release_text(midiOem, state == 1 ? "old" : "new", state == 1 ? oldHash : newHash);
        }
        api.CopyOem = midi_stage_copy;

        CHECK(fn_read() && fnHad[INST_FN_MIDI] && fnChoice.Tick[INST_FN_MIDI] &&
              devCount == 0, "the earlier MIDI selection stays selected without a bound device");
        fn_install_row(INST_FN_MIDI);
        CHECK_EQ(copies, state == 2 ? 0 : 1,
                 "MIDI restages a missing or different OEM INF and reuses a matching copy");
        CHECK(other_store_holds(state == 1 ? "oem88.inf" : "oem87.inf", newHash) == 1 &&
              !flagFailed && fnMidiResult == NULL,
              "MIDI ends with the selected INF in the OEM store");
        CHECK(state != 1 || other_store_holds("oem87.inf", oldHash) == 1,
              "restaging leaves the different OEM INF in place");
    }
}

static void test_nt_audio_midi_carry(void)
{
    static const char marker[] = "C:\\LEGACY\\CLASS\\rdcumidi.inf";
    char line[400];
    int earlier, tier, tick, way;

    for (earlier = 0; earlier < 2; earlier++) {
        reset(1);
        classOwned = releaseFixture = 1;
        envNow.Major = 5;
        envNow.Minor = 1;
        pkgFam = INST_FAM_NT86;
        strcpy(root, "C:\\PKG");
        release_text("C:\\PKG\\USBDRV\\audio\\nt-x86\\rdcuaud.inf", "new", newHash);
        release_text("C:\\PKG\\USBDRV\\audio\\nt-x86\\rdcuaud.sys", "new", newHash);
        release_source("C:\\PKG\\USBDRV\\midi\\nt-x86", INST_FN_MIDI);
        if (earlier) {
            sprintf(releaseSelection[INST_FN_MIDI], "2 C 00000000 %s %s", oldHash, marker);
            release_text(marker, "old", oldHash);
        }

        CHECK(fn_read() && fnHad[INST_FN_MIDI] == earlier && !fnHad[INST_FN_AUDIO] &&
              !copies && !stagedReads,
              "NT recognizes an earlier copy-only MIDI record without an OEM INF or Audio");
        CHECK(inst_eng_fn_state(INST_FN_AUDIO, &tier, &tick, &way) &&
              tick == earlier && fnChoice.Tick[INST_FN_MIDI] == earlier,
              "the NT Audio and MIDI box follows the earlier MIDI selection");
        CHECK(inst_eng_fn_line(INST_FN_AUDIO, NULL, line, sizeof(line)) &&
              inst_eq(line, earlier ? "rdcuaud and rdcumidi: staged for Windows to bind" :
                                      "rdcuaud and rdcumidi: not selected"),
              "the NT plan stages both halves only when the combined box starts ticked");
    }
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

/* Design record 0288: a run of Setup takes no earlier game pad driver back. */
static void test_release_gamepad_retired(void)
{
    char line[INST_PATH_CHARS + 128];
    char kept[sizeof(releaseSelection[0])];

    reset(1);
    releaseFixture = 1;
    envNow.Major = 6;
    envNow.Minor = 0;
    envNow.Arch = INST_ARCH_AMD64;
    fnChoice.Tick[INST_FN_GAMEPAD] = 1;
    api.CopyOem = release_stage_copy;
    release_source(srcDir, INST_FN_GAMEPAD);
    fn_install_row(INST_FN_GAMEPAD);
    inst_copy(kept, releaseSelection[INST_FN_GAMEPAD], sizeof(kept));
    journalValues = 1;

    fnChoice.Tick[INST_FN_GAMEPAD] = 0;
    fn_install_row(INST_FN_GAMEPAD);
    CHECK(kept[0] && inst_eq(releaseSelection[INST_FN_GAMEPAD], kept),
          "an unticked game pad row keeps the earlier package");
    fnChoice.Tick[INST_FN_GAMEPAD] = 1;
    envNow.Minor = 1;
    fn_install_row(INST_FN_GAMEPAD);
    CHECK(inst_eq(releaseSelection[INST_FN_GAMEPAD], kept),
          "a Windows the row does not serve keeps the earlier package");

    envNow.Minor = 0;
    fnReady = 1;
    fnHad[INST_FN_GAMEPAD] = 1;
    fnMissing[INST_FN_GAMEPAD] = 1;
    CHECK(!inst_eng_fn_line(INST_FN_GAMEPAD, NULL, line, sizeof(line)),
          "a package without the game pad driver shows no line for it");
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
    CHECK(fn_media_inf(srcDir, "00000000", INST_FN_GAMEPAD, 1, NULL, NULL) == NULL,
          "an oversized release member cannot overrun the expected media list");
    releaseTableFixture = 0;
}

/* Task 8.16: the local media list of the 64-bit serial set names its four
 * members; the 32-bit three and the earlier pair keep their readings. */
static void test_release_serial_x64_media(void)
{
    static char ser64[] = "rdcuser2.inf\r\nrdcuser.sys\r\nrdcuserc.inf\r\nrdcuser.cat\r\nEND\r\n";
    static char ser86[] = "rdcuser2.inf\r\nrdcuser.sys\r\nrdcuserc.inf\r\nEND\r\n";
    static char pair[] = "rdcuser2.inf\r\nrdcuser.sys\r\nEND\r\n";
    static char extra[] = "rdcuser2.inf\r\nrdcuser.sys\r\nrdcuserc.inf\r\nrdcuser.cat\r\nextra.cat\r\nEND\r\n";
    static char reorder[] = "rdcuser2.inf\r\nrdcuser.sys\r\nrdcuser.cat\r\nrdcuserc.inf\r\nEND\r\n";
    static char *const lists[] = { ser64, ser86, pair, extra, reorder };
    static const int want[] = { 4, 3, 2, 0, 0 };
    char path[INST_PATH_CHARS];
    const char *inf;
    int i, members;

    reset(1);
    join(path, sizeof(path), srcDir, FN_RETIRED_LIST);
    for (i = 0; i < (int)(sizeof(lists) / sizeof(lists[0])); i++) {
        release_text(path, lists[i], newHash);
        members = 0;
        inf = fn_media_inf(srcDir, "00000000", INST_FN_SERIAL, 1, NULL, &members);
        CHECK_EQ(inf != NULL, want[i] != 0, "serial media list recognised by its members");
        CHECK(want[i] == 0 || (inf != NULL && inst_eq(inf, "rdcuser2.inf") && members == want[i]),
              "serial media list gives the adapter INF and its member count");
    }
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
        inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 1);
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
        if (keep == 3) {
            CHECK(strstr(releaseSelection[INST_FN_MIDI], oldHash) && flagFailed &&
                  strstr(output, "rdcumidi: failed: staging did not complete.\n") &&
                  !strstr(output, "rdcumidi: failed.\n"),
                  "the run log names the MIDI staging failure that kept the prior selection");
        } else {
            CHECK(strstr(releaseSelection[INST_FN_MIDI], newHash) != NULL,
                  "NT upgrade reads the old Selection format and commits the newly staged INF");
        }
        if (keep >= 5 && keep <= 7) {
            CHECK(flagFailed &&
                  strstr(output, "rdcumidi: failed: installed image could not be updated.\n") &&
                  !strstr(output, "rdcumidi.sys: installed image update failed.\n") &&
                  !strstr(output, "rdcumidi: completed.\n"),
                  "the run log names the MIDI image failure after the INF stages");
        }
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
            CHECK(releaseSelection[INST_FN_GAMEPAD][0] && !strstr(output, "rdcupad: removed."),
                  "an unticked game pad row is not withdrawn by a run of Setup");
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
    /* Task 8.16: the 64-bit serial set is signed by the same certificate. */
    fnChoice.Tick[INST_FN_GAMEPAD] = 0;
    fnChoice.Tick[INST_FN_SERIAL] = 1;
    CHECK(fn_trust_needed(), "selected Vista x64 serial requires FD trust");
    envNow.Minor = 1;
    CHECK(fn_trust_needed(), "selected 7 x64 serial requires FD trust");
    envNow.Major = 5;
    envNow.Minor = 2;
    CHECK(fn_trust_needed(), "selected XP x64 serial requires FD trust");
    envNow.Major = 6;
    envNow.Minor = 2;
    CHECK(!fn_trust_needed(), "serial is not offered on 8 x64 and needs no FD trust");
    envNow.Minor = 0;
    fnChoice.Tick[INST_FN_SERIAL] = 0;
    fnChoice.Tick[INST_FN_GAMEPAD] = 1;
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
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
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
        CHECK(fn_remove_release(0, 0) == (mode == 1 || mode == 2) &&
              (releaseSelection[INST_FN_GAMEPAD][0] != '\0') == (mode == 0 || mode == 3),
              "withdrawal keeps the row when its package is bound or trust is unreadable");
        if (mode == 0 || mode == 3) {
            devCount = 0;
            CHECK(fn_remove_all(1) && releaseSelection[INST_FN_GAMEPAD][0],
                  "the final cleanup leaves a row the release withdrawal kept");
        }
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
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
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
                   FN_TRUST_MIDI_CAT_SHA256);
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

static int serialMediaX64;
static void serial_media_tag(char *dir, char *parent, char *child);

/* A store package of one INF of an earlier 64-bit serial release. */
static void trust_serial_media(const char *inf)
{
    static const char *const shared[] = { "rdcuser.sys", "rdcuser.cat" };
    static char adapter[] = "[Version]\r\n; adapter\r\n", child[] = "[Version]\r\n; child\r\n";
    char dir[INST_PATH_CHARS], from[INST_PATH_CHARS], to[INST_PATH_CHARS];
    int i;

    serialMediaX64 = 1;
    serial_media_tag(dir, adapter, child);
    serialMediaX64 = 0;
    for (i = 0; i < 3; i++) {
        join(from, sizeof(from), dir, i == 0 ? inf : shared[i - 1]);
        join(to, sizeof(to), "C:\\STORE", i == 0 ? inf : shared[i - 1]);
        CHECK(CopyFileA(from, to, 0), "store one serial package of the earlier release");
    }
}

static void test_fd_trust_release_evidence(void)
{
    static char pad64[] = "rdcupadx.inf\r\nrdcupad.sys\r\nrdcupad.cat\r\nEND\r\n";
    static const char padInf[] = "C:\\STORE\\rdcupadx.inf";
    static const char padCat[] = "C:\\STORE\\rdcupad.cat";
    static const char padSys[] = "C:\\STORE\\rdcupad.sys";
    static const char mediaSys[] = "C:\\LEGACY\\2C600899\\rdcupad.sys";
    int mode;

    for (mode = 0; mode < 18; mode++) {
        int keep = mode >= 15 || mode == 11 || mode == 0 || mode == 2 || mode == 4 || mode == 5 ||
                   mode == 6 || mode == 8 || mode == 9 || mode == 13 || mode == 14;
        reset(1);
        envNow.Arch = INST_ARCH_AMD64;
        envNow.Major = 10;
        releaseFixture = 1;
        inStore = keptRetry = 0;
        opts.Uninstall = opts.Yes = 1;
        certMask = 3;
        certOwned = 2;
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        if (mode == 9) {
            trust_device("rdcuaud", "C:\\STORE\\rdcuaud.inf", "C:\\STORE\\rdcuaud.cat",
                         FN_TRUST_AUDIO_CAT_SHA256);
        } else if (mode >= 13) {
            /* Task 8.16: a 64-bit serial adapter bound to rdcuser2.inf, or
             * from mode 16 its Ports child bound to rdcuserc.inf. */
            const char *serial = mode >= 16 ? "C:\\STORE\\rdcuserc.inf" : "C:\\STORE\\rdcuser2.inf";

            trust_device("rdcuser", serial, "C:\\STORE\\rdcuser.cat",
                         mode == 13 || mode == 16 ? FN_TRUST_SERIAL_CAT_SHA256 : oldHash);
            if (mode == 15 || mode == 17) {
                trust_serial_media(strrchr(serial, '\\') + 1);
            }
        } else {
            trust_device("rdcupad", padInf, padCat, mode == 7 ? NULL :
                         mode == 8 ? FN_TRUST_PAD_CAT_SHA256 :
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
        if (mode >= 10 && mode <= 12) { fixtureSigner = mode - 8; }
        if (mode == 14) { fixtureSigner = 3; }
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
              mode == 13 ? "the serial catalog's digest retains trust" :
              mode == 14 ? "the serial row reaches the signer check" :
              mode == 15 ? "earlier 64-bit serial media proves the adapter's package" :
              mode == 16 ? "the serial catalog's digest retains trust for a Ports child" :
              mode == 17 ? "earlier 64-bit serial media proves the Ports child's package" :
                           "an invalid or absent signature does not retain trust");
        if (mode == 2 || (mode >= 10 && mode <= 14 && mode != 13)) {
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
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
        api.GetClassDevs = fixture_devices;
        api.Destroy = fixture_destroy;
        release_tagged("2C600899", pad64, "old", oldHash);
        release_tagged("0CBFE02E", midi, "new", newHash);
        sprintf(releaseSelection[INST_FN_MIDI], "2 C 00000000 %s %s", newHash, midiMarker);
        fx_add(midiMarker, newHash);
        if (uas) {
            trust_device("rdcuas", "C:\\STORE\\rdcuas.inf", "C:\\STORE\\rdcuas.cat",
                         FN_TRUST_UAS_CAT_SHA256);
            fx_add("C:\\STORE\\rdcuas.sys", oldHash);
        } else {
            trust_device("rdcupad", "C:\\STORE\\rdcupadx.inf", "C:\\STORE\\rdcupad.cat",
                         FN_TRUST_PAD_CAT_SHA256);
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
    static char list[] = "USBDRV\\98-ME\\rdcupad9.inf\r\n"
                         "USBDRV\\98-ME\\rdcupad.sys\r\nEND\r\n";
    static const char flatSys[] = "C:\\RDC\\USBDRV\\98-ME\\rdcupad.sys";
    static const char flatInf[] = "C:\\RDC\\USBDRV\\98-ME\\rdcupad9.inf";
    static const char padInf[] =
        "[Version]\r\nSignature=\"$CHICAGO$\"\r\nClass=HIDClass\r\n"
        "Provider=%%Provider%%\r\nDriverVer=%s\r\n"
        "[Manufacturer]\r\n%%Provider%%=Models\r\n"
        "[Models]\r\nPad=RDCUPAD,USB\\VID_045E&PID_028E\r\n"
        "[RDCUPAD]\r\n%s\r\n%s\r\n"
        "[RDCUPAD.Copy]\r\n%s\r\n"
        "[RDCUPAD.AddReg]\r\nHKR,,%s,,%s\r\nHKR,,DevLoader,,*ntkern\r\n"
        "[Strings]\r\nProvider=\"%s\"\r\n"
        "[SourceDisksNames]\r\n1=%%Provider%%,,,\r\n";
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
        refresh_reset(0);
        strcpy(root, "C:\\PKG");
        strcpy(srcDir, "C:\\RDC");
        fnChoice.Tick[INST_FN_GAMEPAD] = mode != 5;
        release_text("C:\\RDC\\RDCUINST.LST", list, newHash);
        fx_add(flatSys, newHash);
        fx_add("C:\\PKG\\USBDRV\\gamepad\\98-me\\rdcupad.sys",
               mode == 4 ? oldHash : newHash);
        release_text("C:\\PKG\\USBDRV\\gamepad\\98-me\\rdcupad9.inf", newPadInf, newInfHash);
        if (!project_offer_9x(fn_9x_offer(INST_FN_GAMEPAD), flatInf)) {
            CHECK(0, "stage and publish the gamepad INF");
            continue;
        }
        CHECK(same_file3(flatInf, "C:\\PKG\\USBDRV\\gamepad\\98-me\\rdcupad9.inf") == 0,
              "the staged gamepad INF differs from the package INF");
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
            if (mode == 2) {
                char projected[512];
                CHECK(inst_9x_inf_media(oldPadInf, "C:\\RDC\\USBDRV\\gamepad\\98-me",
                                         projected, sizeof(projected)) != 0,
                      "project the installed 0.1.0.0 gamepad INF for its old media");
                strcpy(oldPadInf, projected);
            }
            inst_sha256((const unsigned char *)oldPadInf, strlen(oldPadInf), oldInfHash);
            release_text(installedInf, oldPadInf, oldInfHash);
        } else {
            CHECK(CopyFileA(flatInf, installedInf, TRUE),
                  "the wizard binds from the projected gamepad INF");
        }
        fx_add(live, oldHash);
        refresh_dev(1, "RETROD~2.INF", 1);
        strcpy(devs[0].Service, "rdcupad");
        imageInf = installedInf;
        imageInfRow = INST_FN_GAMEPAD;
        imageInfMedia = flatInf;
        imageInfShort = "C:\\WIN\\INF\\OTHER\\RETROD~2.INF";
        imageInfSource = flatInf;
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
                  same_file(installedInf, flatInf),
                  "98 SE updates the SYS and the owned INF with an older or equal DriverVer");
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
                CHECK(strstr(output, "rdcupad: 1 has an "
                             "unverified binding; left in place.") != NULL,
                      "98 SE names the device with the unverified binding");
                if (mode == 17) {
                    CHECK(!queue9x && flagFailed && !file_state(side),
                          "98 SE rejects a different AddReg directive");
                }
                CHECK(!file_state(side) && !same_file(installedInf, flatInf),
                      mode == 11 ? "98 SE rejects a newer bound DriverVer" :
                      mode == 13 ? "98 SE rejects an unreadable bound DriverVer" :
                      mode == 14 ? "98 SE rejects a different CopyFiles directive" :
                      mode == 15 ? "98 SE rejects a different RDCUPAD.Copy payload" :
                      mode == 16 ? "98 SE requires the NTMPDriver AddReg value name" :
                      "98 SE rejects an older INF without matching ownership");
            }
        }
    }
    refresh_end();
}

static int fixture_image_store(const char *oem, void *alt, const char *locale,
                               char *path, DWORD cap, DWORD *needed)
{
    const char *inf = rebindSys == NULL ? "rdcumidi.inf" :
                      rebindRow == INST_FN_AUDIO ? INST_AUDIO_INF :
                      rebindRow == INST_FN_VIDEO ? INST_VID_INF :
                      rebindRow == INST_FN_SERIAL ? "rdcuser2.inf" : "rdcumidi.inf";

    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, "oem41.inf") || inst_eq(oem, "oem42.inf"),
          "read only the bound or staged OEM package");
    join(path, cap, inst_eq(oem, "oem41.inf") ? "C:\\OLDSTORE" : "C:\\STORE", inf);
    return 1;
}

static int fixture_remove_image(const char *oem, DWORD flags, void *reserved)
{
    (void)reserved;
    CHECK(!flags && inst_eq(oem, "oem42.inf"), "only undo the newly published package, without force");
    imageRemoves++;
    return !imageRemoveRefused && fx_delete("C:\\WIN\\INF\\oem42.inf");
}

static BOOL fixture_stage_image(const char *inf, const char *media, DWORD type, DWORD flags,
                                char *outPath, DWORD cap, DWORD *needed, char **leaf)
{
    static const char oem[] = "C:\\WIN\\INF\\oem42.inf";
    const char *name;
    char from[INST_PATH_CHARS], to[INST_PATH_CHARS];
    int i;
    const char *members[3];

    members[0] = inf_only_leaf(inf);
    members[1] = rebindSys;
    members[2] = envNow.Arch != INST_ARCH_AMD64 ? NULL :
                 rebindRow == INST_FN_AUDIO ? INST_AUDIO_CAT : "rdcumidi.cat";
    (void)needed;
    CHECK(type == SPOST_PATH && flags == INST_SP_COPY_NOOVERWRITE && inst_eq(media, srcDir),
          "stage from the complete immutable media directory without overwriting a package");
    inst_copy(outPath, oem, cap);
    *leaf = imageBadComponent ? outPath + strlen(oem) :
            outPath + strlen(oem) - strlen("oem42.inf");
    if (file_state(oem) == 1 && flags == INST_SP_COPY_NOOVERWRITE) {
        SetLastError(ERROR_FILE_EXISTS);
        return FALSE;
    }
    copies++;
    for (i = 0; i < 3 && (name = members[i]) != NULL; i++) {
        join(from, sizeof(from), media, name);
        join(to, sizeof(to), "C:\\STORE", name);
        if (!CopyFileA(from, to, 0)) {
            return FALSE;
        }
        if (i == 2 && restageBadCat) {
            fx_add(to, oldHash);
        }
    }
    join(from, sizeof(from), media, members[0]);
    CHECK(CopyFileA(from, oem, 0), "publish the new OEM INF");
    if (rebindLostOwner) {
        strcpy(devs[0].InfPath, "oem43.inf");
    }
    return TRUE;
}

static BOOL fixture_reuse_bound_image(const char *inf, const char *media, DWORD type, DWORD flags,
                                      char *dest, DWORD cap, DWORD *needed, char **leaf)
{
    static const char oem[] = "C:\\WIN\\INF\\oem41.inf";

    (void)needed;
    CHECK(type == SPOST_PATH && flags == INST_SP_COPY_NOOVERWRITE &&
          inst_eq(media, srcDir) && same_file(inf, oem),
          "SetupAPI finds the published MIDI INF byte for byte");
    inst_copy(dest, oem, cap);
    *leaf = dest + strlen("C:\\WIN\\INF\\");
    stageCount++;
    SetLastError(ERROR_FILE_EXISTS);
    return FALSE;
}

static void test_release_image_store_collision(void)
{
    static char midi[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                         "DriverVer=01/01/2001,0.1.1.0\r\n";
    static const char inf[] = "C:\\RDC\\rdcumidi.inf";
    static const char sys[] = "C:\\RDC\\rdcumidi.sys";
    static const char oem[] = "C:\\WIN\\INF\\oem41.inf";
    static const char storedInf[] = "C:\\OLDSTORE\\rdcumidi.inf";
    static const char storedSys[] = "C:\\OLDSTORE\\rdcumidi.sys";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcumidi.sys";
    static const char advice[] =
        "rdcumidi.sys: Use Device Manager's Update Driver with the package folder.";
    int present, run;

    for (present = 0; present <= 1; present++) {
        reset(1);
        envNow.Major = 6;
        envNow.Minor = 0;
        envNow.Arch = INST_ARCH_X86;
        strcpy(srcDir, "C:\\RDC");
        rebindSys = "rdcumidi.sys";
        rebindRow = INST_FN_MIDI;
        applyImagePath = "System32\\Drivers\\rdcumidi.sys";
        installedImageVersion = 1;
        offeredImageVersion = 2;
        api.StoreLocation = fixture_image_store;
        api.CopyOem = fixture_reuse_bound_image;
        api.UninstallOem = fixture_remove_image;
        refreshCalls = 0;
        release_text(inf, midi, newHash);
        release_text(oem, midi, newHash);
        release_text(storedInf, midi, newHash);
        fx_add(sys, newHash);
        fx_add(storedSys, oldHash);
        fx_add(live, oldHash);
        devCount = 1;
        strcpy(devs[0].Id, "1");
        strcpy(devs[0].Service, "rdcumidi");
        strcpy(devs[0].InfPath, "oem41.inf");
        devs[0].InfPathState = 1;
        devs[0].Present = present;
        for (run = 1; run <= 2; run++) {
            const char *line;
            int result;

            flagSteps = 0;
            output[0] = '\0';
            result = fn_apply_image(INST_FN_MIDI, inf, NULL);
            line = strstr(output, advice);
            CHECK(result == 4 && inst_exit_code(0, flagFailed, flagRestart, flagSteps) == INST_EXIT_STEPS &&
                  line && !strstr(line + 1, advice) && !strstr(output, "installed image update failed") &&
                  !strstr(output, "could not verify the staged driver package"),
                  "Vista defers an identical MIDI INF with a stale store SYS to Device Manager");
            CHECK(stageCount == run && !imageRemoves && !refreshCalls && !flagChanged &&
                  !queueNt && !imageRestart[0] && inst_eq(devs[0].InfPath, "oem41.inf") &&
                  same_file(storedInf, inf) && same_file(oem, inf) &&
                  same_file(storedSys, live) && !same_file(storedSys, sys),
                  "Vista keeps the bound MIDI store and live SYS across identical-INF retries");
        }
    }
}

static const char *classFixtureInf;
static DWORD classFixtureSelected, classFixtureList;
static int classFixtureReleased, classFixtureDenied, classFixtureAlias;

static BOOL class_fixture_set(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DEVINSTALL_PARAMS_A *ip)
{
    CHECK(!classFixtureReleased || (ip->FlagsEx & INST_DI_FLAGSEX_NO_CLASSLIST_NODE_MERGE),
          "the single-INF class list preserves separate model nodes");
    return refresh_set_di(set, data, ip);
}

static BOOL class_fixture_build(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(!classFixtureList && inst_eq(refreshInf, "C:\\STORE\\rdcumidi.inf"),
          "build each list for the devnode from the staged store INF");
    classFixtureList = type;
    return TRUE;
}

static BOOL class_fixture_release(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == classFixtureList, "destroy the list with its original type");
    classFixtureList = 0;
    classFixtureReleased++;
    return TRUE;
}

static BOOL class_fixture_call(DI_FUNCTION code, HDEVINFO set, SP_DEVINFO_DATA *data)
{
    (void)set; (void)data;
    CHECK(code == INST_DIF_SELECTBESTCOMPATDRV && classFixtureList == INST_SPDIT_COMPATDRIVER,
          "the historic class installer saw an empty compatible list");
    SetLastError(INST_ERROR_NO_COMPAT_DRIVERS);
    return FALSE;
}

static const char *class_fixture_model(DWORD index, char *description, size_t cap)
{
    const char *p = inst_inf_section(classFixtureInf, "Models.NTx86.5.1");
    static char value[128];
    char line[128];

    while ((p = inst_inf_line(p, line, sizeof(line))) != NULL) {
        if (inst_inf_kv(line, description, cap, value, sizeof(value)) && index-- == 0) {
            return value;
        }
    }
    return NULL;
}

static BOOL class_fixture_enum(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type,
                               DWORD index, SP_DRVINFO_DATA_A *node)
{
    (void)set; (void)data;
    CHECK(type == classFixtureList && node->cbSize == sizeof(*node),
          "enumerate nodes in the requested per-device list");
    /* The fixture devnode has USB hardware IDs. The decorated models have only manual IDs. */
    if (type == INST_SPDIT_COMPATDRIVER ||
        class_fixture_model(index, node->Description, sizeof(node->Description)) == NULL) {
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }
    node->Index = index;
    return TRUE;
}

static BOOL class_fixture_detail(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_A *node,
                                 SP_DRVINFO_DETAIL_DATA_A *detail, DWORD size, DWORD *need)
{
    char description[64];

    (void)set; (void)data; (void)size; (void)need;
    /* Windows may report the staged INF under its published name. */
    inst_copy(detail->InfFileName, classFixtureAlias ? "C:\\WIN\\INF\\oem42.inf" : refreshInf,
              sizeof(detail->InfFileName));
    CHECK(inst_inf_field(class_fixture_model(node->Index, description, sizeof(description)),
                         0, detail->SectionName, sizeof(detail->SectionName)),
          "read the class node's undecorated install section");
    SetLastError(ERROR_INSUFFICIENT_BUFFER);
    return FALSE;
}

static BOOL class_fixture_select(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_A *node)
{
    (void)set; (void)data;
    CHECK(classFixtureList == INST_SPDIT_CLASSDRIVER && classFixtureSelected == 0,
          "select a single node while its class list is live");
    classFixtureSelected = node->Index + 1;
    return TRUE;
}

static BOOL class_fixture_selected(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_W *node)
{
    (void)set; (void)data;
    return node->cbSize == sizeof(*node) && classFixtureSelected != 0;
}

static BOOL class_fixture_install(HWND owner, HDEVINFO set, SP_DEVINFO_DATA *data,
                                  SP_DRVINFO_DATA_W *node, DWORD flags, BOOL *reboot)
{
    (void)owner; (void)set; (void)data; (void)node;
    CHECK(!flags && classFixtureSelected && classFixtureList == INST_SPDIT_CLASSDRIVER,
          "DiInstallDevice uses the selected class node and the existing prompt flags");
    if (classFixtureDenied) {
        SetLastError(0xE000023FUL);
        return FALSE;
    }
    return refresh_install(refreshInstance, refreshInf, reboot);
}

static void *class_fixture_open(const char *path, const char *cls, DWORD style, unsigned *err)
{
    (void)cls; (void)err;
    CHECK(style == INST_INF_STYLE_WIN4 && same_file(path, "C:\\RDC\\rdcumidi.inf"),
          "read service metadata from the verified staged INF");
    return (void *)classFixtureInf;
}

static void class_fixture_close(void *handle)
{
    CHECK(handle == classFixtureInf, "close the staged INF handle");
}

static BOOL class_fixture_actual(void *handle, const char *section, char *actual,
                                 DWORD cap, DWORD *need, char **ext)
{
    (void)need; (void)ext;
    inst_copy(actual, section, cap);
    strcat(actual, ".NT");
    return inst_inf_section((const char *)handle, actual) != NULL;
}

static BOOL class_fixture_next(INFCONTEXT *context, const char *key, INFCONTEXT *out)
{
    char line[128], name[32];
    const char *p = context->Next;

    while ((p = inst_inf_line(p, line, sizeof(line))) != NULL) {
        if (inst_inf_kv(line, name, sizeof(name), out->Value, sizeof(out->Value)) &&
            inst_eq(key, name)) {
            out->Next = p;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL class_fixture_first(void *handle, const char *section, const char *key,
                                INFCONTEXT *out)
{
    out->Next = inst_inf_section((const char *)handle, section);
    return class_fixture_next(out, key, out);
}

static BOOL class_fixture_field(INFCONTEXT *ctx, DWORD index, char *field, DWORD cap, DWORD *need)
{
    (void)need;
    return index > 0 && inst_inf_field(ctx->Value, (int)index - 1, field, cap);
}

static BOOL class_fixture_int(INFCONTEXT *ctx, DWORD index, int *value)
{
    char field[16];

    if (!class_fixture_field(ctx, index, field, sizeof(field), NULL)) {
        return FALSE;
    }
    *value = (int)strtol(field, NULL, 0);
    return TRUE;
}

static FARPROC class_fixture_proc(const char *name)
{
    if (inst_eq(name, "SetupDiGetActualSectionToInstallA")) return (FARPROC)class_fixture_actual;
    if (inst_eq(name, "SetupFindFirstLineA")) return (FARPROC)class_fixture_first;
    if (inst_eq(name, "SetupFindNextMatchLineA")) return (FARPROC)class_fixture_next;
    if (inst_eq(name, "SetupGetStringFieldA")) return (FARPROC)class_fixture_field;
    return (FARPROC)class_fixture_int;
}

static void test_release_image_class_models(void)
{
    static const char inf[] = "C:\\RDC\\rdcumidi.inf";
    static const char oem[] = "C:\\WIN\\INF\\oem41.inf";
    static const char stored[] = "C:\\OLDSTORE\\rdcumidi.inf";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcumidi.sys";
    static const char newOem[] = "C:\\WIN\\INF\\oem42.inf";
    static const char layout[] =
        "[Version]\r\nProvider=Retro Driver Consortium\r\nDriverVer=%s\r\n"
        "[Manufacturer]\r\nRDC=Models,NTx86.5.1\r\n"
        "[Models]\r\nGeneric=RDCUMIDI,USB\\Class_01&SubClass_03&Prot_00\r\n"
        "[Models.NTx86.5.1]\r\n%s"
        "[RDCUMIDI.NT]\r\n"
        "[RDCUMIDI.NT.Services]\r\nAddService=midiFilter,0,Filter\r\n"
        "AddService=rdcumidi,0x00000002,Service\r\n"
        "[Other.NT]\r\n"
        "[Other.NT.Services]\r\nAddService=rdcumidi,0,Filter\r\n"
        "AddService=foreign,0x00000002,Service\r\n";
    static const char *const models[] = {
        "Manual=RDCUMIDI,RDCUMIDI_BY_HAND\r\n",
        "Alternate=RDCUMIDI,RDCUMIDI_ALT\r\nManual=RDCUMIDI,RDCUMIDI_BY_HAND\r\n",
        "Alternate=RDCUMIDI,RDCUMIDI_ALT\r\nManual=RDCUMIDI,RDCUMIDI_BY_HAND\r\n",
        "",
        "Foreign=Other,FOREIGN_BY_HAND\r\n",
        "Manual=RDCUMIDI,RDCUMIDI_BY_HAND\r\n",
        "Manual=RDCUMIDI,RDCUMIDI_BY_HAND\r\n",
        "Manual=RDCUMIDI,RDCUMIDI_BY_HAND\r\n"
    };
    static const char advice[] = "Setup could not identify one driver model.";
    enum { UNIQUE, PREFERRED, AMBIGUOUS, EMPTY, FOREIGN, DENIED, RESTART, ALIAS };
    char oldInf[1024], newInf[1024];
    int mode, result;

    for (mode = UNIQUE; mode <= ALIAS; mode++) {
        reset(1);
        envNow.Major = 6;
        envNow.Minor = 0;
        strcpy(srcDir, "C:\\RDC");
        rebindSys = "rdcumidi.sys";
        rebindRow = INST_FN_MIDI;
        applyImagePath = "System32\\Drivers\\rdcumidi.sys";
        installedImageVersion = 1;
        offeredImageVersion = 2;
        refreshOriginal = "rdcumidi.inf";
        refreshCalls = refreshNoReadback = refreshFail = 0;
        refreshReboot = mode == RESTART;
        api.StoreLocation = fixture_image_store;
        api.CopyOem = fixture_stage_image;
        api.UninstallOem = fixture_remove_image;
        api.GetDiParams = refresh_get_di;
        api.CallCi = class_fixture_call;
        s98dev.SetDi = class_fixture_set;
        s98dev.Build = class_fixture_build;
        s98dev.Destroy = class_fixture_release;
        s98dev.EnumDrv = class_fixture_enum;
        s98dev.Detail = class_fixture_detail;
        s98dev.Select = class_fixture_select;
        s98dev.GetSelW = class_fixture_selected;
        s98dev.DiInstall = class_fixture_install;
        uasApi.OpenInf = class_fixture_open;
        uasApi.CloseInf = class_fixture_close;
        classFixtureInf = newInf;
        classFixtureSelected = classFixtureList = 0;
        classFixtureReleased = 0;
        classFixtureDenied = mode == DENIED;
        classFixtureAlias = mode == ALIAS;
        classFixtureDescription = mode == PREFERRED ? "Manual" : "Old model";
        padInfSection = "RDCUMIDI";
        sprintf(oldInf, layout, "12/01/2026,0.1.1.0", models[mode]);
        sprintf(newInf, layout, "12/02/2026,0.1.1.1", models[mode]);
        release_text(inf, newInf, newHash);
        release_text(oem, oldInf, oldHash);
        release_text(stored, oldInf, oldHash);
        fx_add("C:\\RDC\\rdcumidi.sys", newHash);
        fx_add("C:\\OLDSTORE\\rdcumidi.sys", oldHash);
        fx_add(live, oldHash);
        devCount = 1;
        memset(&devs[0], 0, sizeof(devs[0]));
        strcpy(devs[0].Id, "1");
        strcpy(devs[0].Service, "rdcumidi");
        strcpy(devs[0].InfPath, "oem41.inf");
        devs[0].InfPathState = devs[0].Present = 1;

        result = fn_apply_image(INST_FN_MIDI, inf, NULL);
        if (mode == UNIQUE || mode == PREFERRED || mode == ALIAS) {
            CHECK(result == 1 && classFixtureSelected == (DWORD)(mode == PREFERRED ? 2 : 1) &&
                  !flagFailed && !flagSteps && !imageRemoves && flagChanged && refreshCalls == 2 &&
                  !imageRestart[0] && inst_eq(devs[0].InfPath, "oem42.inf") &&
                  same_file(live, "C:\\RDC\\rdcumidi.sys"),
                  "Vista rebinds MIDI through the unique or preferred class node");
            if (mode == ALIAS) {
                CHECK(strstr(output, "class node RDCUMIDI reports INF C:\\WIN\\INF\\oem42.inf"),
                      "Vista logs a class node that reports the INF under another path");
            }
        } else if (mode == DENIED) {
            CHECK(result == -1 && flagFailed && !flagSteps && imageRemoves == 1 &&
                  !imageRestart[0] && strstr(output, "0xE000023F, ERROR_NO_AUTHENTICODE_CATALOG"),
                  "Vista logs the symbolic install error and discards the rejected package");
        } else if (mode == RESTART) {
            CHECK(result == 2 && flagRestart && !flagFailed && !flagSteps && !imageRemoves &&
                  imageRestart[0] && refreshCalls == 2 && file_state(newOem) == 1,
                  "Vista keeps the selected class package and marker pending restart");
        } else {
            const char *line = strstr(output, advice);
            CHECK(result == 4 && flagSteps && !flagFailed && !flagChanged &&
                  inst_exit_code(0, flagFailed, flagRestart, flagSteps) == INST_EXIT_STEPS &&
                  imageRemoves == 1 && file_state(newOem) == 0 && !classFixtureSelected &&
                  !refreshCalls && !imageRestart[0] && inst_eq(devs[0].InfPath, "oem41.inf") &&
                  same_file(oem, stored) && same_file(live, "C:\\OLDSTORE\\rdcumidi.sys") &&
                  line && !strstr(line + 1, advice),
                  "Vista keeps MIDI bound when the class list is ambiguous, empty or foreign");
        }
        CHECK(classFixtureReleased == 2 && !classFixtureList,
              "the compatible and class driver lists are both released");
    }
    classFixtureAlias = 0;
    classFixtureDescription = NULL;
    refreshOriginal = NULL;
    uasApi.OpenInf = NULL;
    uasApi.CloseInf = NULL;
}

static void test_image_fixture_leaf(void)
{
    char dest[INST_PATH_CHARS], *leaf;

    reset(1);
    fx_add("C:\\LOCAL\\rdcumidi.inf", newHash);
    CHECK(fixture_stage_image("rdcumidi.inf", srcDir, SPOST_PATH,
                              INST_SP_COPY_NOOVERWRITE, dest, sizeof(dest), NULL, &leaf) &&
          inst_eq(leaf, "oem42.inf") && file_state(dest) == 1,
          "the staging fixture accepts a bare INF name");
}

static void test_function_image_nt(void)
{
    static const int rows[] = { INST_FN_MIDI, INST_FN_SERIAL, INST_FN_VIDEO, INST_FN_AUDIO };
    static char oldVideo[] = "[Version]\r\nDriverVer = 01/01/2001,0.1.0.0\r\n[Driver.NT]\r\n";
    static char newVideo[] = "[Version]\r\nDriverVer=01/01/2001,0.1.1.0\r\n[Driver.NT]\r\n";
    static char sameStamp[] = "[Version]\r\nDriverVer = 01/01/2001,0.1.1.0\r\n[Driver.NT]\r\n";
    static char earlierMidi[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                               "DriverVer=01/01/2000,0.1.0.0\r\n[EarlierModels]\r\n";
    static char earlierList[] = "rdcumidi.inf\r\nrdcumidi.sys\r\nrdcumidi.cat\r\nEND\r\n";
    static const char *const videoIds[] = { "USB\\VID_0001&PID_0001", NULL };
    char live[INST_PATH_CHARS], source[INST_PATH_CHARS], inf[INST_PATH_CHARS];
    char imagePath[INST_PATH_CHARS];
    const FN_IMAGE *image;
    size_t i;
    enum { MARKER_DENIED = 19, BAD_COMPONENT, LATER_CANCEL,
           LATER_UNREAD, LATER_FAIL };
    int mode, minor;

    for (minor = 0; minor <= 1; minor++) {
      for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        for (mode = minor == 1 ? 0 : 4; mode <= LATER_FAIL; mode++) {
            if ((mode >= 4 && rows[i] == INST_FN_SERIAL && mode != 4) ||
                (mode == 17 && rows[i] != INST_FN_MIDI) ||
                (mode == 18 && rows[i] != INST_FN_VIDEO) ||
                (mode >= MARKER_DENIED && rows[i] != INST_FN_MIDI)) {
                continue;
            }
            reset(1);
            envNow.Major = mode >= 4 ? 6 : 5;
            envNow.Minor = minor;
            if (mode == 18) {
                strcpy(srcDir, "C:\\RDC\\CLASS");
            }
            envNow.Arch = mode >= 4 && rows[i] != INST_FN_VIDEO &&
                          rows[i] != INST_FN_SERIAL ? INST_ARCH_AMD64 : INST_ARCH_X86;
            CHECK(fn_apply_info(rows[i], &image), "NT row supplies image metadata");
            join(inf, sizeof(inf), srcDir, rows[i] == INST_FN_VIDEO ? INST_VID_INF :
                  rows[i] == INST_FN_AUDIO ? INST_AUDIO_INF :
                  rows[i] == INST_FN_SERIAL ? "rdcuser2.inf" :
                  inst_fn_release_file(rows[i], &envNow, 0));
            join(source, sizeof(source), srcDir, image->Sys);
            join(imagePath, sizeof(imagePath), "System32\\Drivers", image->Sys);
            join(live, sizeof(live), "C:\\WIN", imagePath);
            fx_add(inf, newHash);
            fx_add(source, newHash);
            fx_add(live, oldHash);
            fx_add("C:\\WIN\\INF\\oem41.inf", newHash);
            if (mode < 4) {
                fx_add("C:\\WIN\\INF\\oem42.inf", oldHash);
            }
            if (rows[i] == INST_FN_VIDEO) {
                release_text(inf, newVideo, newHash);
                release_text("C:\\WIN\\INF\\oem41.inf", mode == 11 ? sameStamp : oldVideo, oldHash);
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
            if (mode >= 4) {
                const char *members[3];
                char path[INST_PATH_CHARS];
                int j;

                members[0] = strrchr(inf, '\\') + 1;
                members[1] = image->Sys;
                members[2] = rows[i] == INST_FN_MIDI ? "rdcumidi.cat" :
                             rows[i] == INST_FN_AUDIO ? INST_AUDIO_CAT : NULL;
                rebindSys = image->Sys;
                rebindRow = rows[i];
                strcpy(devs[0].Id, "1");
                devs[0].Present = mode != 5;
                devs[0].RegOnly = mode == 5;
                refreshOriginal = members[0];
                refreshCalls = refreshBuilt = refreshSelected = refreshReleased = 0;
                api.StoreLocation = mode == 7 ? NULL : fixture_image_store;
                api.CopyOem = fixture_stage_image;
                api.UninstallOem = fixture_remove_image;
                api.GetDiParams = refresh_get_di;
                api.CallCi = refresh_call_ci;
                s98dev.SetDi = refresh_set_di;
                s98dev.Build = refresh_build;
                s98dev.Destroy = refresh_release;
                s98dev.GetSelW = refresh_get_selected;
                s98dev.DiInstall = refresh_di_install;
                restageBadCat = mode == 6;
                refreshFail = mode == 8 || mode == 14 || mode == BAD_COMPONENT;
                imageRemoveRefused = mode == 14;
                imageCancel = mode == 13;
                refreshNoReadback = mode == 9;
                refreshReboot = mode == 10 || mode == 18 ||
                                mode == MARKER_DENIED || mode >= LATER_CANCEL;
                imageMarkerDenied = mode == MARKER_DENIED;
                imageBadComponent = mode == BAD_COMPONENT;
                refreshCancel = mode == LATER_CANCEL;
                imageSecondUnread = mode == LATER_UNREAD;
                imageSecondFailure = mode == LATER_FAIL;
                if (mode >= LATER_CANCEL) {
                    devs[1] = devs[0];
                    strcpy(devs[1].Id, "2");
                }
                rebindLostOwner = mode == 12;
                installedImageVersion = offeredImageVersion = 2;
                for (j = 0; j < 3 && members[j] != NULL; j++) {
                    join(path, sizeof(path), "C:\\OLDSTORE", members[j]);
                    fx_add(path, oldHash);
                    if (j == 2) {
                        join(path, sizeof(path), srcDir, members[j]);
                        fx_add(path, newHash);
                    }
                }
                release_text(inf, newVideo, newHash);
                release_text("C:\\WIN\\INF\\oem41.inf", mode == 11 ? sameStamp : oldVideo, oldHash);
                join(path, sizeof(path), "C:\\OLDSTORE", members[0]);
                release_text(path, mode == 11 ? sameStamp : oldVideo,
                             mode == 15 ? newHash : oldHash);
                if (mode == 16) {
                    char *publishedLeaf;

                    CHECK(fixture_stage_image(inf, srcDir, SPOST_PATH, INST_SP_COPY_NOOVERWRITE,
                                              path, sizeof(path), NULL, &publishedLeaf),
                          "seed a previously staged package");
                    refreshFail = 1;
                }
                if (mode == 17) {
                    INST_U32 tag = 0;
                    int member;
                    const char *oldOem = "C:\\WIN\\INF\\oem41.inf";

                    release_text(oldOem, earlierMidi, oldHash);
                    for (member = 0; member < 3; member++) {
                        join(path, sizeof(path), "C:\\OLDSTORE", members[member]);
                        release_text(path, member == 0 ? earlierMidi : "old", oldHash);
                        CHECK(tag_file(members[member], path, &tag),
                              "hash each member of the complete earlier release");
                    }
                    local_copy_name(tag, applyArchiveTag, sizeof(applyArchiveTag));
                    release_tagged(applyArchiveTag, earlierList, "old", oldHash);
                    for (member = 0; member < 3; member++) {
                        sprintf(path, "C:\\LEGACY\\%s\\%s", applyArchiveTag, members[member]);
                        release_text(path, member == 0 ? earlierMidi : "old", oldHash);
                    }
                }
            }
            if (mode == 2 || mode == 3) {
                CHECK(fn_apply_image(rows[i], inf, "oem41.inf") == -1 &&
                      flagFailed && !flagChanged && !flagRestart && !same_file(live, source),
                      "NT refuses a second foreign binding or redirected ImagePath");
            } else if (mode == 1) {
                CHECK(fn_apply_image(rows[i], inf, "oem41.inf") == -1 &&
                      flagRestart && !flagFailed && same_file(queuedFrom, source) &&
                      !same_file(live, source) && fn_apply_pending_nt() == 1,
                      "NT queues the verified image and retains the pending guard");
                if (rows[i] == INST_FN_AUDIO) {
                    opts.Uninstall = opts.List = 1;
                    flagRestart = 0;
                    output[0] = '\0';
                    CHECK(run_uninstall_nt() == INST_EXIT_STEPS &&
                          strstr(output, "a function driver update is pending") &&
                          !flagRestart && !scanCalls && same_file(queuedFrom, source) &&
                          !same_file(live, source),
                          "Audio preview stops before withdrawing the queued driver");
                    opts.List = 0;
                    opts.Yes = 1;
                    output[0] = '\0';
                    CHECK(run_uninstall_nt() != INST_EXIT_DONE &&
                          strstr(output, "a function driver update is pending") &&
                          flagRestart && !scanCalls && same_file(queuedFrom, source) &&
                          !same_file(live, source),
                          "Audio uninstall stops before the queued image could return");
                    opts.Uninstall = 0;
                }
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 &&
                      CopyFileA(queuedFrom, live, 0), "NT waits for the queued rename");
                applyQueuedNt[0] = '\0';
                flagRestart = queueNt = 0;
                CHECK(fn_apply_image(rows[i], inf, NULL) == 1 && !flagRestart && !flagFailed,
                      "NT verifies the installed bytes after restart");
            } else if (mode >= 4) {
                int result;
                if (mode == 4 && rows[i] == INST_FN_MIDI) {
                    installedImageVersion = 3;
                    CHECK(fn_apply_image(rows[i], inf, NULL) == 0 && !copies &&
                          !flagChanged && !same_file(live, source),
                          "Vista keeps a newer installed image without staging");
                    installedImageVersion = offeredImageVersion;
                }
                if (mode == 4 && rows[i] == INST_FN_VIDEO) {
                    opts.List = 1;
                    lastScanOk = 0;
                    CHECK(fn_apply_image(rows[i], inf, NULL) == 0 && scanCalls == 1 &&
                          strstr(output, "Setup would update the installed driver.") && !copies,
                          "the Vista video preview scans when there is no prior inventory");
                    opts.List = 0;
                }
                if (mode == 18) {
                    videoFixture = 1;
                    api.UpdateDriver = fixture_update_driver;
                    CHECK(cls_stage_one(INST_VID_INF, 1, videoIds, 1, "oem41.inf") &&
                          flagRestart && !flagFailed && !imageRemoves && copies == 1 &&
                          inst_eq(videoRecorded, "oem42.inf") && !videoBinds,
                          "Vista records the reboot-pending video package and preserves both packages");
                    CHECK(cls_stage_one(INST_VID_INF, 1, videoIds, 1, videoRecorded) &&
                          copies == 1 && refreshBuilt == 1 && !videoBinds,
                          "the video stage does not repeat a pending rebind");
                    continue;
                }
                result = fn_apply_image(rows[i], inf, NULL);
                refreshCancel = 0;
                if (mode >= LATER_CANCEL) {
                    int kept = result == 2 && flagRestart &&
                               inst_eq(imageRestart, image->Service) && !imageRemoves &&
                               copies == 1 && file_state("C:\\WIN\\INF\\oem41.inf") == 1 &&
                               file_state("C:\\WIN\\INF\\oem42.inf") == 1;
                    int reported = strstr(output, "rdcumidi: failed: installed image could not be updated.") != NULL;

                    CHECK(strstr(output, "rdcumidi: installed image update pending restart.\n") &&
                          !strstr(output, "rdcumidi.sys: installed image update pending restart.\n"),
                          "the run log names the pending MIDI restart without a duplicate image line");

                    if (mode == LATER_CANCEL) {
                        CHECK(kept && !flagFailed && !reported && refreshCalls == 2,
                              "later cancellation preserves the accepted restart without reporting failure");
                    } else if (mode == LATER_UNREAD) {
                        CHECK(kept && flagFailed && reported && refreshCalls == 2 &&
                              imageUnreadReads == 1,
                              "a later unread binding reports failure and preserves the accepted restart");
                    } else {
                        CHECK(kept && flagFailed && reported && refreshCalls == 6,
                              "a later install failure is reported and preserves the accepted restart");
                    }
                } else if (mode == MARKER_DENIED) {
                    CHECK(result == -1 && flagFailed && !flagRestart && !refreshCalls &&
                          !imageRestart[0] && copies == 1 && imageRemoves == 1 &&
                          !file_state("C:\\WIN\\INF\\oem42.inf"),
                          "a denied restart marker stops before install and removes the new package");
                } else if (mode == BAD_COMPONENT) {
                    CHECK(result == -1 && flagFailed && refreshCalls == 2 && !imageRestart[0] &&
                          copies == 1 && imageRemoves == 1 &&
                          !file_state("C:\\WIN\\INF\\oem42.inf"),
                          "the destination path identifies the package to undo after a bad component");
                } else if (rows[i] == INST_FN_SERIAL) {
                    CHECK(result == 0 && !flagFailed && !copies && !refreshCalls &&
                          !same_file(live, source) && !inst_fn_for(rows[i], &envNow),
                          "Vista refuses the XP-only serial release without touching its binding");
                } else if (mode == 17) {
                    FNCTX current;

                    CHECK(result == 1 && copies == 1 && refreshBuilt == 1 &&
                          inst_eq(devs[0].InfPath, "oem42.inf") && same_file(live, source),
                          "Vista rebinds a version-bumped release with a changed INF and complete older media");
                    memset(&current, 0, sizeof(current));
                    current.Row = rows[i];
                    current.Mode = 'S';
                    strcpy(current.Token, "12345678");
                    strcpy(current.Hash, newHash);
                    stagedRow = current.Row;
                    strcpy(stageName[0], refreshOriginal);
                    sprintf(stageData[0], "own %s oem41.inf", oldHash);
                    stageCount = inStore = 1;
                    api.UninstallOem = store_remove;
                    CHECK(fn_retire_versions(&current) == 1 && !stageCount &&
                          !inStore && !flagSteps,
                          "MIDI retirement sees the verified binding and removes the old staged INF");
                } else if (mode == 4 || mode == 5 || mode == 11 ||
                           (mode == 6 && rows[i] == INST_FN_VIDEO)) {
                    char oldSys[INST_PATH_CHARS];

                    join(oldSys, sizeof(oldSys), "C:\\OLDSTORE", image->Sys);
                    CHECK(result == 1 && copies == 1 && refreshCalls == 2 &&
                          inst_eq(devs[0].InfPath, "oem42.inf") && same_file(live, source) &&
                          !same_file(oldSys, source) && !flagFailed,
                          "Vista stages and rebinds from an older store package");
                    strcpy(devs[0].InfPath, "oem41.inf");
                    devs[0].InfPathState = -1;
                    CHECK(fn_apply_image(rows[i], inf, NULL) == 1 && copies == 1 &&
                          refreshBuilt == 1 && refreshReleased == 1 &&
                          devs[0].InfPathState == 1 &&
                          inst_eq(devs[0].InfPath, "oem42.inf"),
                          "Vista records an already current binding without repeating the rebind");
                    if (mode == 11) {
                        CHECK(!imageRemoves && file_state("C:\\WIN\\INF\\oem42.inf") == 1,
                              "the equal-stamp rebind keeps its installed package");
                    }
                } else if (mode == 12) {
                    CHECK(result == -1 && flagFailed && copies == 1 &&
                          !refreshCalls && !same_file(live, source),
                          "Vista rechecks the owned binding if it changes during staging");
                    CHECK(imageRemoves == 1 && !file_state("C:\\WIN\\INF\\oem42.inf"),
                          "a binding changed during staging leaves no new package");
                } else if (mode == 10) {
                    CHECK(result == 2 && flagRestart && !flagFailed && copies == 1 &&
                          !imageRemoves && file_state("C:\\WIN\\INF\\oem42.inf") == 1 &&
                          !same_file(live, source),
                          "Vista accepts a restart-dependent rebind and keeps its staged package");
                    flagRestart = flagChanged = refreshReboot = 0;
                    CHECK(fn_apply_image(rows[i], inf, NULL) == 2 && copies == 1 &&
                          refreshBuilt == 1 && flagRestart && !flagChanged && !flagFailed &&
                          inst_eq(imageRestart, image->Service),
                          "Vista pending restart does not stage or rebind again");
                    CHECK(fn_apply_pending_nt() == 1, "Vista pending rebind also guards uninstall");
                    imageRestart[0] = '\0';
                    refreshReboot = flagRestart = 0;
                    CHECK(CopyFileA(source, live, 0), "apply the PnP copy at restart");
                    strcpy(devs[0].InfPath, "oem42.inf");
                    CHECK(fn_apply_image(rows[i], inf, NULL) == 1 && copies == 1 &&
                          refreshBuilt == 1 && !flagRestart && !flagFailed,
                          "Vista verifies the completed restart without staging again");
                } else if (mode == 13) {
                    CHECK(result == 3 && !flagFailed && !copies && !refreshCalls &&
                          !strstr(output, "installed image update failed"),
                          "a cancelled Vista rebind leaves the row without a failure");
                } else if (mode == 15) {
                    CHECK(result == -1 && !copies && !refreshCalls && !same_file(live, source),
                          "Vista refuses an older OEM INF that disagrees with the actual store");
                } else {
                    CHECK(result == -1 && !same_file(live, source) && flagFailed && !flagRestart,
                          "Vista retains the old image when staging or binding is incomplete");
                    CHECK(refreshCalls == (mode >= 8 ? 2U : 0U),
                          "a failed store check prevents the instance install");
                    if (mode == 6 || mode == 8 || mode == 9) {
                        CHECK(imageRemoves == 1 && !file_state("C:\\WIN\\INF\\oem42.inf"),
                              "Vista undoes a newly staged package after a failed rebind");
                    } else if (mode == 14) {
                        CHECK(imageRemoves == 1 && file_state("C:\\WIN\\INF\\oem42.inf") &&
                              strstr(output, "Setup retained the staged package oem42.inf."),
                              "Vista records the staged name if Windows refuses removal");
                    } else if (mode == 16) {
                        CHECK(!imageRemoves && copies == 1 && file_state("C:\\WIN\\INF\\oem42.inf"),
                              "a failed rebind preserves the already staged package");
                    }
                    if (mode == 8) {
                        refreshFail = flagFailed = 0;
                        CHECK(fn_apply_image(rows[i], inf, NULL) == 1 &&
                              same_file(live, source) && !flagFailed,
                              "a failed per-instance install can be retried");
                    }
                }
            } else {
                CHECK(fn_apply_image(rows[i], inf, NULL) == 1 &&
                      flagRestart && !flagFailed && same_file(live, source),
                      "NT replaces the verified resident image and requests a restart");
            }
        }
      }
    }
}

static int fixture_audio_apply_store(const char *oem, void *alt, const char *locale,
                                     char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, "oem41.inf"), "check the bound Audio store package");
    inst_copy(path, "C:\\STORE\\" INST_AUDIO_INF, cap);
    return 1;
}

static void test_audio_store(void)
{
    static const char media[] = "C:\\MEDIA";
    static const char *const members[] = { INST_AUDIO_INF, INST_AUDIO_SYS, INST_AUDIO_CAT };
    char stored[INST_PATH_CHARS], source[INST_PATH_CHARS], target[INST_PATH_CHARS];
    int i, amd64;

    for (amd64 = 0; amd64 < 2; amd64++) {
        reset(1);
        envNow.Major = 6;
        envNow.Arch = amd64 ? INST_ARCH_AMD64 : INST_ARCH_X86;
        api.StoreLocation = fixture_audio_apply_store;
        for (i = 0; i < 2 + amd64; i++) {
            join(source, sizeof(source), media, members[i]);
            join(target, sizeof(target), "C:\\STORE", members[i]);
            fx_add(source, newHash);
            fx_add(target, newHash);
        }
        CHECK(fn_release_store(INST_FN_AUDIO, "oem41.inf", NULL, media, stored) == 1,
              "Audio store verifies the complete package for its architecture");
        for (i = 0; i < 2 + amd64; i++) {
            join(target, sizeof(target), "C:\\STORE", members[i]);
            fx_delete(target);
            CHECK(fn_release_store(INST_FN_AUDIO, "oem41.inf", NULL, media, stored) == -1,
                  "Audio store rejects an unreadable member");
            fx_add(target, oldHash);
            CHECK(fn_release_store(INST_FN_AUDIO, "oem41.inf", NULL, media, stored) == 0,
                  "Audio store rejects a changed member");
            fx_add(target, newHash);
        }
    }
}

static void test_release_image_preview(void)
{
    static const char advice[] = "rdcumidi.sys: Setup would update the installed driver.";
    static const char unread[] = "rdcumidi.sys: Setup could not check for an installed driver update.";
    static char foreign[] = "[Version]\r\nProvider=Foreign\r\n"
                                  "DriverVer=01/01/2000,0.1.0.0\r\n";
    static char earlier[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                                  "DriverVer=01/01/2000,0.1.0.0\r\n; earlier models\r\n";
    static char selected[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                                   "DriverVer=01/01/2001,0.1.1.0\r\n";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcumidi.sys";
    const char *line;

    reset(1);
    opts.List = 1;
    envNow.Major = 6;
    envNow.Minor = 0;
    envNow.Arch = INST_ARCH_AMD64;
    strcpy(root, "C:\\PKG");
    release_source("C:\\PKG\\USBDRV\\midi\\nt-x64", INST_FN_MIDI);
    release_source("C:\\STORE", INST_FN_MIDI);
    release_text("C:\\STORE\\rdcumidi.inf", selected, newHash);
    api.StoreLocation = fixture_image_store;
    release_text("C:\\PKG\\USBDRV\\midi\\nt-x64\\rdcumidi.inf", selected, newHash);
    inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 1);
    fx_add(live, oldHash);
    release_text("C:\\WIN\\INF\\oem41.inf", foreign, oldHash);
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
    CHECK(!strstr(output, advice) && !strstr(output, unread),
          "/list has no advice for a readable foreign binding");
    release_text("C:\\WIN\\INF\\oem41.inf", earlier, oldHash);
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, unread) && !strstr(output, advice),
          "/list reports an earlier RDC INF whose release media cannot be verified");
    release_text("C:\\WIN\\INF\\oem41.inf", selected, newHash);
    release_text("C:\\OLDSTORE\\rdcumidi.inf", selected, newHash);
    fx_add("C:\\OLDSTORE\\rdcumidi.sys", oldHash);
    fx_add(live, newHash);
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, advice) && !strstr(output, unread) && !copies,
          "/list reports the stale store even when the installed image matches");
    release_text("C:\\WIN\\INF\\oem41.inf",
                 "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                 "; unrecognized release identity\r\n", oldHash);
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, unread) && !strstr(output, advice),
          "/list explains why a different RDC package cannot be verified");
    fx_add(live, oldHash);
    release_text("C:\\WIN\\INF\\oem41.inf", foreign, oldHash);
    devCount = 2;
    fx_delete("C:\\WIN\\INF\\oem42.inf");
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, unread) && strlen(unread) <= INST_COLUMNS &&
          !strstr(output, advice) && !flagChanged && !flagSteps,
          "/list reports a missing OEM INF within the console width");
    fx_add("C:\\WIN\\INF\\oem42.inf", newHash);
    fx_delete("C:\\WIN\\INF\\oem41.inf");
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, unread) && strstr(output, advice),
          "/list reports both an unreadable binding and a verified update on the row");
    release_text("C:\\WIN\\INF\\oem41.inf", foreign, oldHash);
    devs[1].InfPathState = -1;
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, unread) && !strstr(output, advice),
          "/list reports an unreadable device binding");
    devs[1].InfPathState = 1;
    applyImagePath = "C:\\OTHER.SYS";
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, unread) &&
          !strstr(output, advice) && !flagChanged && !flagSteps,
          "/list reports an unverified image path without suggesting an update");
    lastScanOk = 0;
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, unread) &&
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
    CHECK(fn_apply_image(INST_FN_VIDEO, inf, "oem41.inf") == 1 && same_file(live, sys),
          "the XP image-only route accepts an earlier DriverVer stamp");
    fx_add(live, oldHash);
    flagRestart = 0;
    release_text(oem, laterDate, oldHash);
    CHECK(fn_apply_image(INST_FN_VIDEO, inf, NULL) == -1 && !flagRestart &&
          !same_file(live, sys), "NT refuses a later DriverVer date");
    release_text(oem, laterVersion, oldHash);
    CHECK(fn_apply_image(INST_FN_VIDEO, inf, NULL) == -1 && !flagRestart &&
          !same_file(live, sys), "NT refuses a later DriverVer version");
}

static void test_video_existing_stage(void)
{
    static const char *const ids[] = { "USB\\VID_0001&PID_0001", NULL };
    static const char inf[] = "C:\\RDC\\CLASS\\rdcuvdu.inf";

    refresh_reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    videoFixture = 1;
    api.CopyOem = fixture_stage_copy;
    api.UpdateDriver = fixture_update_driver;
    refresh_dev(1, "usbvideo.inf", 1);
    strcpy(devs[0].Service, "usbvideo");
    fx_add(inf, newHash);
    fx_add("C:\\WIN\\INF\\oem41.inf", newHash);
    CHECK(cls_stage_one(INST_VID_INF, 1, ids, 1, "oem41.inf") &&
          videoStages == 1 && videoBinds == 1 && !flagFailed &&
          inst_eq(videoRecorded, "oem41.inf"),
          "XP offers the staged RDC video INF again to a webcam using another driver");
    refresh_end();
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

/* Use the production copy callback and publish the staged INF. */
static int project_offer_9x(const char *rel, const char *inf)
{
    static const char path[] = "ext-eng-offer-journal.tmp";
    COPY_CTX copy;
    char staged[INST_PATH_CHARS];
    int ok;

    copy.Dir = "C:\\RDC\\RDCUINST.NEW";
    copy.Count = 0;
    copy.List = fopen(path, "w+b");
    if (copy.List == NULL) { return 0; }
    ok = copy_one(rel, &copy);
    fclose(copy.List);
    CHECK(remove(path) == 0, "remove the offer projection fixture journal");
    flat_join(staged, sizeof(staged), copy.Dir, rel);
    return ok && MoveFileA(staged, inf);
}

/* Windows 95: the driver key alone shows the adapter, its INF copy there or
 * not. */
static void hosted_serial_binding(void)
{
    DWORD minor = envNow.Minor;
    const char *image = padNtMpDriver;
    DEVREC d = devs[0];

    envNow.Minor = 0;
    inst_copy(d.Id, "USB\\VID_0403&PID_6001\\1", sizeof(d.Id));
    inst_copy(d.Driver, "1", sizeof(d.Driver));
    d.InfPathState = 0;
    d.InfPath[0] = '\0';
    hostedLoader = "*WDMKIT";
    padNtMpDriver = "rdcuser.sys";
    CHECK(serial_adapter_binding_9x(&d) == 1, "an adapter under rdc-winwdm is ours without its INF");
    inst_copy(d.Id, "PCI\\VEN_1&DEV_1\\1", sizeof(d.Id));
    CHECK(serial_adapter_binding_9x(&d) == 0, "only a USB device is a serial adapter");
    inst_copy(d.Id, "USB\\VID_0403&PID_6001\\1", sizeof(d.Id));
    hostedLoader = "*ntkern";
    CHECK(serial_adapter_binding_9x(&d) == 0, "another loader's adapter is left");
    hostedLoader = "*WDMKIT";
    padNtMpDriver = "rdcuser.oem.sys";
    CHECK(serial_adapter_binding_9x(&d) == 0, "another image's adapter is left");
    padNtMpDriver = "rdcuser.sys";
    hostedLoader = "";
    CHECK(serial_adapter_binding_9x(&d) == -1, "an unread loader stops the uninstall");
    hostedLoader = NULL;
    padNtMpDriver = image;
    envNow.Minor = minor;
}

static void test_function_image_9x(void)
{
    static const int rows[] = {
        INST_FN_MIDI, INST_FN_PRINTER, INST_FN_SERIAL, INST_FN_VIDEO,
        INST_FN_AUDIO
    };
    static const char *const refusals[] = {
        "differs from the projected bytes (matches the unprojected package)",
        "staged INF is not listed in the flat-copy journal",
        "could not read or prepare INF bytes for verification",
        "differs from the projected bytes and the unprojected package",
        "could not read the flat-copy journal"
    };
    static const char monitor[] = "C:\\WIN\\SYSTEM\\rdcuprmn.dll";
    static const char monitorSide[] = "C:\\WIN\\SYSTEM\\rdcuprmn.IN$";
    static const char shortInf[] = "C:\\WIN\\INF\\OTHER\\RETROD~4.INF";
    static const char helperShortInf[] = "C:\\WIN\\INF\\OTHER\\RETROD~5.INF";
    static const char freeShortInf[] = "C:\\WIN\\INF\\OTHER\\RETROD~2.INF";
    static const char shortMedia[] = "C:\\RDC\\USBDRV\\PKG~1\\DRIVER.INF";
    static const char offer[] =
        "[Version]\r\nProvider=Retro Driver Consortium\r\nDriverVer=01/01/2001,0.1.1.0\r\n"
        "[%s]\r\nCopyFiles=%s\r\nAddReg=%s\r\n[%s]\r\n%s\r\n[%s]\r\n"
        "HKR,,NTMPDriver,,%s\r\n[SourceDisksNames]\r\n1=%%Disk%%,,,%s\r\n";
    const FN_IMAGE *image;
    const char *infRel, *sysRel, *name, *monRel;
    char live[INST_PATH_CHARS], side[INST_PATH_CHARS], source[INST_PATH_CHARS];
    char inf[INST_PATH_CHARS], installed[INST_PATH_CHARS], pkg[INST_PATH_CHARS];
    char list[512], text[512], hash[65], shared[64];
    char original[512], projected[INST_PATH_CHARS + 512], quoted[INST_PATH_CHARS + 2];
    char failure[96];
    char dir[INST_PATH_CHARS];
    size_t i;
    int mode;

    for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        for (mode = 0; mode < (rows[i] == INST_FN_SERIAL ? 21 : 15); mode++) {
            refresh_reset(0);
            if (rows[i] == INST_FN_SERIAL) envNow.Build = 1998;
            strcpy(root, "C:\\PKG");
            strcpy(srcDir, "C:\\RDC");
            fnChoice.Tick[rows[i]] = 1;
            CHECK(fn_apply_info(rows[i], &image), "9x row supplies image metadata");
            infRel = fn_9x_offer(rows[i]);
            sysRel = inst_pkg_rel(INST_FAM_9X, image->Sys);
            monRel = inst_pkg_rel(INST_FAM_9X, "rdcuprmn.dll");
            name = strrchr(infRel, '\\') + 1;
            sprintf(list, "USBDRV\\98-ME\\%s\r\nUSBDRV\\98-ME\\%s\r\n"
                    "USBDRV\\98-ME\\rdcuprmn.dll\r\nEND\r\n", name, image->Sys);
            flat_join(inf, sizeof(inf), srcDir, infRel);
            flat_join(source, sizeof(source), srcDir, sysRel);
            join(pkg, sizeof(pkg), root, infRel);
            inst_copy(dir, inf, sizeof(dir));
            *strrchr(dir, '\\') = '\0';
            sprintf(quoted, "\"%s\"", dir);
            sprintf(original, offer, image->Section9x, image->Copy9x, image->Add9x,
                    image->Copy9x, image->Sys, image->Add9x, image->Sys, "");
            sprintf(projected, offer, image->Section9x, image->Copy9x, image->Add9x,
                    image->Copy9x, image->Sys, image->Add9x, image->Sys, quoted);
            if (rows[i] == INST_FN_SERIAL) {
                strcat(original, "[RDCUSER.Port.Copy]\r\nrdcusrpd.vxd\r\n");
                strcat(projected, "[RDCUSER.Port.Copy]\r\nrdcusrpd.vxd\r\n");
            }
            inst_sha256((const unsigned char *)original, strlen(original), hash);
            release_text(pkg, original, hash);
            if (!project_offer_9x(infRel, inf)) {
                CHECK(0, "stage and publish the image apply INF");
                continue;
            }
            CHECK(!same_file(pkg, inf), "Setup writes a different INF for 9x image apply");
            inst_sha256((const unsigned char *)projected, strlen(projected), hash);
            CHECK(fx_file(inf) != NULL && inst_eq(fx_file(inf)->sha, hash),
                  "Setup wrote the expected media path");
            if (mode == 5) {
                inst_sha256((const unsigned char *)original, strlen(original), hash);
                release_text(inf, original, hash);
            }
            if (mode == 7) {
                fx_file(inf)->state = -1;
            } else if (mode == 8) {
                release_text(inf, "foreign INF", oldHash);
            }
            if (mode != 9) {
                release_text("C:\\RDC\\RDCUINST.LST", mode == 6 ? "END\r\n" : list, newHash);
            }
            join(pkg, sizeof(pkg), root, sysRel);
            fx_add(source, newHash);
            fx_add(pkg, mode == 3 ? oldHash : newHash);
            if (rows[i] == INST_FN_SERIAL && mode == 0) {
                strcpy(refreshPending[1], "RETROD~4.INF");
                devTruncated = 1;
                lastScanOk = 0;
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 && flagFailed && !queue9x,
                      "9x serial image apply still fails when the device scan is incomplete");
                CHECK(inst_eq(refreshPending[1], "RETROD~4.INF"),
                      "9x serial keeps the removed device's receipt after an incomplete scan");

                strcpy(refreshPending[1], "RETROD~4.INF");
                devTruncated = flagFailed = 0;
                lastScanOk = 1;
                CHECK(fn_apply_image(rows[i], inf, NULL) == 0 && !flagFailed && !flagSteps &&
                      !queue9x && !refreshPending[1][0],
                      "9x serial prunes the removed device's receipt after a complete scan");
            }
            join(live, sizeof(live), "C:\\WIN\\System32\\Drivers", image->Sys);
            own_variant(live, ".IN$", side, sizeof(side));
            fx_add(live, (mode == 10 || mode == 20) ? newHash : oldHash);
            sprintf(text, "[Version]\r\nProvider=\"%s\"\r\n"
                    "[%s]\r\nCopyFiles=%s,Other.Copy\r\nAddReg=%s,Other.AddReg\r\n"
                    "[%s]\r\n%s\r\n[%s]\r\nHKR,,NTMPDriver,,%s\r\n",
                    mode == 2 ? "Foreign" : "Retro Driver Consortium",
                    image->Section9x, image->Copy9x, image->Add9x,
                    image->Copy9x, image->Sys, image->Add9x, image->Sys);
            inst_sha256((const unsigned char *)text, strlen(text), hash);
            sprintf(installed, "C:\\WIN\\INF\\OTHER\\Retro Driver Consortium%s", name);
            release_text(installed, text, hash);
            /* ~2 is free, but the live binding names ~4. */
            fx_add("C:\\WIN\\INF\\OTHER\\RETROD~1.INF", oldHash);
            fx_add("C:\\WIN\\INF\\OTHER\\RETROD~3.INF", oldHash);
            fx_add(shortInf, hash);
            imageInf = installed;
            imageInfRow = rows[i];
            imageInfShort = shortInf;
            imageInfNewShort = helperShortInf;
            imageInfMedia = inf;
            imageInfSource = shortMedia;
            refresh_dev(1, "RETROD~4.INF", 1);
            strcpy(devs[0].Service, image->Service);
            sprintf(shared, "foreign.sys,%s", image->Sys);
            padNtMpDriver = mode == 1 ? shared : image->Sys;
            if (mode == 15 || mode == 16 || mode == 18 || mode == 19) {
                refresh_dev(2, "RETROD~4.INF", 1);
                strcpy(devs[1].Service, image->Service);
            }
            if (mode == 4) {
                refresh_dev(2, "foreign.inf", 0);
            }
            if (mode == 0) {
                refresh_dev(2, "different.inf", 0);
                strcpy(refreshPending[2], "RETROD~4.INF");
            }
            padInfSection = image->Section9x;
            if (rows[i] == INST_FN_SERIAL && mode == 0) {
                strcpy(devs[0].Driver, "1");
                devs[0].InfPathState = 1;
                strcpy(devs[0].InfPath, refreshBinding[1]);
                CHECK(serial_adapter_binding_9x(&devs[0]) == 1,
                      "uninstall recognizes the FE adapter with its old INF alias");
                hosted_serial_binding();
            }
            residentFixture = 1;
            if (rows[i] == INST_FN_PRINTER) {
                monitorDriver = "rdcuprmn.dll";
                flat_join(pkg, sizeof(pkg), srcDir, monRel);
                fx_add(pkg, newHash);
                join(pkg, sizeof(pkg), root, monRel);
                fx_add(pkg, newHash);
                fx_add(monitor, oldHash);
            }
            if (mode == 0) {
                frontLocked = rows[i] == INST_FN_AUDIO;
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 &&
                      flagRestart && !flagFailed && same_file(side, source) &&
                      !same_file(live, source), "9x queues only the verified owned SYS bytes");
                CHECK(refreshCalls == 2 && same_file(installed, inf) &&
                      inst_eq(refreshBinding[1], "RETROD~5.INF") &&
                      same_file(helperShortInf, inf) && !file_state(shortInf) &&
                      !file_state(freeShortInf) && !refreshPending[1][0] && !refreshPending[2][0],
                      "helper refreshes the bound alias across a short-name gap and prunes stale work");
                if (rows[i] == INST_FN_PRINTER) {
                    CHECK(file_state(monitorSide) == 1 && queue9x == 2,
                          "9x stages the registered printer monitor under SYSTEM");
                    fx_delete(monitor);
                    CHECK(MoveFileA(monitorSide, monitor), "WININIT applies the monitor");
                }
                if (rows[i] == INST_FN_AUDIO) {
                    char pending[64];

                    CHECK(fn_apply_pending_9x("C:\\WIN", pending, sizeof(pending)) == 1 &&
                          inst_eq(pending, INST_AUDIO_SYS) &&
                          strstr(output, "rdcuaud.sys: installed image update pending restart."),
                          "9x Audio reports and guards the queued replacement");
                    fx_delete(wininitIni);
                }
                fx_delete(live);
                CHECK(MoveFileA(side, live), "WININIT applies the SYS");
                flagRestart = 0;
                refreshCalls = 0;
                CHECK(fn_apply_image(rows[i], inf, NULL) == 1 && !flagRestart && !flagFailed &&
                      !refreshCalls && same_file(installed, inf),
                      "an identical INF needs no helper job");
            } else if (mode == 10) {
                CHECK(fn_apply_image(rows[i], inf, NULL) == (rows[i] == INST_FN_PRINTER ? -1 : 1) &&
                      !flagFailed && refreshCalls == 2 && same_file(installed, inf) &&
                      !file_state(side),
                      "9x refreshes an older owned INF when the resident SYS is already current");
            } else if (mode == 20) {
                refreshFail9x = 2;
                CHECK(fn_apply_image(rows[i], inf, NULL) == 1 && !flagFailed && flagSteps &&
                      !flagRestart && !queue9x && refreshPending[1][0],
                      "a failed refresh leaves steps owed with the current SYS still verified");
            } else if (mode == 11 || mode == 13) {
                refreshFail9x = mode == 11 ? 2 : 0;
                refreshUnavailable = mode == 13;
                sprintf(failure, "%s: the installed INF could not be updated.", name);
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 && !flagFailed && flagSteps &&
                      flagRestart && inst_exit_code(0, flagFailed, flagRestart, flagSteps) == INST_EXIT_STEPS &&
                      same_file(side, source) && !same_file(live, source) &&
                      inst_eq(fx_file(installed)->sha, hash) && strstr(output, failure) &&
                      refreshCalls == (mode == 11 ? 2U : 0U) &&
                      !!refreshPending[1][0] == (mode == 11),
                      "helper failure or unavailability reports the INF and keeps the SYS queued");
                if (mode == 11) {
                    opts.Uninstall = 1;
                    CHECK(fn_remove_all(0) && !refreshPending[1][0],
                          "9x uninstall clears the function row's pending INF receipt");
                }
            } else if (mode == 12) {
                frontQueueFails = 1;
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 && flagFailed && !flagRestart &&
                      inst_eq(fx_file(installed)->sha, hash) && !file_state(side) && !refreshCalls,
                      "a failed SYS queue leaves the owned INF untouched");
            } else if (mode == 15 || mode == 16 || mode == 18 || mode == 19) {
                int ok;

                refreshReplaceShared = mode == 16;
                refreshFail9x = mode == 18 ? 4 : 0;
                if (mode == 19) {
                    strcpy(refreshPending[2], "RETROD~4.INF");
                }
                ok = inf_only_refresh_9x(rows[i], inf);
                if (mode == 16) {
                    CHECK(!ok && flagSteps && refreshCalls == 2 && refreshPending[2][0] &&
                          strstr(output, ": 2: INF refresh"),
                          "an unowned shared long INF leaves pending work and logs device 2");
                } else if (mode == 18) {
                    CHECK(!ok && flagSteps && refreshCalls == 6 && refreshPending[2][0] &&
                          inst_eq(refreshBinding[2], "RETROD~4.INF"),
                          "the second job fails after losing its short alias");
                    refreshCalls = refreshFail9x = flagSteps = 0;
                    CHECK(inf_only_refresh_9x(rows[i], inf) && !flagSteps && refreshCalls == 4 &&
                          !refreshPending[2][0] && inst_eq(refreshBinding[2], "RETROD~5.INF"),
                          "a later scan recovers the lost alias from the matching saved binding");
                } else {
                    CHECK(ok && !flagSteps && refreshCalls == 6 && same_file(installed, inf) &&
                          inst_eq(refreshBinding[1], "RETROD~5.INF") &&
                          inst_eq(refreshBinding[2], "RETROD~5.INF") &&
                          !refreshPending[1][0] && !refreshPending[2][0],
                          "both devices refresh across a short-name move and clear their receipts");
                }
            } else if (mode == 17) {
                refreshChangeDriver = 1;
                CHECK(!inf_only_refresh_9x(rows[i], inf) && flagSteps &&
                      refreshPending[1][0] && !refreshChangeDriver &&
                      strstr(output, ": 1: INF refresh"),
                      "a changed NTMPDriver at job time is logged for the recorded device");
                CHECK(!refreshCalls, "a changed NTMPDriver at job time prevents the helper job");
                flagSteps = 0;
                output[0] = '\0';
                CHECK(fn_apply_image(rows[i], inf, NULL) == 0 && !flagFailed && !flagSteps &&
                      !refreshCalls && !refreshPending[1][0] &&
                      strstr(output, "discarded the INF refresh receipt"),
                      "the next run clears the receipt after NTMPDriver changed on the same binding");
                strcpy(refreshPending[1], "RETROD~4.INF");
                padNtMpDriver = image->Sys;
                padInfSection = "OtherInstall";
                CHECK(inf_only_refresh_9x(rows[i], inf) && !flagSteps && !refreshCalls &&
                      !refreshPending[1][0],
                      "a readable InfSection mismatch also clears the receipt");
                strcpy(refreshPending[1], "RETROD~4.INF");
                padInfSection = NULL;
                CHECK(!inf_only_refresh_9x(rows[i], inf) && flagSteps && !refreshCalls &&
                      refreshPending[1][0], "an unreadable section keeps the receipt");
            } else if (mode == 14) {
                refreshLoseInf = 1;
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 && flagRestart && !flagFailed &&
                      flagSteps && !refreshCalls && refreshPending[1][0] && !refreshLoseInf &&
                      strcmp(fx_file(installed)->bytes, "[Version]\r\nProvider=Foreign\r\n") == 0,
                      "the job skips an INF that lost ownership after the receipt was flushed");
            } else {
                CHECK(fn_apply_image(rows[i], inf, NULL) == -1 &&
                      flagFailed && !flagRestart && !queue9x && file_state(side) == 0,
                      mode == 4 ? "9x refuses a disconnected foreign binding" :
                      "9x refuses unowned or unverified flat media");
                CHECK(inst_eq(fx_file(installed)->sha, hash) && !refreshCalls,
                      "unowned or unverified bindings and media leave the installed INF untouched");
                if (mode >= 5) {
                    CHECK(strstr(output, refusals[mode - 5]) != NULL,
                          "the log identifies why the staged INF was refused");
                }
            }
            CHECK(!imageInfMoves && !imageInfCopies,
                  "the image apply never moves or copies the INF directly");
        }
    }
    refresh_end();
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
                     "USBDRV\\98-ME\\rdcuprmn.dll\r\nEND\r\n", newHash);
        fx_add("C:\\RDC\\USBDRV\\98-ME\\rdcuprmn.dll", newHash);
        fx_add("C:\\PKG\\USBDRV\\printer\\98-me\\rdcuprmn.dll", newHash);
        fx_add(monitor, oldHash);
        residentFixture = 1;
        monitorDriver = drivers[i];
        CHECK(fn_apply_monitor_9x(monitor) == -1 && flagFailed && !queue9x &&
              file_state("C:\\WIN\\SYSTEM\\rdcuprmn.IN$") == 0,
              "9x refuses a foreign or unreadable printer monitor Driver");
    }
}

static void test_serial_stale_port(void)
{
    DEVREC d;

    reset(0);
    memset(&d, 0, sizeof(d));
    strcpy(d.Id, "RDCUSER\\PORT\\0000");
    strcpy(d.Driver, "Ports\\0001");
    d.KeyGone = 1;
    serialEnumMfg = INST_MFG_9X;
    CHECK(serial_port_binding_9x(&d) == 1, "a stale RDC serial child is owned");
    serialEnumMfg = NULL;
    CHECK(serial_port_binding_9x(&d) == 0, "a stale child without ownership proof is skipped");
}

/* Record 0280: stage, replace and withdraw the native serial VxD. */
static void test_serial_port_file(void)
{
    static const char path[] = "C:\\WIN\\SYSTEM\\rdcusrpd.vxd";
    static const char side[] = "C:\\WIN\\SYSTEM\\rdcusrpd.IN$";
    static const char media[] = "C:\\RDC\\USBDRV\\98-ME\\rdcusrpd.vxd";
    static const char source[] = "C:\\PKG\\USBDRV\\serial\\98-me\\rdcusrpd.vxd";
    static const char *const owned[] = { FN_SERIAL_PORT_SHA256, FN_SERIAL_PORT_PREVIOUS_SHA256,
                                         FN_SERIAL_PORT_0200_SHA256, FN_SERIAL_PORT_0210_SHA256,
                                         FN_SERIAL_PORT_0220_SHA256 };
    static const struct { const char *Inf; const char *Port; } kits[] = {
#include "serial_kits.h"
        { NULL, NULL }
    };
    char what[80];
    int i;

    reset(0);
    strcpy(root, "C:\\PKG");
    strcpy(srcDir, "C:\\RDC");
    CHECK(fn_apply_serial_port_9x("C:\\WIN") == 0 && !file_state(path),
          "a first install leaves the VxD copy to the Ports child");
    release_text("C:\\RDC\\RDCUINST.LST", "USBDRV\\98-ME\\rdcusrpd.vxd\r\nEND\r\n", oldHash);
    fx_add(media, newHash);
    fx_add(source, newHash);
    fx_add(path, oldHash);
    CHECK(serial_port_blocked_9x(1) &&
          !inf_only_refresh_9x(INST_FN_SERIAL, "C:\\RDC\\USBDRV\\98-ME\\rdcuser9.inf"),
          "INF refresh must keep SetupX away from a foreign VxD");
    CHECK(fn_apply_serial_port_9x("C:\\WIN") == 0 && queue9x == 0 &&
          !file_state(side) && !same_file(media, path),
          "update leaves a foreign VxD in place");
    CHECK(serial_port_file_9x("C:\\WIN", 0) && file_state(path) == 1,
          "a foreign VxD survives uninstall");
    for (i = 0; i < (int)(sizeof(owned) / sizeof(owned[0])); ++i) {
        reset(0);
        strcpy(root, "C:\\PKG");
        strcpy(srcDir, "C:\\RDC");
        release_text("C:\\RDC\\RDCUINST.LST", "USBDRV\\98-ME\\rdcusrpd.vxd\r\nEND\r\n", oldHash);
        fx_add(media, newHash);
        fx_add(source, newHash);
        fx_add(path, owned[i]);
        residentFixture = frontLocked = 1;
        CHECK(fn_apply_serial_port_9x("C:\\WIN") < 0 && queue9x == 1 && flagRestart &&
              same_file(media, side) && !same_file(media, path),
              "a trusted previous or current VxD is replaced through the restart side file");
        CHECK(fn_apply_pending_9x("C:\\WIN", what, sizeof(what)) == 1 &&
              inst_eq(what, "rdcusrpd.vxd"), "the pending scan checks SYSTEM");
    }
    CHECK(inst_eq(FN_SERIAL_PORT_0200_SHA256,
                  "2c12136d9f3ce7e1078610a3a3ad98d7b79068bf69dd92b21c501830de836d6c") &&
          inst_eq(FN_SERIAL_INF_0200_SHA256,
                  "ffa8f841b358eb3e926892f3b427d1851a8993d076d7dfaefb6834ed347b0695"),
          "release 0.2.0.0's digests, as its MANIFEST has them");
    CHECK(inst_eq(FN_SERIAL_PORT_0210_SHA256,
                  "56afa1841e206e58e07e2f06290fb75314db85f62718d4b1445412b5e569d127") &&
          inst_eq(FN_SERIAL_INF_0210_SHA256,
                  "405e02179bd133c358434dc2bc0add42c6637bf425b3dfcfab884ea225ab801a"),
          "release 0.2.1.0's digests, as its MANIFEST has them");
    for (i = 0; kits[i].Inf != NULL; ++i) {
        CHECK(serial_inf_shipped(kits[i].Inf), "a released kit's serial INF is recognized");
        reset(0);
        fx_add(path, kits[i].Port);
        CHECK(serial_port_file_9x("C:\\WIN", 0) && file_state(path) == 0,
              "uninstall deletes a released kit's serial VxD");
    }
    CHECK(serial_inf_shipped(FN_SERIAL_INF_SHA256) && serial_inf_shipped(FN_SERIAL_INF_PREVIOUS_SHA256) &&
          serial_inf_shipped(FN_SERIAL_INF_0200_SHA256) && serial_inf_shipped(FN_SERIAL_INF_0210_SHA256) &&
          !serial_inf_shipped(oldHash),
          "the serial INF of every release that shipped it is recognized");
    reset(0);
    fx_add(path, FN_SERIAL_PORT_SHA256);
    CHECK(serial_port_file_9x("C:\\WIN", 1) && file_state(path) == 1,
          "list previews an owned VxD");
    CHECK(serial_port_file_9x("C:\\WIN", 0) && file_state(path) == 0,
          "uninstall deletes an owned VxD");
}

/* Record 0250: the 98 FE, SE and ME uninstall of the RDC monitor. */
static const char prnStaged[] = "C:\\RDC\\USBDRV\\98-ME\\rdcuprmn.dll";
static const char prnJournal[] = "C:\\RDC\\RDCUINST.LST";
static const char prnSide[] = "C:\\WIN\\SYSTEM\\rdcuprmn.IN$";
/* The 0.1.4.0 release's 98-me rdcuprmn.dll, in the trusted inventory. */
static const char prnShipped[] =
    "8B464205FD08646F60F6D9DC1B736838A992FDA7D82E9506EC109369772AE6BB";

static void prn_setup(const char *dllHash)
{
    reset(0);
    prnFixture = 1;
    prnKeyOpen = ERROR_SUCCESS;
    prnDriver = "rdcuprmn.dll";
    if (dllHash != NULL) {
        fx_add(prnDll, dllHash);
    }
}

static int prn_untouched(const char *dllHash)
{
    return prnDeletes == 0 && prnKeyOpen == ERROR_SUCCESS &&
           file_state(prnDll) == (dllHash != NULL) &&
           (dllHash == NULL || inst_eq(fx_file(prnDll)->sha, dllHash));
}

/* The whole 98 SE and ME uninstall over recorders for its other steps:
 * fx9Changes counts each step that changes the system. */
static int fx9Changes, fx9Stopped;
static int fx9_yes(void) { return 1; }
static int fx9_change(void) { fx9Changes += !opts.List; return 1; }
static int fx9_change_list(int list) { fx9Changes += !list; return 1; }
static int fx9_rename(char *what, size_t cap) { (void)cap; what[0] = '\0'; return 0; }
static int fx9_orphan(int remove) { fx9Changes += remove && !opts.List; return 0; }
static int fx9_trigger(const char *command) { (void)command; fx9Changes += !opts.List; return 1; }
static int fx9_dp(const char *update) { (void)update; fx9Changes += !opts.List; return 1; }
static int fx9_infs(int list, const char *hash, const DWORD *size)
{
    fx9Changes += !list;
    return infs_9x(list, hash, size);
}
static int fx9_pfw(int mode) { (void)mode; fx9Changes += !opts.List; return 1; }
static void fx9_files(int list) { fx9Changes += !list; }
static int fx9_none(int row) { (void)row; return 0; }
static int fx9_pdr_row(const INST_PDR *r, int list) { (void)r; fx9Changes += !list; return 1; }
static void fx9_pdr(int list) { fx9Changes += !list; }
static int fx9_front(int list) { (void)list; return 1; }
static void fx9_front_sys(int list) { fx9Changes += !list; }
static int fx9_names(int remove) { fx9Changes += remove; return 1; }
static void fx9_finish(int how) { (void)how; fx9Changes += !opts.List; }
static int fx9_stop(const char *why)
{
    fx9Stopped = 1;
    out("stopped: %s\n", why);
    return INST_EXIT_FAILED;
}
#define warn_uninstall fx9_yes
#define sys_9x_withdraw fx9_change
#define rename_pending_9x fx9_rename
#define tmp_orphan_9x fx9_orphan
#define remove_9x_devnodes fx9_change
#define uas_boot_trigger fx9_trigger
#define recover_controller_inf_9x fx9_yes
#define recover_uas_inf_9x fx9_yes
#define devicepath_update fx9_dp
#define copies_remove_all fx9_change
#define infs_9x fx9_infs
#define pfw_run fx9_pfw
#define files_9x fx9_files
#define fn_recorded_or_unread fx9_none
#define pdr_remove_row fx9_pdr_row
#define pdr_remove fx9_pdr
#define stor_front_inf fx9_front
#define stor_front_sys fx9_front_sys
#define other_uninstall fx9_yes
#define names_reconcile fx9_names
#define stale_usb_prune fx9_yes
#define finish_remove fx9_finish
#define stop_uninstall fx9_stop
#include "ext_eng_uninstall9x.h"
#undef warn_uninstall
#undef sys_9x_withdraw
#undef rename_pending_9x
#undef tmp_orphan_9x
#undef remove_9x_devnodes
#undef uas_boot_trigger
#undef recover_controller_inf_9x
#undef recover_uas_inf_9x
#undef devicepath_update
#undef copies_remove_all
#undef infs_9x
#undef pfw_run
#undef files_9x
#undef fn_recorded_or_unread
#undef pdr_remove_row
#undef pdr_remove
#undef stor_front_inf
#undef stor_front_sys
#undef other_uninstall
#undef names_reconcile
#undef stale_usb_prune
#undef finish_remove
#undef stop_uninstall

static int prn_run_9x(void)
{
    fx9Changes = fx9Stopped = 0;
    flagFailed = flagSteps = flagRestart = 0;
    return real_run_uninstall_9x_locked();
}

/* Through the uninstall's entry point, on any revision of it. */
static void test_printer_monitor_entry_9x(void)
{
    /* Owned and loaded: the run unregisters it; the spooler holds the DLL,
     * so the run after the restart removes it. */
    prn_setup(prnShipped);
    prnLocked = 1;
    prn_run_9x();
    CHECK(prnKeyOpen == ERROR_FILE_NOT_FOUND && file_state(prnDll) == 1 && flagRestart,
          "uninstall unregisters the loaded RDC monitor and asks for a restart");
    prnLocked = 0;
    prn_run_9x();
    CHECK(prnKeyOpen == ERROR_FILE_NOT_FOUND && file_state(prnDll) == 0 && !flagSteps,
          "the uninstall after the restart removes the RDC monitor DLL");

    /* An unreadable reading changes nothing at all. */
    prn_setup(prnShipped);
    prnDriverQuery = ERROR_ACCESS_DENIED;
    prn_run_9x();
    CHECK(fx9Stopped && fx9Changes == 0 && prn_untouched(prnShipped),
          "an unreadable monitor reading stops the uninstall before any change");

    /* Foreign bytes at the RDC name, a staged copy of the same bytes listed
     * in the installed folder: the DLL and its registration stay. */
    prn_setup(oldHash);
    release_text(prnJournal, "USBDRV\\98-ME\\rdcuprmn.dll\r\nEND\r\n", oldHash);
    fx_add(prnStaged, oldHash);
    prn_run_9x();
    CHECK(prn_untouched(oldHash) && !fx9Stopped,
          "foreign bytes are kept even when the staged copy matches them");

    /* A foreign registration and its DLL stay. */
    prn_setup(oldHash);
    prnDriver = "foreign.dll";
    prn_run_9x();
    CHECK(prn_untouched(oldHash) && !fx9Stopped && !flagSteps,
          "a foreign monitor and its DLL are preserved");

    /* Subkeys hold the key; once they are gone, a later run removes the
     * monitor with no receipt and no staged copy. */
    prn_setup(prnShipped);
    prnSubkeys = 1;
    prn_run_9x();
    CHECK(prn_untouched(prnShipped) && flagSteps,
          "a monitor key with subkeys is kept with its DLL");
    prnSubkeys = 0;
    prn_run_9x();
    CHECK(prnKeyOpen == ERROR_FILE_NOT_FOUND && file_state(prnDll) == 0 && !flagSteps,
          "the held monitor is removed once its subkeys are gone");

    /* /list changes nothing. */
    prn_setup(prnShipped);
    opts.List = 1;
    prn_run_9x();
    opts.List = 0;
    CHECK(prn_untouched(prnShipped) && fx9Changes == 0 && !fx9Stopped,
          "/list leaves the monitor and everything else in place");

    /* A receipt for bytes no release shipped (an earlier build could
     * write one) proves nothing, the DLL there or gone. */
    prn_setup(newHash);
    strcpy(prnReceipt, newHash);
    prn_run_9x();
    CHECK(prn_untouched(newHash) && !fx9Stopped,
          "an unlisted receipt does not remove its DLL or registration");
    prn_setup(NULL);
    strcpy(prnReceipt, newHash);
    prn_run_9x();
    CHECK(prn_untouched(NULL) && !fx9Stopped,
          "an unlisted receipt does not remove a registration whose DLL is gone");

    /* A shipped receipt with the DLL held by the spooler: the receipt
     * survives the first run and goes with the DLL. */
    prn_setup(prnShipped);
    strcpy(prnReceipt, prnShipped);
    prnLocked = 1;
    prn_run_9x();
    CHECK(prnKeyOpen == ERROR_FILE_NOT_FOUND && file_state(prnDll) == 1 &&
          inst_eq(prnReceipt, prnShipped) && flagRestart,
          "the receipt survives while the spooler holds the DLL");
    prnLocked = 0;
    prn_run_9x();
    CHECK(file_state(prnDll) == 0 && !prnReceipt[0] && !flagSteps,
          "the run after the restart removes the DLL and its receipt");
}

#ifdef PRNMON_KEY
static void test_printer_monitor_uninstall_9x(void)
{
    static const char *const foreign[] = {
        "foreign.dll",
        "rdcuprmn.dll, a Driver value that is too long for the registry read buffer"
    };
    int i;

    /* Owned by the trusted inventory: no receipt or staged copy needed. */
    prn_setup(prnShipped);
    CHECK(prnmon_prepare_9x(1) && prn_untouched(prnShipped) &&
          strstr(output, "(/list) USB Printer Port (RDC) would be unregistered.") &&
          strstr(output, "(/list) C:\\WIN\\SYSTEM\\rdcuprmn.dll would be removed."),
          "the preview names the owned monitor and its DLL and changes nothing");
    CHECK(prnmon_prepare_9x(0) && prnReceiptWrites == 0 && prn_untouched(prnShipped) &&
          !flagFailed, "the preflight only reads");
    CHECK(prnmon_remove_9x() && prnDeletes == 1 && prnKeyOpen == ERROR_FILE_NOT_FOUND &&
          file_state(prnDll) == 0 && !flagSteps && !flagRestart && !flagFailed,
          "uninstall removes the shipped monitor's registration and DLL");

    /* A receipt proves nothing for bytes outside the inventory. */
    prn_setup(newHash);
    strcpy(prnReceipt, newHash);
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && prn_untouched(newHash) &&
          !flagSteps, "an unlisted receipt leaves its DLL and registration");
    prn_setup(NULL);
    strcpy(prnReceipt, newHash);
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && prn_untouched(NULL) &&
          !flagSteps, "an unlisted receipt leaves a registration whose DLL is gone");

    /* The DLL is replaced after the plan read it: the final reading keeps
     * the replacement and the receipt. */
    prn_setup(prnShipped);
    strcpy(prnReceipt, prnShipped);
    prnSwapOnDelete = 1;
    CHECK(!prnmon_remove_9x() && flagSteps && prnKeyOpen == ERROR_FILE_NOT_FOUND &&
          file_state(prnDll) == 1 && inst_eq(fx_file(prnDll)->sha, oldHash) &&
          inst_eq(prnReceipt, prnShipped),
          "a DLL replaced after the plan read it is kept with the receipt");

    /* The DLL changed after Setup wrote its receipt. */
    prn_setup(oldHash);
    strcpy(prnReceipt, newHash);
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && prn_untouched(oldHash) &&
          !flagSteps, "a DLL replaced after its receipt is left");

    for (i = 0; i < 2; i++) {
        prn_setup(prnShipped);
        prnDriver = foreign[i];
        CHECK(prnmon_prepare_9x(0) && !flagFailed && prnReceiptWrites == 0 &&
              strstr(output, "is not this package's: left."),
              "a foreign monitor registration is reported and left");
        CHECK(prnmon_remove_9x() && prn_untouched(prnShipped) && !flagSteps,
              "uninstall preserves a foreign monitor and the DLL beside it");
    }

    /* A foreign registration beside a DLL the receipt proves keeps it. */
    prn_setup(prnShipped);
    prnDriver = "foreign.dll";
    strcpy(prnReceipt, prnShipped);
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && prn_untouched(prnShipped) &&
          inst_eq(prnReceipt, prnShipped) && !flagSteps,
          "a proved DLL beside a foreign registration keeps its receipt");

    /* Foreign bytes under the RDC registration, with or without a matching
     * staged copy in the installed folder. */
    for (i = 0; i < 2; i++) {
        prn_setup(oldHash);
        if (i == 1) {
            release_text(prnJournal, "USBDRV\\98-ME\\rdcuprmn.dll\r\nEND\r\n", oldHash);
            fx_add(prnStaged, oldHash);
        }
        CHECK(prnmon_prepare_9x(0) && prnReceiptWrites == 0 && prnmon_remove_9x() &&
              prn_untouched(oldHash) && !flagSteps,
              "foreign bytes under the RDC registration are left");
    }

    /* Unreadable evidence: key, Driver, subkey count, DLL, receipt,
     * malformed receipt, receipt key. */
    for (i = 0; i < 7; i++) {
        prn_setup(prnShipped);
        if (i == 0) {
            prnKeyOpen = ERROR_ACCESS_DENIED;
        } else if (i == 1) {
            prnDriverQuery = ERROR_ACCESS_DENIED;
        } else if (i == 2) {
            prnInfo = ERROR_ACCESS_DENIED;
        } else if (i == 3) {
            fx_file(prnDll)->state = -1;
        } else if (i == 4) {
            prnReceiptQuery = ERROR_ACCESS_DENIED;
        } else if (i == 5) {
            strcpy(prnReceipt, "not a hash");
        } else {
            prnPlacedOpen = ERROR_ACCESS_DENIED;
        }
        CHECK(!prnmon_prepare_9x(1) && !flagFailed,
              "the preview says an unreadable reading and fails nothing");
        CHECK(!prnmon_prepare_9x(0) && flagFailed && prnReceiptWrites == 0 &&
              prnDeletes == 0 && strstr(output, "cannot be read"),
              "an unreadable monitor reading stops the uninstall");
        flagFailed = 0;
        CHECK(!prnmon_remove_9x() && flagSteps && prnDeletes == 0 &&
              file_state(prnDll) == (i == 3 ? -1 : 1) &&
              (i != 5 || inst_eq(prnReceipt, "not a hash")),
              "a retry keeps the monitor, the DLL and the evidence");
    }

    /* Subkeys: 9x RegDeleteKey would take them, so all is kept. */
    prn_setup(prnShipped);
    prnSubkeys = 1;
    CHECK(prnmon_prepare_9x(0) && strstr(output, "has subkeys: it and rdcuprmn.dll are kept."),
          "subkeys are said");
    CHECK(!prnmon_remove_9x() && flagSteps && prn_untouched(prnShipped),
          "a monitor key with subkeys keeps the key and the DLL");
    prn_setup(prnShipped);
    prnSubkeys = 1;
    strcpy(prnReceipt, prnShipped);
    CHECK(prnmon_prepare_9x(0) && !prnmon_remove_9x() && flagSteps &&
          prn_untouched(prnShipped) && inst_eq(prnReceipt, prnShipped),
          "a held key keeps the receipt that proves its DLL");

    /* The spooler holds the DLL; the run after the restart removes it. */
    prn_setup(prnShipped);
    strcpy(prnReceipt, prnShipped);
    prnLocked = 1;
    CHECK(!prnmon_remove_9x() && prnKeyOpen == ERROR_FILE_NOT_FOUND &&
          file_state(prnDll) == 1 && inst_eq(prnReceipt, prnShipped) && flagRestart &&
          flagSteps && strstr(output, "is still in use: restart Windows, then run the uninstall again"),
          "a DLL the spooler holds keeps its receipt for the run after the restart");
    prnLocked = flagRestart = flagSteps = 0;
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && file_state(prnDll) == 0 &&
          !prnReceipt[0] && prnDeletes == 1 && !flagSteps,
          "after the restart the retained receipt removes the DLL");

    /* A failed key deletion keeps the DLL and the receipt. */
    prn_setup(prnShipped);
    strcpy(prnReceipt, prnShipped);
    prnDelete = ERROR_ACCESS_DENIED;
    CHECK(!prnmon_remove_9x() && flagSteps && file_state(prnDll) == 1 &&
          inst_eq(prnReceipt, prnShipped),
          "a failed key deletion keeps the DLL and the receipt");

    /* A missing DLL takes the key only with the receipt's proof. */
    prn_setup(NULL);
    strcpy(prnReceipt, prnShipped);
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && prnDeletes == 1 &&
          !prnReceipt[0] && !flagSteps,
          "a receipt proves a registration whose DLL is gone");
    prn_setup(NULL);
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && prn_untouched(NULL) && !flagSteps,
          "an unproved registration without its DLL is left");

    /* The receipt cannot be forgotten: the uninstall is not finished. */
    prn_setup(prnShipped);
    strcpy(prnReceipt, prnShipped);
    prnForget = ERROR_ACCESS_DENIED;
    CHECK(!prnmon_remove_9x() && flagSteps && file_state(prnDll) == 0,
          "a receipt that cannot be deleted leaves a step");

    /* Nothing there: nothing said, nothing kept. */
    reset(0);
    prnFixture = 1;
    CHECK(prnmon_prepare_9x(0) && prnmon_remove_9x() && !flagSteps && !flagFailed &&
          !strstr(output, "USB Printer Port (RDC)"),
          "no monitor and no DLL is a clean uninstall");
}

/* Record 0250: the refresh saves a receipt only for bytes a release
 * shipped, after verifying or queuing them. */
static void test_printer_monitor_receipt(void)
{
    int i;

    for (i = 0; i < 5; i++) {
        const char *bytes = i == 3 ? newHash : prnShipped;
        int r;
        reset(0);
        strcpy(root, "C:\\PKG");
        strcpy(srcDir, "C:\\RDC");
        release_text("C:\\RDC\\RDCUINST.LST",
                     "USBDRV\\98-ME\\rdcuprmn.dll\r\nEND\r\n", newHash);
        fx_add("C:\\RDC\\USBDRV\\98-ME\\rdcuprmn.dll", bytes);
        fx_add("C:\\PKG\\USBDRV\\printer\\98-me\\rdcuprmn.dll", bytes);
        fx_add(prnDll, i == 1 ? oldHash : bytes);
        residentFixture = 1;
        monitorDriver = i == 2 ? "foreign.dll" : "rdcuprmn.dll";
        prnReceiptSet = i == 4 ? ERROR_ACCESS_DENIED : ERROR_SUCCESS;
        r = fn_apply_monitor_9x(prnDll);
        CHECK(i == 2 ? r == -1 && flagFailed && prnReceiptWrites == 0 :
              i >= 3 ? r == 1 && !flagFailed && !prnReceipt[0] &&
                       prnReceiptWrites == (i == 4) &&
                       strstr(output, "no monitor receipt saved") :
              r == (i == 1 ? -1 : 1) && flagRestart == (i == 1) && !flagFailed &&
              inst_eq(prnReceipt, prnShipped) && file_state(prnSide) == (i == 1),
              i == 0 ? "a verified shipped monitor gets its receipt" :
              i == 1 ? "a queued shipped replacement records the queued bytes" :
              i == 2 ? "a foreign registration gets no receipt" :
              i == 3 ? "bytes no release shipped get no receipt" :
                       "an unsaved refresh receipt is logged");
    }
}
#endif

static void test_storage_image_restart(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys";
    static const char side[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.IN$";
    static const char inf[] = "C:\\WIN\\INF\\rdcumsc.inf";
    static const char source[] = "C:\\PKG\\rdcumsc.sys";
    static const char sourceInf[] = "C:\\PKG\\rdcumsc.inf";
    char what[65], nextHash[65];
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
        CHECK(!strstr(output, "RegQueryValueExA OldHash; registry status 234") &&
              !intent[0] && !oldRecord[0],
              "locked storage finishes undo through the registry before WININIT");
        if (mode == 0) {
            CHECK(strstr(applyQueued9x, "[rename]\r\n"
                         "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys="
                         "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.IN$\r\n") &&
                  file_state("C:\\WIN\\WININIT.INI") == 1 && same_file(side, source) &&
                  !same_file(image, source) && other_hash(inf, what) == 1 &&
                  inst_eq(what, oldHash),
                  "locked storage queues the new SYS in WININIT and keeps the old live pair");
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
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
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
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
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
    api.SetCiParams = fixture_setup_marker;
    api.SetRegProp = fixture_reg_marker;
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

static int count_serial_media(const char *rel, void *ctx)
{
    if (inst_starts(rel, "USBDRV\\serial\\")) {
        ++*(int *)ctx;
    }
    return 1;
}

static int namedPresent;
static char namedNow[INST_FNAME_CHARS];
static char namedRecord[INST_NAME_REC_CHARS];

static int names_rec_get(const char *id, char *buf, DWORD cap)
{
    (void)id;
    inst_copy(buf, namedRecord, cap);
    return buf[0] != '\0';
}

static int names_rec_put(const char *id, const char *name)
{
    (void)id;
    inst_copy(namedRecord, name, sizeof(namedRecord));
    return 1;
}

static void names_rec_del(const char *id) { namedRecord[0] = '\0'; (void)id; }
static int names_now(HDEVINFO set, const char *id, char *buf, DWORD cap)
{
    (void)set; (void)id;
    if (!namedPresent) return 0;
    inst_copy(buf, namedNow, cap);
    return 1;
}
static int names_write(HDEVINFO set, const char *id, const char *name)
{
    (void)set; (void)id;
    inst_copy(namedNow, name == NULL ? "" : name, sizeof(namedNow));
    return 1;
}
static int names_x98_get(const char *id, char *buf, DWORD cap)
{
    (void)id; (void)buf; (void)cap;
    return INST_NAME_X98_ABSENT;
}
static void names_say(const char *what, const char *name, const char *id)
{
    (void)what; (void)name; (void)id;
}
#include "ext_eng_names.h"

static void test_name_migration(void)
{
    static const char old[] = "xHCI98 USB 3 Controller (ASMedia ASM1042)";
    static const char canon[] = "USB 3 Controller (ASMedia ASM1042) (RDC)";
    static const char id[] = "PCI\\CONTROLLER";
    HDEVINFO set = INVALID_HANDLE_VALUE;
    int upgrade, i;

    for (upgrade = 0; upgrade < 2; upgrade++) {
        reset(0);
        namedPresent = 1;
        strcpy(namedNow, old);
        namedRecord[0] = '\0';
        upgBegun = upgrade;
        if (upgrade) {
            CHECK(names_one(set, id, 1, canon, 0, 1) &&
                  strcmp(namedNow, old) == 0 && !namedRecord[0],
                  "the install tail leaves the original name available for rollback");
            upgBegun = 0;
        }
        CHECK(names_one(set, id, 1, canon, upgrade, 1) &&
              strcmp(namedNow, canon) == 0 && strstr(namedRecord, old) != NULL,
              "migration saves the original and sets the table name");
        CHECK(names_one(set, id, 0, canon, 0, 1) && strcmp(namedNow, old) == 0,
              "a later restore puts the original FriendlyName back");

        namedRecord[0] = '\0';
        CHECK(names_one(set, id, 1, canon, upgrade, 1), "migrate again for user edit fixture");
        strcpy(namedNow, "User name");
        CHECK(names_one(set, id, 1, canon, 0, 1) && !strcmp(namedNow, "User name"),
              "a user edit keeps the migration record");
        namedPresent = 0;
        CHECK(names_one(set, id, 0, canon, 0, 1) && strstr(namedRecord, old) != NULL,
              "an absent instance keeps its migration record");
        namedPresent = 1;
        strcpy(namedNow, old);
        for (i = 0; i < 2; i++) {
            CHECK(names_one(set, id, 1, canon, upgrade, 1) && !strcmp(namedNow, old) &&
                  strstr(namedRecord, old) != NULL,
                  "a restored xHCI98 name survives each later run");
        }
    }
}

static void test_serial_inf_sweep(void)
{
    static char serialInf[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                              "[RDCUSER.AddReg]\r\nHKR,,NTMPDriver,,rdcuser.sys\r\n"
                              "[SourceDisksNames]\r\n1=%Disk%,rdcuser.sys,,\r\n";
    static const char published[] = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuser9.inf";
    static const char pnf[] = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuser9.PNF";
    static const char kit[] = "C:\\WIN\\INF\\OTHER\\kit.inf";
    static const char shipped[] = "C:\\WIN\\INF\\OTHER\\shipped.inf";
    static const char shippedPnf[] = "C:\\WIN\\INF\\OTHER\\shipped.PNF";
    const char *rel = inst_pkg_rel(INST_FAM_9X, "rdcuser9.inf");
    static const char work[] = "C:\\RDC\\RDCUINST.NEW";
    char rows[256], wrongRow[256], path[INST_PATH_CHARS], expected[INST_PATH_CHARS];
    char hash[65], kitHash[65], kitBytes[512];
    char *projected;
    COPY_CTX copy;

    reset(0);
    strcpy(root, "C:\\PKG");
    pkgFam = INST_FAM_9X;
    pkg_src(rel, path, sizeof(path));
    release_text(path, serialInf, FN_SERIAL_INF_SHA256);
    copy.List = fopen("serial-copy-receipt.lst", "w+");
    CHECK(copy.List != NULL, "open staging receipt");
    if (copy.List == NULL) return;
    copy.Dir = work;
    copy.Count = 0;
    CHECK(copy_one(rel, &copy) && copy.Count == 1, "stage the serial INF");
    flat_join(path, sizeof(path), work, rel);
    CHECK(other_hash(path, hash) == 1 && !serial_inf_shipped(hash),
          "the path-adjusted INF has different bytes");
    rewind(copy.List);
    inst_copy(rows, "", sizeof(rows));
    CHECK(fgets(rows, sizeof(rows), copy.List) != NULL, "read staging receipt");
    fclose(copy.List);
    remove("serial-copy-receipt.lst");
    join(expected, sizeof(expected), work, INST_FLAT_LIST);
    release_text(expected, rows, oldHash);
    CHECK(flat_move_in(work) && !file_state(path), "publish the journaled serial INF");
    flat_join(path, sizeof(path), toolDir, rel);
    join(expected, sizeof(expected), toolDir, INST_FLAT_LIST);
    projected = read_file(path, NULL);
    CHECK(projected != NULL, "read the published staging bytes");
    if (projected == NULL) return;
    release_text(published, projected, hash);
    fx_add(pnf, oldHash);
    release_text(shipped, serialInf, FN_SERIAL_INF_SHA256);
    fx_add(shippedPnf, oldHash);
    CHECK(inst_9x_inf_media(serialInf, "C:\\KIT", kitBytes, sizeof(kitBytes)) > 0,
          "project the stand-alone kit's INF");
    inst_sha256((const unsigned char *)kitBytes, strlen(kitBytes), kitHash);
    release_text(kit, kitBytes, kitHash);

    sprintf(wrongRow, INST_9X_OFFER_DIR "\\rdcuser9.inf|%s\r\nEND\r\n",
            FN_SERIAL_INF_SHA256);
    release_text(expected, wrongRow, oldHash);
    release_text(path, serialInf, FN_SERIAL_INF_SHA256);
    CHECK(infs_9x(0, NULL, NULL) && file_state(shipped) == 1 && file_state(shippedPnf) == 1,
          "keep the shipped bytes even when they match the staged file and journal");

    release_text(path, projected, hash);
    sprintf(wrongRow, INST_9X_OFFER_DIR "\\rdcuser9.inf|%s\r\nEND\r\n", kitHash);
    release_text(expected, wrongRow, oldHash);
    CHECK(infs_9x(0, NULL, NULL) && file_state(published) == 1 && file_state(pnf) == 1,
          "keep the published copy when the staged bytes differ from the journal");
    release_text(expected, rows, oldHash);
    CHECK(infs_9x(0, NULL, NULL) && !file_state(published) && !file_state(pnf) &&
          file_state(shipped) == 1 && file_state(shippedPnf) == 1 && file_state(kit) == 1,
          "remove the matching published INF and PNF, keeping shipped and kit copies");
    CHECK(flat_remove_list(toolDir, INST_FLAT_LIST) && !file_state(path),
          "the projected receipt authorizes uninstall of the staged INF");
    free(projected);
}

static void test_serial_9x_update(void)
{
    static char prior[] = "USBDRV\\98-ME\\rdcuser9.inf\r\n"
                          "USBDRV\\98-ME\\rdcuser.sys\r\nEND\r\n";
    static const char vxd[] = "C:\\WIN\\SYSTEM\\rdcusrpd.vxd";
    static const char inf[] = "C:\\RDC\\USBDRV\\98-ME\\rdcuser9.inf";
    static const unsigned long builds[] = { 1998, 1998, 1998, 1998, 0, 2221 };
    int i, count;
    const char *notice;

    for (i = 0; i < sizeof(builds) / sizeof(builds[0]); ++i) {
        refresh_reset(0);
        envNow.Build = builds[i];
        strcpy(root, "C:\\PKG");
        strcpy(pkgDir, "C:\\PKG\\98-me");
        pkgFam = INST_FAM_9X;
        release_text("C:\\PKG\\98-me\\rdcuxhci.sys", "host", oldHash);
        classOwned = 1;
        release_text("C:\\RDC\\RDCUINST.LST", prior, oldHash);
        release_text("C:\\PKG\\USBDRV\\serial\\98-me\\rdcuser9.inf", "new INF", newHash);
        fx_add("C:\\PKG\\USBDRV\\serial\\98-me\\rdcuser.sys", newHash);
        fx_add("C:\\PKG\\USBDRV\\serial\\98-me\\rdcusrpd.vxd", newHash);
        refresh_dev(1, "RETROD~4.INF", 1);
        strcpy(devs[0].Service, "rdcuser");
        if (i == 1) fx_add(vxd, FN_SERIAL_PORT_SHA256);
        if (i == 2 || i == 3) fx_add(vxd, oldHash)->state = i == 2 ? 1 : -1;
        CHECK(fn_read(), "read the old 9x serial installation");
        CHECK_EQ(fn_9x_offer(INST_FN_SERIAL) != NULL, i < 4,
                 "only a positively identified edition offers serial");
        if (i == 2 || i == 3) {
            fnChoice.Tick[INST_FN_SERIAL] = 0;
            haveDiskCopy = 1;
            count = 0;
            CHECK(package_files(count_serial_media, &count) && count == 0 &&
                  !flagSteps && strstr(output, INST_SERIAL_FOREIGN) == NULL,
                  "Have Disk silently omits blocked serial media with serial unticked");
            haveDiskCopy = 0;
            fnChoice.Tick[INST_FN_SERIAL] = 1;
        }
        count = 0;
        CHECK(package_files(count_serial_media, &count), "enumerate serial staging media");
        CHECK_EQ(count, i < 2 ? 3 : 0, "only FE with an absent or owned VxD stages the triplet");
        haveDiskCopy = 1;
        count = 0;
        CHECK(package_files(count_serial_media, &count), "enumerate Have Disk media");
        CHECK_EQ(count, i < 2 ? 3 : 0, "Have Disk obeys the same edition and VxD gate");
        haveDiskCopy = 0;
        if (i < 4) {
            CHECK(fnHad[INST_FN_SERIAL] && fnChoice.Tick[INST_FN_SERIAL],
                  "FE selects the previously recorded serial row");
        }
        if (i >= 2) {
            CHECK(fn_apply_image(INST_FN_SERIAL, inf, NULL) == 0 &&
                  refreshCalls == 0 && queue9x == 0 &&
                  inst_eq(refreshBinding[1], "RETROD~4.INF"),
                  "a blocked or unknown build leaves the existing binding alone");
        }
        notice = strstr(output, INST_SERIAL_FOREIGN);
        CHECK((i == 2 || i == 3) ? flagSteps && notice != NULL &&
              strstr(notice + 1, INST_SERIAL_FOREIGN) == NULL : notice == NULL,
              "only foreign and unreadable VxDs report steps, once");
        refresh_end();
    }
}

static void test_serial_fe_uninstall(void)
{
    static const char sys[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcuser.sys";
    static const char vxd[] = "C:\\WIN\\SYSTEM\\rdcusrpd.vxd";
    static const char media[] = "C:\\RDC\\USBDRV\\serial\\98-me\\rdcuser9.inf";
    char manual[256];

    reset(0);
    strcpy(root, "C:\\PKG");
    envNow.Build = 1998;
    opts.Uninstall = 1;
    sprintf(manual, "USBDRV\\serial\\98-me\\rdcuser9.inf|%s\r\n"
                    "USBDRV\\serial\\98-me\\rdcuser.sys|%s\r\nEND\r\n",
            FN_SERIAL_INF_PREVIOUS_SHA256, newHash);
    release_text("C:\\RDC\\RDCUHD.LST", manual, oldHash);
    fx_add("C:\\RDC\\USBDRV\\serial\\98-me\\rdcuser.sys", newHash);
    fx_add(sys, newHash);
    fx_add(vxd, FN_SERIAL_PORT_SHA256);
    fx_add(media, FN_SERIAL_INF_PREVIOUS_SHA256);
    release_text("C:\\WIN\\INF\\rdcuser9.inf",
                 "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                 "[RDCUSER.AddReg]\r\nHKR,,NTMPDriver,,rdcuser.sys\r\n",
                 FN_SERIAL_INF_PREVIOUS_SHA256);
    CHECK(real_run_uninstall_9x_locked() == INST_EXIT_DONE &&
          !file_state(sys) && !file_state(vxd) && file_state("C:\\WIN\\INF\\rdcuser9.inf"),
          "Have Disk alone removes the matching image and owned VxD and keeps the separate INF");
    CHECK(have_disk_remove(toolDir) && !file_state(media),
          "Have Disk removes its exact matching staged INF");
}

static void test_release_9x_choices(void)
{
    static char prior[] = "USBDRV\\98-ME\\rdcupad9.inf\r\n"
                          "USBDRV\\98-ME\\rdcuser9.inf\r\n"
                          "USBDRV\\98-ME\\rdcumidi.inf\r\nEND\r\n";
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
          fnChoice.Tick[INST_FN_MIDI] && !fnChoice.Tick[INST_FN_PRINTER],
          "9x reselects earlier rows; an earlier MIDI-only install starts the Audio and MIDI pair selected");
    CHECK(!fn_available(INST_FN_MIDI) && !offer_9x_selected(fn_9x_offer(INST_FN_MIDI)),
          "MIDI media alone does not become a wizard offer");
    inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 0);
    inst_fn_tick(&fnChoice, &envNow, INST_FN_SERIAL, 0);
    release_text("C:\\PKG\\USBDRV\\audio\\98-me\\rdcuaud.inf", "new", newHash);
    release_text("C:\\PKG\\USBDRV\\audio\\98-me\\rdcuaud.sys", "new", newHash);
    fx_delete("C:\\PKG\\USBDRV\\serial\\98-me\\rdcuser.sys");
    fn_read_files();
    inst_eng_fn_all(1);
    CHECK(fnChoice.Tick[INST_FN_GAMEPAD] && fnChoice.Tick[INST_FN_MIDI] &&
          !fnChoice.Tick[INST_FN_SERIAL] && !fnChoice.Tick[INST_FN_PRINTER],
          "Select all skips an incomplete release row and missing printer media");
    inst_eng_fn_all(0);
    CHECK(fnChoice.Tick[INST_FN_GAMEPAD] && !fnChoice.Tick[INST_FN_AUDIO] &&
          !fnChoice.Tick[INST_FN_MIDI],
          "clearing Select all restores the gamepad and paired Audio and MIDI choices");
}

static void package_fixture(const char *family, int nt, int arch, char *uasInf);

#define XHCI_FIXTURE_INF \
    "[Version]\r\nDriverVer=fixture," XHCIINST_VERSION "\r\n" \
    "Provider=\"Retro Driver Consortium\"\r\n" \
    "[Manufacturer]\r\nM=Models\r\n[Models]\r\n" \
    "[Xhci.AddReg]\r\nHKR,,NTMPDriver,,rdcuxhci.sys\r\n" \
    "[SourceDisksFiles]\r\nrdcuxhci.sys=1\r\n[SourceDisksNames]\r\n"
#define XHCI_FIXTURE_FE "1=First edition,,,"

static void test_first_edition_media(void)
{
    static const char sharedPath[] = "C:\\PKG\\98-me\\rdcuxhci.inf";
    static const char fePath[] = "C:\\PKG\\98-me\\fe\\rdcuxhci.inf";
    static const char localInf[] = "C:\\RDC\\rdcuxhci.inf";
    static const char localSys[] = "C:\\RDC\\rdcuxhci.sys";
    static const char oemInf[] = "C:\\WIN\\INF\\OTHER\\rdcuxhci.inf";
    static const char oemPnf[] = "C:\\WIN\\INF\\OTHER\\rdcuxhci.pnf";
    static char sharedInf[] = XHCI_FIXTURE_INF "1=Shared,,,\r\n";
    static char feInf[] = XHCI_FIXTURE_INF XHCI_FIXTURE_FE "\r\n";
    static const char sharedLocal[] = XHCI_FIXTURE_INF "1=Shared,,,\"C:\\RDC\"\r\n";
    static const char feLocal[] = XHCI_FIXTURE_INF XHCI_FIXTURE_FE "\"C:\\RDC\"\r\n";
    static char image[0x60] = "MZ";
    static const DWORD builds[] = { 1998, 1999, 2222, 3000 };
    unsigned i;
    unsigned stageMask = flatStageMask;
    FX_FILE *file;

    image[0x3c] = 0x40;
    memcpy(image + 0x40, "PE\0\0\x4c\x01", 6);
    strcpy(image + 0x46, "RDCUXHCI_FLAVOUR_RELEASE");
    for (i = 0; i < sizeof(builds) / sizeof(builds[0]); i++) {
        const char *expected = i == 0 ? feLocal : sharedLocal;
        package_fixture("98-me", 0, INST_ARCH_X86, NULL);
        osv.dwBuildNumber = builds[i];
        if (builds[i] == 3000) osv.dwMinorVersion = envNow.Minor = 90;
        sweep_inf(sharedPath, sharedInf);
        sweep_inf(fePath, feInf);
        file = fx_add("C:\\PKG\\98-me\\rdcuxhci.sys", oldHash);
        file->bytes = image;
        file->size = sizeof(image);
        packageImageVersion = 1;
        CHECK(check_package(), "validate the xHCI package for this Windows build");
        CHECK(infText[INST_INF_XHCI] != NULL &&
              strcmp(infText[INST_INF_XHCI], i == 0 ? feInf : sharedInf) == 0,
              "validation reads the first edition INF only on build 1998");

        flatCopyFixture = 1;
        copyWorkCreated = 0;
        flatStageMask = 1U << INST_INF_XHCI;
        CHECK(make_flat_copy() && local_committed(toolDir) == 1,
              "stage and journal the validated xHCI media");
        flatCopyFixture = 0;
        flatStageMask = stageMask;
        file = fx_file(localInf);
        CHECK(file_state(localInf) == 1 && file != NULL &&
              file->size == strlen(expected) &&
              memcmp(file->bytes, expected, file->size) == 0 &&
              file_state(localSys) == 1,
              "stage the edition's INF bytes and shared image under their local names");
        if (i == 0) {
            CHECK(CopyFileA(localInf, oemInf, TRUE),
                  "simulate Windows publishing the staged first edition INF");
            fx_add(oemPnf, oldHash);
            local_remove(toolDir);
            CHECK(file_state(localInf) == 0 && file_state(localSys) == 0,
                  "uninstall removes the local journaled xHCI files");
            CHECK(infs_9x(0, NULL, NULL) && file_state(oemInf) == 0 &&
                  file_state(oemPnf) == 0,
                  "uninstall removes the owned OEM INF and PNF");
            fx_delete(fePath);
            free(infText[INST_INF_XHCI]);
            infText[INST_INF_XHCI] = NULL;
            output[0] = '\0';
            CHECK(!check_package() && strstr(output, fePath) != NULL &&
                  file_state(sharedPath) == 1 && file_state(localInf) == 0,
                  "first edition refuses missing variant media with the shared INF present");
        }
    }
}
#undef XHCI_FIXTURE_INF
#undef XHCI_FIXTURE_FE

static void test_first_edition_unattended(void)
{
    static const char usbd[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\usbd.sys";
    static const char cabs[] = "\\\\SERVER\\WIN98";

    const char *refusal;
    int code;

    reset(0);
    osv.dwBuildNumber = 1998;
    strcpy(sourcePath, cabs);
    unaFixtureStarts = 0;
    unaFixtureWait = 0;
    fx_add(usbd, oldHash);
    CHECK(inst_eng_una_check() == -1 && unaFixtureStarts == 0,
          "first edition with usbd.sys needs neither usbui.dll nor a source probe");

    fx_delete(usbd);
    output[0] = '\0';
    unaFixtureCabs = 0;
    code = inst_eng_una_check();
    refusal = strstr(output, "Cannot continue unattended");
    CHECK(code == INST_EXIT_REFUSED && unaFixtureStarts == 1 &&
          refusal != NULL && strstr(refusal, "usbd.sys") != NULL &&
          strstr(refusal, "usbui.dll") == NULL && strstr(refusal, cabs) != NULL,
          "first edition without usbd.sys or CAB files refuses unattended setup");

    unaFixtureCabs = 1;
    output[0] = '\0';
    CHECK(inst_eng_una_check() == -1 && unaFixtureStarts == 2,
          "first edition without usbd.sys can proceed with reachable CAB files");

    unaFixtureTimeout = 1;
    output[0] = '\0';
    code = inst_eng_una_check();
    refusal = strstr(output, "Cannot continue unattended");
    CHECK(code == INST_EXIT_REFUSED && unaFixtureStarts == 3 &&
          unaFixtureWait == INST_UNA_PROBE_MS && refusal != NULL &&
          strstr(refusal, cabs) != NULL && strstr(refusal, "usbd.sys") != NULL &&
          strstr(refusal, "usbui.dll") == NULL &&
          strstr(refusal, "did not answer within 30 seconds") != NULL,
          "first edition times out at the source bound and reports only usbd.sys");
    unaFixtureTimeout = unaFixtureCabs = 0;
    sourcePath[0] = '\0';
}

static void test_offer_9x(void)
{
    static const char floppy[] = "USBDRV\\floppy\\98-me\\rdcuflp9.inf";
    char list[256];
    int copies = 0;
    FX_FILE *journal;
    static char rows[] = "USBDRV\\98-ME\\rdcuflp9.inf\r\n"
                         "USBDRV\\98-ME\\rdcuflpm.inf\r\n";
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
          inst_eq(list, "C:\\INF;C:\\RDC\\USBDRV\\98-ME;C:\\RDC"),
          "DevicePath adds the shared folder once and drops the retired folder");
    memset(nearLimit, 'x', 248);
    nearLimit[248] = '\0';
    envNow.Minor = 90;
    CHECK(devicepath_compose(nearLimit, "C:\\LEGACY", toolDir, list, sizeof(list), 1) &&
          strlen(list) == 255 && inst_9x_devicepath_room(list, 259) &&
          strstr(list, ";C:\\RDC") != NULL && strstr(list, "USBDRV") == NULL,
          "ME keeps the root if the shared entry alone would exceed the limit");
    envNow.Minor = 10;
    CHECK(devicepath_compose("C:\\INF;C:\\RDC\\USBDRV\\98-ME;C:\\RDC",
                             "C:\\LEGACY", NULL, list, sizeof(list), 0) &&
          inst_eq(list, "C:\\INF"), "uninstall withdraws the journaled offer");
    classOwned = 1;
    fnChoice.Tick[0] = 0;
    CHECK(fn_read() && fnChoice.Tick[0], "a rerun reads the selection from the source list");
    inst_fn_tick(&fnChoice, &envNow, 0, 0);
    CHECK(!offer_9x_selected(floppy), "an explicit untick supersedes the recorded selection");
    CHECK(devicepath_compose("C:\\INF;C:\\RDC\\USBDRV\\98-ME;C:\\RDC",
                             "C:\\LEGACY", toolDir, list, sizeof(list), 2) &&
          inst_eq(list, "C:\\INF;C:\\RDC"), "projection uses the unticked rerun choice");
    CHECK(inst_eng_fn_line(0, toolDir, list, sizeof(list)) &&
          inst_eq(list, "rdcuflp9: removed"),
          "the plan reports that the earlier 98 SE offer is withdrawn");
    offerCopy = NULL;
    offerJournal[0] = '\0';
}


static void test_shared_devicepath(void)
{
    static const char withdrawn[] =
        "C:\\WINDOWS\\INF;C:\\RDCUSB\\USBDRV\\storage\\98-me";
    static const char basePath[] =
        "C:\\WINDOWS\\INF;C:\\RDCUSB\\USBDRV\\storage\\98-me"
        ";C:\\RDCUSB\\USBDRV\\98-ME;C:\\RDCUSB";
    static char baseList[] =
        "#TAG 12345678\r\nrdcuxhci.sys\r\n"
        "USBDRV\\98-ME\\rdcuas.inf\r\n"
        "USBDRV\\98-ME\\rdcuvdu.inf\r\nEND\r\n";

    static char legacyList[] =
        "#TAG 12345678\r\nrdcuxhci.sys\r\n"
        "USBDRV\\video\\98-me\\rdcuvdu.inf\r\n"
        "USBDRV\\midi\\98-me\\rdcumidi.inf\r\nEND\r\n";
    static const char oldWebcam[] = "C:\\RDCUSB\\USBDRV\\video\\98-me\\rdcuvdu.inf";
    static const char expected[] =
        "C:\\WINDOWS\\INF;C:\\RDCUSB\\USBDRV\\storage\\98-me"
        ";C:\\RDCUSB\\USBDRV\\98-ME;C:\\RDCUSB";
    static const char storageFile[] = "C:\\RDCUSB\\USBDRV\\storage\\98-me\\rdcurtsm.inf";
    static const char foreignFile[] = "C:\\RDCUSB\\USBDRV\\video\\98-me\\USER.TXT";
    static const char localInf[] = "C:\\RDCUSB\\USBDRV\\98-ME\\rdcuvdu.inf";
    static const char *const allSystems[] = {
        "rdcuas.inf", "rdcupad9.inf", "rdcumidi.inf", "rdcuser9.inf",
        "rdcuaud.inf", "rdcuvdu.inf"
    };
    static const char *const only98SE[] = {
        "rdcuflp9.inf", "rdcuprn.inf"
    };
    static const char *const onlyME[] = {
        "rdcuflpm.inf", "rdcuprnm.inf", "rdcuptpm.inf"
    };
    static char inf[] = "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    char list[512], foreign[512], lengthNote[80];
    char journal[INST_PATH_CHARS], path[INST_PATH_CHARS];
    size_t priorOutput;
    int i, run, mode, composed;

    for (run = 0; run < 4; run++) {
        reset(0);
        pkgFam = INST_FAM_9X;
        envNow.Minor = run >= 2 ? 90 : 10;
        strcpy(root, "C:\\PKG");
        strcpy(pkgDir, "C:\\PKG\\98-me");
        strcpy(toolDir, "C:\\RDCUSB");
        memset(pkgHave, 0, sizeof(pkgHave));
        for (i = 0; i < instPkgFileCount; i++) {
            const char *rel = instPkgFiles[i].Fam[INST_FAM_9X];
            if (rel != NULL) {
                pkg_join(path, sizeof(path), rel);
                release_text(path, inf, oldHash);
            }
        }
        usbInclude = tbInclude = fnReady = uasInclude = 1;
        vidCarried = INST_VID_P_BOTH;
        for (i = 0; i < INST_FN_COUNT; i++) {
            fnChoice.Tick[i] = 1;
        }
        fx_add(storageFile, oldHash);
        fx_add(foreignFile, oldHash);
        if (run % 2 == 0) {
            strcpy(devicePath, basePath);
            join(journal, sizeof(journal), toolDir, INST_FLAT_LIST);
            release_text(journal, baseList, oldHash);
            fx_add(localInf, oldHash);
            fx_add("C:\\RDCUSB\\USBDRV\\98-ME\\rdcuas.inf", oldHash);
            CHECK(devicepath_compose(devicePath, toolDir, NULL, list, sizeof(list), 0) &&
                  inst_eq(list, withdrawn), "withdraw the base shared folder and root");
        } else if (run == 1) {
            sprintf(devicePath, "%s;C:\\RDCUSB;C:\\RDCUSB\\USBDRV\\video\\98-me"
                    ";C:\\RDCUSB\\USBDRV\\midi\\98-me", withdrawn);
            join(journal, sizeof(journal), toolDir, INST_FLAT_LIST);
            release_text(journal, legacyList, oldHash);
            fx_add(oldWebcam, oldHash);
            CHECK(devicepath_compose(devicePath, toolDir, NULL, list, sizeof(list), 0) &&
                  inst_eq(list, withdrawn), "withdraw the earlier journaled per-kind paths");
        } else {
            strcpy(devicePath, withdrawn);
        }
        CHECK(devicepath_compose(devicePath, toolDir, toolDir, list, sizeof(list), 2) == DP_COMPOSED &&
              inst_eq(list, expected), "all applicable 98 SE and ME families fit in one planned entry");
        flatCopyFixture = 1;
        if (!make_flat_copy()) {
            CHECK(0, "commit the shared journal and payload");
            flatCopyFixture = 0;
            continue;
        }
        flatCopyFixture = 0;
        CHECK(inst_eq(devicePath, withdrawn) && file_state(storageFile) == 1 &&
              file_state(foreignFile) == 1,
              "journal swap withdraws old paths and preserves storage and user media");
        CHECK(!file_state(oldWebcam), "the pre-shared owned webcam copy is retired");
        sprintf(lengthNote, "DevicePath composed (%lu characters):",
                (unsigned long)strlen(expected));
        CHECK(devicepath_write(toolDir) && !dpLeftOff && inst_eq(devicePath, expected) &&
              strstr(output, lengthNote) != NULL,
              "publish one shared entry, then the needed root, and log the composed length");
        CHECK(file_state(localInf) == 1 &&
              fx_file(localInf)->bytes != NULL &&
              strstr(fx_file(localInf)->bytes, "C:\\RDCUSB\\USBDRV\\98-ME") != NULL &&
              fn_apply_flat_file(inst_pkg_rel(INST_FAM_9X, INST_VID_INF), path) &&
              inst_eq(path, localInf), "the present webcam is reachable and its projected INF verifies");
        for (i = 0; i < (int)(sizeof(allSystems) / sizeof(allSystems[0])); i++) {
            join(path, sizeof(path), "C:\\RDCUSB\\USBDRV\\98-ME", allSystems[i]);
            CHECK(file_state(path) == 1, "a family common to 98 SE and ME was staged");
        }
        for (i = 0; i < (int)(sizeof(only98SE) / sizeof(only98SE[0])); i++) {
            join(path, sizeof(path), "C:\\RDCUSB\\USBDRV\\98-ME", only98SE[i]);
            CHECK(file_state(path) == (run < 2), "a 98 SE family was staged only on 98 SE");
        }
        for (i = 0; i < (int)(sizeof(onlyME) / sizeof(onlyME[0])); i++) {
            join(path, sizeof(path), "C:\\RDCUSB\\USBDRV\\98-ME", onlyME[i]);
            CHECK(file_state(path) == (run >= 2), "an ME family was staged only on ME");
        }
        CHECK(file_state("C:\\RDCUSB\\USBDRV\\98-ME\\README.TXT") == 0,
              "Setup leaves the README in the extracted download");
        /* The shared entry fits on its own, but the root has priority. */
        strcpy(foreign, "C:\\RDCUSB\\CUSTOM;");
        memset(foreign + strlen(foreign), 'x',
               dp_9x_max() - strlen(";C:\\RDCUSB\\USBDRV\\98-ME") - strlen(foreign));
        foreign[dp_9x_max() - strlen(";C:\\RDCUSB\\USBDRV\\98-ME")] = '\0';
        for (mode = 1; mode <= 2; mode++) {
            composed = devicepath_compose(foreign, toolDir, toolDir, list,
                                          sizeof(list), mode);
            CHECK(composed == (DP_COMPOSED | DP_OFFER_OFF) &&
                  inst_eqn(list, foreign, strlen(foreign)) &&
                  inst_eq(list + strlen(foreign), ";C:\\RDCUSB"),
                  "the controller root has priority in the write and plan");
        }
        strcpy(devicePath, foreign);
        CHECK(!file_state(oldWebcam), "the pre-shared owned webcam copy is retired");
        sprintf(lengthNote, "DevicePath composed (%lu characters):",
                (unsigned long)strlen(expected));
        CHECK(devicepath_write(toolDir) && dpLeftOff == DP_OFFER_OFF &&
              inst_eq(devicePath, list),
              "Setup publishes the controller root and preserves the foreign list");
        offer_devicepath_steps(toolDir);
        CHECK(flagSteps && strstr(stepsText, "point the wizard at C:\\RDCUSB\\USBDRV\\98-ME"),
              "overflow leaves the shared folder in the Finish steps");

        memset(foreign, 'x', dp_9x_max() - 1);
        foreign[dp_9x_max() - 1] = '\0';
        strcpy(devicePath, foreign);
        output[0] = stepsText[0] = '\0';
        flagSteps = 0;
        CHECK(!file_state(oldWebcam), "the pre-shared owned webcam copy is retired");
        sprintf(lengthNote, "DevicePath composed (%lu characters):",
                (unsigned long)strlen(expected));
        CHECK(devicepath_write(toolDir) && devicepath_write(toolDir) &&
              dpLeftOff == (DP_ROOT_OFF | DP_OFFER_OFF) &&
              inst_eq(devicePath, foreign) && !strstr(output, "point the wizard at"),
              "neither attempt emits manual steps when both folders are left off");
        priorOutput = strlen(output);
        offer_devicepath_steps(toolDir);
        CHECK(flagSteps && inst_eq(stepsText, "\nWhat to do now\n"
                 "DevicePath limit: point the wizard at C:\\RDCUSB.\n"
                 "DevicePath limit: point the wizard at C:\\RDCUSB\\USBDRV\\98-ME.\n") &&
              inst_eq(output + priorOutput, stepsText),
              "the final steps print each omitted folder once and capture the instructions");

        output[0] = stepsText[0] = '\0';
        flagSteps = 0;
        CHECK(!file_state(oldWebcam), "the pre-shared owned webcam copy is retired");
        sprintf(lengthNote, "DevicePath composed (%lu characters):",
                (unsigned long)strlen(expected));
        CHECK(devicepath_write(toolDir) && dpLeftOff, "the first attempt still leaves folders off");
        strcpy(devicePath, withdrawn);
        CHECK(!file_state(oldWebcam), "the pre-shared owned webcam copy is retired");
        sprintf(lengthNote, "DevicePath composed (%lu characters):",
                (unsigned long)strlen(expected));
        CHECK(devicepath_write(toolDir) && !dpLeftOff && inst_eq(devicePath, expected),
              "a retry can publish both folders in order once room is freed");
        offer_devicepath_steps(toolDir);
        CHECK(!flagSteps && !stepsText[0] && !strstr(output, "point the wizard at"),
              "a successful retry leaves no stale manual steps");

        strcpy(devicePath, expected);
        offerPruned[0] = '\0';
        CHECK(devicepath_write(NULL) && inst_eq(devicePath, withdrawn) &&
              flat_remove_list(toolDir, INST_FLAT_LIST) &&
              !file_state(localInf) && inst_eq(offerPruned, "C:\\RDCUSB\\USBDRV\\98-ME") &&
              file_state(storageFile) == 1,
              "the flat uninstall withdraws and prunes the shared media, leaving Realtek to its journal");
    }
}

static void test_video_and_audio_copy(void)
{
    static const char *const paths[] = {
        "USBDRV\\video\\98-me\\rdcuvdu.inf", "USBDRV\\video\\98-me\\rdcuvdu.sys",
        "USBDRV\\video\\98-me\\rdcucam.exe",
        "USBDRV\\test\\uac1\\98-me\\rdcuuac1.inf", "USBDRV\\test\\uac1\\98-me\\rdcuuac1.sys",
        "USBDRV\\test\\uac1\\98-me\\README.TXT"
    };
    static char rows[] = "USBDRV\\98-ME\\rdcuvdu.inf\n"
                         "USBDRV\\98-ME\\rdcuuac1.inf\n";
    static char oldRows[] = "USBDRV\\98-ME\\rdcuuac1.inf\r\nEND\r\n";
    static const char oldOffer[] = "C:\\RDC\\USBDRV\\98-ME\\rdcuuac1.inf";
    static const char journal[] = "C:\\RDC\\RDCUINST.LST";
    static const char oldDevicePath[] = "C:\\INF;C:\\RDC;C:\\RDC\\USBDRV\\98-ME";
    char path[INST_PATH_CHARS], line[INST_PATH_CHARS], projected[512];
    unsigned priorWrittenCount;
    int i, copies, tier, tick, way, priorWrites;
    FX_FILE *f;
    TEXTBUF summary;

    reset(0);
    pkgFam = INST_FAM_9X;
    strcpy(root, "C:\\PKG");
    strcpy(pkgDir, "C:\\PKG\\98-me");
    memset(pkgHave, 0, sizeof(pkgHave));
    release_text("C:\\PKG\\98-me\\rdcuxhci.sys", "controller image", oldHash);
    for (i = 0; i < (int)(sizeof(paths) / sizeof(paths[0])); i++) {
        join(path, sizeof(path), root, paths[i]);
        fx_add(path, oldHash);
    }
    strcpy(devicePath, "C:\\INF");
    vidCarried = INST_VID_P_BOTH;
    fnChoice.Tick[INST_FN_VIDEO] = 1;
    vidRead = 1;
    fnServed[INST_FN_VIDEO] = 1;
    vidWay = INST_VID_KEEP;
    copies = 0;
    CHECK(package_files(capture_offer, &copies) && copies == 3 &&
          strstr(offerJournal, "USBDRV\\98-ME\\rdcucam.exe\n") &&
          !strstr(offerJournal, "rdcuuac1"),
          "the flat stage has the served webcam and viewer only");
    CHECK(inst_eng_fn_line(INST_FN_VIDEO, toolDir, line, sizeof(line)) &&
          strstr(line, "copied for the hardware wizard"),
          "a selected 9x webcam is offered to the wizard");
    CHECK(!inst_eng_fn_state(INST_FN_UAC1, &tier, &tick, &way) &&
          !inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)) &&
          !fn_9x_offer(INST_FN_UAC1) && fn_apply_image(INST_FN_UAC1, paths[3], NULL) == 0,
          "the test set has no wizard choice, plan line, or image apply route");
    fn_install_row(INST_FN_UAC1);
    CHECK(!fnBegan, "the test set has no staging transaction");
    vidWay = INST_VID_UNREAD;
    fnServed[INST_FN_VIDEO] = -1;
    copies = 0;
    CHECK(package_files(capture_offer, &copies) && copies == 3,
          "a selected webcam is copied when the service read is inconclusive");
    vidStaged = fnHad[INST_FN_VIDEO] = 1;
    fnChoice.Tick[INST_FN_VIDEO] = 0;
    copies = 0;
    CHECK(package_files(capture_offer, &copies) && copies == 0 &&
          inst_eng_fn_line(INST_FN_VIDEO, toolDir, line, sizeof(line)) &&
          inst_eq(line, "rdcuvdu: removed"),
          "an untick withdraws the earlier webcam even after an inconclusive read");

    f = fx_add("C:\\RDC\\RDCUINST.LST", oldHash);
    f->bytes = rows;
    f->size = (DWORD)strlen(rows);
    fnChoice.Tick[INST_FN_VIDEO] = 1;
    for (i = 0; i < 2; i++) {
        char nearLimit[INST_PATH_CHARS];
        int mode;
        size_t n = i ? 277 : 265;

        memset(nearLimit, 'x', n);
        nearLimit[n] = '\0';
        for (mode = 1; mode <= 2; mode++) {
            int composed = devicepath_compose(nearLimit, "C:\\LEGACY", toolDir,
                                               projected, sizeof(projected), mode);
            CHECK(composed == (DP_COMPOSED | DP_OFFER_OFF | (i ? DP_ROOT_OFF : 0)) &&
                  strlen(projected) == n + (i ? 0 : strlen(";C:\\RDC")) &&
                  inst_eqn(projected, nearLimit, n),
                  "copy and plan omit a shared folder that cannot fit, preserving the foreign list");
        }
    }
    memset(devicePath, 'x', 265);
    devicePath[265] = '\0';
    CHECK(!inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)),
          "the test set stays hidden when the shared folder will not fit");
    flagSteps = 0;
    strcpy(stepsText, "Steps from a previous pass.");
    helperRan = 1;
    CHECK(steps_9x(toolDir) == 0 && stepsText[0] == 0,
          "the helper-only path clears the earlier Finish steps");
    helperRan = 0;
    offer_devicepath_steps(toolDir);
    CHECK(flagSteps && strstr(stepsText, "C:\\RDC\\USBDRV\\98-ME") &&
          strstr(strstr(stepsText, "C:\\RDC\\USBDRV\\98-ME") + 1,
                 "C:\\RDC\\USBDRV\\98-ME") == NULL,
          "the Finish steps name the omitted shared folder once");
    CHECK(inst_starts(stepsText, "\nWhat to do now\n") &&
          strstr(stepsText + strlen("\nWhat to do now\n"), "What to do now") == NULL,
          "the first omitted offer opens the Finish steps once");

    fx_file("C:\\PKG\\USBDRV\\test\\uac1\\98-me\\rdcuuac1.sys")->state = 0;
    classOwned = 1;
    CHECK(fn_read() && fnHad[INST_FN_UAC1] && fnMissing[INST_FN_UAC1] &&
          !fnChoice.Tick[INST_FN_UAC1] && !offer_9x_selected(paths[3]) &&
          !have_disk_offer("rdcuuac1.inf", paths[3]),
          "the incomplete UAC1 test set is ineligible for either copy");
    output[0] = '\0';
    cls_print_plan();
    CHECK(strstr(output, "Class drivers:\n") && !strstr(output, "rdcuuac1"),
          "the plan has no line for the test set or its legacy withdrawal");
    summary.text[0] = '\0';
    summary_fn_choices(&summary);
    CHECK(!strstr(summary.text, "rdcuuac1"),
          "the Summary has no line for the test set or its legacy withdrawal");
    release_text(journal, oldRows, oldHash);
    release_text(oldOffer, "old", oldHash);
    vidStaged = 0;
    strcpy(devicePath, oldDevicePath);
    usbInclude = flagChanged = copiedNow = copyWorkCreated = 0;
    priorWrites = writes;
    priorWrittenCount = writtenCount;
    CHECK(fn_read() && fnHad[INST_FN_UAC1], "read the earlier flat UAC1 offer with USB off");
    cls_install();
    CHECK(file_state(oldOffer) == 1 &&
          fx_file(journal)->bytes == oldRows && inst_eq(devicePath, oldDevicePath) &&
          !flagChanged && !copyWorkCreated && !copiedNow &&
          writes == priorWrites && writtenCount == priorWrittenCount,
          "with USB off the class install leaves the flat offer, journal and DevicePath alone");

    usbInclude = flatCopyFixture = 1;
    CHECK(fn_read() && fnHad[INST_FN_UAC1] && fnMissing[INST_FN_UAC1],
          "read the incomplete UAC1 upgrade with USB on");
    CHECK(make_flat_copy() && devicepath_write(toolDir),
          "commit the flat-copy update and publish DevicePath after withdrawing the old offer");
    CHECK(!file_state(oldOffer) && local_committed(toolDir) == 1 &&
          !strstr(fx_file(journal)->bytes, "rdcuuac1") &&
          !strstr(devicePath, "C:\\RDC\\USBDRV\\98-ME"),
          "the incomplete UAC1 update removes the old offer from disk, the journal and DevicePath");
    flatCopyFixture = 0;

    release_text(journal, oldRows, oldHash);
    envNow.Minor = 90;
    CHECK(!inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)),
          "an earlier 98 SE UAC1 copy does not get a removal line on ME");
    classOwned = 1;
    CHECK(fn_read() && fnHad[INST_FN_UAC1] &&
          !inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)),
          "ME can withdraw a legacy UAC1 journal entry without showing it");
}

static void check_flat_uac1_install(int minor, const char *folder,
                                   const char *journal, int usb)
{
    char oldRows[256], oldOffer[INST_PATH_CHARS], oldDevicePath[256];
    char rel[INST_PATH_CHARS], line[400];
    int row, tier, tick, way;

    reset(0);
    envNow.Minor = minor;
    classOwned = flatCopyFixture = 1;
    copyWorkCreated = 0;
    usbInclude = usb;
    pkgFam = INST_FAM_9X;
    strcpy(root, "C:\\PKG");
    strcpy(pkgDir, "C:\\PKG\\98-me");
    memset(pkgHave, 0, sizeof(pkgHave));
    join(rel, sizeof(rel), folder, "rdcuuac1.inf");
    join(oldOffer, sizeof(oldOffer), toolDir, rel);
    sprintf(oldRows, "%s\r\nEND\r\n", rel);
    sprintf(oldDevicePath, "C:\\INF;C:\\RDC;C:\\RDC\\%s", folder);
    strcpy(devicePath, oldDevicePath);
    release_text("C:\\PKG\\98-me\\rdcuxhci.sys", "controller image", oldHash);
    release_text(journal, oldRows, oldHash);
    release_text(oldOffer, "old", oldHash);

    CHECK(fn_read() && fnHad[INST_FN_UAC1], "read the earlier UAC1 offer");
    for (row = 0; row < INST_FN_COUNT; row++) {
        CHECK(!fnChoice.Tick[row] && fnHad[row] == (row == INST_FN_UAC1),
              "the legacy UAC1 offer is the only function-driver work");
    }
    CHECK(!inst_eng_fn_state(INST_FN_UAC1, &tier, &tick, &way) &&
          !inst_eng_fn_line(INST_FN_UAC1, toolDir, line, sizeof(line)),
          "the withdrawal has no choice or plan line");

    CHECK_EQ(fn_changes(), usb, "the withdrawal counts as work with USB selected");
    CHECK_EQ(run_install_9x_copy(0), INST_EXIT_DONE, "run the 9x install copy branch");
    if (usb) {
        FX_FILE *committed = fx_file("C:\\RDC\\RDCUINST.LST");

        CHECK(file_state(oldOffer) == 0 &&
              file_state("C:\\RDC\\RDCUINST.OLD") == 0 &&
              local_committed(toolDir) == 1 && committed != NULL &&
              !strstr(committed->bytes, "rdcuuac1") &&
              inst_eq(devicePath, "C:\\INF;C:\\RDC"),
              "the run withdraws the INF and its journal and DevicePath entries");
    } else {
        CHECK(file_state(oldOffer) == 1 && fx_file(journal)->bytes == oldRows &&
              inst_eq(devicePath, oldDevicePath) && !copyWorkCreated,
              "with USB off the run leaves the INF, journal and DevicePath alone");
    }
}

static void test_flat_uac1_only(void)
{
    static const char *const folders[] = { "USBDRV\\98-ME", "USBDRV\\test\\uac1\\98-me" };
    static const char *const journals[] = { "C:\\RDC\\RDCUINST.LST", "C:\\RDC\\RDCUINST.OLD" };
    int minor, i, j, usb;

    for (minor = 10; minor <= 90; minor += 80) {
        for (i = 0; i < (int)(sizeof(folders) / sizeof(folders[0])); i++) {
            for (j = 0; j < (int)(sizeof(journals) / sizeof(journals[0])); j++) {
                for (usb = 0; usb < 2; usb++) {
                    check_flat_uac1_install(minor, folders[i], journals[j], usb);
                }
            }
        }
    }
}

static void test_audio_midi_flat_upgrade(void)
{
    static const char audio[] = "USBDRV\\98-ME\\rdcuaud.inf";
    static const char midi[] = "USBDRV\\98-ME\\rdcumidi.inf";
    static const char test[] = "USBDRV\\98-ME\\rdcuuac1.inf";
    static char raw[] = "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    char prior[200], path[INST_PATH_CHARS], line[400], err[160];
    char *args[] = { "setup", "/nodrv:rdcumidi" };
    char *selectArgs[] = { "setup", "/drv:rdcuaud" };
    int earlier, enabled, tier, tick, way;

    for (earlier = 0; earlier < 4; earlier++) {
        for (enabled = 0; enabled < 2; enabled++) {
            reset(0);
            classOwned = flatCopyFixture = 1;
            strcpy(root, "C:\\PKG");
            strcpy(pkgDir, "C:\\PKG\\98-me");
            release_text("C:\\PKG\\98-me\\rdcuxhci.sys", raw, oldHash);
            release_text("C:\\PKG\\USBDRV\\audio\\98-me\\rdcuaud.inf", raw, newHash);
            release_text("C:\\PKG\\USBDRV\\audio\\98-me\\rdcuaud.sys", raw, newHash);
            release_source("C:\\PKG\\USBDRV\\midi\\98-me", INST_FN_MIDI);
            if (earlier & 1) {
                join(path, sizeof(path), toolDir, audio);
                release_text(path, raw, oldHash);
            }
            if (earlier & 2) {
                join(path, sizeof(path), toolDir, midi);
                release_text(path, raw, oldHash);
            }
            join(path, sizeof(path), toolDir, test);
            release_text(path, raw, oldHash);
            sprintf(prior, "%s%s%s%s%s\r\nEND\r\n",
                    earlier & 1 ? audio : "", earlier & 1 ? "\r\n" : "",
                    earlier & 2 ? midi : "", earlier & 2 ? "\r\n" : "", test);
            release_text("C:\\RDC\\RDCUINST.LST", prior, oldHash);

            CHECK(inst_parse_args(2, enabled ? selectArgs : args, &opts, err, sizeof(err)) == 0 &&
                  fn_read() && fnHad[INST_FN_AUDIO] == ((earlier & 1) != 0) &&
                  fnHad[INST_FN_MIDI] == ((earlier & 2) != 0) && fnHad[INST_FN_UAC1],
                  "9x reads each prior flat offer independently");
            CHECK(inst_eng_fn_state(INST_FN_AUDIO, &tier, &tick, &way) &&
                  tick == enabled && fnChoice.Tick[INST_FN_MIDI] == enabled &&
                  !fnChoice.Tick[INST_FN_UAC1] &&
                  !inst_eng_fn_state(INST_FN_MIDI, &tier, &tick, &way) &&
                  !inst_eng_fn_line(INST_FN_MIDI, NULL, line, sizeof(line)),
                  "9x presents one choice that selects or clears both halves");
            CHECK(make_flat_copy(), "commit the flat copy for the paired choice");
            join(path, sizeof(path), toolDir, audio);
            CHECK(file_state(path) == enabled, "Audio follows the combined selection");
            join(path, sizeof(path), toolDir, midi);
            CHECK(file_state(path) == enabled, "MIDI follows the combined selection");
            join(path, sizeof(path), toolDir, test);
            CHECK(!file_state(path), "the flat update withdraws the old test offer");
        }
    }
}

static void test_copy_all(void)
{
    static const struct {
        unsigned int systems;
        const char *kind;
        const char *name;
    } expected[] = {
        { 7, "uas", "rdcuas.inf" }, { 7, "uas", "rdcuas.sys" },
        { 3, "uas", "rdcuasio.inf" }, { 3, "uas", "rdcuasio.pdr" },
        { 1, "floppy", "rdcuflp9.inf" }, { 2, "floppy", "rdcuflpm.inf" },
        { 4, "floppy", "rdcuflpn.inf" }, { 2, "ptp", "rdcuptpm.inf" },
        { 1, "printer", "rdcuprn.inf" }, { 1, "printer", "rdcuprn.sys" },
        { 1, "printer", "rdcuprmn.dll" }, { 2, "printer", "rdcuprnm.inf" },
        /* Leftover game pad files are copied nowhere (design record 0288). */
        { 0, "gamepad", "rdcupad9.inf" }, { 0, "gamepad", "rdcupadx.inf" },
        { 0, "gamepad", "rdcupad.sys" }, { 7, "midi", "rdcumidi.inf" },
        { 7, "midi", "rdcumidi.sys" }, { 7, "serial", "rdcuser.sys" },
        { 3, "serial", "rdcuser9.inf" }, { 3, "serial", "rdcusrpd.vxd" },
        { 4, "serial", "rdcuser2.inf" }, { 4, "serial", "rdcuserc.inf" },
        { 7, "audio", "rdcuaud.inf" }, { 7, "audio", "rdcuaud.sys" },
        { 7, "video", "rdcuvdu.inf" }, { 7, "video", "rdcuvdu.sys" },
        { 7, "video", "rdcucam.exe" }, { 4, "cdc", "rdcucdc.inf" },
        { 4, "network", "rdcurnds.inf" }, { 0, "cdc", "rdcucdcm.inf" },
        { 3, "storage", "rdcurtsm.inf" }, { 3, "storage", "rdcumsc.sys" },
        { 3, "bot", "rdcumsc.inf" }, { 3, "bot", "rdcumsc.sys" },
        { 3, "bot", "rdcumsio.inf" }, { 3, "bot", "rdcumsio.pdr" },
        { 1, "test\\uac1", "rdcuuac1.inf" },
        { 1, "test\\uac1", "rdcuuac1.sys" },
        { 1, "test\\uac1", "README.TXT" }
    };
    static char raw[] = "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    char source[INST_PATH_CHARS], dest[INST_PATH_CHARS], rel[INST_PATH_CHARS];
    char list[300];
    const char *family;
    const char *packageRel;
    int os, i, round;

    for (os = 0; os < 3; os++) {
        reset(os == 2);
        envNow.Major = os == 2 ? 5 : 4;
        envNow.Minor = os == 2 ? 1 : os == 1 ? 90 : 10;
        pkgFam = os == 2 ? INST_FAM_NT86 : INST_FAM_9X;
        family = os == 2 ? "nt-x86" : "98-me";
        strcpy(root, "C:\\PKG");
        join(pkgDir, sizeof(pkgDir), root, family);
        usbInclude = fnReady = nusbHaveDriver = 1;
        memset(&fnChoice, 0, sizeof(fnChoice));
        release_text("C:\\PKG\\98-me\\rdcuxhci.sys", raw, oldHash);
        for (i = 0; i < (int)(sizeof(expected) / sizeof(expected[0])); i++) {
            sprintf(rel, "USBDRV\\%s\\%s\\%s", expected[i].kind, family,
                    expected[i].name);
            packageRel = inst_pkg_rel(pkgFam, expected[i].name);
            if (inst_eq(expected[i].kind, "storage") ||
                inst_eq(expected[i].kind, "test\\uac1")) {
                packageRel = rel;
            }
            if (packageRel != NULL) {
                pkg_join(source, sizeof(source), packageRel);
                release_text(source, raw, serial_inf_name(source) ?
                             FN_SERIAL_INF_PREVIOUS_SHA256 : oldHash);
            }
        }
        flatCopyFixture = 1;
        CHECK(have_disk_copy(), "copy all offers with every checkbox clear");
        CHECK(!file_state("C:\\RDC\\USBDRV\\98-ME\\rdcumidi.inf") &&
              !file_state("C:\\RDC\\RDCUINST.LST"),
              "manual copy creates no staging");
        for (round = 0; round < 2; round++) {
            for (i = 0; i < (int)(sizeof(expected) / sizeof(expected[0])); i++) {
                int applicable = (expected[i].systems & (1U << os)) != 0;
                sprintf(rel, "USBDRV\\%s\\%s\\%s", expected[i].kind, family,
                        expected[i].name);
                join(dest, sizeof(dest), toolDir, rel);
                if (round == 0 && applicable) {
                    DWORD size;
                    char *bytes = read_file(dest, &size);
                    CHECK(bytes && size == strlen(raw) && memcmp(bytes, raw, size) == 0 &&
                          flat_listed(toolDir, "RDCUHD.LST", rel),
                          "applicable Have Disk file retains package bytes and is journaled");
                    free(bytes);
                } else {
                    CHECK(!file_state(dest), "inapplicable or uninstalled media is absent");
                }
            }
            if (round != 0) break;
            if (!envNow.Nt) {
                inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 1);
                leftChosen = 1;
                leftHow = LEFT_O_REMOVE;
                leftPlan.Count = 1;
                leftPlan.Item[0].Kind = LEFT_DEVPATH;
                strcpy(leftPlan.Item[0].Path, "C:\\XHCI98");
                CHECK(devicepath_compose("C:\\INF;C:\\XHCI98", "C:\\OLD",
                          toolDir, list, sizeof(list), 2) &&
                      inst_eq(list, "C:\\INF;C:\\RDC\\USBDRV\\98-ME;C:\\RDC"),
                      "xHCI98 upgrade projection retires its owned DevicePath entry");
                leftChosen = 0;
                CHECK(make_flat_copy() && devicepath_compose("C:\\INF", "C:\\OLD",
                      toolDir, list, sizeof(list), 1) &&
                      inst_eq(list, "C:\\INF;C:\\RDC\\USBDRV\\98-ME;C:\\RDC") &&
                      flat_listed(toolDir, INST_FLAT_LIST, "USBDRV\\98-ME\\rdcumidi.inf") &&
                      !flat_listed(toolDir, INST_FLAT_LIST, "USBDRV\\midi\\98-me\\rdcumidi.inf") &&
                      file_state("C:\\RDC\\USBDRV\\98-ME\\rdcuaud.inf") &&
                      !file_state("C:\\RDC\\USBDRV\\98-ME\\rdcuuac1.inf"),
                      "both halves stage in the flat journal and the test set stays private");
                inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 0);
                CHECK(devicepath_compose(list, "C:\\OLD", toolDir,
                                         list, sizeof(list), 2) &&
                      inst_eq(list, "C:\\INF;C:\\RDC"),
                      "unticking withdraws the shared DevicePath entry");
                CHECK(make_flat_copy() &&
                      !file_state("C:\\RDC\\USBDRV\\98-ME\\rdcumidi.inf") &&
                      !file_state("C:\\RDC\\USBDRV\\98-ME\\rdcuaud.inf") &&
                      have_disk_copy() &&
                      file_state("C:\\RDC\\USBDRV\\midi\\98-me\\rdcumidi.inf"),
                      "unticking keeps the independent Have Disk copy");
            }
            if (envNow.Nt) {
                const int row = INST_FN_FLOPPY_NT;
                fnChoice.Tick[row] = 1;
                clsBase[row] = INST_CLS_STAGE;
                clsWay[row] = INST_CLS_STAGE;
                fn_install_row(row);
                CHECK(fnBegan && inst_eq(startedSource, "C:\\PKG\\nt-x86\\rdcuflpn.inf") &&
                      !fnChoice.Tick[INST_FN_AUDIO] && !fnChoice.Tick[INST_FN_UAS],
                      "XP starts only the ticked row's staging transaction");
            }
            CHECK(have_disk_remove(toolDir) &&
                  !file_state("C:\\RDC\\RDCUHD.LST"),
                  "uninstall removes journaled Have Disk media and retires its journal");
        }
        flatCopyFixture = 0;
    }
}

static void test_have_disk_recovery(void)
{
    static const char rel[] = "USBDRV\\midi\\nt-x86\\rdcumidi.inf";
    static const char source[] = "C:\\PKG\\USBDRV\\midi\\nt-x86\\rdcumidi.inf";
    static const char dest[] = "C:\\RDC\\USBDRV\\midi\\nt-x86\\rdcumidi.inf";
    static const char pnf[] = "C:\\RDC\\USBDRV\\midi\\nt-x86\\rdcumidi.PNF";
    static const char journal[] = "C:\\RDC\\RDCUHD.LST";
    static const char retired[] = "C:\\RDC\\RDCUHD.OLD";
    static const char work[] = "C:\\RDC\\RDCUHD.NEW";
    static const char corrupt[] = "C:\\RDC\\OUTSIDE.INF";
    static const char oldName[] = "USBDRV\\retired\\nt-x86\\retired.inf";
    static const char oldFile[] = "C:\\RDC\\USBDRV\\retired\\nt-x86\\retired.inf";
    char workFile[INST_PATH_CHARS], workList[INST_PATH_CHARS];
    char rows[600], oldRows[200], actual[65];

    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    envNow.Arch = INST_ARCH_X86;
    pkgFam = INST_FAM_NT86;
    strcpy(root, "C:\\PKG");
    strcpy(pkgDir, "C:\\PKG\\nt-x86");
    flatCopyFixture = 1;
    release_text(source, "original package bytes", oldHash);
    release_text(dest, "same bytes without ownership", newHash);
    CHECK(!have_disk_copy() && other_hash(dest, actual) == 1 &&
          inst_eq(actual, newHash) && !file_state(journal),
          "a foreign destination cannot be overwritten or adopted");
    release_text(dest, "original package bytes", oldHash);
    CHECK(!have_disk_copy() && !file_state(journal),
          "matching package bytes alone do not establish ownership");
    fx_delete(dest);
    CHECK(have_disk_copy() && flat_listed(toolDir, "RDCUHD.LST", rel),
          "publication writes the copy journal");
    sprintf(oldRows, "%s|%s\r\nEND\r\n", oldName, oldHash);
    release_text(retired, oldRows, newHash);
    release_text(oldFile, "retired bytes", oldHash);
    CHECK(have_disk_copy() && !file_state(retired) && !file_state(oldFile),
          "the cache never bypasses a retiring journal");

    release_text(dest, "replacement by another installer", newHash);
    release_text(pnf, "an incidental cached INF", oldHash);
    CHECK(!have_disk_copy() && other_hash(dest, actual) == 1 &&
          inst_eq(actual, newHash), "a recorded name cannot authorize overwriting changed bytes");
    CHECK(have_disk_remove(toolDir) && !file_state(journal) &&
          file_state(dest) == 1 && file_state(pnf) == 1,
          "uninstall keeps a changed file and its incidental PNF");

    sprintf(rows, "bad.inf|%s\r\nUSBDRV\\..\\nt-x86\\OUTSIDE.INF|%s\r\n"
            "%s|%s\r\nEND\r\n", oldHash, oldHash, rel, oldHash);
    release_text(corrupt, "outside the manual layout", oldHash);
    fx_add(work, oldHash);
    join(workList, sizeof(workList), work, "RDCUHD.LST");
    join(workFile, sizeof(workFile), work, rel);
    release_text(workList, rows, newHash);
    release_text(workFile, "original package bytes", oldHash);
    release_text(dest, "identical bytes placed while the work file stayed", oldHash);
    CHECK(have_disk_remove(toolDir) && file_state(dest) == 1 &&
          !file_state(workFile) && !file_state(workList) && file_state(corrupt) == 1,
          "rollback preserves a destination when its staged source never moved");

    release_text(workList, rows, newHash);
    CHECK(have_disk_remove(toolDir) && !file_state(dest) && !file_state(workList) &&
          file_state(corrupt) == 1 && file_state(pnf) == 1,
          "rollback removes a published matching file and ignores malformed entries");

    CHECK(have_disk_rel("unmapped.sys", "unmapped.sys") == NULL,
          "an unknown flat source has no manual destination");
    envNow.Major = 6;
    envNow.Minor = 1;
    CHECK(have_disk_offer("rdcuas.inf", "USBDRV\\uas\\nt-x86\\rdcuas.inf"),
          "Windows 7 has applicable manual UAS media");
    envNow.Minor = 2;
    CHECK(!have_disk_offer("rdcuas.inf", "USBDRV\\uas\\nt-x86\\rdcuas.inf"),
          "Windows 8 keeps its inbox UAS driver");
    envNow.Major = 10;
    envNow.Minor = 0;
    CHECK(!have_disk_offer("rdcuas.inf", "USBDRV\\uas\\nt-x86\\rdcuas.inf"),
          "Windows 10 and 11 keep their inbox UAS driver");
}

/* Issue 0133: the serial INF of a release before 0.2.0.0 is replaced. */
static void test_have_disk_serial_older(void)
{
    static const char rel[] = "USBDRV\\serial\\98-me\\rdcuser9.inf";
    static const char source[] = "C:\\PKG\\USBDRV\\serial\\98-me\\rdcuser9.inf";
    static const char dest[] = "C:\\RDC\\USBDRV\\serial\\98-me\\rdcuser9.inf";
    static const char older[] =
        "b86b4cd003751bfdf4b225e4ca1305377a0468817cff7f54f96174bfaca386d6";
    char rows[200], actual[65];
    int listed;

    for (listed = 2; listed >= 0; listed--) {
        reset(0);
        pkgFam = INST_FAM_9X;
        strcpy(root, "C:\\PKG");
        strcpy(pkgDir, "C:\\PKG\\98-me");
        flatCopyFixture = 1;
        release_text(source, "the new INF", FN_SERIAL_INF_SHA256);
        release_text(dest, "the older INF", older);
        if (listed == 2) {
            sprintf(rows, "%s|%s\r\nEND\r\n", rel, older);
            release_text("C:\\RDC\\RDCUHD.LST", rows, newHash);
        } else if (listed == 0) {
            release_text(dest, "a file of the user's", newHash);
        }
        CHECK(have_disk_copy() == (listed != 0) && other_hash(dest, actual) == 1 &&
              inst_eq(actual, listed ? FN_SERIAL_INF_SHA256 : newHash),
              listed == 2 ? "an update replaces release 0.1.9.0's serial INF" :
              listed == 1 ? "an INF that a failed update left is replaced" :
                            "a serial INF of no release stays and stops the copy");
        flatCopyFixture = 0;
    }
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
    char key[INST_PATH_CHARS], value[FN_RECORD_CHARS], hash[65];
    LONG status;
    const char *operation;

    reset(1);
    txFixture = 1;
    installDirStatus = ERROR_SUCCESS;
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
    CHECK(fn_write(saved.Row, "OldHash", oldHash) &&
          fn_value_tx(saved.Row, "undo", "OldHash", hash, sizeof(hash)) == 1 &&
          strlen(hash) == 64 && inst_eq(hash, oldHash),
          "round-trip a journaled OldHash with all 64 digits and its NUL");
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
        flat_join(staged, sizeof(staged), copy.Dir, rel);
        CHECK(copy_one(rel, &copy) && shortToolCalls == 1 &&
              other_hash(staged, found) == 1 && inst_eq(found, expected),
              cases[i].Folder);
        CHECK((strstr(output, "copying INF as is") != NULL) ==
              (cases[i].Expected == NULL), "log only a plain-copy fallback");
        fclose(copy.List);
        remove("src9x-short.lst");
    }
}

static void test_uas_manual_steps(void)
{
    static const int actions[] = { INST_ACT_INSTALL, INST_ACT_UPDATE, INST_ACT_CURRENT };
    static const char rel[] = "USBDRV\\uas\\98-me\\rdcuas.inf";
    static char journal[] = "USBDRV\\98-ME\\rdcuas.inf\r\nEND\r\n";
    static const struct {
        const char *Dir;
        int HasInf;
    } paths[] = {
        { "C:\\RDCUSB", 1 },
        { "D:\\Program Files\\RDC USB", 0 },
        { "D:\\PROGRA~1\\RDCUSB~1", 1 }
    };
    static const char extracted[] = "use the 98-ME folder\n  of the extracted download.";
    char folder[INST_PATH_CHARS];
    char list[INST_PATH_CHARS], inf[INST_PATH_CHARS], prompt[INST_PATH_CHARS];
    DEVREC *d = &devs[0];
    unsigned i, k;

    for (k = 0; k < sizeof(paths) / sizeof(paths[0]); k++) {
        for (i = 0; i < sizeof(actions) / sizeof(actions[0]); i++) {
            reset(0);
            envNow.Minor = 10;
            pkgFam = INST_FAM_9X;
            strcpy(toolDir, paths[k].Dir);
            strcpy(srcDir, toolDir);
            strcpy(infRel[INST_INF_UAS], "rdcuas.inf");
            flat_join(inf, sizeof(inf), srcDir, rel);
            if (paths[k].HasInf) {
                fx_add(inf, oldHash);
            }
            join(folder, sizeof(folder), srcDir, "USBDRV\\98-ME");
            join(list, sizeof(list), srcDir, INST_FLAT_LIST);
            release_text(list, journal, oldHash);
            memset(devicePath, 'x', 265);
            devicePath[265] = '\0';
            CHECK(!fn_9x_offer_fits(toolDir, rel), "crowded 98 SE DevicePath omits UAS");
            usbInclude = uasInclude = fnChoice.Tick[INST_FN_UAS] = 1;
            devCount = d->Present = 1;
            d->Inf = INST_INF_UAS;
            d->Action = actions[i];
            opts.Force = actions[i] == INST_ACT_CURRENT;
            strcpy(d->Id, "USB\\VID_1234&PID_5678\\UAS");
            strcpy(d->Desc, "UAS test disk");

            /* Feed Finish the same per-device failure record as helper_install. */
            helperRan = 1;
            stepsCount = 0;
            steps_add(d, inst_di_verdict_text(INST_DI_V_FAILED));
            CHECK(steps_9x(srcDir) == 1 &&
                  strstr(stepsText, "The helper could not install it:") != NULL,
                  "98 SE writes manual instructions after the UAS helper fails");

            sprintf(prompt, "For a manual driver search other than UAS, use:  %s\n", srcDir);
            CHECK(strstr(stepsText, prompt) != NULL, "the root path applies to other drivers");
            CHECK((strstr(stepsText, extracted) != NULL) == !paths[k].HasInf,
                  "use the extracted download only when the local UAS INF is missing");

            if (actions[i] == INST_ACT_INSTALL) {
                sprintf(prompt, "\"Specify a location\", type %s\n", folder);
                CHECK(strstr(stepsText, prompt) != NULL, "UAS Specify a location names its INF folder");
            } else {
                sprintf(prompt, "Have Disk, type %s, OK.\n", folder);
                CHECK(strstr(stepsText, prompt) != NULL, "UAS Have Disk names its INF folder");
            }
            if (actions[i] != INST_ACT_CURRENT) {
                sprintf(prompt, "type %s\n     under \"Copy files from\"", folder);
                CHECK(strstr(stepsText, prompt) != NULL, "UAS Copy files from names its INF folder");
            }
        }
    }
    stepsCount = 0;
}


static void test_offer_current(void)
{
    static char data[] = "fixture";
    static char original[] = "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    static const char rel[] = "USBDRV\\serial\\98-me\\rdcuser9.inf";
    static const char sysRel[] = "USBDRV\\serial\\98-me\\rdcuser.sys";
    static const char floppy[] = "USBDRV\\floppy\\98-me\\rdcuflp9.inf";
    static const char binding[] = "Retro Driver Consortiumrdcuflp9.inf";
    static const char other[] = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuflp9.inf";
    static char floppyInf[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
                             "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    char src[INST_PATH_CHARS], dst[INST_PATH_CHARS], sys[INST_PATH_CHARS];
    char floppySrc[INST_PATH_CHARS], floppyDst[INST_PATH_CHARS];

    refresh_reset(0);
    envNow.Minor = 10;
    pkgFam = INST_FAM_9X;
    strcpy(root, "C:\\PKG");
    strcpy(pkgDir, "C:\\PKG\\98-me");
    fnChoice.Tick[INST_FN_SERIAL] = 1;
    release_text("C:\\PKG\\98-me\\rdcuxhci.sys", data, oldHash);
    join(src, sizeof(src), root, rel);
    flat_join(dst, sizeof(dst), toolDir, rel);
    release_text(src, original, oldHash);
    join(sys, sizeof(sys), root, sysRel);
    release_text(sys, data, oldHash);
    fnChoice.Tick[0] = 1;
    join(floppySrc, sizeof(floppySrc), root, floppy);
    flat_join(floppyDst, sizeof(floppyDst), toolDir, floppy);
    release_text(floppySrc, floppyInf, oldHash);

    flatCopyFixture = 1;
    copyWorkCreated = copiedNow = 0;
    if (!make_flat_copy()) {
        CHECK(0, "create the staged flat-copy fixture and journal");
        flatCopyFixture = 0;
        refresh_end();
        return;
    }
    CHECK(copyWorkCreated && copiedNow &&
          !same_file(src, dst) && flat_listed(srcDir, INST_FLAT_LIST, "USBDRV\\98-ME\\rdcuser9.inf"),
          "Setup commits the projected serial INF and journal");
    CHECK(fn_apply_image(INST_FN_SERIAL, dst, NULL) == 0 && !flagFailed && !queue9x,
          "first 9x run accepts the INF it just projected");

    flagChanged = flagFailed = copiedNow = copyWorkCreated = 0;
    srcDir[0] = '\0';
    CHECK(make_flat_copy() && !copyWorkCreated && !copiedNow &&
          strstr(output, "is up to date") != NULL,
          "the later run reuses the committed copy");
    CHECK(fn_apply_image(INST_FN_SERIAL, dst, NULL) == 0 && !flagFailed && !queue9x,
          "later 9x run applies from the reused projected INF");
    CHECK(same_file3(floppySrc, floppyDst) == 0 &&
          flat_listed(srcDir, INST_FLAT_LIST, "USBDRV\\98-ME\\rdcuflp9.inf"),
          "the reused floppy offer has a projected INF and journal entry");
    refresh_dev(1, binding, 1);
    release_text(other, floppyInf, oldHash);
    refreshCache = other;
    inf_only_refresh_9x(0, floppyDst);
    CHECK(refreshCalls == 2 && !flagSteps && !refreshPending[1][0] &&
          same_file(other, floppyDst),
          "later 9x run refreshes the bound INF from the reused projected copy");
    refresh_end();

    flatCopyFixture = 0;
    release_text(dst, original, oldHash);
    CHECK(!make_flat_copy() && copyWorkCreated && !copiedNow,
          "an unprojected installed offer starts a new copy");
    copyWorkCreated = 0;
    fnChoice.Tick[INST_FN_SERIAL] = 0;
    CHECK(!make_flat_copy() && copyWorkCreated && !copiedNow,
          "unticking the offer invalidates the tag and starts a new copy");
}

#include "test_inst_net_args.h"

static void test_net_switch_without_package(void)
{
    INST_TBNET plan;
    int nt;

    for (nt = 0; nt <= 1; nt++) {
        package_fixture(nt ? "nt-x86" : "98-me", nt, INST_ARCH_X86, NULL);
        if (nt) {
            osv.dwMajorVersion = envNow.Major = 5;
            osv.dwMinorVersion = envNow.Minor = 0;
        } else {
            osv.dwBuildNumber = 2222;
        }
        opts.NoTbNet = 1;
        CHECK(check_package() && !haveNet, "/notbnet accepts a package without networking");
        inst_tbnet_decide(INST_TBNET_WIRED, haveNet, 0, 0, -1, 0, 0, &plan);
        CHECK(!plan.Enabled && !plan.Write, "no networking package means no setting write");
        opts.NoTbNet = 0;
        opts.Thunderbolt = opts.TbNet = 1;
        CHECK(!check_package() && strstr(output,
              "/tbnet: this package has no Thunderbolt networking driver for this system."),
              "/tbnet refuses absent networking media with the approved message");
    }
}

static void test_net_set_refusal(void)
{
    static const struct {
        DWORD platform, major, minor;
        const char *message;
    } cases[] = {
        { VER_PLATFORM_WIN32_WINDOWS, 4, 0, "/set RdcUsbCmNet: use /tbnet or /notbnet" },
        { VER_PLATFORM_WIN32_NT, 3, 10, "/set RdcUsbCmNet: use /tbnet or /notbnet" },
        { VER_PLATFORM_WIN32_NT, 4, 0, "/set RdcUsbCmNet: use /tbnet or /notbnet" },
        { VER_PLATFORM_WIN32_WINDOWS, 4, 10, "/set RdcUsbCmNet: use /tbnet or /notbnet" },
        { VER_PLATFORM_WIN32_NT, 5, 0, "/set RdcUsbCmNet: use /tbnet or /notbnet" }
    };
    char *joined[] = { "setup", "/set", "RdcUsbCmNet=1" };
    char *split[] = { "setup", "/set", "rdcusbcmnet", "0" };
    char err[160];
    unsigned i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        osv.dwPlatformId = cases[i].platform;
        osv.dwMajorVersion = cases[i].major;
        osv.dwMinorVersion = cases[i].minor;
        CHECK(inst_eng_parse(3, joined, err, sizeof(err)) &&
              strcmp(err, cases[i].message) == 0, "network setting refusal matches the route");
        CHECK(inst_eng_parse(4, split, err, sizeof(err)) &&
              strcmp(err, cases[i].message) == 0, "split network setting has the same refusal");
    }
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
    opts.List = 0;
    run_guard_give();
    instWindow = 1;
    instUnattended = 0;
    envNow.Minor = 51;
    CHECK(wwdm_gate(WWDM_SYS_NT3) < 0 && ntwWindow.Active && ntwCalls == 1 &&
          !runGuard, "NT 3.51 begin dispatches to a held read");
    envNow.Minor = 0;
    opts.Uninstall = 1;
    CHECK(wwdm_gate(WWDM_SYS_NT4) < 0 && ntwWindow.Run.Uninstall &&
          ntwCalls == 1 && !runGuard, "NT 4.0 uninstall begin holds its route");
    instUnattended = 1;
    CHECK(wwdm_gate(WWDM_SYS_NT4) == 0 && ntwCalls == 2 &&
          runGuard, "unattended NT 4.0 begin keeps the one-shot return");
    run_guard_give();
    instUnattended = 0;
    envNow.Minor = 50;
    /* NT 3.1 and 3.5 take the held read too since the early dialog host (record 0232, route 3) */
    memset(&ntwWindow, 0, sizeof(ntwWindow));
    instWindow = 1;
    CHECK(wwdm_gate(WWDM_SYS_NT3) < 0 && ntwWindow.Active && ntwCalls == 2 &&
          !runGuard, "NT 3.5 begin dispatches to a held read");
    run_guard_give();
    instWindow = 0;
    CHECK(wwdm_gate(WWDM_SYS_NT3) == 0 && ntwCalls == 3,
          "NT 3.5 without the window keeps the one-shot begin route");
    run_guard_give();
    memset(&ntwWindow, 0, sizeof(ntwWindow));
    instWindow = 0;
}

static void test_nt_network_switches(void)
{
    reset(1);
    envNow.Minor = 51;
    instWindow = 1;
    instUnattended = 0;
    opts.TbNet = opts.Force = 1;
    CHECK(wwdm_gate(WWDM_SYS_NT3) < 0 && ntwWindow.Run.TbNet && ntwWindow.Run.Force &&
          ntwWindow.Run.NoThunderbolt, "/tbnet alone cannot select a fresh CM on NT");
    memset(&ntwWindow, 0, sizeof(ntwWindow));
    opts.Thunderbolt = 1;
    CHECK(wwdm_gate(WWDM_SYS_NT3) < 0 && ntwWindow.Run.TbNet &&
          !ntwWindow.Run.NoThunderbolt, "/thunderbolt lets the NT plan select the CM");
    memset(&ntwWindow, 0, sizeof(ntwWindow));
    instWindow = 0;
}

static void test_w95_pfw_mailbox(void)
{
    flagFailed = flagSteps = flagRestart = 0;
    memset(&w95PfwFacts, 0, sizeof(w95PfwFacts));
    w95PfwFacts.Dest = INST_VF_FILE;
    w95PfwFacts.Entry = INST_VE_ABSENT;
    w95PfwRegistered = 1;
    CHECK_EQ(w95_pfw_run(INST_VSD_SELECTED, 1, 0), INST_EXIT_FAILED,
             "an older registered VxD without the queued upgrade blocks networking");

    flagFailed = 0;
    flagRestart = 1;
    w95PfwFacts.Entry = INST_VE_EXACT;
    w95PfwFacts.Tmp = INST_VF_PENDING;
    w95PfwFacts.PkgIsPending = 1;
    CHECK_EQ(w95_pfw_run(INST_VSD_SELECTED, 1, 0), INST_EXIT_RESTART,
             "a registered old VxD with the package upgrade queued allows networking");

    flagRestart = 0;
    w95PfwFacts.Entry = INST_VE_ABSENT;
    w95PfwFacts.Tmp = INST_VF_ABSENT;
    w95PfwFacts.PkgIsPending = 0;
    w95PfwFacts.PkgIsFile = 1;
    CHECK_EQ(w95_pfw_run(INST_VSD_SELECTED, 1, 0), INST_EXIT_DONE,
             "the registered package VxD already in SYSTEM allows networking");
    w95PfwRegistered = 0;
    CHECK_EQ(w95_pfw_run(INST_VSD_SELECTED, 1, 0), INST_EXIT_FAILED,
             "the package VxD without static registration blocks networking");
}

static void test_w95_window(void)
{
    enum {
        INSTALL, UNINSTALL, READ_REFUSAL, PLAN_REFUSAL, CANCEL_READ,
        ASK_REFUSAL, NO_WORK, CLOSE_SUMMARY
    };
    char answer[16];
    int mode;

    memset(&opts, 0, sizeof(opts));
    instWindow = 1;
    w95Route = 0;
    CHECK(!inst_eng_w95_window(), "window predicate requires the 95 route");
    opts.Takeover = 1;
    CHECK(w95_begin() == INST_EXIT_REFUSED && !inst_eng_w95_window() &&
          !runGuard, "Windows 95 window still refuses unsupported switches");
    opts.Takeover = 0;
    for (mode = INSTALL; mode <= CLOSE_SUMMARY; mode++) {
        w95Route = 0;
        opts.Uninstall = mode == UNINSTALL;
        w95ReadCode = mode == READ_REFUSAL ? INST_EXIT_REFUSED : -1;
        w95PlanCode = mode == PLAN_REFUSAL ? INST_EXIT_REFUSED :
                      mode == NO_WORK ? INST_EXIT_DONE : -1;
        w95StopRead = mode == CANCEL_READ;
        CHECK(w95_begin() < 0 && inst_eng_w95_window() && w95Ops.Window &&
              !runGuard, "Windows 95 window begin hands off to the read job");
        if (mode == READ_REFUSAL || mode == CANCEL_READ) {
            CHECK(inst_eng_read() == INST_EXIT_REFUSED && !runGuard,
                  "read refusal or Cancel during read releases the guard");
        } else {
            CHECK(inst_eng_read() < 0 && runGuard,
                  "Windows 95 read holds the guard for Summary");
            CHECK(inst_eng_plan() == w95PlanCode &&
                  !!runGuard == (w95PlanCode < 0),
                  "terminal plans release the guard; a held plan keeps it");
            if (mode == INSTALL) {
                tbChoice = w95AudioChoice = 0;
                netChoice = 1;
                CHECK(w95Ops.Ask(INST_Q_TB, "", answer, sizeof(answer)) &&
                      strcmp(answer, "N") == 0, "unselected Thunderbolt declines");
                CHECK(w95Ops.Ask(INST_Q_TBNET, "", answer, sizeof(answer)) &&
                      strcmp(answer, "Y") == 0, "networking follows Summary");
                CHECK(w95Ops.Ask(INST_Q_NTAUDIO, "", answer, sizeof(answer)) &&
                      strcmp(answer, "N") == 0, "audio defaults to no");
                tbChoice = w95AudioChoice = 1;
                netChoice = 0;
                CHECK(w95Ops.Ask(INST_Q_TB, "", answer, sizeof(answer)) &&
                      strcmp(answer, "Y") == 0, "Thunderbolt follows Summary");
                CHECK(w95Ops.Ask(INST_Q_TBNET, "", answer, sizeof(answer)) &&
                      strcmp(answer, "N") == 0, "networking can be off");
                CHECK(w95Ops.Ask(INST_Q_NTAUDIO, "", answer, sizeof(answer)) &&
                      strcmp(answer, "Y") == 0, "audio follows a recorded choice");
                CHECK(w95Ops.Ask(INST_Q_CONFIRM, "", answer, sizeof(answer)) &&
                      strcmp(answer, "Y") == 0 && runGuard,
                      "Install confirms with the same guard held");
            } else if (mode == UNINSTALL) {
                CHECK(w95Ops.Ask(INST_Q_REMOVE, "", answer, sizeof(answer)) &&
                      strcmp(answer, "REMOVE") == 0 && runGuard,
                      "Remove confirms with the uninstall read guard held");
            } else if (mode == ASK_REFUSAL) {
                w95Declines = 0;
                CHECK(!w95Ops.Ask(INST_Q_DIR, "", answer, sizeof(answer)) &&
                      w95Declines == 1 && runGuard,
                      "an unexpected question reports why the apply stopped");
            }
        }
        inst_eng_guard_release();
        CHECK(!runGuard, "the end path gives back any held guard");
    }
    instWindow = 0;
    w95Route = 0;
    CHECK(w95_begin() < 0 && w95Route && !inst_eng_w95_window() &&
          !w95Ops.Window && w95Ops.Waiting == NULL,
          "the Windows 95 console route never activates window handling");
    w95Route = 0;
}

/* Design record 0054, section 9: install and update on Windows 95 need
 * rdc-winwdm 1.7; an uninstall does not, and NT has no such rule. */
static void test_w95_winwdm_version(void)
{
    static const struct { const char *v; int window, un, list, go; const char *says; } row[] = {
        { "1.5", 0, 0, 0, 0, "and version 1.5 is installed" },
        { "1.6", 0, 0, 0, 0, "and version 1.6 is installed" },
        { "1.6", 1, 0, 0, 0, "and version 1.6 is installed" },
        { "1.6", 0, 0, 1, 0, "and version 1.6 is installed" },
        { NULL,  0, 0, 0, 0, "could not be read" },
        { "x",   0, 0, 0, 0, "could not be read" },
        { "1.7", 0, 0, 0, 1, NULL }, { "1.9", 0, 0, 0, 1, NULL },
        { "1.10", 0, 0, 0, 1, NULL }, { "1.10", 1, 0, 0, 1, NULL },
        { "1.5", 0, 1, 0, 1, NULL }, { "1.6", 0, 1, 0, 1, NULL },
        { "1.6", 1, 1, 0, 1, NULL }, { NULL, 0, 1, 0, 1, NULL }
    };
    int i, before;

    memset(&opts, 0, sizeof(opts));
    for (i = 0; i < (int)(sizeof(row) / sizeof(row[0])); i++) {
        wwdmVersion95 = row[i].v;
        instWindow = row[i].window;
        opts.Uninstall = row[i].un;
        opts.List = row[i].list;
        w95Route = 0;
        flagChanged = 0;
        output[0] = '\0';
        if (row[i].go) {
            CHECK(w95_begin() < 0 && w95Route && strstr(output, "or later, and") == NULL,
                  "rdc-winwdm 1.7 or later, or an uninstall, goes on");
        } else {
            CHECK(w95_begin() == INST_EXIT_REFUSED && !w95Route && !runGuard && !flagChanged,
                  "an earlier rdc-winwdm is refused before the route starts");
            CHECK(strstr(output, row[i].says) != NULL &&
                  strstr(output, "needs rdc-winwdm 1.7 or later") != NULL &&
                  strstr(output, "Nothing has been changed.") != NULL,
                  "the refusal names the version found and the version needed");
        }
    }
    opts.List = opts.Uninstall = instWindow = 0;
    wwdmVersion95 = "1.10";
    wwdmFound = 0;
    output[0] = '\0';
    w95Route = 0;
    CHECK(w95_begin() == INST_EXIT_REFUSED && !w95Route && strstr(output, "no rdc-winwdm") != NULL,
          "no rdc-winwdm: the message that it is missing");
    opts.Uninstall = 1;
    CHECK(w95_begin() < 0 && w95Route, "an uninstall goes on without rdc-winwdm");
    wwdmFound = 1;
    memset(&opts, 0, sizeof(opts));
    w95Route = 0;
    wwdmVersion95 = "1.5";
    before = ntwCalls;
    CHECK(wwdm_gate(WWDM_SYS_NT4) == 0 && wwdm_gate(WWDM_SYS_NT3) == 0 && ntwCalls == before + 2,
          "NT 3.x and 4.0 have no version rule");
    run_guard_give();
    wwdmVersion95 = "1.7";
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
        CHECK(fn_read() && !fn_available(INST_FN_AUDIO) && !fnChoice.BeforeAll[INST_FN_AUDIO],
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
        CHECK(fnChoice.Tick[INST_FN_AUDIO], "clearing Select all restores the Audio default");

        CHECK_EQ(inst_parse_args(1, args, &opts, err, sizeof(err)), 0,
                 "parse first install defaults for Audio");
        CHECK(fn_read() && inst_eng_fn_state(INST_FN_AUDIO, &tier, &selected, &way) &&
              tier == INST_TIER_CLASS && selected && way == INST_CLS_STAGE,
              "Audio is a ticked Class offer on a first install");
        CHECK(!fn_available(INST_FN_MIDI) &&
              inst_eng_fn_line(INST_FN_AUDIO, NULL, line, sizeof(line)) &&
              strstr(line, "rdcumidi: left out: not carried in this package"),
              "the combined line explains missing MIDI while Audio is offered");
        CHECK(strcmp(inst_eng_fn_label(INST_FN_AUDIO), "USB Audio and MIDI (UAC 1.0, 2.0 and 3.0)") == 0,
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
            journal->bytes = "USBDRV\\98-ME\\rdcuaud.inf\r\n";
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
                  strstr(line, "rdcuaud: kept"),
                  "NT update keeps staging when the new kit lacks Audio");
            inst_fn_tick(&fnChoice, &envNow, INST_FN_AUDIO, 0);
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
                CHECK_EQ(fnChoice.Tick[i], inst_fn_for(i, &envNow) &&
                         (i == INST_FN_UAS || instFn[i].Tier == INST_TIER_CLASS),
                         "fresh wizard selects UAS and applicable Class offers");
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
        CHECK_EQ(inst_eng_fn_can_choose(row), nt, "bulk choice keeps the NT floppy independent");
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
                CHECK_EQ(fnChoice.Tick[i], inst_fn_for(i, &envNow) &&
                         (i == INST_FN_UAS || instFn[i].Tier == INST_TIER_CLASS),
                         "unattended and script use the same defaults");
            }
        }
        copyCount = 0;
        offerCopy = NULL;
        offerJournal[0] = '\0';
        if (!nt) {
            pkg_path("rdcuas.sys", path, sizeof(path));
            fx_add(path, oldHash);
            CHECK(package_files(capture_offer, &copyCount) && copyCount > 1 &&
                  strstr(offerJournal, "USBDRV\\98-ME\\rdcuas.sys"),
                  "unattended 98 SE default copies the UAS offer");
        } else {
            CHECK(fnChoice.Tick[row] && !fnChoice.BeforeAll[row],
                  "unattended defaults select the eligible Class NT floppy");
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
                  inst_eq(list, "C:\\INF;C:\\RDC\\USBDRV\\98-ME;C:\\RDC"),
                  "compose one DevicePath entry for all selected 98 SE offers");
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
                  "NT staging starts with the selected flat floppy INF");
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
        txFixture = 1;
        envNow.Major = 5;
        envNow.Minor = 1;
        carriesUas = 1;
        usbInclude = i;
        fx_add("C:\\PKG\\rdcuas.inf", oldHash);
        fx_add("C:\\PKG\\rdcuas.sys", oldHash);
        CHECK(uas_package(&present) && present, "an NT package needs no IOS bridge");
        CHECK(fn_read() && inst_eng_uas_offered() && inst_eng_uas_state(),
              "the UAS default is independent of the initial xHCI choice");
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


static void package_fixture(const char *family, int nt, int arch, char *uasInf)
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
    carriesUas = uasInf != NULL;
    fam = inst_family(nt, arch);
    join(dir, sizeof(dir), pkgDir, family);
    for (i = 0; i < INST_INF_COUNT; i++) {
        const char *rel;
        if (i == INST_INF_CM || i == INST_INF_CMF ||
            i == INST_INF_NET || i == INST_INF_S98 ||
            (i == INST_INF_UAS && uasInf == NULL)) {
            continue;
        }
        rel = inst_pkg_rel(fam, instInfFile[i]);
        if (rel == NULL) {
            continue;
        }
        /* The download keeps the UAS set in the family folder. */
        join(path, sizeof(path), i == INST_INF_UAS ? dir :
             inst_starts(rel, "USBDRV\\") ? pkgDir : dir,
             i == INST_INF_UAS ? "rdcuas.inf" : rel);
        f = fx_add(path, oldHash);
        f->bytes = i == INST_INF_UAS ? uasInf :
                   arch == INST_ARCH_AMD64 ? ordinaryAmd64 : ordinaryX86;
        f->size = (DWORD)strlen(f->bytes);
    }
    if (uasInf != NULL) {
        image[0] = 'M';
        image[1] = 'Z';
        image[0x3c] = 0x40;
        image[0x40] = 'P';
        image[0x41] = 'E';
        image[0x44] = (char)(INST_PE_MINE & 0xff);
        image[0x45] = (char)(INST_PE_MINE >> 8);
        join(path, sizeof(path), dir, "rdcuas.sys");
        f = fx_add(path, oldHash);
        f->bytes = image;
        f->size = sizeof(image) - 1;
        if (!nt) {
            join(path, sizeof(path), dir, "rdcuasio.inf");
            fx_add(path, oldHash);
            join(path, sizeof(path), dir, "rdcuasio.pdr");
            fx_add(path, oldHash);
        }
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

/* Design record 0072, section 2.2: Setup reads the UAS set from the family
 * folder of the download, beside rdcuxhci.inf, and keeps the install
 * folder's USBDRV names, so a system set up from an earlier download, whose
 * set was in USBDRV\uas\<family>\, has the same local files and journals. */
static void test_uas_download_layout(void)
{
    static const struct { int Fam; int Nt; const char *Dir; } fams[] = {
        { INST_FAM_9X, 0, "C:\\PKG\\98-me" },
        { INST_FAM_NT86, 1, "C:\\PKG\\nt-x86" },
        { INST_FAM_NT64, 1, "C:\\PKG\\nt-x64" }
    };
    static const char *const names[] = {
        "rdcuas.inf", "rdcuas.sys", "rdcuas.cat", "rdcuasio.inf", "rdcuasio.pdr"
    };
    char path[INST_PATH_CHARS], want[INST_PATH_CHARS], staged[INST_PATH_CHARS];
    int i, k;

    for (i = 0; i < 3; i++) {
        reset(fams[i].Nt);
        strcpy(root, "C:\\PKG");
        pkgFam = fams[i].Fam;
        strcpy(pkgDir, fams[i].Dir);
        for (k = 0; k < 5; k++) {
            if (inst_pkg_rel(pkgFam, names[k]) == NULL) {
                CHECK(!pkg_path(names[k], path, sizeof(path)),
                      "a UAS file the family does not carry has no path");
                continue;
            }
            join(want, sizeof(want), fams[i].Dir, names[k]);
            CHECK(pkg_path(names[k], path, sizeof(path)) && strcmp(path, want) == 0,
                  "the UAS set is read from the family folder of the download");
        }
        CHECK(pkg_path("rdcuxhci.inf", path, sizeof(path)) &&
              strcmp(path, fams[i].Nt ? (i == 2 ? "C:\\PKG\\nt-x64\\rdcuxhci.inf" :
                                         "C:\\PKG\\nt-x86\\rdcuxhci.inf") :
                     "C:\\PKG\\98-me\\rdcuxhci.inf") == 0,
              "the controller INF stays in the family folder");
    }
    pkgFam = INST_FAM_9X;
    strcpy(pkgDir, "C:\\PKG\\98-me");
    CHECK(pkg_path("rdcupad9.inf", path, sizeof(path)) &&
          strcmp(path, "C:\\PKG\\USBDRV\\gamepad\\98-me\\rdcupad9.inf") == 0,
          "the other offers stay under USBDRV in the download");
    CHECK(strcmp(inst_pkg_local_rel(INST_FAM_9X, "rdcuas.inf"),
                 "USBDRV\\uas\\98-me\\rdcuas.inf") == 0 &&
          strcmp(inst_pkg_stage_rel(inst_pkg_local_rel(INST_FAM_9X, "rdcuasio.pdr"),
                                    staged, sizeof(staged)),
                 "USBDRV\\98-ME\\rdcuasio.pdr") == 0,
          "the 98 SE and ME install folder keeps the shared offer folder");
    pkg_src("USBDRV\\uas\\98-me\\rdcuasio.pdr", path, sizeof(path));
    CHECK(strcmp(path, "C:\\PKG\\98-me\\rdcuasio.pdr") == 0,
          "the 98 SE and ME offer copy reads the bridge from the family folder");
    pkg_src("USBDRV\\gamepad\\98-me\\rdcupad9.inf", path, sizeof(path));
    CHECK(strcmp(path, "C:\\PKG\\USBDRV\\gamepad\\98-me\\rdcupad9.inf") == 0,
          "the offer copy reads other offers from USBDRV");
}

static void test_pinned_uas_package(void)
{
#if HAVE_PINNED_UAS
    static const char *const families[] = { "98-me", "nt-x86", "nt-x64" };
    static const char catPath[] = "C:\\PKG\\nt-x64\\rdcuas.cat";
    static const char infPath[] = "C:\\PKG\\nt-x64\\rdcuas.inf";
    char edited[sizeof(pinnedUas)];
    int i;
    for (i = 0; i < 3; i++) {
        package_fixture(families[i], i != 0, i == 2 ? INST_ARCH_AMD64 : INST_ARCH_X86, pinnedUas);
        if (i == 2) {
            CHECK(!check_package() && strstr(output, "rdcuas.cat"),
                  "check_package refuses the pinned amd64 INF without its catalog");
            package_fixture(families[i], 1, INST_ARCH_AMD64, pinnedUas);
            fx_add(catPath, oldHash)->size = 0;
            CHECK(!check_package() && strstr(output, "rdcuas.cat"),
                  "check_package refuses an empty UAS catalog");
            package_fixture(families[i], 1, INST_ARCH_AMD64, pinnedUas);
            fx_add(catPath, oldHash);
        }
        CHECK(check_package() && (i != 2 || catalogMarked),
              "check_package accepts the pinned UAS INF in its real family");
    }
    for (i = 0; i < 2; i++) {
        char *key, *end;
        FX_FILE *inf;
        package_fixture("nt-x64", 1, INST_ARCH_AMD64, pinnedUas);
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
        package_fixture("nt-x64", 1, INST_ARCH_AMD64, pinnedUas);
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
    enum { UNQUEUED, VISTA_UNQUEUED, VISTA_EXPLICIT, VISTA_QUEUED, NO_INF, NO_SYS, QUEUED,
           STORE, STORE_FAILED, STORE_HELD };
    int scenario;

    for (scenario = UNQUEUED; scenario <= STORE_HELD; scenario++) {
        reset(1);
        envNow.Major = scenario >= STORE || scenario == VISTA_UNQUEUED ||
                       scenario == VISTA_EXPLICIT || scenario == VISTA_QUEUED ? 6 : 5;
        envNow.Minor = envNow.Major == 6 ? 0 : 1;
        opts.Restage = scenario == VISTA_EXPLICIT;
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
        } else if (scenario != UNQUEUED && scenario != VISTA_UNQUEUED &&
                   scenario != VISTA_EXPLICIT) {
            uasQueued = 1;
        } else {
            summary.text[0] = '\0';
            summary_fn_choices(&summary);
            CHECK(strstr(summary.text, "rdcuas: copy, stage and bind if its image") &&
                  !strstr(summary.text, "rdcuas: copied, staged and bound"),
                  "the pre-install Summary makes a stale UAS update conditional");
        }
        fn_install_row(INST_FN_UAS);
        if (scenario == UNQUEUED || scenario == VISTA_UNQUEUED || scenario == VISTA_EXPLICIT) {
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
                      !strstr(output, "/restage"),
                      "normal Vista Setup keeps the prior UAS selection");
                fn_install_row(INST_FN_UAS);
                CHECK(!fnBegan && !uasParentReady,
                      "a repeated Vista run still declines the stale UAS selection");
            } else {
                CHECK(!strstr(output, "rdcuas: run INSTALL.BAT /restage"),
                      "XP and Vista already using /restage get no /restage advice");
            }
        } else if (scenario >= STORE_FAILED) {
            CHECK(!fnBegan && !uasImageKept,
                  "failed store staging still blocks the UAS row before its transaction");
        } else if (scenario == STORE) {
            CHECK(!fnBegan && uasImageKept && flagSteps,
                  "a store plan alone cannot commit a UAS selection over the old image");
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
    static const char uas[] = "USB\\Class_08&SubClass_06&Prot_62\0";
    TEXTBUF summary;

    int nt;

    for (nt = 0; nt <= 1; nt++) {
        reset(nt);
        envNow.Major = nt ? 5 : 4;
        envNow.Minor = nt ? 0 : 10;
        devCount = 1;
        strcpy(devs[0].Id, "USB\\VID_1\\1");
        devs[0].Present = 1;
        devs[0].Compat = uas;
        devs[0].CompatBytes = sizeof(uas);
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
        if (!nt) {
            devs[0].Present = 0;
            summary.text[0] = '\0';
            summary_fn_choices(&summary);
            CHECK(strstr(summary.text, "no UAS drive present: place files") != NULL,
                  "the Windows 9x plan describes media when the drive is absent");
            devs[0].Present = 1;
        }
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
        CHECK(inst_eng_fn_state(INST_FN_STORAGE, &tier, &tick, &way) == (mode != 2) &&
              !fnChoice.Tick[INST_FN_STORAGE],
              "NUSB leaves the storage row clear after recovery");
        if (mode == 3) {
            CHECK(!holdCount && pendingRow && !fnHad[INST_FN_STORAGE],
                  "list does not recover an interrupted storage update");
        } else {
            const char *status = mode == 2 ? "rdcumsc: kept: recovery remains" :
                                            "rdcumsc: left out: a driver already serves this";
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
            storShown = INST_STOR_BOX;
            summary_fn_choices(&summary);
            CHECK(inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)) &&
                  inst_eq(line, status) && strstr(output, status) &&
                  strstr(summary.text, status),
                  "the console plan and Summary report earlier RDC storage");
            usbInclude = 0;
            CHECK(inst_eng_fn_line(INST_FN_STORAGE, toolDir, line, sizeof(line)) ==
                  1 && inst_eq(line, mode == 2 ? status :
                  "rdcumsc: left out: USB drivers are not selected"),
                  "with USB drivers out of the run, report only blocked storage recovery");
            usbInclude = 1;
        }
        if (!opts.List) {
            storageFixture = 1;
            pdr_install();
            stor_front_install();
            CHECK(!fnBegan && !frontPuts && !storBridgeOk,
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

static void test_9x_upgrade_image(void)
{
    static const char installed[] = "C:\\WIN\\System32\\Drivers\\rdcuxhci.sys";
    static const char local[] = "C:\\LOCAL\\rdcuxhci.sys";
    int scenario;

    for (scenario = 0; scenario < 6; scenario++) {
        reset(0);
        residentFixture = 1;
        groupVerdict[0] = INST_GROUP_OK;
        fx_add(local, newHash);
        if (scenario >= 3) {
            fx_add(installed, scenario == 5 ? oldHash : newHash);
        }
        if (scenario == 1 || scenario == 4) {
            mediaHashFault = installed;
        } else if (scenario == 2) {
            mediaHashFault = local;
        }
        CHECK(sys_9x(INST_INF_XHCI, "rdcuxhci.sys", 1, NULL, 1) ==
              (scenario == 0 || scenario == 3) && !flagFailed && !queue9x,
              "no-copy placement requires matching source and final hashes");
        CHECK(file_state(installed) == (scenario != 2),
              "a final-path read fault can leave the image in place without authorizing no-copy");
    }
}

static void test_resident_preview(void)
{
    static const char installed[] = "C:\\WIN\\System32\\Drivers\\rdcuas.sys";
    static const char local[] = "C:\\LOCAL\\USBDRV\\98-ME\\rdcuas.sys";
    static const char pending[] = "C:\\WIN\\System32\\Drivers\\rdcuas.IN$";

    reset(0);
    residentFixture = uasInclude = 1;
    groupVerdict[1] = INST_GROUP_OK;
    fx_add(local, newHash);
    fx_add("C:\\LOCAL\\rdcuas.sys", oldHash);
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) &&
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
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) && queue9x == 1 &&
          flagRestart && inst_eq(fx_file(pending)->sha, newHash),
          "genuine UAS update queues the payload and requires restart");

    reset(0);
    residentFixture = uasInclude = 1;
    groupVerdict[1] = INST_GROUP_OK;
    fx_add("C:\\PKG\\rdcuas.sys", newHash);
    fx_add(installed, newHash);
    CHECK(!inst_eng_resident_plan(0), "matching installed UAS is previewed without staging");
    fx_add(local, newHash);
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) && !queue9x &&
          !flagChanged && !flagRestart, "matching UAS does not queue another replacement");
    fx_add(installed, oldHash)->state = -1;
    CHECK(!inst_eng_resident_plan(0), "unread resident image is not a known difference");
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) && flagFailed &&
          !queue9x && file_state(installed) == -1,
          "execution refuses an unread destination without queuing a file");
    fx_add(installed, newHash);
    fx_add(local, newHash)->state = -1;
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) && !queue9x &&
          strstr(output, "package copy") && file_state(installed) == 1,
          "execution identifies that the package copy can be unreadable");
    fx_add(local, newHash);
    fx_add(pending, newHash);
    CHECK(!inst_eng_resident_plan(0), "an orphan matching side file is not a pending rename");
    renameEntry = INST_VE_EXACT;
    CHECK(inst_eng_resident_plan(0), "an exact matching rename is pending");
    CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) && flagRestart &&
          !queue9x && !flagChanged, "execution keeps an exact rename and asks for restart");
    renameEntry = INST_VE_CONFLICT;
    fx_add(installed, oldHash);
    flagRestart = 0;
    CHECK(!inst_eng_resident_plan(0), "a conflicting rename blocks the replacement preview");
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) && !queue9x &&
          !flagRestart && !flagChanged && inst_eq(fx_file(installed)->sha, oldHash),
          "execution leaves a conflicting rename and its destination alone");
    usbInclude = 1;
    renameEntry = INST_VE_ABSENT;
    flagFailed = flagRestart = 0;
    output[0] = '\0';
    CHECK(sys_9x_uas_preflight(), "UAS preflight passes before a foreign deletion");
    renameEntry = INST_VE_UAS_OTHER_DELETE;
    CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) &&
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

static int restage_fixture_store(const char *oem, void *alt, const char *locale,
                                 char *path, DWORD cap, DWORD *needed);

static void test_vista_signed_uas_reuse(void)
{
#if HAVE_PINNED_UAS_RELEASE
    static const char media[] = "C:\\PKG\\nt-x64";
    char inf[INST_PATH_CHARS], sys[INST_PATH_CHARS], cat[INST_PATH_CHARS], hash[65];

    reset(1);
    restageFixture = 1;
    envNow.Major = 6;
    envNow.Minor = 0;
    envNow.Arch = INST_ARCH_AMD64;
    pkgFam = INST_FAM_NT64;
    strcpy(root, "C:\\PKG");
    join(inf, sizeof(inf), media, "rdcuas.inf");
    join(sys, sizeof(sys), media, "rdcuas.sys");
    join(cat, sizeof(cat), media, "rdcuas.cat");
    inst_sha256((const unsigned char *)pinnedUasRelease, strlen(pinnedUasRelease), hash);
    release_text(inf, pinnedUasRelease, hash);
    release_text("C:\\STORE\\rdcuas.inf", pinnedUasRelease, hash);
    fx_add(sys, pinnedUasSys);
    fx_add(cat, pinnedUasCat);
    fx_add("C:\\STORE\\rdcuas.sys", pinnedUasSys);
    fx_add("C:\\STORE\\rdcuas.cat", pinnedUasCat);
    fx_add("C:\\WIN\\System32\\drivers\\rdcuas.sys", oldHash);
    fx_add("C:\\WIN\\TEMP\\uas-replace.tmp", pinnedUasSys);
    strcpy(ehciPending, "C:\\WIN\\TEMP\\uas-replace.tmp");
    ehciPendingSize = (DWORD)strlen(ehciPending) + 1;
    strcpy(ehciPending + ehciPendingSize, "!C:\\WIN\\System32\\drivers\\rdcuas.sys");
    ehciPendingSize += (DWORD)strlen(ehciPending + ehciPendingSize) + 1;
    strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
    strcpy(selectedImageHash, pinnedUasSys);
    fx_add(selectedPath, hash);
    fx_add("C:\\RDC\\CLASS\\rdcuas.sys", pinnedUasSys);
    stagedRow = INST_FN_UAS;
    strcpy(stageName[0], "rdcuas.inf");
    sprintf(stageData[0], "own %s oem1.inf", hash);
    stageCount = inStore = 1;
    journalOpen = ERROR_SUCCESS;
    journalValues = 1;
    api.StoreLocation = restage_fixture_store;
    CHECK(fn_uas_plan_reuse(toolDir) && !copies,
          "Vista x64 reuses the pinned UAS store and verified pending SYS");
    fx_add("C:\\STORE\\rdcuas.cat", oldHash);
    CHECK(!fn_uas_plan_reuse(toolDir),
          "Vista x64 refuses UAS reuse with a different catalog");
    fx_add("C:\\STORE\\rdcuas.cat", pinnedUasCat);
    CHECK(fn_uas_plan_reuse(toolDir) && !copies,
          "restoring only the catalog restores UAS plan reuse");
    fx_add("C:\\STORE\\rdcuas.sys", oldHash);
    CHECK(!fn_uas_plan_reuse(toolDir),
          "Vista x64 refuses UAS reuse with a different stored SYS");
#else
    puts("SKIP signed x64 UAS reuse: pinned INF, SYS and CAT unavailable.");
#endif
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
    stale_fix_nt(installed, NULL);
    CHECK(uasQueued && flagRestart && !flagChanged && !queuedFrom[0],
          "a verified queued replacement does not create another side file");
    fn_install_row(INST_FN_UAS);
    CHECK(uasParentReady && !selectionWrites && !fnBegan,
          "rerunning Setup while a UAS replacement is queued reuses staging");
    envNow.Major = 6;
    fx_add("C:\\WIN\\TEMP\\uas-replace.tmp", oldHash);
    strcpy(ehciPending, "C:\\WIN\\TEMP\\uas-replace.tmp");
    ehciPendingSize = (DWORD)strlen(ehciPending) + 1;
    strcpy(ehciPending + ehciPendingSize, "!C:\\WIN\\System32\\drivers\\rdcuas.sys");
    ehciPendingSize += (DWORD)strlen(ehciPending + ehciPendingSize) + 1;
    CHECK(fn_uas_plan_reuse(toolDir),
          "Vista also reuses UAS staging with a verified PnP copy pending");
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
static char meUasText[] =
    "[Version]\r\nSignature=\"$CHICAGO$\"\r\n"
    "Provider=\"Retro Driver Consortium\"\r\n"
    "[Uas.Dev]\r\nAddReg=Uas.AddReg\r\n"
    "[Uas.Dev.NTx86.Services]\r\nAddService=rdcuas,2,UasService\r\n";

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
           UNMARKED, MISSING_PRIVATE, LOCKED_INF };
    static const char otherInf[] = "C:\\WIN\\INF\\OTHER\\other.inf";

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

    for (scenario = QUEUED; scenario <= LOCKED_INF; scenario++) {
        me_selection();
        if (scenario != MISSING_PRIVATE) {
            fx_add(selectedPath, oldHash);
        }
        fx_add(meCopy, oldHash);
        fx_add(meSys, scenario == FOREIGN ? newHash : oldHash);
        strcpy(placedHash, oldHash);
        release_text(mePublished, meUasText,
                     scenario == OTHER_HASH || scenario == MISSING_PRIVATE ? newHash : oldHash);
        fx_add(mePnf, newHash);
        if (scenario == OTHER_HASH) {
            release_text(otherInf, meUasText, newHash);
        }
        if (scenario == LOCKED_INF) {
            lockedInf = mePublished;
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
            fx_file(mePublished)->size++;
            fx_file(mePublished)->state = -1;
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
            CHECK(!file_state(mePublished) && !file_state(mePnf) &&
                  !file_state(meSys) && !selectedPath[0],
                  "withdrawal removes the fixed OEM INF with a different hash");
            CHECK(file_state(otherInf) && strstr(output, "Retained published INF") &&
                  strstr(output, otherInf) && strstr(output, fx_file(otherInf)->sha),
                  "withdrawal retains and identifies a different-hash noncanonical INF");
            break;
        case MISSING_PRIVATE:
            CHECK(!file_state(mePublished) && !file_state(mePnf) &&
                  !file_state(meSys) && !selectedPath[0],
                  "withdrawal removes the owned no-copy OEM INF without the private source");
            break;
        case LOCKED_INF:
            CHECK(file_state(mePublished) && file_state(meSys) && selectedPath[0] &&
                  flagRestart && strstr(output, "could not be deleted"),
                  "a locked OEM INF stops withdrawal before image deletion");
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
            CHECK(fx_file(mePublished)->size != strlen(meUasText) && selectedPath[0] &&
                  file_state(mePnf) && file_state(meSys),
                  "the unreadable fixed OEM INF stops withdrawal even at a different size");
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
            CHECK(!sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) &&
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
        release_text(mePublished, meUasText, oldHash);
        fx_add(mePnf, newHash);
        fx_add(bridge, newHash);
        fx_add(bridgeInf, newHash);
        fx_add(host, newHash);
        fx_add(bot, newHash);
        join(other, sizeof(other), otherInfDir, "other.inf");
        fx_add(other, newHash);
        un9xCount = 4;
        uasDisk = 1;
        strcpy(uasNodes[0].Id, "USB\\VID_1\\1");
        strcpy(uasNodes[0].Service, "rdcuas");
        strcpy(uasNodes[1].Id, "RDCUUAS\\IosDisk\\1");
        strcpy(uasNodes[2].Id, "PCI\\VEN_1\\1");
        strcpy(uasNodes[2].Service, "rdcuxhci");
        strcpy(uasNodes[3].Id, "RDCUMS\\GENDISK\\1");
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
        CHECK(!uasDisk && un9xCount == 2 && inst_eq(uasNodes[0].Service, "rdcuxhci") &&
              inst_stor_unit_id(uasNodes[1].Id),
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

static DWORD uas_uninstall_locate(DWORD *dn, char *id, DWORD flags)
{
    (void)dn;
    CHECK_EQ(flags, 0, "look for a live unit only");
    if (inst_eq(id, "RDCUUAS\\Disk&Ven_QEMU\\PHANTOM&0")) {
        return INST_CR_NO_SUCH_DEVINST;
    }
    if (inst_eq(id, "RDCUUAS\\Disk&Ven_QEMU\\REATTACHED&0")) {
        return 0;
    }
    CHECK(inst_eq(id, "RDCUUAS\\Disk&Ven_QEMU\\UNREADABLE&0"),
          "only nonpresent UAS records need a live presence check");
    return 3;
}

static void test_nt_uas_phantoms(void)
{
    reset(1);
    devCount = 5;
    memset(devs, 0, (size_t)devCount * sizeof(*devs));
    strcpy(devs[0].Id, "RDCUUAS\\Disk&Ven_QEMU\\LIVE&0");
    devs[0].Present = 1;
    strcpy(devs[1].Id, "RDCUUAS\\Disk&Ven_QEMU\\REATTACHED&0");
    strcpy(devs[2].Id, "RDCUUAS\\Disk&Ven_QEMU\\UNREADABLE&0");
    strcpy(devs[3].Id, "USBSTOR\\Disk&Ven_QEMU\\0001");
    strcpy(devs[4].Id, "RDCUUAS\\Disk&Ven_QEMU\\PHANTOM&0");
    strcpy(devs[4].Service, "disk");
    api.GetClassDevs = fixture_devices;
    api.Destroy = fixture_destroy;
    ntRemovalCount = 0;

    api.Locate = NULL;
    CHECK(remove_uas_phantoms_nt() && ntRemovalCount == 0,
          "unavailable presence check leaves the units alone");
    api.Locate = uas_uninstall_locate;
    CHECK(remove_uas_phantoms_nt() && ntRemovalCount == 1 && lastNtRemoval == &devs[4],
          "post-removal inventory removes only a confirmed UAS phantom");
    ntRemovalFails = 1;
    CHECK(!remove_uas_phantoms_nt() && ntRemovalCount == 2,
          "failed removal stops the cleanup");
    ntRemovalFails = 0;

    strcpy(devs[3].Id, "USB\\VID_46F4&PID_0003\\PHANTOM");
    strcpy(devs[3].Service, "rdcuas");
    api.SetCiParams = fixture_setup_marker;
    api.SetRegProp = fixture_reg_marker;
    api.CallCi = fixture_call_ci;
    api.GetDiParams = fixture_get_di;
    opts.Uninstall = opts.List = 1;
    fixtureUasFailed = 0;
    ntRemovalCount = 0;
    CHECK_EQ(run_uninstall_nt(), INST_EXIT_DONE, "NT removal preview completes");
    CHECK(ntRemovalCount == 2 && firstNtRemoval == &devs[4] &&
          lastNtRemoval == &devs[3],
          "rank-zero phantom is considered before its parent, even when listed later");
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
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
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
        CHECK(serviceSweep && otherSweep && pfwSweep && ownNames &&
              genericKeptUas == fixtureUasFailed,
              "independent NT uninstall phases respect UAS ownership");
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

static void test_uninstall_gate(void)
{
    int mode;

    for (mode = 0; mode < 5; mode++) {
        int code;

        reset(1);
        opts.Uninstall = opts.Yes = 1;
        opts.List = mode == 4;
        unjManaged = mode < 3;
        unjArmFails = mode == 1;
        unjIntentFails = mode == 2;
        runChanging = unjIntents = unjArms = removedTree = serviceSweep = 0;
        unjStopWhy = NULL;
        fixtureUasDeferred = 1;
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
        code = run_uninstall_nt();
        if (mode < 2) {
            CHECK_EQ(code, INST_EXIT_RESTART, "the UAS stop returns a deferred outcome");
            CHECK_EQ(unj_record_stop(), mode == 0 ? INST_EXIT_RESTART : INST_EXIT_STEPS,
                     "arming returns exit 3 or the existing exit 4 on failure");
            CHECK(strstr(output, mode == 0 ? "it finishes by itself at the start" :
                         "then run") != NULL, "the stop explains the next action");
            CHECK(unjIntents == 1 && unjArms == 1 && !serviceSweep && !removedTree,
                  "intent and arming surround only the old phases up to the UAS stop");
        } else if (mode == 2) {
            CHECK(code == INST_EXIT_REFUSED && unjIntents == 1 && !unjArms &&
                  !runChanging && !serviceSweep, "failed intent refuses before mutation");
        } else if (mode == 3) {
            CHECK(code == INST_EXIT_STEPS && !unjIntents && !unjArms,
                  "the legacy uninstall keeps its manual stop");
        } else {
            CHECK(code == INST_EXIT_DONE && !unjIntents && !unjArms,
                  "the preview never reads or writes the new journal");
        }
    }
    fixtureUasDeferred = unjManaged = unjIntentFails = 0;
}

static void test_uninstall_before_change(void)
{
    int mode;

    for (mode = 0; mode < 9; mode++) {
        int code;

        reset(mode != 7);
        envNow.Arch = INST_ARCH_X86;
        envNow.Major = envNow.Nt ? 5 : 4;
        envNow.Minor = envNow.Nt ? 1 : 90;
        opts.Uninstall = 1;
        opts.Yes = mode != 0;
        opts.List = mode == 6;
        unjGateFixture = 1;
        imageCancel = mode == 1;
        holdRefused = mode == 2;
        padPending = mode == 3;
        padPendingFault = mode == 4;
        unjCheckpointFails = mode == 5;
        if (mode == 8) {
            strcpy(applyQueuedNt, "C:\\WIN\\System32\\Drivers\\rdcuvdu.sys");
        }
        unjIntents = unjArms = runChanging = keptRetry = serviceSweep = 0;
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
        code = unj_interactive();
        CHECK(unjIntents == ((mode >= 1 && mode <= 5) || mode == 8) &&
              unjIntentDrops == unjIntents && !unjArms && !keptRetry,
              "pre-change exits clean up their own intent and leave ARP and the trigger alone");
        CHECK(unjCheckpoints == (mode == 5),
              "only a run reaching the first removal step tries the checkpoint");
        if (mode == 0 || mode == 2 || mode == 5) {
            CHECK(code == INST_EXIT_REFUSED, "confirmation, hold or checkpoint failure refuses");
        }
        if (mode == 3 || mode == 8) {
            CHECK(code == INST_EXIT_STEPS && flagRestart &&
                  strstr(output, mode == 3 ? "rdcupad has an update pending" :
                         "a function driver update is pending") != NULL &&
                  strstr(output, "it finishes by itself") == NULL,
                  "pending updates retain the manual retry exit and wording");
        }
        if ((mode >= 1 && mode <= 5) || mode == 8) {
            CHECK(unj.State == UNJ_NONE && !runChanging && !serviceSweep,
                  "pre-change stop leaves no journal or removal");
        }
    }
    reset(1);
}

static void test_relaunch_launcher_restart(void)
{
    char launcher[INST_PATH_CHARS];

    reset(1);
    envNow.Arch = INST_ARCH_X86;
    envNow.Major = 5;
    envNow.Minor = 1;
    opts.Uninstall = 1;
    opts.List = 0;
    unjArms = unjArmFails = forgotDir = 0;
    strcpy(tempCopyDir, "C:\\TEMP\\RDC");
    join(launcher, sizeof(launcher), toolDir, INST_MY_NAME);
    fx_add(launcher, oldHash);
    unjArmFails = 1;
    CHECK(unj_interactive() == INST_EXIT_STEPS && unjArms == 1 &&
          !pendingDelete[0] && file_state(launcher) == 1 && !forgotDir,
          "failed arming leaves the installed launcher and records usable");
    unjArmFails = 0;
    flagRestart = 0;
    CHECK(unj_interactive() == INST_EXIT_RESTART && unjArms == 2 &&
          !pendingDelete[0] && file_state(launcher) == 1 && !forgotDir,
          "the child leaves the launcher for the armed service to remove");
    tempCopyDir[0] = '\0';
}

static void test_queue_after_upgrade(void)
{
    reset(1);
    envNow.Arch = INST_ARCH_X86;
    envNow.Major = 5;
    envNow.Minor = 1;
    opts.Uninstall = opts.List = 0;
    upgradeTookUp = setupQueueChecks = 0;
    setupUpgradeOpen = 1;
    join(pendingDelete, sizeof(pendingDelete), toolDir, INST_MY_NAME);
    CHECK(take_up_before_setup() == INST_EXIT_REFUSED && upgradeTookUp == 1 &&
          setupQueueChecks == 1, "an upgrade taken up by Setup cannot skip rule R");
}

static void test_owned_system_delete_queue(void)
{
    char queue[UNJ_QUEUE];

    reset(1);
    strcpy(pendingDelete, "C:\\WIN\\System32\\RDCUMARK.DEL");
    CHECK(real_unj_queue(NULL, toolDir, queue, sizeof(queue)) &&
          strstr(queue, pendingDelete), "the mark service's deferred copy blocks Setup");
    strcpy(pendingDelete, "C:\\WIN\\System32\\FOREIGN.DEL");
    CHECK(real_unj_queue(NULL, toolDir, queue, sizeof(queue)) && !queue[0],
          "a foreign system deletion stays outside the owned queue");
}

static void test_relaunch_parent_queue_guard(void)
{
    static const char copy[] = "C:\\TEMP\\RDC\\RDCUINST.EXE";
    int mode;

    for (mode = 0; mode < 5; mode++) {
        reset(1);
        envNow.Major = mode == 3 ? 6 : 5;
        envNow.Minor = mode == 3 ? 0 : 1;
        fx_add(copy, oldHash);
        routeQueueWrites = routeQueueUnguarded = sleepCalls = 0;
        guardBusy = mode == 1;
        guardAttemptsUntilFree = mode >= 3 ? 2 : 0;
        relaunchWaited = mode != 4;
        runGuard = mode == 2 ? (HANDLE)1 : NULL;
        un_route_clean("C:\\TEMP\\RDC", copy, NULL, INVALID_HANDLE_VALUE);
        CHECK(routeQueueWrites == ((mode == 1 || mode == 4) ? 0 : 2) &&
              !routeQueueUnguarded && !!runGuard == (mode == 2),
              "parent queues only with the guard, including after temporary contention");
        CHECK(sleepCalls == (mode == 1 ? 12 : mode == 3 ? 2 : 0),
              "guard retries are bounded and only used after waiting for the child");
    }
    guardBusy = guardAttemptsUntilFree = relaunchWaited = 0;
    run_guard_give();
}

static void test_machine_tree_run_cleanup(void)
{
    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    unjManaged = unjUnattended = opts.Uninstall = 1;
    machineTreeRun = machineOldRun = 1;
    CHECK(finish_remove_machine(0) && !machineTreeRun && !machineOldRun,
          "resumed machine cleanup removes both HKLM Tree Run values");
    CHECK(finish_remove_machine(0) && !machineTreeRun && !machineOldRun,
          "machine cleanup can replay with both values absent");
    machineTreeRun = machineOldRun = machineTreeRunFault = 1;
    CHECK(!finish_remove_machine(0) && flagRestart && machineTreeRun && !machineOldRun,
          "service retries the failed HKLM deletion at the next start");
    flagRestart = flagSteps = flagFailed = 0;
    unjUnattended = 0;
    CHECK(unj_interactive() == INST_EXIT_DONE && machineTreeRun && !flagSteps,
          "an HKLM Tree deletion fault keeps the unarmed exit code");
    machineTreeRun = machineTreeRunFault = 0;
    unjManaged = unjUnattended = 0;
}

static void test_webcam_restart_read(void)
{
    int mode;
    int gone;

    for (mode = 0; mode < 4; mode++) {
        reset(1);
        unjUnattended = mode != 3;
        webcamRestartRead = mode % 3;
        CHECK(real_vid_nodes_remove("camera.inf", &gone) && gone == 1 &&
              !flagSteps && flagRestart == (mode == 0 || mode == 2),
              "service rearms on unknown or owed webcam restart, preserving the interactive path");
    }
    unjUnattended = 0;
}

static void test_uas_only_uninstall(void)
{
    static const char image[] = "C:\\WIN\\System32\\drivers\\rdcuas.sys";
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
    int mode;

    for (mode = 0; mode < 16; mode++) {
        int code;
        const char *gate;

        reset(1);
        opts.Uninstall = opts.Yes = 1;
        envNow.Major = 5;
        envNow.Minor = mode % 2;
        fixtureOtherFailed = 0;
        unjManaged = 1;
        unjUnattended = 0;
        runChanging = unjIntents = unjArms = removedTree = serviceSweep = 0;
        cleanedSettings = forgotDir = otherSweep = pfwSweep = ownNames = 0;
        unjStopWhy = NULL;
        unjArmFails = mode == 2;
        fixtureUasDeferred = 1;
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
        api.UninstallOem = fixture_sweep_oem;
        strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
        strcpy(selectedImageHash, oldHash);
        strcpy(previousImageHash, newHash);
        fx_add(selectedPath, oldHash);
        serviceMarked = mode != 0;
        if (mode != 1) {
            fx_add(image, mode == 2 ? newHash : oldHash);
            strcpy(pendingDelete, image);
        }
        sweep_inf(sweepXhci, xhci);
        if (mode == 3 || mode == 4) {
            fixtureProofNode = mode - 2;
        } else if (mode == 5) {
            uasServiceUnreadable = 1;
        } else if (mode == 6) {
            mediaHashFault = image;
        } else if (mode == 7) {
            pendingReadFault = 1;
        } else if (mode == 8) {
            sweep_inf(sweepUas, pinnedUas);
        } else if (mode == 9) {
            fixtureProofTruncated = 1;
        } else if (mode == 10) {
            strcpy(previousImageHash, "unknown");
        } else if (mode == 11) {
            devCount = fixtureTunnelDeferred = 1;
            strcpy(devs[0].Service, "pci");
        } else if (mode == 12) {
            devCount = 1;
            strcpy(devs[0].Id, "USB\\VID_46F4&PID_0003\\RANKED");
            strcpy(devs[0].Service, "rdcuas");
            ntRemovalFails = 2;
        } else if (mode == 13) {
            padPending = 1;
        } else if (mode == 14) {
            pendingRename = 1;
        } else if (mode == 15) {
            unjExtraQueue = 1;
        }

        gate = mode == 11 ? "tunnel" : mode == 12 ? "device" :
               mode == 13 ? "record" : "uas";
        code = run_uninstall_nt();
        if (code != INST_EXIT_RESTART || !inst_eq(unjGate, gate) ||
            unj.UasOnly != (mode == 2)) {
            printf("UAS uninstall mode %d, exit %d, gate %s\n%s\n",
                   mode, code, unjGate, output);
        }
        CHECK(code == INST_EXIT_RESTART && inst_eq(unjGate, gate),
              "each restart is recorded at the gate that owes it");
        CHECK_EQ(unj_record_stop(), mode == 2 ? INST_EXIT_STEPS : INST_EXIT_RESTART,
                 "one arm, with the manual exit if arming fails");
        CHECK(unjIntents == 1 && unjArms == 1 &&
              !removedTree && !trayCleanupCalls && !cleanedSettings && !forgotDir,
              "the changing run never calls either finish phase while a restart is owed");
        CHECK(!!serviceSweep == (mode == 2) && !!otherSweep == (mode == 2) &&
              !!pfwSweep == (mode == 2) && !!ownNames == (mode == 2) &&
              unj.UasOnly == (mode == 2),
              "only combined service and file deferral passes the UAS gate");
        CHECK(genericKeptUas == (mode == 2) && cddbKeptUas == (mode == 2) &&
              !copySweeps && file_state(selectedPath) == 1 &&
              previousImageHash[0] && file_state(sweepXhci) == (mode != 2),
              "the other INF goes and UAS ownership and shared copies survive");
        ntRemovalFails = 0;
    }

    reset(1);
    opts.Uninstall = opts.Yes = 1;
    api.UninstallOem = fixture_sweep_oem;
    sweep_inf(sweepUas, pinnedUas);
    sweep_inf(sweepXhci, xhci);
    CHECK(remove_own_infs(1, 0) && file_state(sweepUas) == 1 &&
          file_state(sweepXhci) == 0, "keepUas skips exactly the UAS INF");

    for (mode = 0; mode < 6; mode++) {
        int code;

        reset(1);
        opts.Uninstall = opts.Yes = 1;
        api.SetCiParams = fixture_setup_marker;
        api.SetRegProp = fixture_reg_marker;
        unjManaged = unjUnattended = unj.UasOnly = 1;
        unjStopWhy = NULL;
        serviceSweep = copySweeps = 0;
        serviceMarked = mode == 0;
        uasService = mode == 1;
        if (mode == 2) {
            fx_add(image, oldHash);
        } else if (mode == 3) {
            strcpy(pendingDelete, image);
        } else if (mode == 4) {
            pendingReadFault = 1;
        }

        code = run_uninstall_nt();
        CHECK_EQ(code, mode == 5 ? INST_EXIT_DONE : INST_EXIT_RESTART,
                 "resume waits for actual service, SYS file and queue absence");
        CHECK(!!serviceSweep == (mode == 5) && !!copySweeps == (mode == 5) &&
              !queueDeletes, "only verified absence permits the resumed cleanup");
    }
    unjManaged = unjUnattended = unjArmFails = 0;
}

static void test_keep_uas_sweeps(void)
{
    static const char uas[] = "C:\\WIN\\System32\\drivers\\rdcuas.sys";
    static const char xhci[] = "C:\\WIN\\System32\\drivers\\rdcuxhci.sys";
    int i;

    reset(1);
    cddbFixture = 1;
    for (i = 0; i < 3; i++) {
        cddbFixtureRows[i] = 1;
    }
    fx_add(uas, oldHash);
    fx_add(xhci, oldHash);
    serviceMarked = 1;
    remove_services_and_files(1);
    CHECK(!uasServiceOpens && otherServiceOpens == INST_SVC_COUNT - 1 &&
          file_state(uas) == 1 && file_state(xhci) == 0,
          "the generic sweep skips only the UAS service and its SYS");

    svc_gone("rdcuas");
    CHECK(cddb_service_scrub(1) && cddbFixtureRows[0] &&
          !cddbFixtureRows[1] && cddbFixtureRows[2] && !uasServiceOpens,
          "keepUas protects its CDDB entry even when the service is marked gone");
    serviceMarked = 0;
    CHECK(cddb_service_scrub(0) && !cddbFixtureRows[0] && cddbFixtureRows[2],
          "the scrub removes the UAS entry after restart and keeps the foreign one");
    cddbFixture = 0;

    release_removal_fixture(INST_FN_GAMEPAD);
    opts.Uninstall = 1;
    padRename = 1;
    certMask = 3;
    certOwned = 2;
    strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
    strcpy(previousImageHash, oldHash);
    fx_add(selectedPath, oldHash);
    CHECK(fn_remove_release(0, 1) && !releaseSelection[INST_FN_GAMEPAD][0] &&
          !inStore && previousImageHash[0] && file_state(selectedPath) == 1 &&
          file_state(releaseList) == 1 && !mediaPurges && !certRemoves,
          "the other release is withdrawn while UAS ownership, media and trust stay");
}

static void stage_owned_row(int row, const char *inf)
{
    stagedRow = row;
    strcpy(stageName[0], inf);
    sprintf(stageData[0], "own %s oem1.inf", oldHash);
    stageCount = inStore = 1;
}

static void test_gamepad_inf_retirement(void)
{
    static char oldInf[] = "[Version]\r\nDriverVer=01/01/2001,0.1.2.0\r\n";
    static char newInf[] = "[Version]\r\nDriverVer=01/01/2001,0.1.3.0\r\n";
    static const char live[] = "C:\\WIN\\System32\\Drivers\\rdcupad.sys";
    enum { REBIND, REUSE, PRESENT, ABSENT, UNREADABLE, UNINSTALL, MIXED, PENDING };
    FNCTX current;
    int mode;

    for (mode = REBIND; mode <= PENDING; mode++) {
        int blocked = mode >= PRESENT && mode <= MIXED;

        reset(1);
        envNow.Major = 5;
        envNow.Minor = 1;
        releaseFixture = 1;
        memset(&current, 0, sizeof(current));
        current.Row = INST_FN_GAMEPAD;
        current.Mode = 'S';
        strcpy(current.Token, "12345678");
        strcpy(current.Hash, newHash);
        release_source(srcDir, INST_FN_GAMEPAD);
        join(current.From, sizeof(current.From), srcDir, "rdcupadx.inf");
        release_text(current.From, newInf, newHash);
        release_text("C:\\WIN\\INF\\oem1.inf", oldInf, oldHash);
        stage_owned_row(INST_FN_GAMEPAD, "rdcupadx.inf");
        devCount = 1;
        memset(devs, 0, 3 * sizeof(devs[0]));
        strcpy(devs[0].Id, "owned");
        strcpy(devs[0].Service, "rdcupad");
        strcpy(devs[0].InfPath, "oem1.inf");
        devs[0].InfPathState = devs[0].Present = 1;
        padLiveInf = "oem1.inf";
        fx_add(live, mode == REUSE ? newHash : oldHash);
        if (mode == REUSE) {
            padLiveInf = "oem41.inf";
            release_text("C:\\WIN\\INF\\oem41.inf", newInf, newHash);
            CHECK(fn_gamepad_media_hash(srcDir, current.ImageHash) &&
                  fn_gamepad_receipt("owned", current.ImageHash, 1),
                  "record a previously applied XP gamepad package");
        }
        if (mode >= PRESENT && mode <= MIXED) {
            devCount = mode == MIXED || mode == UNREADABLE ? 3 : 2;
            strcpy(devs[1].InfPath, "oem1.inf");
            devs[1].InfPathState = 1;
            devs[1].Present = mode == PRESENT;
            if (mode == MIXED) {
                devs[2] = devs[1];
                devs[2].Present = 1;
            }
            if (mode == UNREADABLE) {
                devs[2].InfPathState = -1;
            }
        }
        queueNt = mode == PENDING;
        CHECK_EQ(fn_gamepad_nt(&current), mode != PENDING,
                 "XP accepts the gamepad package");
        CHECK(devs[0].InfPathState == 1 &&
              inst_eq(devs[0].InfPath, mode == PENDING ? "oem1.inf" : "oem41.inf") &&
              padInstalls == (mode != REUSE),
              "XP records the live OEM name after verification or keeps the pending binding");
        if (mode == PENDING) {
            CHECK(flagRestart && inStore && stageCount && !flagSteps,
                  "an accepted restart keeps the old package");
            continue;
        }
        opts.Uninstall = mode == UNINSTALL;
        flagRestart = 1;
        CHECK_EQ(fn_retire_versions(&current), !blocked,
                 "a present, absent or unreadable reference defers retirement");
        CHECK(blocked ? inStore && stageCount : !inStore && !stageCount,
              "retirement keeps both the OEM INF and receipt only for device references");
        CHECK((strstr(output, "it is kept in the driver store") != NULL) ==
              blocked, "retirement logs a retained OEM INF");
        CHECK_EQ(flagSteps, blocked, "a retained reference sets flagSteps");
        CHECK_EQ(inst_exit_code(0, flagFailed, flagRestart, flagSteps),
                 blocked ? INST_EXIT_STEPS : INST_EXIT_RESTART,
                 "retained references require steps even when a restart is due");
    }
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
        CHECK_EQ(fn_unstage_row(stagedRow, "00000000", NULL, NULL, NULL, NULL, &gone),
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
            stale_fix_nt(binary, NULL);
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
            fx_add("C:\\LOCAL\\USBDRV\\98-ME\\rdcuas.sys", newHash);
            CHECK(sys_9x(INST_INF_UAS, "rdcuas.sys", 1, NULL, 0) &&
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
    static const char *const newInf = "C:\\RDC\\USBDRV\\storage\\RDC-STG\\rdcurtsm.inf";
    static const char *const newImage = "C:\\RDC\\USBDRV\\storage\\RDC-STG\\rdcumsc.sys";
    FNCTX next;
    int scenario, hold;
    int installed[INST_FN_COUNT];

    for (scenario = 0; scenario < 9; scenario++) {
        reset(scenario >= 7);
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
        if (scenario >= 7) {
            lastScanOk = devTruncated = scenario == 8;
            fn_initial(installed);
            CHECK(!fnRecoveryBlocked[INST_FN_REALTEK] &&
                  !strstr(output, "an interrupted update could not be recovered"),
                  "an incomplete scan does not block Realtek recovery");
            CHECK(retiringValue[0] && flagSteps &&
                  file_state(oldInf) == 1 && file_state(oldImage) == 1,
                  "Realtek recovery defers retirement until a complete scan");
            CHECK(clsKeepOld, "a deferred Realtek retirement keeps the old CLASS folder");
            lastScanOk = 1;
            devTruncated = 0;
            CHECK(fn_recover_row(INST_FN_REALTEK, &hold) && !retiringValue[0] &&
                  !file_state(oldInf) && !file_state(oldImage),
                  "a complete scan retries the deferred Realtek retirement");
        } else if (scenario >= 5) {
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
    fx_add("C:\\RDC\\" JRNW_PROGRAM, oldHash);
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && !uasRunCommand[0] &&
          !uasNoncePresent && !output[0], "a clean install has no disk check to withdraw");
    pdr_install();
    CHECK_EQ(bridgeRuns, 1, "a completed carried UAS parent can publish the bridge");
    CHECK(!uasRunWrites && !uasRunCommand[0] && !uasNoncePresent,
          "successful UAS placement writes no disk-check trigger or nonce");
    CHECK(flagSteps, "deferring the disk check preserves the INF preparation step");
    lastScanOk = 1;
    pdr_install();
    CHECK(strstr(output, "no UAS drive present: files placed") != NULL,
          "successful placement without a UAS devnode is reported");
    {
        static const char uas[] = "USB\\Class_08&SubClass_06&Prot_62\0";
        static const char bulk[] = "USB\\Class_08&SubClass_06&Prot_50\0";

        memset(devs, 0, sizeof(devs));
        devCount = 1;
        strcpy(devs[0].Id, "USB\\VID_1\\1");
        strcpy(devs[0].Service, "USBSTOR");
        devs[0].Present = 1;
        devs[0].Compat = bulk;
        devs[0].CompatBytes = sizeof(bulk);
        CHECK_EQ(uas_considered_9x(1), 0, "Bulk-Only is logged without a UAS match");
        CHECK(strstr(output, "Prot_50") && strstr(output, "driver USBSTOR"),
              "binding log records compatible ID and driver");
        devs[0].Compat = uas;
        devs[0].CompatBytes = sizeof(uas);
        CHECK_EQ(uas_considered_9x(1), 1, "present UAS compatible ID is considered");
        devs[0].RegOnly = 1;
        CHECK_EQ(uas_considered_9x(1), 0, "registry-only USB record is not present");
        CHECK(strstr(output, "UAS binding candidates: none") != NULL,
              "empty candidate list is logged");
    }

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
    inst_copy(line.Inf, inf, sizeof(line.Inf));
    return other_stage_nt(INST_SET_EXT, dir, &line, newHash);
}

static void test_mark_log(void)
{
    const char *log = "C:\\WIN\\system32\\LogFiles\\RdcUsb\\RDCUMARK.LOG";

    reset(1);
    fx_add(log, newHash);
    lastDirRemoved[0] = '\0';
    CHECK(mk_delete_log("C:\\WIN\\system32") && file_state(log) == 0 &&
          inst_eq(lastDirRemoved, "C:\\WIN\\system32\\LogFiles\\RdcUsb"),
          "the uninstall deletes the mark service's log and then its folder, not LogFiles");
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
            CHECK(!stage_nt_route(row, path, inf) && copies == 3 && !inStore &&
                  stageCount == 1 && inst_starts(stageData[0], "pending "),
                  "a SetupCopyOEMInf that fails every try leaves the pending record");
            CHECK(strstr(output, "try 3 of 3 failed (error 0x00000005)") != NULL,
                  "every failed try is logged with its raw error");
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
        case 7:
            failCopyTimes = 1;
            sleepCalls = waitCalls = 0;
            api.WaitInstall = fixture_wait_install;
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
            int expectedCopies = scenario == 6 ? 0 : scenario == 7 ? 2 : 1;
            CHECK(stage_nt_route(row, path, inf) && copies == expectedCopies &&
                  inStore == 2 && stageCount == 1 && inst_starts(stageData[0], "own "),
                  "absent or recoverable staging record produces the verified owned OEM copy");
            if (scenario == 7) {
                CHECK(strstr(output, "SetupCopyOEMInf try 1 of 3 failed (error 0x000000FF)") &&
                      !strstr(output, "try 2 of 3") && sleepCalls == 1 && waitCalls == 1,
                      "a failed first copy waits for the other installs and the retry succeeds");
                api.WaitInstall = NULL;
            }
            CHECK(stage_nt_route(row, path, inf) && copies == expectedCopies,
                  "the completed OEM stage is reused");
        }
    }
}

static int restage_fixture_store(const char *oem, void *alt, const char *locale,
                                 char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, restageOemChanged ? "oem2.inf" : "oem1.inf"),
          "restage verifies the store by OEM basename");
    inst_copy(path, "C:\\STORE\\rdcuas.inf", cap);
    return inStore != 0 && !restageStoreUnread;
}

static int restage_fixture_remove(const char *oem, DWORD flags, void *reserved)
{
    const DEVREC *d = &devs[0];

    (void)reserved;
    CHECK(restageRecords == 1 && inst_eq(oem, "oem1.inf") &&
          flags == INST_SUOI_FORCEDELETE, "the restage journal precedes removal");
    CHECK(inStore && devCount == 1 && d->Present && d->Runs && !d->Done &&
          d->InfPathState == 1 && inst_eq(d->InfPath, oem) &&
          restageDevCount == 1 && restageDevInf[0] == d->Inf &&
          inst_eq(restageDevId[0], d->Id) && inst_eq(restageOem[d->Inf], oem),
          "the still-bound device and its old OEM package are journalled before forced removal");
    inStore = 0;
    return 1;
}

static void ehci_pending_pair(const char *from, const char *to);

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
           UNREAD_STAGE, UNKNOWN_UAS, LATE_PHANTOM, STORE_CAT_ONLY,
           LATE_STORE_MATCH, LATE_STORE_UNREAD, LATE_OEM_CHANGE, INBOX_8, INBOX_81, INBOX_10 };
    const char *temp = "C:\\WIN\\TEMP\\uas-restage.tmp";

#if !HAVE_PINNED_UAS_RELEASE
    puts("SKIP signed x64 UAS auto-restage: pinned INF, SYS and CAT unavailable.");
#endif
    inst_sha256((const unsigned char *)uasInf, strlen(uasInf), infHash);
    for (scenario = TRAP; scenario <= INBOX_10; scenario++) {
        int trapped = scenario <= UNREAD_IMAGE || scenario == PHANTOM ||
                      scenario == UNOWNED_REF || scenario == NO_RUN_TRAP ||
                      scenario == LATE_PHANTOM || scenario == STORE_CAT_ONLY ||
                       (scenario >= LATE_STORE_MATCH && scenario <= LATE_OEM_CHANGE);
        reset(1);
        restageFixture = 1;
        envNow.Major = scenario == INBOX_10 ? 10 : 6;
        envNow.Minor = scenario == INBOX_8 ? 2 : scenario == INBOX_81 ? 3 : 0;
        instWindow = scenario % 2;
        instUnattended = !instWindow;
        envNow.Arch = INST_ARCH_AMD64;
        pkgFam = INST_FAM_NT64;
        strcpy(root, "C:\\PKG");
        api.StoreLocation = restage_fixture_store;
        api.UninstallOem = restage_fixture_remove;
        infText[INST_INF_UAS] = _strdup(uasInf);
        CHECK(infText[INST_INF_UAS] != NULL, "copy the UAS INF for this pass");
        if (infText[INST_INF_UAS] == NULL) {
            return;
        }
        strcpy(infRel[INST_INF_UAS], "rdcuas.inf");
        release_text("C:\\WIN\\INF\\oem1.inf",
                     scenario == FOREIGN_INF ?
                     "[Version]\r\nProvider=Another Vendor\r\n"
                     "[Install.Services]\r\nAddService=rdcuas,2,Service\r\n" :
                     trapped || scenario == STORE_MATCH ? uasInf : oldInf, infHash);
        release_text("C:\\PKG\\nt-x64\\rdcuas.inf", uasInf, infHash);
        release_text("C:\\STORE\\rdcuas.inf", uasInf, infHash);
        release_text("C:\\LOCAL\\rdcuas.inf", uasInf, infHash);
        fx_add("C:\\PKG\\nt-x64\\rdcuas.sys", sysHash);
        fx_add("C:\\PKG\\nt-x64\\rdcuas.cat", catHash);
        fx_add("C:\\STORE\\rdcuas.sys",
               scenario == STORE_MATCH || scenario == STORE_CAT_ONLY ? sysHash : oldHash);
        fx_add("C:\\STORE\\rdcuas.cat", scenario == STORE_CAT_ONLY ? oldHash : catHash);
        fx_add("C:\\LOCAL\\rdcuas.sys", sysHash);
        fx_add("C:\\LOCAL\\rdcuas.cat", catHash);
        fx_add(live, scenario == MATCH ? sysHash : oldHash);
        uasInclude = 1;
        memset(devs, 0, 2 * sizeof(devs[0]));
        if (scenario != UNKNOWN_UAS) {
            strcpy(selectedPath, "C:\\RDC\\CLASS\\rdcuas.inf");
            strcpy(selectedImageHash, oldHash);
        }
        devCount = 1;
        devs[0].Inf = INST_INF_UAS;
        devs[0].Present = devs[0].InfPathState = 1;
        strcpy(devs[0].Id, "UAS DEVICE");
        strcpy(devs[0].Service, scenario == FOREIGN_SERVICE ? "usbstor" :
                                scenario >= INBOX_8 ? "UASPStor" : "rdcuas");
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

        restage_scan_plan();
        CHECK((trapOem[INST_INF_UAS][0] != '\0') == trapped,
              "the same INF reports a trap only when store files differ");
        CHECK(autoRestage[INST_INF_UAS] ==
              (scenario == TRAP || scenario == BAD_CAT || scenario == STORE_MATCH ||
               scenario == OLDER_INF || scenario == PHANTOM || scenario == UNOWNED_REF ||
                scenario == NO_RUN_TRAP || scenario == UNREAD_STAGE ||
                scenario == LATE_PHANTOM || scenario == STORE_CAT_ONLY ||
                 (scenario >= LATE_STORE_MATCH && scenario <= LATE_OEM_CHANGE)),
              "Vista automatically requests restage only for a verified stale image");
        if (scenario == STORE_CAT_ONLY) {
            CHECK(trapOem[INST_INF_UAS][0] && envNow.Arch == INST_ARCH_AMD64,
                  "the pinned x64 UAS catalog alone can identify a store trap");
        }
        if (scenario >= INBOX_8) {
            CHECK(!inst_fn_for(INST_FN_UAS, &envNow) && !restage_requested(INST_INF_UAS) &&
                  !copies && inst_eq(devs[0].Service, "UASPStor"),
                  "Windows 8 through 10 keep inbox UASPStor outside the RDC UAS update");
        }
        devs[0].Runs = scenario != NO_RUN_TRAP;
        restage_trap_plan();
        if (scenario == LATE_PHANTOM) {
            /* The confirmed plan was runnable; the staging scan sees it unplugged. */
            restageUnplug = 1;
            CHECK(stage_nt(1U << INST_INF_UAS) && infTrap[INST_INF_UAS] &&
                  scanCalls == 1 && inStore && !restageRecords && !copies,
                  "automatic restage keeps the old package when a planned device disappears");
        }
        if (scenario >= LATE_STORE_MATCH && scenario <= LATE_OEM_CHANGE) {
            restageStoreChanged = scenario == LATE_STORE_MATCH;
            restageUnreadOnScan = scenario == LATE_STORE_UNREAD;
            restageOemChanged = scenario == LATE_OEM_CHANGE;
            if (restageOemChanged) {
                release_text("C:\\WIN\\INF\\oem2.inf", uasInf, infHash);
            }
            CHECK(stage_nt(1U << INST_INF_UAS) && infTrap[INST_INF_UAS] &&
                  scanCalls == 1 && inStore && !restageRecords && !copies,
                  "automatic restage skips a trap that changed or became unreadable");
        }
        if (scenario == PHANTOM || scenario == UNOWNED_REF || scenario == NO_RUN_TRAP) {
            CHECK(!strstr(output, "will replace the stored copy") &&
                  strstr(output, scenario == PHANTOM ? "plug it in" :
                                 instWindow ? "on the Components page" : "INSTALL.BAT /restage") &&
                  stage_nt(1U << INST_INF_UAS) && infTrap[INST_INF_UAS] &&
                  !restageRecords && !copies,
                  "automatic refusal explains how to proceed without promising removal");
        }
        if (scenario == TRAP || scenario == BAD_CAT) {
            opts.Restage = scenario == BAD_CAT;
            restageBadCat = scenario == BAD_CAT;
            CHECK(restageOk[INST_INF_UAS] && restage_requested(INST_INF_UAS) &&
                  stage_nt(1U << INST_INF_UAS) == !restageBadCat &&
                  copies == 1 && restageRecords == 1 &&
                  restageWrites == !restageBadCat,
                  "automatic and explicit trap routes verify all three signed UAS members");
            if (scenario == TRAP) {
                CHECK(strstr(output, "Setup: the stored oem1.inf was removed.") &&
                      !strstr(output, "/restage"),
                      "automatic trap removal names Setup");
                restage_settle();
                CHECK(restagePending[INST_INF_UAS],
                      "a matching OEM name on the still-bound device cannot settle the journal");
                devs[0].Done = restageInstalled = 1;
                devs[0].Runs = 0;
                restage_settle();
                CHECK(!restagePending[INST_INF_UAS] && auto_restage_group_covered(1),
                      "a settled automatic trap covers UAS after Windows reuses the OEM name");
                fnChoice.Tick[INST_FN_UAS] = groupStale[1] = carriesUas = 1;
                strcpy(uasStagedInf, "oem1.inf");
                fx_add(temp, sysHash);
                ehci_pending_pair("\\??\\C:\\WIN\\TEMP\\uas-restage.tmp",
                                  "!\\??\\C:\\WIN\\System32\\Drivers\\rdcuas.sys");
                fn_install_row(INST_FN_UAS);
                CHECK(uasQueued && flagRestart && !uasImageKept &&
                      !strstr(output, "its image could not be replaced"),
                      "the settled UAS route accepts an image queued by its reinstall");
            }
        }
        if (scenario == UNREAD_STAGE || scenario == OLDER_INF) {
            restageStoreUnread = scenario == UNREAD_STAGE;
            CHECK(stage_nt(1U << INST_INF_UAS) && copies == 1 && !restageRecords &&
                  infTrap[INST_INF_UAS] == restageStoreUnread &&
                  flagSteps == restageStoreUnread,
                  "a no-trap staged store read failure skips only its INF");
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
        { INST_INF_XHCI, 6, 0, "rdcuxhci", "rdcuhlpr.sys" },
        { INST_INF_XHCI, 6, 1, "rdcuxhci", "rdcuhlpr.sys" },
        { INST_INF_CM,   6, 0, "rdcucm",   "rdcucm.sys" },
        { INST_INF_CMF,  6, 0, "pci",      "rdcucm.sys" },
        { INST_INF_NET,  6, 0, "rdcunet",  "rdcunet.sys" },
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
        infText[slot] = _strdup(inf);
        CHECK(infText[slot] != NULL, "copy the controller INF for this pass");
        if (infText[slot] == NULL) {
            return;
        }
        strcpy(trapOem[slot], "oem5.inf");
        strcpy(devs[0].InfPath, trapOem[slot]);
        strcpy(devs[0].Service, cases[i].Service);
        strcpy(devs[0].Id, i == 0 ? "USB HUB" : "DEVICE");
        devs[0].Present = devs[0].InfPathState = devCount = 1;
        join(live, sizeof(live), "C:\\WIN\\System32\\Drivers", cases[i].Image);
        join(media, sizeof(media), pkgDir, cases[i].Image);
        fx_add(media, newHash);
        fx_add(live, oldHash);
        CHECK(auto_restage_needed(slot), "a Vista driver or helper mismatch requests automatic restage");
        if (inst_eq(cases[i].Image, "rdcuhlpr.sys")) {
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

static int restage_xhci_store(const char *oem, void *alt, const char *locale,
                              char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    CHECK(inst_eq(oem, "oem1.inf"), "read the owned XHCI store package");
    inst_copy(path, "C:\\STORE\\rdcuxhci.inf", cap);
    return 1;
}

/* The readback callers run verbatim. SetupAPI installation, port-switch
 * settings and rollback are outside these device and journal fixtures. */
static char changedId[1][INST_ID_CHARS], takeRunId[1][INST_ID_CHARS];
static char takeRunOld[1][32];
static int changedCount, changedState[1], changedReboot[1], changedInf[1];
static int takeRunCount, takeChecked, takeStopped, readbackRollbacks;
static int tunnelChanged, tunnelHint, hvciState, driverStartConfirmed;
static int pswInstalledOk, takeRestartNow, helperNoCopy, hlprInstalled;
static const char *takeSay;
static int readbackWindowsRestart;

static const INST_U32 *inf_version(int inf)
{
    return inf == INST_INF_UAS ? uasVersion : pkgVersion;
}

static const char *first_hw(const DEVREC *d) { return d->Id; }
static int dev_has_id(const DEVREC *d, const char *id)
{
    DEVIDS ids = dev_ids(d);
    return inst_eq(first_hw(d), id) ||
           inst_msz_has(ids.Hw, ids.HwBytes, id) ||
           inst_msz_has(ids.Compat, ids.CompatBytes, id);
}
static int psw_listed_id(const char *id) { (void)id; return 0; }
static int root_hub_below(const char *id, void *diag)
{ (void)id; (void)diag; return 1; }
static void take_results(void) {}
static void take_fail_line(const char *id, const char *old)
{ (void)id; (void)old; }
static void take_roll_back(int index) { (void)index; readbackRollbacks++; }

static int take_restore(const char *id, const char *inf, const char *svc,
                        const char *name)
{
    (void)name;
    CHECK(inst_eq(id, readbackId) && inst_eq(inf, xhciStagedInf),
          "upgrade installs the staged INF on the intended controller");
    inst_copy(devs[0].Service, svc, sizeof(devs[0].Service));
    takeRestartNow = readbackWindowsRestart;
    return 1;
}

static int upg_psw_carry(const char *id) { (void)id; return 0; }
static int upg_psw_after(const char *id, int owed, int restart)
{ (void)id; (void)owed; (void)restart; return 1; }
static int upg_prop(const char *id, int upper, const char *text,
                    char *buf, size_t cap)
{ (void)id; (void)upper; (void)text; (void)buf; (void)cap; return 0; }
static int inst_upgw_key_apply(const char *key, const char *text)
{ (void)key; (void)text; return 0; }
static int upg_uas_apply(const char *id, const char *inf, const char *data)
{ (void)id; (void)inf; (void)data; return 0; }
static const DEVREC *upg_dev_rec(const char *id) { return dev_by_id(id); }
static int upg_restore_nt(const char *id, const char *inf, int uas)
{ (void)id; (void)inf; (void)uas; return 0; }
static int upg_material_files(const char *id, const char *inf, int keep)
{ (void)id; (void)inf; (void)keep; return 0; }
static int upg_install_9x(const DEVREC *d, const char *path, int inf, const char *image)
{ (void)d; (void)path; (void)inf; (void)image; return INST_DI_OUT_FAILED; }
static int upg_version_now_ok(const char *id) { (void)id; return 0; }

#include "ext_eng_readback.h"

static DWORD readback_locate(DWORD *node, char *id, DWORD flags)
{
    (void)flags;
    *node = 1;
    return inst_eq(id, readbackId) ? INST_CR_SUCCESS : INST_CR_NO_SUCH_DEVNODE;
}

static DWORD readback_status(DWORD *status, DWORD *problem, DWORD node, DWORD flags)
{
    (void)flags;
    CHECK_EQ(node, 1, "read the changed controller status");
    *status = devs[0].Status;
    *problem = devs[0].Problem;
    return INST_CR_SUCCESS;
}

static int readback_entry_put(void *ctx, const char *name, const char *value)
{
    CHECK(inst_eq(name, "E0001"), "write the controller move journal entry");
    return inst_jrn_decode(value, (JRN_ENTRY *)ctx);
}

static int readback_entry_get(void *ctx, const char *name, char *buf, size_t cap)
{
    CHECK(inst_eq(name, "E0001"), "read the controller move journal entry");
    return inst_jrn_encode((const JRN_ENTRY *)ctx, buf, cap) ?
           JRN_PRESENT : JRN_UNREADABLE;
}

static int readback_target(void *ctx, int kind, const char *target,
                           char *buf, size_t cap)
{
    (void)ctx;
    CHECK(kind == JRN_K_DEVICE && inst_starts(target, readbackId),
          "journal reads the moved controller");
    return upg_binding(readbackId, buf, cap);
}

static int readback_durable(void *ctx, int kind, const char *target)
{
    (void)ctx; (void)kind; (void)target;
    return 1;
}

static void readback_setup(void)
{
    reset(1);
    envNow.Major = 6;
    envNow.Minor = 0;
    envNow.Arch = INST_ARCH_X86;
    memset(&devs[0], 0, sizeof(devs[0]));
    devCount = changedCount = takeRunCount = 1;
    devs[0].Present = 1;
    devs[0].Inf = changedInf[0] = INST_INF_XHCI;
    devs[0].VersionState = INST_VS_HAVE;
    memcpy(devs[0].Version, pkgVersion, sizeof(pkgVersion));
    inst_copy(devs[0].Id, readbackId, sizeof(devs[0].Id));
    inst_copy(devs[0].Service, UPG_SVC_OURS, sizeof(devs[0].Service));
    inst_copy(changedId[0], readbackId, sizeof(changedId[0]));
    inst_copy(takeRunId[0], readbackId, sizeof(takeRunId[0]));
    inst_copy(takeRunOld[0], UPG_SVC_THEIRS, sizeof(takeRunOld[0]));
    changedState[0] = 2;
    takeChecked = takeStopped = readbackRollbacks = hlprInstalled = 0;
    hlprStatus = INST_HLPR_STOPPED;
    fx_add("C:\\WIN\\System32\\Drivers\\rdcuhlpr.sys", oldHash);
}

static void test_helper_device_readback(void)
{
    static const struct {
        int VersionState, Older, WindowsRestart, Running, Accept;
    } cases[] = {
        { INST_VS_HAVE,   1, 0, 0, 0 },
        { INST_VS_ABSENT, 0, 0, 0, 0 },
        { INST_VS_HAVE,   0, 0, 0, 1 },
        { INST_VS_HAVE,   1, 1, 0, 1 },
        { INST_VS_HAVE,   0, 0, 1, 1 }
    };
    INST_HLPR_STATE before;
    unsigned int i;
    int load, line, result;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        readback_setup();
        devs[0].VersionState = cases[i].VersionState;
        if (cases[i].Older) {
            devs[0].Version[0] ^= 1;
        }
        if (cases[i].Running) {
            hlprStatus = INST_HLPR_RUNNING;
            devs[0].Status = INST_DN_STARTED;
        } else {
            devs[0].Status = INST_DN_HAS_PROBLEM;
            devs[0].Problem = 1;
        }
        hlpr_snapshot(&before, NULL);
        load = hlpr_observe(&before, 1, 0);
        CHECK_EQ(load, !cases[i].Running, "only a stopped helper needs a load");
        changedReboot[0] = (cases[i].WindowsRestart ? CHANGED_WINDOWS_RESTART : 0) |
                           (load ? CHANGED_HELPER_LOAD : 0);
        flagRestart |= cases[i].WindowsRestart;
        check_results();
        CHECK_EQ(!flagFailed, cases[i].Accept, "ordinary controller readback");
        if (cases[i].Running) {
            hlprInstalled = 1;
            result = nt_install_result();
            CHECK(!flagRestart && !hlprLoadValue && result == INST_EXIT_DONE &&
                  inst_final_hlpr(1, 0, result, hlprRestart, &line) == INST_EXIT_DONE &&
                  line == INST_FINAL_DONE, "Vista reinstall with a running helper finishes without restart");
        }
        flagFailed = 0;
        CHECK_EQ(take_check_new(), cases[i].Accept, "takeover controller readback");
        CHECK_EQ(readbackRollbacks, !cases[i].Accept, "only failed takeover readback rolls back");
    }
}

static void test_helper_upgrade_readback(void)
{
    static const struct {
        const char *Inf;
        int Problem, WindowsRestart, Accept;
    } cases[] = {
        { "oem8.inf",  1, 0, 0 },
        { "oem7.inf",  1, 0, 1 },
        { "oem7.inf", 52, 0, 0 },
        { "oem8.inf",  1, 1, 1 }
    };
    JRN_IO io;
    JRN journal;
    static JRN_ENTRY entry, stored;
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        readback_setup();
        readbackInf = cases[i].Inf;
        readbackWindowsRestart = cases[i].WindowsRestart;
        strcpy(xhciStagedInf, "C:\\WIN\\INF\\oem7.inf");
        inst_copy(devs[0].Service, UPG_SVC_THEIRS, sizeof(devs[0].Service));
        devs[0].Status = INST_DN_HAS_PROBLEM;
        devs[0].Problem = cases[i].Problem;
        api.Locate = readback_locate;
        api.Status = readback_status;
        memset(&io, 0, sizeof(io));
        io.Ctx = &stored;
        io.Put = readback_entry_put;
        io.Get = readback_entry_get;
        io.Flush = upg_op_flush_all;
        io.Apply = upg_dev_apply;
        io.Read = readback_target;
        io.Durable = readback_durable;
        memset(&journal, 0, sizeof(journal));
        journal.Io = &io;
        journal.State = JRN_S_OPEN;
        entry.Kind = JRN_K_DEVICE;
        sprintf(entry.Target, "%s|oem2.inf", readbackId);
        strcpy(entry.Former, UPG_SVC_THEIRS);
        strcpy(entry.New, UPG_SVC_OURS);

        CHECK_EQ(inst_jrn_change(&journal, &entry), cases[i].Accept,
                 "upgrade journal uses controller readback outcome");
        CHECK_EQ(stored.Mark, cases[i].Accept ? JRN_M_PENDING : JRN_M_INTENDED,
                 "only accepted upgrade readback is journalled pending");
        CHECK_EQ(journal.Restart, cases[i].Accept, "upgrade journal restart result");
        CHECK(inst_eq(devs[0].Service, UPG_SVC_OURS) &&
              devs[0].Problem == cases[i].Problem && upg_started(readbackId) == 0,
              "upgrade device has the installed service and remains unstarted");
        CHECK(hlprLoadValue != 0, "upgrade exercised the helper load marker");
    }
    api.Status = NULL;
    readbackInf = NULL;
}

static void test_helper_restart_recovery(void)
{
    static const char helper[] = "C:\\WIN\\System32\\Drivers\\rdcuhlpr.sys";
    static const char queued[] = "C:\\WIN\\System32\\Drivers\\rdcuhlpr.tmp\0"
                                 "!C:\\WIN\\System32\\Drivers\\rdcuhlpr.sys\0";
    INST_HLPR_STATE before;
    INST_HLPR_STATE after;
    int queue;

    reset(1);
    hlprState = 0;
    hlprStatus = INST_HLPR_UNREAD;
    hlpr_snapshot(&before, NULL);
    CHECK(before.Image == 0, "helper snapshot reads the system driver path");

    hlprState = 1;
    hlprStatus = INST_HLPR_STOPPED;
    fx_add(helper, oldHash);
    CHECK(hlpr_observe(&before, 1, 0) && hlprLoadValue && !hlprReplaceValue,
          "first device provisions the helper and keeps a load restart");
    hlpr_snapshot(&before, NULL);
    CHECK(before.BootConfig == 1 && before.Image == 1,
          "second device sees the helper provisioned by the first");
    CHECK(hlpr_observe(&before, 1, 0) && flagRestart,
          "second device's readback also waits for the helper");

    flagRestart = hlprRestart = hlprLoadPending = hlprLoadSaid = 0;
    hlpr_resume_restart();
    CHECK(hlprLoadPending && flagRestart &&
          strstr(output, "Restart Windows to load the RDC USB boot helper."),
          "a same-boot Setup rerun restores the explicit load restart step");
    CHECK(hlpr_observe(&before, 0, 0),
          "a recovered pending load still applies with no new provisioning");

    hlprStatus = INST_HLPR_UNREAD;
    flagRestart = hlprRestart = 0;
    CHECK(!hlpr_observe(&before, 1, 0) && !flagRestart,
          "unread helper status does not defer readback on a pending load");
    hlprStatus = INST_HLPR_RUNNING;
    hlpr_resume_restart();
    CHECK(!hlpr_observe(&before, 1, 0) && !flagRestart,
          "a confirmed running helper no longer owes a load");

    hlprLoadValue = hlprLoadPending = hlprLoadSaid = 0;
    hlpr_resume_restart();
    CHECK(!hlpr_observe(&before, 1, 0) && !flagRestart,
          "post-boot Setup has neither a marker nor a load restart");

    mediaHashFault = helper;
    hlpr_snapshot(&before, NULL);
    CHECK(before.Image == 1 && !before.HashValid,
          "hash failure leaves a known-present image");
    mediaHashFault = NULL;
    CHECK(!hlpr_observe(&before, 1, 0) && !hlprReplaceValue && !flagRestart,
          "only two successful hashes can establish replacement");
    hlpr_snapshot(&before, NULL);
    mediaHashFault = helper;
    CHECK(!hlpr_observe(&before, 1, 0) && !hlprReplaceValue && !flagRestart,
          "an unread post-install hash also cannot establish replacement");
    mediaHashFault = NULL;

    memcpy(ehciPending, queued, sizeof(queued));
    ehciPendingSize = sizeof(queued);
    CHECK(!hlpr_observe(&before, 1, 0) && hlprReplaceValue && flagRestart,
          "queued replacement requests restart without deferring device readback");
    flagRestart = hlprRestart = 0;
    ehciPendingSize = 0;
    hlpr_resume_restart();
    CHECK(flagRestart && !hlprLoadPending,
          "same-boot rerun restores replacement separately from load");

    reset(1);
    fx_add(helper, oldHash);
    hlprStatus = INST_HLPR_STOPPED;
    hlpr_snapshot(&before, NULL);
    CHECK(hlpr_observe(&before, 1, 0) && hlprLoadValue && flagRestart,
          "successful device install with a previously stopped helper still requests load");

    reset(1);
    hlprStatus = INST_HLPR_STOPPED;
    hlpr_snapshot(&before, NULL);
    fx_add(helper, oldHash);
    mediaHashFault = helper;
    CHECK(hlpr_observe(&before, 0, 0) && hlprLoadValue && !hlprReplaceValue,
          "a stopped registered helper with a restored image needs Load despite an unreadable hash");

    reset(1);
    hlprStatus = INST_HLPR_STOPPED;
    hlpr_snapshot(&before, NULL);
    CHECK(!hlpr_observe(&before, 1, 0) && !hlprLoadValue && !flagRestart,
          "successful install with no helper image cannot defer readback");
    hlprLoadValue = 1;
    hlpr_resume_restart();
    CHECK(!flagRestart && !hlpr_observe(&before, 1, 0),
          "a recovered Load marker requires a helper image");

    fx_add(helper, oldHash);
    hlprStartType = 3;
    hlprLoadValue = hlprLoadPending = 0;
    CHECK(!hlpr_observe(&before, 1, 0) && !hlprLoadValue && !flagRestart,
          "successful install with a non-boot helper cannot defer readback");
    hlprLoadValue = 1;
    hlpr_resume_restart();
    CHECK(!flagRestart && !hlpr_observe(&before, 1, 0),
          "a recovered Load marker requires boot-start configuration");

    reset(1);
    hlprStatus = INST_HLPR_STOPPED;
    hlpr_snapshot(&before, NULL);
    memcpy(ehciPending, queued, sizeof(queued));
    ehciPendingSize = sizeof(queued);
    fx_add("C:\\PKG\\rdcuhlpr.sys", newHash);
    fx_add("C:\\WIN\\System32\\Drivers\\rdcuhlpr.tmp", oldHash);
    CHECK(!hlpr_observe(&before, 1, 0) && !hlprLoadValue,
          "a queued image with the wrong bytes cannot support a helper load");
    fx_add("C:\\WIN\\System32\\Drivers\\rdcuhlpr.tmp", newHash);
    hlpr_snapshot(&after, NULL);
    CHECK(after.Image == 1 && !after.HashValid &&
          hlpr_observe(&before, 1, 0) && hlprLoadValue,
          "a verified queued replacement supplies a missing boot image");
    flagRestart = hlprRestart = hlprLoadPending = hlprLoadSaid = 0;
    hlpr_resume_restart();
    CHECK(hlprLoadSaid && hlpr_observe(&before, 0, 0),
          "a recovered Load marker accepts the verified queued image");

    for (queue = 0; queue <= 1; queue++) {
        reset(1);
        hlprStatus = INST_HLPR_RUNNING;
        hlprOwed = 1;
        groupVerdict[0] = INST_GROUP_OK;
        fx_add(helper, oldHash);
        fx_add("C:\\PKG\\rdcuhlpr.sys", newHash);
        mediaHashFault = helper;
        queueNt = queue;

        stale_files_nt();
        hlpr_snapshot(&after, NULL);
        CHECK(after.Image == 1 && !after.HashValid && flagChanged &&
              hlprReplaceValue && flagRestart && !hlprLoadValue,
              "stale helper repair keeps Replace despite an unreadable follow-up hash");
        CHECK(queue ? inst_eq(applyQueuedNt, helper) :
                      inst_eq(fx_file(helper)->sha, newHash),
              "the repair queued or moved the verified copy");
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
        envNow.Minor = major == 6 ? 0 : 1;
        api.StoreLocation = restage_xhci_store;
        infText[INST_INF_XHCI] = _strdup(owned);
        CHECK(infText[INST_INF_XHCI] != NULL, "copy the XHCI INF for this pass");
        if (infText[INST_INF_XHCI] == NULL) {
            return;
        }
        versionedUas = 1;
        memset(pkgVersion, 0, sizeof(pkgVersion));
        groupStale[0] = hlprOwed = 1;
        haveCm = tbInclude = 1;
        memset(d, 0, sizeof(*d));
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
        restageFixture = 1;
        restage_scan_plan();
        restageFixture = 0;
        CHECK(!trapUnknown[INST_INF_XHCI] && !trapOem[INST_INF_XHCI][0] &&
              restage_requested(INST_INF_XHCI) == (major == 6) &&
              auto_restage_group_covered(0) == (major == 6),
              "Vista covers a verified planned store install while XP uses the image path");
        if (major == 6) {
            const char *queued = "C:\\WIN\\TEMP\\pnp-copy.tmp";

            CHECK(stale_plan(0) == 0, "the Windows store route also covers the shared helper");
            d->Runs = 0;
            CHECK(!auto_restage_group_covered(0) && stale_plan(0) == 2,
                  "a no-trap request without a runnable device leaves both image repairs available");
            d->Runs = 1;
            release_text("C:\\WIN\\INF\\oem1.inf", "[Version]\r\nProvider=Foreign\r\n", oldHash);
            CHECK(!auto_restage_group_covered(0), "a no-trap foreign OEM INF supplies no coverage");
            release_text("C:\\WIN\\INF\\oem1.inf", owned, oldHash);
            CHECK(auto_restage_needed(INST_INF_XHCI), "the owned OEM INF proves a no-trap candidate");
            fx_add(queued, newHash);
            ehci_pending_pair("\\??\\C:\\WIN\\TEMP\\pnp-copy.tmp",
                              "!\\??\\C:\\WIN\\System32\\Drivers\\rdcuxhci.sys");
            CHECK(!auto_restage_needed(INST_INF_XHCI),
                  "Vista does not request another store install with a verified PnP copy pending");
            stale_fix_nt(live, NULL);
            CHECK(flagRestart && !flagChanged && !same_file(package, live),
                  "the image fallback does not queue over the verified PnP copy");
            flagRestart = 0;
            ehciPendingSize = 0;
        }
        autoRestage[INST_INF_XHCI] = 0;
        if (major == 6) {
            restageDevCount = 1;
            strcpy(restageDevId[0], d->Id);
            d->Runs = 0;
            restage_plan_runs(d);
            restage_print_device(d);
            CHECK(d->Runs && strstr(output, "Setup will reinstall it from this package."),
                  "the recorded restage device still runs and is named in the plan");
        }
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
            int helper = scenario == EQUAL || scenario == UNREAD ||
                         scenario == CONFLICT_EQUAL || scenario == UNREAD_ENTRY;
            int fails = scenario == LOCK_FAIL || scenario == CONFLICT_DIFF;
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
                if (scenario == UNREAD_ENTRY) {
                    CHECK(ehciInstalls == 1 && unlocks == 1 && !queue9x &&
                          fx_file(wininitIni)->state == -1 &&
                          !file_state("C:\\WIN\\System32\\Drivers\\rdcuehci.IN$") &&
                          same_file(media, live),
                          "9x leaves an unreadable WININIT entry and matching EHCI image intact");
                }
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
    refreshActive = refreshCancel = refreshHelperLost = refreshNoReadback = refreshWaits = 0;
    imageInf = imageInfShort = imageInfNewShort = imageInfMedia = imageInfSource = NULL;
    imageInfMoves = imageInfCopies = refreshUnavailable = refreshLoseInf = 0;
    refreshReplaceShared = refreshChangeDriver = refreshClearFails = 0;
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

static char serialPreviousInf[] =
#include "serial_previous_inf.h"
;
static char serialParentInf[] =
    "[Version]\r\nProvider=Retro Driver Consortium\r\nClass=MultiPortSerial\r\n"
    "ClassGuid=" INF_MULTIPORT_GUID "\r\nDriverVer=01/01/2099,0.2.0.0\r\n"
    "[Manufacturer]\r\nRDC=Models,NTx86\r\n"
    "[Models]\r\nManual=RDCUSER,RDCUSER\\MANUAL_SERIAL\r\nChip=RDCUSER,USB\\VID_9710&PID_7843\r\n"
    "[Models.NTx86]\r\nManual=RDCUSER,RDCUSER\\MANUAL_SERIAL\r\nChip=RDCUSER,USB\\VID_9710&PID_7843\r\n";
static char serialChildInf[] =
    "[Version]\r\nProvider=Retro Driver Consortium\r\nClass=Ports\r\n"
    "ClassGuid=" INF_PORTS_GUID "\r\nDriverVer=01/01/2001,0.2.0.0\r\n"
    "[Models]\r\nPort=RDCUSER,RDCUSER\\PORT\r\n";

static int serial_oem_copy(const char *inf, const char *media, DWORD method, DWORD flags,
                           char *outPath, DWORD cap, DWORD *needed, char **leaf)
{
    int child = inst_eq(inf_only_leaf(inf), "rdcuserc.inf");
    const char *oem = child ? serialOldToken[0] ? serialNextOem : serialChildOem : serialParentOem;
    char pnf[INST_PATH_CHARS];
    int i;

    (void)needed;
    CHECK(method == SPOST_PATH && flags == 0 && inst_eq(media, srcDir) &&
          othDriver != NULL && inst_starts(othDriver, "rdcuser\\Transactions\\"),
          "serial stage uses the immutable media and serial transaction");
    for (i = 0; i < stageCount && !inst_eq(stageName[i], inf_only_leaf(inf)); i++) {
    }
    CHECK(i < stageCount && inst_starts(stageData[i], "pending "),
          "the INF has its own pending receipt before copying");
    if (!child) {
        CHECK(file_state(serialChildOem) == 1 && stageCount == 2,
              "child staging completes before the parent can be refreshed");
    }
    copies++;
    if (child && serialCopyFail == 1) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if (serialOldToken[0]) {
        CHECK(file_state(serialChildOem) == 1 && !serial_old_token(othDriver),
              "different child stages in a new transaction while the old child is still in the store");
    }
    CHECK(CopyFileA(inf, oem, 0), "publish the INF under its own OEM name");
    own_variant(oem, ".pnf", pnf, sizeof(pnf));
    fx_add(pnf, newHash);
    inst_copy(outPath, inf_only_leaf(oem), cap);
    *leaf = outPath;
    return TRUE;
}

static int serial_oem_remove(const char *name, DWORD flags, void *reserved)
{
    char path[INST_PATH_CHARS], pnf[INST_PATH_CHARS];

    (void)reserved;
    CHECK(!flags && (inst_eq(name, "oem90.inf") || inst_eq(name, "oem91.inf")) &&
          !other_inf_named(name, 0), "remove only unused serial OEM INFs without force");
    CHECK(!serialPortsTable || selection[0] || serialPortsOwed,
          "serial ports table: a row with staging alone is marked before the staging goes");
    if (serialUnstageError) {
        SetLastError(ERROR_ACCESS_DENIED);
        return 0;
    }
    join(path, sizeof(path), "C:\\WIN\\INF", name);
    own_variant(path, ".pnf", pnf, sizeof(pnf));
    return fx_delete(pnf) && fx_delete(path);
}

static HDEVINFO serial_devices(const void *g, const char *e, HWND w, DWORD f)
{
    serialOpened++;
    return fixture_devices(g, e, w, f);
}

static BOOL serial_set_class(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD prop,
                              const BYTE *buf, DWORD size)
{
    (void)set; (void)data;
    CHECK(prop == SPDRP_CLASSGUID && size == sizeof(INF_MULTIPORT_GUID) &&
          inst_eq((const char *)buf, INF_MULTIPORT_GUID) && !serialReleased && serialReceiptFlushed,
          "set the adapter's class before reopening and before release");
    if (serialRefuse) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    serialClassSet = 1;
    return TRUE;
}

static BOOL serial_build(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    if (serialCompat) {
        CHECK(serialOpened == 1 && !serialClassSet && type == INST_SPDIT_COMPATDRIVER,
              "build a compatible list while the Ports binding exists");
    } else {
        CHECK(serialOpened >= 2 && serialClassSet && type == INST_SPDIT_CLASSDRIVER,
              "class list uses a reopened set after losing the Ports driver key");
    }
    return !serialFailBuild;
}

static BOOL serial_list_destroy(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == (serialCompat ? INST_SPDIT_COMPATDRIVER : INST_SPDIT_CLASSDRIVER),
          "destroy the selected driver list");
    return TRUE;
}

static BOOL serial_enum(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type, DWORD i,
                        SP_DRVINFO_DATA_A *drv)
{
    (void)set; (void)data; (void)type;
    if (i != 0) {
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }
    strcpy(drv->ProviderName, "Retro Driver Consortium");
    return TRUE;
}

static BOOL serial_detail(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_A *drv,
                          SP_DRVINFO_DETAIL_DATA_A *detail, DWORD bytes, DWORD *need)
{
    (void)set; (void)data; (void)drv; (void)bytes; (void)need;
    strcpy(detail->HardwareID, "RDCUSER\\MANUAL_SERIAL");
    return TRUE;
}

static BOOL serial_select(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_A *drv)
{
    (void)set; (void)data; (void)drv;
    return TRUE;
}

static BOOL serial_install(void)
{
    CHECK(!serialInstalled && serialReleased == (serialPeerPort != 1 && serialPeerPort != 2) &&
          file_state(serialChildOem) == 1, "stage the child and handle the old COM claim before install");
    CHECK(serialReceiptFlushed && (serialReceipt.Flags & INF_SERIAL_RELEASE_ATTEMPTED),
          "the released claim is durable before the install starts");
    if (serialFailInstall) {
        return FALSE;
    }
    serialInstalled = 1;
    return TRUE;
}

static BOOL serial_call(DI_FUNCTION fn, HDEVINFO set, SP_DEVINFO_DATA *data)
{
    (void)set; (void)data;
    if (serialCompat && fn == INST_DIF_SELECTBESTCOMPATDRV) {
        CHECK(serialReceiptFlushed && !serialReleased, "save the receipt before compatible selection");
        serialClassSet = 1;
        serialOther = serialCompat == 3;
        return TRUE;
    }
    CHECK(fn == DIF_INSTALLDEVICE && serialClassSet, "install the model in MultiPortSerial");
    return serial_install();
}

static int serial_update(HWND owner, const char *id, const char *inf, DWORD flags, BOOL *reboot)
{
    (void)owner; (void)inf;
    CHECK(inst_eq(id, "USB\\VID_9710&PID_7843") && flags == INST_INSTALLFLAG_FORCE &&
          !serialClassSet, "Newdev binds the offered MosChip ID directly");
    *reboot = serialPending != 0;
    serialUnreadable = serialPending;
    return serial_install();
}

static void serial_media_tag(char *dir, char *parent, char *child)
{
    static char pair[] = "rdcuser2.inf\r\nrdcuser.sys\r\nEND\r\n";
    static char set[] = "rdcuser2.inf\r\nrdcuser.sys\r\nrdcuserc.inf\r\nEND\r\n";
    static char x64[] = "rdcuser2.inf\r\nrdcuser.sys\r\nrdcuserc.inf\r\nrdcuser.cat\r\nEND\r\n";
    static const char *const members[] = { "rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf", "rdcuser.cat" };
    char path[INST_PATH_CHARS];
    INST_U32 tag = 0;
    int i;

    refresh_text("C:\\LOCAL\\rdcuser2.inf", parent);
    refresh_text("C:\\LOCAL\\rdcuser.sys", "archived image");
    refresh_text("C:\\LOCAL\\rdcuser.cat", "archived image");
    if (child != NULL) {
        refresh_text("C:\\LOCAL\\rdcuserc.inf", child);
    }
    for (i = 0; i < (child == NULL ? 2 : serialMediaX64 ? 4 : 3); i++) {
        join(path, sizeof(path), "C:\\LOCAL", members[i]);
        CHECK(tag_file(members[i], path, &tag), "compute the archived serial media tag");
    }
    local_copy_name(tag, applyArchiveTag, sizeof(applyArchiveTag));
    release_tagged(applyArchiveTag, child == NULL ? pair : serialMediaX64 ? x64 : set, "archived image", oldHash);
    join(dir, INST_PATH_CHARS, "C:\\LEGACY", applyArchiveTag);
    join(path, sizeof(path), dir, members[0]);
    refresh_text(path, parent);
    if (child != NULL) {
        join(path, sizeof(path), dir, members[2]);
        refresh_text(path, child);
    }
}

static void test_serial_nt_media(void)
{
    static char olderChild[] = "[Version]\r\nProvider=Retro Driver Consortium\r\n"
                               "DriverVer=01/01/2000,0.1.9.0\r\n[Port]\r\n";
    static char stampedChild[] =
        "[Version]\r\nProvider=Retro Driver Consortium\r\nClass=Ports\r\n"
        "ClassGuid=" INF_PORTS_GUID "\r\nDriverVer=01/01/2000,0.2.0.0\r\n"
        "[Models]\r\nPort=RDCUSER,RDCUSER\\PORT\r\n";
    char dir[INST_PATH_CHARS], list[INST_PATH_CHARS], path[INST_PATH_CHARS];
    const char *parent = "C:\\MEDIA\\rdcuser2.inf";
    const char *child = "C:\\MEDIA\\rdcuserc.inf";

    reset(1);
    serialNt = releaseFixture = 1;
    envNow.Major = 5;
    envNow.Minor = 1;
    envNow.Arch = INST_ARCH_X86;
    refresh_text(parent, serialParentInf);
    refresh_text(child, serialChildInf);
    refresh_text(serialOldBinding, serialPreviousInf);
    serial_media_tag(dir, serialPreviousInf, NULL);
    CHECK(fn_copy_inf(dir, applyArchiveTag, INST_FN_SERIAL) != NULL &&
          fn_apply_inf_nt(INST_FN_SERIAL, serialOldBinding, parent) == 1,
          "complete two-file serial media still proves the older parent binding");
    join(list, sizeof(list), dir, "RDCUINST.LST");
    fn_retire_media(INST_FN_SERIAL, NULL, 0);
    CHECK(!file_state(list), "old two-file serial media retires when unused");

    serial_media_tag(dir, serialParentInf, olderChild);
    refresh_text(serialChildOem, stampedChild);
    CHECK(fn_apply_inf_nt(INST_FN_SERIAL, serialChildOem, child) == 1,
          "the child binding can differ only in its DriverVer stamp");
    refresh_text(serialChildOem, olderChild);
    CHECK(fn_apply_inf_nt(INST_FN_SERIAL, serialChildOem, child) == 1,
          "a complete earlier media tag proves the different child INF");
    join(list, sizeof(list), dir, "RDCUINST.LST");
    fn_retire_media(INST_FN_SERIAL, NULL, 0);
    CHECK(file_state(list) == 1, "a still-staged child holds the archived media");
    join(path, sizeof(path), dir, "rdcuser.sys");
    fx_delete(path);
    CHECK(fn_apply_inf_nt(INST_FN_SERIAL, serialChildOem, child) != 1,
          "incomplete media cannot prove the older child binding");
    refresh_text(serialChildOem, "foreign child");
    CHECK(fn_apply_inf_nt(INST_FN_SERIAL, serialChildOem, child) != 1,
          "a foreign child does not pass the serial ownership check");
    fx_file(serialChildOem)->state = -1;
    CHECK(fn_apply_inf_nt(INST_FN_SERIAL, serialChildOem, child) == -1,
          "an unreadable child cannot be verified");

    reset(1);
    serialNt = releaseFixture = serialMediaX64 = 1;
    envNow.Major = 6;
    envNow.Minor = 1;
    envNow.Arch = INST_ARCH_AMD64;
    refresh_text(child, serialChildInf);
    serial_media_tag(dir, serialParentInf, olderChild);
    refresh_text(serialChildOem, olderChild);
    CHECK(fn_apply_inf_nt(INST_FN_SERIAL, serialChildOem, child) == 1,
          "a complete earlier 64-bit media tag proves the different child INF");
    serialMediaX64 = 0;
}

/* The adapter and its Ports child on 64-bit Vista and 7: two INFs of one
 * media folder, each its own driver store package. */
static int pairInstalls, pairBad, pairReboot, pairSibling;

static int pair_store(const char *oem, void *alt, const char *locale,
                      char *path, DWORD cap, DWORD *needed)
{
    (void)alt; (void)locale; (void)needed;
    inst_copy(path, inst_eq(oem, "oem41.inf") ? "C:\\OLDA\\rdcuser2.inf" :
              inst_eq(oem, "oem43.inf") ? "C:\\OLDC\\rdcuserc.inf" :
              pairSibling || inst_eq(oem, "oem42.inf") ? "C:\\STORE\\A\\rdcuser2.inf" :
              "C:\\STORE\\C\\rdcuserc.inf", cap);
    return 1;
}

static BOOL pair_stage(const char *inf, const char *media, DWORD type, DWORD flags,
                       char *dest, DWORD cap, DWORD *needed, char **leaf)
{
    int child = inst_eq(inf_only_leaf(inf), "rdcuserc.inf");
    char from[INST_PATH_CHARS], to[INST_PATH_CHARS];
    const char *members[3];
    int i;

    (void)type; (void)flags; (void)needed;
    members[0] = inf_only_leaf(inf);
    members[1] = "rdcuser.sys";
    members[2] = "rdcuser.cat";
    for (i = 0; i < 3; i++) {
        join(from, sizeof(from), media, members[i]);
        join(to, sizeof(to), child ? "C:\\STORE\\C" : "C:\\STORE\\A", members[i]);
        CHECK(CopyFileA(from, to, 0), "publish one serial store package");
    }
    if (child && pairBad) {
        fx_add("C:\\STORE\\C\\rdcuser.cat", oldHash);
    }
    inst_copy(dest, child ? "C:\\WIN\\INF\\oem44.inf" : "C:\\WIN\\INF\\oem42.inf", cap);
    CHECK(CopyFileA(inf, dest, 0), "publish the serial OEM INF");
    *leaf = dest + strlen("C:\\WIN\\INF\\");
    copies++;
    return TRUE;
}

static int pair_unstage(const char *oem, DWORD flags, void *reserved)
{
    char path[INST_PATH_CHARS];

    (void)reserved;
    CHECK(!flags, "undo a serial package without force");
    join(path, sizeof(path), "C:\\WIN\\INF", oem);
    imageRemoves++;
    return fx_delete(path);
}

static BOOL pair_install(HWND owner, HDEVINFO set, SP_DEVINFO_DATA *data,
                         SP_DRVINFO_DATA_W *driver, DWORD flags, BOOL *reboot)
{
    int child = inst_starts(refreshInstance, "RDCUSER\\PORT\\");

    (void)owner; (void)set; (void)data; (void)driver; (void)flags;
    CHECK(inst_eq(inf_only_leaf(refreshInf), child ? "rdcuserc.inf" : "rdcuser2.inf"),
          "each serial device installs from its own INF");
    CHECK(CopyFileA("C:\\RDC\\rdcuser.sys", "C:\\WIN\\System32\\Drivers\\rdcuser.sys", 0),
          "the install copies the shared image");
    strcpy(devs[child].InfPath, child ? "oem44.inf" : "oem42.inf");
    *reboot = pairReboot;
    pairInstalls |= 1 << child;
    return TRUE;
}

static void test_serial_x64_pair(void)
{
    static char oldA[] = "[Version]\r\nDriverVer = 01/01/2001,0.1.0.0\r\n[Adapter]\r\n";
    static char newA[] = "[Version]\r\nDriverVer = 01/01/2002,0.1.1.0\r\n[Adapter]\r\n";
    static char oldC[] = "[Version]\r\nDriverVer = 01/01/2001,0.1.0.0\r\n[Child]\r\n";
    static char newC[] = "[Version]\r\nDriverVer = 01/01/2002,0.1.1.0\r\n[Child]\r\n";
    static const char inf[] = "C:\\RDC\\rdcuser2.inf";
    int bad, minor, result;

    for (minor = 0; minor <= 1; minor++) {
        for (bad = 0; bad <= 3; bad++) {
            reset(1);
            envNow.Major = 6;
            envNow.Minor = minor;
            envNow.Arch = INST_ARCH_AMD64;
            strcpy(srcDir, "C:\\RDC");
            applyImagePath = "System32\\Drivers\\rdcuser.sys";
            refresh_text(inf, newA);
            refresh_text("C:\\RDC\\rdcuserc.inf", newC);
            fx_add("C:\\RDC\\rdcuser.sys", newHash);
            fx_add("C:\\RDC\\rdcuser.cat", newHash);
            refresh_text("C:\\WIN\\INF\\oem41.inf", oldA);
            refresh_text("C:\\OLDA\\rdcuser2.inf", oldA);
            refresh_text("C:\\WIN\\INF\\oem43.inf", oldC);
            refresh_text("C:\\OLDC\\rdcuserc.inf", oldC);
            fx_add("C:\\WIN\\System32\\Drivers\\rdcuser.sys", oldHash);
            devCount = 2;
            memset(devs, 0, 2 * sizeof(devs[0]));
            strcpy(devs[0].Id, "1");
            strcpy(devs[1].Id, "RDCUSER\\PORT\\1");
            strcpy(devs[0].Service, "rdcuser");
            strcpy(devs[1].Service, "rdcuser");
            strcpy(devs[0].InfPath, "oem41.inf");
            strcpy(devs[1].InfPath, "oem43.inf");
            devs[0].InfPathState = devs[0].Present = 1;
            devs[1].InfPathState = devs[1].Present = 1;
            refreshCalls = refreshBuilt = refreshSelected = refreshReleased = 0;
            pairInstalls = 0;
            pairRebind = 1;
            pairBad = bad == 1 || bad == 2;
            pairReboot = bad == 2;
            pairSibling = bad == 3;
            api.StoreLocation = pair_store;
            api.CopyOem = pair_stage;
            api.UninstallOem = pair_unstage;
            api.GetDiParams = refresh_get_di;
            api.CallCi = refresh_call_ci;
            s98dev.SetDi = refresh_set_di;
            s98dev.Build = refresh_build;
            s98dev.Destroy = refresh_release;
            s98dev.GetSelW = refresh_get_selected;
            s98dev.DiInstall = pair_install;
            opts.List = 1;
            fn_apply_image(INST_FN_SERIAL, inf, NULL);
            CHECK(strstr(output, "rdcuser.sys: Setup would update the installed driver.") != NULL &&
                  !strstr(output, "could not check") && !copies,
                  "64-bit serial preview reads both packages");
            opts.List = 0;
            result = fn_apply_image(INST_FN_SERIAL, inf, NULL);
            if (bad == 2) {
                CHECK(result == 2 && flagFailed && pairInstalls == 1 && copies == 2 &&
                      imageRemoves == 1 && file_state("C:\\WIN\\INF\\oem42.inf") == 1 &&
                      !file_state("C:\\WIN\\INF\\oem44.inf"),
                      "a pending restart keeps the adapter's package and withdraws the failed child's");
                continue;
            }
            if (bad) {
                CHECK(result == -1 && flagFailed && pairInstalls == 1 && copies == 2 &&
                      imageRemoves >= 1 && inst_eq(devs[1].InfPath, "oem43.inf") &&
                      !file_state("C:\\WIN\\INF\\oem44.inf"),
                      "a child package that does not verify leaves the child and is withdrawn");
                continue;
            }
            CHECK(result == 1 && !flagFailed && copies == 2 && pairInstalls == 3 &&
                  !imageRemoves && inst_eq(devs[0].InfPath, "oem42.inf") &&
                  inst_eq(devs[1].InfPath, "oem44.inf"),
                  "64-bit serial rebinds the adapter and its child, each from its own package");
            CHECK(fn_apply_image(INST_FN_SERIAL, inf, NULL) == 1 && copies == 2 && !flagFailed,
                  "64-bit serial current packages verify without staging again");
        }
    }
    pairRebind = pairReboot = pairSibling = 0;
}

static void test_serial_media_scope(void)
{
    refresh_reset(1);
    releaseFixture = 1;
    refresh_text("C:\\MEDIA\\rdcumidi.inf", serialParentInf);
    refresh_text("C:\\MEDIA\\rdcuser2.inf", serialChildInf);
    refresh_dev(1, "C:\\MEDIA\\rdcumidi.inf", 1);
    CHECK(fn_media_unused(INST_FN_MIDI, "C:\\MEDIA", "rdcumidi.inf", 0),
          "a non-OEM basename alias does not change MIDI media retirement");
    refresh_text("C:\\WIN\\INF\\oem41.inf", serialParentInf);
    refresh_dev(1, "oem41.inf", 1);
    CHECK(!fn_media_unused(INST_FN_MIDI, "C:\\MEDIA", "rdcumidi.inf", 0),
          "MIDI media is retained for a bound OEM INF");
    refresh_dev(1, "C:\\MEDIA\\rdcuser2.inf", 1);
    CHECK(!fn_media_unused(INST_FN_SERIAL, "C:\\MEDIA", "rdcuser2.inf", 0),
          "the serial basename alias protects serial media");
    refresh_end();
}

static void test_serial_nt(void)
{
    static const char servicePath[] = "System32\\Drivers\\rdcuser.sys";
    static const char parentInf[] = "C:\\MEDIA\\rdcuser2.inf";
    static const char childInf[] = "C:\\MEDIA\\rdcuserc.inf";
    static const char hint[] = "Remove the USB serial adapter in Device Manager and run uninstall again.";
    static const char withdrawHint[] = "Remove the USB serial adapter in Device Manager and run Setup again.";
    static const char hw[] = "USB\\VID_9710&PID_7843\0";
    FNCTX current, moved;
    int scenario;

    for (scenario = 0; scenario < 28; scenario++) {
        refresh_reset(1);
        serialNt = txFixture = releaseFixture = 1;
        envNow.Major = 5;
        envNow.Minor = scenario == 1 ? 0 : 1;
        envNow.Arch = INST_ARCH_X86;
        stagedRow = INST_FN_SERIAL;
        transactionOpen = ERROR_FILE_NOT_FOUND;
        installDirStatus = ERROR_SUCCESS;
        installDir = "C:\\LEGACY";
        strcpy(srcDir, "C:\\MEDIA");
        fnChoice.Tick[INST_FN_SERIAL] = 1;
        api.CopyOem = serial_oem_copy;
        api.UninstallOem = scenario == 1 ? NULL : serial_oem_remove;
        api.GetClassDevs = serial_devices;
        api.Destroy = fixture_destroy;
        api.EnumInfo = api.GetInstanceId = fixture_api_present;
        api.GetDiParams = refresh_get_di;
        api.SetRegProp = serial_set_class;
        api.CallCi = serial_call;
        api.UpdateDriver = serial_update;
        s98dev.SetDi = refresh_set_di;
        s98dev.Build = serial_build;
        s98dev.Destroy = serial_list_destroy;
        s98dev.EnumDrv = serial_enum;
        s98dev.Detail = serial_detail;
        s98dev.Select = serial_select;
        serialRefuse = scenario == 2 || scenario == 5 || scenario == 8 ||
                       scenario == 9 || scenario == 10 || scenario == 11 || scenario == 14 ||
                       scenario == 20 || scenario == 21;
        serialFailBuild = scenario == 6;
        serialFailInstall = scenario == 7 || scenario == 19;
        serialSettingReadError = scenario == 15;
        serialDriverReadError = scenario == 16;
        serialPortReadError = scenario == 17;
        serialPortDeleteError = scenario == 18;
        serialReleaseError = scenario == 19;
        serialReceiptRefuse = scenario == 12;
        serialPending = scenario == 5;
        serialCopyFail = scenario == 4 ? 2 : 0;
        serialPortName = 1;
        refresh_text(parentInf, serialParentInf);
        refresh_text(childInf, serialChildInf);
        release_text("C:\\MEDIA\\rdcuser.sys", "new", newHash);
        fx_add("C:\\WIN\\System32\\Drivers\\rdcuser.sys", newHash);
        applyImagePath = servicePath;
        refresh_text(serialOldBinding, serialPreviousInf);
        devCount = 1;
        refresh_dev(1, "oem11.inf", scenario != 1);
        strcpy(devs[0].Service, "rdcuser");
        if (scenario == 3 || scenario == 5) {
            devs[0].Hw = hw;
            devs[0].HwBytes = sizeof(hw);
        }
        if (scenario >= 22 && scenario <= 24) {
            serialCompat = scenario - 21;
            api.UpdateDriver = NULL;
            devs[0].Hw = hw;
            devs[0].HwBytes = sizeof(hw);
            refresh_text("C:\\WIN\\INF\\oem93.inf", "foreign");
        }
        if (scenario >= 25) {
            serialPeerPort = scenario - 24;
            devCount = 2;
            refresh_dev(2, "", scenario != 26);
            devs[1].RegOnly = scenario == 26;
            stepsText[0] = '\0';
            stepsCapture = 1;
        }
        CHECK(inf_only_owned(INST_FN_SERIAL, serialOldBinding),
              "Windows 2000 recognizes the shipped Ports INF by digest alone");
        if (scenario == 13) {
            devCount = 0;
        }
        fn_install_row(INST_FN_SERIAL);
        if (scenario >= 25) {
            stepsCapture = 0;
        }
        if (scenario == 13) {
            static char changedChild[] = "[Version]\r\nSignature=\"$Windows NT$\"\r\n; changed child\r\n";

            CHECK(fn_record(INST_FN_SERIAL, "test", "Selection", &current) &&
                  stageCount == 1 && file_state(serialChildOem) && copies == 1,
                  "the child-only transaction fixture starts with committed child staging");
            strcpy(serialOldToken, current.Token);
            strcpy(serialOldStage, stageData[0]);
            stageCount = 0;
            transactionOpen = ERROR_FILE_NOT_FOUND;
            refresh_text(childInf, changedChild);
            fn_install_row(INST_FN_SERIAL);
            CHECK(fn_record(INST_FN_SERIAL, "test", "Selection", &moved) &&
                  !inst_eq(moved.Token, serialOldToken) && inst_eq(moved.Hash, current.Hash) &&
                  !flagFailed && !flagSteps && copies == 2 && !serialOldStage[0] &&
                  !file_state(serialChildOem) && same_file(serialNextOem, childInf),
                  "a child-only change commits and retires the old unused child");
            continue;
        }
        if (scenario == 4) {
            CHECK(flagFailed && !serialInstalled && !file_state(serialChildOem) &&
                  !stageCount && !selection[0] && !intent[0] && fnRecovered,
                  "failed child staging rolls back the unpublished selection and new OEM copy");
            continue;
        }
        CHECK(fn_record(INST_FN_SERIAL, "test", "Selection", &current) &&
              current.Mode == 'C' && stageCount == 2,
              "the serial row keeps its parent and child receipts after refresh");
        if (scenario >= 22) {
            if (scenario == 23 || scenario == 24) {
                CHECK(serialClassSet && !serialInstalled && !serialReleased &&
                      (scenario != 23 || (flagSteps && serialReceiptPresent)),
                      "compatible selection refuses an unreadable or different binding");
            } else {
                CHECK(serialInstalled && !serialReceiptPresent && !serialPortName &&
                      !flagSteps && serialReleased == (scenario == 22 || scenario == 27),
                      "install after compatible class change or handle the peer COM claim");
                if (scenario == 25 || scenario == 26) {
                    CHECK((serialReceipt.Flags & INF_SERIAL_RELEASE_ATTEMPTED) &&
                          strstr(stepsText, "skipping release of COM5; check PortName on 2."),
                          "protecting a peer COM claim records and logs the attempt");
                    stepsText[0] = '\0';
                }
            }
            continue;
        }
        if (scenario >= 15 && scenario <= 17) {
            CHECK(flagSteps && !serialReceiptPresent && !serialInstalled &&
                  !serialClassSet && !serialReleased && serialPortName &&
                  strstr(output, "the installed INF could not be updated"),
                  "incomplete snapshot leaves the adapter and its COM claim alone");
            continue;
        }
        if (scenario == 18) {
            CHECK(flagSteps && serialReceiptPresent && serialPortName && serialSetCount == 2,
                  "PortName failure interrupts completion after carrying settings");
            serialPortDeleteError = 0;
            flagSteps = flagRestart = 0;
            inf_only_refresh_nt(INST_FN_SERIAL, parentInf, NULL);
            CHECK(flagRestart && !flagSteps && !serialReceiptPresent &&
                  !serialPortName && serialSetCount == 2,
                  "resumed completion requests restart with settings already written");
            continue;
        }
        if (scenario == 20 || scenario == 21) {
            int gone;

            opts.Uninstall = scenario == 21;
            fnChoice.Tick[INST_FN_SERIAL] = 0;
            if (opts.Uninstall) {
                CHECK(fn_write(INST_FN_SERIAL, "Selection", NULL),
                      "withdrawal fixture has staging and receipts only");
            }
            serialUnstageError = serialKeepEmptyRow = 1;
            serialPortsTable = 1;
            flagSteps = 0;
            if (opts.Uninstall) {
                CHECK(!fn_remove_row(INST_FN_SERIAL), "uninstall fails while staging is held");
            } else {
                fn_install_row(INST_FN_SERIAL);
            }
            CHECK(flagSteps && serialReceiptPresent, "failed withdrawal keeps the serial receipt");
            CHECK(serialPortsTable && !serialPortsDeletes,
                  "serial ports table: kept while the withdrawal is held");
            serialUnstageError = 0;
            opts.List = 1;
            for (gone = 0; gone <= 1; gone++) {
                /* The adapter is still bound through another copy, then gone. */
                strcpy(devs[0].Service, gone ? "" : "rdcuser");
                output[0] = '\0';
                if (opts.Uninstall) {
                    /* The uninstall's own preview. */
                    fn_remove_release(1, 0);
                    fn_remove_all(0);
                    CHECK(strstr(output, "rdcuser: would be removed.") != NULL,
                          "the uninstall preview names the serial row");
                } else {
                    fn_remove_row(INST_FN_SERIAL);
                }
                CHECK(serialPortsTable && !serialPortsDeletes && stageCount &&
                      serialReceiptPresent &&
                      strstr(output, gone ?
                             "Services\\rdcuser\\RdcUsbSerialPorts would be removed." :
                             "RdcUsbSerialPorts: kept; 1 still uses the driver.") != NULL,
                      "serial ports table: /list says what the withdrawal would do and changes nothing");
            }
            opts.List = 0;
            CHECK(fn_serial_ports_there(), "the table is read back after /list");
            if (!opts.Uninstall) {
                /* A readable record whose INF copy changed since. */
                FX_FILE kept = *fx_file(current.Path);

                refresh_text(current.Path, "changed since the record");
                opts.List = 1;
                output[0] = '\0';
                fn_remove_release(1, 0);
                CHECK(strstr(output, "rdcuser: kept; recovery remains.") != NULL &&
                      strstr(output, "RdcUsbSerialPorts") == NULL && serialPortsTable,
                      "serial ports table: /list does not name it with a copy the uninstall refuses");
                opts.List = 0;
                *fx_file(current.Path) = kept;
            }
            if (opts.Uninstall) {
                opts.List = 1;
                output[0] = '\0';
                journalInfo = ERROR_ACCESS_DENIED;
                fn_remove_release(1, 0);
                CHECK(strstr(output, "rdcuser: kept; recovery remains.") != NULL &&
                      strstr(output, "RdcUsbSerialPorts") == NULL,
                      "serial ports table: /list does not name it with a row it cannot read");
                journalInfo = ERROR_SUCCESS;
                output[0] = '\0';
                strcpy(selection, "not a record");
                flagSteps = 0;
                fn_remove_release(1, 0);
                CHECK(strstr(output, "RdcUsbSerialPorts") == NULL && serialPortsTable && !flagSteps &&
                      strstr(output, "rdcuser: kept; recovery remains.") != NULL &&
                      strstr(output, "rdcuser: would be removed.") == NULL,
                      "serial ports table: /list does not name it with a record the uninstall refuses");
                opts.List = 0;
                output[0] = '\0';
                fn_remove_release(1, 0);
                CHECK(strstr(output, "rdcuser: kept; recovery remains.") != NULL &&
                      strstr(output, "rdcuser: would be removed.") == NULL,
                      "the uninstall confirmation keeps a row whose record it refuses");
                selection[0] = '\0';
                opts.List = 0;
            }
            strcpy(devs[0].Service, "rdcuser");
            CHECK(fn_serial_ports_remove() && serialPortsTable && !serialPortsDeletes,
                  "serial ports table: kept while a device uses a driver this row does not own");
            devs[0].Service[0] = '\0';
            if (opts.Uninstall) {
                serialPortsOwed = 0;
                serialOwedFail = 1;
                CHECK(!fn_remove_row(INST_FN_SERIAL) && stageCount == 2 && serialPortsTable,
                      "serial ports table: an unsaved mark stops before the staging goes");
                serialOwedFail = 0;
            }
            /* A refused delete keeps the row, so the next run retries: by
             * its Selection at untick, by the owed mark where staging was
             * all the row had. */
            serialPortsError = ERROR_ACCESS_DENIED;
            flagSteps = 0;
            if (opts.Uninstall) {
                serialReceiptPresent = 0;
                CHECK(!fn_remove_row(INST_FN_SERIAL), "uninstall fails while the table is refused");
            } else {
                fn_install_row(INST_FN_SERIAL);
            }
            CHECK(flagSteps && serialPortsTable && !stageCount &&
                  serialPortsOwed == opts.Uninstall && !selection[0] == opts.Uninstall &&
                  fn_remove_needed(INST_FN_SERIAL) &&
                  strstr(output, "RdcUsbSerialPorts: could not be removed (error 5)") != NULL,
                  "serial ports table: a refused delete keeps the row for a retry");
            serialPortsError = ERROR_SUCCESS;
            if (opts.Uninstall) {
                CHECK(fn_remove_all(1) && serialPortsTable && serialPortsDeletes == 1,
                      "serial ports table: the final cleanup does not visit the serial row");
                CHECK(fn_remove_row(INST_FN_SERIAL), "no-Selection uninstall retries");
            } else {
                fn_install_row(INST_FN_SERIAL);
            }
            CHECK(!serialReceiptPresent && !serialKeepEmptyRow &&
                  !fn_remove_needed(INST_FN_SERIAL),
                  "successful withdrawal clears receipts and prunes the row");
            CHECK(!serialPortsTable && serialPortsDeletes == 2 && !serialPortsOwed &&
                  strstr(output, "Services\\rdcuser\\RdcUsbSerialPorts: removed.") != NULL,
                  "serial ports table: removed with the serial row");
            continue;
        }
        if (scenario == 2 || scenario >= 5) {
            if (scenario == 14) {
                INF_SERIAL_MOVE move;

                serialClassSet = 1;
                CHECK(inf_only_serial_receipt(devs[0].Id, &move, 0) == 1 &&
                      inf_only_serial_release(&devs[0], &move) && !serialInstalled,
                      "interrupt just after the released claim was saved, before calling install");
            }
            if (scenario == 12) {
                CHECK(flagSteps && !serialReceiptPresent && !serialInstalled &&
                      !serialClassSet && !serialReleased && serialPortName &&
                      strstr(output, "the installed INF could not be updated"),
                      "refused receipt prevents all adapter changes");
                continue;
            }
            CHECK(serialReceiptPresent && serialReceiptFlushed && serialPortName &&
                  !serialSetCount, "interruption leaves the flushed receipt and old PortName");
            if (scenario == 5) {
                CHECK(serialInstalled && serialReleased == 1 && flagRestart && !flagSteps,
                      "restart pending does not finish an unreadable new binding");
            } else {
                CHECK(flagSteps && !serialInstalled &&
                      serialClassSet == (scenario == 6 || scenario == 7 || scenario == 14 || scenario == 19) &&
                      serialReleased == (scenario == 7 || scenario == 14 || scenario == 19),
                      "receipt records the state at failure before the retry");
            }
            serialRefuse = serialFailBuild = serialFailInstall = serialUnreadable = 0;
            devs[0].Service[0] = '\0';
            if (scenario == 5) {
                flagSteps = 0;
                serialFailInfRead = serialInfReads + 1;
                inf_only_refresh_nt(INST_FN_SERIAL, parentInf, NULL);
                CHECK(flagSteps && serialReceiptPresent && !serialSetCount,
                      "indeterminate live binding keeps the receipt and reports a step");
                flagSteps = 0;
                serialFailInfRead = serialInfReads + 2;
                inf_only_refresh_nt(INST_FN_SERIAL, parentInf, NULL);
                CHECK(!flagSteps && !serialReceiptPresent && serialSetCount == 2 &&
                      serialInfReads + 1 == serialFailInfRead,
                      "one live InfPath read completes the candidate binding");
                continue;
            }
            if (scenario == 11) {
                CHECK(fn_unstage_versions(INST_FN_SERIAL, NULL) &&
                      fn_write(INST_FN_SERIAL, "Selection", NULL) &&
                      fn_remove_needed(INST_FN_SERIAL),
                      "receipt-only row still needs uninstall");
                serialKeepEmptyRow = 1;
            }
            if (scenario == 14 || scenario == 19) {
                devs[0].RegOnly = 1;
                devs[0].Present = 0;
                serialMissingInfPath = 1;
            }
            if (scenario == 8) {
                serialOther = 1;
                refresh_text("C:\\WIN\\INF\\oem93.inf", "foreign");
            } else if (scenario == 9) {
                devCount = 0;
            } else if (scenario == 10) {
                fnChoice.Tick[INST_FN_SERIAL] = 0;
            } else if (scenario == 11) {
                opts.Uninstall = 1;
            }
            opts.List = 1;
            inf_only_refresh_nt(INST_FN_SERIAL, parentInf, NULL);
            CHECK(serialReceiptPresent, "/list leaves the serial receipt");
            opts.List = 0;
            flagChanged = flagSteps = flagFailed = flagRestart = 0;
            if (opts.Uninstall) {
                fn_remove_row(INST_FN_SERIAL);
            } else {
                fn_install_row(INST_FN_SERIAL);
            }
            CHECK(!serialReceiptPresent, "retry or withdrawal clears the receipt");
            if (scenario == 11) {
                CHECK(!serialKeepEmptyRow && !fn_remove_needed(INST_FN_SERIAL),
                      "uninstall prunes the receipt-only row");
                CHECK(!flagSteps && serialPortsDeletes == 1 && !serialPortsTable &&
                      strstr(output, "RdcUsbSerialPorts: removed.") == NULL &&
                      strstr(output, "RdcUsbSerialPorts: could not") == NULL,
                      "serial ports table: an absent table is no error");
            }
            if (scenario <= 7 || scenario == 14 || scenario == 19) {
                CHECK(serialInstalled && !serialPortName && serialReleased == 1 &&
                      serialSetCount == 2 && flagRestart && !flagSteps &&
                      memcmp(serialNewValues, serialOldValues, sizeof(serialOldValues)) == 0,
                      "retry finishes the move and carries the saved settings without releasing twice");
            } else {
                CHECK(!serialInstalled && serialPortName && !serialReleased,
                      "discarding a receipt leaves the adapter alone");
            }
            continue;
        }
        CHECK(serialInstalled && serialPortName == 0 && serialReleased == 1 &&
              serialSetCount == 2 && flagRestart &&
              memcmp(serialNewValues, serialOldValues, sizeof(serialOldValues)) == 0,
              "carry the three settings and restart only for changes to the new driver key");
        CHECK(serialOpened == (scenario == 3 ? 0 : 2),
              "manual refresh reopens the device set and Newdev takes the hardware model");
        if (scenario == 0) {
            devCount = 2;
            memset(&devs[1], 0, sizeof(devs[1]));
            strcpy(devs[1].Id, "RDCUSER\\PORT\\1");
            strcpy(devs[1].Service, "rdcuser");
            strcpy(devs[1].InfPath, "oem90.inf");
            devs[1].InfPathState = devs[1].Present = 1;
            refreshBinding[2] = "oem90.inf";
            flagChanged = flagRestart = flagSteps = flagFailed = 0;
            output[0] = '\0';
            fn_install_row(INST_FN_SERIAL);
            CHECK(!flagSteps && !flagFailed && !flagRestart && !flagChanged && copies == 2,
                  "a second run quietly verifies the bound parent, child and staged receipts");
            refreshToken = current.Token;
            moved = current;
            strcpy(moved.Token, inst_eq(current.Token, "01234567") ? "76543210" : "01234567");
            strcpy(moved.From, parentInf);
            fnChoice.Tick[INST_FN_SERIAL] = 0;
            CHECK(fn_unstage_versions(INST_FN_SERIAL, &moved) && stageCount == 2 &&
                  inst_eq(stageName[0], "rdcuserc.inf") && inst_starts(stageData[0], "own ") &&
                  !strstr(output, withdrawHint),
                  "retirement keeps the old child ownership without a withdrawal hint");
            output[0] = '\0';
            fn_install_row(INST_FN_SERIAL);
            CHECK(flagSteps && stageCount == 2 && strstr(output, "kept; recovery remains") &&
                  strstr(output, withdrawHint) && !strstr(output, hint),
                  "unticking a bound row keeps its staging and gives the Setup hint");
            output[0] = '\0';
            opts.Uninstall = 1;
            CHECK(!fn_unstage_versions(INST_FN_SERIAL, NULL) && stageCount == 2 &&
                  file_state(serialChildOem) == 1 && file_state(serialParentOem) == 1 &&
                  strstr(output, hint) && !strstr(output, withdrawHint),
                  "in-use serial INFs and receipts stay with the uninstall hint");
            devCount = 0;
            CHECK(fn_unstage_versions(INST_FN_SERIAL, NULL) && stageCount == 0 &&
                  !file_state(serialChildOem) && !file_state(serialParentOem) &&
                  !file_state("C:\\WIN\\INF\\oem90.pnf") && !file_state("C:\\WIN\\INF\\oem91.pnf"),
                  "retry removes both unused OEM INFs and their PNF files");
        }
        if (scenario == 1) {
            opts.Uninstall = 1;
            devCount = 0;
            refreshToken = current.Token;
            CHECK(fn_unstage_versions(INST_FN_SERIAL, NULL) && stageCount == 0 &&
                  !file_state(serialChildOem) && !file_state(serialParentOem) &&
                  !file_state("C:\\WIN\\INF\\oem90.pnf") &&
                  !file_state("C:\\WIN\\INF\\oem91.pnf"),
                  "Windows 2000 withdraws the two INFs and PNFs without the uninstall API");
        }
        if (scenario == 3) {
            int waits = refreshWaits;

            inf_only_refresh_nt(INST_FN_SERIAL, parentInf, NULL);
            CHECK(refreshWaits == waits, "serial without a receipt tests eligibility before the wait point");
            fx_delete(serialChildOem);
            serialCopyFail = 1;
            flagFailed = 0;
            output[0] = '\0';
            fn_install_row(INST_FN_SERIAL);
            CHECK(flagFailed && selection[0] && serialReleased == 1 &&
                  !strstr(output, "rdcuser: completed"),
                  "reuse reports a failed child restage without refreshing the parent");
            serialCopyFail = 0;
            flagFailed = 0;
            fn_install_row(INST_FN_SERIAL);
            CHECK(fn_record(INST_FN_SERIAL, "test", "Selection", &moved) &&
                  inst_eq(moved.Token, current.Token) && !flagFailed &&
                  serialReleased == 1 && same_file(serialChildOem, childInf),
                  "reuse can resolve a pending child receipt for the same digest");
        }
    }
    refresh_end();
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
        for (scenario = 0; scenario < 19; scenario++) {
            refresh_reset(1);
            envNow.Major = scenario == 5 || scenario == 7 || scenario == 18 ? 6 : 5;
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
            refresh_dev(5, "usbser.inf", 0);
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
            if (scenario == 0) {
                int count = devCount;
                int waits = refreshWaits;

                refresh_dev(1, "oem12.inf", 1);
                inf_only_refresh_nt(row, proposed, NULL);
                CHECK(refreshWaits == waits, "non-serial refresh tests eligibility before the wait point");
                refresh_dev(1, "oem11.inf", 1);
                devCount = count;
            }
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
                devs[0].Present = scenario != 14 && scenario != 18;
                devs[0].RegOnly = !devs[0].Present;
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
                CHECK(refreshCalls == 2 && stageCount == (scenario == 15 || scenario == 16) &&
                      flagSteps == (scenario == 16) && flagRestart == (scenario == 15),
                      "NT refreshes absent bindings and preserves failed or pending bindings");
                if (scenario == 14 || scenario == 18) {
                    CHECK(inst_eq(devs[0].InfPath, "oem41.inf") && !stageCount,
                          "readback verifies the absent binding before retiring the old INF");
                }
                if (scenario == 15 || scenario == 16) {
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

static int refresh_update_calls, refreshManualForeign;
static DWORD refreshUpdateError, refreshInstallError;
static int refreshManualSets, refreshManualModel, refreshManualPerInstance;

static BOOL refresh_manual_set_di(HDEVINFO set, SP_DEVINFO_DATA *data,
                                  SP_DEVINSTALL_PARAMS_A *ip)
{
    CHECK(!!(ip->FlagsEx & INST_DI_FLAGSEX_NO_CLASSLIST_NODE_MERGE) ==
          (envNow.Minor >= 1 && (!refreshManualPerInstance || refreshBuilt != 0)),
          "only XP and later set the no-merge flag for the by-hand class list");
    return refresh_set_di(set, data, ip);
}

static HDEVINFO refresh_manual_devices(const void *g, const char *e, HWND w, DWORD f)
{
    refreshManualSets++;
    return fixture_devices(g, e, w, f);
}

static void refresh_manual_destroy(HDEVINFO set)
{
    (void)set;
    refreshManualSets--;
    SetLastError(ERROR_INVALID_FUNCTION);
}

static BOOL refresh_manual_build(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == (DWORD)(refreshManualPerInstance && !refreshBuilt ?
                   INST_SPDIT_COMPATDRIVER : INST_SPDIT_CLASSDRIVER) &&
          inst_eq(refreshInf, "C:\\RDC\\CLASS\\rdcumidi.inf"),
          "build the instance's driver list from the verified package's long path");
    refreshBuilt++;
    return TRUE;
}

static BOOL refresh_manual_release(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type)
{
    (void)set; (void)data;
    CHECK(type == (refreshManualPerInstance && !refreshReleased ?
                   INST_SPDIT_COMPATDRIVER : INST_SPDIT_CLASSDRIVER),
          "release the instance's driver list");
    refreshReleased++;
    SetLastError(ERROR_INVALID_FUNCTION);
    return TRUE;
}

static BOOL refresh_manual_enum(HDEVINFO set, SP_DEVINFO_DATA *data, DWORD type,
                                DWORD index, SP_DRVINFO_DATA_A *node)
{
    (void)set; (void)data;
    CHECK(type == INST_SPDIT_CLASSDRIVER && node->cbSize == sizeof(*node),
          "enumerate only the staged class list");
    if (index >= 2) {
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }
    node->Index = index;
    strcpy(node->ProviderName, index && refreshManualForeign ? "Foreign" : "Retro Driver Consortium");
    return TRUE;
}

static BOOL refresh_manual_detail(HDEVINFO set, SP_DEVINFO_DATA *data,
                                  SP_DRVINFO_DATA_A *node, SP_DRVINFO_DETAIL_DATA_A *detail,
                                  DWORD size, DWORD *needed)
{
    (void)set; (void)data; (void)needed;
    CHECK(detail->cbSize == sizeof(*detail) && size >= sizeof(*detail),
          "read the primary hardware ID from the class node");
    strcpy(detail->HardwareID, node->Index ? "RDCUMIDI_BY_HAND" : "USB\\Class_01");
    return TRUE;
}

static BOOL refresh_manual_select(HDEVINFO set, SP_DEVINFO_DATA *data, SP_DRVINFO_DATA_A *node)
{
    (void)set; (void)data;
    CHECK(node->Index == 1 && !refreshManualForeign,
          "the manual refresh selects the by-hand ID, skipping the generic class model");
    refreshManualModel = node->Index;
    refreshSelected++;
    return TRUE;
}

static BOOL refresh_manual_call(DI_FUNCTION fn, HDEVINFO set, SP_DEVINFO_DATA *data)
{
    if (refreshManualPerInstance && fn == INST_DIF_SELECTBESTCOMPATDRV) {
        SetLastError(INST_ERROR_NO_COMPAT_DRIVERS);
        return FALSE;
    }
    if (refreshInstallError != 0) {
        CHECK(fn == DIF_INSTALLDEVICE && refreshSelected == 1 && refreshManualModel == 1,
              "manual install failure is reported after selecting the by-hand model");
        SetLastError(refreshInstallError);
        return FALSE;
    }
    if (refreshManualPerInstance && fn == DIF_INSTALLDEVICE) {
        BOOL restart;
        CHECK(refreshBuilt == 2 && refreshSelected == 1 && refreshManualModel == 1,
              "install the by-hand node after the compatible list finds no driver");
        return refresh_install(refreshInstance, refreshInf, &restart);
    }
    return refresh_call_ci(fn, set, data);
}

static BOOL refresh_update_driver(HWND owner, const char *hw, const char *path,
                                  DWORD flags, BOOL *reboot)
{
    (void)owner;
    CHECK(inst_eq(hw, "1") && flags == INST_INSTALLFLAG_FORCE,
          "Newdev uses the verified instance's hardware ID");
    refresh_update_calls++;
    if (refreshUpdateError != 0) {
        SetLastError(refreshUpdateError);
        return FALSE;
    }
    return refresh_install("1", path, reboot);
}

static int refresh_remove_oem(const char *name, DWORD flags, void *reserved)
{
    char path[INST_PATH_CHARS];

    join(path, sizeof(path), "C:\\WIN\\INF", name);
    return store_remove(name, flags, reserved) && fx_delete(path);
}

static void test_xp_function_inf_refresh(void)
{
    static const char old[] = "C:\\WIN\\INF\\oem11.inf";
    static const char selected[] = "C:\\RDC\\CLASS\\rdcumidi.inf";
    static char older[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
                          "DriverVer=01/01/2000,0.1.0.0\r\n";
    static char offered[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
                            "DriverVer=01/01/2001,0.1.1.0\r\n";
    static char newer[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
                          "DriverVer=01/01/2002,0.1.1.0\r\n";
    static const char models[] = "[Manufacturer]\r\n%Provider%=Models,NTx86.5.1\r\n"
                                 "[Models]\r\n%Generic%=RDCUMIDI,USB\\Class_01\r\n"
                                 "[Models.NTx86.5.1]\r\n";
    static const char generic[] = "%Generic%=RDCUMIDI,USB\\Class_01\r\n";
    static const char byHand[] = "%Manual%=RDCUMIDI,RDCUMIDI_BY_HAND\r\n";
    enum { OWNED, FOREIGN, UNVERIFIED, NEWER, FAILURE, SHARED_ID, UNREAD_BINDING,
           MANUAL, MANUAL_ONLY, NO_MANUAL, FOREIGN_OLD, FOREIGN_MODEL, MANUAL_FAIL,
           MANUAL_UNREAD, MANUAL_SHARED, MANUAL_NO_ID, MANUAL_WIN2000 };
    int scenario;

    for (scenario = OWNED; scenario <= MANUAL_WIN2000; scenario++) {
        FNCTX current;
        char hash[65], backup[INST_PATH_CHARS] = "C:\\RDC\\CLASS\\unused.bak";
        int manual = scenario >= MANUAL;
        int perInstance = scenario == MANUAL_SHARED || scenario == MANUAL_NO_ID;
        int selectManual = scenario == MANUAL || scenario == MANUAL_ONLY ||
                           scenario == MANUAL_FAIL || scenario == MANUAL_UNREAD ||
                           perInstance || scenario == MANUAL_WIN2000;
        int buildManual = selectManual || scenario == FOREIGN_MODEL;
        int onlyManual = scenario == MANUAL_ONLY || scenario == FOREIGN_OLD;
        char package[512];
        int moved = scenario == OWNED || scenario == SHARED_ID ||
                    scenario == MANUAL || scenario == MANUAL_ONLY ||
                    perInstance || scenario == MANUAL_WIN2000;
        int owed = !moved && scenario != UNVERIFIED;

        sprintf(package, "%s%s%s%s", offered,
                scenario == MANUAL_WIN2000 ? "[Manufacturer]\r\n%Provider%=Models\r\n[Models]\r\n" : models,
                onlyManual ? "" : generic, manual && scenario != NO_MANUAL ? byHand : "");
        refresh_reset(1);
        envNow.Major = 5;
        envNow.Minor = scenario == MANUAL_WIN2000 ? 0 : 1;
        envNow.Arch = INST_ARCH_X86;
        refreshManualPerInstance = perInstance;
        refresh_update_calls = refreshManualSets = 0;
        refreshManualModel = -1;
        refreshManualForeign = scenario == FOREIGN_MODEL;
        refreshUpdateError = manual ? 0xE0000203UL : 0;
        refreshInstallError = scenario == MANUAL_FAIL ? 5 : 0;
        refreshNoReadback = scenario == MANUAL_UNREAD;
        refreshOriginal = "rdcumidi.inf";
        refreshName = scenario != UNVERIFIED;
        refreshFail = scenario == FAILURE;
        refreshReboot = 1;
        api.UpdateDriver = refresh_update_driver;
        api.UninstallOem = refresh_remove_oem;
        inStore = 1;
        refresh_dev(1, scenario == NEWER ? old : "oem11.inf", 1);
        if (scenario == SHARED_ID) {
            refresh_dev(2, "oem12.inf", 1);
            refresh_text("C:\\WIN\\INF\\oem12.inf", refreshForeign);
            devs[1].Compat = "1\0";
            devs[1].CompatBytes = sizeof("1\0");
            api.GetDiParams = refresh_get_di;
            api.CallCi = refresh_call_ci;
            s98dev.SetDi = refresh_set_di;
            s98dev.Build = refresh_build;
            s98dev.Destroy = refresh_release;
        }
        if (scenario == MANUAL_SHARED) {
            refresh_dev(2, "oem12.inf", 1);
            refresh_text("C:\\WIN\\INF\\oem12.inf", refreshForeign);
            devs[1].Compat = "1\0";
            devs[1].CompatBytes = sizeof("1\0");
        }
        if (manual) {
            api.GetClassDevs = refresh_manual_devices;
            api.Destroy = refresh_manual_destroy;
            api.GetDiParams = refresh_get_di;
            api.CallCi = refresh_manual_call;
            s98dev.SetDi = refresh_manual_set_di;
            s98dev.Build = refresh_manual_build;
            s98dev.Destroy = refresh_manual_release;
            s98dev.EnumDrv = refresh_manual_enum;
            s98dev.Detail = refresh_manual_detail;
            s98dev.Select = refresh_manual_select;
        }
        if (scenario != MANUAL_NO_ID) {
            devs[0].Hw = "1\0";
            devs[0].HwBytes = sizeof("1\0");
        }
        strcpy(devs[0].Service, "rdcumidi");
        refresh_text(old, scenario == FOREIGN || scenario == FOREIGN_OLD ? refreshForeign :
                          scenario == NEWER ? newer : older);
        refresh_text(selected, package);
        refresh_text(refreshOem, package);
        memset(&current, 0, sizeof(current));
        current.Row = INST_FN_MIDI;
        current.Mode = 'S';
        strcpy(current.Token, "12345678");
        join(current.Path, sizeof(current.Path), "C:\\LEGACY", fn_folder(current.Row));
        join(current.Path, sizeof(current.Path), current.Path, "rdcumidi.inf");
        refresh_text(current.Path, package);
        strcpy(current.From, selected);
        CHECK(other_hash(selected, current.Hash) == 1, "hash the current MIDI package");
        txFixture = 1;
        installDir = toolDir;
        installDirStatus = ERROR_SUCCESS;
        fn_encode(&current, selection);
        sprintf(xpRefreshReceipt, "own %s oem41.inf", current.Hash);
        if (scenario != UNVERIFIED) {
            stagedRow = current.Row;
            stageCount = inStore = 1;
            strcpy(stageName[0], refreshOriginal);
            CHECK(other_hash(old, hash) == 1, "hash the previous OEM copy");
            sprintf(stageData[0], "own %s oem11.inf", hash);
        }
        flagRestart = 1; /* Another driver already requires restart in xp-upg. */
        CHECK(fn_finish(&current, backup, "commit") && !flagSteps,
              "commit leaves retirement to the binding refresh");
        if (scenario == UNREAD_BINDING) {
            refreshBinding[1] = "oem99.inf";
        }
        fn_notify_io(&current);
        if (scenario == UNREAD_BINDING) {
            CHECK(flagSteps && strstr(output, "rdcumidi.inf: 1: the INF binding could not be read.") &&
                  !strstr(output, "(null)"), "an unreadable image binding logs its INF name");
            continue;
        }
        CHECK_EQ(refresh_update_calls, scenario == OWNED || scenario == FAILURE ||
                 (manual && !perInstance && scenario != MANUAL_ONLY && scenario != FOREIGN_OLD),
                 "Newdev requires an older owned binding and skips a manual-only INF");
        if (manual) {
            CHECK(refreshBuilt == (unsigned)(buildManual + perInstance) &&
                  refreshReleased == refreshBuilt &&
                  refreshManualSets == 0 && refreshSelected == (unsigned)selectManual &&
                  refreshManualModel == (selectManual ? 1 : -1),
                  "manual refresh selects only the by-hand model and releases both lists");
            CHECK((strstr(output, "SetupAPI error 0x00000005") != NULL) ==
                  (scenario == MANUAL_FAIL), "log the manual install error before cleanup");
            CHECK((strstr(output, "SetupAPI error 0xE0000203") != NULL) ==
                  (scenario == NO_MANUAL || scenario == FOREIGN_MODEL),
                  "log a missing or foreign by-hand model as no driver selected");
        }
        CHECK(inst_eq(refreshBinding[1], moved ? "oem41.inf" :
                      scenario == NEWER ? old : "oem11.inf"),
              "only a successful owned INF refresh changes the live binding");
        CHECK(inStore == !moved && file_state(old) == !moved &&
              stageCount == owed && flagSteps == owed,
              "retirement removes the old receipt and OEM copy after successful readback");
        if (scenario == SHARED_ID) {
            CHECK(refreshCalls == 2 && refreshBuilt == 1 && refreshReleased == 1 &&
                  inst_eq(refreshBinding[2], "oem12.inf"),
                  "a peer sharing the ID requires the instance-specific install");
        }
        if (scenario == MANUAL_SHARED) {
            CHECK(refreshCalls == 2 && inst_eq(refreshBinding[2], "oem12.inf"),
                  "the by-hand fallback leaves the foreign peer alone");
        }
        CHECK((strstr(output, "the installed INF could not be updated.") != NULL) ==
              (scenario == FAILURE || (manual && owed && scenario != FOREIGN_OLD)),
              "an update failure reports the INF");
        CHECK_EQ(inst_exit_code(0, flagFailed, flagRestart, flagSteps),
                 owed ? INST_EXIT_STEPS : INST_EXIT_RESTART,
                 "XP returns restart-only when no INF step is owed");
    }
    refresh_end();
}

static void test_inf_only_9x(void)
{
    static char refreshMedia[] = "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
                                 "[SourceDisksNames]\r\n1=%Disk%,,,\r\n";
    char local[INST_PATH_CHARS], other[INST_PATH_CHARS], name[64];
    char list[INST_PATH_CHARS], listText[INST_PATH_CHARS];
    const char *offer;
    int row, scenario;

    for (row = 0; row < INST_FN_COUNT; row++) {
        if (!(row < INST_CLS_COUNT && !instCls[row].Nt) && row != INST_FN_REALTEK) {
            continue;
        }
        for (scenario = 0; scenario < 15; scenario++) {
            refresh_reset(0);
            pkgFam = INST_FAM_9X;
            envNow.Minor = row == 0 || row == INST_FN_REALTEK ? 10 : 90;
            fnChoice.Tick[row] = scenario != 4;
            strcpy(root, "C:\\PKG");
            strcpy(srcDir, toolDir);
            sprintf(name, "Retro Driver Consortium%s", inf_only_name(row));
            join(other, sizeof(other), "C:\\WIN\\INF\\OTHER", name);
            refresh_dev(1, name, 1);
            refresh_dev(2, name, 1);
            refresh_dev(3, "usbprint.inf", 1);
            refresh_dev(4, name, 0);
            refresh_text(other, scenario == 5 ? refreshForeign : refreshOld);
            CHECK(pkg_path(inf_only_name(row), local, sizeof(local)), "9x fixture has media");
            if (row == INST_FN_REALTEK) {
                if (scenario == 7) { continue; }
                refresh_text(local, scenario == 6 ? refreshOld : refreshNew);
                join(local, sizeof(local), srcDir, inf_only_name(row));
                refresh_text(local, refreshNew);
            } else {
                offer = fn_9x_offer(row);
                refresh_text(local, refreshMedia);
                flat_join(local, sizeof(local), srcDir, offer);
                if (!project_offer_9x(offer, local)) {
                    CHECK(0, "stage and publish the INF-only offer");
                    continue;
                }
                if (scenario == 6) { refresh_text(local, refreshMedia); }
                if (scenario != 7) {
                    join(list, sizeof(list), srcDir, INST_FLAT_LIST);
                    sprintf(listText, "USBDRV\\98-ME\\%s\r\nEND\r\n", strrchr(offer, '\\') + 1);
                    refresh_text(list, listText);
                }
            }
            if (scenario == 3) {
                refresh_text(other, fx_file(local)->bytes);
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
                refresh_text(other, fx_file(local)->bytes);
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
                CHECK(!refreshCalls && !refreshPending[1][0] && !refreshPending[3][0] &&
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
                    refreshCalls = flagRestart = 0;
                    refreshClearFails = 1;
                    CHECK(!inf_only_refresh_9x(row, local) && flagSteps && !refreshCalls &&
                          !flagRestart && refreshPending[1][0] && refreshPending[2][0],
                          "failure to clear verified restart receipts is reported without jobs");
                    refreshClearFails = flagSteps = 0;
                    CHECK(inf_only_refresh_9x(row, local) && !refreshCalls && !flagRestart &&
                          !refreshPending[1][0] && !refreshPending[2][0],
                          "a current owned binding clears restart receipts without another job");
                }
                if (scenario == 2) {
                    refreshCalls = refreshFail9x = 0;
                    flagSteps = 0;
                    inf_only_refresh_9x(row, local);
                    CHECK(!refreshCalls && !flagSteps && !refreshPending[2][0],
                          "a live binding to the current shared INF needs no retry");
                }
            } else {
                CHECK(!refreshCalls, "9x skips an identical, unselected or unverified INF");
            }
        }
    }
    refresh_reset(0);
    imageInf = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuser9.inf";
    imageInfRow = INST_FN_SERIAL;
    refresh_dev(1, "RETROD~4.INF", 1);
    strcpy(refreshPending[1], "RETROD~4.INF");
    CHECK(!fnChoice.Tick[INST_FN_SERIAL], "serial is unticked for install cleanup");
    cls_install();
    CHECK(!refreshPending[1][0] && !refreshCalls,
          "install clears the unticked serial row's pending INF receipt");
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
    int truncated;
    const char *deferred = "INF receipts kept because the device scan was incomplete.";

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
    for (truncated = 0; truncated <= 1; truncated++) {
        lastScanOk = truncated;
        devTruncated = truncated;
        stageCount = 1;
        flagSteps = 0;
        output[0] = '\0';
        CHECK(fn_finish(&current, backup, "recover") && stageCount == 1 && flagSteps,
              "recovery keeps INF receipts and reports steps for an incomplete scan");
        CHECK(strstr(output, deferred) != NULL, "recovery logs deferred INF retirement");

        stageCount = 1;
        flagSteps = 0;
        output[0] = '\0';
        fn_notify_io(&current);
        CHECK(stageCount == 1 && flagSteps,
              "Notify keeps INF receipts and reports steps for an incomplete scan");
        CHECK(strstr(output, deferred) != NULL, "Notify logs deferred INF retirement");
    }
    lastScanOk = 1;
    devTruncated = flagSteps = 0;
    stageCount = 1;
    CHECK(fn_finish(&current, backup, "recover") && stageCount == 0 && !flagSteps,
          "recovery without notification retires unused earlier INF receipts");
    stageCount = 1;
    refresh_dev(1, "oem11.inf", 0);
    devs[0].RegOnly = 1;
    CHECK(fn_finish(&current, backup, "recover") && stageCount == 1,
          "recovery retains a receipt for a referenced OEM INF");
    devCount = 0;
    CHECK(fn_finish(&current, backup, "undo") && stageCount == 0,
          "undo of an already committed selection also retires unused INF receipts");
    stageCount = 1;
    fn_notify_io(&current);
    CHECK(stageCount == 0 && !flagSteps, "Notify retires previous INF receipts after refresh");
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
    static const struct { const char *Name; const char *File; } lineage[] = {
#include "lineage_infs.h"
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
    for (i = 0; lineage[i].Name != NULL; i++) {
        static char text[65536];
        size_t n = 0;
        FILE *f = fopen(lineage[i].File, "rb");

        if (f != NULL) {
            n = fread(text, 1, sizeof(text), f);
            fclose(f);
        }
        CHECK(n > 0 && n < sizeof(text), "an earlier release's INF is staged beside the suite");
        CHECK(inf_only_prior(lineage[i].Name, text, (DWORD)n),
              "an earlier release or released kit's INF bytes prove the owned family");
        CHECK(n == 0 || !inf_only_prior(lineage[i].Name, text, (DWORD)n - 1),
              "a changed earlier release INF does not pass the digest check");
    }
}

static void test_stale_binding_clear(void)
{
    STALE_USB_9X r;
    BDK_PATH boot;

    memset(&boot, 0, sizeof(boot));
    boot.State = BDK_PRESENT;
    memset(devs, 0, sizeof(devs));
    devCount = 1;
    strcpy(devs[0].Id, staleId);
    strcpy(devs[0].Driver, "USB\\0001");
    strcpy(r.Id, staleId);
    strcpy(r.Driver, devs[0].Driver);
    api.Locate = fixture_stale_locate;
    uasLateReady = 1;
    staleArrives = 1;
    CHECK(!stale_usb_clear(staleJournal, &r, &boot) &&
          staleWrites == 1 && staleFlushed && staleDeletes == 0 &&
          strstr(output, "absence could not be confirmed before the clear"),
          "a device returning after the backup is flushed prevents the delete");

    staleReturned = staleArrives = staleWrites = staleDeletes = 0;
    strcpy(staleBackup, "USB\\0002");
    CHECK(!stale_usb_clear(staleJournal, &r, &boot) &&
          staleWrites == 0 && staleDeletes == 0 &&
          strstr(output, "existing undo record names another driver"),
          "an existing different backup blocks the clear and remains in place");
    CHECK(inst_eq(staleBackup, "USB\\0002"), "backup conflict preserves the existing record");

    staleBackup[0] = '\0';
    staleFlushed = staleDeletes = 0;
    staleFlushFailed = 1;
    CHECK(!stale_usb_clear(staleJournal, &r, &boot) && staleDeletes == 0 &&
          strstr(output, "could not flush the undo record"),
          "failure to make the backup durable prevents the delete");
    staleBackup[0] = '\0';
    staleFlushed = staleFlushFailed = staleDeletes = 0;
    CHECK(stale_usb_clear(staleJournal, &r, &boot) && staleDeletes == 1 && staleWasDurable,
          "a verified stale binding is deleted after the backup is written and flushed");
}

static int late_model(const char *file, const char *id, const char *section)
{
    INST_IDLIST ids;
    FX_FILE *f = fx_file(file);
    const char *p;
    char line[INST_LINE_CHARS];

    if (f == NULL || f->state != 1 || f->bytes == NULL ||
        !inst_inf_models(f->bytes, &envNow, &ids) ||
        ids.Count != 1 || !inst_eq(ids.Id[0], id)) {
        return 0;
    }
    p = inst_inf_section(f->bytes, section);
    if (p == NULL) {
        return 0;
    }
    while ((p = inst_inf_line(p, line, sizeof(line))) != NULL) {
        if (inst_starts(line, "CopyFiles")) {
            return 0;
        }
    }
    return 1;
}

static int late_journal_put(void *ctx, const char *name, const char *value)
{
    (void)name;
    strcpy((char *)ctx, value);
    return 1;
}

static int late_journal_get(void *ctx, const char *name, char *value, size_t cap)
{
    (void)name;
    inst_copy(value, (const char *)ctx, cap);
    return JRN_PRESENT;
}

static int late_journal_ok(void *ctx)
{
    (void)ctx;
    return 1;
}

static int late_journal_defer(void *ctx)
{
    (void)ctx;
    return 3;
}

static int late_journal_unverified(void *ctx)
{
    (void)ctx;
    return 0;
}

static void test_upgrade_restore_message(void)
{
    char journalText[JRN_LINE_CHARS];
    JRN_IO io;
    JRN_OPS ops;
    int verified;

    memset(&io, 0, sizeof(io));
    io.Ctx = journalText;
    io.Put = late_journal_put;
    io.Get = late_journal_get;
    io.Flush = late_journal_ok;
    memset(&ops, 0, sizeof(ops));
    ops.FlushAll = late_journal_ok;
    ops.RemoveOurs = late_journal_defer;
    for (verified = 0; verified <= 1; verified++) {
        reset(0);
        memset(&upgJ, 0, sizeof(upgJ));
        upgJ.State = JRN_S_OPEN;
        upgJ.Io = &io;
        upgJ.Ops = &ops;
        upgBegun = 1;
        ops.ReadBack = verified ? late_journal_ok : late_journal_unverified;
        CHECK(upg_end(INST_EXIT_FAILED) ==
              inst_jrn_exit(&upgJ, verified ? JRN_T_DEFER : JRN_T_RBFAILED) &&
              upgNeedsDriver == !verified,
              "the upgrade end keeps the rollback outcome and selects manual recovery if needed");
        CHECK((strstr(output, "xHCI98 was put back") != NULL) == verified &&
              (strstr(output, "may be without a driver") != NULL) == !verified &&
              (strstr(output, "use Update Driver to install xHCI98 or this package") != NULL) == !verified,
              "progress reports restoration only after read-back and otherwise gives the manual step");
    }
}

static void test_fixture_read(void)
{
    static char data[] = "x";
    char byte = 0;
    DWORD got = 1;

    reset(0);
    strcpy(tmpName, "C:\\WIN\\missing.inf");
    CHECK(!ReadFile((HANDLE)1, &byte, 1, &got, NULL) && got == 0,
          "a failed fixture read clears the returned byte count");
    CHECK(!ReadFile((HANDLE)1, &byte, 1, NULL, NULL),
          "a failed fixture read accepts a missing byte count");
    refresh_text(tmpName, data);
    CHECK(ReadFile((HANDLE)1, &byte, 1, NULL, NULL) && byte == 'x',
          "a successful fixture read copies data without a byte count");
}

static void test_upgrade_selection(void)
{
    BOOL reboot;
    DWORD error;

    reset(1);
    refreshOriginal = "oem1.inf";
    api.GetClassDevs = fixture_devices;
    api.Destroy = fixture_destroy;
    api.EnumInfo = api.GetInstanceId = fixture_api_present;
    api.Locate = fixture_stale_locate;
    api.GetDiParams = selected_params;
    api.CallCi = selected_call;
    s98dev.SetDi = selected_set;
    s98dev.Build = refresh_build;
    s98dev.Destroy = refresh_release;
    s98dev.Detail = selected_detail;
    uasApi.GetSel = selected_get;
    staleReturned = selectedInstalled = 0;
    CHECK(selected_install("1", "C:\\WIN\\INF\\oem1.inf", 1, 0, &reboot, &error) &&
          !selectedExcluded && selectedInstalled == 1 &&
          (selectedFlags & INST_DI_DONOTCALLCONFIGMG),
          "ordinary refresh applies a single INF without overriding exclusion");
    staleReturned = 1;
    CHECK(selected_install("1", "C:\\WIN\\INF\\oem1.inf", 0, 0, &reboot, &error) &&
          selectedExcluded && selectedInstalled == 2 &&
          !(selectedFlags & INST_DI_DONOTCALLCONFIGMG),
          "the upgrade selects the replacement and configures a present instance");
    staleReturned = 0;
    reset(0);
}

static void test_upgrade_removal(void)
{
    SP_DEVINSTALL_PARAMS_A ip, expected;

    reset(1);
    refreshOriginal = NULL;
    removalParamsRead = 0;
    removalCount = 0;
    removalStarted = 1;
    CHECK(!upg_entry_remove("owned", 0) && removalCount == 0 && !flagRestart,
          "a started NT UAS unit is kept");
    removalStarted = UPG_UNREAD;
    CHECK(!upg_entry_remove("owned", 0) && removalCount == 0,
          "an NT UAS unit whose status is unreadable is kept");
    removalStarted = 0;
    CHECK(upg_entry_remove("owned", 0) && removalCount == 1 && flagRestart,
          "successful removal with unreadable flags requests a restart");
    flagRestart = 0;
    removalParamsRead = 1;
    memset(&ip, 0xA5, sizeof(ip));
    ip.cbSize = sizeof(ip);
    memset(&expected, 0, sizeof(expected));
    expected.cbSize = sizeof(expected);
    CHECK(removal_get(NULL, NULL, &ip) && memcmp(&ip, &expected, sizeof(ip)) == 0,
          "the removal fixture returns initialized parameters with clear flags");
    CHECK(upg_entry_remove("owned", 0) && removalCount == 2 && !flagRestart,
          "successful removal with readable clear flags needs no restart");
    removalLegacyPresent = 1;
    CHECK(upg_entries_read() && upgEntries == 0 && upgLegacies == 1 &&
          inst_eq(upgLegacy[0], "owned"),
          "only the owned legacy node enters the removal lists");
    CHECK(upg_entry_remove(upgLegacy[0], 1) && upg_entries_read() &&
          upgEntries + upgLegacies == 0,
          "the fresh enumeration counts no entries after clean legacy removal");
    upgLegacies = UPG_X98_LEGACY;
    upg_entry_add("owned");
    CHECK(upgEntriesFull && upgLegacies == UPG_X98_LEGACY &&
          strstr(output, "removals stopped") != NULL,
          "a full legacy list signals that removals must stop");
    reset(0);
}

/* Issue 0126: an rdcumsc.sys Windows' device installer put in place is
 * replaced where its INF, this project's, is there; another is kept. */
static void test_storage_by_windows(void)
{
    static const char image[] = "C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys";
    static const char form[] = "[Version]\r\nProvider=%s\r\n"
        "DriverVer=12/24/2026,%s\r\n[RdcuMsc]\r\nCopyFiles=RdcuMsc.Copy\r\n"
        "AddReg=RdcuMsc.AddReg\r\n[RdcuMsc.Copy]\r\nrdcumsc.sys\r\n"
        "[RdcuMsc.AddReg]\r\nHKR,,NTMPDriver,,rdcumsc.sys\r\n";
    char text[400], package[400];
    int mode;

    sprintf(package, form, "Retro Driver Consortium", "0.3.0.0");
    for (mode = 0; mode < 5; mode++) {
        reset(0);
        storageFixture = txFixture = residentFixture = lateFixture = 1;
        storageImageVersion = mode == 4 ? 4 : 2;
        installDirStatus = ERROR_SUCCESS;
        installDir = toolDir;
        nusbHaveDriver = storChosen = storHere = 1;
        fnChoice.Tick[INST_FN_STORAGE] = 1;
        nusbRes.Outcome = NUSB_CLEAN;
        fx_add("C:\\PKG\\rdcumsc.sys", newHash);
        refresh_text("C:\\PKG\\rdcumsc.inf", package);
        fx_add(image, oldHash);
        if (mode != 2) {
            sprintf(text, form, mode == 1 ? "Other" : "Retro Driver Consortium",
                    mode == 3 ? "0.4.0.0" : "0.2.2.0");
            refresh_text("C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcumsc.inf", text);
        }
        fn_install_row(INST_FN_STORAGE);
        if (mode == 0) {
            CHECK(storFrontDone && !flagFailed && selection[0] &&
                  same_file(image, "C:\\PKG\\rdcumsc.sys"),
                  "Windows' copy of this project's driver is replaced");
        } else {
            CHECK(!storFrontDone && flagFailed &&
                  !same_file(image, "C:\\PKG\\rdcumsc.sys"),
                  mode == 3 ? "a newer INF's driver is kept" :
                  mode == 4 ? "a newer driver is kept" :
                  "a file with no proof of its origin is kept");
        }
    }
    reset(0);
}

/* Issue 0126: the copies Windows' device installer keeps of the storage
 * driver's INFs follow the package once the driver itself is in place. */
static void test_storage_infs(void)
{
    static const char *const other[2] = {
        "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcumsc.inf",
        "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcumsio.inf"
    };
    static const char *const undo[2] = {
        "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcumsc.RDO",
        "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcumsio.RDO"
    };
    static const char form[] = "[Version]\r\nProvider=%s\r\n"
        "DriverVer=12/30/2026,%s\r\n[A]\r\nHKR,,%s,,%s\r\n";
    char text[2][256], old[2][256], alien[256];
    int i, k;

    for (i = 0; i < 2; i++) {
        const char *value = i ? "PortDriver" : "NTMPDriver";
        const char *file = i ? "RDCUMSIO.PDR" : "rdcumsc.sys";

        sprintf(text[i], form, "Retro Driver Consortium", "0.3.0.0", value, file);
        sprintf(old[i], form, "Retro Driver Consortium", "0.2.2.0", value, file);
    }
    sprintf(alien, form, "Other", "0.2.2.0", "NTMPDriver", "rdcumsc.sys");

    for (k = 0; k < 5; k++) {
        reset(0);
        lateFixture = 1;
        refresh_text("C:\\PKG\\rdcumsc.inf", text[0]);
        refresh_text("C:\\PKG\\rdcumsio.inf", text[1]);
        fx_add("C:\\PKG\\rdcumsc.sys", newHash);
        fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys", newHash);
        refresh_text("C:\\WIN\\INF\\rdcuasio.inf", "INF");
        refresh_text("C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcuasio.pdr", "PDR");
        if (k > 0) {
            refresh_text(other[0], k == 2 ? alien : k == 3 ? text[0] : old[0]);
            refresh_text(other[1], k == 3 ? text[1] : old[1]);
        }
        if (k == 4) {
            sprintf(alien, form, "Retro Driver Consortium", "0.4.0.0",
                    "NTMPDriver", "rdcumsc.sys");
            refresh_text(other[0], alien);
        }
        refresh_storage_infs_9x();
        CHECK(!flagFailed && !flagSteps && !file_state(undo[0]) &&
              !file_state(undo[1]), "storage INFs: nothing left over");
        if (k == 0) {
            CHECK(!file_state(other[0]) && !file_state(other[1]) && !flagChanged &&
                  lateIndexCalls == 0, "no copy there: none is made");
        } else if (k == 3) {
            CHECK(!flagChanged && lateIndexCalls == 0, "current copies are kept");
        } else {
            CHECK(strcmp(fx_file(other[1])->bytes, text[1]) == 0 && flagChanged &&
                  lateIndexCalls == 1, "the older unit INF is replaced and indexed");
            CHECK(strcmp(fx_file(other[0])->bytes, k == 1 ? text[0] : alien) == 0,
                  k == 1 ? "the older device INF is replaced" :
                  k == 2 ? "another maker's INF is not touched" :
                  "a newer INF is not touched");
        }
    }
    /* An index that cannot be rebuilt puts the old ones back, as the next
     * run does for one that ended there, and that run does it again. */
    for (k = 0; k < 2; k++) {
        reset(0);
        lateFixture = 1;
        refresh_text("C:\\PKG\\rdcumsc.inf", text[0]);
        refresh_text("C:\\PKG\\rdcumsio.inf", text[1]);
        fx_add("C:\\PKG\\rdcumsc.sys", newHash);
        fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys", newHash);
        refresh_text("C:\\WIN\\INF\\rdcuasio.inf", "INF");
        refresh_text("C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcuasio.pdr", "PDR");
        refresh_text(other[0], k ? text[0] : old[0]);
        refresh_text(other[1], k ? "[Ver" : old[1]);
        if (k) {
            refresh_text(undo[0], old[0]);
            refresh_text(undo[1], old[1]);
            CHECK(recover_storage_infs_9x(), "a run that ended early is undone");
        } else {
            lateIndexFail = 1;
            refresh_storage_infs_9x();
            CHECK(flagSteps && lateIndexCalls == 1, "a failed index is said");
        }
        /* The package's own INF is kept; its index is owed. */
        CHECK(strcmp(fx_file(other[0])->bytes, k ? text[0] : old[0]) == 0 &&
              strcmp(fx_file(other[1])->bytes, old[1]) == 0 &&
              storInfRestored == k && file_state(undo[0]) && file_state(undo[1]),
              "the earlier INFs are back, their backups kept");
        flagSteps = 0;
        refresh_storage_infs_9x();
        CHECK(!flagSteps && strcmp(fx_file(other[0])->bytes, text[0]) == 0 &&
              strcmp(fx_file(other[1])->bytes, text[1]) == 0 &&
              !storInfRestored && !file_state(undo[0]) && !file_state(undo[1]),
              "the next run refreshes them");
    }
    /* An earlier driver back in place keeps its INFs. */
    reset(0);
    lateFixture = 1;
    fx_add("C:\\PKG\\rdcumsc.sys", newHash);
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys", oldHash);
    refresh_text("C:\\PKG\\rdcumsc.inf", text[0]);
    refresh_text(other[0], old[0]);
    refresh_storage_infs_9x();
    CHECK(strcmp(fx_file(other[0])->bytes, old[0]) == 0 && !flagChanged,
          "an undone driver update leaves the INFs");
    /* Only an INF with a backup is put back; the other is not touched. */
    reset(0);
    lateFixture = 1;
    refresh_text(other[0], "[Ver");
    refresh_text(other[1], text[1]);
    refresh_text(undo[0], old[0]);
    refresh_text("C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcumsio.RDN", "[V");
    CHECK(recover_storage_infs_9x() && storInfRestored &&
          !file_state("C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcumsio.RDN") &&
          strcmp(fx_file(other[0])->bytes, old[0]) == 0 &&
          strcmp(fx_file(other[1])->bytes, text[1]) == 0,
          "one INF is put back, the other kept");
    /* A newer INF installed by hand since is not put back to the old one. */
    reset(0);
    lateFixture = 1;
    refresh_text("C:\\PKG\\rdcumsc.inf", text[0]);
    refresh_text(other[0], alien);
    refresh_text(undo[0], old[0]);
    CHECK(recover_storage_infs_9x() && storInfRestored &&
          strcmp(fx_file(other[0])->bytes, alien) == 0,
          "a newer INF is kept over a left backup");
    refresh_text("C:\\PKG\\rdcumsio.inf", text[1]);
    refresh_text(other[1], old[1]);
    fx_add("C:\\PKG\\rdcumsc.sys", newHash);
    fx_add("C:\\WIN\\SYSTEM32\\DRIVERS\\rdcumsc.sys", newHash);
    refresh_text("C:\\WIN\\INF\\rdcuasio.inf", "INF");
    refresh_text("C:\\WIN\\SYSTEM\\IOSUBSYS\\rdcuasio.pdr", "PDR");
    lateIndexFail = 1;
    refresh_storage_infs_9x();
    CHECK(flagSteps && strcmp(fx_file(other[0])->bytes, alien) == 0 &&
          strcmp(fx_file(other[1])->bytes, old[1]) == 0,
          "a failed index puts back only what this run wrote");
    /* A failed restore keeps the backup and is said. */
    reset(0);
    refresh_text(other[0], "[Ver");
    refresh_text(undo[0], old[0]);
    failCopy = 1;
    CHECK(!recover_storage_infs_9x() && !storInfRestored && flagSteps &&
          file_state(undo[0]), "a failed restore keeps the backup");
    failCopy = 0;
    /* A single INF with its backup is put back. */
    reset(0);
    lateFixture = 1;
    refresh_text(other[0], "[Ver");
    refresh_text(undo[0], old[0]);
    CHECK(recover_storage_infs_9x() && storInfRestored && file_state(undo[0]) &&
          strcmp(fx_file(other[0])->bytes, old[0]) == 0,
          "the only INF is put back");
    CHECK(stor_infs_drop() && !file_state(undo[0]) && !file_state(other[0]),
          "a withdrawal takes the INF and its backup");
    refresh_text(other[0], old[0]);
    refresh_text(undo[0], old[0]);
    opts.Uninstall = 1;
    CHECK(recover_storage_infs_9x() && !file_state(undo[0]),
          "the uninstall leaves no backup");
    reset(0);
}

static void test_late_uas(void)
{
    static char parent[] =
        "[Version]\r\nProvider=Retro Driver Consortium\r\nDriverVer=01/01/2000,0.1.2.0\r\n"
        "[Manufacturer]\r\nRDC=Models\r\n"
        "[Models]\r\nUAS=Uas.Dev,USB\\Class_08&SubClass_06&Prot_62\r\n"
        "[SourceDisksNames]\r\n1=Disk,rdcuas.sys,,\r\n"
        "[Uas.Dev]\r\nAddReg=Uas.AddReg\r\n\r\nCopyFiles=Uas.CopyFiles\r\n\r\n"
        "[Uas.AddReg]\r\nHKR,,NTMPDriver,,rdcuas.sys\r\n"
        "[Uas.Dev.NTx86]\r\nCopyFiles=Uas.CopyFiles\r\n"
        "[Uas.Dev.NTx86.Services]\r\nAddService=rdcuas,2,Service\r\n";
    static char child[] =
        "[Version]\r\nProvider=Retro Driver Consortium\r\n"
        "[Manufacturer]\r\nRDC=Models\r\n"
        "[Models]\r\nIOS=Child,RDCUUAS\\IosDisk\r\n"
        "[Child]\r\nCopyFiles=Child.Copy\r\nAddReg=Child.AddReg\r\n"
        "[Child.AddReg]\r\nHKR,,PortDriver,,rdcuasio.pdr\r\n";
    static const char installed[] = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuas.inf";
    static const char parentSource[] = "C:\\PKG\\rdcuas.inf";
    static const char oldInf[] = "C:\\WIN\\INF\\OTHER\\Retro Driver Consortiumrdcuas.RDO";
    static const char copyLine[] = "CopyFiles=Uas.CopyFiles\r\n";
    char earlier[sizeof(parent)], projected[sizeof(parent) + INST_PATH_CHARS];
    char *copy, *version;
    char journalText[JRN_LINE_CHARS];
    JRN_IO io;
    JRN_OPS ops;
    int me, cancel;

    memset(&io, 0, sizeof(io));
    io.Ctx = journalText;
    io.Put = late_journal_put;
    io.Get = late_journal_get;
    io.Flush = late_journal_ok;
    memset(&ops, 0, sizeof(ops));
    ops.ReadBack = late_journal_ok;
    ops.FlushAll = late_journal_ok;
    ops.RemoveOurs = late_journal_defer;
    for (me = 0; me <= 1; me++) {
        reset(0);
        envNow.Minor = me ? 90 : 10;
        lateFixture = usbInclude = uasInclude = uasParentReady = carriesUas = 1;
        refresh_text("C:\\RDC\\RDCUINST.LST", "USBDRV\\98-ME\\rdcuas.inf\r\nEND\r\n");
        refresh_text("C:\\RDC\\USBDRV\\98-ME\\rdcuas.inf", parent);
        strcpy(devicePath, "C:\\WIN\\INF");
        CHECK(devicepath_write(toolDir) &&
              strstr(devicePath, "C:\\RDC\\USBDRV\\98-ME") != NULL,
              "Setup keeps the shared 98-ME DevicePath source");
        helperPlaced[INST_INF_UAS] = 1;
        refresh_text(parentSource, parent);
        refresh_text("C:\\PKG\\rdcuasio.inf", child);
        refresh_text("C:\\PKG\\rdcuasio.pdr", "PDR");
        refresh_text("C:\\WIN\\System32\\Drivers\\rdcuas.sys", "SYS");

        opts.Yes = 1;
        strcpy(devs[0].Id, staleId);
        strcpy(devs[0].Driver, "USB\\0001");
        devCount = 1;
        api.Locate = fixture_stale_locate;
        staleBackup[0] = '\0';
        staleReturned = staleArrives = staleFlushFailed = staleDeletes = staleWrites = 0;

        lateIndexFail = 1;
        pdr_install();
        CHECK(!uasLateReady && lateIndexCalls == 1 && lateIndexParent == 1 && flagSteps,
              "index failure is visible after publication");
        stale_usb_9x(1);
        CHECK(!staleDeletes && !staleWrites, "index failure leaves the legacy Enum binding");
        CHECK(finish_uas_inf_9x(0) && !file_state(installed) &&
              lateIndexCalls == 2 && lateIndexParent == 0,
              "first publication rolls back and rebuilds the index");

        for (cancel = 0; cancel <= 1; cancel++) {
            int indexBefore = lateIndexCalls;

            memset(&upgJ, 0, sizeof(upgJ));
            upgJ.State = JRN_S_OPEN;
            upgJ.Io = &io;
            upgJ.Ops = &ops;
            upgUas = upgBegun = 1;
            lateIndexFail = !cancel;
            pdr_install();
            CHECK(flagFailed == !cancel && uasLateReady == cancel &&
                  lateIndexCalls == indexBefore + 1 && lateIndexParent == 1 &&
                  file_state(installed),
                  "an index failure fails the upgrade with the UAS INF journal still open");
            runCancelled = cancel;
            CHECK(upg_end(cancel ? INST_EXIT_STEPS : INST_EXIT_FAILED) ==
                  inst_jrn_exit(&upgJ, JRN_T_DEFER) &&
                  upgJ.State == JRN_S_ROLLED && !upgBegun && !file_state(installed) &&
                  lateIndexCalls == indexBefore + 2 && lateIndexParent == 0,
                  "failed or cancelled upgrade rolls back the staged UAS INF before reindexing");
            runCancelled = upgUas = flagFailed = flagSteps = 0;
        }

        strcpy(earlier, parent);
        version = strstr(earlier, "0.1.2.0");
        version[4] = '1';
        refresh_text(installed, earlier);
        fx_add("C:\\RDC\\" JRNW_PROGRAM, oldHash);
        pdr_install();
        CHECK(!flagSteps && !uasRunWrites && !uasNoncePresent,
              "successful preparation has no disk-check step, trigger or nonce");
        CHECK(uasLateReady && lateIndexCalls == 7 && lateIndexParent == 1 && file_state(oldInf) == 1 &&
              late_model(installed, "USB\\Class_08&SubClass_06&Prot_62", "Uas.Dev") &&
              late_model("C:\\WIN\\INF\\rdcuasio.inf", "RDCUUAS\\IosDisk", "Child"),
              "late parent and IOS child match their indexed no-copy INFs");
        CHECK(strcmp(fx_file(parentSource)->bytes, parent) == 0 &&
              file_state(installed) == 1 && strstr(fx_file(installed)->bytes, "[Uas.Dev.NTx86]\r\nCopyFiles="),
              "publication preserves the source and any NT file queue");
        lateIndexFail = 1;
        CHECK(!finish_uas_inf_9x(0) && lateRollbackIndexFailed == 1 &&
              lateIndexCalls == 8 && lateIndexParent == 1 &&
              strcmp(fx_file(installed)->bytes, earlier) == 0 && !file_state(oldInf),
              "rollback restores the previous owned OEM INF and reports reindex failure");
        lateIndexFail = 0;
        CHECK(finish_uas_inf_9x(0) && lateIndexCalls == 9 &&
              lateIndexParent == 1 && uasInfMarker == INST_PDR_NONE,
              "rollback retry indexes the restored INF and releases the marker");
        pdr_install();
        failCopy = 1;
        CHECK(uasLateReady && !finish_uas_inf_9x(1) &&
              uasInfMarker != INST_PDR_NONE && file_state(oldInf) == 1,
              "a seal failure leaves the backup and in-process marker for retry");
        failCopy = 0;
        CHECK(finish_uas_inf_9x(1) && uasInfMarker == INST_PDR_NONE &&
              !file_state(oldInf),
              "retry can commit the refreshed INF and discard the backup");
        stale_usb_9x(1);
        CHECK(staleDeletes == 1 && staleWasDurable,
              "ordinary Setup clears the absent xhciuas Driver after durable backup");
        CHECK(strcmp(staleBackup, "USB\\0001") == 0,
              "the original Driver value is available for restoration");
        strcpy(earlier, parent);
        version = strstr(earlier, "0.1.2.0");
        version[4] = '3';
        copy = strstr(earlier, copyLine);
        memmove(copy, copy + sizeof(copyLine) - 1, strlen(copy + sizeof(copyLine) - 1) + 1);
        refresh_text(installed, earlier);
        upgBegun = upgUas = 1;
        pdr_install();
        CHECK(uasLateReady && !flagFailed && lateKept == 1 && lateIndexCalls == 11 &&
              inst_eq(fx_file(installed)->bytes, earlier) && !file_state(oldInf),
              "upgrade keeps, reports and indexes the newer owned OEM INF");
        strcpy(devs[0].Driver, "USB\\0001");
        staleDeletes = staleWrites = 0;
        stale_usb_9x(1);
        CHECK(!staleDeletes && !staleWrites,
              "ordinary repair leaves the xhciuas binding to the upgrade journal");
        staleOtherImage = flagFailed = 1;
        stale_usb_9x(1);
        CHECK(staleDeletes == 1,
              "a failed upgrade still offers general repair for other stale USB bindings");
        upgBegun = upgUas = flagFailed = 0;

        CHECK(infs_9x(0, NULL, NULL) && !file_state(installed),
              "uninstall removes the published RDC-owned OEM INF");
        /* SetupX copies the private, media-qualified INF to INF\OTHER
         * when stage 1 moves a live parent. The class key can keep that
         * binding while the controller waits to restart. */
        strcpy(root, "C:\\PKG");
        pkgFam = INST_FAM_9X;
        {
            char source[INST_PATH_CHARS];
            char dir[INST_PATH_CHARS];
            char edited[sizeof(projected)];
            int indexBefore = lateIndexCalls;

            CHECK(pkg_path("rdcuas.inf", source, sizeof(source)), "locate 9x UAS media");
            refresh_text(source, parent);
            refresh_text("C:\\PKG\\98-me\\rdcuasio.inf", child);
            refresh_text("C:\\PKG\\98-me\\rdcuasio.pdr", "PDR");
            join(dir, sizeof(dir), toolDir, "USBDRV\\98-ME");
            CHECK(inst_9x_inf_media(parent, dir, projected, sizeof(projected)) != 0 &&
                  strcmp(parent, projected) != 0, "project the private UAS INF");
            refresh_text(installed, projected);
            upgBegun = upgUas = 1;
            pdr_install();
            CHECK(uasLateReady && !flagFailed && lateIndexCalls == indexBefore + 1 &&
                  lateIndexParent && late_model(installed,
                      "USB\\Class_08&SubClass_06&Prot_62", "Uas.Dev"),
                  "live UAS move permits replacing the SetupX OEM copy and indexing it");
            CHECK(finish_uas_inf_9x(0) && !strcmp(fx_file(installed)->bytes, projected),
                  "undo restores the exact media-qualified SetupX OEM INF");
            memset(&upgJ, 0, sizeof(upgJ));
            upgJ.State = JRN_S_OPEN;
            upgJ.Io = &io;
            upgJ.Ops = &ops;
            indexBefore = lateIndexCalls;
            lateIndexFail = 1;
            pdr_install();
            CHECK(flagFailed && !uasLateReady && lateIndexCalls == indexBefore + 1 &&
                  uasInfMarker != INST_PDR_NONE && file_state(oldInf) == 1 &&
                  late_model(installed, "USB\\Class_08&SubClass_06&Prot_62", "Uas.Dev"),
                  "index failure leaves the replacement and its OEM INF undo available");
            CHECK(upg_end(INST_EXIT_FAILED) == inst_jrn_exit(&upgJ, JRN_T_DEFER) &&
                  upgJ.State == JRN_S_ROLLED && uasInfMarker == INST_PDR_NONE &&
                  file_state(oldInf) == 0 && file_state(installed) == 1 &&
                  !strcmp(fx_file(installed)->bytes, projected) &&
                  lateIndexCalls == indexBefore + 2 && lateIndexParent == 1,
                  "failed upgrade restores the exact SetupX OEM INF and reindexes it");

            upgUas = flagFailed = flagSteps = 0;
            strcpy(edited, projected);
            copy = strstr(edited, "AddReg=Uas.AddReg");
            CHECK(copy != NULL, "the projected OEM INF has the UAS AddReg directive");
            if (copy != NULL) {
                copy[7] = 'V';
                refresh_text(installed, edited);
                indexBefore = lateIndexCalls;
                pdr_install();
                CHECK(!uasLateReady && file_state(installed) == 1 &&
                      !strcmp(fx_file(installed)->bytes, edited) &&
                      lateIndexCalls == indexBefore && file_state(oldInf) == 0,
                      "same-version OEM INF with other edits is kept");
            }
        }
        root[0] = '\0';
        refresh_text(installed, "[Version]\r\nProvider=Foreign\r\n");
        pdr_install();
        CHECK(!uasLateReady && file_state(installed) == 1 &&
              strstr(fx_file(installed)->bytes, "Provider=Foreign"),
              "an occupied foreign OEM path is preserved");
    }
    stepsCount = 0;
    reset(0);
}

static void test_stale_binding_prune(void)
{
    stalePruneActive = 1;
    CHECK(!stale_usb_prune() && staleUndo[STALE_UNDO_UNREAD].Saved,
          "an unreadable Driver value keeps its undo record for retry");
    CHECK(staleUndo[STALE_UNDO_UNBOUND].Saved && !staleJournalGone,
          "an existing Enum key without Driver keeps its undo record and journal");
    CHECK(!staleUndo[STALE_UNDO_GONE].Saved, "a missing Enum key prunes its undo record");
    CHECK(!staleUndo[STALE_UNDO_PATH_GONE].Saved, "a missing Enum path prunes its undo record");
    CHECK(!staleUndo[STALE_UNDO_BOUND].Saved, "a restored Driver prunes its undo record");

    staleUndo[STALE_UNDO_UNREAD].Driver = ERROR_SUCCESS;
    CHECK(stale_usb_prune() && !staleUndo[STALE_UNDO_UNREAD].Saved &&
          staleUndo[STALE_UNDO_UNBOUND].Saved && !staleJournalGone,
          "a readable replacement Driver allows retry to prune the record");

    staleUndo[STALE_UNDO_UNBOUND].Driver = ERROR_SUCCESS;
    staleJournalSubkeys = 1;
    CHECK(stale_usb_prune() && !staleUndo[STALE_UNDO_UNBOUND].Saved && !staleJournalGone,
          "a journal with a subkey is kept when its last value is pruned");

    staleJournalSubkeys = 0;
    CHECK(stale_usb_prune() && staleJournalGone, "the empty journal key is removed");
    CHECK(stale_usb_prune(), "pruning succeeds again when the journal is absent");
    stalePruneActive = 0;
}

static void test_uas_mw_uninstall(void)
{
    const unsigned all = (1U << (sizeof(uasMwNames) / sizeof(uasMwNames[0]))) - 1;
    unsigned i;

    reset(1);
    uasMwSaved = all;
    uasMwKeyPresent = 1;
    opts.List = 1;
    CHECK(mw_values_remove_real() && !flagChanged && !flagFailed &&
          uasMwSaved == all && uasMwKeyPresent, "/list preserves UAS settings");
    for (i = 0; i < sizeof(uasMwNames) / sizeof(uasMwNames[0]); i++) {
        char line[100];
        sprintf(line, "(/list) the saved %s would be deleted.\n", uasMwNames[i]);
        CHECK(strstr(output, line) != NULL, "uninstall lists the saved UAS value");
    }
    opts.List = 0;
    CHECK(mw_values_remove_real() && flagChanged && !flagFailed &&
          !uasMwSaved && !uasMwKeyPresent, "uninstall removes UAS settings and the empty key");
}

static void test_uas_logon_cleanup(void)
{
    const char *removed;

    reset(0);
    strcpy(uasRunCommand, "\"C:\\RDC USB\\RDCUFIN.EXE\" /uascheck42");
    uasNoncePresent = 1;
    stScreens = 1;
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && uasRunCommand[0] &&
          uasNoncePresent, "screen rendering leaves an earlier candidate's trigger alone");
    stScreens = 0;
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && !uasRunCommand[0] &&
          !uasNoncePresent && !uasRunWrites, "upgrade withdraws a nonce joined to the switch");
    removed = strstr(output, "Removed the previous UAS disk check trigger.");
    CHECK(removed && uas_boot_install_preamble() == INST_EXIT_DONE &&
          !strstr(removed + 1, "Removed the previous UAS disk check trigger."),
          "repeating the cleanup produces no second removal line");

    reset(0);
    strcpy(uasRunCommand, "\"C:\\RDC USB\\RDCUFIN.EXE\" /uascheck 42 1");
    uasNoncePresent = 1;
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && !uasRunCommand[0] &&
          !uasNoncePresent, "upgrade withdraws a separate nonce followed by a retry count");

    reset(0);
    strcpy(uasRunCommand, "\"C:\\RDC USB\\RDCUFIN.EXE\" /uascheck42 ");
    memset(uasRunCommand + strlen(uasRunCommand), ' ',
           sizeof(uasRunCommand) - strlen(uasRunCommand) - 1);
    uasRunCommand[sizeof(uasRunCommand) - 1] = '\0';
    uasNoncePresent = 1;
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && !uasRunCommand[0] &&
          !uasNoncePresent, "upgrade withdraws an over-long command and its nonce");

    reset(0);
    strcpy(uasRunCommand, "\"C:\\RDC USB\\RDCUFIN.EXE\" /uascheck 42bad");
    uasNoncePresent = 1;
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && !uasRunCommand[0] &&
          uasNoncePresent, "upgrade deletes a command with an invalid nonce");

    reset(0);
    uasRunEmpty = 1;
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && !uasRunEmpty,
          "upgrade deletes an existing empty Run value");

    reset(0);
    strcpy(uasRunCommand, "\"C:\\RDC USB\\RDCUFIN.EXE\" /uascheck42");
    uasNoncePresent = 1;
    uasRunType = REG_DWORD;
    CHECK(uas_boot_install_preamble() == INST_EXIT_DONE && !uasRunCommand[0] &&
          uasNoncePresent, "upgrade deletes a non-string value without releasing an atom");

    reset(0);
    strcpy(uasRunCommand, "\"C:\\RDC USB\\RDCUFIN.EXE\" /uascheck42");
    uasNoncePresent = uasRunDeleteFault = 1;
    CHECK(uas_boot_install_preamble() == INST_EXIT_FAILED && uasRunCommand[0] &&
          uasNoncePresent, "upgrade stops if it cannot delete the Run value");

    reset(0);
    strcpy(uasRunCommand, "\"C:\\RDC USB\\RDCUFIN.EXE\" /uascheck42");
    uasNoncePresent = 1;
    refreshCancel = 1;
    refreshCalls = 1;
    CHECK(uas_boot_uninstall_confirm() != INST_EXIT_DONE && uasRunCommand[0] &&
          uasNoncePresent, "cancelling uninstall preserves the Run value and nonce");
    refreshCancel = 0;
    refreshCalls = 0;
    CHECK(uas_boot_uninstall_confirm() == INST_EXIT_DONE && !uasRunCommand[0] &&
          !uasNoncePresent, "confirmed uninstall withdraws the Run value and nonce");
    CHECK(uas_boot_uninstall_confirm() == INST_EXIT_DONE && !uasRunCommand[0],
          "confirmed uninstall succeeds with no Run value");
}

static void test_uas_ios_letters(void)
{
    int i;
    static const char *const ids[] = {
        "RDCUUAS\\IosDisk\\1", "ESDI\\INTERMEDIATE\\1", "ESDI\\DISK\\1",
        "ESDI\\DISK\\2", "ESDI\\DISK\\3"
    };
    const INST_U32 liveH = 1UL << ('H' - 'A');

    memset(devs, 0, sizeof(devs));
    devCount = 5;
    for (i = 0; i < devCount; i++) {
        strcpy(devs[i].Id, ids[i]);
        devs[i].Present = 1;
        devs[i].Status = INST_DN_STARTED;
    }
    strcpy(devs[0].Service, "rdcuasio");
    iosParents[1] = iosParents[4] = ids[0];
    iosParents[2] = ids[1];
    iosLetters[2] = iosLetters[3] = iosLetters[4] = "H";
    devs[4].Present = 0;
    iosLetterReads = 0;
    CHECK(uas_ios_letters(&devs[0], liveH) && strstr(output, "ESDI\\DISK\\1 holds H:"),
          "the IOS adapter inherits the live letter from its per-DCB disk descendant");
    CHECK_EQ(iosLetterReads, 7, "the adapter and all present descendants are read");
    devs[2].Status = 0;
    CHECK(!uas_ios_letters(&devs[0], liveH), "an unstarted disk cannot supply the live letter");
    devs[2].Status = INST_DN_STARTED;
    devs[2].Problem = 28;
    CHECK(!uas_ios_letters(&devs[0], liveH), "a disk with a problem cannot supply the live letter");
    devs[2].Problem = 0;
    iosLetters[2] = "I";
    CHECK(!uas_ios_letters(&devs[0], liveH), "unrelated and absent disks do not count");
    iosLetters[0] = "H";
    CHECK(uas_ios_letters(&devs[0], liveH), "a letter on the adapter itself still counts");
    devs[0].Status = 0;
    CHECK(!uas_ios_letters(&devs[0], liveH), "the IOS adapter must be started");
}


static void fresh_reset(void)
{
    fakeSetTimes = fakeSetFails = fakeStoredValid = 0;
    fakePnfMissing = 1;
    fakeReadbackShift = 0;
    fakePnfDated = 0;
    fakeInfDated = 1;
    fakeInfTime.dwHighDateTime = 90;
    fakeInfTime.dwLowDateTime = 0;
    fakeTimedPath[0] = '\0';
}

static void test_stage_fresh_nt(void)
{
    DWORD wrapped = 0xFFFFFFF0UL;
    char path[INST_PATH_CHARS];
    FX_FILE *source;

    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    fresh_reset();
    fakeNow.dwHighDateTime = 100;
    fakeNow.dwLowDateTime = 5;
    fakePnfDated = 1;
    fakePnfMissing = 0;
    fakePnfTime.dwHighDateTime = 100;
    fakePnfTime.dwLowDateTime = 0xFFFFFFF0UL;
    wrapped += 20000000UL;
    CHECK(other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 1 &&
          inst_eq(fakeTimedPath, "C:\\WIN\\inf\\oem3.inf") &&
          fakeTimedValue.dwHighDateTime == 101 &&
          fakeTimedValue.dwLowDateTime == wrapped,
          "a staged INF dated with the PNF is set two seconds past it, with the carry");
    CHECK(other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 2 &&
          fakeTimedValue.dwHighDateTime == 101 &&
          fakeTimedValue.dwLowDateTime == wrapped + 20000000UL,
          "a rerun inside two seconds moves the INF past its own new date");
    fresh_reset();
    fakePnfDated = 1;
    fakePnfMissing = 0;
    fakePnfTime.dwHighDateTime = 98;
    CHECK(other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 1 &&
          fakeTimedValue.dwHighDateTime == 100 && fakeTimedValue.dwLowDateTime == 5,
          "a staged INF older than now is dated now");
    fresh_reset();
    fakePnfMissing = 1;
    CHECK(other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 1 &&
          fakeTimedValue.dwHighDateTime == 100,
          "with no PNF the INF is dated now");
    fresh_reset();
    fakePnfMissing = 0;
    CHECK(!other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 0,
          "a PNF whose date cannot be read fails before any change");
    fresh_reset();
    fakePnfMissing = 1;
    fakeInfDated = 0;
    CHECK(!other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 0,
          "an INF whose date cannot be read fails before any change");
    fresh_reset();
    fakePnfMissing = 1;
    fakeReadbackShift = 10000000UL;
    CHECK(other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 1 &&
          fakeStoredTime.dwHighDateTime == 99 &&
          fakeStoredTime.dwLowDateTime == 5 - 10000000UL,
          "a date the file system rounds down but keeps later than before is accepted");
    CHECK(other_stage_fresh_nt("oem4.inf") && fakeSetTimes == 2 &&
          inst_eq(fakeTimedPath, "C:\\WIN\\inf\\oem4.inf") &&
          fakeTimedValue.dwHighDateTime == 100 && fakeTimedValue.dwLowDateTime == 5,
          "another INF is dated from its own date, not the one just set on oem3.inf");
    fresh_reset();
    fakePnfDated = 1;
    fakePnfMissing = 0;
    fakePnfTime.dwHighDateTime = 100;
    fakePnfTime.dwLowDateTime = 1;
    fakeNow.dwLowDateTime = 30000001UL;
    fakeReadbackShift = 30000000UL;
    CHECK(!other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 1,
          "a date that does not read back later than the PNF is a failure");
    fakeNow.dwLowDateTime = 5;
    fresh_reset();
    fakePnfMissing = 1;
    fakeSetFails = 1;
    CHECK(!other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 0,
          "a date that cannot be set is a failure");
    fresh_reset();
    CHECK(!other_stage_fresh_nt("oem3.pnf") && fakeSetTimes == 0,
          "only an INF name is dated");
    envNow.Major = 6;
    CHECK(other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 0,
          "Vista and later keep the store's own dates");
    envNow.Nt = 0;
    envNow.Major = 4;
    CHECK(other_stage_fresh_nt("oem3.inf") && fakeSetTimes == 0,
          "Windows 9x is not touched");

    /* Both staging call sites: a failed date fails the stage and says so;
     * the next run dates the entry and completes without a second copy;
     * the reuse path dates it again and fails the same way. */
    reset(1);
    envNow.Major = 5;
    envNow.Minor = 1;
    fresh_reset();
    fakePnfMissing = 1;
    inStore = 0;
    other_path(path, sizeof(path), dir, "rdcuserc.inf");
    source = fx_add(path, newHash);
    source->bytes = "new";
    source->size = 3;
    fakeSetFails = 1;
    CHECK(!stage_nt_route(-1, path, "rdcuserc.inf") && copies == 1 &&
          stageCount == 1 && inst_starts(stageData[0], "pending ") &&
          strstr(output, "rdcuserc.inf (oem1.inf) could not be prepared for Windows' driver search") &&
          strstr(output, "Run Setup again."),
          "a staged INF whose date cannot be renewed fails the stage and keeps its pending record");
    fakeSetFails = 0;
    CHECK(stage_nt_route(-1, path, "rdcuserc.inf") && copies == 1 && stageCount == 1 &&
          inst_starts(stageData[0], "own ") && fakeSetTimes == 1 &&
          inst_eq(fakeTimedPath, "C:\\WIN\\inf\\oem1.inf"),
          "the next run resolves the pending entry without a second copy and dates it");
    CHECK(stage_nt_route(-1, path, "rdcuserc.inf") && copies == 1 && fakeSetTimes == 2,
          "the reuse path dates the staged entry again");
    fakeSetFails = 1;
    output[0] = '\0';
    CHECK(!stage_nt_route(-1, path, "rdcuserc.inf") &&
          strstr(output, "rdcuserc.inf (oem1.inf) could not be prepared for Windows' driver search"),
          "a failed date on the reuse path fails the stage too");
    fresh_reset();
}

int main(void)
{
    int nt;
    RdcuHostNoDialogs();
    inst_sha256((const unsigned char *)"new", 3, newHash);
    inst_sha256((const unsigned char *)"old", 3, oldHash);
    test_stale_binding_clear();
    test_fixture_read();
    test_upgrade_selection();
    test_upgrade_removal();
    test_storage_by_windows();
    test_storage_infs();
    test_late_uas();
    test_stale_binding_prune();
    test_uas_ios_letters();
    test_uas_mw_uninstall();
    test_uas_logon_cleanup();
    test_vista_signed_uas_reuse();
    test_auto_restage();
    test_windows_restage();
    test_helper_restart_recovery();
    test_helper_device_readback();
    test_helper_upgrade_readback();
    test_restage_coverage();
    test_ehci_image();
    test_ehci_callers();
    test_shared_image_queue();
    test_inf_only_prior();
    test_inf_only_original();
    test_fin_node();
    test_inf_only_retirement();
    test_inf_only_legacy();
    test_inf_only_nt();
    test_serial_nt();
    test_serial_x64_pair();
    test_serial_nt_media();
    test_serial_media_scope();
    test_xp_function_inf_refresh();
    test_inf_only_9x();
    test_mark_log();
    test_nt_staging_row(INST_FN_UAS, "rdcuas.inf");
    test_nt_staging_row(INST_FN_MFR, instMfr[0].Inf);
    for (nt = 0; nt < INST_CLS_COUNT; nt++) {
        if (instCls[nt].Nt) {
            test_nt_staging_row(nt, instCls[nt].Inf);
        }
    }
    test_function_plan();
    test_function_routes();
    test_release_offers();
    test_serial_stale_port();
    test_serial_port_file();
    test_release_gamepad_recovery();
    test_release_install();
    test_stage_fresh_nt();
    test_nt_audio_midi_carry();
    test_nt_midi_oem_reuse();
    test_release_reuse();
    test_release_gamepad_retired();
    test_release_hash_failure();
    test_release_withdrawal();
    test_release_media_bounds();
    test_release_serial_x64_media();
    test_release_upgrade();
    test_fd_trust();
    test_fd_trust_bound();
    test_fd_trust_without_journal();
    test_fd_trust_release_evidence();
    test_fd_trust_partial_uninstall();
    test_gamepad_live_image();
    test_image_fixture_leaf();
    test_function_image_nt();
    test_audio_store();
    test_release_image_preview();
    test_video_image_reuse();
    test_video_existing_stage();
    test_release_image_older_binding();
    test_release_image_store_collision();
    test_release_image_class_models();
    test_function_image_9x();
    test_unverified_printer_monitor();
    test_printer_monitor_entry_9x();
#ifdef PRNMON_KEY
    test_printer_monitor_uninstall_9x();
    test_printer_monitor_receipt();
#endif
    test_storage_image_restart();
    test_storage_front_preflight();
    test_release_uninstall();
    test_release_9x_choices();
    test_serial_9x_update();
    test_name_migration();
    test_serial_inf_sweep();
    test_serial_fe_uninstall();
    test_offer_9x();
    test_first_edition_media();
    test_first_edition_unattended();
    test_shared_devicepath();
    test_legacy_external_uninstall(0);
    test_legacy_external_uninstall(1);
    test_video_and_audio_copy();
    test_offer_journal();
    test_flat_uac1_only();
    test_audio_midi_flat_upgrade();
    test_copy_all();
    test_have_disk_recovery();
    test_have_disk_serial_older();
    test_max_journal_path();
    test_wizard_copy_source();
    test_wizard_short_source();
    test_offer_current();
    test_uas_manual_steps();
    test_net_set_refusal();
    test_nt_allclass_gate();
    test_w95_pfw_mailbox();
    test_w95_window();
    test_w95_winwdm_version();
    test_select_all();
    test_audio_systems();
    test_audio_offer();
    test_audio_rollback();
    test_audio_shared_oem();
    test_audio_migrate_stage(0);
    test_audio_migrate_stage(1);
    test_install_result();
    test_uas_package_and_choice();
    test_uas_download_layout();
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
    test_gamepad_inf_retirement();
    test_class_store_refusal();
    test_staged_uas_without_selection();
    test_fn_remove_all();
    test_own_remove_after_class_failure();
    test_nt_uas_phantoms();
    test_nt_uninstall_continues();
    test_uninstall_gate();
    test_uninstall_before_change();
    test_uas_only_uninstall();
    test_relaunch_launcher_restart();
    test_queue_after_upgrade();
    test_owned_system_delete_queue();
    test_relaunch_parent_queue_guard();
    test_machine_tree_run_cleanup();
    test_webcam_restart_read();
    test_keep_uas_sweeps();
    test_resident_preview();
    test_9x_upgrade_image();
    test_upgrade_restore_message();
    test_kept_storage_recovery();
    test_unchanged_storage();
    test_uas_replacement();
    test_recovery_outcome();
    test_move_retirement();
    test_choice_repairs();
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
    test_98_storage_advice();
    test_98_ehci_offer();
    test_nusb_override();
    storage_plan_cases();
    test_nt_network_switches();
    test_net_switch_without_package();
    test_inst_net_args();
    test_tbnet_intel_cm();
    CHECK(flatListCopies > 0 && flatNtCopies > 0,
          "the list and copy order was read on 98 or ME and on NT");
    printf("test_ext_eng: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
